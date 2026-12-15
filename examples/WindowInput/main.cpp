//
// Example: window, keyboard, mouse, gamepads, and force-feedback capabilities.
//
#include "Example.hpp"

#include <SGL/GlFunctions.hpp>
#include <SGL/Log.hpp>

#include <chrono>

namespace
{
        void setColor(bool bright)
    {
        if (SGL::gl::glClearColor)
        {
            SGL::gl::glClearColor(bright ? 0.18f : 0.06f, 0.12f, bright ? 0.28f : 0.16f, 1.0f);
        }
    }
}

int main(int argc, char** argv)
{
    using namespace SGL;
    const auto options = ParseExampleOptions(argc, argv);
    if (!options || !StartExample(*options, "SGL Window/Input"))
    {
        return options ? 0 : 1;
    }

    const auto start = std::chrono::steady_clock::now();
    bool bright = false;
    for (i32 frame = 0; frame < options->frames && !WindowShouldClose(); ++frame)
    {
        BeginFrame();
        if (IsKeyPressed(Key::A))
        {
            bright = !bright;
            SGL_LOG_INFO("Key A pressed, bright background={}", bright);
        }
        if (frame % 30 == 0)
        {
            const vec2 mouse = GetMousePosition();
            SGL_LOG_INFO("Frame {}: mouse ({:.0f},{:.0f}), buttons L={} R={}, gamepads={}, joysticks={}",
                         frame, mouse.x, mouse.y,
                         IsMouseButtonDown(MouseButton::Left), IsMouseButtonDown(MouseButton::Right),
                         GetGamepadCount(), GetJoystickCount());
            for (i32 slot = 0; slot < InputSystem::kGamepadCount; ++slot)
            {
                const GamepadState pad = GetGamepadState(slot);
                if (pad.connected)
                {
                    SGL_LOG_INFO("  Pad {}: '{}', A={}, axis0={:.2f}, rumble={}", slot, pad.name,
                                 IsGamepadButtonDown(slot, GamepadButton::A),
                                 GetGamepadAxis(slot, GamepadAxis::LeftX),
                                 SupportsForceEffect(slot, ForceEffect::Rumble));
                }
            }
        }
        setColor(bright);
        if (gl::glClear)
        {
            gl::glClear(gl::GL_COLOR_BUFFER_BIT);
        }
        EndFrame();
    }

    const auto end = std::chrono::steady_clock::now();
    const f64 duration = std::chrono::duration<f64, std::milli>(end - start).count();
    PrintSummary(*options, duration);
    DestroyWindow();
    return 0;
}
