//
// Smoke test for the vendored audio codec sources.
//
#include <catch_amalgamated.hpp>

#include <string>

extern "C" const char* ma_version_string(void);
extern "C" void ma_version(unsigned int* major, unsigned int* minor, unsigned int* revision);

TEST_CASE("Vendored miniaudio library is linked", "[audio][thirdparty]")
{
    const char* versionText = ma_version_string();
    REQUIRE(versionText != nullptr);
    const std::string version(versionText);
    CHECK(version.find('.') != std::string::npos);

    unsigned int major = 0;
    unsigned int minor = 0;
    unsigned int revision = 0;
    ma_version(&major, &minor, &revision);
    CHECK(minor > 0);
    CHECK(revision > 0);
}
