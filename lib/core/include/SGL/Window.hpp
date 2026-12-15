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
        /**
         * @brief Creates the single window; a second call fails.
         * @see docs/window_api.md
         */
        [[nodiscard]] static bool create(const WindowConfig& config);
        /**
         * @brief Destroys the window and releases all resources.
         * @see docs/window_api.md
         */
        static void destroy() noexcept;
        /**
         * @brief Returns the single window or an inert placeholder.
         * @see docs/window_api.md
         */
        [[nodiscard]] static Window& get();

        /**
         * @brief Reports whether a close request is pending.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool shouldClose() const noexcept;
        /**
         * @brief Sets or clears the close flag.
         * @see docs/window_api.md
         */
        void setCloseRequested(bool requested) noexcept;
        /**
         * @brief Snapshots input and pumps native events.
         * @see docs/window_api.md
         */
        void pollEvents();
        /**
         * @brief Presents the current frame.
         * @see docs/window_api.md
         */
        void swapBuffers();

        /**
         * @brief Returns the key that requests close.
         * @see docs/window_api.md
         */
        [[nodiscard]] Key closeKey() const noexcept { return m_closeKey; }
        /**
         * @brief Sets the key that requests close.
         * @see docs/window_api.md
         */
        void setCloseKey(Key key) noexcept { m_closeKey = key; }

        /**
         * @brief Returns the native window id as an integer.
         * @see docs/window_api.md
         */
        [[nodiscard]] u64 id() const noexcept { return m_windowId; }
        /**
         * @brief Returns the window title.
         * @see docs/window_api.md
         */
        [[nodiscard]] std::string title() const;
        /**
         * @brief Changes the window title.
         * @see docs/window_api.md
         */
        void setTitle(std::string_view title);

        /**
         * @brief Returns the window size.
         * @see docs/window_api.md
         */
        [[nodiscard]] ivec2 size() const noexcept;
        /**
         * @brief Resizes the window.
         * @see docs/window_api.md
         */
        void setSize(ivec2 size);
        /**
         * @brief Returns the drawing buffer size.
         * @see docs/window_api.md
         */
        [[nodiscard]] ivec2 framebufferSize() const noexcept;
        /**
         * @brief Returns position and size as an ivec4.
         * @see docs/window_api.md
         */
        [[nodiscard]] ivec4 frameSize() const noexcept;
        /**
         * @brief Returns the stored window position.
         * @see docs/window_api.md
         */
        [[nodiscard]] ivec2 position() const noexcept;
        /**
         * @brief Moves the window.
         * @see docs/window_api.md
         */
        void setPosition(ivec2 position);
        /**
         * @brief Centers the window on the current screen.
         * @see docs/window_api.md
         */
        void center();
        /**
         * @brief Returns the DPI scale factor.
         * @see docs/window_api.md
         */
        [[nodiscard]] vec2 contentScale() const noexcept;

        /**
         * @brief Maps and shows the window.
         * @see docs/window_api.md
         */
        void show();
        /**
         * @brief Unmaps and hides the window.
         * @see docs/window_api.md
         */
        void hide();
        /**
         * @brief Requests focus and raises the window.
         * @see docs/window_api.md
         */
        void focus();
        /**
         * @brief Requests user attention.
         * @see docs/window_api.md
         */
        void requestAttention();
        /**
         * @brief Iconifies the window.
         * @see docs/window_api.md
         */
        void iconify();
        /**
         * @brief Restores the window.
         * @see docs/window_api.md
         */
        void restore();
        /**
         * @brief Maximizes the window.
         * @see docs/window_api.md
         */
        void maximize();
        /**
         * @brief Toggles fullscreen.
         * @see docs/window_api.md
         */
        void toggleFullscreen();

        /**
         * @brief Reads a boolean window attribute.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isAttrib(WindowAttrib attrib) const noexcept;
        /**
         * @brief Reads a numeric window attribute.
         * @see docs/window_api.md
         */
        [[nodiscard]] i32 getAttrib(WindowAttrib attrib) const noexcept;
        /**
         * @brief Sets a supported boolean window attribute.
         * @see docs/window_api.md
         */
        void setAttrib(WindowAttrib attrib, bool value);
        /**
         * @brief Reports whether the window is visible.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isVisible() const noexcept { return isAttrib(WindowAttrib::Visible); }
        /** @brief Shows or hides the window. @see docs/window_api.md */
        void setVisible(bool value) { setAttrib(WindowAttrib::Visible, value); }
        /**
         * @brief Reports whether the window is resizable.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isResizable() const noexcept { return isAttrib(WindowAttrib::Resizable); }
        /**
         * @brief Enables or disables resizing.
         * @see docs/window_api.md
         */
        void setResizable(bool value) { setAttrib(WindowAttrib::Resizable, value); }
        /**
         * @brief Reports whether the window is decorated.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isDecorated() const noexcept { return isAttrib(WindowAttrib::Decorated); }
        /**
         * @brief Requests decoration changes.
         * @see docs/window_api.md
         */
        void setDecorated(bool value) { setAttrib(WindowAttrib::Decorated, value); }
        /**
         * @brief Reports keyboard focus.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isFocused() const noexcept { return isAttrib(WindowAttrib::Focused); }
        /**
         * @brief Reports the fullscreen state.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isFullscreen() const noexcept;
        /**
         * @brief Reports the iconified state.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isIconified() const noexcept { return isAttrib(WindowAttrib::Iconified); }
        /**
         * @brief Reports the maximized state.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isMaximized() const noexcept { return isAttrib(WindowAttrib::Maximized); }
        /**
         * @brief Reports whether the pointer is over the window.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isHovered() const noexcept { return isAttrib(WindowAttrib::Hovered); }
        /**
         * @brief Reports whether the window is always on top.
         * @see docs/window_api.md
         */
        [[nodiscard]] bool isFloating() const noexcept { return isAttrib(WindowAttrib::Floating); }
        /**
         * @brief Sets the always-on-top state.
         * @see docs/window_api.md
         */
        void setFloating(bool value) { setAttrib(WindowAttrib::Floating, value); }

        /**
         * @brief Returns the window opacity.
         * @see docs/window_api.md
         */
        [[nodiscard]] f32 opacity() const noexcept;
        /**
         * @brief Sets the window opacity.
         * @see docs/window_api.md
         */
        void setOpacity(f32 opacity);
        /**
         * @brief Returns the lower size limit.
         * @see docs/window_api.md
         */
        [[nodiscard]] ivec2 minSize() const noexcept { return m_minSize; }
        /**
         * @brief Returns the upper size limit.
         * @see docs/window_api.md
         */
        [[nodiscard]] ivec2 maxSize() const noexcept { return m_maxSize; }
        /**
         * @brief Sets both size limits.
         * @see docs/window_api.md
         */
        void setSizeLimits(ivec2 minimum, ivec2 maximum);

        /**
         * @brief Reads UTF-8 clipboard text.
         * @see docs/window_api.md
         */
        [[nodiscard]] std::string clipboardText() const;
        /**
         * @brief Places UTF-8 text on the clipboard.
         * @see docs/window_api.md
         */
        void setClipboardText(std::string_view text);
        /**
         * @brief Returns the native window handle.
         * @see docs/window_api.md
         */
        [[nodiscard]] NativeHandle nativeHandle() const noexcept;
        /**
         * @brief Returns the frame input cache.
         * @see docs/window_api.md
         */
        [[nodiscard]] InputSystem& input() noexcept { return m_input; }
        [[nodiscard]] const InputSystem& input() const noexcept { return m_input; }
        /**
         * @brief Returns the active platform backend.
         * @see docs/window_api.md
         */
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

    /**
     * @brief Platform-independent handle to the single window.
     * @see docs/window_api.md
     */
    extern Window* g_pWindow;

    /**
     * @brief Returns the single window handle or nullptr.
     * @see docs/window_api.md
     */
    [[nodiscard]] inline Window* GetWindow() noexcept
    {
        return g_pWindow;
    }
}
