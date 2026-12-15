//
// The library's single window. Construction initializes the entire system.
//
#pragma once

#include <SGL/Gl.hpp>
#include <SGL/detail/InputSystem.hpp>
#include <SGL/WindowTypes.hpp>

#include <string>
#include <string_view>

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
        void setCloseRequested(bool requested) noexcept;
        void pollEvents();
        void swapBuffers();

        [[nodiscard]] Key closeKey() const noexcept { return m_closeKey; }
        void setCloseKey(Key key) noexcept { m_closeKey = key; }

        [[nodiscard]] u64 id() const noexcept { return m_windowId; }
        [[nodiscard]] std::string title() const;
        void setTitle(std::string_view title);

        [[nodiscard]] ivec2 size() const noexcept;
        void setSize(ivec2 size);
        [[nodiscard]] ivec2 framebufferSize() const noexcept;
        [[nodiscard]] ivec4 frameSize() const noexcept;
        [[nodiscard]] ivec2 position() const noexcept;
        void setPosition(ivec2 position);
        void center();
        [[nodiscard]] vec2 contentScale() const noexcept;

        void show();
        void hide();
        void focus();
        void requestAttention();
        void iconify();
        void restore();
        void maximize();
        void toggleFullscreen();

        [[nodiscard]] bool isAttrib(WindowAttrib attrib) const noexcept;
        [[nodiscard]] i32 getAttrib(WindowAttrib attrib) const noexcept;
        void setAttrib(WindowAttrib attrib, bool value);
        [[nodiscard]] bool isVisible() const noexcept { return isAttrib(WindowAttrib::Visible); }
        [[nodiscard]] bool isResizable() const noexcept { return isAttrib(WindowAttrib::Resizable); }
        void setResizable(bool value) { setAttrib(WindowAttrib::Resizable, value); }
        [[nodiscard]] bool isDecorated() const noexcept { return isAttrib(WindowAttrib::Decorated); }
        void setDecorated(bool value) { setAttrib(WindowAttrib::Decorated, value); }
        [[nodiscard]] bool isFocused() const noexcept { return isAttrib(WindowAttrib::Focused); }
        [[nodiscard]] bool isFullscreen() const noexcept;
        [[nodiscard]] bool isIconified() const noexcept { return isAttrib(WindowAttrib::Iconified); }
        [[nodiscard]] bool isMaximized() const noexcept { return isAttrib(WindowAttrib::Maximized); }
        [[nodiscard]] bool isHovered() const noexcept { return isAttrib(WindowAttrib::Hovered); }
        [[nodiscard]] bool isFloating() const noexcept { return isAttrib(WindowAttrib::Floating); }
        void setFloating(bool value) { setAttrib(WindowAttrib::Floating, value); }

        [[nodiscard]] f32 opacity() const noexcept;
        void setOpacity(f32 opacity);
        [[nodiscard]] ivec2 minSize() const noexcept { return m_minSize; }
        [[nodiscard]] ivec2 maxSize() const noexcept { return m_maxSize; }
        void setSizeLimits(ivec2 minimum, ivec2 maximum);

        [[nodiscard]] std::string clipboardText() const;
        void setClipboardText(std::string_view text);
        [[nodiscard]] NativeHandle nativeHandle() const noexcept;
        [[nodiscard]] InputSystem& input() noexcept { return m_input; }
        [[nodiscard]] const InputSystem& input() const noexcept { return m_input; }
        [[nodiscard]] PlatformBackend* backend() noexcept { return m_backend; }

    private:
        Window();

        PlatformBackend* m_backend{nullptr};
        InputSystem m_input;
        ivec2 m_size{0, 0};
        ivec2 m_framebufferSize{0, 0};
        ivec2 m_position{0, 0};
        ivec2 m_minSize{0, 0};
        ivec2 m_maxSize{0, 0};
        std::string m_title{"SGL"};
        u64 m_windowId{0};
        Key m_closeKey{Key::Escape};
        bool m_shouldClose{false};
    };

    // Platform-independent handle as a global variable.
    extern Window* g_pWindow;

    [[nodiscard]] inline Window* GetWindow() noexcept
    {
        return g_pWindow;
    }
}
