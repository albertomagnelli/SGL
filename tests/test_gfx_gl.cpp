//
// Device tests for Shader, Texture2d and Framebuffer.
// Run only with DISPLAY and a real OpenGL context (SGL_BUILD_GL_TESTS=ON).
//
#include <catch_amalgamated.hpp>

#include <SGL/Core.hpp>
#include <SGL/Framebuffer.hpp>
#include <SGL/GpuTimer.hpp>
#include <SGL/Noise.hpp>
#include <SGL/Image.hpp>
#include <SGL/Shader.hpp>
#include <SGL/Texture.hpp>

#include <array>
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
        config.title = "SGL gfx device test";
        return config;
    }
}

TEST_CASE("Shader links and exposes uniforms", "[gfx][gl][device]")
{
    if (!displayAvailable() || !SGL::CreateWindow(smallTestWindow()))
    {
        SKIP("no OpenGL context available - gfx device test skipped");
    }

    using namespace SGL;
    {
    ShaderSourceOptions options;
    options.version = 330;
    const std::vector<StageSource> stages{
        {ShaderStage::Vertex,
         "layout(location = 0) in vec2 aPosition;\n"
         "uniform float uScale;\n"
         "void main() { gl_Position = vec4(aPosition * uScale, 0.0, 1.0); }",
         {}, "vertex"},
        {ShaderStage::Fragment,
         "out vec4 outColor;\n"
         "void main() { outColor = vec4(1.0); }",
         {}, "fragment"}};

    const Shader shader = Shader::FromSources(stages, options);
    REQUIRE(shader.isValid());
    CHECK(shader.isLinked());
    CHECK(shader.getId() != 0);
    CHECK(shader.hasUniform("uScale"));
    shader.use();
    shader.setUniform("uScale", 2.0f);
    Shader::Unbind();
    }

    DestroyWindow();
}

TEST_CASE("Texture2d uploads image data", "[gfx][gl][device]")
{
    if (!displayAvailable() || !SGL::CreateWindow(smallTestWindow()))
    {
        SKIP("no OpenGL context available - gfx device test skipped");
    }

    using namespace SGL;
    {
    Image image(4, 4, ImageFormat::Rgba);
    image.fill(std::array<u8, 4>{12, 34, 56, 255});
    const Texture2d texture = Texture2d::FromImage(image);
    REQUIRE(texture.isValid());
    CHECK(texture.getId() != 0);
    CHECK(texture.getWidth() == 4);
    CHECK(texture.getHeight() == 4);
    CHECK(texture.getFormat() == ImageFormat::Rgba);
    texture.use(0);
    Texture2d::Unbind(0);
    }

    DestroyWindow();
}

TEST_CASE("Framebuffer is complete and readback works", "[gfx][gl][device]")
{
    if (!displayAvailable() || !SGL::CreateWindow(smallTestWindow()))
    {
        SKIP("no OpenGL context available - gfx device test skipped");
    }

    using namespace SGL;
    {
    FramebufferOptions options;
    options.isDepth = false;
    Framebuffer target(8, 8, options);
    REQUIRE(target.isValid());
    CHECK(target.getWidth() == 8);
    CHECK(target.getHeight() == 8);
    CHECK(target.getColorAttachmentCount() == 1);
    CHECK(target.isComplete());
    target.bind();
    target.clear(Color{255, 0, 0, 255});
    const Image pixels = target.readPixels();
    CHECK(pixels.getWidth() == 8);
    CHECK(pixels.getHeight() == 8);
    Framebuffer::BindDefault();
    }

    DestroyWindow();
}

TEST_CASE("GpuTimer can start and stop a measurement", "[gfx][gl][device]")
{
    if (!displayAvailable() || !SGL::CreateWindow(smallTestWindow()))
    {
        SKIP("no OpenGL context available - gfx device test skipped");
    }

    using namespace SGL;
    {
        GpuTimer timer;
        const bool started = timer.begin();
        if (started)
        {
            CHECK(timer.isSupported());
            timer.end();
            f32 milliseconds = -1.0f;
            if (timer.resolve(milliseconds))
            {
                CHECK(milliseconds >= 0.0f);
            }
            else
            {
                CHECK(milliseconds == -1.0f);
            }
            timer.reset();
        }
        else
        {
            CHECK_FALSE(timer.isSupported());
        }
    }

    DestroyWindow();
}

TEST_CASE("Noise generates a texture and image", "[gfx][gl][device]")
{
    if (!displayAvailable() || !SGL::CreateWindow(smallTestWindow()))
    {
        SKIP("no OpenGL context available - gfx device test skipped");
    }

    using namespace SGL;
    {
        NoiseConfig config;
        config.dimension = 2;
        config.width = 32;
        config.height = 32;
        config.octaves = 2;
        config.seed = 42;
        Noise noise;
        REQUIRE(noise.create(config));
        CHECK(noise.isValid());
        CHECK(noise.generate());
        CHECK(noise.getTextureId() != 0);
        const Image image = noise.toImage();
        CHECK(image.getWidth() == 32);
        CHECK(image.getHeight() == 32);
    }

    DestroyWindow();
}
