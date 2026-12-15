#pragma once

// ─────────────────────────────────────────────────────────────────────────────
// GL programs with stages, includes and a uniform cache. Public interface of this header:
//
//   ToString, FileExtension, StageFromName, StageFromExtension, ShaderError
//   ResolvedSource, SplitStages, ResolveSource, ResolveFile, Shader
//   FromFile, FromFiles, FromSource, FromSources, reload
//   Unbind, ScopedBind, setUniform, IndexedName, setTexture
//   setUniformBlockBinding, setStorageBlockBinding, getUniformLocation, hasUniform, getUniformType
//   ensureCurrentProgram, build, release, queryActiveUniforms, resetCache
//
// Example:
//
//   Shader shader = Shader::FromFile("assets/shaders/mesh.vert");
//   shader.use();
//   shader.setUniform("uMvp", mvp);
//   shader.setTexture("uAlbedo", texture.getId(), 0);
// ─────────────────────────────────────────────────────────────────────────────

// ─────────────────────────────────────────────────────────────────────────────
// sgl · Shader
//
// Management of OpenGL programs.
//
//   * all stages: vertex, tessellation control/evaluation, geometry, fragment,
//     compute
//   * source text from a file, from a string, or from multiple stages in ONE file
//     (sections via "#pragma stage <name>"); text before the first marker is
//     a shared preamble and is included in every stage
//   * a fragment-only file automatically gets a fullscreen triangle
//     vertex shader (post-processing without a second file)
//   * "#include" with base directory, search paths, recursion depth and
//     include-once behavior (like "#pragma once")
//   * line mapping: driver messages are traced back to file:line of the original
//     sources (including included files)
//   * uniform locations are cached, including array element names ("u[3]")
//   * setUniform is overloaded for scalars, vectors, matrices, arrays and textures
//     errors are thrown as ShaderError. Setters bind the
//     program themselves when needed (use()/ScopedBind remains the clean way).
//   * RAII: program is deleted in the destructor, copying is forbidden, moving
//     allowed; reload() swaps the program after changes on disk,
//     without losing the old one on an error
//
// Project conventions: camelCase, bool getters with "is", members "m_".
//
// Example:
//
//   SGL::ShaderSourceOptions options;
//   options.includePaths = {"assets/shaders"};
//   options.defines = {{"MAX_LICHTER", "8"}};
//
//   SGL::Shader shader = SGL::Shader::FromFile("assets/shaders/lit.glsl", options);
//   SGL::Shader::ScopedBind bound(shader);          // binds and restores afterwards
//   shader.setUniform("uModel", modelMatrix);          // mat4
//   shader.setUniform("uLightCount", 4);               // int
//   shader.setTexture("uAlbedo", texture, 0);          // unit 0
//   shader.setUniform("uWeights", 2, 0.5f);             // "uWeights[2]"
//   if (!shader.reload()) { /* old version keeps running */ }
//
// Multiple stages in one file:
//
//   #pragma stage vertex
//   ...
//   #pragma stage fragment
//   ...
// ─────────────────────────────────────────────────────────────────────────────

#include <SGL/Types.hpp>
#include <SGL/GlFunctions.hpp>
#include <SGL/GlCompatibility.hpp>
#include <SGL/Gl.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace SGL {
using namespace gl;

// ─── Shader stages ───────────────────────────────────────────────────────────

enum class ShaderStage : u32 {
    Vertex = GL_VERTEX_SHADER,
    TessControl = GL_TESS_CONTROL_SHADER,
    TessEvaluation = GL_TESS_EVALUATION_SHADER,
    Geometry = GL_GEOMETRY_SHADER,
    Fragment = GL_FRAGMENT_SHADER,
    Compute = GL_COMPUTE_SHADER,
};

// "vertex", "fragment", "geometry", "tesscontrol", "tessevaluation", "compute"
std::string_view ToString(ShaderStage stage);
// File extension without dot: "vert", "frag", "geom", "tesc", "tese", "comp"
std::string_view FileExtension(ShaderStage stage);
// Accepts "vertex"/"vert"/"glsl_vertex" etc. (case-insensitive).
std::optional<ShaderStage> StageFromName(std::string_view name);
// Accepts "vert", ".vert", "foo.vert".
std::optional<ShaderStage> StageFromExtension(std::string_view extension);

// ─── Errors ──────────────────────────────────────────────────────────────────

// Thrown on include, compile and link errors. The message contains
// the stage, file, line and the driver log.
class ShaderError : public std::runtime_error {
public:
    explicit ShaderError(const std::string& message) : std::runtime_error(message) {}
};

// ─── Source options ──────────────────────────────────────────────────────

struct ShaderSourceOptions {
    // Search paths for #include <...> and as a fallback for #include "..."
    std::vector<std::filesystem::path> includePaths{};
    // Additional preprocessor definitions, inserted after #version
    std::vector<std::pair<std::string, std::string>> defines{};
    // Prepended when the source does not start with a #version line.
    // std::nullopt = do not inject anything.
    std::optional<i32> version{460};
    std::string versionProfile{"core"};
    // Protection against include recursion
    std::size_t maxIncludeDepth{32};
    // Hard-wire attributes before linking (name -> location)
    std::unordered_map<std::string, i32> attributeBindings{};
};

// ─── Resolved source ───────────────────────────────────────────────────

// Finished GLSL text of a stage plus mapping "generated line -> file:line".
class ResolvedSource {
public:
    ResolvedSource() = default;
    ResolvedSource(std::string text, std::vector<std::pair<std::string, i32>> lineMap);

    [[nodiscard]] const std::string& getText() const noexcept { return m_text; }
    // Returns "assets/lit.glsl:12"; for generated lines, the stage name.
    [[nodiscard]] std::string originOf(std::size_t generatedLine) const;

private:
    std::string m_text;
    std::vector<std::pair<std::string, i32>> m_lineMap;
};

// A stage as it goes into a program. source contains the raw text
// (file contents for files), baseDir the base for relative includes.
struct StageSource {
    ShaderStage stage{ShaderStage::Vertex};
    std::string source{};
    std::filesystem::path baseDir{};
    std::string debugName{};                      // e.g. "assets/lit.glsl (fragment)"
    std::optional<std::filesystem::path> file{};  // set when loaded from a file
};

// ─── Free functions ────────────────────────────────────────────────────────

// Splits a source text into stages. Sections begin with
//   #pragma stage vertex      (alternative: #pragma shader vertex)
// Text before the first section belongs to defaultStage; if no stage
// is specified, it is derived from the file extension of fileHint.
// Stages occurring multiple times are an error.
std::vector<StageSource> SplitStages(std::string_view source,
                                    const std::filesystem::path& baseDir,
                                    std::string_view debugName,
                                    std::optional<ShaderStage> defaultStage = std::nullopt,
                                    const std::filesystem::path& fileHint = {});

// Resolves includes, injects #version/#define and builds the line map.
// baseDir is the base for #include "..."; debugName appears in messages.
[[nodiscard]] ResolvedSource ResolveSource(std::string_view source,
                             const std::filesystem::path& baseDir,
                             const ShaderSourceOptions& options,
                             std::string_view debugName);

// Reads the file and calls ResolveSource with its directory as baseDir.
[[nodiscard]] ResolvedSource ResolveFile(const std::filesystem::path& filePath,
                           const ShaderSourceOptions& options);

// ─── Uniform description ────────────────────────────────────────────────────

struct UniformInfo {
    std::string name{};      // for arrays the driver name, e.g. "uLights[0]"
    GLenum type{0};          // GL_FLOAT_VEC3 etc.
    GLint size{0};           // number of array elements (1 = not an array)
    GLint location{-1};
    bool isArray{false};
};

// ─── Shader ──────────────────────────────────────────────────────────────────

class Shader {
public:
    Shader() = default;  // empty program, isValid() == false
    ~Shader();

    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    // ── Creation ─────────────────────────────────────────────────────────────
    // One file; if it contains multiple stage sections, all are used,
    // otherwise the extension decides (.vert/.frag/.geom/.tesc/.tese/.comp).
    [[nodiscard]] static Shader FromFile(const std::filesystem::path& file,
                           ShaderSourceOptions options = {});
    // Multiple files; each provides its stage via extension or sections.
    [[nodiscard]] static Shader FromFiles(std::initializer_list<std::filesystem::path> files,
                            ShaderSourceOptions options = {});
    // Source text as a string, multiple stages via "#pragma stage ..." possible.
    [[nodiscard]] static Shader FromSource(std::string_view source,
                             ShaderSourceOptions options = {});
    // Source text as a string for exactly one stage.
    [[nodiscard]] static Shader FromSource(ShaderStage stage,
                             std::string_view source,
                             ShaderSourceOptions options = {});
    // Fully prepared stages (multi-stage files, custom loaders).
    [[nodiscard]] static Shader FromSources(std::vector<StageSource> stages,
                              ShaderSourceOptions options = {});

    // expected variants (convention 0.2). The From* methods remain as
    // exception wrappers.
    [[nodiscard]] static std::expected<Shader, ShaderError>
    TryFromFile(const std::filesystem::path& file, ShaderSourceOptions options = {});
    [[nodiscard]] static std::expected<Shader, ShaderError>
    TryFromFiles(std::initializer_list<std::filesystem::path> files,
                 ShaderSourceOptions options = {});
    [[nodiscard]] static std::expected<Shader, ShaderError>
    TryFromSource(std::string_view source, ShaderSourceOptions options = {});
    [[nodiscard]] static std::expected<Shader, ShaderError>
    TryFromSource(ShaderStage stage, std::string_view source,
                  ShaderSourceOptions options = {});
    [[nodiscard]] static std::expected<Shader, ShaderError>
    TryFromSources(std::vector<StageSource> stages, ShaderSourceOptions options = {});

    // Re-reads all stages (hot reload). If rebuilding fails,
    // the previous program remains unchanged and getLastError() describes the
    // error. Returns true on success.
    [[nodiscard]] bool reload();

    // ── State ──────────────────────────────────────────────────────────────
    [[nodiscard]] bool isValid() const noexcept { return m_program != 0 && m_isLinked; }
    [[nodiscard]] bool isLinked() const noexcept { return m_isLinked; }
    [[nodiscard]] GLuint getId() const noexcept { return m_program; }
    [[nodiscard]] const std::string& getLabel() const noexcept { return m_label; }
    [[nodiscard]] const std::string& getLastError() const noexcept { return m_lastError; }
    [[nodiscard]] const std::vector<UniformInfo>& getActiveUniforms() const noexcept { return m_uniforms; }

    void use() const;          // glUseProgram
    static void Unbind();      // glUseProgram(0)

    // Binds the program for the lifetime of the object and afterwards restores the
    // previously active program (RAII).
    class ScopedBind {
    public:
        explicit ScopedBind(const Shader& shader);
        ~ScopedBind();
        ScopedBind(const ScopedBind&) = delete;
        ScopedBind& operator=(const ScopedBind&) = delete;

    private:
        GLint m_previousProgram{0};
    };

    // ── Uniforms: scalars ────────────────────────────────────────────────────
    void setUniform(std::string_view name, bool value) const;
    void setUniform(std::string_view name, i32 value) const;
    void setUniform(std::string_view name, u32 value) const;
    void setUniform(std::string_view name, f32 value) const;
    void setUniform(std::string_view name, f64 value) const;

    // ── Uniforms: vectors ───────────────────────────────────────────────────
    void setUniform(std::string_view name, const vec2& value) const;
    void setUniform(std::string_view name, const vec3& value) const;
    void setUniform(std::string_view name, const vec4& value) const;
    void setUniform(std::string_view name, const ivec2& value) const;
    void setUniform(std::string_view name, const ivec3& value) const;
    void setUniform(std::string_view name, const ivec4& value) const;
    void setUniform(std::string_view name, const uvec2& value) const;
    void setUniform(std::string_view name, const uvec3& value) const;
    void setUniform(std::string_view name, const uvec4& value) const;
    void setUniform(std::string_view name, const glm::bvec2& value) const;
    void setUniform(std::string_view name, const glm::bvec3& value) const;
    void setUniform(std::string_view name, const glm::bvec4& value) const;
    void setUniform(std::string_view name, const dvec2& value) const;
    void setUniform(std::string_view name, const dvec3& value) const;
    void setUniform(std::string_view name, const dvec4& value) const;

    // ── Uniforms: matrices (transpose only needed for dmat special cases) ───────
    void setUniform(std::string_view name, const mat2& value) const;
    void setUniform(std::string_view name, const mat3& value) const;
    void setUniform(std::string_view name, const mat4& value) const;
    void setUniform(std::string_view name, const glm::mat2x3& value) const;
    void setUniform(std::string_view name, const glm::mat2x4& value) const;
    void setUniform(std::string_view name, const glm::mat3x2& value) const;
    void setUniform(std::string_view name, const glm::mat3x4& value) const;
    void setUniform(std::string_view name, const glm::mat4x2& value) const;
    void setUniform(std::string_view name, const glm::mat4x3& value) const;
    void setUniform(std::string_view name, const glm::dmat2& value) const;
    void setUniform(std::string_view name, const glm::dmat3& value) const;
    void setUniform(std::string_view name, const glm::dmat4& value) const;
    void setUniform(std::string_view name, const glm::dmat2x3& value) const;
    void setUniform(std::string_view name, const glm::dmat2x4& value) const;
    void setUniform(std::string_view name, const glm::dmat3x2& value) const;
    void setUniform(std::string_view name, const glm::dmat3x4& value) const;
    void setUniform(std::string_view name, const glm::dmat4x2& value) const;
    void setUniform(std::string_view name, const glm::dmat4x3& value) const;

    // ── Uniforms: arrays ────────────────────────────────────────────────────
    void setUniform(std::string_view name, const f32* values, GLsizei count) const;
    void setUniform(std::string_view name, const i32* values, GLsizei count) const;
    void setUniform(std::string_view name, const u32* values, GLsizei count) const;
    void setUniform(std::string_view name, const vec2* values, GLsizei count) const;
    void setUniform(std::string_view name, const vec3* values, GLsizei count) const;
    void setUniform(std::string_view name, const vec4* values, GLsizei count) const;
    void setUniform(std::string_view name, const ivec2* values, GLsizei count) const;
    void setUniform(std::string_view name, const ivec3* values, GLsizei count) const;
    void setUniform(std::string_view name, const ivec4* values, GLsizei count) const;
    void setUniform(std::string_view name, const uvec2* values, GLsizei count) const;
    void setUniform(std::string_view name, const uvec3* values, GLsizei count) const;
    void setUniform(std::string_view name, const uvec4* values, GLsizei count) const;
    void setUniform(std::string_view name, const mat2* values, GLsizei count,
                    bool transpose = false) const;
    void setUniform(std::string_view name, const mat3* values, GLsizei count,
                    bool transpose = false) const;
    void setUniform(std::string_view name, const mat4* values, GLsizei count,
                    bool transpose = false) const;
    void setUniform(std::string_view name, const glm::dmat4* values, GLsizei count,
                    bool transpose = false) const;

    // Any matching ranges, e.g. std::span<const vec3>.
    template <class T>
    void setUniform(std::string_view name, std::span<const T> values) const {
        setUniform(name, values.data(), static_cast<GLsizei>(values.size()));
    }

    // Single array element: setUniform("uWeights", 3, 0.5f) -> "uWeights[3]"
    template <class T>
    void setUniform(std::string_view name, std::size_t index, const T& value) const {
        const std::string indexed = IndexedName(name, index);
        setUniform(indexed, value);
    }

    // ── Samplers and blocks ───────────────────────────────────────────────────
    // Binds the texture to the unit and sets the sampler uniform to unit.
    void setTexture(std::string_view name, GLuint texture, i32 unit,
                    GLenum target = GL_TEXTURE_2D) const;
    // glUniformBlockBinding / glShaderStorageBlockBinding
    [[nodiscard]] bool setUniformBlockBinding(std::string_view blockName, GLuint binding) const;
    [[nodiscard]] bool setStorageBlockBinding(std::string_view blockName, GLuint binding) const;

    // ── Queries (results are cached) ─────────────────────────────────
    // -1 if the name does not exist; also sets the cache entry.
    [[nodiscard]] GLint getUniformLocation(std::string_view name) const;
    [[nodiscard]] bool hasUniform(std::string_view name) const;
    [[nodiscard]] GLenum getUniformType(std::string_view name) const;
    // Number of cache entries (diagnostics/tests)
    [[nodiscard]] std::size_t getUniformCacheSize() const noexcept { return m_uniformCache.size(); }

private:
    static std::string IndexedName(std::string_view name, std::size_t index);

    // Binds the program if it is not currently active. Otherwise glUniform* would
    // silently affect the wrong program (GL_INVALID_OPERATION).
    void ensureCurrentProgram() const;

    // Builds program + uniform cache, throws ShaderError on errors.
    void build(std::vector<StageSource> stages);
    // Unloads the GL program without discarding the stage inputs.
    void release() noexcept;
    void queryActiveUniforms();
    void resetCache() const;

    GLuint m_program{0};
    bool m_isLinked{false};
    std::string m_label{};
    std::vector<StageSource> m_stageInputs{};
    ShaderSourceOptions m_options{};
    std::vector<UniformInfo> m_uniforms{};
    mutable std::unordered_map<std::string, GLint> m_uniformCache{};
    mutable std::unordered_map<std::string, GLenum> m_uniformTypes{};
    std::string m_lastError{};
};

}  // namespace SGL
