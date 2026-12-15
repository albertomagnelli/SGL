//
// Unit tests for the SDL3-compatible gamepad mapping database.
//
#include <catch_amalgamated.hpp>

#include <SGL/detail/GamepadDatabase.hpp>

#include <string>

TEST_CASE("SDL GUID is built little-endian from sysfs ids", "[gamepad][database]")
{
    REQUIRE(SGL::MakeSdlGuid(3, 0x046du, 0xc219u, 0x0111u) ==
            "030000006d04000019c2000011010000");
}

TEST_CASE("SDL database maps the Logitech gamepad on Linux", "[gamepad][database]")
{
    SGL::GamepadDatabase& database = SGL::GamepadDatabase::instance();
    REQUIRE(database.load(SGL_GAMEPAD_DB_PATH));

    const std::string guid = SGL::MakeSdlGuid(3, 0x046du, 0xc219u, 0x0111u);
    const SGL::GamepadMapping* mapping = database.find(guid.c_str(), "Linux");
    REQUIRE(mapping != nullptr);
    CHECK(mapping->name.find("F710") != std::string::npos);
    CHECK(mapping->buttons[static_cast<usize>(SGL::GamepadButton::A)] == 1);
    CHECK(mapping->buttons[static_cast<usize>(SGL::GamepadButton::Start)] == 9);
    CHECK(mapping->axes[static_cast<usize>(SGL::GamepadAxis::LeftX)] == 0);
    CHECK(mapping->axes[static_cast<usize>(SGL::GamepadAxis::LeftY)] == 1);
    CHECK(mapping->hatBits[static_cast<usize>(SGL::GamepadButton::DPadUp)] == 1);
    CHECK(mapping->hatBits[static_cast<usize>(SGL::GamepadButton::DPadRight)] == 2);
}

TEST_CASE("SDL database maps the connected generic Xbox pad", "[gamepad][database]")
{
    SGL::GamepadDatabase& database = SGL::GamepadDatabase::instance();
    REQUIRE(database.load(SGL_GAMEPAD_DB_PATH));

    const std::string guid = SGL::MakeSdlGuid(3, 0x056eu, 0x2025u, 0x0101u);
    const SGL::GamepadMapping* mapping = database.find(guid.c_str(), "Linux");
    REQUIRE(mapping != nullptr);
    CHECK(mapping->name == "Generic X-Box Controller");
    CHECK(mapping->buttons[static_cast<usize>(SGL::GamepadButton::A)] == 0);
    CHECK(mapping->buttons[static_cast<usize>(SGL::GamepadButton::X)] == 3);
    CHECK(mapping->buttons[static_cast<usize>(SGL::GamepadButton::Y)] == 2);
    CHECK(mapping->axes[static_cast<usize>(SGL::GamepadAxis::RightX)] == 3);
    CHECK(mapping->axes[static_cast<usize>(SGL::GamepadAxis::RightTrigger)] == 5);
}
