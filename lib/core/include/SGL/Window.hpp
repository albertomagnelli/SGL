//
// The library's single window. Construction initializes the entire system.
//
#pragma once

#include <SGL/Gl.hpp>
#include <SGL/detail/InputSystem.hpp>

namespace SGL
{
    class PlatformBackend;

    struct WindowConfig
    {
        i32 width{1280};
        i32 height{720};
        const char* title{"SGL"};
        GlProfile profile{GlProfile::Core};
        GlVersion glVersion{4, 6};
        i32 samples{0};
        bool vsync{true};
        bool resizable{false};
        bool fullscreen{false};
        bool debugContext{true};
    };

    class Window
    {
    public:
        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&&) = delete;
        Window& operator=(Window&&) = delete;
        ~Window();

        // Only one window is allowed: further calls return false and log a line.
        [[nodiscard]] static bool create(const WindowConfig& config);
        static void destroy() noexcept;
        [[nodiscard]] static Window& get();

        [[nodiscard]] bool shouldClose() const noexcept;
        void pollEvents();
        void swapBuffers();
        void setTitle(const char* title);

        [[nodiscard]] ivec2 size() const noexcept;
        [[nodiscard]] ivec2 framebufferSize() const noexcept;
        [[nodiscard]] InputSystem& input() noexcept { return m_input; }
        [[nodiscard]] const InputSystem& input() const noexcept { return m_input; }
        [[nodiscard]] PlatformBackend* backend() noexcept { return m_backend; }

    private:
        Window();

        PlatformBackend* m_backend{nullptr};
        InputSystem m_input;
        ivec2 m_size{0, 0};
        ivec2 m_framebufferSize{0, 0};
        bool m_shouldClose{false};
    };

    // Platform-independent handle as a global variable.
    extern Window* g_pWindow;

    [[nodiscard]] inline Window* GetWindow() noexcept
    {
        return g_pWindow;
    }
}
