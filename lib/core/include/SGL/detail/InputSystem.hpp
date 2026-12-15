//
// Device-independent input cache. Backends inject events; getters only read the caches.
//
#pragma once

#include <SGL/Types.hpp>
#include <SGL/InputTypes.hpp>

#include <array>

namespace SGL
{
    class InputSystem
    {
    public:
        // Copy current to previous and reset deltas BEFORE new events are injected.
        void snapshot() noexcept;

        void injectKey(Key key, bool down) noexcept;
        void injectMouseButton(MouseButton button, bool down) noexcept;
        void injectMouseMove(ivec2 position) noexcept;
        void injectWheel(f32 delta) noexcept;

        [[nodiscard]] bool isKeyDown(Key key) const noexcept;
        [[nodiscard]] bool isKeyPressed(Key key) const noexcept;
        [[nodiscard]] bool isKeyReleased(Key key) const noexcept;

        [[nodiscard]] bool isMouseButtonDown(MouseButton button) const noexcept;
        [[nodiscard]] bool isMouseButtonPressed(MouseButton button) const noexcept;
        [[nodiscard]] bool isMouseButtonReleased(MouseButton button) const noexcept;

        [[nodiscard]] vec2 mousePosition() const noexcept { return m_mousePosition; }
        [[nodiscard]] vec2 mouseDelta() const noexcept { return m_mouseDelta; }
        [[nodiscard]] f32 wheelDelta() const noexcept { return m_wheelDelta; }

        [[nodiscard]] GamepadState& gamepad(i32 slot) noexcept { return m_gamepads[static_cast<usize>(slot)]; }
        [[nodiscard]] const GamepadState& gamepad(i32 slot) const noexcept { return m_gamepads[static_cast<usize>(slot)]; }
        [[nodiscard]] JoystickState& joystick(i32 slot) noexcept { return m_joysticks[static_cast<usize>(slot)]; }
        [[nodiscard]] const JoystickState& joystick(i32 slot) const noexcept { return m_joysticks[static_cast<usize>(slot)]; }

        [[nodiscard]] bool isGamepadButtonPressed(i32 slot, GamepadButton button) const noexcept;

        static constexpr i32 kGamepadCount = 4;
        static constexpr i32 kJoystickCount = 8;

    private:
        static constexpr usize kKeyCount = static_cast<usize>(Key::Count);
        static constexpr usize kMouseButtonCount = static_cast<usize>(MouseButton::Count);

        std::array<bool, kKeyCount> m_keysCurrent{};
        std::array<bool, kKeyCount> m_keysPrevious{};
        std::array<bool, kMouseButtonCount> m_mouseCurrent{};
        std::array<bool, kMouseButtonCount> m_mousePrevious{};
        vec2 m_mousePosition{0.0f, 0.0f};
        vec2 m_lastMousePosition{0.0f, 0.0f};
        vec2 m_mouseDelta{0.0f, 0.0f};
        f32 m_wheelDelta{0.0f};
        std::array<GamepadState, static_cast<usize>(kGamepadCount)> m_gamepads{};
        std::array<JoystickState, static_cast<usize>(kJoystickCount)> m_joysticks{};
        std::array<std::array<bool, static_cast<usize>(GamepadButton::Count)>,
                   static_cast<usize>(kGamepadCount)> m_gamepadButtonsPrevious{};

        [[nodiscard]] static usize keyIndex(Key key) noexcept;
        [[nodiscard]] static usize buttonIndex(MouseButton button) noexcept;
    };
}
