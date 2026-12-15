#pragma once

// ─────────────────────────────────────────────────────────────────────────────
// Texture2d and CubeMap via Direct State Access. Public interface of this header:
//
//   TextureError, Texture2d, FromImage, FromMemory, Unbind
//   ScopedBind, upload, updateRegion, generateMipmaps, setWrap/setFilter,
//   getWrapS, getWrapT, getMinFilter, getMagFilter, getMipmaps, getAnisotropy, getBorderColor,
//   setAnisotropy, setBorderColor, readBack, applyParameters
//   release, CubeMap, FromImages, FromCrossLayout, uploadFace
//   setSeamless, getFaceImage, InternalFormatFor, PixelFormatFor
//
// Example:
//
//   Texture2d tex = Texture2d::FromImage(image, TextureOptions{.anisotropy = 8.0f});
//   tex.use(0);
//   CubeMap sky = CubeMap::FromCrossLayout(cross);
//   sky.use(1);
// ─────────────────────────────────────────────────────────────────────────────

// ─────────────────────────────────────────────────────────────────────────────
// sgl · Texture
//
// GL textures as RAII classes: Texture2d and CubeMap.
//
//   * creation from an image (Gray, GrayAlpha, Rgb, Rgba) or from raw
//     pixels; the image format determines the internal GL format, mipmap levels
//     are stored from the start (immutable storage)
//   * wrap modes (Repeat, MirroredRepeat, ClampToEdge, ClampToBorder with
//     border color), min/mag filters, mipmaps, anisotropy, sRGB
//   * binding with a texture unit; ScopedBind restores binding and active unit
//     afterwards
//   * updating: upload() for the whole level, updateRegion() for a
//     sub-region, generateMipmaps()
//   * CubeMap from six individual images or from a cross layout
//     (3x4 grid), face order as in GL (+X, -X, +Y, -Y, +Z, -Z);
//     seamless filtering at the edges is enabled by default
//   * readBack()/getFaceImage() read the content back (tests, screenshots)
//   * residency (bindless) for drivers with GL_ARB_bindless_texture: handle
//     creation, making resident, use in the shader as sampler2D/samplerCube
//
// All calls require a current GL context (OpenGL 4.5 for DSA).
// The class consistently uses Direct State Access: glCreateTextures,
// glTextureStorage2D, glTextureSubImage2D/3D, glTextureParameteri/fv,
// glGenerateTextureMipmap, glGetTextureSubImage. A texture is never bound
// to describe or read it; glBindTextureUnit appears
// only in use()/ScopedBind() – that is sampler state for drawing.
// RAII: the texture name is deleted in the destructor, copying is forbidden,
// moving is allowed.
//
// Conventions: methods camelCase, free functions capitalized,
// bool getters with "is", members "m_".
//
// Example:
//
//   const Image bild = ImageIO::Load("assets/tex/dirt.png");
//   Texture2d boden = Texture2d::FromImage(bild, TextureOptions{.mipmaps = MipmapMode::Linear});
//   boden.use(0);                       // bind to unit 0
//   shader.setTexture("uAlbedo", boden.getId(), 0);
//
//   const CubeMap himmel = CubeMap::FromCrossLayout(ImageIO::Load("sky_cross.png"));
//   {
//       const CubeMap::ScopedBind bind(himmel, 3);   // restores everything afterwards
//       ...
//   }
// ─────────────────────────────────────────────────────────────────────────────

#include <SGL/Types.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/Gl.hpp>
#include <SGL/Geometry.hpp>
#include <SGL/Image.hpp>

#include <array>
#include <span>
#include <stdexcept>
#include <string>

namespace SGL {
using namespace gl;

// ─── Errors ──────────────────────────────────────────────────────────────────

class TextureError : public std::runtime_error {
public:
    explicit TextureError(const std::string& message) : std::runtime_error(message) {}
};

// ─── Parameters ──────────────────────────────────────────────────────────────

enum class TextureWrap { Repeat, MirroredRepeat, ClampToEdge, ClampToBorder };
enum class TextureFilter { Nearest, Linear };
enum class MipmapMode { None, Nearest, Linear };

struct TextureOptions {
    TextureWrap wrapS{TextureWrap::Repeat};
    TextureWrap wrapT{TextureWrap::Repeat};
    TextureWrap wrapR{TextureWrap::Repeat};  // for CubeMap only
    TextureFilter minFilter{TextureFilter::Linear};
    TextureFilter magFilter{TextureFilter::Linear};
    MipmapMode mipmaps{MipmapMode::Linear};
    // sRGB: color channels are linearized when read in the texture.
    // Grayscale has no sRGB format in GL and remains linear.
    bool isSrgb{false};
    // HDR: RGBA16F as internal format (values above 1.0 are preserved).
    // Only useful for RGBA targets; readBack() then does not return 8-bit values.
    bool isHdr{false};
    // 0 = off; otherwise the desired value, clamped to GL_MAX_TEXTURE_MAX_ANISOTROPY
    f32 anisotropy{0.0f};
    // Seamless filtering at the cube edges (CubeMap only). It is set as
    // a texture property (GL_TEXTURE_CUBE_MAP_SEAMLESS, GL 4.5), not as
    // global state – other textures remain unaffected.
    bool isSeamless{true};
    std::array<u8, 4> borderColor{0, 0, 0, 0};  // only with ClampToBorder
};

// ─── 2D texture ──────────────────────────────────────────────────────────────

class Texture2d {
public:
    Texture2d() = default;  // invalid, without a GL object
    ~Texture2d();

    Texture2d(Texture2d&& other) noexcept;
    Texture2d& operator=(Texture2d&& other) noexcept;
    Texture2d(const Texture2d&) = delete;
    Texture2d& operator=(const Texture2d&) = delete;

    // Upload an image (level 0); mipmaps are generated if needed.
    [[nodiscard]] static Texture2d FromImage(const Image& image, const TextureOptions& options = {});
    // Raw data; the buffer size must exactly match width*height*channels.
    // Empty texture with immutable storage – as a render target of a
    // framebuffer, without needing image data.
    [[nodiscard]] static Texture2d CreateStorage(i32 width, i32 height, ImageFormat format,
                                                const TextureOptions& options = {});
    [[nodiscard]] static Texture2d FromMemory(i32 width, i32 height, ImageFormat format,
                                std::span<const u8> pixels,
                                const TextureOptions& options = {});

    // ── State ──────────────────────────────────────────────────────────────
    [[nodiscard]] bool isValid() const noexcept { return m_id != 0; }
    [[nodiscard]] GLuint getId() const noexcept { return m_id; }
    [[nodiscard]] i32 getWidth() const noexcept { return m_width; }
    [[nodiscard]] i32 getHeight() const noexcept { return m_height; }
    [[nodiscard]] ImageFormat getFormat() const noexcept { return m_format; }
    [[nodiscard]] const TextureOptions& getOptions() const noexcept { return m_options; }
    [[nodiscard]] TextureWrap getWrapS() const noexcept { return m_options.wrapS; }
    [[nodiscard]] TextureWrap getWrapT() const noexcept { return m_options.wrapT; }
    [[nodiscard]] TextureFilter getMinFilter() const noexcept { return m_options.minFilter; }
    [[nodiscard]] TextureFilter getMagFilter() const noexcept { return m_options.magFilter; }
    [[nodiscard]] MipmapMode getMipmaps() const noexcept { return m_options.mipmaps; }
    [[nodiscard]] f32 getAnisotropy() const noexcept { return m_options.anisotropy; }
    [[nodiscard]] std::array<u8, 4> getBorderColor() const noexcept { return m_options.borderColor; }
    [[nodiscard]] bool hasMipmaps() const noexcept { return m_options.mipmaps != MipmapMode::None; }
    [[nodiscard]] bool isSrgb() const noexcept { return m_options.isSrgb; }

    // ── Binding ───────────────────────────────────────────────────────────────
    void use(i32 unit = 0) const;
    static void Unbind(i32 unit = 0);

    // Binds on a unit for the lifetime of the object and afterwards restores
    // the previously bound texture and the active unit.
    class ScopedBind {
    public:
        explicit ScopedBind(const Texture2d& texture, i32 unit = 0);
        ~ScopedBind();
        ScopedBind(const ScopedBind&) = delete;
        ScopedBind& operator=(const ScopedBind&) = delete;

    private:
        i32 m_unit{0};
        GLint m_previousTexture{0};
        GLint m_previousUnit{GL_TEXTURE0};
    };

    // ── Reloading data ──────────────────────────────────────────────────────
    // Replaces level 0; format and dimensions may change.
    void upload(const Image& image);
    // Writes a sub-region (image coordinates, pixels are counted).
    void updateRegion(const Rectangle& region, const Image& image) const;
    void generateMipmaps() const;

    // ── Changing parameters ────────────────────────────────────────────────────
    void setWrap(TextureWrap s, TextureWrap t);
    void setFilter(TextureFilter minFilter, TextureFilter magFilter, MipmapMode mipmaps);
    void setAnisotropy(f32 maxAnisotropy);
    void setBorderColor(std::array<u8, 4> color);

    // Read content back (level 0). For sRGB textures, GL returns linearized
    // values; for tests it is better to work without sRGB.
    [[nodiscard]] Image readBack() const;

    // ── Residency (bindless, GL_ARB_bindless_texture) ────────────────────────
    // Without the extension, these functions return false or throw a
    // TextureError. Immutable storage is required (both classes always
    // have it). A resident texture handle must be released before destroying the
    // texture – the destructor does this automatically.
    // In the shader: pass the handle as uvec2 and construct sampler2D(uHandle);
    // glUniformHandleui64ARB on a sampler2D is rejected by Mesa 25.2.8.
    [[nodiscard]] static bool IsResidencySupported();
    // 64-bit handle of the texture (created once and cached)
    [[nodiscard]] u64 getTextureHandle() const;
    [[nodiscard]] bool makeResident();
    [[nodiscard]] bool makeNonResident();
    [[nodiscard]] bool isResident() const;

private:
    void applyParameters() const;
    void release() noexcept;

    GLuint m_id{0};
    i32 m_width{0};
    i32 m_height{0};
    ImageFormat m_format{ImageFormat::Rgba};
    TextureOptions m_options{};
    mutable u64 m_handle{0};          // bindless handle, 0 = not yet created
    bool m_isResident{false};
};

// ─── CubeMap ────────────────────────────────────────────────────────────────

enum class CubeFace : u32 {
    PositiveX = 0,
    NegativeX = 1,
    PositiveY = 2,
    NegativeY = 3,
    PositiveZ = 4,
    NegativeZ = 5
};

class CubeMap {
public:
    CubeMap() = default;
    ~CubeMap();

    CubeMap(CubeMap&& other) noexcept;
    CubeMap& operator=(CubeMap&& other) noexcept;
    CubeMap(const CubeMap&) = delete;
    CubeMap& operator=(const CubeMap&) = delete;

    // Six faces in GL order; same dimensions and same format.
    [[nodiscard]] static CubeMap FromImages(const std::array<Image, 6>& faces,
                              const TextureOptions& options = {});
    // Cross layout 3x4 or 4x3 (each cell a square). The common
    // arrangements are recognized: horizontal (+X, -X, +Y, -Y) with +Z/-Z above or
    // below.
    [[nodiscard]] static CubeMap FromCrossLayout(const Image& cross, const TextureOptions& options = {});

    // ── State ──────────────────────────────────────────────────────────────
    [[nodiscard]] bool isValid() const noexcept { return m_id != 0; }
    [[nodiscard]] GLuint getId() const noexcept { return m_id; }
    [[nodiscard]] u32 getSize() const noexcept { return m_size; }
    [[nodiscard]] ImageFormat getFormat() const noexcept { return m_format; }
    [[nodiscard]] const TextureOptions& getOptions() const noexcept { return m_options; }
    [[nodiscard]] TextureWrap getWrapS() const noexcept { return m_options.wrapS; }
    [[nodiscard]] TextureWrap getWrapT() const noexcept { return m_options.wrapT; }
    [[nodiscard]] TextureWrap getWrapR() const noexcept { return m_options.wrapR; }
    [[nodiscard]] TextureFilter getMinFilter() const noexcept { return m_options.minFilter; }
    [[nodiscard]] TextureFilter getMagFilter() const noexcept { return m_options.magFilter; }
    [[nodiscard]] MipmapMode getMipmaps() const noexcept { return m_options.mipmaps; }
    [[nodiscard]] f32 getAnisotropy() const noexcept { return m_options.anisotropy; }
    [[nodiscard]] std::array<u8, 4> getBorderColor() const noexcept { return m_options.borderColor; }
    [[nodiscard]] bool hasMipmaps() const noexcept { return m_options.mipmaps != MipmapMode::None; }
    [[nodiscard]] bool isSrgb() const noexcept { return m_options.isSrgb; }
    // seamless filtering at the edges (see TextureOptions::isSeamless)
    [[nodiscard]] bool isSeamless() const noexcept { return m_options.isSeamless; }

    // ── Binding ───────────────────────────────────────────────────────────────
    void use(i32 unit = 0) const;
    static void Unbind(i32 unit = 0);

    class ScopedBind {
    public:
        explicit ScopedBind(const CubeMap& cubeMap, i32 unit = 0);
        ~ScopedBind();
        ScopedBind(const ScopedBind&) = delete;
        ScopedBind& operator=(const ScopedBind&) = delete;

    private:
        i32 m_unit{0};
        GLint m_previousTexture{0};
        GLint m_previousUnit{GL_TEXTURE0};
    };

    // ── Data ────────────────────────────────────────────────────────────────
    // Replaces one face (dimensions and format must match).
    void uploadFace(CubeFace face, const Image& image) const;
    void generateMipmaps() const;
    void setWrap(TextureWrap s, TextureWrap t, TextureWrap r);
    void setFilter(TextureFilter minFilter, TextureFilter magFilter, MipmapMode mipmaps);
    void setAnisotropy(f32 maxAnisotropy);
    // blends the cube edges into each other instead of showing hard seams
    void setSeamless(bool seamless);

    // Read a face back (level 0).
    [[nodiscard]] Image getFaceImage(CubeFace face) const;

    // ── Residency (bindless, see Texture2d) ────────────────────────────────
    [[nodiscard]] static bool IsResidencySupported();
    [[nodiscard]] u64 getTextureHandle() const;
    [[nodiscard]] bool makeResident();
    [[nodiscard]] bool makeNonResident();
    [[nodiscard]] bool isResident() const;

private:
    void applyParameters() const;
    void release() noexcept;

    GLuint m_id{0};
    u32 m_size{0};
    ImageFormat m_format{ImageFormat::Rgba};
    TextureOptions m_options{};
    mutable u64 m_handle{0};
    bool m_isResident{false};
};

// ─── Free helpers ───────────────────────────────────────────────────────────

// GL format for an image format (for diagnostics and tests).
[[nodiscard]] GLenum InternalFormatFor(ImageFormat format, bool isSrgb);
[[nodiscard]] GLenum PixelFormatFor(ImageFormat format);

}  // namespace SGL
