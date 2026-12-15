#pragma once

// ─────────────────────────────────────────────────────────────────────────────
// Image buffer with transformations as well as separate file input/output.
//
//   ImageError, ChannelCount, HasAlpha, ToString, FileExtension
//   FileFormatFromPath, Image, ImageIO
//   Image: getScanline, getChannel, setChannel, getPixel, fill, flip..., rotate..., scale...
//   ImageIO: Load, LoadFromMemory, Save, Encode, SaveToMemory and the
//            non-throwing variants TryLoad, TryLoadFromMemory, TrySave,
//            TryEncode and TrySaveToMemory
//
// Example:
//
//   Image img = ImageIO::Load("pfad.png");
//   img.convertTo(ImageFormat::Rgba);
//   Image half = img.scaled(0.5, Interpolation::Bilinear);
//   ImageIO::Save(img, "out.png");
// ─────────────────────────────────────────────────────────────────────────────

// ─────────────────────────────────────────────────────────────────────────────
// sgl · Image
//
// 2D image in main memory: loading, saving, flipping, rotating, scaling.
//
//   * Loading via stb_image (PNG/JPG/BMP/TGA/…), saving via stb_image_write
//     (PNG/JPG/BMP/TGA); the file format is derived from the extension
//   * Loading and saving also directly from/to memory (loadFromMemory,
//     encode) – useful for tests and embedded assets
//   * Formats: grayscale, grayscale+alpha, RGB, RGBA (8 bits per channel)
//   * Flipping horizontally/vertically – pixel-exact, no resampling
//   * Rotation: exact quarter turns (90/180/270, lossless) or arbitrary
//     angles with interpolation and optional expanded canvas
//   * Scaling with Nearest, Linear, Bilinear (area-correct) and Bicubic
//   * Image generation: multi-stop gradients (horizontal/vertical/radial) and
//     White/Perlin/Cellular noise into an existing image
//   * Filtering in premultiplied alpha, so transparent pixels do not
//     create dark fringes
//   * RAII: pixel buffer belongs to the object (std::vector), copy = deep copy,
//     no GL object, no manual free calls
//   * Errors as ImageError (file missing, unknown format, size 0, …)
//
// Project conventions: camelCase, bool getters with "is", members "m_".
//
// Example:
//
//   SGL::Image image = SGL::ImageIO::Load("assets/tex/dirt.png");
//   SGL::ImageIO::Save(image, "out/dirt_klein.png");
//
//   const SGL::Image klein   = image.scaled(256, 256, SGL::Interpolation::Bicubic);
//   const SGL::Image gedreht = image.rotated(90);                 // exact
//   const SGL::Image schief  = image.rotated(17, {SGL::Interpolation::Bilinear});
//   const SGL::Image spiegel = image.flippedHorizontally();
//
//   image.flipVertically();   // directly in the object
// ─────────────────────────────────────────────────────────────────────────────

#include <SGL/Color.hpp>
#include <SGL/Types.hpp>

#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace SGL {

// ─── Errors ──────────────────────────────────────────────────────────────────

class ImageError : public std::runtime_error {
public:
    explicit ImageError(const std::string& message) : std::runtime_error(message) {}
};

// ─── Formats ─────────────────────────────────────────────────────────────────

// The numeric value is also the channel count.
enum class ImageFormat : u8 { Gray = 1, GrayAlpha = 2, Rgb = 3, Rgba = 4 };

[[nodiscard]] constexpr i32 ChannelCount(ImageFormat format) noexcept {
    return static_cast<i32>(format);
}
[[nodiscard]] constexpr bool HasAlpha(ImageFormat format) noexcept {
    return format == ImageFormat::GrayAlpha || format == ImageFormat::Rgba;
}

// "gray", "grayalpha", "rgb", "rgba"
std::string_view ToString(ImageFormat format);

// ─── Interpolation ──────────────────────────────────────────────────────────

// Nearest  : nearest texel, no blending (pixel art, hard edges)
// Linear   : bilinear 2×2 tent around the source position (fast, sharp)
// Bilinear : the same tent, but when downscaling it is widened
//            to the source area – averages instead of aliasing (quality level)
// Bicubic  : Catmull-Rom over 4×4 texels, likewise widened
//            when downscaling; linear gradients stay exact
enum class Interpolation { Nearest, Linear, Bilinear, Bicubic };

std::string_view ToString(Interpolation interpolation);

// ─── File formats ───────────────────────────────────────────────────────────

enum class ImageFileFormat { Png, Jpeg, Bmp, Tga };

std::string_view ToString(ImageFileFormat format);
// "png", "jpg", "bmp", "tga"
std::string_view FileExtension(ImageFileFormat format);
// File extension, otherwise ImageError
[[nodiscard]] ImageFileFormat FileFormatFromPath(const std::filesystem::path& file);

// ─── Options ───────────────────────────────────────────────────────────────

struct LoadOptions {
    // Target format; if omitted, the file's channel count is preserved
    std::optional<ImageFormat> forceFormat{};
    // stb_image delivers the first row at the top – often undesirable for GL textures
    bool flipVertically{false};
};

struct SaveOptions {
    // Only evaluated for JPEG (1..100)
    i32 jpegQuality{90};
};

struct RotateOptions {
    Interpolation interpolation{Interpolation::Bilinear};
    // Choose the output size so that the rotated rectangle fits completely
    bool expandCanvas{true};
    // Background for areas outside the source image (RGBA, mapped
    // to the target format)
    std::array<u8, 4> fill{0, 0, 0, 0};
    bool premultiplyAlpha{true};
};

// ─── Image ────────────────────────────────────────────────────────────────────

class Image {
public:
    Image() = default;

    // Throws ImageError if width/height <= 0.
    Image(i32 width, i32 height, ImageFormat format, u8 fill = 0);
    // Takes a copy of the pixels; the buffer size must match exactly.
    Image(i32 width, i32 height, ImageFormat format, std::span<const u8> pixels);

    // ── State ──────────────────────────────────────────────────────────────
    [[nodiscard]] bool isEmpty() const noexcept { return m_pixels.empty(); }
    [[nodiscard]] bool isPowerOfTwo() const noexcept;
    [[nodiscard]] i32 getWidth() const noexcept { return m_width; }
    [[nodiscard]] i32 getHeight() const noexcept { return m_height; }
    [[nodiscard]] ImageFormat getFormat() const noexcept { return m_format; }
    [[nodiscard]] i32 getChannelCount() const noexcept { return SGL::ChannelCount(m_format); }
    [[nodiscard]] bool hasAlpha() const noexcept { return SGL::HasAlpha(m_format); }
    [[nodiscard]] std::size_t getByteSize() const noexcept { return m_pixels.size(); }
    [[nodiscard]] std::size_t getRowStride() const noexcept {
        return static_cast<std::size_t>(m_width) * static_cast<std::size_t>(getChannelCount());
    }

    u8* getData() noexcept { return m_pixels.data(); }
    [[nodiscard]] const u8* getData() const noexcept { return m_pixels.data(); }
    // Pointer to the start of a row; row 0 is at the top.
    u8* getScanline(i32 y);
    [[nodiscard]] const u8* getScanline(i32 y) const;

    // Checked accesses (throw ImageError outside the image).
    [[nodiscard]] u8 getChannel(i32 x, i32 y, i32 channel) const;
    void setChannel(i32 x, i32 y, i32 channel, u8 value);
    // Channels as {R,G,B,A} or {gray,0,0,0}; missing channels are 0.
    [[nodiscard]] std::array<u8, 4> getPixel(i32 x, i32 y) const;
    void fill(std::array<u8, 4> color);
    void fill(u8 value);

    // ── Flipping (exact, without resampling) ────────────────────────────────────
    [[nodiscard]] Image flippedHorizontally() const;
    [[nodiscard]] Image flippedVertically() const;
    void flipHorizontally();
    void flipVertically();

    // ── Rotation ───────────────────────────────────────────────────────────────
    // Exact for 90/180/270 (lossless), otherwise interpolated. The angle runs
    // clockwise; negative values rotate counterclockwise.
    [[nodiscard]] Image rotated(i32 clockwiseDegrees, const RotateOptions& options = {}) const;
    void rotate90Clockwise();
    void rotate180();
    void rotate270Clockwise();

    // ── Scaling ────────────────────────────────────────────────────────────
    [[nodiscard]] Image scaled(i32 newWidth, i32 newHeight,
                Interpolation interpolation = Interpolation::Bilinear) const;
    [[nodiscard]] Image scaled(f64 factor, Interpolation interpolation = Interpolation::Bilinear) const;
    // Preserves the aspect ratio, no enlargement beyond maxWidth/maxHeight.
    [[nodiscard]] Image scaledToFit(i32 maxWidth, i32 maxHeight,
                      Interpolation interpolation = Interpolation::Bilinear) const;
    void resize(i32 newWidth, i32 newHeight,
                Interpolation interpolation = Interpolation::Bilinear);

    // ── Cropping / conversion ─────────────────────────────────────────────
    [[nodiscard]] Image cropped(i32 x, i32 y, i32 width, i32 height) const;
    [[nodiscard]] Image converted(ImageFormat format) const;
    void convertTo(ImageFormat format);

    // Swaps content and metadata (copy-and-swap, so exceptions are safe).
    void swap(Image& other) noexcept;

private:
    [[nodiscard]] u8* pixel(i32 x, i32 y);
    [[nodiscard]] const u8* pixel(i32 x, i32 y) const;

    i32 m_width{0};
    i32 m_height{0};
    ImageFormat m_format{ImageFormat::Rgba};
    std::vector<u8> m_pixels{};
};

// ─── Image generation ────────────────────────────────────────────────────────
//
// Fill an existing image (size and format are preserved) and return it
// for chaining. The color stops are distributed evenly over [0,1].

Image& GenImageGradientHorizontal(Image& image, std::span<const Color> colors);
Image& GenImageGradientVertical(Image& image, std::span<const Color> colors);
// density > 1 shifts the colors outward, < 1 inward.
Image& GenImageGradientRadial(Image& image, std::span<const Color> colors,
                              f32 density = 1.0f);

Image& GenImageWhiteNoise(Image& image, f32 factor = 1.0f, u32 seed = 0);
// frequency = noise cycles across the image width; period > 0 tiles the cells.
Image& GenImagePerlinNoise(Image& image, f32 frequency = 4.0f, i32 octaves = 1,
                           f32 lacunarity = 2.0f, f32 gain = 0.5f,
                           u32 seed = 0, i32 period = 0);
Image& GenImageCellular(Image& image, i32 cellSize = 32, f32 jitter = 0.9f,
                        u32 seed = 0);

// ─── File input and output ────────────────────────────────────────────────

class ImageIO {
public:
    /// Loads an image from a file and throws ImageError on errors.
    [[nodiscard]] static Image Load(const std::filesystem::path& file,
                                    const LoadOptions& options = {});
    /// Decodes an image from a memory buffer and throws ImageError
    /// ImageError.
    [[nodiscard]] static Image LoadFromMemory(std::span<const u8> data,
                                              const LoadOptions& options = {});
    /// Saves an image; the target format and parent directories are derived
    /// or created. Throws ImageError on errors.
    static void Save(const Image& image, const std::filesystem::path& file,
                     const SaveOptions& options = {});
    /// Encodes an image into a memory buffer and throws ImageError
    /// ImageError.
    [[nodiscard]] static std::vector<u8> Encode(const Image& image, ImageFileFormat format,
                                                const SaveOptions& options = {});
    /// Like Encode(), just a more descriptive name for encoding into memory.
    [[nodiscard]] static std::vector<u8> SaveToMemory(const Image& image, ImageFileFormat format,
                                                      const SaveOptions& options = {}) {
        return Encode(image, format, options);
    }

    /// Non-throwing variant of Load().
    [[nodiscard]] static std::expected<Image, ImageError> TryLoad(
        const std::filesystem::path& file, const LoadOptions& options = {});
    /// Non-throwing variant of LoadFromMemory().
    [[nodiscard]] static std::expected<Image, ImageError> TryLoadFromMemory(
        std::span<const u8> data, const LoadOptions& options = {});
    /// Non-throwing variant of Save().
    [[nodiscard]] static std::expected<void, ImageError> TrySave(
        const Image& image, const std::filesystem::path& file,
        const SaveOptions& options = {});
    /// Non-throwing variant of Encode().
    [[nodiscard]] static std::expected<std::vector<u8>, ImageError> TryEncode(
        const Image& image, ImageFileFormat format, const SaveOptions& options = {});
    /// Non-throwing variant of SaveToMemory().
    [[nodiscard]] static std::expected<std::vector<u8>, ImageError> TrySaveToMemory(
        const Image& image, ImageFileFormat format, const SaveOptions& options = {}) {
        return TryEncode(image, format, options);
    }
};

void Swap(Image& first, Image& second) noexcept;

}  // namespace SGL