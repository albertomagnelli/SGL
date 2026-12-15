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

#include <string>
#include <string_view>

namespace SGL
{
    [[nodiscard]] bool CreateWindow(const WindowConfig& config = {});
    void DestroyWindow() noexcept;

    void BeginFrame();
    void EndFrame();
    void SwapBuffers();

    [[nodiscard]] bool IsWindowReady() noexcept;
    [[nodiscard]] bool WindowShouldClose() noexcept;
    void SetWindowShouldClose(bool close) noexcept;
    void CloseWindow() noexcept;
    void SetCloseKey(Key key) noexcept;

    [[nodiscard]] bool IsWindowFocused() noexcept;
    [[nodiscard]] bool IsWindowMinimized() noexcept;
    [[nodiscard]] bool IsWindowMaximized() noexcept;
    [[nodiscard]] bool IsWindowHidden() noexcept;
    [[nodiscard]] bool IsWindowHovered() noexcept;
    [[nodiscard]] bool IsWindowFullscreen() noexcept;
    [[nodiscard]] bool IsWindowState(WindowAttrib attrib) noexcept;
    void SetWindowState(WindowAttrib attrib) noexcept;
    void ClearWindowState(WindowAttrib attrib) noexcept;

    [[nodiscard]] ivec2 GetWindowSize() noexcept;
    [[nodiscard]] ivec2 GetFramebufferSize() noexcept;
    [[nodiscard]] ivec2 GetWindowPosition() noexcept;
    [[nodiscard]] vec2 GetWindowScaleDPI() noexcept;
    [[nodiscard]] NativeHandle GetWindowHandle() noexcept;
    void SetWindowTitle(std::string_view title);
    void SetWindowPosition(ivec2 position);
    void SetWindowSize(ivec2 size);
    void SetWindowOpacity(f32 opacity);
    void SetWindowMinSize(ivec2 size);
    void SetWindowMaxSize(ivec2 size);
    void SetWindowSizeLimits(ivec2 minimum, ivec2 maximum);
    void ShowWindow();
    void HideWindow();
    void SetWindowFocused();
    void MinimizeWindow();
    void MaximizeWindow();
    void RestoreWindow();
    void RequestWindowAttention();
    void ToggleFullscreen();
    void SetClipboardText(std::string_view text);
    [[nodiscard]] std::string GetClipboardText();

    [[nodiscard]] i32 GetScreenWidth() noexcept;
    [[nodiscard]] i32 GetScreenHeight() noexcept;
    [[nodiscard]] i32 GetRenderWidth() noexcept;
    [[nodiscard]] i32 GetRenderHeight() noexcept;
    [[nodiscard]] ivec2 GetRenderSize() noexcept;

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
