//
// Read-only view of the InputSystem's raw joystick cache.
//
#pragma once

#include <SGL/InputTypes.hpp>

namespace SGL
{
    class Joystick
    {
    public:
        explicit Joystick(i32 slot) noexcept : m_slot(slot) {}

        [[nodiscard]] bool update() noexcept;
        [[nodiscard]] bool isConnected() const noexcept;
        [[nodiscard]] f32 axis(i32 axis) const noexcept;
        [[nodiscard]] bool button(i32 button) const noexcept;
        [[nodiscard]] HatDirection hat(i32 hat) const noexcept;
        [[nodiscard]] const char* name() const noexcept;

    private:
        i32 m_slot;
    };
}
