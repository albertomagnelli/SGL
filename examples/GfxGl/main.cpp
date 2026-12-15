//
// Gfx GL example: create a shader, texture and framebuffer on a hidden window.
//
#include <SGL/Core.hpp>
#include <SGL/Framebuffer.hpp>
#include <SGL/GpuTimer.hpp>
#include <SGL/Noise.hpp>
#include <SGL/Image.hpp>
#include <SGL/Shader.hpp>
#include <SGL/Texture.hpp>

#include <array>
#include <iostream>

int main()
{
    using namespace SGL;

    WindowConfig config;
    config.width = 128;
    config.height = 128;
    config.title = "SGL gfx GL example";
    if (!CreateWindow(config))
    {
        std::cerr << "No OpenGL context available\n";
        return 1;
    }

    {
        ShaderSourceOptions shaderOptions;
        shaderOptions.version = 330;
        const std::vector<StageSource> stages{
            {.stage  = ShaderStage::Vertex,
             .source = "layout(location = 0) in vec2 aPosition;\n"
             "void main() { gl_Position = vec4(aPosition, 0.0, 1.0); }",
             .baseDir = {}, .debugName = "vertex"},
            {.stage  = ShaderStage::Fragment,
             .source = "out vec4 outColor;\n"
             "uniform vec4 uColor;\n"
             "void main() { outColor = uColor; }",
             .baseDir = {}, .debugName = "fragment"}};
        const Shader shader = Shader::FromSources(stages, shaderOptions);

        Image image(4, 4, ImageFormat::Rgba);
        image.fill(std::array<u8, 4>{20, 120, 200, 255});
        const Texture2d texture = Texture2d::FromImage(image);

        FramebufferOptions framebufferOptions;
        framebufferOptions.isDepth = false;
        Framebuffer target(64, 64, framebufferOptions);

        std::cout << "Shader program: " << shader.getId() << " (linked=" << shader.isLinked() << ")\n";
        std::cout << "Texture: " << texture.getWidth() << 'x' << texture.getHeight()
                  << " (id=" << texture.getId() << ")\n";
        std::cout << "Framebuffer: " << target.describe() << '\n';

        GpuTimer timer;
        if (timer.begin())
        {
            target.bind();
            target.clear(Color{0, 128, 255, 255});
            timer.end();
        }
        Framebuffer::BindDefault();

        NoiseConfig noiseConfig;
        noiseConfig.dimension = 2;
        noiseConfig.width = 32;
        noiseConfig.height = 32;
        noiseConfig.octaves = 2;
        Noise noise;
        if (noise.create(noiseConfig))
        {
            std::cout << "Noise: " << noise.getWidth() << 'x' << noise.getHeight()
                      << " texture=" << noise.getTextureId() << '\n';
        }
    }

    DestroyWindow();
    return 0;
}
