//
// Example: gamepad/joystick states and rumble on key A.
//
#include "Example.hpp"

#include <SGL/Log.hpp>

#include <chrono>
#include <thread>

int main(int argc, char** argv)
{
    using namespace SGL;
    const auto options = ParseExampleOptions(argc, argv);
    if (!options || !StartExample(*options, "SGL Gamepad/Rumble"))
    {
        return options ? 0 : 1;
    }

    bool noDeviceReported = false;
    i32 rumbleCount = 0;
    const auto start = std::chrono::steady_clock::now();

    for (i32 frame = 0; frame < options->frames && !WindowShouldClose(); ++frame)
    {
        BeginFrame();

        if (frame == 30 && options->rumble)
        {
            for (i32 slot = 0; slot < InputSystem::kGamepadCount; ++slot)
            {
                if (GetGamepadState(slot).connected &&
                    SupportsForceEffect(slot, ForceEffect::Rumble))
                {
                    if (PlayRumble(slot, 0.4f, 0.8f, 0.3f))
                    {
                        ++rumbleCount;
                        SGL_LOG_INFO("Test rumble active on pad {} for 300 ms", slot);
                        // Keep the window alive so atexit/closeForceFeedback cannot
                        // remove the effect before its playback duration has elapsed.
                        std::this_thread::sleep_for(std::chrono::milliseconds(350));
                    }
                }
            }
        }

        if (frame % 30 == 0)
        {
            SGL_LOG_INFO("Frame {}: {} gamepads, {} joysticks", frame,
                         GetGamepadCount(), GetJoystickCount());
            for (i32 slot = 0; slot < InputSystem::kJoystickCount; ++slot)
            {
                const JoystickState stick = GetJoystickState(slot);
                if (stick.connected)
                {
                    SGL_LOG_INFO("  Joystick {}: '{}', axis0={:.2f}, hat0={}", slot, stick.name,
                                 GetJoystickAxis(slot, 0),
                                 static_cast<i32>(GetJoystickHat(slot, 0)));
                }
            }
            if (GetGamepadCount() == 0 && GetJoystickCount() == 0 && !noDeviceReported)
            {
                noDeviceReported = true;
                SGL_LOG_INFO("No gamepad/joystick detected (check evdev permissions)");
            }
        }

        for (i32 slot = 0; slot < InputSystem::kGamepadCount; ++slot)
        {
            if (IsGamepadButtonPressed(slot, GamepadButton::A))
            {
                if (PlayRumble(slot, 0.35f, 0.65f, 0.2f))
                {
                    ++rumbleCount;
                    SGL_LOG_INFO("Rumble active on pad {} for 200 ms", slot);
                    std::this_thread::sleep_for(std::chrono::milliseconds(250));
                }
            }
        }
        EndFrame();
        if (options->delayMs > 0)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(options->delayMs));
        }
    }

    const auto end = std::chrono::steady_clock::now();
    SGL_LOG_INFO("Successful rumble calls: {}", rumbleCount);
    PrintSummary(*options, std::chrono::duration<f64, std::milli>(end - start).count());
    DestroyWindow();
    return 0;
}
