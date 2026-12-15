#pragma once
//
// Decoded audio data and playable sound/music objects.
// miniaudio stays behind the pimpl boundary so public headers stay small.
//
#include <SGL/Types.hpp>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace SGL
{
    /** Decoded interleaved 32-bit float PCM. */
    class Wave
    {
    public:
        Wave() = default;
        ~Wave() = default;
        Wave(const Wave&) = default;
        Wave& operator=(const Wave&) = default;
        Wave(Wave&&) noexcept = default;
        Wave& operator=(Wave&&) noexcept = default;

        /** Loads WAV, FLAC, MP3, OGG, QOA or XM from disk. */
        bool loadFromFile(std::string_view path);
        /** Loads the same formats from memory; the extension may be empty. */
        bool loadFromMemory(const u8* data, usize size, std::string_view extension = {});
        /** Takes ownership of interleaved float samples. */
        bool setSamples(std::vector<f32> samples, i32 sampleRate, i32 channels);
        void unload() noexcept;

        [[nodiscard]] bool isValid() const noexcept;
        [[nodiscard]] i32 frameCount() const noexcept;
        [[nodiscard]] i32 sampleRate() const noexcept;
        [[nodiscard]] i32 channels() const noexcept;
        [[nodiscard]] static i32 sampleSize() noexcept;
        [[nodiscard]] i32 sampleCount() const noexcept;
        [[nodiscard]] f32 duration() const noexcept;

        [[nodiscard]] const std::vector<f32>& samples() const noexcept { return m_samples; }
        [[nodiscard]] std::vector<f32>& samples() noexcept { return m_samples; }

        [[nodiscard]] Wave copy() const;
        /** Keeps frames [firstFrame, lastFrame] inclusive. */
        bool crop(i32 firstFrame, i32 lastFrame);
        /** Writes 16-bit PCM WAV, or QOA when the extension is .qoa. */
        [[nodiscard]] bool saveToFile(std::string_view path) const;

    private:
        std::vector<f32> m_samples;
        i32 m_sampleRate{0};
        i32 m_channels{0};
    };

    /** Short effect with several simultaneously playing voices. */
    class Sound
    {
    public:
        Sound();
        ~Sound();
        Sound(Sound&&) noexcept;
        Sound& operator=(Sound&&) noexcept;
        Sound(const Sound&) = delete;
        Sound& operator=(const Sound&) = delete;

        bool loadFromFile(std::string_view path, i32 voices = 8);
        bool loadFromWave(const Wave& wave, i32 voices = 8);
        void unload() noexcept;

        [[nodiscard]] bool isValid() const noexcept;
        [[nodiscard]] const Wave& data() const noexcept { return m_wave; }
        [[nodiscard]] f32 duration() const noexcept;
        [[nodiscard]] i32 voiceCount() const noexcept;

        void play() const;
        void stop() const;
        void pause() const;
        void resume() const;
        [[nodiscard]] bool isPlaying() const noexcept;

        void setVolume(f32 volume) const;
        [[nodiscard]] f32 volume() const noexcept;
        void setPitch(f32 pitch) const;
        [[nodiscard]] f32 pitch() const noexcept;
        void setPan(f32 pan) const;
        [[nodiscard]] f32 pan() const noexcept;
        void setLooping(bool looping) const;
        [[nodiscard]] bool looping() const noexcept;

        struct Impl;

    private:
        std::unique_ptr<Impl> m_impl;
        Wave m_wave;
    };

    /** Caller-filled interleaved PCM stream for generated or live audio. */
    class AudioStream
    {
    public:
        AudioStream();
        ~AudioStream();
        AudioStream(AudioStream&&) noexcept;
        AudioStream& operator=(AudioStream&&) noexcept;
        AudioStream(const AudioStream&) = delete;
        AudioStream& operator=(const AudioStream&) = delete;

        bool load(u32 sampleRate, u32 channels = 2, u32 bufferFrames = 8192);
        void unload() noexcept;
        [[nodiscard]] bool isValid() const noexcept;

        /** Appends interleaved frames; false when the ring buffer is full. */
        bool push(const f32* samples, i32 frameCount) const noexcept;
        void clear() const noexcept;
        [[nodiscard]] i32 queuedFrames() const noexcept;
        [[nodiscard]] i32 capacityFrames() const noexcept;
        [[nodiscard]] i32 sampleRate() const noexcept;
        [[nodiscard]] i32 channels() const noexcept;

        void play() const;
        void stop() const;
        void pause() const;
        void resume() const;
        [[nodiscard]] bool isPlaying() const noexcept;

        void setVolume(f32 volume) const;
        [[nodiscard]] f32 volume() const noexcept;
        void setPitch(f32 pitch) const;
        [[nodiscard]] f32 pitch() const noexcept;
        void setPan(f32 pan) const;
        [[nodiscard]] f32 pan() const noexcept;
        void setLooping(bool looping) const;
        [[nodiscard]] bool looping() const noexcept;

        struct Impl;

    private:
        std::unique_ptr<Impl> m_impl;
    };

    /** Streamed music playback with seek and time queries. */
    class Music
    {
    public:
        Music();
        ~Music();
        Music(Music&&) noexcept;
        Music& operator=(Music&&) noexcept;
        Music(const Music&) = delete;

        bool loadFromFile(std::string_view path);
        bool loadFromMemory(const u8* data, usize size, std::string_view extension = {});
        void unload() noexcept;

        [[nodiscard]] bool isValid() const noexcept;
        [[nodiscard]] bool isStreaming() const noexcept;

        void play() const;
        void stop() const;
        void pause() const;
        void resume() const;
        [[nodiscard]] bool isPlaying() const noexcept;
        [[nodiscard]] bool isPaused() const noexcept;
        void seek(f32 seconds) const;
        [[nodiscard]] f32 timeLength() const noexcept;
        [[nodiscard]] f32 timePlayed() const noexcept;

        void setVolume(f32 volume) const;
        [[nodiscard]] f32 volume() const noexcept;
        void setPitch(f32 pitch) const;
        [[nodiscard]] f32 pitch() const noexcept;
        void setPan(f32 pan) const;
        [[nodiscard]] f32 pan() const noexcept;
        void setLooping(bool looping) const;
        [[nodiscard]] bool looping() const noexcept;

        struct Impl;

    private:
        static bool initBuffer(Impl& impl, Wave wave);

        std::unique_ptr<Impl> m_impl;
    };
}
