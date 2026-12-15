//
// Internal backend interface: one implementation per operating system.
//
#pragma once

#include <SGL/Types.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/detail/InputSystem.hpp>
#include <SGL/Window.hpp>

#include <memory>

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
        virtual void setTitle(const char* title) = 0;

        [[nodiscard]] virtual ivec2 windowSize() const noexcept = 0;
        [[nodiscard]] virtual ivec2 framebufferSize() const noexcept = 0;
        [[nodiscard]] virtual bool shouldClose() const noexcept = 0;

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
