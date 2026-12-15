//
// Coverage tests for the complete window facade and Window class methods.
//
#include <catch_amalgamated.hpp>

#include <SGL/Core.hpp>
#include <SGL/Window.hpp>

#include <cstdlib>
#include <string>

namespace
{
    SGL::WindowConfig smallWindow()
    {
        SGL::WindowConfig config;
        config.width = 128;
        config.height = 96;
        config.title = "SGL Window API";
        return config;
    }

    bool displayAvailable() noexcept
    {
        return std::getenv("DISPLAY") != nullptr;
    }
}

TEST_CASE("Window getters are neutral without a window", "[window][api]")
{
    SGL::DestroyWindow();

    CHECK_FALSE(SGL::IsWindowReady());
    CHECK(SGL::WindowShouldClose());
    CHECK_FALSE(SGL::IsWindowFocused());
    CHECK_FALSE(SGL::IsWindowMinimized());
    CHECK_FALSE(SGL::IsWindowMaximized());
    CHECK_FALSE(SGL::IsWindowHidden());
    CHECK_FALSE(SGL::IsWindowHovered());
    CHECK_FALSE(SGL::IsWindowFullscreen());
    CHECK_FALSE(SGL::IsWindowState(SGL::WindowAttrib::Visible));
    CHECK(SGL::GetWindowSize() == ivec2{0, 0});
    CHECK(SGL::GetFramebufferSize() == ivec2{0, 0});
    CHECK(SGL::GetWindowPosition() == ivec2{0, 0});
    CHECK(SGL::GetWindowScaleDPI() == vec2{1.0f, 1.0f});
    CHECK(SGL::GetWindowHandle() == nullptr);
    CHECK(SGL::GetScreenWidth() == 0);
    CHECK(SGL::GetScreenHeight() == 0);
    CHECK(SGL::GetRenderWidth() == 0);
    CHECK(SGL::GetRenderHeight() == 0);
    CHECK(SGL::GetRenderSize() == ivec2{0, 0});
    CHECK(SGL::GetClipboardText().empty());

    SGL::SetWindowShouldClose(false);
    SGL::CloseWindow();
    SGL::SetCloseKey(SGL::Key::Escape);
    SGL::SetWindowTitle("ignored");
    SGL::SetWindowPosition({1, 2});
    SGL::SetWindowSize({3, 4});
    SGL::SetWindowOpacity(0.5f);
    SGL::SetWindowMinSize({1, 1});
    SGL::SetWindowMaxSize({9, 9});
    SGL::SetWindowSizeLimits({1, 1}, {9, 9});
    SGL::SetWindowState(SGL::WindowAttrib::Floating);
    SGL::ClearWindowState(SGL::WindowAttrib::Floating);
    SGL::ShowWindow();
    SGL::HideWindow();
    SGL::SetWindowFocused();
    SGL::MinimizeWindow();
    SGL::MaximizeWindow();
    SGL::RestoreWindow();
    SGL::RequestWindowAttention();
    SGL::ToggleFullscreen();
    SGL::SetClipboardText("ignored");
    SGL::BeginFrame();
    SGL::EndFrame();
    SGL::SwapBuffers();
    CHECK_FALSE(SGL::IsWindowReady());
}

TEST_CASE("Window free functions operate on the active window", "[window][api]")
{
    if (!displayAvailable())
    {
        SKIP("no DISPLAY - window API test skipped");
    }
    REQUIRE(SGL::CreateWindow(smallWindow()));
    SGL::BeginFrame();

    CHECK(SGL::IsWindowReady());
    CHECK_FALSE(SGL::WindowShouldClose());
    CHECK(SGL::GetWindowHandle() != nullptr);
    CHECK(SGL::GetWindowScaleDPI().x > 0.0f);

    SGL::SetWindowTitle("renamed");
    SGL::SetWindowPosition({10, 12});
    CHECK(SGL::GetWindowPosition() == ivec2{10, 12});

    SGL::SetWindowSize({256, 192});
    SGL::BeginFrame();
    CHECK(SGL::GetScreenWidth() == 256);
    CHECK(SGL::GetScreenHeight() == 192);
    CHECK(SGL::GetRenderWidth() == 256);
    CHECK(SGL::GetRenderHeight() == 192);
    CHECK(SGL::GetRenderSize() == ivec2{256, 192});

    SGL::SetWindowMinSize({64, 48});
    SGL::SetWindowMaxSize({512, 384});
    SGL::SetWindowSizeLimits({80, 60}, {400, 300});
    CHECK(SGL::Window::get().minSize() == ivec2{80, 60});
    CHECK(SGL::Window::get().maxSize() == ivec2{400, 300});

    SGL::SetWindowOpacity(0.25f);
    CHECK(SGL::Window::get().opacity() == Catch::Approx(0.25f));

    CHECK(SGL::IsWindowState(SGL::WindowAttrib::Samples) == false);
    SGL::SetWindowState(SGL::WindowAttrib::Floating);
    CHECK(SGL::IsWindowState(SGL::WindowAttrib::Floating));
    SGL::ClearWindowState(SGL::WindowAttrib::Floating);
    CHECK_FALSE(SGL::IsWindowState(SGL::WindowAttrib::Floating));

    SGL::HideWindow();
    CHECK(SGL::IsWindowHidden());
    SGL::ShowWindow();
    CHECK_FALSE(SGL::IsWindowHidden());
    SGL::MinimizeWindow();
    CHECK(SGL::IsWindowMinimized());
    SGL::RestoreWindow();
    CHECK_FALSE(SGL::IsWindowMinimized());
    SGL::MaximizeWindow();
    CHECK(SGL::IsWindowMaximized());
    SGL::RestoreWindow();
    CHECK_FALSE(SGL::IsWindowMaximized());
    SGL::ToggleFullscreen();
    CHECK(SGL::IsWindowFullscreen());
    SGL::ToggleFullscreen();
    CHECK_FALSE(SGL::IsWindowFullscreen());
    SGL::SetWindowFocused();
    SGL::RequestWindowAttention();
    (void)SGL::IsWindowFocused();
    (void)SGL::IsWindowHovered();

    SGL::SetClipboardText("window-api-test");
    CHECK(SGL::GetClipboardText() == "window-api-test");

    SGL::SetCloseKey(SGL::Key::F1);
    CHECK(SGL::Window::get().closeKey() == SGL::Key::F1);
    SGL::SetCloseKey(SGL::Key::Escape);

    SGL::CloseWindow();
    CHECK(SGL::WindowShouldClose());
    SGL::SetWindowShouldClose(false);
    CHECK_FALSE(SGL::WindowShouldClose());
    SGL::SwapBuffers();
    SGL::DestroyWindow();
    CHECK_FALSE(SGL::IsWindowReady());
}

TEST_CASE("Window class methods are complete", "[window][api]")
{
    if (!displayAvailable())
    {
        SKIP("no DISPLAY - window API test skipped");
    }
    const SGL::WindowConfig config = smallWindow();
    REQUIRE(SGL::Window::create(config));
    CHECK_FALSE(SGL::Window::create(config));

    SGL::Window& window = SGL::Window::get();
    CHECK(window.id() != 0);
    CHECK(window.title() == "SGL Window API");
    CHECK(window.size() == ivec2{128, 96});
    CHECK(window.framebufferSize() == ivec2{128, 96});
    CHECK(window.frameSize().z == 128);
    CHECK(window.contentScale().x > 0.0f);
    CHECK(window.nativeHandle() != nullptr);
    CHECK(window.backend() != nullptr);
    CHECK(window.input().isKeyDown(SGL::Key::Unknown) == false);

    window.setTitle("class-methods");
    CHECK(window.title() == "class-methods");
    window.setPosition({5, 7});
    CHECK(window.position() == ivec2{5, 7});
    window.setSize({200, 150});
    window.center();
    window.setSizeLimits({50, 40}, {300, 250});
    CHECK(window.minSize() == ivec2{50, 40});
    CHECK(window.maxSize() == ivec2{300, 250});
    window.setOpacity(0.75f);
    CHECK(window.opacity() == Catch::Approx(0.75f));

    window.show();
    CHECK(window.isVisible());
    window.setVisible(false);
    CHECK_FALSE(window.isVisible());
    window.setVisible(true);
    CHECK(window.isVisible());
    window.focus();
    window.requestAttention();
    window.iconify();
    CHECK(window.isIconified());
    window.restore();
    CHECK_FALSE(window.isIconified());
    window.maximize();
    CHECK(window.isMaximized());
    window.restore();
    window.toggleFullscreen();
    CHECK(window.isFullscreen());
    window.toggleFullscreen();
    CHECK_FALSE(window.isFullscreen());

    window.setResizable(true);
    CHECK(window.isResizable());
    window.setResizable(false);
    CHECK_FALSE(window.isResizable());
    window.setDecorated(true);
    CHECK(window.isDecorated());
    window.setDecorated(false);
    CHECK_FALSE(window.isDecorated());
    window.setFloating(true);
    CHECK(window.isFloating());
    window.setFloating(false);
    CHECK_FALSE(window.isFloating());
    CHECK_FALSE((window.isFocused() && window.isHovered()));
    CHECK(window.getAttrib(SGL::WindowAttrib::Samples) >= 0);
    window.setAttrib(SGL::WindowAttrib::Visible, true);
    CHECK(window.isAttrib(SGL::WindowAttrib::Visible));

    window.setClipboardText("class-clipboard");
    CHECK(window.clipboardText() == "class-clipboard");
    window.setCloseKey(SGL::Key::Delete);
    CHECK(window.closeKey() == SGL::Key::Delete);
    window.setCloseRequested(true);
    CHECK(window.shouldClose());
    window.setCloseRequested(false);
    CHECK_FALSE(window.shouldClose());
    window.pollEvents();
    window.swapBuffers();

    window.setVisible(true);
    SGL::Window::destroy();
    CHECK_FALSE(SGL::IsWindowReady());
}
