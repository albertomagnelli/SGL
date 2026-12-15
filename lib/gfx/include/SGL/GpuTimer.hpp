#pragma once

// ─────────────────────────────────────────────────────────────────────────────
// sgl · GpuTimer
//
// Measures the GPU time of a pass via GL_TIMESTAMP queries (glQueryCounter).
// Timestamps allow nested timers; results are retrieved with a 1–3 frame delay
// without glFinish(). Without query support (e.g. GLES), begin()/end() are no-ops
// and resolve() returns false.
//
//   static SGL::GpuTimer timer;
//   timer.begin();
//   // ... draw ...
//   timer.end();
//   float ms = 0.0f;
//   timer.resolve(ms);   // true once a new result is available
// ─────────────────────────────────────────────────────────────────────────────

#include <array>
#include <cstddef>

#include <SGL/GlFunctions.hpp>
#include <SGL/GlCompatibility.hpp>
#include <SGL/Types.hpp>

namespace SGL {

class GpuTimer {
public:
    GpuTimer() = default;
    ~GpuTimer();

    GpuTimer(const GpuTimer&) = delete;
    GpuTimer& operator=(const GpuTimer&) = delete;
    GpuTimer(GpuTimer&&) = delete;
    GpuTimer& operator=(GpuTimer&&) = delete;

    // Starts a measurement. Returns false if already active or unsupported.
    bool begin();
    void end();

    // Retrieves a finished result. Returns true if milliseconds was updated.
    bool resolve(f32& milliseconds) noexcept;

    [[nodiscard]] bool isSupported() const noexcept { return m_checked && m_supported; }
    [[nodiscard]] bool isActive() const noexcept { return m_active; }
    [[nodiscard]] f32 getLastMilliseconds() const noexcept { return m_lastMs; }

    void reset() noexcept;

private:
    static constexpr std::size_t kSlotCount = 4;

    void releaseQueries() noexcept;
    bool ensureSupport();

    // One start and one end timestamp per slot.
    std::array<GLuint, kSlotCount * 2> m_queries{};
    std::array<bool, kSlotCount>       m_pending{};
    std::size_t                        m_next{0};
    std::size_t                        m_activeSlot{0};
    bool m_active{false};
    bool m_checked{false};
    bool m_supported{false};
    f32 m_lastMs{0.0f};
};

} // namespace SGL