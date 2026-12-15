//
// Platform-independent OpenGL configuration and pure version negotiation.
//
#pragma once

#include <SGL/Types.hpp>

namespace SGL
{
    enum class GlProfile : u8
    {
        Core = 0,
        Compatibility = 1
    };

    struct GlVersion
    {
        i32 major{4};
        i32 minor{6};
    };

    struct GlContextConfig
    {
        GlProfile profile{GlProfile::Core};
        GlVersion requested{4, 6};
        i32 samples{0};
        bool debug{false};
    };

    // Selects the highest available version that does not exceed the requested one.
    // Core starts at 3.2, Compatibility at 2.1. Without a valid level, {0,0} is returned.
    [[nodiscard]] GlVersion ResolveVersion(GlVersion requested, GlProfile profile, GlVersion maximum) noexcept;
}
