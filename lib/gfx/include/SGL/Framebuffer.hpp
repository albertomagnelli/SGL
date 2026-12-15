#pragma once

// ─────────────────────────────────────────────────────────────────────────────
// Render targets with one or more color attachments, optionally depth and
// stencil, optionally multisampled (MSAA 2x, 4x, 8x, 16x):
//
//   SampleCount: One, Two, Four, Eight, Sixteen
//   FramebufferOptions { width, height, colorFormat, samples, isDepth, isStencil,
//                        isSrgb, colorAttachments }
//   Framebuffer: Framebuffer(width, height, options), resize, bind, Unbind,
//                clear, isComplete, getColorTexture, getColorRenderbuffer, readPixels,
//                getWidth, getHeight, getSamples, isMultisampled, hasDepth, hasStencil
//   Free functions: BlitFramebuffer(src, dst, ...), ResolveFramebuffer(src, dst)
//
// Single-sample targets create their color attachments as Texture2d (directly
// samplable), multisampled ones as renderbuffers. Resolving is done with
// ResolveFramebuffer() via glBlitFramebuffer.
//
// Example:
//
//   Framebuffer msaa(1280, 720, {.samples = SampleCount::Four, .isDepth = true});
//   Framebuffer resolved(1280, 720);          // one sample, Texture2d attachment
//   msaa.bind(); /* ... draw ... */
//   ResolveFramebuffer(msaa, resolved);
//   resolved.getColorTexture(0).use(0);
// ─────────────────────────────────────────────────────────────────────────────

#include <SGL/Types.hpp>

#include <SGL/Color.hpp>
#include <SGL/Geometry.hpp>
#include <SGL/Image.hpp>
#include <SGL/Texture.hpp>

#include <array>
#include <stdexcept>
#include <string>
#include <vector>

namespace SGL {
using namespace gl;

// ─── Errors ────────────────────────────────────────────────────────────────

class FramebufferError : public std::runtime_error {
public:
    explicit FramebufferError(const std::string& message) : std::runtime_error(message) {}
};

// ─── Sample count ────────────────────────────────────────────────────────────

enum class SampleCount : u32 {
    One = 1,       // no MSAA
    Two = 2,
    Four = 4,
    Eight = 8,
    Sixteen = 16
};

[[nodiscard]] SampleCount ClampSampleCount(SampleCount wanted);
[[nodiscard]] i32 ToSamples(SampleCount count) noexcept;
[[nodiscard]] const char* ToString(SampleCount count) noexcept;

// ─── Options ──────────────────────────────────────────────────────────────

struct FramebufferOptions {
    ImageFormat colorFormat{ImageFormat::Rgba};
    SampleCount samples{SampleCount::One};
    bool isDepth{true};
    // Stencil is only available together with depth (GL_DEPTH24_STENCIL8).
    bool isStencil{false};
    bool isSrgb{false};
    // HDR target: color attachment as RGBA16F instead of RGBA8. Values above 1.0 are
    // preserved (post-processing/bloom). readPixels() is then not useful.
    bool isHdr{false};
    // Number of color attachments (MRT), 1..kMaxColorAttachments
    i32 colorAttachments{1};
};

inline constexpr i32 kMaxColorAttachments = 8;

// ─── Framebuffer ───────────────────────────────────────────────────────────

class Framebuffer {
public:
    Framebuffer() = default;
    Framebuffer(i32 width, i32 height, const FramebufferOptions& options = {});
    ~Framebuffer();

    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;
    Framebuffer(Framebuffer&& other) noexcept;
    Framebuffer& operator=(Framebuffer&& other) noexcept;

    // ── State ─────────────────────────────────────────────────────────────
    [[nodiscard]] bool isValid() const noexcept { return m_id != 0; }
    [[nodiscard]] GLuint getId() const noexcept { return m_id; }
    [[nodiscard]] i32 getWidth() const noexcept { return m_width; }
    [[nodiscard]] i32 getHeight() const noexcept { return m_height; }
    [[nodiscard]] const FramebufferOptions& getOptions() const noexcept { return m_options; }
    [[nodiscard]] SampleCount getSamples() const noexcept { return m_options.samples; }
    [[nodiscard]] bool isMultisampled() const noexcept { return m_options.samples != SampleCount::One; }
    [[nodiscard]] bool hasDepth() const noexcept { return m_options.isDepth; }
    [[nodiscard]] bool hasStencil() const noexcept { return m_options.isStencil; }
    [[nodiscard]] i32 getColorAttachmentCount() const noexcept { return m_options.colorAttachments; }
    [[nodiscard]] i32 getSampleCount() const noexcept { return ToSamples(m_options.samples); }
    [[nodiscard]] bool isComplete() const;

    // ── Attachments ─────────────────────────────────────────────────────────────
    // Only for a single sample: the color attachment as a texture (samplable).
    // With MSAA the call throws; there are renderbuffers instead.
    [[nodiscard]] Texture2d& getColorTexture(i32 index = 0);
    [[nodiscard]] const Texture2d& getColorTexture(i32 index = 0) const;
    // Renderbuffer name of the color attachment (only set with MSAA, otherwise 0).
    [[nodiscard]] GLuint getColorRenderbuffer(i32 index = 0) const;
    // Renderbuffer name of the depth/stencil attachment (0 if not present).
    [[nodiscard]] GLuint getDepthRenderbuffer() const noexcept { return m_depthBuffer; }

    // ── Binding and drawing ─────────────────────────────────────────────────
    void bind() const;
    static void BindDefault();
    static void Unbind() { BindDefault(); }
    // Sets glViewport to the target size.
    void setViewport() const;
    // Clears color(s), depth and stencil (depending on attachments).
    void clear(const Color& color = Color(0, 0, 0, 255), f32 depth = 1.0f, i32 stencil = 0) const;
    // Enables the color attachments as draw targets (glDrawBuffers).
    void setDrawBuffers() const;

    // ── Size ───────────────────────────────────────────────────────────────
    // Recreates the attachments; the framebuffer keeps the same name.
    void resize(i32 width, i32 height);

    // ── Reading back ────────────────────────────────────────────────────────────
    // Only useful for a single sample; resolve MSAA first.
    [[nodiscard]] Image readPixels(i32 attachment = 0) const;
    [[nodiscard]] bool readPixel(i32 x, i32 y, u8* rgba) const;

    // ── Comparison (tests, checks) ────────────────────────────────────────
    [[nodiscard]] std::string describe() const;

private:
    void allocate();
    void release() noexcept;

    GLuint m_id{0};
    GLuint m_depthBuffer{0};
    i32 m_width{0};
    i32 m_height{0};
    FramebufferOptions m_options{};
    // For a single sample: textures; for MSAA: renderbuffer names.
    std::array<Texture2d, kMaxColorAttachments> m_colorTextures{};
    std::array<GLuint, kMaxColorAttachments> m_colorBuffers{};
};

// ─── Free functions ──────────────────────────────────────────────────────

// Copies color (and optionally depth/stencil) from src to dst.
// With multiple attachments, all present ones are copied.
// filter: GL_NEAREST or GL_LINEAR; for depth/stencil only GL_NEAREST.
void BlitFramebuffer(const Framebuffer& src, const Framebuffer& dst, bool isColor = true,
                     bool isDepth = false, GLenum filter = GL_NEAREST);
void BlitFramebuffer(const Framebuffer& src, const Rectangle& srcRect, const Framebuffer& dst,
                     const Rectangle& dstRect, bool isColor = true, bool isDepth = false,
                     GLenum filter = GL_NEAREST);

// Resolves a multisampled target into a single-sample one
// (color, and depth if both sides have depth).
void ResolveFramebuffer(const Framebuffer& src, const Framebuffer& dst);

// Checks whether src and dst are compatible for a blit, without throwing.
[[nodiscard]] bool CanBlitFramebuffer(const Framebuffer& src, const Framebuffer& dst);

}  // namespace SGL
