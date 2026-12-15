//
// OpenGL debug messages are forwarded to the logger (debug builds only).
//
#include <SGL/detail/GlDebug.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/Log.hpp>

namespace SGL
{
#ifndef NDEBUG
    namespace
    {
        void debugCallback(u32, u32 type, u32 id, u32 severity, i32, const char* message, const void*)
        {
            const std::string_view text = message ? message : "";
            switch (severity)
            {
                case gl::GL_DEBUG_SEVERITY_HIGH:
                    SGL_LOG_ERROR("OpenGL error [type {}, id {}]: {}", type, id, text);
                    break;
                case gl::GL_DEBUG_SEVERITY_MEDIUM:
                    SGL_LOG_WARNING("OpenGL warning [type {}, id {}]: {}", type, id, text);
                    break;
                case gl::GL_DEBUG_SEVERITY_LOW:
                case gl::GL_DEBUG_SEVERITY_NOTIFICATION:
                    SGL_LOG_DEBUG("OpenGL note [type {}, id {}]: {}", type, id, text);
                    break;
                default:
                    SGL_LOG_DEBUG("OpenGL message [type {}, id {}]: {}", type, id, text);
                    break;
            }
        }
    }

    void SetupGlDebug(bool debugRequested)
    {
        if (!debugRequested || !gl::glDebugMessageCallback || !gl::glEnable || !gl::glDebugMessageControl)
        {
            SGL_LOG_INFO("OpenGL debug output inactive (feature or request missing)");
            return;
        }
        gl::glEnable(gl::GL_DEBUG_OUTPUT);
        gl::glEnable(gl::GL_DEBUG_OUTPUT_SYNCHRONOUS);
        gl::glDebugMessageCallback(&debugCallback, nullptr);
        gl::glDebugMessageControl(gl::GL_DONT_CARE, gl::GL_DONT_CARE, gl::GL_DONT_CARE, 0, nullptr, 1);
        SGL_LOG_INFO("OpenGL debug context active, messages go to the logger");
    }
#else
    void SetupGlDebug(bool)
    {
        // Release builds set no debug hints and install no callback.
    }
#endif
}
