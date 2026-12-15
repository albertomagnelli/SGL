//
// Snapshot mechanism: edges arise from current XOR previous, never from the event itself.
//
#include <SGL/detail/InputSystem.hpp>

#include <utility>

namespace SGL
{
    usize InputSystem::keyIndex(Key key) noexcept
    {
        const auto index = static_cast<usize>(static_cast<i32>(key));
        return index < kKeyCount ? index : 0;
    }

    usize InputSystem::buttonIndex(MouseButton button) noexcept
    {
        const auto index = static_cast<usize>(static_cast<i32>(button));
        return index < kMouseButtonCount ? index : 0;
    }

    void InputSystem::snapshot() noexcept
    {
        m_keysPrevious = m_keysCurrent;
        m_mousePrevious = m_mouseCurrent;
        m_lastMousePosition = m_mousePosition;
        m_mouseDelta = vec2{0.0f, 0.0f};
        m_wheelDelta = 0.0f;
        for (i32 slot = 0; slot < kGamepadCount; ++slot)
        {
            m_gamepadButtonsPrevious[static_cast<usize>(slot)] = gamepad(slot).buttons;
        }
    }

    void InputSystem::injectKey(Key key, bool down) noexcept
    {
        m_keysCurrent[keyIndex(key)] = down;
    }

    void InputSystem::injectMouseButton(MouseButton button, bool down) noexcept
    {
        m_mouseCurrent[buttonIndex(button)] = down;
    }

    void InputSystem::injectMouseMove(ivec2 position) noexcept
    {
        const vec2 newPosition = vec2{static_cast<f32>(position.x), static_cast<f32>(position.y)};
        m_mouseDelta = newPosition - m_lastMousePosition;
        m_mousePosition = newPosition;
    }

    void InputSystem::injectWheel(f32 delta) noexcept
    {
        m_wheelDelta += delta;
    }

    bool InputSystem::isKeyDown(Key key) const noexcept
    {
        return m_keysCurrent[keyIndex(key)];
    }

    bool InputSystem::isKeyPressed(Key key) const noexcept
    {
        const usize index = keyIndex(key);
        return m_keysCurrent[index] && !m_keysPrevious[index];
    }

    bool InputSystem::isKeyReleased(Key key) const noexcept
    {
        const usize index = keyIndex(key);
        return !m_keysCurrent[index] && m_keysPrevious[index];
    }

    bool InputSystem::isMouseButtonDown(MouseButton button) const noexcept
    {
        return m_mouseCurrent[buttonIndex(button)];
    }

    bool InputSystem::isMouseButtonPressed(MouseButton button) const noexcept
    {
        const usize index = buttonIndex(button);
        return m_mouseCurrent[index] && !m_mousePrevious[index];
    }

    bool InputSystem::isMouseButtonReleased(MouseButton button) const noexcept
    {
        const usize index = buttonIndex(button);
        return !m_mouseCurrent[index] && m_mousePrevious[index];
    }

    bool InputSystem::isGamepadButtonPressed(i32 slot, GamepadButton button) const noexcept
    {
        if (slot < 0 || slot >= kGamepadCount)
        {
            return false;
        }
        const usize index = static_cast<usize>(button);
        const auto& current = gamepad(slot).buttons;
        const auto& previous = m_gamepadButtonsPrevious[static_cast<usize>(slot)];
        return index < current.size() && current[index] && !previous[index];
    }
}
