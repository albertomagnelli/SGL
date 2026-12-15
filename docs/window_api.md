# Window API reference

The window layer is single-instance: `CreateWindow` initializes the whole system and a second call is rejected. `DestroyWindow` (or the `atexit` hook) releases every resource. All free functions are PascalCase, class methods camelCase, members start with `m_`. Without a window, getters return neutral values and setters are no-ops; no function throws.

## Lifecycle and frame loop

| Function | Description |
|---|---|
| `bool CreateWindow(const WindowConfig&)` | Creates the only window, initializes the platform backend, creates the GL context and loads all OpenGL entry points. Returns `false` and logs if a window already exists or creation fails. |
| `void DestroyWindow()` | Destroys the window and releases devices, GL context and native resources. Safe to call repeatedly. |
| `bool IsWindowReady()` | `true` while a window instance exists. |
| `void BeginFrame()` | Snapshots input state, then pumps OS events and polls devices. Call once per frame. |
| `void EndFrame()` | Presents the frame (buffer swap). |
| `void SwapBuffers()` | Alias for `EndFrame()`. |

`WindowConfig` carries width, height, title, GL profile/version, MSAA samples, VSync, resizable, fullscreen and debug-context flags.

## Close handling

| Function | Description |
|---|---|
| `bool WindowShouldClose()` | `true` when the close flag is set, the WM sent a close request, or no window exists. |
| `void SetWindowShouldClose(bool)` | Sets or clears the close flag. Does not destroy the window. |
| `void CloseWindow()` | Sets the close flag (`SetWindowShouldClose(true)`). |
| `void SetCloseKey(Key)` | Key that sets the close flag when pressed. `Key::Unknown` disables it. Default `Key::Escape`. |

## State queries

| Function | Description |
|---|---|
| `bool IsWindowFocused()` | True while the window owns keyboard focus (tracked from focus events). |
| `bool IsWindowMinimized()` | True when the window is iconified. |
| `bool IsWindowMaximized()` | True in the maximized state. |
| `bool IsWindowHidden()` | True when the window is not visible. |
| `bool IsWindowHovered()` | True while the pointer is over the window. |
| `bool IsWindowFullscreen()` | True in the fullscreen state. |
| `bool IsWindowState(WindowAttrib)` | Boolean state of an attribute; `false` for numeric-only attributes and without a window. |
| `void SetWindowState(WindowAttrib)` | Sets a supported boolean attribute to `true`. |
| `void ClearWindowState(WindowAttrib)` | Sets a supported boolean attribute to `false`. |

`WindowAttrib` mirrors the classic values: `Focused`, `Iconified`, `Resizable`, `Visible`, `Decorated`, `AutoIconify`, `Floating`, `Maximized`, `Fullscreen`, `CenterCursor`, `TransparentFramebuffer`, `Hovered`, `FocusOnShow`, `MousePassthrough`, `ScaleToMonitor`, `Doublebuffer` plus numeric context/framebuffer attributes (`Samples`, `RedBits`, … `RefreshRate`). `setWindowState` applies `Visible`, `Fullscreen`, `Maximized`, `Resizable`, `Floating` and `Decorated`; other attributes are read-only and produce a debug log line.

## Geometry, DPI and native access

| Function | Description |
|---|---|
| `ivec2 GetWindowSize()` | Window size in logical pixels. |
| `ivec2 GetFramebufferSize()` | Drawing-buffer size in physical pixels. |
| `ivec2 GetWindowPosition()` | Current window position (backend-tracked). |
| `vec2 GetWindowScaleDPI()` | DPI scale (Xft.dpi/96 on Linux, Win32 DPI, AppKit backing scale). |
| `NativeHandle GetWindowHandle()` | `void*` to the native window (X11 `Window`, Win32 `HWND`, macOS `NSWindow`). |
| `void SetWindowTitle(std::string_view)` | Changes the title. |
| `void SetWindowPosition(ivec2)` | Moves the window. |
| `void SetWindowSize(ivec2)` | Resizes the window. |
| `void SetWindowOpacity(f32)` | Sets opacity, clamped to `[0,1]` (`_NET_WM_OPACITY` / layered window / `alphaValue`). |
| `void SetWindowMinSize(ivec2)` | Sets the lower size limit, keeps the current upper limit. |
| `void SetWindowMaxSize(ivec2)` | Sets the upper size limit, keeps the current lower limit. |
| `void SetWindowSizeLimits(ivec2, ivec2)` | Sets both limits at once. |

## Window operations

| Function | Description |
|---|---|
| `void ShowWindow()` / `void HideWindow()` | Maps/unmaps the window. |
| `void SetWindowFocused()` | Requests keyboard focus and raises the window. |
| `void MinimizeWindow()` / `void MaximizeWindow()` / `void RestoreWindow()` | Native iconify/maximize/restore operations. |
| `void RequestWindowAttention()` | Urgency hint / flashing taskbar entry. |
| `void ToggleFullscreen()` | Toggles the `Fullscreen` attribute. |

## Clipboard and derived metrics

| Function | Description |
|---|---|
| `void SetClipboardText(std::string_view)` | Places UTF-8 text on the native clipboard. |
| `std::string GetClipboardText()` | Reads UTF-8 clipboard text; empty string on failure or without a window. |
| `i32 GetScreenWidth()` / `i32 GetScreenHeight()` | Aliases for `GetWindowSize().x/y` (logical window size, not virtual desktop). |
| `i32 GetRenderWidth()` / `i32 GetRenderHeight()` | Aliases for `GetFramebufferSize().x/y`. |
| `ivec2 GetRenderSize()` | Alias for `GetFramebufferSize()`. |

## `Window` class methods

The same operations are available as camelCase methods on `Window`/`GetWindow()`: `shouldClose()`, `setCloseRequested()`, `pollEvents()`, `swapBuffers()`, `closeKey()`/`setCloseKey()`, `id()`, `title()`/`setTitle()`, `size()`/`setSize()`, `framebufferSize()`, `frameSize()`, `position()`/`setPosition()`, `center()`, `contentScale()`, `show()`, `hide()`, `focus()`, `requestAttention()`, `iconify()`, `restore()`, `maximize()`, `toggleFullscreen()`, `isAttrib()`, `getAttrib()`, `setAttrib()`, `opacity()`/`setOpacity()`, `minSize()`/`maxSize()`/`setSizeLimits()`, `clipboardText()`/`setClipboardText()`, `nativeHandle()`, `input()` and `backend()`. The boolean convenience pairs are `isVisible()`/`setVisible()`, `isResizable()`/`setResizable()`, `isDecorated()`/`setDecorated()`, `isFocused()`, `isFullscreen()`, `isIconified()`, `isMaximized()`, `isHovered()`, `isFloating()`/`setFloating()`. `GetWindow()` returns the global handle.

Event callbacks from the older API are intentionally not ported; input is polled through `BeginFrame()` and the `IsKeyDown`/`IsMouseButtonDown`/gamepad getters.

## Test coverage

`tests/test_window_api.cpp` exercises every free window function and every `Window` method: neutral values without a window, state changes on the active window, and the class facade. `tests/test_gl_context.cpp` covers context creation, profile checks, force feedback and the window-state basics. Measured with gcov after adding these tests: `Window.cpp` 93.79% of 145 lines (previously 63.45%) and `SGL.cpp` 63.68% of 190 lines (previously 32.11%); no window-related line in either file remains unexecuted. The remaining uncovered `SGL.cpp` lines belong to input/gamepad/FF/GL getters, not to the window API.

## Platform notes

- Linux: X11 + EWMH messages for fullscreen/maximized/attention; clipboard via `CLIPBOARD` selection with `UTF8_STRING`; DPI from `Xft.dpi`.
- Windows: Win32 messages, `WM_GETMINMAXINFO`, layered-window opacity, `CF_UNICODETEXT` clipboard, `GetDpiForWindow`.
- macOS: Cocoa `NSWindow`/`NSView`, `NSPasteboard`, `backingScaleFactor`; refresh rate reports 60 because AppKit has no portable query.
