//
// Example: compatibility profile with fixed-function immediate mode.
//
#include "Example.hpp"

#include <SGL/GlCompatibility.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/Log.hpp>

#include <chrono>

int main(int argc, char** argv)
{
    using namespace SGL;
    auto options = ParseExampleOptions(argc, argv);
    if (!options)
    {
        return 1;
    }
    options->profile = GlProfile::Compatibility;
    if (options->major < 2)
    {
        options->major = 2;
        options->minor = 1;
    }
    if (!StartExample(*options, "SGL GL Compatibility"))
    {
        return options->help ? 0 : 1;
    }

    if (!gl::glBegin || !gl::glEnd || !gl::glVertex3f || !gl::glOrtho)
    {
        SGL_LOG_ERROR("Compatibility functions not loaded - no immediate mode available");
        DestroyWindow();
        return 1;
    }

    const auto start = std::chrono::steady_clock::now();
    for (i32 frame = 0; frame < options->frames && !WindowShouldClose(); ++frame)
    {
        BeginFrame();
        const ivec2 size = GetFramebufferSize();
        if (gl::glViewport)
        {
            gl::glViewport(0, 0, size.x, size.y);
        }
        gl::glClearColor(0.08f, 0.04f, 0.08f, 1.0f);
        gl::glClear(gl::GL_COLOR_BUFFER_BIT);

        gl::glMatrixMode(gl::GL_PROJECTION);
        gl::glLoadIdentity();
        gl::glOrtho(-1.0, 1.0, -1.0, 1.0, -1.0, 1.0);
        gl::glMatrixMode(gl::GL_MODELVIEW);
        gl::glLoadIdentity();

        gl::glBegin(gl::GL_TRIANGLES);
        gl::glColor3f(1.0f, 0.25f, 0.2f);
        gl::glVertex3f(-0.6f, -0.5f, 0.0f);
        gl::glColor3f(0.2f, 1.0f, 0.3f);
        gl::glVertex3f(0.6f, -0.5f, 0.0f);
        gl::glColor3f(0.3f, 0.4f, 1.0f);
        gl::glVertex3f(0.0f, 0.6f, 0.0f);
        gl::glEnd();
        EndFrame();
    }

    const auto end = std::chrono::steady_clock::now();
    PrintSummary(*options, std::chrono::duration<f64, std::milli>(end - start).count());
    DestroyWindow();
    return 0;
}
