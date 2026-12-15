#pragma once

// ─────────────────────────────────────────────────────────────────────────────
// sgl · Noise
//
// Noise textures via compute shader (Perlin/Simplex, 1D/2D/3D).
//
//   NoiseType: Perlin, Simplex
//   NoiseConfig { type, dimension, width, height, depth, octaves, lacunarity,
//                 gain, frequency, period, isTileable, seed }
//   Noise: create, setConfig, unload, isValid, generate, setSize,
//          setSeed/seed, setOctaves/octaves, setFrequency/frequency,
//          setPeriod/period, setTileable/isTileable, setLacunarity/lacunarity,
//          setGain/gain, setType/type, setDimension/dimension,
//          textureId, width, height, depth, is3D, toImage
//
// Channels of the RGBA16F texture: R = fBm, G = second variant, B = ridged,
// A = 1. Tileability results from a periodic hash grid.
//
// Example:
//
//   SGL::NoiseConfig config;
//   config.dimension = 2;
//   config.isTileable = true;
//   SGL::Noise noise;
//   noise.create(config);
//   SGL::Image image = noise.toImage();
// ─────────────────────────────────────────────────────────────────────────────

#include <SGL/Types.hpp>

#include <SGL/GlFunctions.hpp>
#include <SGL/GlCompatibility.hpp>
#include <SGL/Image.hpp>
#include <SGL/Shader.hpp>

namespace SGL {

enum class NoiseType { Perlin = 0, Simplex = 1 };

struct NoiseConfig {
    NoiseType type{NoiseType::Perlin};
    i32 dimension{2};  // 1, 2 or 3
    i32 width{256};
    i32 height{256};
    i32 depth{16};

    i32 octaves{4};
    f32 lacunarity{2.0f};
    f32 gain{0.5f};

    f32 frequency{4.0f};
    i32 period{8};
    bool isTileable{false};

    u32 seed{1337};
};

class Noise {
public:
    Noise() = default;
    ~Noise();

    Noise(const Noise&) = delete;
    Noise& operator=(const Noise&) = delete;
    Noise(Noise&&) noexcept = default;
    Noise& operator=(Noise&&) noexcept = default;

    bool create();
    bool create(const NoiseConfig& config);
    // Same as create(); pairs with getConfig().
    bool setConfig(const NoiseConfig& config) { return create(config); }

    void unload();
    [[nodiscard]] bool isValid() const noexcept { return m_texture != 0 && m_program.isValid(); }

    bool generate();
    // New texture size; pairs with getWidth(), getHeight() and getDepth().
    bool setSize(const i32 width, const i32 height, const i32 depth);

    // ── Settings ────────────────────────────────────────────────────────────
    void setSeed(const u32 seed);
    [[nodiscard]] u32 getSeed() const noexcept { return m_config.seed; }
    void setOctaves(const i32 octaves);
    [[nodiscard]] i32 getOctaves() const noexcept { return m_config.octaves; }
    void setFrequency(const f32 frequency);
    [[nodiscard]] f32 getFrequency() const noexcept { return m_config.frequency; }
    void setPeriod(const i32 period);
    [[nodiscard]] i32 getPeriod() const noexcept { return m_config.period; }
    void setTileable(const bool isTileable);
    [[nodiscard]] bool isTileable() const noexcept { return m_config.isTileable; }
    void setLacunarity(const f32 lacunarity);
    [[nodiscard]] f32 getLacunarity() const noexcept { return m_config.lacunarity; }
    void setGain(const f32 gain);
    [[nodiscard]] f32 getGain() const noexcept { return m_config.gain; }
    void setType(const NoiseType type);
    [[nodiscard]] NoiseType getType() const noexcept { return m_config.type; }
    void setDimension(const i32 dimension);
    [[nodiscard]] i32 getDimension() const noexcept { return m_config.dimension; }

    [[nodiscard]] const NoiseConfig& getConfig() const noexcept { return m_config; }

    // ── Result ──────────────────────────────────────────────────────────────
    [[nodiscard]] u32 getTextureId() const noexcept { return m_texture; }
    [[nodiscard]] i32 getWidth() const noexcept { return m_config.width; }
    [[nodiscard]] i32 getHeight() const noexcept { return m_config.height; }
    [[nodiscard]] i32 getDepth() const noexcept { return m_config.depth; }
    [[nodiscard]] bool is3D() const noexcept { return m_config.dimension == 3; }

    // Read values from the texture (RGBA16F -> 8 bit, R/G/B as in the shader).
    [[nodiscard]] Image toImage() const;

private:
    bool buildProgram();
    bool runCompute();

    NoiseConfig m_config{};
    u32 m_texture{0};
    Shader m_program{};
    i32 m_programDimension{0};
    i32 m_programType{-1};
};

}  // namespace SGL