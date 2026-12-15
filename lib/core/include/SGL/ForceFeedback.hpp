//
// Force-feedback access through the active backend.
//
#pragma once

#include <SGL/InputTypes.hpp>

namespace SGL
{
    class ForceFeedback
    {
    public:
        explicit ForceFeedback(i32 device) noexcept : m_device(device) {}

        [[nodiscard]] bool open() noexcept;
        [[nodiscard]] bool supports(ForceEffect effect) const noexcept;
        [[nodiscard]] bool playRumble(f32 low, f32 high, f32 seconds) noexcept;
        [[nodiscard]] bool playEffect(ForceEffect effect, f32 strength, f32 seconds) noexcept;
        void stop() noexcept;
        void close() noexcept;
        [[nodiscard]] bool isOpen() const noexcept { return m_open; }

    private:
        i32 m_device;
        bool m_open{false};
    };
}
