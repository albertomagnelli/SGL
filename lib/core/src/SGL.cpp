//
// Free API functions: thin wrappers with defined neutral values when no window exists.
//
#include <SGL/Core.hpp>
#include <SGL/Window.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/detail/PlatformBackend.hpp>
#include <SGL/Log.hpp>

#include <string>
#include <string_view>

namespace SGL
{
    namespace
    {
        thread_local std::string g_lastError;

        void SetError(std::string_view text)
        {
            g_lastError.assign(text);
        }

        bool ReportNoWindow()
        {
            static bool reported{false};
            if (!reported)
            {
                reported = true;
                SGL_LOG_WARNING("API call without a window - neutral values are returned");
            }
            return true;
        }
    }

    bool CreateWindow(const WindowConfig& config)
    {
        const bool success = Window::create(config);
        if (!success)
        {
            SetError("Window could not be created (see log)");
        }
        return success;
    }

    void DestroyWindow() noexcept
    {
        Window::destroy();
    }

    void BeginFrame()
    {
        if (!g_pWindow)
        {
            (void)ReportNoWindow();
            return;
        }
        g_pWindow->pollEvents();
    }

    void EndFrame()
    {
        if (g_pWindow)
        {
            g_pWindow->swapBuffers();
        }
    }

    bool WindowShouldClose() noexcept
    {
        return g_pWindow ? g_pWindow->shouldClose() : true;
    }

    ivec2 GetWindowSize() noexcept
    {
        return g_pWindow ? g_pWindow->size() : ivec2{0, 0};
    }

    ivec2 GetFramebufferSize() noexcept
    {
        return g_pWindow ? g_pWindow->framebufferSize() : ivec2{0, 0};
    }

    void SetWindowTitle(const char* title)
    {
        if (g_pWindow)
        {
            g_pWindow->setTitle(title);
        }
    }

    bool IsKeyDown(Key key) noexcept
    {
        return g_pWindow && g_pWindow->input().isKeyDown(key);
    }

    bool IsKeyPressed(Key key) noexcept
    {
        return g_pWindow && g_pWindow->input().isKeyPressed(key);
    }

    bool IsKeyReleased(Key key) noexcept
    {
        return g_pWindow && g_pWindow->input().isKeyReleased(key);
    }

    bool IsMouseButtonDown(MouseButton button) noexcept
    {
        return g_pWindow && g_pWindow->input().isMouseButtonDown(button);
    }

    bool IsMouseButtonPressed(MouseButton button) noexcept
    {
        return g_pWindow && g_pWindow->input().isMouseButtonPressed(button);
    }

    bool IsMouseButtonReleased(MouseButton button) noexcept
    {
        return g_pWindow && g_pWindow->input().isMouseButtonReleased(button);
    }

    vec2 GetMousePosition() noexcept
    {
        return g_pWindow ? g_pWindow->input().mousePosition() : vec2{0.0f, 0.0f};
    }

    vec2 GetMouseDelta() noexcept
    {
        return g_pWindow ? g_pWindow->input().mouseDelta() : vec2{0.0f, 0.0f};
    }

    f32 GetMouseWheelDelta() noexcept
    {
        return g_pWindow ? g_pWindow->input().wheelDelta() : 0.0f;
    }

    i32 GetGamepadCount() noexcept
    {
        if (!g_pWindow)
        {
            return 0;
        }
        i32 count = 0;
        for (i32 slot = 0; slot < InputSystem::kGamepadCount; ++slot)
        {
            count += g_pWindow->input().gamepad(slot).connected ? 1 : 0;
        }
        return count;
    }

    GamepadState GetGamepadState(i32 slot) noexcept
    {
        if (g_pWindow && slot >= 0 && slot < InputSystem::kGamepadCount)
        {
            return g_pWindow->input().gamepad(slot);
        }
        return {};
    }

    bool IsGamepadButtonDown(i32 slot, GamepadButton button) noexcept
    {
        if (!g_pWindow || slot < 0 || slot >= InputSystem::kGamepadCount ||
            static_cast<i32>(button) < 0 ||
            static_cast<usize>(button) >= GamepadState{}.buttons.size())
        {
            return false;
        }
        return g_pWindow->input().gamepad(slot).buttons[static_cast<usize>(button)];
    }

    bool IsGamepadButtonPressed(i32 slot, GamepadButton button) noexcept
    {
        return g_pWindow && g_pWindow->input().isGamepadButtonPressed(slot, button);
    }

    f32 GetGamepadAxis(i32 slot, GamepadAxis axis) noexcept
    {
        if (!g_pWindow || slot < 0 || slot >= InputSystem::kGamepadCount ||
            static_cast<i32>(axis) < 0 || static_cast<usize>(axis) >= GamepadState{}.axes.size())
        {
            return 0.0f;
        }
        return g_pWindow->input().gamepad(slot).axes[static_cast<usize>(axis)];
    }

    i32 GetJoystickCount() noexcept
    {
        if (!g_pWindow)
        {
            return 0;
        }
        i32 count = 0;
        for (i32 slot = 0; slot < InputSystem::kJoystickCount; ++slot)
        {
            count += g_pWindow->input().joystick(slot).connected ? 1 : 0;
        }
        return count;
    }

    JoystickState GetJoystickState(i32 slot) noexcept
    {
        if (g_pWindow && slot >= 0 && slot < InputSystem::kJoystickCount)
        {
            return g_pWindow->input().joystick(slot);
        }
        return {};
    }

    f32 GetJoystickAxis(i32 slot, i32 axis) noexcept
    {
        if (!g_pWindow || slot < 0 || slot >= InputSystem::kJoystickCount || axis < 0 || axis >= 16)
        {
            return 0.0f;
        }
        return g_pWindow->input().joystick(slot).axes[static_cast<usize>(axis)];
    }

    HatDirection GetJoystickHat(i32 slot, i32 hat) noexcept
    {
        if (!g_pWindow || slot < 0 || slot >= InputSystem::kJoystickCount || hat < 0 || hat >= 4)
        {
            return HatDirection::Centered;
        }
        return g_pWindow->input().joystick(slot).hats[static_cast<usize>(hat)];
    }

    bool SupportsForceEffect(i32 device, ForceEffect effect) noexcept
    {
        return g_pWindow && g_pWindow->backend() &&
               g_pWindow->backend()->supportsForceEffect(device, effect);
    }

    bool PlayRumble(i32 device, f32 low, f32 high, f32 seconds) noexcept
    {
        if (!g_pWindow || !g_pWindow->backend())
        {
            (void)ReportNoWindow();
            return false;
        }
        return g_pWindow->backend()->playRumble(device, low, high, seconds);
    }

    bool PlayForceEffect(i32 device, ForceEffect effect, f32 strength, f32 seconds) noexcept
    {
        if (!g_pWindow || !g_pWindow->backend())
        {
            (void)ReportNoWindow();
            return false;
        }
        return g_pWindow->backend()->playEffect(device, effect, strength, seconds);
    }

    void StopRumble(i32 device) noexcept
    {
        if (g_pWindow && g_pWindow->backend())
        {
            g_pWindow->backend()->stopRumble(device);
        }
    }

    GlVersion GetGlVersion() noexcept
    {
        return gl::Version();
    }

    GlProfile GetGlProfile() noexcept
    {
        return gl::Profile();
    }

    std::string_view GetLastError() noexcept
    {
        return g_lastError;
    }
}
