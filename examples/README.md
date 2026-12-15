# Examples

All examples use the same CLI helper (`examples/common/Example.hpp`):

| Option | Meaning |
|---|---|
| `--frames N` | Number of frames, then clean shutdown (default 120) |
| `--profile core\|compatibility` | OpenGL profile |
| `--gl-major N`, `--gl-minor N` | Requested OpenGL version (negotiated downward) |
| `--samples N` | MSAA request (limited by the driver) |
| `--no-debug` | Debug context off |
| `--rumble` | Start one test rumble on connected gamepads (`sgl_gamepad_rumble`) |
| `--log-level trace\|debug\|info\|warning\|error` | Log level |
| `--help` | Print help |

## Targets

| Target | Example |
|---|---|
| `sgl_window_input_demo` | Window, keyboard/mouse edges, gamepad/joystick list, FF capabilities |
| `sgl_gl_core` | Core profile, shader, VAO/VBO, triangle, `glGetError` |
| `sgl_gl_compatibility` | Compatibility profile, immediate mode (`gl::glBegin`/`gl::glVertex3f`) |
| `sgl_gamepad_rumble` | List devices and rumble on gamepad button A |
| `sgl_logging` | All log levels, format and stream style, file and callback sink, `std::jthread` |

Example invocation:

```bash
DISPLAY=:0 ./cmake-build-debug/examples/sgl_gl_core --frames 60 --profile core --gl-major 4 --gl-minor 6
DISPLAY=:0 ./cmake-build-debug/examples/sgl_gl_compatibility --frames 60 --profile compatibility --gl-major 2 --gl-minor 1
./cmake-build-debug/examples/sgl_logging --frames 4 --log-level trace
```
