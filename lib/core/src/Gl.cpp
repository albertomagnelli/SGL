//
// Pure version negotiation - testable without an OpenGL context and thus without a device.
//
#include <SGL/Gl.hpp>

namespace SGL
{
    namespace
    {
        [[nodiscard]] constexpr i32 compare(GlVersion lhs, GlVersion rhs) noexcept
        {
            if (lhs.major != rhs.major)
            {
                return lhs.major < rhs.major ? -1 : 1;
            }
            if (lhs.minor != rhs.minor)
            {
                return lhs.minor < rhs.minor ? -1 : 1;
            }
            return 0;
        }
    }

    GlVersion ResolveVersion(GlVersion requested, GlProfile profile, GlVersion maximum) noexcept
    {
        if (requested.major <= 0 || maximum.major <= 0)
        {
            return {0, 0};
        }

        const GlVersion minimum = profile == GlProfile::Core ? GlVersion{3, 2} : GlVersion{2, 1};
        GlVersion result = compare(requested, maximum) <= 0 ? requested : maximum;

        if (compare(result, minimum) < 0)
        {
            return {0, 0};
        }
        return result;
    }
}
