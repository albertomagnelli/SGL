//
// Force-feedback view: delegates to the active platform backend.
//
#include <SGL/ForceFeedback.hpp>
#include <SGL/Window.hpp>
#include <SGL/detail/PlatformBackend.hpp>

namespace SGL
{
    bool ForceFeedback::open() noexcept
    {
        if (!g_pWindow || !g_pWindow->backend())
        {
            return false;
        }
        m_open = g_pWindow->backend()->openForceFeedback(m_device);
        return m_open;
    }

    bool ForceFeedback::supports(ForceEffect effect) const noexcept
    {
        return m_open && g_pWindow && g_pWindow->backend() &&
               g_pWindow->backend()->supportsForceEffect(m_device, effect);
    }

    bool ForceFeedback::playRumble(f32 low, f32 high, f32 seconds) noexcept
    {
        if (!m_open || !g_pWindow || !g_pWindow->backend())
        {
            return false;
        }
        return g_pWindow->backend()->playRumble(m_device, low, high, seconds);
    }

    bool ForceFeedback::playEffect(ForceEffect effect, f32 strength, f32 seconds) noexcept
    {
        if (!m_open || !g_pWindow || !g_pWindow->backend())
        {
            return false;
        }
        return g_pWindow->backend()->playEffect(m_device, effect, strength, seconds);
    }

    void ForceFeedback::stop() noexcept
    {
        if (m_open && g_pWindow && g_pWindow->backend())
        {
            g_pWindow->backend()->stopRumble(m_device);
        }
    }

    void ForceFeedback::close() noexcept
    {
        if (m_open && g_pWindow && g_pWindow->backend())
        {
            g_pWindow->backend()->closeForceFeedback(m_device);
        }
        m_open = false;
    }
}
