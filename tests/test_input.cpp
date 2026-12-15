//
// Device-free tests for key mapping and frame snapshots.
//
#include <catch_amalgamated.hpp>

#include <SGL/detail/InputSystem.hpp>
#include <SGL/detail/KeyMap.hpp>

using namespace SGL;

TEST_CASE("X11 keysym maps to the platform-independent key", "[input]")
{
    CHECK(MapX11KeySym(0x0061ul) == Key::A);
    CHECK(MapX11KeySym(0xff1bul) == Key::Escape);
}

TEST_CASE("Win32 virtual key maps to the platform-independent key", "[input]")
{
    CHECK(MapWin32VirtualKey(0x41u) == Key::A);
    CHECK(MapWin32VirtualKey(0x1bu) == Key::Escape);
}

TEST_CASE("macOS keycode maps to the platform-independent key", "[input]")
{
    CHECK(MapMacKeyCode(0x00u) == Key::A);
    CHECK(MapMacKeyCode(0x35u) == Key::Escape);
}

TEST_CASE("A pressed key is marked pressed for exactly one frame", "[input]")
{
    InputSystem input;
    input.snapshot();
    input.injectKey(Key::A, true);

    CHECK(input.isKeyDown(Key::A));
    CHECK(input.isKeyPressed(Key::A));
    CHECK_FALSE(input.isKeyReleased(Key::A));

    input.snapshot();

    CHECK(input.isKeyDown(Key::A));
    CHECK_FALSE(input.isKeyPressed(Key::A));
    CHECK_FALSE(input.isKeyReleased(Key::A));
}

TEST_CASE("A released key is marked released for exactly one frame", "[input]")
{
    InputSystem input;
    input.snapshot();
    input.injectKey(Key::A, true);
    input.snapshot();
    input.injectKey(Key::A, false);

    CHECK_FALSE(input.isKeyDown(Key::A));
    CHECK(input.isKeyReleased(Key::A));
}

TEST_CASE("Mouse wheel delta is reset in the next frame", "[input]")
{
    InputSystem input;
    input.snapshot();
    input.injectWheel(1.0f);
    CHECK(input.wheelDelta() == 1.0f);

    input.snapshot();
    CHECK(input.wheelDelta() == 0.0f);
}
