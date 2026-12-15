//
// macOS backend for libSGL.
//
// Cocoa window with a custom NSView, NSOpenGL context, event pump on the
// main thread, IOHIDManager for gamepads/joysticks, and force feedback via
// the system framework of the same name. Only Apple system frameworks are
// used; the classic (partly deprecated) APIs are deliberately used so the
// backend also builds with older SDKs.
//

#include <SGL/detail/PlatformBackend.hpp>
#include <SGL/detail/KeyMap.hpp>
#include <SGL/Log.hpp>

#import <AppKit/AppKit.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDLib.h>
#include <ForceFeedback/ForceFeedback.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// The CMake setup uses manual retain/release; consumers compiled with ARC
// should still build as well.
#if __has_feature(objc_arc)
#  define SGL_RELEASE(obj) do { (obj) = nil; } while (0)
#else
#  define SGL_RELEASE(obj) do { [(obj) release]; (obj) = nil; } while (0)
#endif

// Objective-C classes live in the global namespace; the pointer to the
// C++ backend is namespace-qualified.
namespace SGL { class BackendMac; }

@class SGLEventView, SGLWindowDelegate;

@interface SGLEventView : NSView
{
    SGL::BackendMac* m_backend;   // not owned
}
- (void)setBackend:(SGL::BackendMac*)backend;
- (void)updateTrackingAreas;
- (void)mouseEntered:(NSEvent*)event;
- (void)mouseExited:(NSEvent*)event;
@end

@interface SGLWindowDelegate : NSObject <NSWindowDelegate>
{
    SGL::BackendMac* m_backend;   // not owned
}
- (void)setBackend:(SGL::BackendMac*)backend;
- (void)windowDidBecomeKey:(NSNotification*)notification;
- (void)windowDidResignKey:(NSNotification*)notification;
- (void)windowDidEnterFullScreen:(NSNotification*)notification;
- (void)windowDidExitFullScreen:(NSNotification*)notification;
@end

namespace SGL
{
    class BackendMac;

    namespace
    {
        // Subtype of our own sentinel event that stops the event pump.
        constexpr NSInteger kSentinelSubtype = 0x53474C31;   // 'SGL1'

        // How many force feedback devices the backend manages at once.
        constexpr i32 kForceDeviceCount = 16;

        // Context passed to the IOHIDManager for each device.
        struct HidCallbackContext
        {
            BackendMac* backend{nullptr};
            usize index{0};
        };

        // A connected HID device and the input slot number it occupies.
        struct HidDeviceEntry
        {
            IOHIDDeviceRef device{nullptr};
            std::unique_ptr<HidCallbackContext> context{};
            bool gamepad{false};
            i32 slot{-1};
        };

        // An open force feedback device with its effects.
        struct ForceDeviceEntry
        {
            FFDeviceObjectReference device{nullptr};
            IOHIDDeviceRef hidDevice{nullptr};
            FFCAPABILITIES capabilities{};
            std::array<FFEffectObjectReference, 2> effects{};
            bool open{false};
        };

        bool g_appFinishedLaunching{false};

        // Modifiers arrive in flagsChanged: they do not appear in MapMacKeyCode.
        [[nodiscard]] Key MapModifierMacKeyCode(u32 keyCode) noexcept
        {
            switch (keyCode)
            {
                case 0x38: return Key::LeftShift;     // KVK_Shift
                case 0x3c: return Key::RightShift;    // KVK_RightShift
                case 0x3b: return Key::LeftControl;   // KVK_Control
                case 0x3e: return Key::RightControl;  // KVK_RightControl
                case 0x3a: return Key::LeftAlt;       // KVK_Option
                case 0x3d: return Key::RightAlt;      // KVK_RightOption
                default: return Key::Unknown;
            }
        }

        [[nodiscard]] bool IsModifierDown(u32 keyCode, NSUInteger flags) noexcept
        {
            switch (keyCode)
            {
                case 0x38:
                case 0x3c:
                    return (flags & NSShiftKeyMask) != 0;
                case 0x3b:
                case 0x3e:
                    return (flags & NSControlKeyMask) != 0;
                case 0x3a:
                case 0x3d:
                    return (flags & NSAlternateKeyMask) != 0;
                default:
                    return false;
            }
        }

        // Normalize HID device axis values to [-1,1] and triggers to [0,1].
        [[nodiscard]] f32 NormalizeHidAxis(CFIndex value, CFIndex minimum, CFIndex maximum,
                                           bool trigger) noexcept
        {
            if (maximum <= minimum)
            {
                return trigger ? 0.0f : -1.0f;
            }
            const f32 span = static_cast<f32>(maximum - minimum);
            const f32 normalized = (static_cast<f32>(value - minimum) / span);
            const f32 t = std::clamp(normalized, 0.0f, 1.0f);
            return trigger ? t : (t * 2.0f - 1.0f);
        }

        // Hat switch: 0..7 in quarter turns; some devices report 0..359 degrees.
        [[nodiscard]] HatDirection MapHatValue(CFIndex value, CFIndex minimum,
                                               CFIndex maximum) noexcept
        {
            if (value < minimum)
            {
                return HatDirection::Centered;
            }
            if (value == maximum && maximum >= 8)   // typical neutral value
            {
                return HatDirection::Centered;
            }
            const i32 sector = (maximum - minimum >= 360)
                                   ? static_cast<i32>((value - minimum) / 45)
                                   : static_cast<i32>(value - minimum);
            switch (sector % 8)
            {
                case 0: return HatDirection::Up;
                case 1: return HatDirection::UpRight;
                case 2: return HatDirection::Right;
                case 3: return HatDirection::DownRight;
                case 4: return HatDirection::Down;
                case 5: return HatDirection::DownLeft;
                case 6: return HatDirection::Left;
                case 7: return HatDirection::UpLeft;
                default: return HatDirection::Centered;
            }
        }

        // HID button usage (1-based) to the library's gamepad buttons.
        [[nodiscard]] std::optional<GamepadButton> MapGamepadButton(u32 usage) noexcept
        {
            switch (usage)
            {
                case 1:  return GamepadButton::A;
                case 2:  return GamepadButton::B;
                case 3:  return GamepadButton::X;
                case 4:  return GamepadButton::Y;
                case 5:  return GamepadButton::Back;
                case 6:  return GamepadButton::Start;
                case 7:  return GamepadButton::Guide;
                case 8:  return GamepadButton::LeftStick;
                case 9:  return GamepadButton::RightStick;
                case 10: return GamepadButton::LeftShoulder;
                case 11: return GamepadButton::RightShoulder;
                case 12: return GamepadButton::DPadUp;
                case 13: return GamepadButton::DPadRight;
                case 14: return GamepadButton::DPadDown;
                case 15: return GamepadButton::DPadLeft;
                default: return std::nullopt;
            }
        }

        // Hat switch direction to the matching DPad button (or nothing).
        [[nodiscard]] std::optional<GamepadButton> MapHatToGamepadButton(HatDirection hat) noexcept
        {
            switch (hat)
            {
                case HatDirection::Up: return GamepadButton::DPadUp;
                case HatDirection::Right: return GamepadButton::DPadRight;
                case HatDirection::Down: return GamepadButton::DPadDown;
                case HatDirection::Left: return GamepadButton::DPadLeft;
                default: return std::nullopt;
            }
        }

        // dlsym of the OpenGL framework; this yields exactly the gl::ProcResolver type.
        [[nodiscard]] void* ResolveGlProc(const char* name) noexcept
        {
            if (!name)
            {
                return nullptr;
            }
            return dlsym(RTLD_DEFAULT, name);
        }

        [[nodiscard]] CFMutableDictionaryRef CreateMatchingDictionary(u32 usage) noexcept
        {
            CFMutableDictionaryRef dict = CFDictionaryCreateMutable(
                kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
                &kCFTypeDictionaryValueCallBacks);
            if (!dict)
            {
                return nullptr;
            }
            const i32 page = kHIDPage_GenericDesktop;
            const i32 wanted = static_cast<i32>(usage);
            CFNumberRef pageNumber = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &page);
            CFNumberRef usageNumber = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &wanted);
            if (pageNumber && usageNumber)
            {
                CFDictionarySetValue(dict, CFSTR(kIOHIDDeviceUsagePageKey), pageNumber);
                CFDictionarySetValue(dict, CFSTR(kIOHIDDeviceUsageKey), usageNumber);
            }
            if (pageNumber)
            {
                CFRelease(pageNumber);
            }
            if (usageNumber)
            {
                CFRelease(usageNumber);
            }
            return dict;
        }

        void CopyHidDeviceName(IOHIDDeviceRef device, char (&out)[64]) noexcept
        {
            out[0] = '\0';
            if (!device)
            {
                return;
            }
            // "Product" is the classic IOHID property name; the matching
            // kIOHIDProductKey is missing in some SDK versions.
            CFStringRef name = static_cast<CFStringRef>(IOHIDDeviceGetProperty(device, CFSTR("Product")));
            if (!name || CFGetTypeID(name) != CFStringGetTypeID())
            {
                return;
            }
            if (!CFStringGetCString(name, out, sizeof(out), kCFStringEncodingUTF8))
            {
                out[0] = '\0';
            }
        }

        // IOHIDManager callback signatures (free functions: PascalCase).
        void OnHidDeviceMatched(void* context, IOReturn result, void* sender,
                                IOHIDDeviceRef device);
        void OnHidDeviceRemoved(void* context, IOReturn result, void* sender,
                                IOHIDDeviceRef device);
        void OnHidValueChanged(void* context, IOReturn result, void* sender,
                               IOHIDValueRef value);
    }

    // ---------------------------------------------------------------------
    // The concrete backend implementation.
    // ---------------------------------------------------------------------
    class BackendMac final : public PlatformBackend
    {
    public:
        BackendMac() noexcept = default;
        ~BackendMac() noexcept override { shutdown(); }

        bool init(const WindowConfig& config) override;
        bool createWindow(const WindowConfig& config) override;
        void pollEvents(InputSystem& input) override;
        void swapBuffers() override;
        void setTitle(std::string_view title) override;
        [[nodiscard]] ivec2 windowSize() const noexcept override;
        [[nodiscard]] ivec2 framebufferSize() const noexcept override;
        [[nodiscard]] bool shouldClose() const noexcept override;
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
        [[nodiscard]] ivec2 windowPosition() const noexcept override;
        void setWindowSize(ivec2 size) override;
        void setWindowSizeLimits(ivec2 minimum, ivec2 maximum) override;
        void setWindowOpacity(f32 opacity) override;
        [[nodiscard]] f32 windowOpacity() const noexcept override;
        [[nodiscard]] vec2 contentScale() const noexcept override;
        void setClipboardText(std::string_view text) override;
        [[nodiscard]] std::string clipboardText() const override;
        [[nodiscard]] NativeHandle nativeHandle() const noexcept override;

        [[nodiscard]] bool openForceFeedback(i32 device) override;
        [[nodiscard]] bool supportsForceEffect(i32 device, ForceEffect effect) const noexcept override;
        [[nodiscard]] bool playRumble(i32 device, f32 low, f32 high, f32 seconds) override;
        void stopRumble(i32 device) noexcept override;
        void closeForceFeedback(i32 device) noexcept override;
        void shutdown() noexcept override;

        // Input injection from the NSView and the IOHIDManager callbacks.
        void injectKeyCode(u32 keyCode, bool down) noexcept;
        void injectModifier(u32 keyCode, NSUInteger flags) noexcept;
        void injectMouseMove(NSPoint point, CGFloat viewHeight) noexcept;
        void injectMouseButton(NSInteger buttonNumber, bool down) noexcept;
        void injectScroll(f32 deltaX, f32 deltaY, bool precise) noexcept;
        void setFocused(bool focused) noexcept;
        void setHovered(bool hovered) noexcept;
        void setFullscreenState(bool fullscreen) noexcept;
        void requestClose() noexcept;
        void addHidDevice(IOHIDDeviceRef device) noexcept;
        void removeHidDevice(IOHIDDeviceRef device) noexcept;
        void updateHidValue(usize index, IOHIDValueRef value) noexcept;

    private:
        void pumpEventQueue() noexcept;
        void applyHidState(InputSystem& input) noexcept;
        void releaseWindow() noexcept;
        void releaseGl() noexcept;
        void releaseHid() noexcept;
        void releaseForceFeedback() noexcept;
        void stopEffects(ForceDeviceEntry& entry) noexcept;
        void closeForceDeviceFor(IOHIDDeviceRef device) noexcept;
        [[nodiscard]] bool hasForceDevice(i32 device) const noexcept
        {
            return device >= 0 && device < kForceDeviceCount &&
                   m_forceDevices[static_cast<usize>(device)].open;
        }

        NSApplication* m_app{nullptr};
        NSWindow* m_window{nullptr};
        SGLEventView* m_view{nullptr};
        SGLWindowDelegate* m_delegate{nullptr};
        NSOpenGLPixelFormat* m_pixelFormat{nullptr};
        NSOpenGLContext* m_glContext{nullptr};

        IOHIDManagerRef m_hidManager{nullptr};
        std::vector<HidDeviceEntry> m_hidDevices{};
        std::mutex m_hidMutex{};
        std::array<bool, static_cast<usize>(InputSystem::kGamepadCount)> m_gamepadSlotUsed{};
        std::array<bool, static_cast<usize>(InputSystem::kJoystickCount)> m_joystickSlotUsed{};
        std::array<GamepadState, static_cast<usize>(InputSystem::kGamepadCount)> m_gamepadStates{};
        std::array<JoystickState, static_cast<usize>(InputSystem::kJoystickCount)> m_joystickStates{};

        std::array<ForceDeviceEntry, static_cast<usize>(kForceDeviceCount)> m_forceDevices{};

        InputSystem* m_input{nullptr};
        bool m_initialized{false};
        bool m_hasWindow{false};
        bool m_shouldClose{false};
        bool m_shutdown{false};
        i32 m_samples{0};

        // State flags supplement the native queries where AppKit offers none.
        // Stored window values use top-left, point coordinates.
        bool m_focused{false};
        bool m_hovered{false};
        bool m_visible{false};
        bool m_iconified{false};
        bool m_maximized{false};
        bool m_fullscreen{false};
        bool m_resizable{false};
        bool m_decorated{true};
        bool m_floating{false};
        bool m_autoIconify{false};
        bool m_focusOnShow{true};
        bool m_mousePassthrough{false};
        bool m_transparentFramebuffer{false};
        ivec2 m_position{0, 0};
        ivec2 m_minSize{0, 0};
        ivec2 m_maxSize{0, 0};
        f32 m_opacity{1.0f};
    };
}

// -------------------------------------------------------------------------
// Objective-C implementations
// -------------------------------------------------------------------------

@implementation SGLEventView

- (instancetype)initWithFrame:(NSRect)frame
{
    self = [super initWithFrame:frame];
    if (self)
    {
        m_backend = nullptr;
    }
    return self;
}

- (void)setBackend:(SGL::BackendMac*)backend
{
    m_backend = backend;
}

- (BOOL)acceptsFirstResponder
{
    return YES;
}

- (BOOL)isFlipped
{
    return NO;   // locationInWindow has its origin at the bottom left; we convert it.
}

- (void)keyDown:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectKeyCode(static_cast<u32>([event keyCode]), true);
    }
}

- (void)keyUp:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectKeyCode(static_cast<u32>([event keyCode]), false);
    }
}

- (void)flagsChanged:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectModifier(static_cast<u32>([event keyCode]), [event modifierFlags]);
    }
}

- (void)mouseMoved:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectMouseMove([event locationInWindow], [self frame].size.height);
    }
}

- (void)mouseDragged:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectMouseMove([event locationInWindow], [self frame].size.height);
    }
}

- (void)mouseDown:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectMouseButton([event buttonNumber], true);
    }
}

- (void)mouseUp:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectMouseButton([event buttonNumber], false);
    }
}

- (void)rightMouseDown:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectMouseButton([event buttonNumber], true);
    }
}

- (void)rightMouseUp:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectMouseButton([event buttonNumber], false);
    }
}

- (void)otherMouseDown:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectMouseButton([event buttonNumber], true);
    }
}

- (void)otherMouseUp:(NSEvent*)event
{
    if (m_backend)
    {
        m_backend->injectMouseButton([event buttonNumber], false);
    }
}

- (void)scrollWheel:(NSEvent*)event
{
    if (!m_backend)
    {
        return;
    }
    const BOOL precise = [event hasPreciseScrollingDeltas];
    const f32 scale = precise ? (1.0f / 16.0f) : 1.0f;   // pixels or lines
    m_backend->injectScroll(static_cast<f32>([event scrollingDeltaX]) * scale,
                            static_cast<f32>([event scrollingDeltaY]) * scale,
                            precise != NO);
}

- (void)updateTrackingAreas
{
    [super updateTrackingAreas];
    for (NSTrackingArea* area in [self trackingAreas])
    {
        if ([area owner] == self)
        {
            [self removeTrackingArea:area];
        }
    }
    const NSTrackingAreaOptions options = static_cast<NSTrackingAreaOptions>(
        NSTrackingMouseEnteredAndExited | NSTrackingActiveAlways | NSTrackingInVisibleRect);
    NSTrackingArea* area = [[NSTrackingArea alloc] initWithRect:[self bounds]
                                                        options:options
                                                          owner:self
                                                       userInfo:nil];
    if (area)
    {
        [self addTrackingArea:area];
        SGL_RELEASE(area);
    }
}

- (void)mouseEntered:(NSEvent*)event
{
    (void)event;
    if (m_backend)
    {
        m_backend->setHovered(true);
    }
}

- (void)mouseExited:(NSEvent*)event
{
    (void)event;
    if (m_backend)
    {
        m_backend->setHovered(false);
    }
}

@end

@implementation SGLWindowDelegate

- (void)setBackend:(SGL::BackendMac*)backend
{
    m_backend = backend;
}

- (BOOL)windowShouldClose:(NSWindow*)sender
{
    (void)sender;
    if (m_backend)
    {
        m_backend->requestClose();
    }
    return NO;   // The window stays alive until the backend's shutdown().
}

- (void)windowDidBecomeKey:(NSNotification*)notification
{
    (void)notification;
    if (m_backend)
    {
        m_backend->setFocused(true);
    }
}

- (void)windowDidResignKey:(NSNotification*)notification
{
    (void)notification;
    if (m_backend)
    {
        m_backend->setFocused(false);
    }
}

- (void)windowDidEnterFullScreen:(NSNotification*)notification
{
    (void)notification;
    if (m_backend)
    {
        m_backend->setFullscreenState(true);
    }
}

- (void)windowDidExitFullScreen:(NSNotification*)notification
{
    (void)notification;
    if (m_backend)
    {
        m_backend->setFullscreenState(false);
    }
}

@end

namespace SGL
{
    namespace
    {
        void OnHidDeviceMatched(void* context, IOReturn result, void* sender,
                                IOHIDDeviceRef device)
        {
            (void)sender;
            if (result != kIOReturnSuccess || !context || !device)
            {
                return;
            }
            static_cast<BackendMac*>(context)->addHidDevice(device);
        }

        void OnHidDeviceRemoved(void* context, IOReturn result, void* sender,
                                IOHIDDeviceRef device)
        {
            (void)result;
            (void)sender;
            if (!context || !device)
            {
                return;
            }
            static_cast<BackendMac*>(context)->removeHidDevice(device);
        }

        void OnHidValueChanged(void* context, IOReturn result, void* sender,
                               IOHIDValueRef value)
        {
            (void)sender;
            if (result != kIOReturnSuccess || !context || !value)
            {
                return;
            }
            HidCallbackContext* info = static_cast<HidCallbackContext*>(context);
            if (info->backend)
            {
                info->backend->updateHidValue(info->index, value);
            }
        }
    }

    // ---------------------------------------------------------------------
    // PlatformBackend
    // ---------------------------------------------------------------------

    bool BackendMac::init(const WindowConfig& config)
    {
        (void)config;
        if (m_initialized)
        {
            return true;
        }

        m_app = [NSApplication sharedApplication];
        if (!m_app)
        {
            SGL_LOG_ERROR("macOS backend: failed to create NSApplication.");
            return false;
        }
        [m_app setActivationPolicy:NSApplicationActivationPolicyRegular];
        if (!g_appFinishedLaunching)
        {
            [m_app finishLaunching];
            g_appFinishedLaunching = true;
        }

        m_hidManager = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
        if (!m_hidManager)
        {
            SGL_LOG_ERROR("macOS backend: failed to create IOHIDManager.");
            return false;
        }

        CFMutableDictionaryRef joystick = CreateMatchingDictionary(kHIDUsage_GD_Joystick);
        CFMutableDictionaryRef gamepad = CreateMatchingDictionary(kHIDUsage_GD_GamePad);
        if (!joystick || !gamepad)
        {
            SGL_LOG_ERROR("macOS backend: failed to create HID matching dictionaries.");
            if (joystick) CFRelease(joystick);
            if (gamepad) CFRelease(gamepad);
            return false;
        }
        const void* matchingValues[2] = {joystick, gamepad};
        CFArrayRef matching = CFArrayCreate(kCFAllocatorDefault, matchingValues, 2,
                                            &kCFTypeArrayCallBacks);
        if (!matching)
        {
            SGL_LOG_ERROR("macOS backend: failed to create HID matching array.");
            CFRelease(joystick);
            CFRelease(gamepad);
            return false;
        }
        IOHIDManagerSetDeviceMatchingMultiple(m_hidManager, matching);
        CFRelease(matching);
        CFRelease(joystick);
        CFRelease(gamepad);

        IOHIDManagerRegisterDeviceMatchingCallback(m_hidManager, &OnHidDeviceMatched, this);
        IOHIDManagerRegisterDeviceRemovalCallback(m_hidManager, &OnHidDeviceRemoved, this);
        IOHIDManagerScheduleWithRunLoop(m_hidManager, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
        const IOReturn opened = IOHIDManagerOpen(m_hidManager, kIOHIDOptionsTypeNone);
        if (opened != kIOReturnSuccess)
        {
            SGL_LOG_WARNING("macOS backend: IOHIDManagerOpen failed (code {}).", opened);
        }

        m_initialized = true;
        SGL_LOG_INFO("macOS backend: NSApplication and HID subsystem initialized.");
        return true;
    }

    bool BackendMac::createWindow(const WindowConfig& config)
    {
        if (m_hasWindow)
        {
            SGL_LOG_WARNING("macOS backend: a window already exists.");
            return false;
        }

        NSOpenGLPixelFormatAttribute attributes[16]{};
        usize count = 0;
        const auto addValue = [&attributes, &count](NSOpenGLPixelFormatAttribute attribute,
                                                     NSOpenGLPixelFormatAttribute value) noexcept
        {
            if (count + 2 <= std::size(attributes))
            {
                attributes[count++] = attribute;
                attributes[count++] = value;
            }
        };
        const auto addFlag = [&attributes, &count](NSOpenGLPixelFormatAttribute attribute) noexcept
        {
            if (count + 1 <= std::size(attributes))
            {
                attributes[count++] = attribute;
            }
        };

        const NSOpenGLPixelFormatAttribute profile =
            (config.profile == GlProfile::Core)
                ? static_cast<NSOpenGLPixelFormatAttribute>(NSOpenGLProfileVersion4_1Core)
                : static_cast<NSOpenGLPixelFormatAttribute>(NSOpenGLProfileVersionLegacy);
        addValue(NSOpenGLPFAOpenGLProfile, profile);
        addFlag(NSOpenGLPFADoubleBuffer);
        addValue(NSOpenGLPFAColorSize, 32);
        addValue(NSOpenGLPFAAlphaSize, 8);
        addValue(NSOpenGLPFADepthSize, 24);
        addValue(NSOpenGLPFAStencilSize, 8);
        addFlag(NSOpenGLPFAAccelerated);
        if (config.samples > 0)
        {
            addValue(NSOpenGLPFASampleBuffers, 1);
            addValue(NSOpenGLPFASamples,
                     static_cast<NSOpenGLPixelFormatAttribute>(config.samples));
            addFlag(NSOpenGLPFAMultisample);
        }
        attributes[count] = 0;   // Terminator

        m_pixelFormat = [[NSOpenGLPixelFormat alloc] initWithAttributes:attributes];
        if (!m_pixelFormat)
        {
            SGL_LOG_ERROR("macOS backend: failed to create NSOpenGLPixelFormat.");
            return false;
        }

        GLint actualSamples = 0;
        [m_pixelFormat getValues:&actualSamples
                    forAttribute:NSOpenGLPFASamples
                 forVirtualScreen:0];
        m_samples = static_cast<i32>(actualSamples);

        m_glContext = [[NSOpenGLContext alloc] initWithFormat:m_pixelFormat shareContext:nil];
        if (!m_glContext)
        {
            SGL_LOG_ERROR("macOS backend: failed to create NSOpenGLContext.");
            releaseGl();
            return false;
        }
        const GLint swapInterval = config.vsync ? 1 : 0;
        [m_glContext setValues:&swapInterval forParameter:NSOpenGLCPSwapInterval];

        const i32 width = std::max(1, config.width);
        const i32 height = std::max(1, config.height);
        NSRect contentRect = NSMakeRect(0.0, 0.0, static_cast<CGFloat>(width),
                                        static_cast<CGFloat>(height));
        NSWindowStyleMask style = static_cast<NSWindowStyleMask>(
            NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
            NSWindowStyleMaskMiniaturizable);
        if (config.resizable)
        {
            style = static_cast<NSWindowStyleMask>(style | NSWindowStyleMaskResizable);
        }
        if (config.fullscreen)
        {
            style = NSWindowStyleMaskBorderless;
            NSScreen* screen = [NSScreen mainScreen];
            if (screen)
            {
                contentRect = [screen frame];
            }
        }

        m_window = [[NSWindow alloc] initWithContentRect:contentRect
                                               styleMask:style
                                                 backing:NSBackingStoreBuffered
                                                   defer:NO];
        if (!m_window)
        {
            SGL_LOG_ERROR("macOS backend: failed to create NSWindow.");
            releaseGl();
            return false;
        }
        if (config.fullscreen)
        {
            // Existing NSWindow system bars are deliberately left untouched;
            // a borderless window on the main screen is the portable variant.
            [m_window setLevel:NSMainMenuWindowLevel + 1];
        }
        else
        {
            [m_window center];
        }
        [m_window setTitle:[NSString stringWithUTF8String:(config.title ? config.title : "SGL")]];
        [m_window setAcceptsMouseMovedEvents:YES];

        m_view = [[SGLEventView alloc] initWithFrame:NSMakeRect(0.0, 0.0,
                                                                contentRect.size.width,
                                                                contentRect.size.height)];
        m_delegate = [[SGLWindowDelegate alloc] init];
        [m_view setBackend:this];
        [m_delegate setBackend:this];
        [m_window setContentView:m_view];
        [m_window setDelegate:m_delegate];
        [m_window makeFirstResponder:m_view];

        [m_glContext setView:m_view];
        [m_glContext makeCurrentContext];

        [m_app activateIgnoringOtherApps:YES];
        [m_window makeKeyAndOrderFront:nil];

        m_hasWindow = true;
        m_shouldClose = false;
        SGL_LOG_INFO("macOS backend: window {}x{} created (samples: {}, profile: {}).",
                     width, height, m_samples,
                     config.profile == GlProfile::Core ? "Core 4.1" : "Legacy 2.1");
        return true;
    }

    void BackendMac::pollEvents(InputSystem& input)
    {
        // Window::pollEvents already ran snapshot(); here only events are injected.
        m_input = &input;

        if (m_app && m_hasWindow)
        {
            if ([NSThread isMainThread])
            {
                pumpEventQueue();
            }
            else
            {
                // Cocoa requires the event pump to run on the main thread.
                BackendMac* backend = this;
                dispatch_sync(dispatch_get_main_queue(), ^{
                    backend->pumpEventQueue();
                });
            }
        }
        applyHidState(input);
        m_input = nullptr;
    }

    void BackendMac::pumpEventQueue() noexcept
    {
        // nextEventMatchingMask with untilDate:nil waits until the next event.
        // A self-posted sentinel event stops the loop even when no Cocoa events
        // are pending (HID callbacks keep running via the main run loop).

        NSEvent* sentinel = [NSEvent otherEventWithType:NSApplicationDefined
                                              location:NSMakePoint(0.0, 0.0)
                                         modifierFlags:0
                                             timestamp:0.0
                                         windowNumber:0
                                              context:nil
                                              subtype:kSentinelSubtype
                                                data1:0
                                                data2:0];
        if (!sentinel)
        {
            return;
        }
        [NSApp postEvent:sentinel atStart:NO];
        for (;;)
        {
            NSEvent* event = [NSApp nextEventMatchingMask:NSAnyEventMask
                                                untilDate:nil
                                                   inMode:NSDefaultRunLoopMode
                                                  dequeue:YES];
            if (!event)
            {
                break;
            }
            if (event == sentinel ||
                ([event type] == NSApplicationDefined && [event subtype] == kSentinelSubtype))
            {
                break;
            }
            [NSApp sendEvent:event];
        }
    }

    void BackendMac::swapBuffers()
    {
        if (m_glContext)
        {
            [m_glContext flushBuffer];
        }
    }

    void BackendMac::setTitle(std::string_view title)
    {
        if (!m_window)
        {
            return;
        }
        const void* bytes = title.empty() ? "" : title.data();
        NSString* string = [[NSString alloc] initWithBytes:bytes
                                                    length:title.size()
                                                  encoding:NSUTF8StringEncoding];
        if (!string)
        {
            SGL_LOG_WARNING("macOS backend: cannot decode the window title as UTF-8.");
            return;
        }
        [m_window setTitle:string];
        SGL_RELEASE(string);
    }

    ivec2 BackendMac::windowSize() const noexcept
    {
        if (!m_view)
        {
            return {0, 0};
        }
        const NSRect frame = [m_view frame];
        return {static_cast<i32>(frame.size.width), static_cast<i32>(frame.size.height)};
    }

    ivec2 BackendMac::framebufferSize() const noexcept
    {
        const ivec2 points = windowSize();
        const CGFloat scale = m_window ? [m_window backingScaleFactor] : 1.0;
        return {static_cast<i32>(std::lround(static_cast<f64>(points.x) * scale)),
                static_cast<i32>(std::lround(static_cast<f64>(points.y) * scale))};
    }

    bool BackendMac::shouldClose() const noexcept
    {
        return m_shouldClose;
    }

    gl::ProcResolver BackendMac::glResolver() noexcept
    {
        return &ResolveGlProc;
    }

    // ---------------------------------------------------------------------
    // Window state API
    // ---------------------------------------------------------------------

    ivec2 BackendMac::screenSize() const noexcept
    {
        NSScreen* screen = m_window ? [m_window screen] : nil;
        if (!screen)
        {
            screen = [NSScreen mainScreen];
        }
        if (!screen)
        {
            return {0, 0};
        }
        const NSRect frame = [screen frame];
        const CGFloat scale = [screen backingScaleFactor];
        const f64 factor = (scale > 0.0 && std::isfinite(scale))
                               ? static_cast<f64>(scale) : 1.0;
        return {static_cast<i32>(std::lround(static_cast<f64>(frame.size.width) * factor)),
                static_cast<i32>(std::lround(static_cast<f64>(frame.size.height) * factor))};
    }

    bool BackendMac::getWindowState(WindowAttrib attrib) const noexcept
    {
        const NSWindowStyleMask style = m_window ? [m_window styleMask]
                                                 : static_cast<NSWindowStyleMask>(0);
        switch (attrib)
        {
            case WindowAttrib::Focused:
                return m_focused || (m_window && [m_window isKeyWindow]);
            case WindowAttrib::Hovered:
                return m_hovered;
            case WindowAttrib::Visible:
                return m_window ? ([m_window isVisible] && ![m_window isMiniaturized])
                                : m_visible;
            case WindowAttrib::Iconified:
                return m_window ? ([m_window isMiniaturized] != NO) : m_iconified;
            case WindowAttrib::Maximized:
                return m_window ? ([m_window isZoomed] != NO) : m_maximized;
            case WindowAttrib::Fullscreen:
                return m_fullscreen || ((style & NSWindowStyleMaskFullScreen) != 0);
            case WindowAttrib::Resizable:
                return m_window ? ((style & NSWindowStyleMaskResizable) != 0) : m_resizable;
            case WindowAttrib::Decorated:
                return m_window ? ((style & NSWindowStyleMaskTitled) != 0) : m_decorated;
            case WindowAttrib::Floating:
                return m_floating;
            case WindowAttrib::Doublebuffer:
                return true;
            case WindowAttrib::AutoIconify:
                return m_autoIconify;
            case WindowAttrib::FocusOnShow:
                return m_focusOnShow;
            case WindowAttrib::MousePassthrough:
                return m_mousePassthrough;
            case WindowAttrib::TransparentFramebuffer:
                return m_transparentFramebuffer;
            default:
                return false;
        }
    }

    i32 BackendMac::getWindowAttribute(WindowAttrib attrib) const noexcept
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
            case WindowAttrib::Doublebuffer: return 1;
            case WindowAttrib::ContextVersionMajor: return version.major;
            case WindowAttrib::ContextVersionMinor: return version.minor;
            // AppKit offers no portable display-mode query for this value.
            case WindowAttrib::RefreshRate: return 60;
            default: return 0;
        }
    }

    void BackendMac::setWindowState(WindowAttrib attrib, bool value)
    {
        if (!m_window)
        {
            SGL_LOG_DEBUG("macOS backend: ignoring window attribute {} without a native window.",
                          static_cast<i32>(attrib));
            return;
        }
        switch (attrib)
        {
            case WindowAttrib::Visible:
                if (value) showWindow(); else hideWindow();
                break;
            case WindowAttrib::Focused:
                if (value)
                {
                    focusWindow();
                }
                else
                {
                    SGL_LOG_DEBUG("macOS backend: cannot unfocus a window; ignoring request.");
                }
                break;
            case WindowAttrib::Iconified:
                if (value) iconifyWindow(); else restoreWindow();
                break;
            case WindowAttrib::Maximized:
                m_maximized = value;
                if (([m_window isZoomed] != NO) != value)
                {
                    [m_window zoom:nil];
                }
                break;
            case WindowAttrib::Resizable:
                m_resizable = value;
                @try
                {
                    NSWindowStyleMask mask = [m_window styleMask];
                    mask = value
                        ? static_cast<NSWindowStyleMask>(mask | NSWindowStyleMaskResizable)
                        : static_cast<NSWindowStyleMask>(mask & ~NSWindowStyleMaskResizable);
                    [m_window setStyleMask:mask];
                }
                @catch (NSException*)
                {
                    SGL_LOG_DEBUG("macOS backend: AppKit rejected the resizable style change.");
                }
                break;
            case WindowAttrib::Decorated:
                m_decorated = value;
                @try
                {
                    const NSWindowStyleMask chrome = static_cast<NSWindowStyleMask>(
                        NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                        NSWindowStyleMaskMiniaturizable);
                    NSWindowStyleMask mask = [m_window styleMask];
                    mask = value ? static_cast<NSWindowStyleMask>(mask | chrome)
                                 : static_cast<NSWindowStyleMask>(mask & ~chrome);
                    [m_window setStyleMask:mask];
                }
                @catch (NSException*)
                {
                    SGL_LOG_DEBUG("macOS backend: AppKit rejected the decoration style change.");
                }
                break;
            case WindowAttrib::Floating:
                m_floating = value;
                [m_window setLevel:(value ? NSFloatingWindowLevel : NSNormalWindowLevel)];
                break;
            case WindowAttrib::Fullscreen:
                if (m_fullscreen != value)
                {
                    m_fullscreen = value;
                    [m_window toggleFullScreen:nil];
                }
                break;
            case WindowAttrib::AutoIconify:
                m_autoIconify = value;
                break;
            case WindowAttrib::FocusOnShow:
                m_focusOnShow = value;
                break;
            case WindowAttrib::Hovered:
                m_hovered = value;
                break;
            case WindowAttrib::MousePassthrough:
                m_mousePassthrough = value;
                [m_window setIgnoresMouseEvents:(value ? YES : NO)];
                break;
            case WindowAttrib::TransparentFramebuffer:
                m_transparentFramebuffer = value;
                [m_window setOpaque:(value ? NO : YES)];
                break;
            default:
                SGL_LOG_DEBUG("macOS backend: window attribute {} cannot be set; ignoring.",
                              static_cast<i32>(attrib));
                break;
        }
    }

    void BackendMac::showWindow()
    {
        if (m_window)
        {
            [m_window orderFront:nil];
            m_visible = true;
        }
    }

    void BackendMac::hideWindow()
    {
        if (m_window)
        {
            [m_window orderOut:nil];
            m_visible = false;
        }
    }

    void BackendMac::focusWindow()
    {
        if (m_window)
        {
            NSApplication* app = m_app ? m_app : [NSApplication sharedApplication];
            [app activateIgnoringOtherApps:YES];
            [m_window makeKeyAndOrderFront:nil];
            m_focused = true;
        }
    }

    void BackendMac::iconifyWindow()
    {
        if (m_window)
        {
            [m_window miniaturize:nil];
            m_iconified = true;
        }
    }

    void BackendMac::maximizeWindow()
    {
        setWindowState(WindowAttrib::Maximized, true);
    }

    void BackendMac::restoreWindow()
    {
        if (!m_window)
        {
            return;
        }
        if ([m_window isMiniaturized])
        {
            [m_window deminiaturize:nil];
        }
        if ([m_window isZoomed])
        {
            [m_window zoom:nil];
        }
        [m_window orderFront:nil];
        m_iconified = false;
        m_maximized = false;
        m_visible = true;
    }

    void BackendMac::requestAttention()
    {
        NSApplication* app = m_app ? m_app : [NSApplication sharedApplication];
        if (app)
        {
            [app requestUserAttention:NSInformationalRequest];
        }
    }

    void BackendMac::setWindowPosition(ivec2 position)
    {
        m_position = position;
        if (!m_window)
        {
            return;
        }
        const NSRect frame = [m_window frame];
        NSScreen* screen = [m_window screen];
        if (!screen)
        {
            screen = [NSScreen mainScreen];
        }
        const CGFloat screenHeight = screen ? [screen frame].size.height : frame.size.height;
        // Cocoa frames use a bottom-left origin; the public API uses top-left.
        const CGFloat x = static_cast<CGFloat>(position.x);
        const CGFloat y = screenHeight - static_cast<CGFloat>(position.y) - frame.size.height;
        [m_window setFrame:NSMakeRect(x, y, frame.size.width, frame.size.height) display:YES];
    }

    ivec2 BackendMac::windowPosition() const noexcept
    {
        if (!m_window)
        {
            return m_position;
        }
        const NSRect frame = [m_window frame];
        NSScreen* screen = [m_window screen];
        if (!screen)
        {
            screen = [NSScreen mainScreen];
        }
        const CGFloat screenHeight = screen ? [screen frame].size.height : frame.size.height;
        return {static_cast<i32>(std::lround(static_cast<f64>(frame.origin.x))),
                static_cast<i32>(std::lround(
                    static_cast<f64>(screenHeight - frame.origin.y - frame.size.height)))};
    }

    void BackendMac::setWindowSize(ivec2 size)
    {
        if (!m_window)
        {
            return;
        }
        const NSRect frame = [m_window frame];
        const NSRect content = [m_window contentRectForFrameRect:frame];
        const CGFloat borderWidth = frame.size.width - content.size.width;
        const CGFloat borderHeight = frame.size.height - content.size.height;
        const CGFloat width = std::max<CGFloat>(1.0, static_cast<CGFloat>(size.x));
        const CGFloat height = std::max<CGFloat>(1.0, static_cast<CGFloat>(size.y));
        [m_window setFrame:NSMakeRect(frame.origin.x, frame.origin.y,
                                      width + borderWidth, height + borderHeight)
                   display:YES];
    }

    void BackendMac::setWindowSizeLimits(ivec2 minimum, ivec2 maximum)
    {
        m_minSize = minimum;
        m_maxSize = maximum;
        if (!m_window)
        {
            return;
        }
        const NSSize minSize = NSMakeSize(static_cast<CGFloat>(std::max(0, minimum.x)),
                                          static_cast<CGFloat>(std::max(0, minimum.y)));
        constexpr CGFloat kUnbounded = 100000.0;
        const NSSize maxSize = NSMakeSize(
            maximum.x > 0 ? static_cast<CGFloat>(maximum.x) : kUnbounded,
            maximum.y > 0 ? static_cast<CGFloat>(maximum.y) : kUnbounded);
        [m_window setContentMinSize:minSize];
        [m_window setContentMaxSize:maxSize];
    }

    void BackendMac::setWindowOpacity(f32 opacity)
    {
        m_opacity = std::clamp(opacity, 0.0f, 1.0f);
        if (m_window)
        {
            [m_window setAlphaValue:static_cast<CGFloat>(m_opacity)];
        }
    }

    f32 BackendMac::windowOpacity() const noexcept
    {
        return m_window ? static_cast<f32>([m_window alphaValue]) : m_opacity;
    }

    vec2 BackendMac::contentScale() const noexcept
    {
        const CGFloat scale = m_window ? [m_window backingScaleFactor] : 1.0;
        const f32 factor = (scale > 0.0 && std::isfinite(scale))
                               ? static_cast<f32>(scale) : 1.0f;
        return {factor, factor};
    }

    void BackendMac::setClipboardText(std::string_view text)
    {
        @autoreleasepool
        {
            NSPasteboard* board = [NSPasteboard generalPasteboard];
            if (!board)
            {
                SGL_LOG_DEBUG("macOS backend: the pasteboard is unavailable.");
                return;
            }
            [board clearContents];
            const void* bytes = text.empty() ? "" : text.data();
            NSString* string = [[NSString alloc] initWithBytes:bytes
                                                        length:text.size()
                                                      encoding:NSUTF8StringEncoding];
            if (!string)
            {
                SGL_LOG_WARNING("macOS backend: cannot decode clipboard text as UTF-8.");
                return;
            }
            const BOOL written = [board setString:string forType:NSPasteboardTypeString];
            SGL_RELEASE(string);
            if (!written)
            {
                SGL_LOG_DEBUG("macOS backend: writing to the pasteboard failed.");
            }
        }
    }

    std::string BackendMac::clipboardText() const
    {
        @autoreleasepool
        {
            NSPasteboard* board = [NSPasteboard generalPasteboard];
            if (!board)
            {
                return {};
            }
            NSString* string = [board stringForType:NSPasteboardTypeString];
            if (!string)
            {
                return {};
            }
            const NSUInteger length = [string lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
            if (length == 0)
            {
                return {};
            }
            std::string result(static_cast<usize>(length), '\0');
            NSUInteger used = 0;
            const BOOL ok = [string getBytes:result.data()
                                   maxLength:length
                                  usedLength:&used
                                    encoding:NSUTF8StringEncoding
                                     options:0
                                       range:NSMakeRange(0, [string length])
                              remainingRange:nullptr];
            if (!ok)
            {
                return {};
            }
            result.resize(static_cast<usize>(used));
            return result;
        }
    }

    NativeHandle BackendMac::nativeHandle() const noexcept
    {
        return reinterpret_cast<NativeHandle>(m_window);
    }

    // ---------------------------------------------------------------------
    // Injection of Cocoa events
    // ---------------------------------------------------------------------

    void BackendMac::injectKeyCode(u32 keyCode, bool down) noexcept
    {
        if (!m_input)
        {
            return;
        }
        const Key key = MapMacKeyCode(keyCode);
        if (key != Key::Unknown)
        {
            m_input->injectKey(key, down);
        }
    }

    void BackendMac::injectModifier(u32 keyCode, NSUInteger flags) noexcept
    {
        if (!m_input)
        {
            return;
        }
        const Key key = MapModifierMacKeyCode(keyCode);
        if (key != Key::Unknown)
        {
            m_input->injectKey(key, IsModifierDown(keyCode, flags));
        }
    }

    void BackendMac::injectMouseMove(NSPoint point, CGFloat viewHeight) noexcept
    {
        if (!m_input)
        {
            return;
        }
        // Cocoa: origin at bottom left -> SGL: origin at top left.
        const i32 x = static_cast<i32>(std::lround(static_cast<f64>(point.x)));
        const i32 y = static_cast<i32>(std::lround(static_cast<f64>(viewHeight - point.y)));
        m_input->injectMouseMove({x, y});
    }

    void BackendMac::injectMouseButton(NSInteger buttonNumber, bool down) noexcept
    {
        if (!m_input || buttonNumber < 0 ||
            buttonNumber >= static_cast<NSInteger>(MouseButton::Count))
        {
            return;
        }
        m_input->injectMouseButton(static_cast<MouseButton>(buttonNumber), down);
    }

    void BackendMac::injectScroll(f32 deltaX, f32 deltaY, bool precise) noexcept
    {
        (void)precise;
        if (!m_input)
        {
            return;
        }
        const f32 delta = (std::abs(deltaY) > std::abs(deltaX)) ? deltaY : deltaX;
        m_input->injectWheel(delta);
    }

    void BackendMac::setFocused(bool focused) noexcept
    {
        m_focused = focused;
    }

    void BackendMac::setHovered(bool hovered) noexcept
    {
        m_hovered = hovered;
    }

    void BackendMac::setFullscreenState(bool fullscreen) noexcept
    {
        m_fullscreen = fullscreen;
    }

    void BackendMac::requestClose() noexcept
    {
        m_shouldClose = true;
        SGL_LOG_INFO("macOS backend: window close requested.");
    }

    // ---------------------------------------------------------------------
    // IOHIDManager: hotplug and input values
    // ---------------------------------------------------------------------

    void BackendMac::addHidDevice(IOHIDDeviceRef device) noexcept
    {
        if (!device)
        {
            return;
        }
        i32 usage = 0;
        CFNumberRef usageNumber = static_cast<CFNumberRef>(
            IOHIDDeviceGetProperty(device, CFSTR(kIOHIDDeviceUsageKey)));
        if (usageNumber && CFGetTypeID(usageNumber) == CFNumberGetTypeID())
        {
            CFNumberGetValue(usageNumber, kCFNumberSInt32Type, &usage);
        }
        const bool gamepad = (usage == static_cast<i32>(kHIDUsage_GD_GamePad));

        std::lock_guard<std::mutex> lock(m_hidMutex);
        // Already registered? (Hotplug callbacks may fire more than once.)
        for (const HidDeviceEntry& entry : m_hidDevices)
        {
            if (entry.device == device)
            {
                return;
            }
        }

        i32 slot = -1;
        if (gamepad)
        {
            for (usize i = 0; i < m_gamepadSlotUsed.size(); ++i)
            {
                if (!m_gamepadSlotUsed[i])
                {
                    slot = static_cast<i32>(i);
                    m_gamepadSlotUsed[i] = true;
                    break;
                }
            }
        }
        else
        {
            for (usize i = 0; i < m_joystickSlotUsed.size(); ++i)
            {
                if (!m_joystickSlotUsed[i])
                {
                    slot = static_cast<i32>(i);
                    m_joystickSlotUsed[i] = true;
                    break;
                }
            }
        }
        if (slot < 0)
        {
            SGL_LOG_WARNING("macOS backend: no free {} slot for HID device.",
                            gamepad ? "gamepad" : "joystick");
            return;
        }

        HidDeviceEntry entry{};
        entry.device = device;
        entry.gamepad = gamepad;
        entry.slot = slot;
        entry.context = std::make_unique<HidCallbackContext>();
        entry.context->backend = this;
        entry.context->index = m_hidDevices.size();
        CFRetain(device);
        m_hidDevices.push_back(std::move(entry));

        IOHIDDeviceRegisterInputValueCallback(device, &OnHidValueChanged,
                                              m_hidDevices.back().context.get());
        IOHIDDeviceScheduleWithRunLoop(device, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
        const IOReturn opened = IOHIDDeviceOpen(device, kIOHIDOptionsTypeNone);
        if (opened != kIOReturnSuccess)
        {
            SGL_LOG_WARNING("macOS backend: IOHIDDeviceOpen failed (code {}).", opened);
        }

        if (gamepad)
        {
            GamepadState& state = m_gamepadStates[static_cast<usize>(slot)];
            state = GamepadState{};
            state.connected = true;
            CopyHidDeviceName(device, state.name);
            SGL_LOG_INFO("macOS backend: gamepad '{}' connected to slot {}.",
                         state.name, slot);
        }
        else
        {
            JoystickState& state = m_joystickStates[static_cast<usize>(slot)];
            state = JoystickState{};
            state.connected = true;
            CopyHidDeviceName(device, state.name);
            SGL_LOG_INFO("macOS backend: joystick '{}' connected to slot {}.",
                         state.name, slot);
        }
    }

    void BackendMac::removeHidDevice(IOHIDDeviceRef device) noexcept
    {
        if (!device)
        {
            return;
        }
        closeForceDeviceFor(device);

        std::lock_guard<std::mutex> lock(m_hidMutex);
        const usize index = [&]() -> usize
        {
            for (usize i = 0; i < m_hidDevices.size(); ++i)
            {
                if (m_hidDevices[i].device == device)
                {
                    return i;
                }
            }
            return m_hidDevices.size();
        }();
        if (index == m_hidDevices.size())
        {
            return;
        }

        HidDeviceEntry& entry = m_hidDevices[index];
        IOHIDDeviceRegisterInputValueCallback(device, nullptr, nullptr);
        IOHIDDeviceUnscheduleFromRunLoop(device, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
        IOHIDDeviceClose(device, kIOHIDOptionsTypeNone);

        if (entry.gamepad && entry.slot >= 0 &&
            entry.slot < static_cast<i32>(m_gamepadSlotUsed.size()))
        {
            m_gamepadSlotUsed[static_cast<usize>(entry.slot)] = false;
            m_gamepadStates[static_cast<usize>(entry.slot)] = GamepadState{};
        }
        else if (entry.slot >= 0 && entry.slot < static_cast<i32>(m_joystickSlotUsed.size()))
        {
            m_joystickSlotUsed[static_cast<usize>(entry.slot)] = false;
            m_joystickStates[static_cast<usize>(entry.slot)] = JoystickState{};
        }
        SGL_LOG_INFO("macOS backend: HID device at slot {} removed.", entry.slot);

        CFRelease(device);
        m_hidDevices.erase(m_hidDevices.begin() + static_cast<std::ptrdiff_t>(index));
        // The contexts of the remaining devices now carry new indices.
        for (usize i = 0; i < m_hidDevices.size(); ++i)
        {
            if (m_hidDevices[i].context)
            {
                m_hidDevices[i].context->index = i;
            }
        }
    }

    void BackendMac::updateHidValue(usize index, IOHIDValueRef value) noexcept
    {
        std::lock_guard<std::mutex> lock(m_hidMutex);
        if (index >= m_hidDevices.size())
        {
            return;
        }
        const HidDeviceEntry& entry = m_hidDevices[index];
        if (entry.slot < 0 || !value)
        {
            return;
        }

        IOHIDElementRef element = IOHIDValueGetElement(value);
        if (!element)
        {
            return;
        }
        const u32 page = IOHIDElementGetUsagePage(element);
        const u32 usage = IOHIDElementGetUsage(element);
        const CFIndex raw = IOHIDValueGetIntegerValue(value);
        const CFIndex minimum = IOHIDElementGetLogicalMin(element);
        const CFIndex maximum = IOHIDElementGetLogicalMax(element);

        if (page == kHIDPage_GenericDesktop)
        {
            const bool trigger = (usage == kHIDUsage_GD_Z || usage == kHIDUsage_GD_Rz);
            const f32 axisValue = NormalizeHidAxis(raw, minimum, maximum, trigger);
            if (entry.gamepad)
            {
                GamepadState& state = m_gamepadStates[static_cast<usize>(entry.slot)];
                switch (usage)
                {
                    case kHIDUsage_GD_X:  state.axes[static_cast<usize>(GamepadAxis::LeftX)] = axisValue; break;
                    case kHIDUsage_GD_Y:  state.axes[static_cast<usize>(GamepadAxis::LeftY)] = axisValue; break;
                    case kHIDUsage_GD_Z:  state.axes[static_cast<usize>(GamepadAxis::LeftTrigger)] = axisValue; break;
                    case kHIDUsage_GD_Rx: state.axes[static_cast<usize>(GamepadAxis::RightX)] = axisValue; break;
                    case kHIDUsage_GD_Ry: state.axes[static_cast<usize>(GamepadAxis::RightY)] = axisValue; break;
                    case kHIDUsage_GD_Rz: state.axes[static_cast<usize>(GamepadAxis::RightTrigger)] = axisValue; break;
                    case kHIDUsage_GD_Hatswitch:
                        if (const auto dpad = MapHatToGamepadButton(
                                MapHatValue(raw, minimum, maximum)))
                        {
                            for (GamepadButton b : {GamepadButton::DPadUp, GamepadButton::DPadRight,
                                                    GamepadButton::DPadDown, GamepadButton::DPadLeft})
                            {
                                state.buttons[static_cast<usize>(b)] = false;
                            }
                            state.buttons[static_cast<usize>(*dpad)] = true;
                        }
                        break;
                    default: break;
                }
            }
            else
            {
                JoystickState& state = m_joystickStates[static_cast<usize>(entry.slot)];
                usize axis = 0;
                switch (usage)
                {
                    case kHIDUsage_GD_X:  axis = 0; break;
                    case kHIDUsage_GD_Y:  axis = 1; break;
                    case kHIDUsage_GD_Z:  axis = 2; break;
                    case kHIDUsage_GD_Rx: axis = 3; break;
                    case kHIDUsage_GD_Ry: axis = 4; break;
                    case kHIDUsage_GD_Rz: axis = 5; break;
                    case kHIDUsage_GD_Hatswitch:
                        state.hats[0] = MapHatValue(raw, minimum, maximum);
                        return;
                    default: return;
                }
                if (axis < state.axes.size())
                {
                    state.axes[axis] = axisValue;
                }
            }
            return;
        }

        if (page == kHIDPage_Button)
        {
            if (entry.gamepad)
            {
                GamepadState& state = m_gamepadStates[static_cast<usize>(entry.slot)];
                if (const auto button = MapGamepadButton(usage))
                {
                    state.buttons[static_cast<usize>(*button)] = (raw != 0);
                }
            }
            else
            {
                JoystickState& state = m_joystickStates[static_cast<usize>(entry.slot)];
                const usize button = (usage > 0) ? static_cast<usize>(usage - 1) : 0;
                if (button < state.buttons.size())
                {
                    state.buttons[button] = (raw != 0);
                }
            }
        }
    }

    void BackendMac::applyHidState(InputSystem& input) noexcept
    {
        std::lock_guard<std::mutex> lock(m_hidMutex);
        for (usize i = 0; i < m_gamepadSlotUsed.size(); ++i)
        {
            input.gamepad(static_cast<i32>(i)) = m_gamepadSlotUsed[i]
                ? m_gamepadStates[i] : GamepadState{};
        }
        for (usize i = 0; i < m_joystickSlotUsed.size(); ++i)
        {
            input.joystick(static_cast<i32>(i)) = m_joystickSlotUsed[i]
                ? m_joystickStates[i] : JoystickState{};
        }
    }

    // ---------------------------------------------------------------------
    // Force Feedback
    // ---------------------------------------------------------------------

    bool BackendMac::openForceFeedback(i32 device)
    {
        // device 0..n is the index in the order of connected HID devices;
        // the backend manages the force feedback handles in this table.
        if (device < 0 || device >= kForceDeviceCount)
        {
            SGL_LOG_ERROR("macOS backend: invalid force feedback device index {}.", device);
            return false;
        }
        if (m_forceDevices[static_cast<usize>(device)].open)
        {
            return true;
        }

        std::lock_guard<std::mutex> lock(m_hidMutex);
        IOHIDDeviceRef target = nullptr;
        usize seen = 0;
        for (const HidDeviceEntry& entry : m_hidDevices)
        {
            if (entry.device && seen++ == static_cast<usize>(device))
            {
                target = entry.device;
                break;
            }
        }
        if (!target)
        {
            SGL_LOG_WARNING("macOS backend: no HID device for force feedback index {}.", device);
            return false;
        }

        const io_service_t service = IOHIDDeviceGetService(target);
        if (service == IO_OBJECT_NULL || FFIsForceFeedback(service) != FF_OK)
        {
            SGL_LOG_WARNING("macOS backend: device {} reports no force feedback.", device);
            return false;
        }

        FFDeviceObjectReference reference = nullptr;
        if (FFCreateDevice(service, &reference) != FF_OK || !reference)
        {
            SGL_LOG_ERROR("macOS backend: FFCreateDevice for device {} failed.", device);
            return false;
        }
        FFCAPABILITIES capabilities{};
        if (FFDeviceGetForceFeedbackCapabilities(reference, &capabilities) != FF_OK)
        {
            FFReleaseDevice(reference);
            SGL_LOG_ERROR("macOS backend: cannot read force feedback capabilities of device {}.", device);
            return false;
        }

        ForceDeviceEntry& entry = m_forceDevices[static_cast<usize>(device)];
        entry = ForceDeviceEntry{};
        entry.device = reference;
        entry.hidDevice = target;
        entry.capabilities = capabilities;
        entry.open = true;
        SGL_LOG_INFO("macOS backend: force feedback opened on device {} (effect mask {:#x}).",
                     device, capabilities.supportedEffects);
        return true;
    }

    bool BackendMac::supportsForceEffect(i32 device, ForceEffect effect) const noexcept
    {
        if (!hasForceDevice(device))
        {
            return false;
        }
        const FFCAPABILITIES& caps = m_forceDevices[static_cast<usize>(device)].capabilities;
        const UInt32 supported = caps.supportedEffects | caps.emulatedEffects;
        switch (effect)
        {
            case ForceEffect::Rumble:
                // There is no force feedback rumble type: rumble is emulated with two
                // sine effects (X/Y).
                return (supported & FFCAP_ET_SINE) != 0;
            case ForceEffect::Constant:
                return (supported & FFCAP_ET_CONSTANTFORCE) != 0;
            case ForceEffect::Periodic:
                return (supported & (FFCAP_ET_SINE | FFCAP_ET_SQUARE | FFCAP_ET_TRIANGLE |
                                     FFCAP_ET_SAWTOOTHUP | FFCAP_ET_SAWTOOTHDOWN)) != 0;
            case ForceEffect::Spring:
                return (supported & FFCAP_ET_SPRING) != 0;
            default:
                return false;
        }
    }

    void BackendMac::stopEffects(ForceDeviceEntry& entry) noexcept
    {
        for (FFEffectObjectReference& effect : entry.effects)
        {
            if (!effect)
            {
                continue;
            }
            FFEffectStop(effect);
            if (entry.device)
            {
                FFDeviceReleaseEffect(entry.device, effect);
            }
            effect = nullptr;
        }
    }

    void BackendMac::stopRumble(i32 device) noexcept
    {
        if (!hasForceDevice(device))
        {
            return;
        }
        stopEffects(m_forceDevices[static_cast<usize>(device)]);
    }

    bool BackendMac::playRumble(i32 device, f32 low, f32 high, f32 seconds)
    {
        if (!hasForceDevice(device))
        {
            SGL_LOG_WARNING("macOS backend: force feedback device {} is not open.", device);
            return false;
        }
        if (!supportsForceEffect(device, ForceEffect::Rumble))
        {
            SGL_LOG_WARNING("macOS backend: device {} does not support sine effects.", device);
            return false;
        }

        ForceDeviceEntry& entry = m_forceDevices[static_cast<usize>(device)];
        stopEffects(entry);

        const DWORD duration = static_cast<DWORD>(std::clamp(seconds, 0.0f, 60.0f) * 1000000.0f);
        struct Motor
        {
            f32 magnitude;
            DWORD period;
            DWORD axis;
        };
        const std::array<Motor, 2> motors{{
            {std::clamp(low, 0.0f, 1.0f), 50000, FFJOFS_X},
            {std::clamp(high, 0.0f, 1.0f), 10000, FFJOFS_Y},
        }};

        for (usize i = 0; i < motors.size(); ++i)
        {
            FFPERIODIC periodic{};
            periodic.dwMagnitude = static_cast<DWORD>(motors[i].magnitude * 10000.0f);
            periodic.lOffset = 0;
            periodic.dwPhase = 0;
            periodic.dwPeriod = motors[i].period;

            DWORD axis = motors[i].axis;
            LONG direction = 10000;
            FFEFFECT definition{};
            definition.dwSize = static_cast<DWORD>(sizeof(FFEFFECT));
            definition.dwFlags = static_cast<DWORD>(FFEFF_OBJECTOFFSETS | FFEFF_CARTESIAN);
            definition.dwDuration = duration;
            definition.dwGain = 10000;
            definition.dwTriggerButton = FFEB_NOTRIGGER;
            definition.cAxes = 1;
            definition.rgdwAxes = &axis;
            definition.rglDirection = &direction;
            definition.cbTypeSpecificParams = static_cast<DWORD>(sizeof(FFPERIODIC));
            definition.lpvTypeSpecificParams = &periodic;

            FFEffectObjectReference effect = nullptr;
            if (FFDeviceCreateEffect(entry.device, kFFEffectType_Sine_ID, &definition, &effect) != FF_OK ||
                !effect)
            {
                SGL_LOG_WARNING("macOS backend: cannot create force feedback effect on device {}.", device);
                stopEffects(entry);
                return false;
            }
            entry.effects[i] = effect;
            if (FFEffectStart(effect, 1, 0) != FF_OK)
            {
                SGL_LOG_WARNING("macOS backend: cannot start force feedback effect on device {}.", device);
                stopEffects(entry);
                return false;
            }
        }
        return true;
    }

    void BackendMac::closeForceFeedback(i32 device) noexcept
    {
        if (!hasForceDevice(device))
        {
            return;
        }
        ForceDeviceEntry& entry = m_forceDevices[static_cast<usize>(device)];
        stopEffects(entry);
        if (entry.device)
        {
            FFReleaseDevice(entry.device);
        }
        entry = ForceDeviceEntry{};
    }

    void BackendMac::closeForceDeviceFor(IOHIDDeviceRef device) noexcept
    {
        // During hotplug the order of HID devices may change;
        // therefore match by the stored device reference.
        for (ForceDeviceEntry& force : m_forceDevices)
        {
            if (!force.open || force.hidDevice != device)
            {
                continue;
            }
            stopEffects(force);
            if (force.device)
            {
                FFReleaseDevice(force.device);
            }
            force = ForceDeviceEntry{};
        }
    }

    void BackendMac::releaseForceFeedback() noexcept
    {
        for (i32 i = 0; i < kForceDeviceCount; ++i)
        {
            closeForceFeedback(i);
        }
    }

    // ---------------------------------------------------------------------
    // Cleanup in reverse order of creation.
    // ---------------------------------------------------------------------

    void BackendMac::releaseWindow() noexcept
    {
        if (m_window)
        {
            [m_window setDelegate:nil];
            [m_window setContentView:nil];
            [m_window close];
            SGL_RELEASE(m_window);
        }
        if (m_view)
        {
            SGL_RELEASE(m_view);
        }
        if (m_delegate)
        {
            SGL_RELEASE(m_delegate);
        }
    }

    void BackendMac::releaseGl() noexcept
    {
        if (m_glContext)
        {
            [NSOpenGLContext clearCurrentContext];
            SGL_RELEASE(m_glContext);
        }
        if (m_pixelFormat)
        {
            SGL_RELEASE(m_pixelFormat);
        }
        m_samples = 0;
    }

    void BackendMac::releaseHid() noexcept
    {
        if (!m_hidManager)
        {
            return;
        }
        for (HidDeviceEntry& entry : m_hidDevices)
        {
            if (!entry.device)
            {
                continue;
            }
            IOHIDDeviceRegisterInputValueCallback(entry.device, nullptr, nullptr);
            IOHIDDeviceUnscheduleFromRunLoop(entry.device, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
            IOHIDDeviceClose(entry.device, kIOHIDOptionsTypeNone);
            CFRelease(entry.device);
            entry.device = nullptr;
        }
        m_hidDevices.clear();
        m_gamepadSlotUsed.fill(false);
        m_joystickSlotUsed.fill(false);

        IOHIDManagerUnscheduleFromRunLoop(m_hidManager, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
        IOHIDManagerRegisterDeviceMatchingCallback(m_hidManager, nullptr, nullptr);
        IOHIDManagerRegisterDeviceRemovalCallback(m_hidManager, nullptr, nullptr);
        IOHIDManagerClose(m_hidManager, kIOHIDOptionsTypeNone);
        CFRelease(m_hidManager);
        m_hidManager = nullptr;
    }

    void BackendMac::shutdown() noexcept
    {
        if (m_shutdown)
        {
            return;
        }
        m_shutdown = true;
        releaseForceFeedback();   // opened last
        releaseWindow();
        releaseGl();
        releaseHid();
        m_input = nullptr;
        m_shouldClose = true;
        m_hasWindow = false;
        m_initialized = false;
        m_app = nullptr;
        SGL_LOG_INFO("macOS backend: all resources released in reverse order.");
    }
}

std::unique_ptr<SGL::PlatformBackend> SGL::createBackend()
{
    return std::make_unique<SGL::BackendMac>();
}

#pragma clang diagnostic pop