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
    /**
     * @brief Creates the single window and initializes the whole system.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool CreateWindow(const WindowConfig& config = {});
    /**
     * @brief Destroys the window and releases all resources.
     * @see docs/window_api.md
     */
    void DestroyWindow() noexcept;

    /**
     * @brief Snapshots input, pumps OS events and polls devices.
     * @see docs/window_api.md
     */
    void BeginFrame();
    /**
     * @brief Presents the current frame.
     * @see docs/window_api.md
     */
    void EndFrame();
    /**
     * @brief Alias for EndFrame.
     * @see docs/window_api.md
     */
    void SwapBuffers();

    /**
     * @brief Reports whether a window instance exists.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool IsWindowReady() noexcept;
    /**
     * @brief Reports whether a close request is pending.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool WindowShouldClose() noexcept;
    /**
     * @brief Sets or clears the close flag.
     * @see docs/window_api.md
     */
    void SetWindowShouldClose(bool close) noexcept;
    /**
     * @brief Requests close by setting the close flag.
     * @see docs/window_api.md
     */
    void CloseWindow() noexcept;
    /**
     * @brief Sets the key that requests close; Key::Unknown disables it.
     * @see docs/window_api.md
     */
    void SetCloseKey(Key key) noexcept;

    /**
     * @brief Reports keyboard focus.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool IsWindowFocused() noexcept;
    /**
     * @brief Reports the iconified state.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool IsWindowMinimized() noexcept;
    /**
     * @brief Reports the maximized state.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool IsWindowMaximized() noexcept;
    /**
     * @brief Reports whether the window is hidden.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool IsWindowHidden() noexcept;
    /**
     * @brief Reports whether the pointer is over the window.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool IsWindowHovered() noexcept;
    /**
     * @brief Reports the fullscreen state.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool IsWindowFullscreen() noexcept;
    /**
     * @brief Reads a boolean window attribute.
     * @see docs/window_api.md
     */
    [[nodiscard]] bool IsWindowState(WindowAttrib attrib) noexcept;
    /**
     * @brief Enables a supported boolean window attribute.
     * @see docs/window_api.md
     */
    void SetWindowState(WindowAttrib attrib) noexcept;
    /**
     * @brief Disables a supported boolean window attribute.
     * @see docs/window_api.md
     */
    void ClearWindowState(WindowAttrib attrib) noexcept;

    /**
     * @brief Returns the window size in logical pixels.
     * @see docs/window_api.md
     */
    [[nodiscard]] ivec2 GetWindowSize() noexcept;
    /**
     * @brief Returns the drawing buffer size in physical pixels.
     * @see docs/window_api.md
     */
    [[nodiscard]] ivec2 GetFramebufferSize() noexcept;
    /**
     * @brief Returns the stored window position.
     * @see docs/window_api.md
     */
    [[nodiscard]] ivec2 GetWindowPosition() noexcept;
    /**
     * @brief Returns the DPI scale factor.
     * @see docs/window_api.md
     */
    [[nodiscard]] vec2 GetWindowScaleDPI() noexcept;
    /**
     * @brief Returns the native window handle.
     * @see docs/window_api.md
     */
    [[nodiscard]] NativeHandle GetWindowHandle() noexcept;
    /**
     * @brief Changes the window title.
     * @see docs/window_api.md
     */
    void SetWindowTitle(std::string_view title);
    /**
     * @brief Moves the window.
     * @see docs/window_api.md
     */
    void SetWindowPosition(ivec2 position);
    /**
     * @brief Resizes the window.
     * @see docs/window_api.md
     */
    void SetWindowSize(ivec2 size);
    /**
     * @brief Sets window opacity in the range 0..1.
     * @see docs/window_api.md
     */
    void SetWindowOpacity(f32 opacity);
    /**
     * @brief Sets the lower size limit.
     * @see docs/window_api.md
     */
    void SetWindowMinSize(ivec2 size);
    /**
     * @brief Sets the upper size limit.
     * @see docs/window_api.md
     */
    void SetWindowMaxSize(ivec2 size);
    /**
     * @brief Sets both size limits.
     * @see docs/window_api.md
     */
    void SetWindowSizeLimits(ivec2 minimum, ivec2 maximum);
    /**
     * @brief Maps and shows the window.
     * @see docs/window_api.md
     */
    void ShowWindow();
    /**
     * @brief Unmaps and hides the window.
     * @see docs/window_api.md
     */
    void HideWindow();
    /**
     * @brief Requests focus and raises the window.
     * @see docs/window_api.md
     */
    void SetWindowFocused();
    /**
     * @brief Iconifies the window.
     * @see docs/window_api.md
     */
    void MinimizeWindow();
    /**
     * @brief Maximizes the window.
     * @see docs/window_api.md
     */
    void MaximizeWindow();
    /**
     * @brief Restores the window from minimized/maximized/fullscreen.
     * @see docs/window_api.md
     */
    void RestoreWindow();
    /**
     * @brief Requests user attention from the window manager.
     * @see docs/window_api.md
     */
    void RequestWindowAttention();
    /**
     * @brief Toggles the fullscreen state.
     * @see docs/window_api.md
     */
    void ToggleFullscreen();
    /**
     * @brief Places UTF-8 text on the native clipboard.
     * @see docs/window_api.md
     */
    void SetClipboardText(std::string_view text);
    /**
     * @brief Reads UTF-8 text from the native clipboard.
     * @see docs/window_api.md
     */
    [[nodiscard]] std::string GetClipboardText();

    /**
     * @brief Returns the window width in logical pixels.
     * @see docs/window_api.md
     */
    [[nodiscard]] i32 GetScreenWidth() noexcept;
    /**
     * @brief Returns the window height in logical pixels.
     * @see docs/window_api.md
     */
    [[nodiscard]] i32 GetScreenHeight() noexcept;
    /**
     * @brief Returns the framebuffer width.
     * @see docs/window_api.md
     */
    [[nodiscard]] i32 GetRenderWidth() noexcept;
    /**
     * @brief Returns the framebuffer height.
     * @see docs/window_api.md
     */
    [[nodiscard]] i32 GetRenderHeight() noexcept;
    /**
     * @brief Returns the framebuffer size.
     * @see docs/window_api.md
     */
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
