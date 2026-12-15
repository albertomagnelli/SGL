//
// Read-only view of the InputSystem's gamepad cache.
//
#pragma once

#include <SGL/InputTypes.hpp>

namespace SGL
{
    class Gamepad
    {
    public:
        explicit Gamepad(i32 slot) noexcept : m_slot(slot) {}

        [[nodiscard]] bool update() noexcept;
        [[nodiscard]] bool isConnected() const noexcept;
        [[nodiscard]] bool isButtonDown(GamepadButton button) const noexcept;
        [[nodiscard]] bool isButtonPressed(GamepadButton button) const noexcept;
        [[nodiscard]] f32 axis(GamepadAxis axis) const noexcept;
        [[nodiscard]] const char* name() const noexcept;

    private:
        i32 m_slot;
    };
}
