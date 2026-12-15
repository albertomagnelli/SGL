//
// Pure OpenGL version-negotiation logic (testable without a context).
//
#include <catch_amalgamated.hpp>

#include <SGL/Gl.hpp>

using namespace SGL;

TEST_CASE("ResolveVersion selects the highest available version", "[gl][config]")
{
    const GlVersion result = ResolveVersion({4, 6}, GlProfile::Core, {4, 1});
    CHECK(result.major == 4);
    CHECK(result.minor == 1);
}

TEST_CASE("ResolveVersion keeps a lower requested version", "[gl][config]")
{
    const GlVersion result = ResolveVersion({3, 3}, GlProfile::Core, {4, 6});
    CHECK(result.major == 3);
    CHECK(result.minor == 3);
}

TEST_CASE("ResolveVersion falls back to 2.1 in the compatibility profile", "[gl][config]")
{
    const GlVersion result = ResolveVersion({4, 6}, GlProfile::Compatibility, {2, 1});
    CHECK(result.major == 2);
    CHECK(result.minor == 1);
}

TEST_CASE("ResolveVersion reports a missing core version as 0.0", "[gl][config]")
{
    const GlVersion result = ResolveVersion({3, 3}, GlProfile::Core, {2, 1});
    CHECK(result.major == 0);
    CHECK(result.minor == 0);
}
