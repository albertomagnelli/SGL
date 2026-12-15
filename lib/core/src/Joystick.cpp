//
// Joystick view: raw axes, buttons, and hats from the InputSystem cache.
//
#include <SGL/Joystick.hpp>
#include <SGL/Window.hpp>

namespace SGL
{
    bool Joystick::update() noexcept
    {
        return isConnected();
    }

    bool Joystick::isConnected() const noexcept
    {
        return m_slot >= 0 && m_slot < InputSystem::kJoystickCount &&
               g_pWindow && g_pWindow->input().joystick(m_slot).connected;
    }

    f32 Joystick::axis(i32 axis) const noexcept
    {
        if (!isConnected() || axis < 0 || axis >= 16)
        {
            return 0.0f;
        }
        return g_pWindow->input().joystick(m_slot).axes[static_cast<usize>(axis)];
    }

    bool Joystick::button(i32 button) const noexcept
    {
        if (!isConnected() || button < 0 || button >= 32)
        {
            return false;
        }
        return g_pWindow->input().joystick(m_slot).buttons[static_cast<usize>(button)];
    }

    HatDirection Joystick::hat(i32 hat) const noexcept
    {
        if (!isConnected() || hat < 0 || hat >= 4)
        {
            return HatDirection::Centered;
        }
        return g_pWindow->input().joystick(m_slot).hats[static_cast<usize>(hat)];
    }

    const char* Joystick::name() const noexcept
    {
        return isConnected() ? g_pWindow->input().joystick(m_slot).name : "";
    }
}
