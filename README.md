# SGL — Simple Game Library

[![deploy](https://img.shields.io/github/actions/workflow/status/albertomagnelli/SGL/ci.yml?label=deploy)](https://github.com/albertomagnelli/SGL/actions/workflows/ci.yml)
[![C++23](https://img.shields.io/badge/C%2B%2B-23-blue.svg)](https://isocpp.org/)
[![CMake](https://img.shields.io/badge/CMake-3.25%2B-green.svg)](https://cmake.org/)

A modular C++23 library for windowing, native input, OpenGL, audio and in-memory graphics. The public aggregate target is `libSGL`; each coherent area is an independent static library that can also be linked alone.

## Modules

| Target | Contents | Separate option |
|---|---|---|
| `sgl_core` | One native window, keyboard/mouse/gamepad/joystick input with force feedback, generated OpenGL 4.6 bindings, logging and mathematics helpers | `SGL_BUILD_CORE` |
| `sgl_audio` | `AudioIO`, `Wave`, `Sound`, `Music`, `AudioStream`; WAV/FLAC/MP3/OGG/QOA/XM decoding through vendored codecs | `SGL_BUILD_AUDIO` |
| `sgl_gfx` | `Color`, `Image`/`ImageIO`, `Rectangle`, `Shader`, `Texture2d`/`CubeMap`, `Framebuffer` | `SGL_BUILD_GFX` |

Namespaced aliases are available: `SGL::SGL`, `SGL::core`, `SGL::audio`, `SGL::gfx`. See [docs/modular-build.md](docs/modular-build.md).

## Platforms

| OS | Window / context | Input / force feedback |
|---|---|---|
| Linux | X11 + GLX (core/compatibility up to 4.6, generated bindings: 650 core + 398 compatibility entry points) | X11 events, evdev, `ff_effect` |
| Windows | Win32 + WGL | WM_* events, XInput, DirectInput8 |
| macOS | Cocoa + NSOpenGL | NSView events, IOKit HID, ForceFeedback.framework |

Everything is built from native platform APIs; GLFW, SDL and SFML are not used. Catch2, stb_image and the audio codecs are vendored, so configuring needs no network access.

## Build

Requirements: CMake 3.25+, a C++23 compiler, GLM headers and the platform's native development packages.

```bash
cmake -S . -B build -G Ninja \
  -DSGL_BUILD_TESTS=ON -DSGL_BUILD_GL_TESTS=ON -DSGL_BUILD_EXAMPLES=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

Useful options: `SGL_BUILD_CORE`, `SGL_BUILD_AUDIO`, `SGL_BUILD_GFX`, `SGL_BUILD_TESTS`, `SGL_BUILD_GL_TESTS`, `SGL_BUILD_EXAMPLES`, `SGL_LOG_LEVEL`. A core-only build works with `-DSGL_BUILD_AUDIO=OFF -DSGL_BUILD_GFX=OFF`.

## Examples

- `sgl_window_input_demo` — window, input and GL context
- `sgl_gl_core`, `sgl_gl_compatibility` — OpenGL profiles
- `sgl_gamepad_rumble`, `sgl_logging` — input and logging
- `sgl_audio_io`, `sgl_audio_stream` — file loading and caller-fed PCM streaming
- `sgl_gfx_image`, `sgl_gfx_gl` — image IO and OpenGL resources

## Tests

`ctest` runs headless core tests plus device tests when `DISPLAY` is available; device tests skip cleanly otherwise. CI additionally builds with AddressSanitizer/UndefinedBehaviorSanitizer and compiles on Windows and macOS.

## Documentation

- [Window API](docs/window_api.md)
- [AudioIO API](docs/audio-io.md)
- [Gfx module](docs/gfx.md)
- [Mathematics API](docs/mathematics.md)
- [Modular build layout](docs/modular-build.md)
- [Core README](lib/core/README.md)

## Notes

Only one window can exist per process; `CreateWindow` initializes the platform backend, GL context and bindings, and the `atexit` hook releases them. Audio decoding works without an output device; playback is then silent. Linux currently uses X11 (XWayland for Wayland sessions).
