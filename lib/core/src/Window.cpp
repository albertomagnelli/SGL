//
// Lifecycle of the single window: initialization in create, full release in the destructor.
//
#include <SGL/Window.hpp>
#include <SGL/detail/PlatformBackend.hpp>
#include <SGL/detail/GlDebug.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/Log.hpp>

#include <cstdlib>

namespace SGL
{
    Window* g_pWindow = nullptr;

    namespace
    {
        bool g_atexitRegistered{false};

        void OnProgramExit()
        {
            Window::destroy();
        }
    }

    Window::Window() = default;

    Window::~Window()
    {
        gl::Shutdown();
        if (m_backend)
        {
            m_backend->shutdown();
            delete m_backend;
            m_backend = nullptr;
        }
        SGL_LOG_INFO("Window and all resources released");
    }

    bool Window::create(const WindowConfig& config)
    {
        if (g_pWindow)
        {
            SGL_LOG_WARNING("A window already exists - second window rejected");
            return false;
        }

        auto backend = createBackend();
        if (!backend)
        {
            SGL_LOG_ERROR("No platform backend available");
            return false;
        }
        if (!backend->init(config))
        {
            SGL_LOG_ERROR("System initialization failed");
            return false;
        }
        if (!backend->createWindow(config))
        {
            backend->shutdown();
            SGL_LOG_ERROR("Window could not be created");
            return false;
        }

        const GlContextConfig glConfig{config.profile, config.glVersion, config.samples,
                                       config.debugContext};
        if (!gl::Initialize(glConfig, backend->glResolver()))
        {
            SGL_LOG_WARNING("Not all OpenGL functions could be loaded");
        }
        SetupGlDebug(config.debugContext);

        Window* newWindow = new Window();
        newWindow->m_backend = backend.release();
        newWindow->m_size = newWindow->m_backend->windowSize();
        newWindow->m_framebufferSize = newWindow->m_backend->framebufferSize();
        newWindow->m_position = newWindow->m_backend->windowPosition();
        newWindow->m_windowId = reinterpret_cast<u64>(newWindow->m_backend->nativeHandle());
        newWindow->m_title = config.title ? config.title : "SGL";
        g_pWindow = newWindow;

        if (!g_atexitRegistered)
        {
            std::atexit(&OnProgramExit);
            g_atexitRegistered = true;
        }
        return true;
    }

    void Window::destroy() noexcept
    {
        delete g_pWindow;
        g_pWindow = nullptr;
    }

    Window& Window::get()
    {
        static Window empty;
        return g_pWindow ? *g_pWindow : empty;
    }

    bool Window::shouldClose() const noexcept
    {
        return m_shouldClose;
    }

    void Window::pollEvents()
    {
        m_input.snapshot();
        if (m_backend)
        {
            m_backend->pollEvents(m_input);
            m_shouldClose = m_backend->shouldClose();
            m_size = m_backend->windowSize();
            m_framebufferSize = m_backend->framebufferSize();
            m_position = m_backend->windowPosition();
        }
        if (m_input.isKeyPressed(m_closeKey))
        {
            m_shouldClose = true;
        }
    }

    void Window::swapBuffers()
    {
        if (m_backend)
        {
            m_backend->swapBuffers();
        }
    }

    ivec2 Window::size() const noexcept
    {
        return m_size;
    }

    ivec2 Window::framebufferSize() const noexcept
    {
        return m_framebufferSize;
    }

    void Window::setCloseRequested(bool requested) noexcept
    {
        m_shouldClose = requested;
    }

    std::string Window::title() const
    {
        return m_title;
    }

    void Window::setTitle(std::string_view title)
    {
        m_title = title;
        if (m_backend)
        {
            m_backend->setTitle(title);
        }
    }

    void Window::setSize(ivec2 size)
    {
        if (m_backend)
        {
            m_backend->setWindowSize(size);
            m_size = m_backend->windowSize();
            m_framebufferSize = m_backend->framebufferSize();
        }
    }

    ivec4 Window::frameSize() const noexcept
    {
        return {m_position.x, m_position.y, m_size.x, m_size.y};
    }

    ivec2 Window::position() const noexcept
    {
        return m_position;
    }

    void Window::setPosition(ivec2 position)
    {
        if (m_backend)
        {
            m_backend->setWindowPosition(position);
            m_position = m_backend->windowPosition();
        }
    }

    void Window::center()
    {
        if (m_backend)
        {
            const ivec2 screen = m_backend->screenSize();
            setPosition({(screen.x - m_size.x) / 2, (screen.y - m_size.y) / 2});
        }
    }

    vec2 Window::contentScale() const noexcept
    {
        return m_backend ? m_backend->contentScale() : vec2{1.0f, 1.0f};
    }

    void Window::show() { if (m_backend) m_backend->showWindow(); }
    void Window::hide() { if (m_backend) m_backend->hideWindow(); }
    void Window::focus() { if (m_backend) m_backend->focusWindow(); }
    void Window::requestAttention() { if (m_backend) m_backend->requestAttention(); }
    void Window::iconify() { if (m_backend) m_backend->iconifyWindow(); }
    void Window::restore() { if (m_backend) m_backend->restoreWindow(); }
    void Window::maximize() { if (m_backend) m_backend->maximizeWindow(); }

    void Window::toggleFullscreen()
    {
        setAttrib(WindowAttrib::Fullscreen, !isFullscreen());
    }

    bool Window::isAttrib(WindowAttrib attrib) const noexcept
    {
        return m_backend && m_backend->getWindowState(attrib);
    }

    i32 Window::getAttrib(WindowAttrib attrib) const noexcept
    {
        return m_backend ? m_backend->getWindowAttribute(attrib) : 0;
    }

    void Window::setAttrib(WindowAttrib attrib, bool value)
    {
        if (m_backend)
        {
            m_backend->setWindowState(attrib, value);
        }
    }

    bool Window::isFullscreen() const noexcept
    {
        return isAttrib(WindowAttrib::Fullscreen);
    }

    f32 Window::opacity() const noexcept
    {
        return m_backend ? m_backend->windowOpacity() : 1.0f;
    }

    void Window::setOpacity(f32 opacity)
    {
        if (m_backend)
        {
            m_backend->setWindowOpacity(opacity);
        }
    }

    void Window::setSizeLimits(ivec2 minimum, ivec2 maximum)
    {
        m_minSize = minimum;
        m_maxSize = maximum;
        if (m_backend)
        {
            m_backend->setWindowSizeLimits(minimum, maximum);
        }
    }

    std::string Window::clipboardText() const
    {
        return m_backend ? m_backend->clipboardText() : std::string{};
    }

    void Window::setClipboardText(std::string_view text)
    {
        if (m_backend)
        {
            m_backend->setClipboardText(text);
        }
    }

    NativeHandle Window::nativeHandle() const noexcept
    {
        return m_backend ? m_backend->nativeHandle() : nullptr;
    }
}
