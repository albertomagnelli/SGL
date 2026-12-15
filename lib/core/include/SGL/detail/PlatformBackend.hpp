//
// Internal backend interface: one implementation per operating system.
//
#pragma once

#include <SGL/Types.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/detail/InputSystem.hpp>
#include <SGL/Window.hpp>
#include <SGL/WindowTypes.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace SGL
{
    class PlatformBackend
    {
    public:
        virtual ~PlatformBackend() = default;

        // Initializes the entire system (display/application/subsystems).
        [[nodiscard]] virtual bool init(const WindowConfig& config) = 0;
        [[nodiscard]] virtual bool createWindow(const WindowConfig& config) = 0;

        virtual void pollEvents(InputSystem& input) = 0;
        virtual void swapBuffers() = 0;
        virtual void setTitle(std::string_view title) = 0;

        [[nodiscard]] virtual ivec2 screenSize() const noexcept = 0;
        [[nodiscard]] virtual ivec2 windowSize() const noexcept = 0;
        [[nodiscard]] virtual ivec2 framebufferSize() const noexcept = 0;
        [[nodiscard]] virtual bool shouldClose() const noexcept = 0;

        // Window state API (mirrors the classic SGL Window facade).
        [[nodiscard]] virtual bool getWindowState(WindowAttrib attrib) const noexcept = 0;
        [[nodiscard]] virtual i32 getWindowAttribute(WindowAttrib attrib) const noexcept = 0;
        virtual void setWindowState(WindowAttrib attrib, bool value) = 0;
        virtual void showWindow() = 0;
        virtual void hideWindow() = 0;
        virtual void focusWindow() = 0;
        virtual void iconifyWindow() = 0;
        virtual void maximizeWindow() = 0;
        virtual void restoreWindow() = 0;
        virtual void requestAttention() = 0;
        virtual void setWindowPosition(ivec2 position) = 0;
        [[nodiscard]] virtual ivec2 windowPosition() const noexcept = 0;
        virtual void setWindowSize(ivec2 size) = 0;
        virtual void setWindowSizeLimits(ivec2 minimum, ivec2 maximum) = 0;
        virtual void setWindowOpacity(f32 opacity) = 0;
        [[nodiscard]] virtual f32 windowOpacity() const noexcept = 0;
        [[nodiscard]] virtual vec2 contentScale() const noexcept = 0;
        virtual void setClipboardText(std::string_view text) = 0;
        [[nodiscard]] virtual std::string clipboardText() const = 0;
        [[nodiscard]] virtual NativeHandle nativeHandle() const noexcept = 0;

        // Resolver for gl::Initialize - platform-specific, but with the same type.
        [[nodiscard]] virtual gl::ProcResolver glResolver() noexcept = 0;

        // Force feedback: device 0..n, where each backend manages its own devices.
        [[nodiscard]] virtual bool openForceFeedback(i32 device) = 0;
        [[nodiscard]] virtual bool supportsForceEffect(i32 device, ForceEffect effect) const noexcept = 0;
        [[nodiscard]] virtual bool playRumble(i32 device, f32 low, f32 high, f32 seconds) = 0;
        // Optional effects; backends without their own effect API report false.
        [[nodiscard]] virtual bool playEffect(i32 device, ForceEffect effect, f32 strength, f32 seconds)
        {
            (void)device; (void)effect; (void)strength; (void)seconds;
            return false;
        }
        virtual void stopRumble(i32 device) noexcept = 0;
        virtual void closeForceFeedback(i32 device) noexcept = 0;

        // Releases all resources in reverse order of creation.
        virtual void shutdown() noexcept = 0;
    };

    [[nodiscard]] std::unique_ptr<PlatformBackend> createBackend();
}
