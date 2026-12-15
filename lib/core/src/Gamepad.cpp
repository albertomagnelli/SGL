//
// Gamepad view: reads only the InputSystem's cache.
//
#include <SGL/Gamepad.hpp>
#include <SGL/Window.hpp>

namespace SGL
{
    bool Gamepad::update() noexcept
    {
        return isConnected();
    }

    bool Gamepad::isConnected() const noexcept
    {
        return m_slot >= 0 && m_slot < InputSystem::kGamepadCount &&
               g_pWindow && g_pWindow->input().gamepad(m_slot).connected;
    }

    bool Gamepad::isButtonDown(GamepadButton button) const noexcept
    {
        if (!isConnected() || static_cast<i32>(button) < 0 ||
            static_cast<usize>(button) >= GamepadState{}.buttons.size())
        {
            return false;
        }
        return g_pWindow->input().gamepad(m_slot).buttons[static_cast<usize>(button)];
    }

    bool Gamepad::isButtonPressed(GamepadButton button) const noexcept
    {
        return isConnected() && g_pWindow->input().isGamepadButtonPressed(m_slot, button);
    }

    f32 Gamepad::axis(GamepadAxis axis) const noexcept
    {
        if (!isConnected() || static_cast<i32>(axis) < 0 ||
            static_cast<usize>(axis) >= GamepadState{}.axes.size())
        {
            return 0.0f;
        }
        return g_pWindow->input().gamepad(m_slot).axes[static_cast<usize>(axis)];
    }

    const char* Gamepad::name() const noexcept
    {
        return isConnected() ? g_pWindow->input().gamepad(m_slot).name : "";
    }
}
