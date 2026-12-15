//
// Linux backend: X11 window, GLX context and evdev input - without external libraries.
//
#include <SGL/detail/PlatformBackend.hpp>
#include <SGL/detail/KeyMap.hpp>
#include <SGL/detail/GamepadDatabase.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/Log.hpp>

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <GL/glx.h>

#include <linux/input.h>

#include <dirent.h>
#include <fstream>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace SGL
{
    namespace
    {
        constexpr u16 kNoIndex = 0xffff;
        constexpr usize kPathSize = 96;

        i32 g_glxError{0};

        // GLX errors during context negotiation must not terminate the process.
        int SilentXErrorHandler(Display*, XErrorEvent* error)
        {
            g_glxError = error->error_code;
            return 0;
        }

        [[nodiscard]] bool IsBitSet(const u8* bits, u32 bit) noexcept
        {
            return (bits[bit / 8u] & (1u << (bit % 8u))) != 0;
        }

        struct EvdevDevice
        {
            int fd{-1};
            int ffFd{-1};
            bool canFF{false};
            bool isGamepad{false};
            i32 joySlot{-1};
            i32 padSlot{-1};
            char name[64]{};
            char path[kPathSize]{};
            std::array<u8, 64> absBits{};
            std::array<u8, 128> keyBits{};
            std::array<u8, 8> ffBits{};
            std::array<u16, 64> absToJoy{};
            std::array<i32, 64> absMin{};
            std::array<i32, 64> absMax{};
            std::array<i32, 64> absValue{};
            std::array<u16, 16> buttonCodes{};
            std::array<u16, 16> axisCodes{};
            u16 buttonCount{0};
            u16 axisCount{0};
            GamepadMapping mapping;
            i32 effectId{-1};
        };

        [[nodiscard]] GamepadAxis MapGamepadAxis(u16 code) noexcept
        {
            switch (code)
            {
                case ABS_X: return GamepadAxis::LeftX;
                case ABS_Y: return GamepadAxis::LeftY;
                case ABS_RX: return GamepadAxis::RightX;
                case ABS_RY: return GamepadAxis::RightY;
                case ABS_Z: return GamepadAxis::LeftTrigger;
                case ABS_RZ: return GamepadAxis::RightTrigger;
                default: return static_cast<GamepadAxis>(-1);
            }
        }

        [[nodiscard]] GamepadButton MapGamepadButton(u16 code) noexcept
        {
            switch (code)
            {
                case BTN_SOUTH: return GamepadButton::A;
                case BTN_EAST: return GamepadButton::B;
                case BTN_WEST: return GamepadButton::X;
                case BTN_NORTH: return GamepadButton::Y;
                case BTN_SELECT: return GamepadButton::Back;
                case BTN_START: return GamepadButton::Start;
                case BTN_MODE: return GamepadButton::Guide;
                case BTN_THUMBL: return GamepadButton::LeftStick;
                case BTN_THUMBR: return GamepadButton::RightStick;
                case BTN_TL: return GamepadButton::LeftShoulder;
                case BTN_TR: return GamepadButton::RightShoulder;
                case BTN_TRIGGER_HAPPY1: return GamepadButton::DPadUp;
                case BTN_TRIGGER_HAPPY2: return GamepadButton::DPadRight;
                case BTN_TRIGGER_HAPPY3: return GamepadButton::DPadDown;
                case BTN_TRIGGER_HAPPY4: return GamepadButton::DPadLeft;
                default: return static_cast<GamepadButton>(-1);
            }
        }

        [[nodiscard]] std::string ReadSysfsText(const std::string& path)
        {
            std::ifstream stream(path);
            std::string value;
            std::string token;
            while (stream >> token)
            {
                value += token;
            }
            return value;
        }

        [[nodiscard]] bool SysfsBitSet(const std::string& bits, u32 bit) noexcept
        {
            std::string clean;
            clean.reserve(bits.size());
            for (const char character : bits)
            {
                if (!std::isspace(static_cast<unsigned char>(character)))
                {
                    clean.push_back(character);
                }
            }
            if (clean.empty() || bit / 4u >= clean.size())
            {
                return false;
            }
            const char character = clean[clean.size() - 1u - bit / 4u];
            const int nibble = character >= '0' && character <= '9'
                ? character - '0'
                : (character | 32) - 'a' + 10;
            return nibble >= 0 && nibble < 16 && ((nibble >> (bit % 4u)) & 1) != 0;
        }

        [[nodiscard]] u16 ParseHex16(const std::string& text) noexcept
        {
            if (text.empty())
            {
                return 0;
            }
            return static_cast<u16>(std::strtoul(text.c_str(), nullptr, 16));
        }

        // Filters sysfs before opening a node: power buttons, keyboards and switches
        // never become gamepads, so they produce no permission warnings.
        [[nodiscard]] bool IsRelevantSysfsDevice(const std::string& base)
        {
            const std::string absBits = ReadSysfsText(base + "/capabilities/abs");
            // Key-bit 0x130 can also be an ordinary keyboard scancode, so button bits
            // alone are unreliable. Real controllers expose at least one analog control.
            return SysfsBitSet(absBits, ABS_X) || SysfsBitSet(absBits, ABS_RX) ||
                   SysfsBitSet(absBits, ABS_HAT0X);
        }

        [[nodiscard]] HatDirection MapHatDirection(i32 x, i32 y) noexcept
        {
            if (x < 0 && y < 0) return HatDirection::DownLeft;
            if (x < 0 && y > 0) return HatDirection::UpLeft;
            if (x > 0 && y < 0) return HatDirection::DownRight;
            if (x > 0 && y > 0) return HatDirection::UpRight;
            if (x < 0) return HatDirection::Left;
            if (x > 0) return HatDirection::Right;
            if (y < 0) return HatDirection::Down;
            if (y > 0) return HatDirection::Up;
            return HatDirection::Centered;
        }


        [[nodiscard]] i32 MappedButtonIndex(const EvdevDevice& device, u16 code) noexcept
        {
            for (u16 index = 0; index < device.buttonCount; ++index)
            {
                if (device.buttonCodes[index] == code)
                {
                    return index;
                }
            }
            return -1;
        }

        [[nodiscard]] i32 MappedAxisIndex(const EvdevDevice& device, u16 code) noexcept
        {
            for (u16 index = 0; index < device.axisCount; ++index)
            {
                if (device.axisCodes[index] == code)
                {
                    return index;
                }
            }
            return -1;
        }

        [[nodiscard]] GamepadButton ButtonForIndex(const GamepadMapping& mapping, i32 index) noexcept
        {
            for (usize button = 0; button < mapping.buttons.size(); ++button)
            {
                if (mapping.buttons[button] == index)
                {
                    return static_cast<GamepadButton>(button);
                }
            }
            return static_cast<GamepadButton>(-1);
        }

        [[nodiscard]] GamepadAxis AxisForIndex(const GamepadMapping& mapping, i32 index) noexcept
        {
            for (usize axis = 0; axis < mapping.axes.size(); ++axis)
            {
                if (mapping.axes[axis] == index)
                {
                    return static_cast<GamepadAxis>(axis);
                }
            }
            return static_cast<GamepadAxis>(-1);
        }

        class LinuxBackend final : public PlatformBackend
        {
        public:
            ~LinuxBackend() override { shutdown(); }

            [[nodiscard]] bool init(const WindowConfig& config) override;
            [[nodiscard]] bool createWindow(const WindowConfig& config) override;
            void pollEvents(InputSystem& input) override;
            void swapBuffers() override;
            void setTitle(std::string_view title) override;
            [[nodiscard]] ivec2 windowSize() const noexcept override { return m_size; }
            [[nodiscard]] ivec2 framebufferSize() const noexcept override { return m_framebufferSize; }
            [[nodiscard]] bool shouldClose() const noexcept override { return m_shouldClose; }
            [[nodiscard]] gl::ProcResolver glResolver() noexcept override;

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
            [[nodiscard]] ivec2 windowPosition() const noexcept override { return m_position; }
            void setWindowSize(ivec2 size) override;
            void setWindowSizeLimits(ivec2 minimum, ivec2 maximum) override;
            void setWindowOpacity(f32 opacity) override;
            [[nodiscard]] f32 windowOpacity() const noexcept override { return m_opacity; }
            [[nodiscard]] vec2 contentScale() const noexcept override;
            void setClipboardText(std::string_view text) override;
            [[nodiscard]] std::string clipboardText() const override;
            [[nodiscard]] NativeHandle nativeHandle() const noexcept override;

            [[nodiscard]] bool openForceFeedback(i32 device) override;
            [[nodiscard]] bool supportsForceEffect(i32 device, ForceEffect effect) const noexcept override;
            [[nodiscard]] bool playRumble(i32 device, f32 low, f32 high, f32 seconds) override;
            [[nodiscard]] bool playEffect(i32 device, ForceEffect effect, f32 strength, f32 seconds) override;
            void stopRumble(i32 device) noexcept override;
            void closeForceFeedback(i32 device) noexcept override;
            void shutdown() noexcept override;

        private:
            Display* m_display{nullptr};
            ::Window m_xWindow{0};
            GLXContext m_context{nullptr};
            Colormap m_colormap{0};
            i32 m_screen{0};
            ivec2 m_size{0, 0};
            ivec2 m_framebufferSize{0, 0};
            bool m_shouldClose{false};
            Atom m_deleteAtom{None};
            Atom m_stateAtom{None};
            Atom m_stateFullscreenAtom{None};
            Atom m_stateMaxVertAtom{None};
            Atom m_stateMaxHorzAtom{None};
            Atom m_stateAttentionAtom{None};
            Atom m_opacityAtom{None};
            Atom m_wmStateAtom{None};
            Atom m_wmChangeStateAtom{None};
            Atom m_clipboardAtom{None};
            Atom m_utf8Atom{None};
            Atom m_targetsAtom{None};
            ivec2 m_position{0, 0};
            ivec2 m_minSize{0, 0};
            ivec2 m_maxSize{0, 0};
            f32 m_opacity{1.0f};
            i32 m_samples{0};
            bool m_focused{false};
            bool m_hovered{false};
            bool m_iconified{false};
            bool m_maximized{false};
            bool m_fullscreen{false};
            bool m_visible{false};
            bool m_decorated{true};
            bool m_resizable{false};
            bool m_floating{false};
            std::string m_clipboardText;
            i32 m_frame{0};

            std::vector<EvdevDevice> m_devices;
            std::vector<std::string> m_warnedPaths;

            void sendStateMessage(Atom first, Atom second, i32 action) noexcept;
            void handleSelectionRequest(const XSelectionRequestEvent& request) noexcept;
            void scanDevices();
            void readDevices(InputSystem& input);
            [[nodiscard]] EvdevDevice* deviceForSlot(i32 device) noexcept;
            [[nodiscard]] const EvdevDevice* deviceForSlot(i32 device) const noexcept;
        };

        bool LinuxBackend::init(const WindowConfig&)
        {
            XInitThreads();
            m_display = XOpenDisplay(nullptr);
            if (!m_display)
            {
                SGL_LOG_ERROR("Could not open X11 display (check DISPLAY)");
                return false;
            }
            m_screen = DefaultScreen(m_display);
            m_deleteAtom = XInternAtom(m_display, "WM_DELETE_WINDOW", False);
            m_stateAtom = XInternAtom(m_display, "_NET_WM_STATE", False);
            m_stateFullscreenAtom = XInternAtom(m_display, "_NET_WM_STATE_FULLSCREEN", False);
            m_stateMaxVertAtom = XInternAtom(m_display, "_NET_WM_STATE_MAXIMIZED_VERT", False);
            m_stateMaxHorzAtom = XInternAtom(m_display, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
            m_stateAttentionAtom = XInternAtom(m_display, "_NET_WM_STATE_DEMANDS_ATTENTION", False);
            m_opacityAtom = XInternAtom(m_display, "_NET_WM_OPACITY", False);
            m_wmStateAtom = XInternAtom(m_display, "WM_STATE", False);
            m_wmChangeStateAtom = XInternAtom(m_display, "WM_CHANGE_STATE", False);
            m_clipboardAtom = XInternAtom(m_display, "CLIPBOARD", False);
            m_utf8Atom = XInternAtom(m_display, "UTF8_STRING", False);
            m_targetsAtom = XInternAtom(m_display, "TARGETS", False);
            SGL_LOG_DEBUG("X11 initialized, screen {}", m_screen);

            GamepadDatabase& database = GamepadDatabase::instance();
            const bool mappingsLoaded = database.load();
            SGL_LOG_INFO("SDL gamepad mappings loaded: {} ({})", database.size(),
                         mappingsLoaded ? "ok" : "fallback to raw evdev mapping");
            return true;
        }

        bool LinuxBackend::createWindow(const WindowConfig& config)
        {
            if (!m_display)
            {
                return false;
            }

            i32 samples = config.samples < 0 ? 0 : config.samples;
            std::vector<i32> fbAttribute{
                GLX_X_RENDERABLE, True,
                GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT,
                GLX_RENDER_TYPE, GLX_RGBA_BIT,
                GLX_RED_SIZE, 8,
                GLX_GREEN_SIZE, 8,
                GLX_BLUE_SIZE, 8,
                GLX_DEPTH_SIZE, 24,
                GLX_SAMPLE_BUFFERS, samples > 0 ? 1 : 0,
                GLX_SAMPLES, samples,
                None
            };

            i32 count{0};
            GLXFBConfig* configs = glXChooseFBConfig(m_display, m_screen, fbAttribute.data(), &count);
            if (!configs || count == 0)
            {
                samples = 0;
                fbAttribute[15] = 0;   // GLX_SAMPLE_BUFFERS
                fbAttribute[17] = 0;   // GLX_SAMPLES
                configs = glXChooseFBConfig(m_display, m_screen, fbAttribute.data(), &count);
            }
            if (!configs || count == 0)
            {
                SGL_LOG_ERROR("No suitable GLX FBConfig found");
                return false;
            }

            XVisualInfo* visual = glXGetVisualFromFBConfig(m_display, configs[0]);
            if (!visual)
            {
                XFree(configs);
                SGL_LOG_ERROR("No XVisualInfo found for FBConfig");
                return false;
            }

            m_colormap = XCreateColormap(m_display, RootWindow(m_display, visual->screen),
                                         visual->visual, AllocNone);
            XSetWindowAttributes attribute{};
            attribute.colormap = m_colormap;
            attribute.event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask |
                                   PointerMotionMask | StructureNotifyMask | FocusChangeMask |
                                   EnterWindowMask | LeaveWindowMask | PropertyChangeMask |
                                   VisibilityChangeMask;
            m_xWindow = XCreateWindow(m_display, RootWindow(m_display, visual->screen),
                                      0, 0, config.width, config.height, 0, visual->depth,
                                      InputOutput, visual->visual, CWColormap | CWEventMask, &attribute);
            XSetWindowBackground(m_display, m_xWindow, 0);
            XStoreName(m_display, m_xWindow, config.title ? config.title : "SGL");
            XSetWMProtocols(m_display, m_xWindow, &m_deleteAtom, 1);
            XFlush(m_display);

            using CreateAttribsFn = GLXContext (*)(Display*, GLXFBConfig, GLXContext, Bool, const i32*);
            auto createAttribs = reinterpret_cast<CreateAttribsFn>(
                glXGetProcAddress(reinterpret_cast<const GLubyte*>("glXCreateContextAttribsARB")));

            const i32 minMajor = config.profile == GlProfile::Core ? 3 : 2;
            const i32 minMinor = config.profile == GlProfile::Core ? 2 : 1;
            std::vector<std::pair<i32, i32>> versionen;
            for (i32 major = config.glVersion.major; major >= minMajor; --major)
            {
                const i32 minorStart = major == config.glVersion.major ? config.glVersion.minor : 9;
                for (i32 minor = minorStart; minor >= 0; --minor)
                {
                    if (major == minMajor && minor < minMinor)
                    {
                        break;
                    }
                    versionen.emplace_back(major, minor);
                }
            }

            auto* previousHandler = XSetErrorHandler(&SilentXErrorHandler);
            GlVersion negotiated{0, 0};
            if (createAttribs)
            {
                for (const auto& [major, minor] : versionen)
                {
                    const std::array<i32, 9> ctxAttribute{
                        GLX_CONTEXT_MAJOR_VERSION_ARB, major,
                        GLX_CONTEXT_MINOR_VERSION_ARB, minor,
                        GLX_CONTEXT_PROFILE_MASK_ARB,
                        config.profile == GlProfile::Core ? GLX_CONTEXT_CORE_PROFILE_BIT_ARB
                                                          : GLX_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB,
                        GLX_CONTEXT_FLAGS_ARB,
#ifndef NDEBUG
                        config.debugContext ? GLX_CONTEXT_DEBUG_BIT_ARB : 0,
#else
                        0,
#endif
                        None
                    };
                    g_glxError = 0;
                    m_context = createAttribs(m_display, configs[0], nullptr, True, ctxAttribute.data());
                    XSync(m_display, False);
                    if (m_context && g_glxError == 0)
                    {
                        negotiated = {major, minor};
                        break;
                    }
                    if (m_context)
                    {
                        glXDestroyContext(m_display, m_context);
                        m_context = nullptr;
                    }
                }
            }
            if (!m_context)
            {
                SGL_LOG_WARNING("GLX_ARB_create_context not usable, falling back to legacy context");
                g_glxError = 0;
                m_context = glXCreateContext(m_display, visual, nullptr, True);
                XSync(m_display, False);
                if (m_context && g_glxError == 0)
                {
                    negotiated = {2, 1};
                }
            }
            XSetErrorHandler(previousHandler);
            XFree(visual);
            XFree(configs);

            if (!m_context || !glXMakeCurrent(m_display, m_xWindow, m_context))
            {
                SGL_LOG_ERROR("Could not activate GLX context");
                return false;
            }
            XMapWindow(m_display, m_xWindow);
            XFlush(m_display);
            m_size = {config.width, config.height};
            m_framebufferSize = m_size;
            m_samples = samples;
            m_visible = true;
            SGL_LOG_INFO("Created X11 window 0x{:x} {}x{}, samples {}, profile {}, GLX {}.{}",
                         static_cast<u64>(m_xWindow), config.width, config.height, samples,
                         config.profile == GlProfile::Core ? "Core" : "Compatibility",
                         negotiated.major, negotiated.minor);
            return true;
        }

        gl::ProcResolver LinuxBackend::glResolver() noexcept
        {
            return [](const char* name) -> void* {
                return reinterpret_cast<void*>(glXGetProcAddress(reinterpret_cast<const GLubyte*>(name)));
            };
        }

        void LinuxBackend::swapBuffers()
        {
            if (m_display && m_xWindow)
            {
                glXSwapBuffers(m_display, m_xWindow);
            }
        }

        void LinuxBackend::setTitle(std::string_view title)
        {
            if (m_display && m_xWindow)
            {
                const std::string text(title);
                XStoreName(m_display, m_xWindow, text.c_str());
                XFlush(m_display);
            }
        }

        void LinuxBackend::pollEvents(InputSystem& input)
        {
            if (!m_display)
            {
                return;
            }
            while (XPending(m_display) > 0)
            {
                XEvent event{};
                XNextEvent(m_display, &event);
                switch (event.type)
                {
                    case KeyPress:
                    case KeyRelease:
                    {
                        const KeySym sym = XLookupKeysym(&event.xkey, 0);
                        const Key key = MapX11KeySym(static_cast<u64>(sym));
                        SGL_LOG_DEBUG("X11 key: code={} sym={:#x} -> key={}",
                                      event.xkey.keycode, static_cast<u64>(sym),
                                      static_cast<i32>(key));
                        input.injectKey(key, event.type == KeyPress);
                        break;
                    }
                    case ButtonPress:
                    case ButtonRelease:
                    {
                        const u32 buttonNumber = event.xbutton.button;
                        if (buttonNumber == 4 || buttonNumber == 5)
                        {
                            input.injectWheel(buttonNumber == 4 ? 1.0f : -1.0f);
                        }
                        else if (buttonNumber <= 5)
                        {
                            const MouseButton button = buttonNumber == 1 ? MouseButton::Left
                                                    : buttonNumber == 2 ? MouseButton::Middle
                                                                 : MouseButton::Right;
                            input.injectMouseButton(button, event.type == ButtonPress);
                        }
                        break;
                    }
                    case MotionNotify:
                        input.injectMouseMove({event.xmotion.x, event.xmotion.y});
                        break;
                    case ConfigureNotify:
                        m_size = {event.xconfigure.width, event.xconfigure.height};
                        m_framebufferSize = m_size;
                        break;
                    case ClientMessage:
                        if (static_cast<Atom>(event.xclient.data.l[0]) == m_deleteAtom)
                        {
                            m_shouldClose = true;
                        }
                        break;
                    case FocusIn:
                        m_focused = true;
                        break;
                    case FocusOut:
                        m_focused = false;
                        break;
                    case EnterNotify:
                        m_hovered = true;
                        break;
                    case LeaveNotify:
                        m_hovered = false;
                        break;
                    case MapNotify:
                        m_visible = true;
                        m_iconified = false;
                        break;
                    case UnmapNotify:
                        m_visible = false;
                        break;
                    case SelectionRequest:
                        handleSelectionRequest(event.xselectionrequest);
                        break;
                    case MappingNotify:
                        XRefreshKeyboardMapping(&event.xmapping);
                        break;
                    default:
                        break;
                }
            }

            if ((++m_frame % 30) == 0)
            {
                scanDevices();
            }
            readDevices(input);
        }


        void LinuxBackend::sendStateMessage(Atom first, Atom second, i32 action) noexcept
        {
            if (!m_display || !m_xWindow || m_stateAtom == None)
            {
                return;
            }
            XEvent message{};
            message.xclient.type = ClientMessage;
            message.xclient.window = m_xWindow;
            message.xclient.message_type = m_stateAtom;
            message.xclient.format = 32;
            message.xclient.data.l[0] = action;
            message.xclient.data.l[1] = static_cast<long>(first);
            message.xclient.data.l[2] = static_cast<long>(second);
            message.xclient.data.l[3] = 1;
            message.xclient.data.l[4] = 0;
            XSendEvent(m_display, DefaultRootWindow(m_display), False,
                       SubstructureRedirectMask | SubstructureNotifyMask, &message);
            XFlush(m_display);
        }

        void LinuxBackend::handleSelectionRequest(const XSelectionRequestEvent& request) noexcept
        {
            if (!m_display)
            {
                return;
            }
            bool delivered = false;
            if (request.target == m_targetsAtom)
            {
                const std::array<Atom, 2> targets{m_targetsAtom, m_utf8Atom};
                XChangeProperty(m_display, request.requestor, request.property, XA_ATOM, 32,
                                PropModeReplace,
                                reinterpret_cast<const unsigned char*>(targets.data()), 2);
                delivered = true;
            }
            else if (request.target == m_utf8Atom || request.target == XA_STRING)
            {
                XChangeProperty(m_display, request.requestor, request.property, m_utf8Atom, 8,
                                PropModeReplace,
                                reinterpret_cast<const unsigned char*>(m_clipboardText.data()),
                                static_cast<i32>(m_clipboardText.size()));
                delivered = true;
            }

            XSelectionEvent answer{};
            answer.type = SelectionNotify;
            answer.requestor = request.requestor;
            answer.selection = request.selection;
            answer.target = request.target;
            answer.property = delivered ? request.property : None;
            answer.time = request.time;
            XSendEvent(m_display, request.requestor, False, 0,
                       reinterpret_cast<XEvent*>(&answer));
            XFlush(m_display);
        }

        ivec2 LinuxBackend::screenSize() const noexcept
        {
            if (!m_display)
            {
                return {0, 0};
            }
            return {XDisplayWidth(m_display, m_screen), XDisplayHeight(m_display, m_screen)};
        }

        bool LinuxBackend::getWindowState(WindowAttrib attrib) const noexcept
        {
            switch (attrib)
            {
                case WindowAttrib::Focused: return m_focused;
                case WindowAttrib::Iconified: return m_iconified;
                case WindowAttrib::Maximized: return m_maximized;
                case WindowAttrib::Fullscreen: return m_fullscreen;
                case WindowAttrib::Visible: return m_visible;
                case WindowAttrib::Hovered: return m_hovered;
                case WindowAttrib::Resizable: return m_resizable;
                case WindowAttrib::Decorated: return m_decorated;
                case WindowAttrib::Floating: return m_floating;
                case WindowAttrib::Doublebuffer: return true;
                default: return false;
            }
        }

        i32 LinuxBackend::getWindowAttribute(WindowAttrib attrib) const noexcept
        {
            const GlVersion version = gl::Version();
            switch (attrib)
            {
                case WindowAttrib::Samples: return m_samples;
                case WindowAttrib::RedBits:
                case WindowAttrib::GreenBits:
                case WindowAttrib::BlueBits:
                case WindowAttrib::AlphaBits: return 8;
                case WindowAttrib::DepthBits: return 24;
                case WindowAttrib::StencilBits: return 8;
                case WindowAttrib::ContextVersionMajor: return version.major;
                case WindowAttrib::ContextVersionMinor: return version.minor;
                case WindowAttrib::ContextDebug: return 1;
                default: return 0;
            }
        }

        void LinuxBackend::setWindowState(WindowAttrib attrib, bool value)
        {
            switch (attrib)
            {
                case WindowAttrib::Visible:
                    if (value) showWindow(); else hideWindow();
                    break;
                case WindowAttrib::Fullscreen:
                    if (value)
                    {
                        sendStateMessage(m_stateFullscreenAtom, None, 1);
                        m_fullscreen = true;
                    }
                    else
                    {
                        sendStateMessage(m_stateFullscreenAtom, None, 0);
                        m_fullscreen = false;
                    }
                    break;
                case WindowAttrib::Maximized:
                    if (value)
                    {
                        sendStateMessage(m_stateMaxVertAtom, m_stateMaxHorzAtom, 1);
                        m_maximized = true;
                    }
                    else
                    {
                        sendStateMessage(m_stateMaxVertAtom, m_stateMaxHorzAtom, 0);
                        m_maximized = false;
                    }
                    break;
                case WindowAttrib::Resizable:
                    m_resizable = value;
                    setWindowSizeLimits(m_minSize, value ? ivec2{0, 0} : m_size);
                    break;
                case WindowAttrib::Floating:
                    sendStateMessage(XInternAtom(m_display, "_NET_WM_STATE_ABOVE", False), None,
                                     value ? 1 : 0);
                    m_floating = value;
                    break;
                case WindowAttrib::Decorated:
                    m_decorated = value;
                    SGL_LOG_DEBUG("Window decoration change requested: {}", value ? "yes" : "no");
                    break;
                default:
                    SGL_LOG_DEBUG("Window attribute {} is read-only", static_cast<i32>(attrib));
                    break;
            }
        }

        void LinuxBackend::showWindow()
        {
            if (m_display && m_xWindow)
            {
                XMapWindow(m_display, m_xWindow);
                XFlush(m_display);
                m_visible = true;
            }
        }

        void LinuxBackend::hideWindow()
        {
            if (m_display && m_xWindow)
            {
                XUnmapWindow(m_display, m_xWindow);
                XFlush(m_display);
                m_visible = false;
            }
        }

        void LinuxBackend::focusWindow()
        {
            if (m_display && m_xWindow)
            {
                // A focus request on a not-yet-mapped window is rejected by X11;
                // keep that error local instead of terminating the process.
                auto* previousHandler = XSetErrorHandler(&SilentXErrorHandler);
                g_glxError = 0;
                XSync(m_display, False);
                XSetInputFocus(m_display, m_xWindow, RevertToParent, CurrentTime);
                XRaiseWindow(m_display, m_xWindow);
                XSync(m_display, False);
                XSetErrorHandler(previousHandler);
                if (g_glxError != 0)
                {
                    SGL_LOG_DEBUG("X11 rejected the focus request");
                }
            }
        }

        void LinuxBackend::iconifyWindow()
        {
            if (m_display && m_xWindow)
            {
                XIconifyWindow(m_display, m_xWindow, m_screen);
                XFlush(m_display);
                m_iconified = true;
            }
        }

        void LinuxBackend::maximizeWindow()
        {
            setWindowState(WindowAttrib::Maximized, true);
        }

        void LinuxBackend::restoreWindow()
        {
            if (m_display && m_xWindow)
            {
                sendStateMessage(m_stateFullscreenAtom, None, 0);
                sendStateMessage(m_stateMaxVertAtom, m_stateMaxHorzAtom, 0);
                XMapWindow(m_display, m_xWindow);
                XRaiseWindow(m_display, m_xWindow);
                XFlush(m_display);
                m_fullscreen = false;
                m_maximized = false;
                m_iconified = false;
                m_visible = true;
            }
        }

        void LinuxBackend::requestAttention()
        {
            if (m_display && m_xWindow)
            {
                XWMHints* hints = XGetWMHints(m_display, m_xWindow);
                if (hints)
                {
                    hints->flags |= XUrgencyHint;
                    XSetWMHints(m_display, m_xWindow, hints);
                    XFree(hints);
                }
                sendStateMessage(m_stateAttentionAtom, None, 1);
            }
        }

        void LinuxBackend::setWindowPosition(ivec2 position)
        {
            if (m_display && m_xWindow)
            {
                XMoveWindow(m_display, m_xWindow, position.x, position.y);
                XFlush(m_display);
                m_position = position;
            }
        }

        void LinuxBackend::setWindowSize(ivec2 size)
        {
            if (m_display && m_xWindow)
            {
                XResizeWindow(m_display, m_xWindow,
                              static_cast<u32>(size.x < 1 ? 1 : size.x),
                              static_cast<u32>(size.y < 1 ? 1 : size.y));
                XFlush(m_display);
                m_size = size;
                m_framebufferSize = size;
            }
        }

        void LinuxBackend::setWindowSizeLimits(ivec2 minimum, ivec2 maximum)
        {
            m_minSize = minimum;
            m_maxSize = maximum;
            if (!m_display || !m_xWindow)
            {
                return;
            }
            XSizeHints hints{};
            hints.flags = PMinSize;
            hints.min_width = minimum.x;
            hints.min_height = minimum.y;
            if (maximum.x > 0 && maximum.y > 0)
            {
                hints.flags |= PMaxSize;
                hints.max_width = maximum.x;
                hints.max_height = maximum.y;
            }
            XSetWMNormalHints(m_display, m_xWindow, &hints);
            XFlush(m_display);
        }

        void LinuxBackend::setWindowOpacity(f32 opacity)
        {
            m_opacity = opacity < 0.0f ? 0.0f : opacity > 1.0f ? 1.0f : opacity;
            if (m_display && m_xWindow && m_opacityAtom != None)
            {
                const u32 value = static_cast<u32>(m_opacity * 65535.0f) << 16u |
                                  static_cast<u32>(m_opacity * 65535.0f);
                XChangeProperty(m_display, m_xWindow, m_opacityAtom, XA_CARDINAL, 32,
                                PropModeReplace, reinterpret_cast<const unsigned char*>(&value), 1);
                XFlush(m_display);
            }
        }

        vec2 LinuxBackend::contentScale() const noexcept
        {
            if (!m_display)
            {
                return {1.0f, 1.0f};
            }
            const char* dpiText = XGetDefault(m_display, "Xft", "dpi");
            const f64 dpi = dpiText ? std::strtod(dpiText, nullptr) : 96.0;
            const f32 scale = dpi > 0.0 ? static_cast<f32>(dpi / 96.0) : 1.0f;
            return {scale, scale};
        }

        void LinuxBackend::setClipboardText(std::string_view text)
        {
            m_clipboardText = text;
            if (m_display && m_xWindow && m_clipboardAtom != None)
            {
                XSetSelectionOwner(m_display, m_clipboardAtom, m_xWindow, CurrentTime);
                XFlush(m_display);
            }
        }

        std::string LinuxBackend::clipboardText() const
        {
            if (!m_display || !m_xWindow || m_clipboardAtom == None)
            {
                return {};
            }
            if (XGetSelectionOwner(m_display, m_clipboardAtom) == m_xWindow)
            {
                return m_clipboardText;
            }
            XConvertSelection(m_display, m_clipboardAtom, m_utf8Atom, m_utf8Atom,
                              m_xWindow, CurrentTime);
            XFlush(m_display);

            const auto start = std::chrono::steady_clock::now();
            while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds(200))
            {
                if (XPending(m_display) <= 0)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
                XEvent event{};
                XNextEvent(m_display, &event);
                if (event.type != SelectionNotify ||
                    event.xselection.selection != m_clipboardAtom)
                {
                    continue;
                }
                if (event.xselection.property == None)
                {
                    return {};
                }
                Atom type = None;
                i32 format = 0;
                u64 items = 0;
                u64 bytesAfter = 0;
                unsigned char* data = nullptr;
                if (XGetWindowProperty(m_display, m_xWindow, event.xselection.property, 0, 0x7fffffff,
                                       False, m_utf8Atom, &type, &format, &items, &bytesAfter,
                                       &data) == Success && data)
                {
                    std::string result(reinterpret_cast<const char*>(data), static_cast<usize>(items));
                    XFree(data);
                    return result;
                }
                return {};
            }
            return {};
        }

        NativeHandle LinuxBackend::nativeHandle() const noexcept
        {
            return reinterpret_cast<NativeHandle>(m_xWindow);
        }

        void LinuxBackend::scanDevices()
        {
            DIR* directory = opendir("/dev/input");
            if (!directory)
            {
                if (std::find(m_warnedPaths.begin(), m_warnedPaths.end(), "/dev/input") ==
                    m_warnedPaths.end())
                {
                    m_warnedPaths.emplace_back("/dev/input");
                    SGL_LOG_WARNING("/dev/input not readable - joysticks and force feedback unavailable");
                }
                return;
            }

            while (dirent* entry = readdir(directory))
            {
                if (std::strncmp(entry->d_name, "event", 5) != 0)
                {
                    continue;
                }
                std::string path = std::string("/dev/input/") + entry->d_name;
                if (path.size() >= kPathSize)
                {
                    continue;
                }
                bool known = false;
                for (const auto& device : m_devices)
                {
                    if (path == device.path)
                    {
                        known = true;
                        break;
                    }
                }
                if (known)
                {
                    continue;
                }

                // Check sysfs capabilities first: irrelevant nodes (switches, keyboards,
                // power buttons) are skipped without an open() and without a warning.
                const std::string sysfsBase = std::string("/sys/class/input/") +
                                              entry->d_name + "/device";
                if (!IsRelevantSysfsDevice(sysfsBase))
                {
                    continue;
                }

                int fd = open(path.c_str(), O_RDWR | O_NONBLOCK);
                bool canFF = fd >= 0;
                if (fd < 0)
                {
                    fd = open(path.c_str(), O_RDONLY | O_NONBLOCK);
                }
                if (fd < 0)
                {
                    if (std::find(m_warnedPaths.begin(), m_warnedPaths.end(), path) ==
                        m_warnedPaths.end())
                    {
                        m_warnedPaths.push_back(path);
                        SGL_LOG_WARNING("{} cannot be opened ({}) - no gamepad/force feedback", path,
                                        std::strerror(errno));
                    }
                    continue;
                }

                EvdevDevice device{};
                device.fd = fd;
                device.canFF = canFF;
                std::strncpy(device.path, path.c_str(), sizeof(device.path) - 1);
                ioctl(fd, EVIOCGNAME(sizeof(device.name) - 1), device.name);
                ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(device.absBits)), device.absBits.data());
                ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(device.keyBits)), device.keyBits.data());
                if (canFF)
                {
                    ioctl(fd, EVIOCGEFFECTS, device.ffBits.data());
                }

                bool hasAxis = false;
                for (u16 code = 0; code < 64; ++code)
                {
                    if (IsBitSet(device.absBits.data(), code))
                    {
                        hasAxis = true;
                    }
                }
                const bool hasButton = IsBitSet(device.keyBits.data(), BTN_GAMEPAD) ||
                                       IsBitSet(device.keyBits.data(), BTN_JOYSTICK);
                if (!hasAxis && !hasButton)
                {
                    close(fd);
                    continue;
                }

                device.absToJoy.fill(kNoIndex);
                u16 nextAxis = 0;
                for (u16 code = 0; code < 64 && nextAxis < 16; ++code)
                {
                    if (!IsBitSet(device.absBits.data(), code))
                    {
                        continue;
                    }
                    device.absToJoy[code] = nextAxis++;
                    input_absinfo info{};
                    if (ioctl(fd, EVIOCGABS(code), &info) == 0)
                    {
                        device.absMin[code] = info.minimum;
                        device.absMax[code] = info.maximum;
                        device.absValue[code] = info.value;
                    }
                    else
                    {
                        device.absMin[code] = 0;
                        device.absMax[code] = 255;
                    }
                }

                for (i32 slot = 0; slot < InputSystem::kJoystickCount; ++slot)
                {
                    bool occupied = false;
                    for (const auto& existing : m_devices)
                    {
                        occupied = occupied || existing.joySlot == slot;
                    }
                    if (!occupied)
                    {
                        device.joySlot = slot;
                        break;
                    }
                }
                device.isGamepad = IsBitSet(device.keyBits.data(), BTN_GAMEPAD);
                if (device.isGamepad)
                {
                    for (i32 slot = 0; slot < InputSystem::kGamepadCount; ++slot)
                    {
                        bool occupied = false;
                        for (const auto& existing : m_devices)
                        {
                            occupied = occupied || existing.padSlot == slot;
                        }
                        if (!occupied)
                        {
                            device.padSlot = slot;
                            break;
                        }
                    }
                }

                // SDL3 gamepad database: build the GUID from sysfs ids and look up the mapping.
                const std::string guid = MakeSdlGuid(
                    ParseHex16(ReadSysfsText(sysfsBase + "/id/bustype")),
                    ParseHex16(ReadSysfsText(sysfsBase + "/id/vendor")),
                    ParseHex16(ReadSysfsText(sysfsBase + "/id/product")),
                    ParseHex16(ReadSysfsText(sysfsBase + "/id/version")));
                if (const GamepadMapping* found =
                        GamepadDatabase::instance().find(guid.c_str(), "Linux"))
                {
                    device.mapping = *found;
                }

                // SDL button/axis indices are ascending evdev codes of this device.
                for (u16 code = 0x120; code < 0x300 && device.buttonCount < 16; ++code)
                {
                    if (IsBitSet(device.keyBits.data(), code))
                    {
                        device.buttonCodes[device.buttonCount++] = code;
                    }
                }
                for (u16 code = 0; code < 16 && device.axisCount < 16; ++code)
                {
                    if (IsBitSet(device.absBits.data(), code))
                    {
                        device.axisCodes[device.axisCount++] = code;
                    }
                }

                SGL_LOG_INFO("Detected evdev device '{}': {} axes, gamepad={}, force feedback={}",
                             device.name, nextAxis, device.isGamepad ? "yes" : "no",
                             device.canFF ? "yes" : "no");
                if (device.mapping.valid)
                {
                    SGL_LOG_INFO("SDL mapping '{}' applied to GUID {} ({} buttons, {} axes)",
                                 device.mapping.name, guid, device.buttonCount, device.axisCount);
                }
                m_devices.push_back(device);
            }
            closedir(directory);
        }

        void LinuxBackend::readDevices(InputSystem& input)
        {
            std::vector<usize> toRemove;
            for (usize index = 0; index < m_devices.size(); ++index)
            {
                EvdevDevice& device = m_devices[index];
                input_event event{};
                ssize_t bytesRead = 0;
                while ((bytesRead = read(device.fd, &event, sizeof(event))) ==
                       static_cast<ssize_t>(sizeof(event)))
                {
                    if (event.type == EV_ABS && event.code < 64)
                    {
                        device.absValue[event.code] = event.value;
                    }
                    else if (event.type == EV_KEY && event.code < 1024)
                    {
                        const bool pressed = event.value != 0;
                        if (device.padSlot >= 0)
                        {
                            GamepadButton button = static_cast<GamepadButton>(-1);
                            if (device.mapping.valid)
                            {
                                button = ButtonForIndex(device.mapping,
                                                        MappedButtonIndex(device,
                                                                          static_cast<u16>(event.code)));
                            }
                            else
                            {
                                button = MapGamepadButton(static_cast<u16>(event.code));
                            }
                            if (static_cast<i32>(button) >= 0)
                            {
                                auto& state = input.gamepad(device.padSlot);
                                state.buttons[static_cast<usize>(button)] = pressed;
                            }
                        }
                        if (device.joySlot >= 0 && event.code < 32)
                        {
                            input.joystick(device.joySlot).buttons[event.code] = pressed;
                        }
                    }
                }
                if (bytesRead < 0 && errno == ENODEV)
                {
                    if (device.joySlot >= 0)
                    {
                        input.joystick(device.joySlot) = JoystickState{};
                    }
                    if (device.padSlot >= 0)
                    {
                        input.gamepad(device.padSlot) = GamepadState{};
                    }
                    SGL_LOG_INFO("evdev device '{}' removed", device.name);
                    close(device.fd);
                    toRemove.push_back(index);
                    continue;
                }

                if (device.joySlot >= 0)
                {
                    auto& state = input.joystick(device.joySlot);
                    state.connected = true;
                    std::strncpy(state.name, device.name, sizeof(state.name) - 1);
                }
                if (device.padSlot >= 0)
                {
                    auto& state = input.gamepad(device.padSlot);
                    state.connected = true;
                    std::strncpy(state.name, device.name, sizeof(state.name) - 1);
                }

                for (u16 code = 0; code < 64; ++code)
                {
                    const u16 joyIndex = device.absToJoy[code];
                    if (joyIndex == kNoIndex)
                    {
                        continue;
                    }
                    const i32 span = device.absMax[code] - device.absMin[code];
                    f32 normalized = span > 0
                        ? static_cast<f32>(device.absValue[code] - device.absMin[code]) * 2.0f /
                              static_cast<f32>(span) - 1.0f
                        : 0.0f;
                    normalized = normalized < -1.0f ? -1.0f : normalized > 1.0f ? 1.0f : normalized;

                    if (device.joySlot >= 0 && joyIndex < input.joystick(device.joySlot).axes.size())
                    {
                        input.joystick(device.joySlot).axes[joyIndex] = normalized;
                    }
                    if (device.padSlot >= 0)
                    {
                        auto& state = input.gamepad(device.padSlot);
                        if (device.mapping.valid)
                        {
                            const i32 mappedIndex = MappedAxisIndex(device, code);
                            const GamepadAxis padAxis = AxisForIndex(device.mapping, mappedIndex);
                            if (static_cast<i32>(padAxis) >= 0)
                            {
                                const usize index = static_cast<usize>(padAxis);
                                state.axes[index] = device.mapping.inverted[index] ? -normalized : normalized;
                            }
                        }
                        else
                        {
                            const GamepadAxis padAxis = MapGamepadAxis(code);
                            if (static_cast<i32>(padAxis) >= 0)
                            {
                                state.axes[static_cast<usize>(padAxis)] = normalized;
                            }
                        }
                    }
                }

                if (device.joySlot >= 0 && IsBitSet(device.absBits.data(), ABS_HAT0X))
                {
                    input.joystick(device.joySlot).hats[0] = MapHatDirection(device.absValue[ABS_HAT0X],
                                                                             device.absValue[ABS_HAT0Y]);
                }
                if (device.padSlot >= 0 && device.mapping.valid &&
                    IsBitSet(device.absBits.data(), ABS_HAT0X))
                {
                    auto& state = input.gamepad(device.padSlot);
                    const i32 x = device.absValue[ABS_HAT0X];
                    const i32 y = device.absValue[ABS_HAT0Y];
                    const auto hat = [&state, &device](GamepadButton button, bool active) {
                        const usize index = static_cast<usize>(button);
                        if (device.mapping.hatBits[index] != 0)
                        {
                            state.buttons[index] = active;
                        }
                    };
                    hat(GamepadButton::DPadUp, y < 0);
                    hat(GamepadButton::DPadDown, y > 0);
                    hat(GamepadButton::DPadLeft, x < 0);
                    hat(GamepadButton::DPadRight, x > 0);
                }
            }
            for (auto it = toRemove.rbegin(); it != toRemove.rend(); ++it)
            {
                m_devices.erase(m_devices.begin() + static_cast<std::ptrdiff_t>(*it));
            }
        }

        EvdevDevice* LinuxBackend::deviceForSlot(i32 device) noexcept
        {
            for (auto& dev : m_devices)
            {
                if (dev.joySlot == device || dev.padSlot == device)
                {
                    return &dev;
                }
            }
            return nullptr;
        }

        const EvdevDevice* LinuxBackend::deviceForSlot(i32 device) const noexcept
        {
            for (const auto& dev : m_devices)
            {
                if (dev.joySlot == device || dev.padSlot == device)
                {
                    return &dev;
                }
            }
            return nullptr;
        }

        bool LinuxBackend::openForceFeedback(i32 device)
        {
            const EvdevDevice* dev = deviceForSlot(device);
            if (!dev || !dev->canFF)
            {
                return false;
            }
            return true;
        }

        bool LinuxBackend::supportsForceEffect(i32 device, ForceEffect effect) const noexcept
        {
            const EvdevDevice* dev = deviceForSlot(device);
            if (!dev || !dev->canFF)
            {
                return false;
            }
            u32 bit = 0;
            switch (effect)
            {
                case ForceEffect::Rumble: bit = FF_RUMBLE; break;
                case ForceEffect::Constant: bit = FF_CONSTANT; break;
                case ForceEffect::Periodic: bit = FF_PERIODIC; break;
                case ForceEffect::Spring: bit = FF_SPRING; break;
                default: return false;
            }
            return IsBitSet(dev->ffBits.data(), bit);
        }

        bool LinuxBackend::playRumble(i32 device, f32 low, f32 high, f32 seconds)
        {
            EvdevDevice* dev = deviceForSlot(device);
            if (!dev || !dev->canFF || !supportsForceEffect(device, ForceEffect::Rumble))
            {
                SGL_LOG_WARNING("Device {} does not support rumble", device);
                return false;
            }

            ff_effect effect{};
            effect.type = FF_RUMBLE;
            effect.id = static_cast<i16>(dev->effectId);
            effect.replay.length = static_cast<u16>(seconds > 0.0f ? seconds * 1000.0f : 500.0f);
            const auto magnitude = [](f32 value) {
                value = value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
                return static_cast<u16>(value * 65535.0f);
            };
            effect.u.rumble.strong_magnitude = magnitude(high);
            effect.u.rumble.weak_magnitude = magnitude(low);

            if (ioctl(dev->fd, EVIOCSFF, &effect) < 0)
            {
                SGL_LOG_ERROR("Could not load FF effect: {}", std::strerror(errno));
                return false;
            }
            dev->effectId = effect.id;
            SGL_LOG_INFO("Rumble started on device {}: effect {}, strong={:.0f}, weak={:.0f}, {} ms",
                         device, effect.id, high * 65535.0f, low * 65535.0f,
                         effect.replay.length);
            input_event start{};
            start.type = EV_FF;
            start.code = static_cast<u16>(effect.id);
            start.value = 1;
            if (write(dev->fd, &start, sizeof(start)) != static_cast<ssize_t>(sizeof(start)))
            {
                SGL_LOG_ERROR("Could not start FF effect: {}", std::strerror(errno));
                return false;
            }
            return true;
        }


        bool LinuxBackend::playEffect(i32 device, ForceEffect effect, f32 strength, f32 seconds)
        {
            if (effect == ForceEffect::Rumble)
            {
                return playRumble(device, strength, strength, seconds);
            }
            EvdevDevice* dev = deviceForSlot(device);
            if (!dev || !dev->canFF || !supportsForceEffect(device, effect))
            {
                SGL_LOG_WARNING("Device {} does not support effect {}", device,
                                static_cast<i32>(effect));
                return false;
            }

            ff_effect ffEffect{};
            ffEffect.id = static_cast<i16>(dev->effectId);
            ffEffect.replay.length = static_cast<u16>(seconds > 0.0f ? seconds * 1000.0f : 500.0f);
            const f32 floatValue = strength < 0.0f ? 0.0f : strength > 1.0f ? 1.0f : strength;
            const auto amplitude = static_cast<i16>(floatValue * 32767.0f);

            switch (effect)
            {
                case ForceEffect::Constant:
                    ffEffect.type = FF_CONSTANT;
                    ffEffect.u.constant.level = amplitude;
                    break;
                case ForceEffect::Periodic:
                    ffEffect.type = FF_PERIODIC;
                    ffEffect.u.periodic.waveform = FF_SINE;
                    ffEffect.u.periodic.period = 1000;
                    ffEffect.u.periodic.magnitude = amplitude;
                    break;
                case ForceEffect::Spring:
                    ffEffect.type = FF_SPRING;
                    ffEffect.u.condition[0].left_saturation = amplitude;
                    ffEffect.u.condition[0].right_saturation = amplitude;
                    ffEffect.u.condition[0].left_coeff = amplitude;
                    ffEffect.u.condition[0].right_coeff = amplitude;
                    break;
                default:
                    return false;
            }

            if (ioctl(dev->fd, EVIOCSFF, &ffEffect) < 0)
            {
                SGL_LOG_ERROR("Could not load force feedback effect: {}",
                              std::strerror(errno));
                return false;
            }
            dev->effectId = ffEffect.id;
            input_event start{};
            start.type = EV_FF;
            start.code = static_cast<u16>(ffEffect.id);
            start.value = 1;
            if (write(dev->fd, &start, sizeof(start)) != static_cast<ssize_t>(sizeof(start)))
            {
                SGL_LOG_ERROR("Could not start force feedback effect: {}",
                              std::strerror(errno));
                return false;
            }
            return true;
        }

        void LinuxBackend::stopRumble(i32 device) noexcept
        {
            EvdevDevice* dev = deviceForSlot(device);
            if (!dev || dev->effectId < 0)
            {
                return;
            }
            input_event stop{};
            stop.type = EV_FF;
            stop.code = static_cast<u16>(dev->effectId);
            stop.value = 0;
            (void)write(dev->fd, &stop, sizeof(stop));
        }

        void LinuxBackend::closeForceFeedback(i32 device) noexcept
        {
            EvdevDevice* dev = deviceForSlot(device);
            if (!dev || dev->effectId < 0)
            {
                return;
            }
            (void)ioctl(dev->fd, EVIOCRMFF, dev->effectId);
            dev->effectId = -1;
        }

        void LinuxBackend::shutdown() noexcept
        {
            for (auto& device : m_devices)
            {
                if (device.fd >= 0)
                {
                    if (device.effectId >= 0)
                    {
                        (void)ioctl(device.fd, EVIOCRMFF, device.effectId);
                        device.effectId = -1;
                    }
                    close(device.fd);
                    device.fd = -1;
                }
            }
            m_devices.clear();

            if (m_display)
            {
                if (m_context)
                {
                    glXMakeCurrent(m_display, None, nullptr);
                    glXDestroyContext(m_display, m_context);
                    m_context = nullptr;
                }
                if (m_xWindow)
                {
                    XDestroyWindow(m_display, m_xWindow);
                    m_xWindow = 0;
                }
                if (m_colormap)
                {
                    XFreeColormap(m_display, m_colormap);
                    m_colormap = 0;
                }
                XCloseDisplay(m_display);
                m_display = nullptr;
            }
            SGL_LOG_DEBUG("X11 backend fully shut down");
        }

        std::unique_ptr<PlatformBackend> createBackendImpl()
        {
            return std::make_unique<LinuxBackend>();
        }
    }

    std::unique_ptr<PlatformBackend> createBackend()
    {
        return createBackendImpl();
    }
}
