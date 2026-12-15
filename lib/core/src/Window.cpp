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
        }
    }

    void Window::swapBuffers()
    {
        if (m_backend)
        {
            m_backend->swapBuffers();
        }
    }

    void Window::setTitle(const char* title)
    {
        if (m_backend)
        {
            m_backend->setTitle(title);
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
}
