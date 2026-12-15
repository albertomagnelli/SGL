//
// Example: core profile with a custom shader and VAO/VBO.
//
#include "Example.hpp"

#include <SGL/GlFunctions.hpp>
#include <SGL/Log.hpp>

#include <array>
#include <chrono>
#include <string>
#include <vector>

namespace
{
    [[nodiscard]] bool compile(u32 shader, const char* sourceText)
    {
        const char* sources[] = {sourceText};
        SGL::gl::glShaderSource(shader, 1, sources, nullptr);
        SGL::gl::glCompileShader(shader);
        i32 status = 0;
        SGL::gl::glGetShaderiv(shader, SGL::gl::GL_COMPILE_STATUS, &status);
        if (!status && SGL::gl::glGetShaderInfoLog)
        {
            i32 length = 0;
            SGL::gl::glGetShaderiv(shader, SGL::gl::GL_INFO_LOG_LENGTH, &length);
            std::vector<char> buffer(length > 0 ? static_cast<std::size_t>(length) : 1);
            SGL::gl::glGetShaderInfoLog(shader, static_cast<i32>(buffer.size()), &length, buffer.data());
            SGL_LOG_ERROR("Shader error: {}", buffer.data());
        }
        return status != 0;
    }
}

int main(int argc, char** argv)
{
    using namespace SGL;
    auto options = ParseExampleOptions(argc, argv);
    if (!options)
    {
        return 1;
    }
    options->profile = GlProfile::Core;
    if (!StartExample(*options, "SGL GL Core"))
    {
        return options->help ? 0 : 1;
    }

    if (!gl::glCreateProgram || !gl::glCreateShader || !gl::glGenVertexArrays || !gl::glDrawArrays)
    {
        SGL_LOG_ERROR("Core functions missing - example cannot run");
        DestroyWindow();
        return 1;
    }

    constexpr const char* vertexText =
        "#version 330 core\n"
        "layout(location = 0) in vec2 aPosition;\n"
        "void main(){ gl_Position = vec4(aPosition, 0.0, 1.0); }\n";
    constexpr const char* fragmentText =
        "#version 330 core\n"
        "out vec4 outColor;\n"
        "void main(){ outColor = vec4(0.2, 0.7, 0.9, 1.0); }\n";

    const u32 vertex = gl::glCreateShader(gl::GL_VERTEX_SHADER);
    const u32 fragment = gl::glCreateShader(gl::GL_FRAGMENT_SHADER);
    if (!compile(vertex, vertexText) || !compile(fragment, fragmentText))
    {
        DestroyWindow();
        return 1;
    }
    const u32 program = gl::glCreateProgram();
    gl::glAttachShader(program, vertex);
    gl::glAttachShader(program, fragment);
    gl::glLinkProgram(program);
    i32 linkStatus = 0;
    gl::glGetProgramiv(program, gl::GL_LINK_STATUS, &linkStatus);
    if (!linkStatus)
    {
        SGL_LOG_ERROR("Program could not be linked");
        DestroyWindow();
        return 1;
    }

    constexpr std::array<f32, 6> points{-0.6f, -0.5f, 0.6f, -0.5f, 0.0f, 0.6f};
    u32 vao = 0;
    u32 vbo = 0;
    gl::glGenVertexArrays(1, &vao);
    gl::glBindVertexArray(vao);
    gl::glGenBuffers(1, &vbo);
    gl::glBindBuffer(gl::GL_ARRAY_BUFFER, vbo);
    gl::glBufferData(gl::GL_ARRAY_BUFFER, static_cast<i64>(points.size() * sizeof(f32)), points.data(),
                     gl::GL_STATIC_DRAW);
    gl::glVertexAttribPointer(0, 2, gl::GL_FLOAT, 0, 0, nullptr);
    gl::glEnableVertexAttribArray(0);

    const auto start = std::chrono::steady_clock::now();
    for (i32 frame = 0; frame < options->frames && !WindowShouldClose(); ++frame)
    {
        BeginFrame();
        const ivec2 size = GetFramebufferSize();
        if (gl::glViewport)
        {
            gl::glViewport(0, 0, size.x, size.y);
        }
        gl::glClearColor(0.05f, 0.05f, 0.10f, 1.0f);
        gl::glClear(gl::GL_COLOR_BUFFER_BIT);
        gl::glUseProgram(program);
        gl::glBindVertexArray(vao);
        gl::glDrawArrays(gl::GL_TRIANGLES, 0, 3);
        if (frame == 0 && gl::glGetError)
        {
            const u32 error = gl::glGetError();
            SGL_LOG_INFO("glGetError after the first frame: {}", error);
        }
        EndFrame();
    }

    const auto end = std::chrono::steady_clock::now();
    PrintSummary(*options, std::chrono::duration<f64, std::milli>(end - start).count());
    DestroyWindow();
    return 0;
}
