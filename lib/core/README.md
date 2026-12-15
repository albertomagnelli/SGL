# libSGL — window and input layer

Cross-platform, **dependency-free** core library for exactly one window, an OpenGL context, keyboard, mouse, gamepads, joysticks, and force feedback. C++23, CMake, GLM types in `SGL/Types.hpp`.

## Platforms

| OS | Window/Context | Input | Force Feedback |
|---|---|---|---|
| Linux | Xlib + GLX (core/compatibility up to 4.6) | X11 events, evdev | `ff_effect` via `/dev/input/event*` |
| Windows | Win32 + WGL | WM_* + XInput + DirectInput8 | XInput rumble, DirectInput effects |
| macOS | Cocoa + NSOpenGL (core 4.1 / legacy 2.1) | NSView events + IOKit HID | ForceFeedback.framework |

No third-party library in `libSGL`. Catch2 v3.9.1 resides only under `third_party/catch2` and is used only by tests. The static libraries are modular (`sgl_core`, `sgl_audio`, optional future modules); see [`docs/modular-build.md`](../../docs/modular-build.md).

## Build and tests

```bash
cmake -S . -B cmake-build-debug -G Ninja -DSGL_BUILD_TESTS=ON -DSGL_BUILD_EXAMPLES=ON
cmake --build cmake-build-debug -j4
ctest --test-dir cmake-build-debug --output-on-failure

# Optional: device tests with a real OpenGL context
cmake -S . -B cmake-build-gltests -G Ninja -DSGL_BUILD_GL_TESTS=ON
cmake --build cmake-build-gltests -j4
DISPLAY=:0 ctest --test-dir cmake-build-gltests --output-on-failure
```

CMake options: `SGL_BUILD_TESTS`, `SGL_BUILD_GL_TESTS`, `SGL_BUILD_EXAMPLES`, `SGL_LOG_LEVEL` (`Trace|Debug|Info|Warning|Error|Critical`).

## API example

```cpp
#include <SGL/Core.hpp>
#include <SGL/GlFunctions.hpp>

int main()
{
    SGL::WindowConfig config;
    config.profile = SGL::GlProfile::Core;
    config.glVersion = {4, 6};
    if (!SGL::CreateWindow(config)) return 1;

    while (!SGL::WindowShouldClose())
    {
        SGL::BeginFrame();
        if (SGL::IsKeyPressed(SGL::Key::A)) SGL::gl::glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
        SGL::gl::glClear(0x4000);  // GL_COLOR_BUFFER_BIT
        SGL::EndFrame();
    }
    SGL::DestroyWindow();
}
```

Only one window: a second `CreateWindow` call returns `false` and logs a warning. `CreateWindow` initializes the entire system; the destructor (also via `std::atexit`) releases all resources. Free functions are PascalCase, class methods camelCase, members start with `m_`.

## Window state API

Full reference: [`docs/window_api.md`](../../docs/window_api.md).

`Core.hpp` provides the classic window facade: `IsWindowReady`, `SetWindowShouldClose`, `CloseWindow`, `SetCloseKey`, `IsWindowFocused/Minimized/Maximized/Hidden/Hovered/Fullscreen`, `IsWindowState`/`SetWindowState`/`ClearWindowState`, `SetWindowPosition/Size/Opacity/MinSize/MaxSize/SizeLimits`, `ShowWindow`, `HideWindow`, `SetWindowFocused`, `MinimizeWindow`, `MaximizeWindow`, `RestoreWindow`, `RequestWindowAttention`, `ToggleFullscreen`, clipboard access, DPI scale and native handle. `Window` exposes the same operations as camelCase methods. Event callbacks are not ported; input is polled.

## OpenGL namespace

All loaded functions reside in `namespace gl` (e.g., `gl::glClearColor`, `gl::glDrawArrays`) and are documented individually in `GlFunctions.hpp` / `GlCompatibility.hpp` with meaning, parameters, and source URL. All 6072 OpenGL constants from the Khronos registry are available as `gl::GL_*` in `GlConstants.hpp` (e.g. `gl::GL_COLOR_BUFFER_BIT`). Compatibility functions (`gl::glBegin`, `gl::glVertex3f`, ...) remain `nullptr` in the core profile. Without `NDEBUG`, a debug context is requested and `GL_DEBUG_OUTPUT` is logged via the logger.

The bindings are generated from the Khronos OpenGL 4.6 registry: 650 core entry points and 398 compatibility entry points (1048 total). Regenerate with `python3 tools/gen_gl_bindings.py`; the generated files are plain source and need no network access at build time.

The SDL3-compatible gamepad mapping database is vendored as data in `lib/core/data/gamecontrollerdb.txt` (no SDL runtime library). Linux builds an SDL GUID from sysfs ids and applies the matching mapping for button, axis and hat layout. `SGL_GAMECONTROLLERDB` can override the file path.

## Logging

`SGL/Log.hpp` provides `std::format_string`, `std::source_location`, a stream interface (`LogStream`), level filtering, and sinks (`ConsoleSink`, `FileSink`, `PlatformDebugSink`, `CallbackSink`). Macro example: `SLOGI("value {}", 42)`. `ConsoleSink` uses ANSI colors per level; each line starts with date, time, log level, source filename, and line number, followed by the message.

## CI

`.github/workflows/ci.yml` builds and tests on Linux (Xvfb device tests plus ASan/UBSan), Windows and macOS. Catch2 and the generated OpenGL bindings are checked in, so the build needs no network access. Device tests are opt-in and skip cleanly without a display.

## AudioIO

`lib/audio` provides `SGL::AudioIO` (single output device and loaders) plus `Wave`, `Sound`, `Music` and `AudioStream`. Decoding covers WAV, FLAC, MP3, OGG, QOA and XM; decoding works without a device, playback then stays silent. Examples: `examples/sgl_audio_io` and `examples/sgl_audio_stream` (MP3 decoded into a PCM stream). Full API: [`docs/audio-io.md`](../../docs/audio-io.md).

## Mathematics helpers

`SGL/Mathematics.hpp` provides scalar, geometry, ray, interpolation and complex-number helpers, now in the `SGL` namespace. Reference: [`docs/mathematics.md`](../../docs/mathematics.md).

## Gfx module

`lib/gfx` provides `Color`, `Image` and `ImageIO` as the `sgl_gfx` module. Reference: [`docs/gfx.md`](../../docs/gfx.md).

## Vendored audio codecs

`third_party/audio/` contains miniaudio, stb_vorbis, QOA and jar_xm from the original SGL project, including their licenses (`LICENSE`, `LICENSES.md`). CMake compiles them directly into the `sgl_audio` module; `libSGL` links that module and exposes the `AudioIO` API.

## Known limitations

- Linux uses X11; Wayland is not implemented (XWayland required).
- `/dev/input/event*` requires permissions; without them, joystick/FF are disabled and a warning is logged once.
- XInput pads support only rumble; constant/periodic/spring effects report `false`.
- macOS core profiles end at 4.1; NSOpenGL is deprecated.
- Windows and macOS backends cannot run on this Linux.
- No commits by the agent; changes remain in the working tree.
