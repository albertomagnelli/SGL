//
// Platform-independent API. Free functions are PascalCase, class methods camelCase.
//
#pragma once

#include <SGL/Gl.hpp>
#include <SGL/Log.hpp>
#include <SGL/Window.hpp>
#include <SGL/Gamepad.hpp>
#include <SGL/Joystick.hpp>
#include <SGL/ForceFeedback.hpp>
#include <SGL/InputTypes.hpp>

#include <string_view>

namespace SGL
{
    [[nodiscard]] bool CreateWindow(const WindowConfig& config = {});
    void DestroyWindow() noexcept;

    void BeginFrame();
    void EndFrame();
    [[nodiscard]] bool WindowShouldClose() noexcept;

    [[nodiscard]] ivec2 GetWindowSize() noexcept;
    [[nodiscard]] ivec2 GetFramebufferSize() noexcept;
    void SetWindowTitle(const char* title);

    [[nodiscard]] bool IsKeyDown(Key key) noexcept;
    [[nodiscard]] bool IsKeyPressed(Key key) noexcept;
    [[nodiscard]] bool IsKeyReleased(Key key) noexcept;

    [[nodiscard]] bool IsMouseButtonDown(MouseButton button) noexcept;
    [[nodiscard]] bool IsMouseButtonPressed(MouseButton button) noexcept;
    [[nodiscard]] bool IsMouseButtonReleased(MouseButton button) noexcept;
    [[nodiscard]] vec2 GetMousePosition() noexcept;
    [[nodiscard]] vec2 GetMouseDelta() noexcept;
    [[nodiscard]] f32 GetMouseWheelDelta() noexcept;

    [[nodiscard]] i32 GetGamepadCount() noexcept;
    [[nodiscard]] GamepadState GetGamepadState(i32 slot) noexcept;
    [[nodiscard]] bool IsGamepadButtonDown(i32 slot, GamepadButton button) noexcept;
    [[nodiscard]] bool IsGamepadButtonPressed(i32 slot, GamepadButton button) noexcept;
    [[nodiscard]] f32 GetGamepadAxis(i32 slot, GamepadAxis axis) noexcept;

    [[nodiscard]] i32 GetJoystickCount() noexcept;
    [[nodiscard]] JoystickState GetJoystickState(i32 slot) noexcept;
    [[nodiscard]] f32 GetJoystickAxis(i32 slot, i32 axis) noexcept;
    [[nodiscard]] HatDirection GetJoystickHat(i32 slot, i32 hat) noexcept;

    [[nodiscard]] bool SupportsForceEffect(i32 device, ForceEffect effect) noexcept;
    [[nodiscard]] bool PlayRumble(i32 device, f32 low, f32 high, f32 seconds) noexcept;
    [[nodiscard]] bool PlayForceEffect(i32 device, ForceEffect effect, f32 strength, f32 seconds) noexcept;
    void StopRumble(i32 device) noexcept;

    [[nodiscard]] GlVersion GetGlVersion() noexcept;
    [[nodiscard]] GlProfile GetGlProfile() noexcept;
    [[nodiscard]] std::string_view GetLastError() noexcept;
}
