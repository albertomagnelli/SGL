//
// Device tests: run only with DISPLAY and a real OpenGL context (SGL_BUILD_GL_TESTS=ON).
//
#include <catch_amalgamated.hpp>

#include <SGL/Core.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/GlCompatibility.hpp>
#include <SGL/Window.hpp>

#include <cstdlib>

namespace
{
    [[nodiscard]] bool displayAvailable() noexcept
    {
        return std::getenv("DISPLAY") != nullptr;
    }

    [[nodiscard]] SGL::WindowConfig smallTestWindow()
    {
        SGL::WindowConfig config;
        config.width = 64;
        config.height = 64;
        config.title = "SGL device test";
        return config;
    }
}

TEST_CASE("An OpenGL context loads the core functions", "[gl][device]")
{
    if (!displayAvailable())
    {
        SKIP("no DISPLAY - device test skipped");
    }
    if (!SGL::CreateWindow(smallTestWindow()))
    {
        SKIP("no OpenGL context available - device test skipped");
    }

    CHECK(SGL::gl::IsLoaded("glClearColor"));
    CHECK(SGL::gl::IsLoaded("glDrawArrays"));
    CHECK(SGL::GetGlVersion().major >= 3);
    CHECK(SGL::gl::glGetError() == 0);

#ifndef NDEBUG
    i32 flags = 0;
    SGL::gl::glGetIntegerv(SGL::gl::GL_CONTEXT_FLAGS, &flags);
    CHECK((flags & SGL::gl::GL_CONTEXT_FLAG_DEBUG_BIT) != 0);
#endif

    SGL::DestroyWindow();
    CHECK(SGL::GetWindow() == nullptr);
}

TEST_CASE("A second window is rejected", "[window][device]")
{
    if (!displayAvailable())
    {
        SKIP("no DISPLAY - device test skipped");
    }
    if (!SGL::CreateWindow(smallTestWindow()))
    {
        SKIP("no OpenGL context available - device test skipped");
    }

    CHECK_FALSE(SGL::CreateWindow(smallTestWindow()));

    SGL::DestroyWindow();
}

TEST_CASE("Compatibility functions are loaded only in the compatibility profile", "[gl][device]")
{
    if (!displayAvailable())
    {
        SKIP("no DISPLAY - device test skipped");
    }

    SGL::WindowConfig compat = smallTestWindow();
    compat.profile = SGL::GlProfile::Compatibility;
    compat.glVersion = {2, 1};
    if (!SGL::CreateWindow(compat))
    {
        SKIP("no compatibility context available - device test skipped");
    }
    CHECK(SGL::gl::glBegin != nullptr);
    CHECK(SGL::gl::glClearColor != nullptr);
    SGL::DestroyWindow();

    SGL::WindowConfig core = smallTestWindow();
    core.profile = SGL::GlProfile::Core;
    if (!SGL::CreateWindow(core))
    {
        SKIP("no core context available - device test skipped");
    }
    CHECK(SGL::gl::glBegin == nullptr);
    SGL::DestroyWindow();
}

TEST_CASE("Window state API is available on the active window", "[window][device]")
{
    if (!displayAvailable())
    {
        SKIP("no DISPLAY - device test skipped");
    }
    if (!SGL::CreateWindow(smallTestWindow()))
    {
        SKIP("no OpenGL context available - device test skipped");
    }
    SGL::BeginFrame();

    CHECK(SGL::IsWindowReady());
    CHECK_FALSE(SGL::WindowShouldClose());
    CHECK(SGL::GetScreenWidth() == 64);
    CHECK(SGL::GetScreenHeight() == 64);

    SGL::SetWindowSize({320, 240});
    SGL::BeginFrame();
    CHECK(SGL::GetScreenWidth() == 320);
    CHECK(SGL::GetRenderSize().x == 320);

    SGL::SetWindowOpacity(0.5f);
    CHECK(SGL::Window::get().opacity() == Catch::Approx(0.5f));

    SGL::SetClipboardText("sgl-state-test");
    CHECK(SGL::GetClipboardText() == "sgl-state-test");

    SGL::ToggleFullscreen();
    CHECK(SGL::IsWindowFullscreen());
    SGL::ToggleFullscreen();
    CHECK_FALSE(SGL::IsWindowFullscreen());

    SGL::SetCloseKey(SGL::Key::Escape);
    CHECK(SGL::Window::get().closeKey() == SGL::Key::Escape);
    SGL::SetWindowShouldClose(true);
    CHECK(SGL::WindowShouldClose());

    SGL::DestroyWindow();
    CHECK_FALSE(SGL::IsWindowReady());
}

TEST_CASE("Force feedback starts a rumble effect", "[forcefeedback][device]")
{
    if (!displayAvailable())
    {
        SKIP("no DISPLAY - device test skipped");
    }
    if (!SGL::CreateWindow(smallTestWindow()))
    {
        SKIP("no OpenGL context available - device test skipped");
    }

    // The Linux backend rescans evdev devices every 30 frames.
    for (i32 frame = 0; frame < 40; ++frame)
    {
        SGL::BeginFrame();
    }

    bool tested = false;
    for (i32 slot = 0; slot < SGL::InputSystem::kGamepadCount; ++slot)
    {
        if (!SGL::GetGamepadState(slot).connected ||
            !SGL::SupportsForceEffect(slot, SGL::ForceEffect::Rumble))
        {
            continue;
        }
        CHECK(SGL::PlayRumble(slot, 0.4f, 0.8f, 0.25f));
        SGL::StopRumble(slot);
        tested = true;
        break;
    }
    if (!tested)
    {
        SKIP("no rumble-capable gamepad available");
    }
    SGL::DestroyWindow();
}
