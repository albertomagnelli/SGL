//
// Windows backend: window, WGL context, event pump, and input devices.
// This file is only compiled under WIN32; all Win32 dependencies are therefore
// guarded by _WIN32. Only Windows SDK APIs are used.
//
#include <SGL/detail/PlatformBackend.hpp>
#include <SGL/detail/KeyMap.hpp>
#include <SGL/InputTypes.hpp>
#include <SGL/Log.hpp>

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#  define NOMINMAX
#endif
// CMake does not link dxguid.lib: the GUIDs must therefore be defined in this
// translation unit (DEFINE_GUID otherwise only provides declarations).
#ifndef INITGUID
#  define INITGUID
#endif

#include <windows.h>
#include <dinput.h>
#include <xinput.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace SGL
{
    namespace
    {
        // ---------------------------------------------------------------------
        // Constants
        // ---------------------------------------------------------------------
        constexpr wchar_t kWindowClassName[] = L"SGL_Win32_WindowClass";
        constexpr u32 kMaxQueuedEvents = 4096;

        constexpr i32 kGamepadSlots = InputSystem::kGamepadCount;   // 4
        constexpr i32 kJoystickSlots = InputSystem::kJoystickCount; // 8
        constexpr i32 kForceDeviceCount = kGamepadSlots + kJoystickSlots;

        // WGL_ARB_create_context / WGL_ARB_multisample (from wglext.h, here without an extra header)
        constexpr int kWglDrawToWindowArb = 0x2001;
        constexpr int kWglSupportOpenGLArb = 0x2010;
        constexpr int kWglDoubleBufferArb = 0x2011;
        constexpr int kWglPixelTypeArb = 0x2013;
        constexpr int kWglTypeRgbaArb = 0x202B;
        constexpr int kWglColorBitsArb = 0x2014;
        constexpr int kWglDepthBitsArb = 0x2022;
        constexpr int kWglStencilBitsArb = 0x2023;
        constexpr int kWglSampleBuffersArb = 0x2041;
        constexpr int kWglSamplesArb = 0x2042;
        constexpr int kWglContextMajorVersionArb = 0x2091;
        constexpr int kWglContextMinorVersionArb = 0x2092;
        constexpr int kWglContextFlagsArb = 0x2094;
        constexpr int kWglContextProfileMaskArb = 0x9126;
        constexpr int kWglContextDebugBitArb = 0x0001;
        constexpr int kWglContextCoreProfileBitArb = 0x00000001;
        constexpr int kWglContextCompatibilityProfileBitArb = 0x00000002;

        // XInput: GUID button bit for the Guide button (not declared in older SDKs).
        constexpr u16 kXinputGuideBit = 0x0400;
        constexpr i32 kXinputStickLeftDeadzone = 7849;
        constexpr i32 kXinputStickRightDeadzone = 8689;
        constexpr i32 kXinputTriggerThreshold = 30;

        constexpr u32 kDefaultAxisMinimum = 1000; // DirectInput axis range [-1000, 1000]

        // GUID_Rumble is not present in dinput.h in all Windows SDK versions.
        // We therefore introduce our own name; CreateEffect receives the GUID supplied
        // by the device via EnumEffects anyway. The value is a valid vendor-specific
        // GUID and does not collide with the standard GUIDs.
        DEFINE_GUID(SGL_GUID_Rumble,
                    0x5A17C0DE, 0x4E31, 0x4F0B, 0x9A, 0x11, 0x7C, 0x21, 0x0E, 0xD5, 0x43, 0x9F);

        // ---------------------------------------------------------------------
        // Small helper functions (free functions: PascalCase)
        // ---------------------------------------------------------------------
        [[nodiscard]] f32 Clamp01(f32 value) noexcept
        {
            return std::clamp(value, 0.0f, 1.0f);
        }

        [[nodiscard]] bool IsValidGlProc(void* proc) noexcept
        {
            if (proc == nullptr)
            {
                return false;
            }
            // wglGetProcAddress reports errors with the sentinel values 1, 2, 3, and -1.
            const auto value = reinterpret_cast<std::intptr_t>(proc);
            return value != 1 && value != 2 && value != 3 && value != -1;
        }

        [[nodiscard]] std::wstring Utf8ToWide(const char* text)
        {
            if (text == nullptr || *text == '\0')
            {
                return {};
            }
            const int needed = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
            if (needed <= 0)
            {
                return {};
            }
            std::wstring result(static_cast<usize>(needed), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, text, -1, result.data(), needed);
            result.resize(static_cast<usize>(needed - 1));
            return result;
        }

        [[nodiscard]] std::string WideToUtf8(const wchar_t* text)
        {
            if (text == nullptr || *text == L'\0')
            {
                return {};
            }
            const int needed = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
            if (needed <= 0)
            {
                return {};
            }
            std::string result(static_cast<usize>(needed), '\0');
            WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), needed, nullptr, nullptr);
            result.resize(static_cast<usize>(needed - 1));
            return result;
        }

        [[nodiscard]] HatDirection MapPovToHat(u32 hundredthsOfDegree) noexcept
        {
            // 0xFFFFFFFF or -1 means "not pressed".
            if (hundredthsOfDegree == 0xFFFFFFFFu || hundredthsOfDegree >= 36000u)
            {
                return HatDirection::Centered;
            }
            constexpr std::array<std::pair<u32, HatDirection>, 8> kDirections{{
                {0u, HatDirection::Up}, {4500u, HatDirection::UpRight},
                {9000u, HatDirection::Right}, {13500u, HatDirection::DownRight},
                {18000u, HatDirection::Down}, {22500u, HatDirection::DownLeft},
                {27000u, HatDirection::Left}, {31500u, HatDirection::UpLeft}
            }};
            HatDirection result = HatDirection::Centered;
            for (const auto& [limit, direction] : kDirections)
            {
                if (hundredthsOfDegree >= limit)
                {
                    result = direction;
                }
            }
            return result;
        }

        [[nodiscard]] u32 NormalizeVirtualKey(u32 virtualKey, LPARAM lParam) noexcept
        {
            // Left/right modifiers are distinguishable only via the scan code.
            const bool extended = (static_cast<u64>(lParam) & (1ULL << 24)) != 0;
            if (virtualKey == VK_SHIFT || virtualKey == VK_CONTROL || virtualKey == VK_MENU)
            {
                const UINT scan = (MapVirtualKeyW(virtualKey, MAPVK_VK_TO_VSC) & 0xFFu) |
                                  (extended ? 0x8000u : 0u);
                const UINT differentiated = MapVirtualKeyW(scan, MAPVK_VSC_TO_VK_EX);
                if (differentiated != 0)
                {
                    return static_cast<u32>(differentiated);
                }
            }
            return virtualKey;
        }

        [[nodiscard]] f32 ApplyStickDeadzone(i16 value, i32 deadzone) noexcept
        {
            if (std::abs(static_cast<i32>(value)) < deadzone)
            {
                return 0.0f;
            }
            return std::clamp(static_cast<f32>(value) / 32767.0f, -1.0f, 1.0f);
        }

        [[nodiscard]] f32 ApplyTriggerDeadzone(u8 value) noexcept
        {
            if (static_cast<i32>(value) <= kXinputTriggerThreshold)
            {
                return 0.0f;
            }
            return static_cast<f32>(value) / 255.0f;
        }

        [[nodiscard]] f32 NormalizeAxis(i32 value) noexcept
        {
            return std::clamp(static_cast<f32>(value) / static_cast<f32>(kDefaultAxisMinimum),
                              -1.0f, 1.0f);
        }

        [[nodiscard]] bool IsEqualGuid(const GUID& lhs, const GUID& rhs) noexcept
        {
            return std::memcmp(&lhs, &rhs, sizeof(GUID)) == 0;
        }

        [[nodiscard]] i32 MouseX(LPARAM lParam) noexcept
        {
            return static_cast<i32>(static_cast<i16>(LOWORD(lParam)));
        }

        [[nodiscard]] i32 MouseY(LPARAM lParam) noexcept
        {
            return static_cast<i32>(static_cast<i16>(HIWORD(lParam)));
        }

        // ---------------------------------------------------------------------
        // Internal data structures
        // ---------------------------------------------------------------------
        enum class EventType : u8
        {
            Key,
            MouseButton,
            MouseMove,
            Wheel
        };

        struct QueuedEvent
        {
            EventType type{EventType::Key};
            i32 first{0};
            i32 second{0};
            bool down{false};
        };

        struct DirectJoystick
        {
            IDirectInputDevice8W* device{nullptr};
            GUID instanceGuid{};
            char name[64]{};
            bool hasForceFeedback{false};
            bool supportsRumble{false};
            bool supportsConstant{false};
            bool supportsPeriodic{false};
            bool supportsSpring{false};
            GUID rumbleGuid{};
            GUID constantGuid{};
            GUID periodicGuid{};
            GUID springGuid{};
        };

        struct ForceSlot
        {
            bool opened{false};
            bool xinput{false};
            i32 index{-1};
            bool active{false};
            std::chrono::steady_clock::time_point until{};
            IDirectInputEffect* effect{nullptr};
            bool periodicEffect{false};
        };

        using XInputGetStateFn = DWORD (WINAPI *)(DWORD, XINPUT_STATE*);
        using XInputSetStateFn = DWORD (WINAPI *)(DWORD, XINPUT_VIBRATION*);
        using WglChoosePixelFormatFn = BOOL (WINAPI *)(HDC, const int*, const FLOAT*, UINT, int*, UINT*);
        using WglCreateContextAttribsFn = HGLRC (WINAPI *)(HDC, HGLRC, const int*);
        using WglSwapIntervalFn = BOOL (WINAPI *)(int);

        [[nodiscard]] bool IsFullscreenStyle(LONG_PTR style) noexcept
        {
            return (style & WS_POPUP) != 0 && (style & WS_CAPTION) == 0;
        }

        // ---------------------------------------------------------------------
        // Backend class (methods: camelCase, members: m_)
        // ---------------------------------------------------------------------
        class BackendWin32 final : public PlatformBackend
        {
        public:
            BackendWin32() noexcept = default;
            ~BackendWin32() override { shutdown(); }

            bool init(const WindowConfig& config) override;
            bool createWindow(const WindowConfig& config) override;
            void pollEvents(InputSystem& input) override;
            void swapBuffers() override;
            void setTitle(std::string_view title) override;
            [[nodiscard]] ivec2 windowSize() const noexcept override;
            [[nodiscard]] ivec2 framebufferSize() const noexcept override;
            [[nodiscard]] bool shouldClose() const noexcept override;

            [[nodiscard]] ivec2 screenSize() const noexcept override;
            [[nodiscard]] bool getWindowState(WindowAttrib attrib) const noexcept override;
            [[nodiscard]] i32 getWindowAttribute(WindowAttrib attrib) const noexcept override;
            void setWindowState(WindowAttrib attrib, bool value) override;
            void showWindow() override;
            void hideWindow() override;
            void focusWindow() override;
            void iconifyWindow() override;
            void maximizeWindow() override;
            void restoreWindow() override;
            void requestAttention() override;
            void setWindowPosition(ivec2 position) override;
            [[nodiscard]] ivec2 windowPosition() const noexcept override;
            void setWindowSize(ivec2 size) override;
            void setWindowSizeLimits(ivec2 minimum, ivec2 maximum) override;
            void setWindowOpacity(f32 opacity) override;
            [[nodiscard]] f32 windowOpacity() const noexcept override;
            [[nodiscard]] vec2 contentScale() const noexcept override;
            void setClipboardText(std::string_view text) override;
            [[nodiscard]] std::string clipboardText() const override;
            [[nodiscard]] NativeHandle nativeHandle() const noexcept override;

            [[nodiscard]] gl::ProcResolver glResolver() noexcept override;
            bool openForceFeedback(i32 device) override;
            [[nodiscard]] bool supportsForceEffect(i32 device, ForceEffect effect) const noexcept override;
            bool playRumble(i32 device, f32 low, f32 high, f32 seconds) override;
            void stopRumble(i32 device) noexcept override;
            void closeForceFeedback(i32 device) noexcept override;
            void shutdown() noexcept override;

            // Called from WndProc: buffer events until they are polled.
            void queueKey(Key key, bool down) noexcept;
            void queueCharKey(u32 character) noexcept;
            void queueVirtualKeyUp(u32 virtualKey, LPARAM lParam) noexcept;
            void queueMouseButton(MouseButton button, bool down) noexcept;
            void queueMouseMove(i32 x, i32 y) noexcept;
            void queueWheel(i32 delta) noexcept;
            void noteClose() noexcept;
            void noteSize(i32 width, i32 height) noexcept;
            void noteFocus(bool focused) noexcept;
            void noteDestroy() noexcept;
            void noteHover(bool hovering) noexcept;
            void applySizeLimits(MINMAXINFO& limits) const noexcept;
            bool addJoystickDevice(LPCDIDEVICEINSTANCEW instance, i32 slot) noexcept;

        private:
            bool initializeCore(const WindowConfig& config) noexcept;
            bool registerWindowClass() noexcept;
            bool createProbeContext() noexcept;
            void destroyProbeContext() noexcept;
            void loadExtensionProcs() noexcept;
            bool setupPixelFormat(const WindowConfig& config) noexcept;
            bool createGlContext(const WindowConfig& config) noexcept;
            void setFullscreen(bool enable) noexcept;
            void initXInput() noexcept;
            void initDirectInput() noexcept;
            bool validDevice(i32 device) const noexcept;
            void pushEvent(const QueuedEvent& event) noexcept;
            void drainEvents(InputSystem& input) noexcept;
            void updateGamepads(InputSystem& input) noexcept;
            void updateJoysticks(InputSystem& input) noexcept;
            void updateRumble() noexcept;
            IDirectInputEffect* createRumbleEffect(DirectJoystick& joy) noexcept;

            HINSTANCE m_hInstance{nullptr};
            ATOM m_windowClass{0};
            bool m_classOwned{false};
            HWND m_hwnd{nullptr};
            HWND m_probeHwnd{nullptr};
            HDC m_dc{nullptr};
            HDC m_probeDc{nullptr};
            HGLRC m_context{nullptr};
            HGLRC m_probeContext{nullptr};
            bool m_coreInitialized{false};
            bool m_shutdownDone{false};
            bool m_shouldClose{false};
            bool m_windowDestroyed{false};
            bool m_hasFocus{true};
            bool m_hovered{false};
            bool m_mouseTracked{false};
            ivec2 m_position{0, 0};
            ivec2 m_minSize{0, 0};
            ivec2 m_maxSize{0, 0};
            f32 m_opacity{1.0f};
            RECT m_fullscreenRestoreRect{};
            bool m_fullscreenRectValid{false};
            std::string m_clipboardText;
            ivec2 m_windowSize{0, 0};
            ivec2 m_framebufferSize{0, 0};
            WindowConfig m_config{};

            WglChoosePixelFormatFn m_choosePixelFormat{nullptr};
            WglCreateContextAttribsFn m_createContextAttribs{nullptr};
            WglSwapIntervalFn m_swapInterval{nullptr};

            HMODULE m_xinputModule{nullptr};
            XInputGetStateFn m_xinputGetState{nullptr};
            XInputSetStateFn m_xinputSetState{nullptr};

            IDirectInput8W* m_directInput{nullptr};
            std::array<DirectJoystick, static_cast<usize>(kJoystickSlots)> m_joysticks{};
            std::array<ForceSlot, static_cast<usize>(kForceDeviceCount)> m_forceSlots{};

            std::vector<QueuedEvent> m_events;
            std::mutex m_eventMutex;
            std::array<bool, static_cast<usize>(Key::Count)> m_pressedKeys{};
        };

        // Exactly one window per process; WndProc routes through this handle.
        BackendWin32* g_pActiveBackend = nullptr;

        // ---------------------------------------------------------------------
        // Free callbacks (PascalCase)
        // ---------------------------------------------------------------------
        LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
        {
            BackendWin32* backend = g_pActiveBackend;
            switch (message)
            {
                case WM_CLOSE:
                    if (backend)
                    {
                        backend->noteClose();
                    }
                    DestroyWindow(hwnd);
                    return 0;

                case WM_DESTROY:
                    if (backend)
                    {
                        backend->noteDestroy();
                    }
                    PostQuitMessage(0);
                    return 0;

                case WM_KEYDOWN:
                    if (backend)
                    {
                        backend->queueKey(MapWin32VirtualKey(NormalizeVirtualKey(
                            static_cast<u32>(wParam), lParam)), true);
                    }
                    return 0;

                case WM_SYSKEYDOWN:
                    if (backend)
                    {
                        backend->queueKey(MapWin32VirtualKey(NormalizeVirtualKey(
                            static_cast<u32>(wParam), lParam)), true);
                    }
                    return DefWindowProcW(hwnd, message, wParam, lParam);

                case WM_KEYUP:
                    if (backend)
                    {
                        backend->queueVirtualKeyUp(static_cast<u32>(wParam), lParam);
                    }
                    return 0;

                case WM_SYSKEYUP:
                    if (backend)
                    {
                        backend->queueVirtualKeyUp(static_cast<u32>(wParam), lParam);
                    }
                    return DefWindowProcW(hwnd, message, wParam, lParam);

                case WM_CHAR:
                    if (backend)
                    {
                        backend->queueCharKey(static_cast<u32>(wParam));
                    }
                    return 0;

                case WM_MOUSEMOVE:
                    if (backend)
                    {
                        backend->queueMouseMove(MouseX(lParam), MouseY(lParam));
                        backend->noteHover(true);
                    }
                    return 0;

                case WM_MOUSELEAVE:
                    if (backend) { backend->noteHover(false); }
                    return 0;

                case WM_LBUTTONDOWN:
                    if (backend) { backend->queueMouseButton(MouseButton::Left, true); }
                    return 0;
                case WM_LBUTTONUP:
                    if (backend) { backend->queueMouseButton(MouseButton::Left, false); }
                    return 0;
                case WM_RBUTTONDOWN:
                    if (backend) { backend->queueMouseButton(MouseButton::Right, true); }
                    return 0;
                case WM_RBUTTONUP:
                    if (backend) { backend->queueMouseButton(MouseButton::Right, false); }
                    return 0;
                case WM_MBUTTONDOWN:
                    if (backend) { backend->queueMouseButton(MouseButton::Middle, true); }
                    return 0;
                case WM_MBUTTONUP:
                    if (backend) { backend->queueMouseButton(MouseButton::Middle, false); }
                    return 0;
                case WM_XBUTTONDOWN:
                    if (backend)
                    {
                        backend->queueMouseButton(GET_XBUTTON_WPARAM(wParam) == XBUTTON1
                                                      ? MouseButton::X1 : MouseButton::X2, true);
                    }
                    return TRUE;
                case WM_XBUTTONUP:
                    if (backend)
                    {
                        backend->queueMouseButton(GET_XBUTTON_WPARAM(wParam) == XBUTTON1
                                                      ? MouseButton::X1 : MouseButton::X2, false);
                    }
                    return TRUE;

                case WM_MOUSEWHEEL:
                    if (backend)
                    {
                        // Only one frame: the value is injected exclusively here;
                        // snapshot() resets wheelDelta() at the beginning of every frame.
                        backend->queueWheel(GET_WHEEL_DELTA_WPARAM(wParam));
                    }
                    return 0;

                case WM_SIZE:
                    if (backend)
                    {
                        backend->noteSize(LOWORD(lParam), HIWORD(lParam));
                    }
                    return 0;

                case WM_GETMINMAXINFO:
                    if (backend) { backend->applySizeLimits(*reinterpret_cast<MINMAXINFO*>(lParam)); }
                    return 0;

                case WM_SETFOCUS:
                    if (backend) { backend->noteFocus(true); }
                    return 0;

                case WM_KILLFOCUS:
                    if (backend) { backend->noteFocus(false); }
                    return 0;

                default:
                    return DefWindowProcW(hwnd, message, wParam, lParam);
            }
        }

        BOOL CALLBACK EnumAxesCallback(LPCDIDEVICEOBJECTINSTANCEW, LPVOID context)
        {
            auto* device = static_cast<IDirectInputDevice8W*>(context);
            if (device != nullptr)
            {
                DIPROPRANGE range{};
                range.diph.dwSize = sizeof(range);
                range.diph.dwHeaderSize = sizeof(DIPROPHEADER);
                range.diph.dwObj = 0;
                range.diph.dwHow = DIPH_DEVICE;
                range.lMin = -static_cast<LONG>(kDefaultAxisMinimum);
                range.lMax = static_cast<LONG>(kDefaultAxisMinimum);
                device->SetProperty(DIPROP_RANGE, &range.diph);
            }
            return DIENUM_CONTINUE;
        }

        BOOL CALLBACK EnumEffectsCallback(LPCDIEFFECTINFOW info, LPVOID context)
        {
            auto* joy = static_cast<DirectJoystick*>(context);
            if (info == nullptr || joy == nullptr)
            {
                return DIENUM_CONTINUE;
            }
            const DWORD effectType = DIEFT_GETTYPE(info->dwEffType);
            if (IsEqualGuid(info->guid, SGL_GUID_Rumble))
            {
                joy->supportsRumble = true;
                joy->rumbleGuid = info->guid;
            }
            else if (IsEqualGuid(info->guid, GUID_ConstantForce))
            {
                joy->supportsConstant = true;
                joy->constantGuid = info->guid;
            }
            else if (IsEqualGuid(info->guid, GUID_Sine))
            {
                joy->supportsPeriodic = true;
                joy->periodicGuid = info->guid;
            }
            else if (IsEqualGuid(info->guid, GUID_Spring))
            {
                joy->supportsSpring = true;
                joy->springGuid = info->guid;
            }
            else if (effectType == DIEFT_PERIODIC)
            {
                // Vendor-specific periodic effects count as a rumble substitute.
                joy->supportsPeriodic = true;
                joy->periodicGuid = info->guid;
            }
            else if (effectType == DIEFT_CONSTANTFORCE)
            {
                joy->supportsConstant = true;
                joy->constantGuid = info->guid;
            }
            else if (effectType == DIEFT_CONDITION)
            {
                joy->supportsSpring = true;
                joy->springGuid = info->guid;
            }
            return DIENUM_CONTINUE;
        }

        struct EnumDeviceContext
        {
            BackendWin32* backend{nullptr};
            i32 next{0};
        };

        BOOL CALLBACK EnumJoysticksCallback(LPCDIDEVICEINSTANCEW instance, LPVOID context)
        {
            auto* ctx = static_cast<EnumDeviceContext*>(context);
            if (ctx == nullptr || ctx->backend == nullptr || ctx->next >= kJoystickSlots ||
                instance == nullptr)
            {
                return DIENUM_CONTINUE;
            }
            BackendWin32* backend = ctx->backend;
            if (backend == nullptr)
            {
                return DIENUM_CONTINUE;
            }
            if (backend->addJoystickDevice(instance, ctx->next))
            {
                ++ctx->next;
            }
            return DIENUM_CONTINUE;
        }

        void* ResolveGlProc(const char* name) noexcept
        {
            if (name == nullptr || *name == '\0')
            {
                return nullptr;
            }
            void* proc = wglGetProcAddress(name);
            if (IsValidGlProc(proc))
            {
                return proc;
            }
            // wglGetProcAddress often does not return OpenGL 1.1 base functions.
            HMODULE module = GetModuleHandleW(L"opengl32.dll");
            if (module == nullptr)
            {
                module = LoadLibraryW(L"opengl32.dll");
            }
            if (module == nullptr)
            {
                return nullptr;
            }
            return reinterpret_cast<void*>(GetProcAddress(module, name));
        }
    } // namespace

    // -------------------------------------------------------------------------
    // Backend method implementations
    // -------------------------------------------------------------------------

    bool BackendWin32::init(const WindowConfig& config)
    {
        if (m_shutdownDone)
        {
            SGL_LOG_ERROR("Backend has already been shut down");
            return false;
        }
        m_config = config;
        g_pActiveBackend = this;
        if (!initializeCore(config))
        {
            return false;
        }
        return createWindow(config);
    }

    bool BackendWin32::initializeCore(const WindowConfig& config) noexcept
    {
        (void)config;
        if (m_coreInitialized)
        {
            return true;
        }
        m_hInstance = GetModuleHandleW(nullptr);
        if (m_hInstance == nullptr)
        {
            SGL_LOG_ERROR("Could not obtain module handle");
            return false;
        }
        if (!registerWindowClass())
        {
            return false;
        }
        if (!createProbeContext())
        {
            return false;
        }
        loadExtensionProcs();
        destroyProbeContext();
        initXInput();
        m_coreInitialized = true;
        return true;
    }

    bool BackendWin32::registerWindowClass() noexcept
    {
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.style = CS_HREDRAW | CS_VREDRAW;
        windowClass.lpfnWndProc = &WndProc;
        windowClass.hInstance = m_hInstance;
        windowClass.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); // IDC_ARROW as wide resource
        windowClass.lpszClassName = kWindowClassName;
        m_windowClass = RegisterClassExW(&windowClass);
        if (m_windowClass == 0)
        {
            const DWORD error = GetLastError();
            if (error == ERROR_CLASS_ALREADY_EXISTS)
            {
                SGL_LOG_DEBUG("Window class was already registered");
                m_classOwned = false;
                return true;
            }
            SGL_LOG_ERROR("Could not register window class (error {})", error);
            return false;
        }
        m_classOwned = true;
        return true;
    }

    bool BackendWin32::createProbeContext() noexcept
    {
        // Temporary window: only to be able to query wglGetProcAddress and the WGL
        // extensions at all.
        m_probeHwnd = CreateWindowExW(0, kWindowClassName, L"SGL Probe", WS_OVERLAPPEDWINDOW,
                                      0, 0, 32, 32, nullptr, nullptr, m_hInstance, nullptr);
        if (m_probeHwnd == nullptr)
        {
            SGL_LOG_ERROR("Could not create helper window for WGL");
            return false;
        }
        m_probeDc = GetDC(m_probeHwnd);
        if (m_probeDc == nullptr)
        {
            SGL_LOG_ERROR("Device context of the helper window is missing");
            return false;
        }
        PIXELFORMATDESCRIPTOR pfd{};
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cDepthBits = 24;
        pfd.cStencilBits = 8;
        pfd.iLayerType = PFD_MAIN_PLANE;
        const int format = ChoosePixelFormat(m_probeDc, &pfd);
        if (format == 0 || !SetPixelFormat(m_probeDc, format, &pfd))
        {
            SGL_LOG_ERROR("Could not set pixel format of the helper window");
            return false;
        }
        m_probeContext = wglCreateContext(m_probeDc);
        if (m_probeContext == nullptr || !wglMakeCurrent(m_probeDc, m_probeContext))
        {
            SGL_LOG_ERROR("Could not activate helper OpenGL context");
            return false;
        }
        return true;
    }

    void BackendWin32::destroyProbeContext() noexcept
    {
        if (m_probeContext != nullptr)
        {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(m_probeContext);
            m_probeContext = nullptr;
        }
        if (m_probeDc != nullptr)
        {
            ReleaseDC(m_probeHwnd, m_probeDc);
            m_probeDc = nullptr;
        }
        if (m_probeHwnd != nullptr)
        {
            DestroyWindow(m_probeHwnd);
            m_probeHwnd = nullptr;
        }
    }

    void BackendWin32::loadExtensionProcs() noexcept
    {
        m_choosePixelFormat = reinterpret_cast<WglChoosePixelFormatFn>(
            wglGetProcAddress("wglChoosePixelFormatARB"));
        m_createContextAttribs = reinterpret_cast<WglCreateContextAttribsFn>(
            wglGetProcAddress("wglCreateContextAttribsARB"));
        m_swapInterval = reinterpret_cast<WglSwapIntervalFn>(
            wglGetProcAddress("wglSwapIntervalEXT"));
        SGL_LOG_DEBUG("WGL: pixel format {}, context attributes {}, swap interval {}",
                      m_choosePixelFormat ? "available" : "missing",
                      m_createContextAttribs ? "available" : "missing",
                      m_swapInterval ? "available" : "missing");
    }

    bool BackendWin32::createWindow(const WindowConfig& config)
    {
        if (m_shutdownDone)
        {
            return false;
        }
        if (m_hwnd != nullptr)
        {
            SGL_LOG_DEBUG("Window already exists");
            return true;
        }
        if (!initializeCore(config))
        {
            return false;
        }
        m_config = config;
        g_pActiveBackend = this;

        const bool fullscreen = config.fullscreen;
        DWORD style = WS_OVERLAPPEDWINDOW;
        if (fullscreen)
        {
            style = WS_POPUP;
        }
        else if (!config.resizable)
        {
            style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        }

        i32 width = config.width;
        i32 height = config.height;
        if (!fullscreen)
        {
            RECT rect{0, 0, config.width, config.height};
            AdjustWindowRectEx(&rect, style, FALSE, 0);
            width = rect.right - rect.left;
            height = rect.bottom - rect.top;
        }

        const std::wstring title = Utf8ToWide(config.title);
        m_hwnd = CreateWindowExW(0, kWindowClassName, title.c_str(), style,
                                 fullscreen ? 0 : CW_USEDEFAULT, fullscreen ? 0 : CW_USEDEFAULT,
                                 width, height, nullptr, nullptr, m_hInstance, nullptr);
        if (m_hwnd == nullptr)
        {
            SGL_LOG_ERROR("Could not create window (error {})", GetLastError());
            return false;
        }
        m_windowSize = {config.width, config.height};
        m_framebufferSize = m_windowSize;

        if (!setupPixelFormat(config) || !createGlContext(config))
        {
            return false;
        }

        initDirectInput();
        ShowWindow(m_hwnd, SW_SHOW);
        UpdateWindow(m_hwnd);
        SGL_LOG_INFO("Created window {}x{}", config.width, config.height);
        return true;
    }

    bool BackendWin32::setupPixelFormat(const WindowConfig& config) noexcept
    {
        m_dc = GetDC(m_hwnd);
        if (m_dc == nullptr)
        {
            SGL_LOG_ERROR("Device context of the window is missing");
            return false;
        }
        PIXELFORMATDESCRIPTOR pfd{};
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cDepthBits = 24;
        pfd.cStencilBits = 8;
        pfd.iLayerType = PFD_MAIN_PLANE;

        int format = 0;
        if (m_choosePixelFormat != nullptr)
        {
            const i32 samples = std::max(0, config.samples);
            const int attribute[] = {
                kWglDrawToWindowArb, TRUE,
                kWglSupportOpenGLArb, TRUE,
                kWglDoubleBufferArb, TRUE,
                kWglPixelTypeArb, kWglTypeRgbaArb,
                kWglColorBitsArb, 32,
                kWglDepthBitsArb, 24,
                kWglStencilBitsArb, 8,
                kWglSampleBuffersArb, samples > 0 ? 1 : 0,
                kWglSamplesArb, samples,
                0, 0
            };
            UINT count = 0;
            if (!m_choosePixelFormat(m_dc, attribute, nullptr, 1, &format, &count) || format == 0)
            {
                SGL_LOG_WARNING("WGL pixel format with {} samples not found, using fallback",
                                samples);
                format = 0;
            }
        }
        if (format == 0)
        {
            format = ChoosePixelFormat(m_dc, &pfd);
        }
        if (format == 0 || !SetPixelFormat(m_dc, format, &pfd))
        {
            SGL_LOG_ERROR("Could not set pixel format (error {})", GetLastError());
            return false;
        }
        return true;
    }

    bool BackendWin32::createGlContext(const WindowConfig& config) noexcept
    {
        constexpr GlVersion kMaxVersion{4, 6};
        GlVersion start = ResolveVersion(config.glVersion, config.profile, kMaxVersion);
        if (start.major <= 0)
        {
            start = config.profile == GlProfile::Core ? GlVersion{3, 2} : GlVersion{2, 1};
        }

        if (m_createContextAttribs != nullptr)
        {
            for (i32 major = start.major; major >= 2; --major)
            {
                if (config.profile == GlProfile::Core && major < 3)
                {
                    break;
                }
                const i32 highestMinor = major == start.major ? start.minor : 9;
                for (i32 minor = highestMinor; minor >= 0; --minor)
                {
                    if (config.profile == GlProfile::Core && major == 3 && minor < 2)
                    {
                        continue;
                    }
                    if (config.profile == GlProfile::Compatibility && major == 2 && minor < 1)
                    {
                        continue;
                    }
                    std::array<int, 12> attribute{};
                    usize n = 0;
                    attribute[n++] = kWglContextMajorVersionArb;
                    attribute[n++] = major;
                    attribute[n++] = kWglContextMinorVersionArb;
                    attribute[n++] = minor;
                    if (major >= 3 && minor >= 2)
                    {
                        attribute[n++] = kWglContextProfileMaskArb;
                        attribute[n++] = config.profile == GlProfile::Core
                                             ? kWglContextCoreProfileBitArb
                                             : kWglContextCompatibilityProfileBitArb;
                    }
                    if (config.debugContext)
                    {
                        attribute[n++] = kWglContextFlagsArb;
                        attribute[n++] = kWglContextDebugBitArb;
                    }
                    attribute[n] = 0;

                    HGLRC context = m_createContextAttribs(m_dc, nullptr, attribute.data());
                    if (context != nullptr)
                    {
                        m_context = context;
                        SGL_LOG_INFO("Created OpenGL context {}.{} ({})", major, minor,
                                     config.profile == GlProfile::Core ? "Core" : "Compatibility");
                        if (wglMakeCurrent(m_dc, m_context))
                        {
                            if (m_swapInterval != nullptr)
                            {
                                m_swapInterval(config.vsync ? 1 : 0);
                            }
                            return true;
                        }
                        SGL_LOG_ERROR("Could not activate OpenGL context");
                        wglDeleteContext(m_context);
                        m_context = nullptr;
                        return false;
                    }
                }
            }
            SGL_LOG_WARNING("No attribute-based OpenGL context available, using fallback");
        }
        m_context = wglCreateContext(m_dc);
        if (m_context == nullptr || !wglMakeCurrent(m_dc, m_context))
        {
            SGL_LOG_ERROR("Could not create fallback OpenGL context");
            return false;
        }
        if (m_swapInterval != nullptr)
        {
            m_swapInterval(config.vsync ? 1 : 0);
        }
        SGL_LOG_INFO("Created fallback OpenGL context");
        return true;
    }

    void BackendWin32::initXInput() noexcept
    {
        m_xinputModule = LoadLibraryW(L"xinput1_4.dll");
        if (m_xinputModule == nullptr)
        {
            SGL_LOG_WARNING("xinput1_4.dll missing, trying xinput9_1_0.dll");
            m_xinputModule = LoadLibraryW(L"xinput9_1_0.dll");
        }
        if (m_xinputModule == nullptr)
        {
            SGL_LOG_WARNING("XInput unavailable - gamepads remain disconnected");
            return;
        }
        m_xinputGetState = reinterpret_cast<XInputGetStateFn>(
            GetProcAddress(m_xinputModule, "XInputGetState"));
        m_xinputSetState = reinterpret_cast<XInputSetStateFn>(
            GetProcAddress(m_xinputModule, "XInputSetState"));
        if (m_xinputGetState == nullptr || m_xinputSetState == nullptr)
        {
            SGL_LOG_WARNING("XInput functions missing - gamepads remain disconnected");
            FreeLibrary(m_xinputModule);
            m_xinputModule = nullptr;
            m_xinputGetState = nullptr;
            m_xinputSetState = nullptr;
            return;
        }
        SGL_LOG_INFO("XInput loaded");
    }

    void BackendWin32::initDirectInput() noexcept
    {
        if (m_directInput != nullptr || m_hwnd == nullptr)
        {
            return;
        }
        const HRESULT hr = DirectInput8Create(m_hInstance, DIRECTINPUT_VERSION,
                                              IID_IDirectInput8W,
                                              reinterpret_cast<void**>(&m_directInput), nullptr);
        if (FAILED(hr) || m_directInput == nullptr)
        {
            SGL_LOG_WARNING("Could not initialize DirectInput8 (HRESULT {})", hr);
            m_directInput = nullptr;
            return;
        }
        // Enumeration creates the devices directly so that the order of resources
        // stays unambiguous (see EnumJoysticksCallback).
        EnumDeviceContext context{this, 0};
        m_directInput->EnumDevices(DI8DEVCLASS_GAMECTRL, &EnumJoysticksCallback, &context,
                                   DIEDFL_ATTACHEDONLY);
    }

    bool BackendWin32::addJoystickDevice(LPCDIDEVICEINSTANCEW instance, i32 slot) noexcept
    {
        if (instance == nullptr || slot < 0 || slot >= kJoystickSlots ||
            m_directInput == nullptr || m_hwnd == nullptr)
        {
            return false;
        }
        IDirectInputDevice8W* device = nullptr;
        if (FAILED(m_directInput->CreateDevice(instance->guidInstance, &device, nullptr)) ||
            device == nullptr)
        {
            return false;
        }
        DirectJoystick& joy = m_joysticks[static_cast<usize>(slot)];
        if (FAILED(device->SetDataFormat(&c_dfDIJoystick2)) ||
            FAILED(device->SetCooperativeLevel(m_hwnd, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND)))
        {
            device->Release();
            return false;
        }
        device->EnumObjects(&EnumAxesCallback, device, DIDFT_AXIS);
        DIDEVCAPS caps{};
        caps.dwSize = sizeof(caps);
        if (SUCCEEDED(device->GetCapabilities(&caps)))
        {
            joy.hasForceFeedback = (caps.dwFlags & DIDC_FORCEFEEDBACK) != 0;
        }
        device->EnumEffects(&EnumEffectsCallback, &joy, DIEFT_ALL);
        joy.device = device;
        joy.instanceGuid = instance->guidInstance;
        const std::string name = WideToUtf8(instance->tszProductName);
        std::strncpy(joy.name, name.c_str(), sizeof(joy.name) - 1);
        joy.name[sizeof(joy.name) - 1] = '\0';
        SGL_LOG_DEBUG("Detected DirectInput device {} (force feedback: {})", joy.name,
                      joy.hasForceFeedback ? "yes" : "no");
        return true;
    }

    void BackendWin32::pollEvents(InputSystem& input)
    {
        if (m_hwnd == nullptr || m_windowDestroyed)
        {
            return;
        }
        if (m_directInput == nullptr)
        {
            initDirectInput();
        }
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE) != 0)
        {
            if (msg.message == WM_QUIT)
            {
                m_shouldClose = true;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        drainEvents(input);
        updateGamepads(input);
        updateJoysticks(input);
        updateRumble();
    }

    void BackendWin32::pushEvent(const QueuedEvent& event) noexcept
    {
        std::lock_guard<std::mutex> lock(m_eventMutex);
        if (m_events.size() < kMaxQueuedEvents)
        {
            m_events.push_back(event);
        }
    }

    void BackendWin32::drainEvents(InputSystem& input) noexcept
    {
        std::vector<QueuedEvent> events;
        {
            std::lock_guard<std::mutex> lock(m_eventMutex);
            events.swap(m_events);
        }
        for (const QueuedEvent& event : events)
        {
            switch (event.type)
            {
                case EventType::Key:
                    input.injectKey(static_cast<Key>(event.first), event.down);
                    break;
                case EventType::MouseButton:
                    input.injectMouseButton(static_cast<MouseButton>(event.first), event.down);
                    break;
                case EventType::MouseMove:
                    input.injectMouseMove({event.first, event.second});
                    break;
                case EventType::Wheel:
                    input.injectWheel(static_cast<f32>(event.first) / static_cast<f32>(WHEEL_DELTA));
                    break;
            }
        }
    }

    void BackendWin32::queueKey(Key key, bool down) noexcept
    {
        if (key == Key::Unknown)
        {
            return;
        }
        const auto index = static_cast<usize>(key);
        if (index >= m_pressedKeys.size() || m_pressedKeys[index] == down)
        {
            return;
        }
        m_pressedKeys[index] = down;
        QueuedEvent event{};
        event.type = EventType::Key;
        event.first = static_cast<i32>(key);
        event.down = down;
        pushEvent(event);
    }

    void BackendWin32::queueCharKey(u32 character) noexcept
    {
        if (character >= 256u)
        {
            return; // Special characters >255 have no slot in the Key enum.
        }
        queueKey(MapWin32VirtualKey(character), true);
    }

    void BackendWin32::queueVirtualKeyUp(u32 virtualKey, LPARAM lParam) noexcept
    {
        queueKey(MapWin32VirtualKey(NormalizeVirtualKey(virtualKey, lParam)), false);
        // Also clear pressed states reported via WM_CHAR (OEM keys).
        const UINT character = MapVirtualKeyW(virtualKey, MAPVK_VK_TO_CHAR);
        if (character != 0 && character != 0xFFFFu)
        {
            queueKey(MapWin32VirtualKey(character & 0xFFu), false);
        }
    }

    void BackendWin32::queueMouseButton(MouseButton button, bool down) noexcept
    {
        QueuedEvent event{};
        event.type = EventType::MouseButton;
        event.first = static_cast<i32>(button);
        event.down = down;
        pushEvent(event);
    }

    void BackendWin32::queueMouseMove(i32 x, i32 y) noexcept
    {
        QueuedEvent event{};
        event.type = EventType::MouseMove;
        event.first = x;
        event.second = y;
        pushEvent(event);
    }

    void BackendWin32::queueWheel(i32 delta) noexcept
    {
        QueuedEvent event{};
        event.type = EventType::Wheel;
        event.first = delta;
        pushEvent(event);
    }

    void BackendWin32::noteClose() noexcept
    {
        m_shouldClose = true;
    }

    void BackendWin32::noteSize(i32 width, i32 height) noexcept
    {
        m_windowSize = {width, height};
        m_framebufferSize = {width, height};
    }

    void BackendWin32::noteFocus(bool focused) noexcept
    {
        m_hasFocus = focused;
        if (!focused)
        {
            // Otherwise keys become "stuck" on focus loss.
            for (usize i = 0; i < m_pressedKeys.size(); ++i)
            {
                if (m_pressedKeys[i])
                {
                    queueKey(static_cast<Key>(i), false);
                }
            }
        }
    }

    void BackendWin32::noteHover(bool hovering) noexcept
    {
        m_hovered = hovering;
        if (hovering && !m_mouseTracked && m_hwnd != nullptr)
        {
            TRACKMOUSEEVENT tracking{};
            tracking.cbSize = sizeof(tracking);
            tracking.dwFlags = TME_LEAVE;
            tracking.hwndTrack = m_hwnd;
            m_mouseTracked = TrackMouseEvent(&tracking) != FALSE;
        }
        if (!hovering)
        {
            m_mouseTracked = false;
        }
    }

    void BackendWin32::noteDestroy() noexcept
    {
        m_shouldClose = true;
        m_windowDestroyed = true;
    }

    void BackendWin32::applySizeLimits(MINMAXINFO& limits) const noexcept
    {
        if (m_hwnd == nullptr)
        {
            return;
        }
        const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_STYLE));
        const DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE));
        if (m_minSize.x > 0 || m_minSize.y > 0)
        {
            RECT rect{0, 0, m_minSize.x, m_minSize.y};
            AdjustWindowRectEx(&rect, style, FALSE, exStyle);
            limits.ptMinTrackSize.x = std::max(limits.ptMinTrackSize.x, rect.right - rect.left);
            limits.ptMinTrackSize.y = std::max(limits.ptMinTrackSize.y, rect.bottom - rect.top);
        }
        if (m_maxSize.x > 0 || m_maxSize.y > 0)
        {
            RECT rect{0, 0, m_maxSize.x, m_maxSize.y};
            AdjustWindowRectEx(&rect, style, FALSE, exStyle);
            limits.ptMaxTrackSize.x = std::min(limits.ptMaxTrackSize.x, rect.right - rect.left);
            limits.ptMaxTrackSize.y = std::min(limits.ptMaxTrackSize.y, rect.bottom - rect.top);
        }
    }

    void BackendWin32::updateGamepads(InputSystem& input) noexcept
    {
        for (i32 slot = 0; slot < kGamepadSlots; ++slot)
        {
            GamepadState& state = input.gamepad(slot);
            state = GamepadState{};
            if (m_xinputGetState == nullptr)
            {
                continue;
            }
            XINPUT_STATE raw{};
            if (m_xinputGetState(static_cast<DWORD>(slot), &raw) != ERROR_SUCCESS)
            {
                continue;
            }
            state.connected = true;
            const std::string name = std::format("XInput Gamepad {}", slot);
            std::strncpy(state.name, name.c_str(), sizeof(state.name) - 1);

            const XINPUT_GAMEPAD& pad = raw.Gamepad;
            state.axes[static_cast<usize>(GamepadAxis::LeftX)] =
                ApplyStickDeadzone(pad.sThumbLX, kXinputStickLeftDeadzone);
            state.axes[static_cast<usize>(GamepadAxis::LeftY)] =
                ApplyStickDeadzone(pad.sThumbLY, kXinputStickLeftDeadzone);
            state.axes[static_cast<usize>(GamepadAxis::RightX)] =
                ApplyStickDeadzone(pad.sThumbRX, kXinputStickRightDeadzone);
            state.axes[static_cast<usize>(GamepadAxis::RightY)] =
                ApplyStickDeadzone(pad.sThumbRY, kXinputStickRightDeadzone);
            state.axes[static_cast<usize>(GamepadAxis::LeftTrigger)] =
                ApplyTriggerDeadzone(pad.bLeftTrigger);
            state.axes[static_cast<usize>(GamepadAxis::RightTrigger)] =
                ApplyTriggerDeadzone(pad.bRightTrigger);

            const u16 buttons = pad.wButtons;
            struct ButtonMap
            {
                GamepadButton target;
                u16 bit;
            };
            constexpr std::array<ButtonMap, 15> kButtonMap{{
                {GamepadButton::A, XINPUT_GAMEPAD_A},
                {GamepadButton::B, XINPUT_GAMEPAD_B},
                {GamepadButton::X, XINPUT_GAMEPAD_X},
                {GamepadButton::Y, XINPUT_GAMEPAD_Y},
                {GamepadButton::Back, XINPUT_GAMEPAD_BACK},
                {GamepadButton::Start, XINPUT_GAMEPAD_START},
                {GamepadButton::Guide, kXinputGuideBit},
                {GamepadButton::LeftStick, XINPUT_GAMEPAD_LEFT_THUMB},
                {GamepadButton::RightStick, XINPUT_GAMEPAD_RIGHT_THUMB},
                {GamepadButton::LeftShoulder, XINPUT_GAMEPAD_LEFT_SHOULDER},
                {GamepadButton::RightShoulder, XINPUT_GAMEPAD_RIGHT_SHOULDER},
                {GamepadButton::DPadUp, XINPUT_GAMEPAD_DPAD_UP},
                {GamepadButton::DPadRight, XINPUT_GAMEPAD_DPAD_RIGHT},
                {GamepadButton::DPadDown, XINPUT_GAMEPAD_DPAD_DOWN},
                {GamepadButton::DPadLeft, XINPUT_GAMEPAD_DPAD_LEFT}
            }};
            for (const ButtonMap& entry : kButtonMap)
            {
                state.buttons[static_cast<usize>(entry.target)] =
                    (buttons & entry.bit) != 0;
            }
        }
    }

    void BackendWin32::updateJoysticks(InputSystem& input) noexcept
    {
        for (i32 slot = 0; slot < kJoystickSlots; ++slot)
        {
            DirectJoystick& joy = m_joysticks[static_cast<usize>(slot)];
            JoystickState& state = input.joystick(slot);
            state = JoystickState{};
            if (joy.device == nullptr)
            {
                continue;
            }
            DIJOYSTATE2 raw{};
            HRESULT hr = joy.device->Poll();
            if (hr == DIERR_INPUTLOST || hr == DIERR_NOTACQUIRED)
            {
                joy.device->Acquire();
                hr = joy.device->Poll();
            }
            if (FAILED(hr) ||
                FAILED(joy.device->GetDeviceState(sizeof(raw), &raw)))
            {
                joy.device->Acquire();
                if (FAILED(joy.device->GetDeviceState(sizeof(raw), &raw)))
                {
                    continue;
                }
            }
            state.connected = true;
            std::strncpy(state.name, joy.name, sizeof(state.name) - 1);

            const i32 rawAxes[8] = {raw.lX, raw.lY, raw.lZ, raw.lRx,
                                      raw.lRy, raw.lRz, raw.rglSlider[0], raw.rglSlider[1]};
            for (usize i = 0; i < 8; ++i)
            {
                state.axes[i] = NormalizeAxis(rawAxes[i]);
            }
            for (usize i = 0; i < state.buttons.size(); ++i)
            {
                state.buttons[i] = raw.rgbButtons[i] != 0;
            }
            state.hats[0] = MapPovToHat(raw.rgdwPOV[0]);
            state.hats[1] = MapPovToHat(raw.rgdwPOV[1]);
        }
    }

    void BackendWin32::updateRumble() noexcept
    {
        const auto now = std::chrono::steady_clock::now();
        for (i32 device = 0; device < kForceDeviceCount; ++device)
        {
            ForceSlot& slot = m_forceSlots[static_cast<usize>(device)];
            if (slot.opened && slot.active && now >= slot.until)
            {
                stopRumble(device);
            }
        }
    }

    IDirectInputEffect* BackendWin32::createRumbleEffect(DirectJoystick& joy) noexcept
    {
        if (joy.device == nullptr)
        {
            return nullptr;
        }
        const GUID empty{};
        GUID guid = empty;
        bool periodic = false;
        if (joy.supportsRumble)
        {
            guid = joy.rumbleGuid;
        }
        else if (joy.supportsPeriodic)
        {
            guid = joy.periodicGuid;
            periodic = true;
        }
        else if (joy.supportsConstant)
        {
            guid = joy.constantGuid;
        }
        else if (joy.supportsSpring)
        {
            guid = joy.springGuid;
        }
        else
        {
            return nullptr;
        }
        if (IsEqualGuid(guid, empty))
        {
            // Use SGL_GUID_Rumble / GUID_Sine as the default if EnumEffects reported
            // only the type rather than a GUID.
            if (joy.supportsRumble)
            {
                guid = SGL_GUID_Rumble;
            }
            else if (joy.supportsPeriodic)
            {
                guid = GUID_Sine;
            }
            else if (joy.supportsConstant)
            {
                guid = GUID_ConstantForce;
            }
            else
            {
                guid = GUID_Spring;
            }
        }

        DIEFFECT parameter{};
        parameter.dwSize = sizeof(parameter);
        parameter.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
        parameter.dwDuration = INFINITE;
        parameter.dwSamplePeriod = 0;
        parameter.dwGain = DI_FFNOMINALMAX;
        parameter.dwTriggerButton = DIEB_NOTRIGGER;
        parameter.dwTriggerRepeatInterval = 0;

        DWORD axes[2] = {DIJOFS_X, DIJOFS_Y};
        LONG direction[2] = {1, 0};
        parameter.cAxes = 2;
        parameter.rgdwAxes = axes;
        parameter.rglDirection = direction;

        DIPERIODIC periodicParams{};
        periodicParams.dwMagnitude = DI_FFNOMINALMAX / 2;
        periodicParams.dwPeriod = DI_SECONDS / 5;
        DICONSTANTFORCE constantParams{};
        constantParams.lMagnitude = DI_FFNOMINALMAX / 2;
        DICONDITION conditionParams{};
        conditionParams.lPositiveCoefficient = 1000;
        conditionParams.lNegativeCoefficient = 1000;
        conditionParams.dwPositiveSaturation = DI_FFNOMINALMAX;
        conditionParams.dwNegativeSaturation = DI_FFNOMINALMAX;

        periodic = periodic || IsEqualGuid(guid, SGL_GUID_Rumble) ||
                     IsEqualGuid(guid, GUID_Sine);
        if (periodic)
        {
            parameter.cbTypeSpecificParams = sizeof(periodicParams);
            parameter.lpvTypeSpecificParams = &periodicParams;
        }
        else if (IsEqualGuid(guid, GUID_ConstantForce))
        {
            parameter.cbTypeSpecificParams = sizeof(constantParams);
            parameter.lpvTypeSpecificParams = &constantParams;
        }
        else
        {
            parameter.cbTypeSpecificParams = sizeof(conditionParams);
            parameter.lpvTypeSpecificParams = &conditionParams;
        }

        IDirectInputEffect* effect = nullptr;
        const HRESULT hr = joy.device->CreateEffect(guid, &parameter, &effect, nullptr);
        if (FAILED(hr) || effect == nullptr)
        {
            SGL_LOG_DEBUG("Could not create force-feedback effect (HRESULT {})", hr);
            return nullptr;
        }
        return effect;
    }

    bool BackendWin32::validDevice(i32 device) const noexcept
    {
        return device >= 0 && device < kForceDeviceCount;
    }

    bool BackendWin32::openForceFeedback(i32 device)
    {
        if (!validDevice(device))
        {
            return false;
        }
        ForceSlot& slot = m_forceSlots[static_cast<usize>(device)];
        if (slot.opened)
        {
            return true;
        }
        if (device < kGamepadSlots)
        {
            if (m_xinputSetState == nullptr)
            {
                return false;
            }
            slot.xinput = true;
            slot.index = device;
            slot.opened = true;
            return true;
        }

        const i32 joyIndex = device - kGamepadSlots;
        DirectJoystick& joy = m_joysticks[static_cast<usize>(joyIndex)];
        if (joy.device == nullptr || !joy.hasForceFeedback)
        {
            return false;
        }
        IDirectInputEffect* effect = createRumbleEffect(joy);
        if (effect == nullptr)
        {
            return false;
        }
        slot.xinput = false;
        slot.index = joyIndex;
        slot.effect = effect;
        slot.periodicEffect = joy.supportsPeriodic || joy.supportsRumble;
        slot.opened = true;
        return true;
    }

    bool BackendWin32::supportsForceEffect(i32 device, ForceEffect effect) const noexcept
    {
        if (!validDevice(device))
        {
            return false;
        }
        if (device < kGamepadSlots)
        {
            // XInput only supports vibration - Constant, Periodic, and Spring are invalid.
            return effect == ForceEffect::Rumble && m_xinputSetState != nullptr;
        }
        const DirectJoystick& joy = m_joysticks[static_cast<usize>(device - kGamepadSlots)];
        switch (effect)
        {
            case ForceEffect::Rumble: return joy.hasForceFeedback &&
                                            (joy.supportsRumble || joy.supportsPeriodic ||
                                             joy.supportsConstant || joy.supportsSpring);
            case ForceEffect::Constant: return joy.hasForceFeedback && joy.supportsConstant;
            case ForceEffect::Periodic: return joy.hasForceFeedback && joy.supportsPeriodic;
            case ForceEffect::Spring: return joy.hasForceFeedback && joy.supportsSpring;
            case ForceEffect::Count: break;
        }
        return false;
    }

    bool BackendWin32::playRumble(i32 device, f32 low, f32 high, f32 seconds)
    {
        if (!validDevice(device))
        {
            return false;
        }
        if (!openForceFeedback(device))
        {
            return false;
        }
        ForceSlot& slot = m_forceSlots[static_cast<usize>(device)];
        if (seconds <= 0.0f)
        {
            stopRumble(device);
            return true;
        }

        if (slot.xinput)
        {
            XINPUT_VIBRATION vibration{};
            vibration.wLeftMotorSpeed = static_cast<WORD>(
                std::lround(Clamp01(low) * 65535.0f));
            vibration.wRightMotorSpeed = static_cast<WORD>(
                std::lround(Clamp01(high) * 65535.0f));
            if (m_xinputSetState(static_cast<DWORD>(slot.index), &vibration) != ERROR_SUCCESS)
            {
                SGL_LOG_DEBUG("Could not set XInput vibration (device {})", device);
                return false;
            }
        }
        else if (slot.effect != nullptr)
        {
            const f32 strength = Clamp01((low + high) * 0.5f);
            DIEFFECT parameter{};
            parameter.dwSize = sizeof(parameter);
            DWORD axes[2] = {DIJOFS_X, DIJOFS_Y};
            LONG direction[2] = {1, 0};
            parameter.cAxes = 2;
            parameter.rgdwAxes = axes;
            parameter.rglDirection = direction;
            DIPERIODIC periodic{};
            periodic.dwMagnitude = static_cast<DWORD>(
                std::lround(strength * static_cast<f32>(DI_FFNOMINALMAX)));
            periodic.dwPeriod = DI_SECONDS / 5;
            DICONSTANTFORCE constant{};
            constant.lMagnitude = static_cast<LONG>(
                std::lround(strength * static_cast<f32>(DI_FFNOMINALMAX)));
            if (slot.periodicEffect)
            {
                parameter.cbTypeSpecificParams = sizeof(periodic);
                parameter.lpvTypeSpecificParams = &periodic;
            }
            else
            {
                parameter.cbTypeSpecificParams = sizeof(constant);
                parameter.lpvTypeSpecificParams = &constant;
            }
            slot.effect->SetParameters(&parameter, DIEP_TYPESPECIFICPARAMS);
            if (FAILED(slot.effect->Start(1, 0)))
            {
                return false;
            }
        }
        else
        {
            return false;
        }

        slot.active = true;
        slot.until = std::chrono::steady_clock::now() +
                     std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                         std::chrono::duration<f32>(seconds));
        return true;
    }

    void BackendWin32::stopRumble(i32 device) noexcept
    {
        if (!validDevice(device))
        {
            return;
        }
        ForceSlot& slot = m_forceSlots[static_cast<usize>(device)];
        if (!slot.opened)
        {
            return;
        }
        if (slot.xinput)
        {
            if (m_xinputSetState != nullptr)
            {
                XINPUT_VIBRATION still{};
                m_xinputSetState(static_cast<DWORD>(slot.index), &still);
            }
        }
        else if (slot.effect != nullptr)
        {
            slot.effect->Stop();
        }
        slot.active = false;
        slot.until = std::chrono::steady_clock::time_point{};
    }

    void BackendWin32::closeForceFeedback(i32 device) noexcept
    {
        if (!validDevice(device))
        {
            return;
        }
        stopRumble(device);
        ForceSlot& slot = m_forceSlots[static_cast<usize>(device)];
        if (slot.effect != nullptr)
        {
            slot.effect->Release();
            slot.effect = nullptr;
        }
        slot.opened = false;
        slot.xinput = false;
        slot.index = -1;
    }

    void BackendWin32::swapBuffers()
    {
        if (m_dc != nullptr && !m_windowDestroyed)
        {
            SwapBuffers(m_dc);
        }
    }

    void BackendWin32::setTitle(std::string_view title)
    {
        if (m_hwnd == nullptr || title.empty())
        {
            return;
        }
        const std::string source(title);
        const std::wstring wideTitle = Utf8ToWide(source.c_str());
        if (!SetWindowTextW(m_hwnd, wideTitle.c_str()))
        {
            SGL_LOG_WARNING("Could not set window title");
        }
    }

    ivec2 BackendWin32::windowSize() const noexcept
    {
        RECT rect{};
        if (m_hwnd != nullptr && GetClientRect(m_hwnd, &rect) != FALSE)
        {
            return {rect.right - rect.left, rect.bottom - rect.top};
        }
        return m_windowSize;
    }

    ivec2 BackendWin32::framebufferSize() const noexcept
    {
        // With WGL, the framebuffer corresponds to the window's client area.
        return windowSize();
    }

    bool BackendWin32::shouldClose() const noexcept
    {
        return m_shouldClose;
    }

    ivec2 BackendWin32::screenSize() const noexcept
    {
        return {static_cast<i32>(GetSystemMetrics(SM_CXSCREEN)),
                static_cast<i32>(GetSystemMetrics(SM_CYSCREEN))};
    }

    bool BackendWin32::getWindowState(WindowAttrib attrib) const noexcept
    {
        if (m_hwnd == nullptr)
        {
            return attrib == WindowAttrib::AutoIconify || attrib == WindowAttrib::FocusOnShow;
        }
        const LONG_PTR style = GetWindowLongPtrW(m_hwnd, GWL_STYLE);
        switch (attrib)
        {
            case WindowAttrib::Focused:
                return m_hasFocus;
            case WindowAttrib::Iconified:
                return IsIconic(m_hwnd) != FALSE;
            case WindowAttrib::Resizable:
                return (style & WS_THICKFRAME) != 0;
            case WindowAttrib::Visible:
                return IsWindowVisible(m_hwnd) != FALSE;
            case WindowAttrib::Decorated:
                return (style & (WS_CAPTION | WS_BORDER | WS_THICKFRAME)) != 0;
            case WindowAttrib::Floating:
                return (GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
            case WindowAttrib::Maximized:
                return IsZoomed(m_hwnd) != FALSE;
            case WindowAttrib::Fullscreen:
                return IsFullscreenStyle(style);
            case WindowAttrib::Hovered:
                return m_hovered;
            case WindowAttrib::AutoIconify:
            case WindowAttrib::FocusOnShow:
                return true;
            case WindowAttrib::Doublebuffer:
                return true;
            default:
                return false;
        }
    }

    i32 BackendWin32::getWindowAttribute(WindowAttrib attrib) const noexcept
    {
        PIXELFORMATDESCRIPTOR format{};
        format.nSize = sizeof(format);
        bool haveFormat = false;
        if (m_dc != nullptr)
        {
            const int pixelFormat = GetPixelFormat(m_dc);
            haveFormat = pixelFormat != 0 &&
                         DescribePixelFormat(m_dc, pixelFormat, sizeof(format), &format) != 0;
        }
        switch (attrib)
        {
            case WindowAttrib::Samples:
                return std::max(0, m_config.samples);
            case WindowAttrib::RedBits:
                return haveFormat ? format.cRedBits : 8;
            case WindowAttrib::GreenBits:
                return haveFormat ? format.cGreenBits : 8;
            case WindowAttrib::BlueBits:
                return haveFormat ? format.cBlueBits : 8;
            case WindowAttrib::AlphaBits:
                return haveFormat ? format.cAlphaBits : 8;
            case WindowAttrib::DepthBits:
                return haveFormat ? format.cDepthBits : 24;
            case WindowAttrib::StencilBits:
                return haveFormat ? format.cStencilBits : 8;
            case WindowAttrib::AccumRedBits:
                return haveFormat ? format.cAccumRedBits : 0;
            case WindowAttrib::AccumGreenBits:
                return haveFormat ? format.cAccumGreenBits : 0;
            case WindowAttrib::AccumBlueBits:
                return haveFormat ? format.cAccumBlueBits : 0;
            case WindowAttrib::AccumAlphaBits:
                return haveFormat ? format.cAccumAlphaBits : 0;
            case WindowAttrib::AuxBuffers:
                return haveFormat ? format.cAuxBuffers : 0;
            case WindowAttrib::Doublebuffer:
                return haveFormat && (format.dwFlags & PFD_DOUBLEBUFFER) != 0 ? 1 : 0;
            case WindowAttrib::Stereo:
                return haveFormat && (format.dwFlags & PFD_STEREO) != 0 ? 1 : 0;
            case WindowAttrib::RefreshRate:
            {
                DEVMODEW mode{};
                mode.dmSize = sizeof(mode);
                if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) != FALSE)
                {
                    return static_cast<i32>(mode.dmDisplayFrequency);
                }
                return 0;
            }
            case WindowAttrib::ContextVersionMajor:
                return m_config.glVersion.major;
            case WindowAttrib::ContextVersionMinor:
                return m_config.glVersion.minor;
            default:
                return 0;
        }
    }

    void BackendWin32::setWindowState(WindowAttrib attrib, bool value)
    {
        if (m_hwnd == nullptr)
        {
            return;
        }
        switch (attrib)
        {
            case WindowAttrib::Resizable:
            {
                LONG_PTR style = GetWindowLongPtrW(m_hwnd, GWL_STYLE);
                if (value)
                {
                    style |= WS_THICKFRAME | WS_MAXIMIZEBOX;
                }
                else
                {
                    style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
                }
                SetWindowLongPtrW(m_hwnd, GWL_STYLE, style);
                SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
                break;
            }
            case WindowAttrib::Decorated:
            {
                constexpr LONG_PTR kDecorationBits = WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                                                      WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
                LONG_PTR style = GetWindowLongPtrW(m_hwnd, GWL_STYLE);
                if (value)
                {
                    style |= kDecorationBits;
                }
                else
                {
                    style &= ~kDecorationBits;
                }
                SetWindowLongPtrW(m_hwnd, GWL_STYLE, style);
                SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
                break;
            }
            case WindowAttrib::Floating:
                SetWindowPos(m_hwnd, value ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
                break;
            case WindowAttrib::Visible:
                ShowWindow(m_hwnd, value ? SW_SHOW : SW_HIDE);
                break;
            case WindowAttrib::Fullscreen:
                setFullscreen(value);
                break;
            case WindowAttrib::Maximized:
                ShowWindow(m_hwnd, value ? SW_MAXIMIZE : SW_RESTORE);
                break;
            default:
                SGL_LOG_DEBUG("Window attribute {} cannot be set on Win32",
                              static_cast<i32>(attrib));
                break;
        }
    }

    void BackendWin32::setFullscreen(bool enable) noexcept
    {
        if (m_hwnd == nullptr)
        {
            return;
        }
        if (IsFullscreenStyle(GetWindowLongPtrW(m_hwnd, GWL_STYLE)) == enable)
        {
            return;
        }
        if (enable)
        {
            if (!m_fullscreenRectValid && GetWindowRect(m_hwnd, &m_fullscreenRestoreRect) != FALSE)
            {
                m_fullscreenRectValid = true;
            }
            const HMONITOR monitor = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO info{};
            info.cbSize = sizeof(info);
            if (monitor == nullptr || GetMonitorInfoW(monitor, &info) == FALSE)
            {
                SGL_LOG_DEBUG("Could not query monitor bounds for fullscreen");
                return;
            }
            SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_POPUP);
            SetWindowPos(m_hwnd, HWND_TOP, info.rcMonitor.left, info.rcMonitor.top,
                         info.rcMonitor.right - info.rcMonitor.left,
                         info.rcMonitor.bottom - info.rcMonitor.top,
                         SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        }
        else
        {
            RECT rect{};
            if (m_fullscreenRectValid)
            {
                rect = m_fullscreenRestoreRect;
            }
            else
            {
                rect = {0, 0, m_config.width, m_config.height};
                AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0);
            }
            SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW);
            SetWindowPos(m_hwnd, HWND_TOP, rect.left, rect.top,
                         rect.right - rect.left, rect.bottom - rect.top,
                         SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            m_fullscreenRectValid = false;
        }
        UpdateWindow(m_hwnd);
    }

    void BackendWin32::showWindow()
    {
        if (m_hwnd != nullptr)
        {
            ShowWindow(m_hwnd, SW_SHOW);
        }
    }

    void BackendWin32::hideWindow()
    {
        if (m_hwnd != nullptr)
        {
            ShowWindow(m_hwnd, SW_HIDE);
        }
    }

    void BackendWin32::focusWindow()
    {
        if (m_hwnd != nullptr)
        {
            SetForegroundWindow(m_hwnd);
        }
    }

    void BackendWin32::iconifyWindow()
    {
        if (m_hwnd != nullptr)
        {
            ShowWindow(m_hwnd, SW_MINIMIZE);
        }
    }

    void BackendWin32::maximizeWindow()
    {
        if (m_hwnd != nullptr)
        {
            ShowWindow(m_hwnd, SW_MAXIMIZE);
        }
    }

    void BackendWin32::restoreWindow()
    {
        if (m_hwnd != nullptr)
        {
            ShowWindow(m_hwnd, SW_RESTORE);
        }
    }

    void BackendWin32::requestAttention()
    {
        if (m_hwnd == nullptr)
        {
            return;
        }
        FLASHWINFO info{};
        info.cbSize = sizeof(info);
        info.hwnd = m_hwnd;
        info.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG;
        info.uCount = 3;
        FlashWindowEx(&info);
    }

    void BackendWin32::setWindowPosition(ivec2 position)
    {
        if (m_hwnd == nullptr)
        {
            return;
        }
        RECT windowRect{};
        POINT origin{0, 0};
        if (GetWindowRect(m_hwnd, &windowRect) == FALSE || ClientToScreen(m_hwnd, &origin) == FALSE)
        {
            SGL_LOG_DEBUG("Could not determine window frame for positioning");
            return;
        }
        const i32 frameLeft = origin.x - windowRect.left;
        const i32 frameTop = origin.y - windowRect.top;
        SetWindowPos(m_hwnd, nullptr, position.x - frameLeft, position.y - frameTop,
                     0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        m_position = position;
    }

    ivec2 BackendWin32::windowPosition() const noexcept
    {
        if (m_hwnd != nullptr)
        {
            POINT origin{0, 0};
            if (ClientToScreen(m_hwnd, &origin) != FALSE)
            {
                return {origin.x, origin.y};
            }
        }
        return m_position;
    }

    void BackendWin32::setWindowSize(ivec2 size)
    {
        if (m_hwnd == nullptr)
        {
            return;
        }
        RECT rect{0, 0, size.x, size.y};
        AdjustWindowRectEx(&rect, static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_STYLE)), FALSE,
                           static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE)));
        SetWindowPos(m_hwnd, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    void BackendWin32::setWindowSizeLimits(ivec2 minimum, ivec2 maximum)
    {
        m_minSize = minimum;
        m_maxSize = maximum;
        if (m_hwnd == nullptr)
        {
            return;
        }
        SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }

    void BackendWin32::setWindowOpacity(f32 opacity)
    {
        m_opacity = Clamp01(opacity);
        if (m_hwnd == nullptr)
        {
            return;
        }
        const LONG_PTR exStyle = GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE);
        if ((exStyle & WS_EX_LAYERED) == 0)
        {
            SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, exStyle | WS_EX_LAYERED);
        }
        SetLayeredWindowAttributes(m_hwnd, 0,
                                   static_cast<BYTE>(std::lround(m_opacity * 255.0f)),
                                   LWA_ALPHA);
        SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }

    f32 BackendWin32::windowOpacity() const noexcept
    {
        return m_opacity;
    }

    vec2 BackendWin32::contentScale() const noexcept
    {
        if (m_hwnd != nullptr)
        {
            const UINT dpi = GetDpiForWindow(m_hwnd);
            if (dpi != 0)
            {
                const f32 scale = static_cast<f32>(dpi) / 96.0f;
                return {scale, scale};
            }
        }
        if (m_dc != nullptr)
        {
            const int dpiX = GetDeviceCaps(m_dc, LOGPIXELSX);
            const int dpiY = GetDeviceCaps(m_dc, LOGPIXELSY);
            if (dpiX > 0 && dpiY > 0)
            {
                return {static_cast<f32>(dpiX) / 96.0f, static_cast<f32>(dpiY) / 96.0f};
            }
        }
        return {1.0f, 1.0f};
    }

    void BackendWin32::setClipboardText(std::string_view text)
    {
        if (m_hwnd == nullptr || text.empty())
        {
            return;
        }
        const std::string source(text);
        const std::wstring wideText = Utf8ToWide(source.c_str());
        if (wideText.empty())
        {
            SGL_LOG_DEBUG("Could not convert clipboard text");
            return;
        }
        if (!OpenClipboard(m_hwnd))
        {
            SGL_LOG_DEBUG("Could not open clipboard");
            return;
        }
        EmptyClipboard();
        const usize bytes = (wideText.size() + 1) * sizeof(wchar_t);
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (memory != nullptr)
        {
            void* data = GlobalLock(memory);
            if (data != nullptr)
            {
                std::memcpy(data, wideText.c_str(), bytes);
                GlobalUnlock(memory);
                if (SetClipboardData(CF_UNICODETEXT, memory) != nullptr)
                {
                    m_clipboardText = source;
                }
                else
                {
                    GlobalFree(memory);
                    SGL_LOG_DEBUG("Could not set clipboard data");
                }
            }
            else
            {
                GlobalFree(memory);
            }
        }
        CloseClipboard();
    }

    std::string BackendWin32::clipboardText() const
    {
        try
        {
            if (m_hwnd == nullptr || !OpenClipboard(m_hwnd))
            {
                return m_clipboardText;
            }
            std::string result;
            HGLOBAL memory = GetClipboardData(CF_UNICODETEXT);
            if (memory != nullptr)
            {
                const wchar_t* data = static_cast<const wchar_t*>(GlobalLock(memory));
                if (data != nullptr)
                {
                    result = WideToUtf8(data);
                    GlobalUnlock(memory);
                }
            }
            CloseClipboard();
            return result.empty() ? m_clipboardText : result;
        }
        catch (...)
        {
            return {};
        }
    }

    NativeHandle BackendWin32::nativeHandle() const noexcept
    {
        return reinterpret_cast<NativeHandle>(m_hwnd);
    }

    gl::ProcResolver BackendWin32::glResolver() noexcept
    {
        return &ResolveGlProc;
    }

    void BackendWin32::shutdown() noexcept
    {
        if (m_shutdownDone)
        {
            return;
        }
        m_shutdownDone = true;
        SGL_LOG_DEBUG("Shutting down Win32 backend");

        // Reverse order of creation:
        // effects -> DirectInput devices/object -> GL context -> device context ->
        // window -> XInput module -> window class. The helper window was already
        // released directly in initializeCore().
        for (i32 device = 0; device < kForceDeviceCount; ++device)
        {
            closeForceFeedback(device);
        }
        for (DirectJoystick& joy : m_joysticks)
        {
            if (joy.device != nullptr)
            {
                joy.device->Unacquire();
                joy.device->Release();
                joy.device = nullptr;
            }
        }
        if (m_directInput != nullptr)
        {
            m_directInput->Release();
            m_directInput = nullptr;
        }
        if (m_context != nullptr)
        {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(m_context);
            m_context = nullptr;
        }
        gl::Shutdown();
        if (m_dc != nullptr)
        {
            if (m_hwnd != nullptr)
            {
                ReleaseDC(m_hwnd, m_dc);
            }
            m_dc = nullptr;
        }
        if (m_hwnd != nullptr && !m_windowDestroyed)
        {
            DestroyWindow(m_hwnd);
        }
        m_hwnd = nullptr;
        if (m_xinputModule != nullptr)
        {
            FreeLibrary(m_xinputModule);
            m_xinputModule = nullptr;
            m_xinputGetState = nullptr;
            m_xinputSetState = nullptr;
        }
        if (m_probeContext != nullptr || m_probeDc != nullptr || m_probeHwnd != nullptr)
        {
            destroyProbeContext();
        }
        if (m_windowClass != 0 && m_classOwned)
        {
            UnregisterClassW(kWindowClassName, m_hInstance);
            m_windowClass = 0;
        }
        {
            std::lock_guard<std::mutex> lock(m_eventMutex);
            m_events.clear();
        }
        if (g_pActiveBackend == this)
        {
            g_pActiveBackend = nullptr;
        }
        SGL_LOG_INFO("Win32 backend shut down");
    }

    [[nodiscard]] std::unique_ptr<PlatformBackend> createBackend()
    {
        return std::make_unique<BackendWin32>();
    }
} // namespace SGL

#endif // defined(_WIN32)
