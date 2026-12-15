#include <SGL/Framebuffer.hpp>

#include <SGL/GlFunctions.hpp>
#include <SGL/GlCompatibility.hpp>
#include <SGL/Gl.hpp>
#include <SGL/Texture.hpp>
#include <SGL/Geometry.hpp>
#include <SGL/Log.hpp>

#include <algorithm>
#include <cstring>

namespace SGL {
using namespace gl;

namespace {

GLenum ColorFormat(const ImageFormat format, const bool isSrgb, const bool isHdr) {
    if (isHdr) {
        return GL_RGBA16F;
    }
    switch (format) {
        case ImageFormat::Gray:
            return GL_R8;  // there is no sRGB format in GL for one channel
        case ImageFormat::GrayAlpha:
            return isSrgb ? GL_SRGB8_ALPHA8 : GL_RG8;
        case ImageFormat::Rgb:
            return isSrgb ? GL_SRGB8 : GL_RGB8;
        case ImageFormat::Rgba:
            return isSrgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    }
    return GL_RGBA8;
}

GLenum ColorPixelFormat(const ImageFormat format) {
    switch (format) {
        case ImageFormat::Gray:
            return GL_RED;
        case ImageFormat::GrayAlpha:
            return GL_RG;
        case ImageFormat::Rgb:
            return GL_RGB;
        case ImageFormat::Rgba:
            return GL_RGBA;
    }
    return GL_RGBA;
}

// Number of bytes per pixel in the readback path
i32 ColorChannels(const ImageFormat format) {
    return ChannelCount(format);
}

}  // namespace

SampleCount ClampSampleCount(const SampleCount wanted) {
    auto maxSamples = 1;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    switch (const i32 clamped = std::min(ToSamples(wanted), static_cast<i32>(maxSamples))) {
        case 16:
        case 15:
            return clamped >= 16 ? SampleCount::Sixteen : SampleCount::Eight;
        case 8:
        case 7:
        case 6:
        case 5:
            return SampleCount::Eight;
        case 4:
        case 3:
            return SampleCount::Four;
        case 2:
            return SampleCount::Two;
        default:
            return SampleCount::One;
    }
}

i32 ToSamples(const SampleCount count) noexcept {
    return static_cast<i32>(count);
}

const char* ToString(SampleCount count) noexcept {
    switch (count) {
        case SampleCount::One:
            return "1x";
        case SampleCount::Two:
            return "2x";
        case SampleCount::Four:
            return "4x";
        case SampleCount::Eight:
            return "8x";
        case SampleCount::Sixteen:
            return "16x";
    }
    return "?";
}

// ─── Framebuffer ───────────────────────────────────────────────────────────

Framebuffer::Framebuffer(i32 width, i32 height, const FramebufferOptions& options)
    : m_width(width), m_height(height), m_options(options) {
    if (width <= 0 || height <= 0) {
        throw FramebufferError("Framebuffer: Maße müssen positiv sein (" + std::to_string(width) +
                               "x" + std::to_string(height) + ")");
    }
    if (m_options.colorAttachments < 1 || m_options.colorAttachments > kMaxColorAttachments) {
        throw FramebufferError("Framebuffer: Anzahl der Farbanhänge liegt außerhalb 1.." +
                               std::to_string(kMaxColorAttachments));
    }
    if (m_options.isStencil && !m_options.isDepth) {
        m_options.isDepth = true;  // stencil is only available together with depth
    }
    m_options.samples = ClampSampleCount(m_options.samples);
    allocate();
    SLOGD("Framebuffer {}x{} {} {}, {} color attachments{}", width, height,
          ToString(m_options.samples), isMultisampled() ? "MSAA" : "single sample",
          m_options.colorAttachments,
          hasDepth() ? (hasStencil() ? ", depth+stencil" : ", depth") : "");
}

Framebuffer::~Framebuffer() {
    release();
}

Framebuffer::Framebuffer(Framebuffer&& other) noexcept {
    *this = std::move(other);
}

Framebuffer& Framebuffer::operator=(Framebuffer&& other) noexcept {
    if (this == &other) {
        return *this;
    }
    release();
    m_id = other.m_id;
    m_depthBuffer = other.m_depthBuffer;
    m_width = other.m_width;
    m_height = other.m_height;
    m_options = other.m_options;
    m_colorTextures = std::move(other.m_colorTextures);
    m_colorBuffers = other.m_colorBuffers;

    other.m_id = 0;
    other.m_depthBuffer = 0;
    other.m_width = 0;
    other.m_height = 0;
    other.m_colorBuffers.fill(0);
    return *this;
}

void Framebuffer::allocate() {
    if (m_id == 0) {
        glCreateFramebuffers(1, &m_id);
        if (m_id == 0) {
            throw FramebufferError("Framebuffer: glCreateFramebuffers ist fehlgeschlagen");
        }
    }

    std::vector<GLenum> drawBuffers;
    drawBuffers.reserve(static_cast<std::size_t>(m_options.colorAttachments));
    const GLenum internalFormat = ColorFormat(m_options.colorFormat, m_options.isSrgb, m_options.isHdr);

    for (i32 index = 0; index < m_options.colorAttachments; ++index) {
        if (isMultisampled()) {
            GLuint buffer = 0;
            glCreateRenderbuffers(1, &buffer);
            glNamedRenderbufferStorageMultisample(buffer, getSampleCount(), internalFormat, m_width,
                                                  m_height);
            m_colorBuffers[static_cast<std::size_t>(index)] = buffer;
            glNamedFramebufferRenderbuffer(
                m_id, static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + index), GL_RENDERBUFFER, buffer);
        } else {
            TextureOptions textureOptions;
            textureOptions.mipmaps = MipmapMode::None;
            textureOptions.isSrgb = m_options.isSrgb;
            textureOptions.isHdr = m_options.isHdr;
            textureOptions.minFilter = TextureFilter::Linear;
            textureOptions.magFilter = TextureFilter::Linear;
            textureOptions.wrapS = TextureWrap::ClampToEdge;
            textureOptions.wrapT = TextureWrap::ClampToEdge;
            Texture2d texture =
                Texture2d::CreateStorage(m_width, m_height, m_options.colorFormat, textureOptions);
            glNamedFramebufferTexture(m_id, static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + index),
                                      texture.getId(), 0);
            m_colorTextures[static_cast<std::size_t>(index)] = std::move(texture);
        }
        drawBuffers.push_back(static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + index));
    }

    if (hasDepth()) {
        glCreateRenderbuffers(1, &m_depthBuffer);
        const GLenum depthFormat = hasStencil() ? GL_DEPTH24_STENCIL8 : GL_DEPTH_COMPONENT24;
        if (isMultisampled()) {
            glNamedRenderbufferStorageMultisample(m_depthBuffer, getSampleCount(), depthFormat, m_width,
                                                  m_height);
        } else {
            glNamedRenderbufferStorage(m_depthBuffer, depthFormat, m_width, m_height);
        }
        glNamedFramebufferRenderbuffer(
            m_id, hasStencil() ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT,
            GL_RENDERBUFFER, m_depthBuffer);
    }

    glNamedFramebufferDrawBuffers(m_id, static_cast<GLsizei>(drawBuffers.size()),
                                  drawBuffers.data());
    glNamedFramebufferReadBuffer(m_id, GL_COLOR_ATTACHMENT0);

    if (!isComplete()) {
        const GLenum status = glCheckNamedFramebufferStatus(m_id, GL_FRAMEBUFFER);
        release();
        throw FramebufferError("Framebuffer ist nicht vollständig (Status 0x" +
                               std::to_string(status) + ")");
    }
}

void Framebuffer::release() noexcept {
    for (auto& texture : m_colorTextures) {
        texture = Texture2d{};
    }
    if (glDeleteRenderbuffers != nullptr) {
        for (auto& buffer : m_colorBuffers) {
            if (buffer != 0) {
                glDeleteRenderbuffers(1, &buffer);
                buffer = 0;
            }
        }
        if (m_depthBuffer != 0) {
            glDeleteRenderbuffers(1, &m_depthBuffer);
            m_depthBuffer = 0;
        }
    }
    if (m_id != 0) {
        if (glDeleteFramebuffers != nullptr) {
            glDeleteFramebuffers(1, &m_id);
        }
        m_id = 0;
    }
}

bool Framebuffer::isComplete() const {
    if (m_id == 0) {
        return false;
    }
    return glCheckNamedFramebufferStatus(m_id, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

Texture2d& Framebuffer::getColorTexture(const i32 index) {
    if (isMultisampled()) {
        throw FramebufferError(
            "Framebuffer: ein mehrfach abgetastetes Ziel hat Texturanhänge erst nach "
            "ResolveFramebuffer()");
    }
    if (index < 0 || index >= m_options.colorAttachments) {
        throw FramebufferError("Framebuffer: Farbanhang " + std::to_string(index) +
                               " liegt außerhalb 0.." +
                               std::to_string(m_options.colorAttachments - 1));
    }
    return m_colorTextures[static_cast<std::size_t>(index)];
}

const Texture2d& Framebuffer::getColorTexture(const i32 index) const {
    return const_cast<Framebuffer*>(this)->getColorTexture(index);
}

GLuint Framebuffer::getColorRenderbuffer(const i32 index) const {
    if (index < 0 || index >= m_options.colorAttachments) {
        throw FramebufferError("Framebuffer: Farbanhang " + std::to_string(index) +
                               " liegt außerhalb 0.." +
                               std::to_string(m_options.colorAttachments - 1));
    }
    return m_colorBuffers[static_cast<std::size_t>(index)];
}

void Framebuffer::bind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, m_id);
}

void Framebuffer::BindDefault() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Framebuffer::setViewport() const {
    glViewport(0, 0, m_width, m_height);
}

void Framebuffer::setDrawBuffers() const {
    std::vector<GLenum> buffers;
    buffers.reserve(static_cast<std::size_t>(m_options.colorAttachments));
    for (i32 index = 0; index < m_options.colorAttachments; ++index) {
        buffers.push_back(static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + index));
    }
    glNamedFramebufferDrawBuffers(m_id, static_cast<GLsizei>(buffers.size()), buffers.data());
}

void Framebuffer::clear(const Color& color, const f32 depth, const i32 stencil) const {
    if (m_id == 0) {
        return;
    }
    // DSA: named clear without binding the target. The scissor test applies
    // here too, so disable it briefly.
    const bool isScissor = glIsEnabled(GL_SCISSOR_TEST) != GL_FALSE;
    if (isScissor) {
        glDisable(GL_SCISSOR_TEST);
    }
    const GLfloat rgb[4] = {static_cast<GLfloat>(color.r) / 255.0f,
                            static_cast<GLfloat>(color.g) / 255.0f,
                            static_cast<GLfloat>(color.b) / 255.0f,
                            static_cast<GLfloat>(color.a) / 255.0f};
    for (i32 index = 0; index < m_options.colorAttachments; ++index) {
        glClearNamedFramebufferfv(m_id, GL_COLOR, index, rgb);
    }
    if (hasDepth()) {
        glClearNamedFramebufferfi(m_id, GL_DEPTH_STENCIL, 0, static_cast<GLfloat>(depth), stencil);
    }
    if (isScissor) {
        glEnable(GL_SCISSOR_TEST);
    }
}

void Framebuffer::resize(i32 width, i32 height) {
    if (width <= 0 || height <= 0) {
        throw FramebufferError("Framebuffer: Maße müssen positiv sein (" + std::to_string(width) +
                               "x" + std::to_string(height) + ")");
    }
    if (width == m_width && height == m_height) {
        return;
    }
    // Recreate the attachments; the framebuffer name is kept so that
    // already registered binding points remain valid.
    for (auto& texture : m_colorTextures) {
        texture = Texture2d{};
    }
    for (auto& buffer : m_colorBuffers) {
        if (buffer != 0) {
            glDeleteRenderbuffers(1, &buffer);
            buffer = 0;
        }
    }
    if (m_depthBuffer != 0) {
        glDeleteRenderbuffers(1, &m_depthBuffer);
        m_depthBuffer = 0;
    }
    m_width = width;
    m_height = height;
    allocate();
}

Image Framebuffer::readPixels(const i32 attachment) const {
    const Texture2d& texture = getColorTexture(attachment);
    return texture.readBack();
}

bool Framebuffer::readPixel(const i32 x, const i32 y, u8* rgba) const {
    if (rgba == nullptr || m_id == 0) {
        return false;
    }
    if (isMultisampled()) {
        return false;  // MSAA must be resolved first
    }
    if (x < 0 || y < 0 || x >= m_width || y >= m_height) {
        return false;
    }
    const i32 channels = ColorChannels(m_options.colorFormat);
    u8 pixel[16] = {};
    // DSA: read directly from the texture attachment without binding a read framebuffer.
    const GLuint texture = m_colorTextures[0].getId();
    if (glGetTextureSubImage == nullptr) {
        return false;
    }
    if (texture != 0) {
        glGetTextureSubImage(texture, 0, x, y, 0, 1, 1, 1, ColorPixelFormat(m_options.colorFormat),
                             GL_UNSIGNED_BYTE, sizeof(pixel), pixel);
    } else {
        return false;  // MSAA target: resolve first
    }
    std::memcpy(rgba, pixel, static_cast<std::size_t>(std::min(channels, 4)) * sizeof(u8));
    return true;
}

std::string Framebuffer::describe() const {
    std::string text = "Framebuffer " + std::to_string(m_width) + "x" + std::to_string(m_height) +
                       " " + ToString(m_options.samples);
    text += isMultisampled() ? " (MSAA)" : " (single sample)";
    text += hasDepth() ? (hasStencil() ? ", depth+stencil" : ", depth") : ", no depth";
    text += ", " + std::to_string(m_options.colorAttachments) + " color attachment(s)";
    text += isComplete() ? ", complete" : ", INCOMPLETE";
    return text;
}

// ─── Blit and resolve ──────────────────────────────────────────────────────

bool CanBlitFramebuffer(const Framebuffer& src, const Framebuffer& dst) {
    if (!src.isValid() || !dst.isValid()) {
        return false;
    }
    if (src.getOptions().colorFormat != dst.getOptions().colorFormat) {
        return false;
    }
    if (src.getColorAttachmentCount() > dst.getColorAttachmentCount()) {
        return false;
    }
    // Depth/stencil are only needed if they are actually copied – this is checked
    // by BlitFramebuffer() at call time.
    return true;
}

namespace {

void DoBlit(const Framebuffer& src, const Rectangle& srcRect, const Framebuffer& dst,
            const Rectangle& dstRect, const bool isColor, const bool isDepth, GLenum filter) {
    if (!CanBlitFramebuffer(src, dst)) {
        throw FramebufferError("BlitFramebuffer: Quelle und Ziel passen nicht zusammen (" +
                               src.describe() + " -> " + dst.describe() + ")");
    }
    GLbitfield mask = 0;
    if (isColor) {
        mask |= GL_COLOR_BUFFER_BIT;
    }
    if (isDepth) {
        if (!src.hasDepth() || !dst.hasDepth()) {
            throw FramebufferError("BlitFramebuffer: Tiefe verlangt, aber eine Seite hat keine");
        }
        mask |= GL_DEPTH_BUFFER_BIT;
        if (src.hasStencil() && dst.hasStencil()) {
            mask |= GL_STENCIL_BUFFER_BIT;
        }
        filter = GL_NEAREST;  // depth/stencil without filtering only
    }
    if (mask == 0) {
        return;
    }
    // Multisample resolve: source multisampled, target single-sample -> allowed; not vice versa.
    if (!src.isMultisampled() && dst.isMultisampled() && mask != GL_COLOR_BUFFER_BIT) {
        throw FramebufferError("BlitFramebuffer: Tiefe kann nicht in ein MSAA-Ziel kopiert werden");
    }

    // DSA: named blit without binding. The read buffer stays at
    // GL_COLOR_ATTACHMENT0 (as allocate() sets it); for the target, only
    // attachment 0 is registered as the draw target for the duration of the blit,
    // so that an MRT target is not written to all attachments.
    if ((mask & GL_COLOR_BUFFER_BIT) != 0) {
        constexpr GLenum onlyFirst = GL_COLOR_ATTACHMENT0;
        glNamedFramebufferDrawBuffers(dst.getId(), 1, &onlyFirst);
    }

    glBlitNamedFramebuffer(src.getId(), dst.getId(), static_cast<GLint>(srcRect.x),
                           static_cast<GLint>(srcRect.y),
                           static_cast<GLint>(srcRect.x + srcRect.width),
                           static_cast<GLint>(srcRect.y + srcRect.height),
                           static_cast<GLint>(dstRect.x), static_cast<GLint>(dstRect.y),
                           static_cast<GLint>(dstRect.x + dstRect.width),
                           static_cast<GLint>(dstRect.y + dstRect.height), mask, filter);

    if ((mask & GL_COLOR_BUFFER_BIT) != 0) {
        dst.setDrawBuffers();  // all attachments as draw targets again
    }
}

}  // namespace

void BlitFramebuffer(const Framebuffer& src, const Framebuffer& dst, const bool isColor, const bool isDepth, const GLenum filter) {
    const Rectangle srcRect{0.0f, 0.0f, static_cast<f32>(src.getWidth()), static_cast<f32>(src.getHeight())};
    const Rectangle dstRect{0.0f, 0.0f, static_cast<f32>(dst.getWidth()), static_cast<f32>(dst.getHeight())};
    DoBlit(src, srcRect, dst, dstRect, isColor, isDepth, filter);
}

void BlitFramebuffer(const Framebuffer& src, const Rectangle& srcRect, const Framebuffer& dst,
                     const Rectangle& dstRect, const bool isColor, const bool isDepth, const GLenum filter) {
    DoBlit(src, srcRect, dst, dstRect, isColor, isDepth, filter);
}

void ResolveFramebuffer(const Framebuffer& src, const Framebuffer& dst) {
    if (!src.isMultisampled()) {
        throw FramebufferError("ResolveFramebuffer: Quelle ist nicht mehrfach abgetastet (" +
                               src.describe() + ")");
    }
    if (dst.isMultisampled()) {
        throw FramebufferError("ResolveFramebuffer: Ziel darf nicht mehrfach abgetastet sein (" +
                               dst.describe() + ")");
    }
    if (src.getWidth() != dst.getWidth() || src.getHeight() != dst.getHeight()) {
        throw FramebufferError("ResolveFramebuffer: Größen unterscheiden sich (" +
                               std::to_string(src.getWidth()) + "x" + std::to_string(src.getHeight()) +
                               " -> " + std::to_string(dst.getWidth()) + "x" +
                               std::to_string(dst.getHeight()) + ")");
    }
    DoBlit(src,
           Rectangle{0.0f, 0.0f, static_cast<f32>(src.getWidth()), static_cast<f32>(src.getHeight())}, dst,
           Rectangle{0.0f, 0.0f, static_cast<f32>(dst.getWidth()), static_cast<f32>(dst.getHeight())},
           true, src.hasDepth() && dst.hasDepth(), GL_NEAREST);
    SLOGD("MSAA resolved: {} -> 1x ({}x{})", ToString(src.getSamples()), src.getWidth(),
          src.getHeight());
}

}  // namespace SGL
