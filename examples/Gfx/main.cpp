//
// Gfx example: generate a gradient, save it as PNG and reload it.
//
#include <SGL/Image.hpp>

#include <array>
#include <filesystem>
#include <iostream>

int main()
{
    using namespace SGL;

    Image                          image(256, 128, ImageFormat::Rgba);
    constexpr std::array stops{Color{255, 0, 0, 255},
                                         Color{0, 255, 0, 255},
                                         Color{0, 0, 255, 255}};
    GenImageGradientHorizontal(image, stops);

    const std::filesystem::path output(SGL_EXAMPLE_IMAGE);
    ImageIO::Save(image, output);
    const Image loaded = ImageIO::Load(output);

    std::cout << "Saved " << output << '\n';
    std::cout << "Loaded " << loaded.getWidth() << 'x' << loaded.getHeight() << ' '
              << ToString(loaded.getFormat()) << '\n';
    return 0;
}
