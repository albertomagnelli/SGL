#pragma once
//
// AudioIO owns the single audio device and provides all load operations.
// Decoding works without an output device; playback then stays silent.
//
#include <SGL/Audio.hpp>
#include <SGL/Types.hpp>

#include <cstddef>
#include <string_view>

namespace SGL
{
    class AudioIO
    {
    public:
        /** Returns the process-wide instance. */
        [[nodiscard]] static AudioIO& instance() noexcept;

        AudioIO(const AudioIO&) = delete;
        AudioIO& operator=(const AudioIO&) = delete;

        /** Initializes the output device. Safe to call repeatedly. */
        bool init();
        /** Releases the output device. Safe to call repeatedly. */
        void shutdown() noexcept;
        [[nodiscard]] bool isReady() const noexcept;

        void setMasterVolume(f32 volume);
        [[nodiscard]] f32 masterVolume() const noexcept;

        [[nodiscard]] Wave loadWave(std::string_view path) const;
        [[nodiscard]] Wave loadWaveFromMemory(const u8* data, usize size,
                                              std::string_view extension = {}) const;
        [[nodiscard]] Sound loadSound(std::string_view path, i32 voices = 8) const;
        [[nodiscard]] Sound loadSoundFromWave(const Wave& wave, i32 voices = 8) const;
        [[nodiscard]] AudioStream createStream(u32 sampleRate, u32 channels = 2,
                                               u32 bufferFrames = 8192) const;
        [[nodiscard]] Music loadMusic(std::string_view path) const;
        [[nodiscard]] Music loadMusicFromMemory(const u8* data, usize size,
                                                std::string_view extension = {}) const;

    private:
        AudioIO() = default;
        ~AudioIO();
    };
}
