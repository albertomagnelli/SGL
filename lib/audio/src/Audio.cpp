//
// AudioIO, Wave, Sound and Music implementation on top of miniaudio 0.11.
// miniaudio is included here only; public headers stay free of it.
//
#include <SGL/Audio.hpp>
#include <SGL/AudioIO.hpp>
#include <SGL/Log.hpp>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "AudioCodecs.hpp"
#include "miniaudio.h"

namespace SGL
{
    namespace
    {
        struct EngineState
        {
            ma_engine engine{};
            std::atomic<bool> ready{false};
            f32 volume{1.0f};
            std::mutex mutex;
        };

        EngineState& engineState() noexcept
        {
            // Intentionally leaked: the AudioIO destructor may run after this
            // function-local static was already destroyed.
            static EngineState* state = new EngineState();
            return *state;
        }

        ma_engine* enginePtr() noexcept
        {
            EngineState& state = engineState();
            return state.ready ? &state.engine : nullptr;
        }

        std::string normalizeExtension(std::string_view extension)
        {
            if (extension.empty())
            {
                return {};
            }
            std::string result(extension);
            if (result.front() != '.')
            {
                result.insert(result.begin(), '.');
            }
            for (char& character : result)
            {
                character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
            }
            return result;
        }

        std::string fileExtension(std::string_view path)
        {
            const auto slash = path.find_last_of("/\\");
            const auto dot = path.find_last_of('.');
            if (dot == std::string_view::npos || (slash != std::string_view::npos && dot < slash))
            {
                return {};
            }
            return normalizeExtension(path.substr(dot));
        }

        bool decodeMiniAudioFile(std::string_view path, std::vector<f32>& samples,
                                 i32& sampleRate, i32& channels)
        {
            samples.clear();
            sampleRate = 0;
            channels = 0;
            const ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);
            ma_decoder decoder{};
            if (ma_decoder_init_file(std::string(path).c_str(), &config, &decoder) != MA_SUCCESS)
            {
                SLOGW("Audio: cannot decode {}", path);
                return false;
            }

            const usize sourceChannels = decoder.outputChannels;
            ma_uint64 length = 0;
            if (ma_decoder_get_length_in_pcm_frames(&decoder, &length) != MA_SUCCESS)
            {
                length = 0;
            }

            std::vector<f32> buffer;
            buffer.resize(length > 0 ? static_cast<usize>(length) * sourceChannels
                                     : 65536 * std::max<usize>(1, sourceChannels));
            usize written = 0;
            while (true)
            {
                const auto capacityFrames = (buffer.size() - written) / std::max<usize>(1, sourceChannels);
                if (capacityFrames == 0)
                {
                    buffer.resize(buffer.size() * 2);
                    continue;
                }
                ma_uint64 read = 0;
                if (ma_decoder_read_pcm_frames(&decoder, buffer.data() + written,
                                               capacityFrames, &read) != MA_SUCCESS || read == 0)
                {
                    break;
                }
                written += static_cast<usize>(read) * sourceChannels;
                if (length > 0 && written >= buffer.size())
                {
                    break;
                }
            }
            sampleRate = static_cast<i32>(decoder.outputSampleRate);
            channels = static_cast<i32>(sourceChannels);
            ma_decoder_uninit(&decoder);

            if (written == 0)
            {
                SLOGW("Audio: {} contains no samples", path);
                return false;
            }
            buffer.resize(written);
            samples = std::move(buffer);
            return true;
        }

        bool decodeMiniAudioMemory(const u8* data, usize size, std::vector<f32>& samples,
                                   i32& sampleRate, i32& channels)
        {
            samples.clear();
            sampleRate = 0;
            channels = 0;
            if (data == nullptr || size == 0)
            {
                return false;
            }
            const ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);
            ma_decoder decoder{};
            if (ma_decoder_init_memory(data, size, &config, &decoder) != MA_SUCCESS)
            {
                SLOGW("Audio: memory content is not decodable");
                return false;
            }

            const usize sourceChannels = decoder.outputChannels;
            ma_uint64 length = 0;
            if (ma_decoder_get_length_in_pcm_frames(&decoder, &length) != MA_SUCCESS)
            {
                length = 0;
            }
            std::vector<f32> buffer;
            buffer.resize(length > 0 ? static_cast<usize>(length) * sourceChannels
                                     : 65536 * std::max<usize>(1, sourceChannels));
            usize written = 0;
            while (true)
            {
                const auto capacityFrames = (buffer.size() - written) / std::max<usize>(1, sourceChannels);
                if (capacityFrames == 0)
                {
                    buffer.resize(buffer.size() * 2);
                    continue;
                }
                ma_uint64 read = 0;
                if (ma_decoder_read_pcm_frames(&decoder, buffer.data() + written,
                                               capacityFrames, &read) != MA_SUCCESS || read == 0)
                {
                    break;
                }
                written += static_cast<usize>(read) * sourceChannels;
                if (length > 0 && written >= buffer.size())
                {
                    break;
                }
            }
            sampleRate = static_cast<i32>(decoder.outputSampleRate);
            channels = static_cast<i32>(sourceChannels);
            ma_decoder_uninit(&decoder);
            if (written == 0)
            {
                return false;
            }
            buffer.resize(written);
            samples = std::move(buffer);
            return true;
        }

        bool decodeFileIntoWave(std::string_view path, Wave& wave)
        {
            std::vector<f32> samples;
            i32 sampleRate = 0;
            i32 channels = 0;
            const std::string extension = fileExtension(path);
            bool ok = false;
            if (extension == ".qoa")
            {
                ok = detail::decodeQoaFile(path, samples, sampleRate, channels);
            }
            else if (extension == ".xm")
            {
                ok = detail::decodeXmFile(path, samples, sampleRate, channels);
            }
            else
            {
                ok = decodeMiniAudioFile(path, samples, sampleRate, channels);
            }
            return ok && wave.setSamples(std::move(samples), sampleRate, channels);
        }

        bool decodeMemoryIntoWave(const u8* data, usize size, std::string_view extension, Wave& wave)
        {
            std::vector<f32> samples;
            i32 sampleRate = 0;
            i32 channels = 0;
            const std::string format = normalizeExtension(extension);
            bool ok = false;
            if (format == ".qoa" || detail::isQoaMemory(data, size))
            {
                ok = detail::decodeQoaMemory(data, size, samples, sampleRate, channels);
            }
            else if (format == ".xm" || detail::isXmMemory(data, size))
            {
                ok = detail::decodeXmMemory(data, size, samples, sampleRate, channels);
            }
            else
            {
                ok = decodeMiniAudioMemory(data, size, samples, sampleRate, channels);
            }
            return ok && wave.setSamples(std::move(samples), sampleRate, channels);
        }

        bool g_audioExitRegistered{false};

        void onProgramExit()
        {
            AudioIO::instance().shutdown();
        }

        void warnNoDeviceOnce(const char* message)
        {
            static std::mutex mutex;
            static std::vector<std::string> reported;
            std::lock_guard lock(mutex);
            if (std::find(reported.begin(), reported.end(), message) == reported.end())
            {
                reported.emplace_back(message);
                SLOGW("{}", message);
            }
        }
    }


    // Wave ---------------------------------------------------------------------
    bool Wave::loadFromFile(std::string_view path)
    {
        unload();
        return decodeFileIntoWave(path, *this);
    }

    bool Wave::loadFromMemory(const u8* data, usize size, std::string_view extension)
    {
        unload();
        return decodeMemoryIntoWave(data, size, extension, *this);
    }

    bool Wave::setSamples(std::vector<f32> samples, i32 sampleRate, i32 channels)
    {
        if (sampleRate <= 0 || channels <= 0 || samples.empty())
        {
            return false;
        }
        m_samples = std::move(samples);
        m_sampleRate = sampleRate;
        m_channels = channels;
        return true;
    }

    void Wave::unload() noexcept
    {
        m_samples.clear();
        m_samples.shrink_to_fit();
        m_sampleRate = 0;
        m_channels = 0;
    }

    bool Wave::isValid() const noexcept
    {
        return !m_samples.empty() && m_sampleRate > 0 && m_channels > 0;
    }

    i32 Wave::frameCount() const noexcept
    {
        return m_channels > 0 ? static_cast<i32>(m_samples.size() / static_cast<usize>(m_channels)) : 0;
    }

    i32 Wave::sampleRate() const noexcept { return m_sampleRate; }
    i32 Wave::channels() const noexcept { return m_channels; }
    i32 Wave::sampleSize() noexcept { return static_cast<i32>(sizeof(f32)); }
    i32 Wave::sampleCount() const noexcept { return static_cast<i32>(m_samples.size()); }

    f32 Wave::duration() const noexcept
    {
        return m_sampleRate > 0 ? static_cast<f32>(frameCount()) / static_cast<f32>(m_sampleRate) : 0.0f;
    }

    Wave Wave::copy() const { return *this; }

    bool Wave::crop(i32 firstFrame, i32 lastFrame)
    {
        if (!isValid() || firstFrame < 0 || lastFrame < firstFrame || lastFrame >= frameCount())
        {
            return false;
        }
        const usize first = static_cast<usize>(firstFrame) * static_cast<usize>(m_channels);
        const usize last = static_cast<usize>(lastFrame) * static_cast<usize>(m_channels) +
                           static_cast<usize>(m_channels);
        std::vector<f32> cropped(m_samples.begin() + static_cast<std::ptrdiff_t>(first),
                                 m_samples.begin() + static_cast<std::ptrdiff_t>(last));
        m_samples = std::move(cropped);
        return true;
    }

    bool Wave::saveToFile(std::string_view path) const
    {
        if (!isValid())
        {
            return false;
        }
        if (fileExtension(path) == ".qoa")
        {
            return detail::encodeQoaFile(path, m_samples, m_sampleRate, m_channels);
        }

        std::ofstream file(std::string(path), std::ios::binary);
        if (!file)
        {
            return false;
        }
        const u32 dataBytes = static_cast<u32>(m_samples.size() * sizeof(u16));
        const u32 byteRate = static_cast<u32>(m_sampleRate * m_channels * sizeof(u16));
        const u16 blockAlign = static_cast<u16>(m_channels * sizeof(u16));

        const auto writeU16 = [&file](u16 value) {
            const char bytes[2] = {static_cast<char>(value & 0xffu),
                                   static_cast<char>((value >> 8u) & 0xffu)};
            file.write(bytes, 2);
        };
        const auto writeU32 = [&file](u32 value) {
            const char bytes[4] = {static_cast<char>(value & 0xffu),
                                   static_cast<char>((value >> 8u) & 0xffu),
                                   static_cast<char>((value >> 16u) & 0xffu),
                                   static_cast<char>((value >> 24u) & 0xffu)};
            file.write(bytes, 4);
        };

        file.write("RIFF", 4);
        writeU32(36u + dataBytes);
        file.write("WAVE", 4);
        file.write("fmt ", 4);
        writeU32(16);
        writeU16(1);
        writeU16(static_cast<u16>(m_channels));
        writeU32(static_cast<u32>(m_sampleRate));
        writeU32(byteRate);
        writeU16(blockAlign);
        writeU16(16);
        file.write("data", 4);
        writeU32(dataBytes);
        for (const f32 sample : m_samples)
        {
            writeU16(static_cast<u16>(static_cast<i16>(std::lround(
                std::clamp(sample, -1.0f, 1.0f) * 32767.0f))));
        }
        return file.good();
    }


    // Sound --------------------------------------------------------------------
    struct Sound::Impl
    {
        std::vector<ma_sound> voices;
        ma_audio_buffer buffer{};
        bool bufferReady{false};
        i32 voiceCount{0};
        f32 volume{1.0f};
        f32 pitch{1.0f};
        f32 pan{0.0f};
        bool looping{false};

        void applyParameters() noexcept
        {
            for (ma_sound& voice : voices)
            {
                ma_sound_set_volume(&voice, volume);
                ma_sound_set_pitch(&voice, pitch);
                ma_sound_set_pan(&voice, pan);
                ma_sound_set_looping(&voice, looping ? MA_TRUE : MA_FALSE);
            }
        }
    };

    Sound::Sound() : m_impl(std::make_unique<Impl>()) {}
    Sound::~Sound() { unload(); }
    Sound::Sound(Sound&& other) noexcept : m_impl(std::move(other.m_impl)), m_wave(std::move(other.m_wave)) {}

    Sound& Sound::operator=(Sound&& other) noexcept
    {
        if (this == &other)
        {
            return *this;
        }
        unload();
        m_impl = std::move(other.m_impl);
        m_wave = std::move(other.m_wave);
        return *this;
    }

    bool Sound::loadFromFile(std::string_view path, i32 voices)
    {
        Wave wave;
        return decodeFileIntoWave(path, wave) && loadFromWave(wave, voices);
    }

    bool Sound::loadFromWave(const Wave& wave, i32 voices)
    {
        unload();
        if (!wave.isValid())
        {
            SLOGW("Audio: cannot create a sound from an empty wave");
            return false;
        }

        m_wave = wave;
        m_impl = std::make_unique<Impl>();
        m_impl->voiceCount = std::max(1, voices);

        ma_engine* engine = enginePtr();
        if (engine == nullptr)
        {
            warnNoDeviceOnce("Audio: sound loaded but no output device is available");
            return true;
        }

        ma_audio_buffer_config config = ma_audio_buffer_config_init(
            ma_format_f32, static_cast<ma_uint32>(m_wave.channels()),
            static_cast<ma_uint64>(m_wave.frameCount()), m_wave.samples().data(), nullptr);
        config.sampleRate = static_cast<ma_uint32>(m_wave.sampleRate());
        if (ma_audio_buffer_init(&config, &m_impl->buffer) != MA_SUCCESS)
        {
            SLOGE("Audio: cannot create the sound buffer");
            return false;
        }
        m_impl->bufferReady = true;

        m_impl->voices.resize(static_cast<usize>(m_impl->voiceCount));
        for (ma_sound& voice : m_impl->voices)
        {
            if (ma_sound_init_from_data_source(engine, &m_impl->buffer, 0, nullptr, &voice) != MA_SUCCESS)
            {
                SLOGE("Audio: cannot create a sound voice");
                m_impl->voices.clear();
                return false;
            }
        }
        m_impl->applyParameters();
        return true;
    }

    void Sound::unload() noexcept
    {
        if (m_impl != nullptr)
        {
            ma_engine* engine = enginePtr();
            if (engine != nullptr)
            {
                for (ma_sound& voice : m_impl->voices)
                {
                    ma_sound_uninit(&voice);
                }
                if (m_impl->bufferReady)
                {
                    ma_audio_buffer_uninit(&m_impl->buffer);
                }
            }
            m_impl = std::make_unique<Impl>();
        }
        m_wave.unload();
    }

    bool Sound::isValid() const noexcept { return m_wave.isValid() && m_impl != nullptr; }
    f32 Sound::duration() const noexcept { return m_wave.duration(); }
    i32 Sound::voiceCount() const noexcept { return m_impl != nullptr ? m_impl->voiceCount : 0; }

    void Sound::play() const
    {
        if (m_impl == nullptr || m_impl->voices.empty())
        {
            warnNoDeviceOnce("Audio: playback needs an output device");
            return;
        }
        ma_sound* target = &m_impl->voices.front();
        for (ma_sound& voice : m_impl->voices)
        {
            if (ma_sound_is_playing(&voice) == MA_FALSE)
            {
                target = &voice;
                break;
            }
        }
        ma_sound_seek_to_pcm_frame(target, 0);
        ma_sound_start(target);
    }

    void Sound::stop() const
    {
        if (m_impl == nullptr)
        {
            return;
        }
        for (ma_sound& voice : m_impl->voices)
        {
            ma_sound_stop(&voice);
            ma_sound_seek_to_pcm_frame(&voice, 0);
        }
    }

    void Sound::pause() const
    {
        if (m_impl != nullptr)
        {
            for (ma_sound& voice : m_impl->voices)
            {
                ma_sound_stop(&voice);
            }
        }
    }

    void Sound::resume() const
    {
        if (m_impl != nullptr)
        {
            for (ma_sound& voice : m_impl->voices)
            {
                ma_sound_start(&voice);
            }
        }
    }

    bool Sound::isPlaying() const noexcept
    {
        if (m_impl == nullptr)
        {
            return false;
        }
        return std::any_of(m_impl->voices.begin(), m_impl->voices.end(), [](const ma_sound& voice) {
            return ma_sound_is_playing(const_cast<ma_sound*>(&voice)) != MA_FALSE;
        });
    }

    void Sound::setVolume(f32 volume) const
    {
        if (m_impl != nullptr)
        {
            m_impl->volume = volume;
            m_impl->applyParameters();
        }
    }
    f32 Sound::volume() const noexcept { return m_impl != nullptr ? m_impl->volume : 1.0f; }
    void Sound::setPitch(f32 pitch) const
    {
        if (m_impl != nullptr)
        {
            m_impl->pitch = pitch;
            m_impl->applyParameters();
        }
    }
    f32 Sound::pitch() const noexcept { return m_impl != nullptr ? m_impl->pitch : 1.0f; }
    void Sound::setPan(f32 pan) const
    {
        if (m_impl != nullptr)
        {
            m_impl->pan = pan;
            m_impl->applyParameters();
        }
    }
    f32 Sound::pan() const noexcept { return m_impl != nullptr ? m_impl->pan : 0.0f; }
    void Sound::setLooping(bool looping) const
    {
        if (m_impl != nullptr)
        {
            m_impl->looping = looping;
            m_impl->applyParameters();
        }
    }
    bool Sound::looping() const noexcept { return m_impl != nullptr && m_impl->looping; }


    // Music --------------------------------------------------------------------
    struct Music::Impl
    {
        ma_sound sound{};
        ma_decoder decoder{};
        ma_audio_buffer buffer{};
        bool soundReady{false};
        bool decoderReady{false};
        bool bufferReady{false};
        bool valid{false};
        bool streaming{false};
        bool paused{false};
        i32 sampleRate{0};
        f32 volume{1.0f};
        f32 pitch{1.0f};
        f32 pan{0.0f};
        bool looping{false};
        Wave decoded;
        std::vector<u8> memory;

        void applyParameters() noexcept
        {
            if (!soundReady)
            {
                return;
            }
            ma_sound_set_volume(&sound, volume);
            ma_sound_set_pitch(&sound, pitch);
            ma_sound_set_pan(&sound, pan);
            ma_sound_set_looping(&sound, looping ? MA_TRUE : MA_FALSE);
        }
    };

    Music::Music() : m_impl(std::make_unique<Impl>()) {}
    Music::~Music() { unload(); }
    Music::Music(Music&& other) noexcept : m_impl(std::move(other.m_impl)) {}
    Music& Music::operator=(Music&& other) noexcept
    {
        if (this == &other)
        {
            return *this;
        }
        unload();
        m_impl = std::move(other.m_impl);
        return *this;
    }

    bool Music::initBuffer(Impl& impl, Wave wave)
    {
        if (!wave.isValid())
        {
            return false;
        }
        impl.decoded = std::move(wave);
        impl.sampleRate = impl.decoded.sampleRate();
        impl.valid = true;
        impl.streaming = false;

        ma_engine* engine = enginePtr();
        if (engine == nullptr)
        {
            warnNoDeviceOnce("Audio: music loaded but no output device is available");
            return true;
        }

        ma_audio_buffer_config config = ma_audio_buffer_config_init(
            ma_format_f32, static_cast<ma_uint32>(impl.decoded.channels()),
            static_cast<ma_uint64>(impl.decoded.frameCount()),
            impl.decoded.samples().data(), nullptr);
        config.sampleRate = static_cast<ma_uint32>(impl.decoded.sampleRate());
        if (ma_audio_buffer_init(&config, &impl.buffer) != MA_SUCCESS)
        {
            SLOGE("Audio: cannot create the music buffer");
            return false;
        }
        impl.bufferReady = true;
        if (ma_sound_init_from_data_source(engine, &impl.buffer, 0, nullptr, &impl.sound) != MA_SUCCESS)
        {
            SLOGE("Audio: cannot create the music voice");
            return false;
        }
        impl.soundReady = true;
        impl.applyParameters();
        return true;
    }

    bool Music::loadFromFile(std::string_view path)
    {
        unload();
        m_impl = std::make_unique<Impl>();
        const std::string extension = fileExtension(path);
        if (extension == ".qoa" || extension == ".xm")
        {
            std::vector<f32> samples;
            i32 sampleRate = 0;
            i32 channels = 0;
            Wave wave;
            const bool decoded = extension == ".qoa"
                ? detail::decodeQoaFile(path, samples, sampleRate, channels)
                : detail::decodeXmFile(path, samples, sampleRate, channels);
            if (!decoded || !wave.setSamples(std::move(samples), sampleRate, channels))
            {
                return false;
            }
            return initBuffer(*m_impl, std::move(wave));
        }

        ma_engine* engine = enginePtr();
        if (engine != nullptr)
        {
            if (ma_sound_init_from_file(engine, std::string(path).c_str(), MA_SOUND_FLAG_STREAM,
                                        nullptr, nullptr, &m_impl->sound) == MA_SUCCESS)
            {
                m_impl->soundReady = true;
                m_impl->valid = true;
                m_impl->streaming = true;
                m_impl->sampleRate = static_cast<i32>(ma_engine_get_sample_rate(engine));
                m_impl->applyParameters();
                return true;
            }
            SLOGW("Audio: cannot stream {}", path);
        }

        Wave wave;
        return decodeFileIntoWave(path, wave) && initBuffer(*m_impl, std::move(wave));
    }

    bool Music::loadFromMemory(const u8* data, usize size, std::string_view extension)
    {
        unload();
        m_impl = std::make_unique<Impl>();
        if (data == nullptr || size == 0)
        {
            return false;
        }
        const std::string format = normalizeExtension(extension);
        if (format == ".qoa" || detail::isQoaMemory(data, size) ||
            format == ".xm" || detail::isXmMemory(data, size))
        {
            Wave wave;
            if (!decodeMemoryIntoWave(data, size, extension, wave))
            {
                return false;
            }
            return initBuffer(*m_impl, std::move(wave));
        }

        ma_engine* engine = enginePtr();
        if (engine != nullptr)
        {
            m_impl->memory.assign(data, data + size);
            const ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);
            if (ma_decoder_init_memory(m_impl->memory.data(), m_impl->memory.size(), &config,
                                       &m_impl->decoder) == MA_SUCCESS)
            {
                m_impl->decoderReady = true;
                if (ma_sound_init_from_data_source(engine, &m_impl->decoder, 0, nullptr,
                                                  &m_impl->sound) == MA_SUCCESS)
                {
                    m_impl->soundReady = true;
                    m_impl->valid = true;
                    m_impl->sampleRate = static_cast<i32>(m_impl->decoder.outputSampleRate);
                    m_impl->applyParameters();
                    return true;
                }
            }
        }

        Wave wave;
        if (!decodeMemoryIntoWave(data, size, extension, wave))
        {
            return false;
        }
        return initBuffer(*m_impl, std::move(wave));
    }

    void Music::unload() noexcept
    {
        if (m_impl != nullptr)
        {
            ma_engine* engine = enginePtr();
            if (engine != nullptr)
            {
                if (m_impl->soundReady)
                {
                    ma_sound_uninit(&m_impl->sound);
                }
                if (m_impl->decoderReady)
                {
                    ma_decoder_uninit(&m_impl->decoder);
                }
                if (m_impl->bufferReady)
                {
                    ma_audio_buffer_uninit(&m_impl->buffer);
                }
            }
            m_impl = std::make_unique<Impl>();
        }
    }

    bool Music::isValid() const noexcept { return m_impl != nullptr && m_impl->valid; }
    bool Music::isStreaming() const noexcept { return m_impl != nullptr && m_impl->streaming; }

    void Music::play() const
    {
        if (m_impl == nullptr || !m_impl->soundReady)
        {
            return;
        }
        m_impl->paused = false;
        ma_sound_seek_to_pcm_frame(&m_impl->sound, 0);
        ma_sound_start(&m_impl->sound);
    }

    void Music::stop() const
    {
        if (m_impl == nullptr || !m_impl->soundReady)
        {
            return;
        }
        ma_sound_stop(&m_impl->sound);
        ma_sound_seek_to_pcm_frame(&m_impl->sound, 0);
        m_impl->paused = false;
    }

    void Music::pause() const
    {
        if (m_impl != nullptr && m_impl->soundReady)
        {
            ma_sound_stop(&m_impl->sound);
            m_impl->paused = true;
        }
    }

    void Music::resume() const
    {
        if (m_impl != nullptr && m_impl->soundReady)
        {
            ma_sound_start(&m_impl->sound);
            m_impl->paused = false;
        }
    }

    bool Music::isPlaying() const noexcept
    {
        return m_impl != nullptr && m_impl->soundReady && ma_sound_is_playing(&m_impl->sound) != MA_FALSE;
    }

    bool Music::isPaused() const noexcept { return m_impl != nullptr && m_impl->paused; }

    void Music::seek(f32 seconds) const
    {
        if (m_impl == nullptr || !m_impl->soundReady || m_impl->sampleRate <= 0 || seconds < 0.0f)
        {
            return;
        }
        const ma_uint64 frame = static_cast<ma_uint64>(seconds * static_cast<f32>(m_impl->sampleRate));
        ma_sound_seek_to_pcm_frame(&m_impl->sound, frame);
    }

    f32 Music::timeLength() const noexcept
    {
        if (m_impl == nullptr || m_impl->sampleRate <= 0)
        {
            return 0.0f;
        }
        if (m_impl->soundReady)
        {
            ma_uint64 frames = 0;
            if (ma_sound_get_length_in_pcm_frames(&m_impl->sound, &frames) == MA_SUCCESS)
            {
                return static_cast<f32>(frames) / static_cast<f32>(m_impl->sampleRate);
            }
        }
        return m_impl->decoded.duration();
    }

    f32 Music::timePlayed() const noexcept
    {
        if (m_impl == nullptr || !m_impl->soundReady || m_impl->sampleRate <= 0)
        {
            return 0.0f;
        }
        ma_uint64 frames = 0;
        if (ma_sound_get_cursor_in_pcm_frames(&m_impl->sound, &frames) == MA_SUCCESS)
        {
            return static_cast<f32>(frames) / static_cast<f32>(m_impl->sampleRate);
        }
        return 0.0f;
    }

    void Music::setVolume(f32 volume) const
    {
        if (m_impl != nullptr)
        {
            m_impl->volume = volume;
            m_impl->applyParameters();
        }
    }
    f32 Music::volume() const noexcept { return m_impl != nullptr ? m_impl->volume : 1.0f; }
    void Music::setPitch(f32 pitch) const
    {
        if (m_impl != nullptr)
        {
            m_impl->pitch = pitch;
            m_impl->applyParameters();
        }
    }
    f32 Music::pitch() const noexcept { return m_impl != nullptr ? m_impl->pitch : 1.0f; }
    void Music::setPan(f32 pan) const
    {
        if (m_impl != nullptr)
        {
            m_impl->pan = pan;
            m_impl->applyParameters();
        }
    }
    f32 Music::pan() const noexcept { return m_impl != nullptr ? m_impl->pan : 0.0f; }
    void Music::setLooping(bool looping) const
    {
        if (m_impl != nullptr)
        {
            m_impl->looping = looping;
            m_impl->applyParameters();
        }
    }
    bool Music::looping() const noexcept { return m_impl != nullptr && m_impl->looping; }


    // AudioIO ------------------------------------------------------------------
    AudioIO& AudioIO::instance() noexcept
    {
        static AudioIO audio;
        return audio;
    }

    AudioIO::~AudioIO()
    {
        shutdown();
    }

    bool AudioIO::init()
    {
        EngineState& state = engineState();
        std::lock_guard lock(state.mutex);
        if (state.ready.load())
        {
            return true;
        }
        const ma_engine_config config = ma_engine_config_init();
        if (ma_engine_init(&config, &state.engine) != MA_SUCCESS)
        {
            SLOGW("Audio: no output device; decoding still works, playback stays silent");
            return false;
        }
        state.ready.store(true);
        ma_engine_set_volume(&state.engine, state.volume);

        if (!g_audioExitRegistered)
        {
            std::atexit(&onProgramExit);
            g_audioExitRegistered = true;
        }

        const ma_device* device = ma_engine_get_device(&state.engine);
        SLOGI("Audio: device ready ({} Hz, {} channels)",
              static_cast<i32>(device->sampleRate),
              static_cast<i32>(device->playback.channels));
        return true;
    }

    void AudioIO::shutdown() noexcept
    {
        EngineState& state = engineState();
        std::lock_guard lock(state.mutex);
        if (!state.ready.load())
        {
            return;
        }
        ma_engine_uninit(&state.engine);
        state.ready.store(false);
        SLOGI("Audio device released");
    }

    bool AudioIO::isReady() const noexcept
    {
        return engineState().ready.load();
    }

    void AudioIO::setMasterVolume(f32 volume)
    {
        EngineState& state = engineState();
        state.volume = std::clamp(volume, 0.0f, 1.0f);
        std::lock_guard lock(state.mutex);
        if (state.ready.load())
        {
            ma_engine_set_volume(&state.engine, state.volume);
        }
    }

    f32 AudioIO::masterVolume() const noexcept
    {
        return engineState().volume;
    }

    Wave AudioIO::loadWave(std::string_view path) const
    {
        Wave wave;
        wave.loadFromFile(path);
        return wave;
    }

    Wave AudioIO::loadWaveFromMemory(const u8* data, usize size, std::string_view extension) const
    {
        Wave wave;
        wave.loadFromMemory(data, size, extension);
        return wave;
    }

    Sound AudioIO::loadSound(std::string_view path, i32 voices) const
    {
        Sound sound;
        sound.loadFromFile(path, voices);
        return sound;
    }

    Sound AudioIO::loadSoundFromWave(const Wave& wave, i32 voices) const
    {
        Sound sound;
        sound.loadFromWave(wave, voices);
        return sound;
    }

    Music AudioIO::loadMusic(std::string_view path) const
    {
        Music music;
        music.loadFromFile(path);
        return music;
    }

    Music AudioIO::loadMusicFromMemory(const u8* data, usize size, std::string_view extension) const
    {
        Music music;
        music.loadFromMemory(data, size, extension);
        return music;
    }

    // AudioStream --------------------------------------------------------------
    struct AudioStream::Impl
    {
        struct Source
        {
            ma_data_source_base base{};
            std::mutex mutex;
            std::vector<f32> ring;
            std::uint64_t readFrame{0};
            std::uint64_t writeFrame{0};
            std::uint64_t capacityFrames{0};
            std::uint64_t consumedFrames{0};
            u32 channels{2};
            u32 sampleRate{48000};
        };

        Source source;
        ma_sound sound{};
        bool sourceReady{false};
        bool soundReady{false};
        f32 volume{1.0f};
        f32 pitch{1.0f};
        f32 pan{0.0f};
        bool looping{false};

        void applyParameters() noexcept
        {
            if (!soundReady)
            {
                return;
            }
            ma_sound_set_volume(&sound, volume);
            ma_sound_set_pitch(&sound, pitch);
            ma_sound_set_pan(&sound, pan);
            ma_sound_set_looping(&sound, looping ? MA_TRUE : MA_FALSE);
        }
    };

    namespace
    {
        AudioStream::Impl::Source* streamSource(ma_data_source* dataSource) noexcept
        {
            return static_cast<AudioStream::Impl::Source*>(dataSource);
        }

        ma_result streamRead(ma_data_source* dataSource, void* framesOut, ma_uint64 frameCount,
                             ma_uint64* framesRead)
        {
            auto* source = streamSource(dataSource);
            if (source == nullptr || framesOut == nullptr)
            {
                return MA_INVALID_ARGS;
            }
            std::lock_guard lock(source->mutex);

            const ma_uint64 available = source->writeFrame - source->readFrame;
            const ma_uint64 copied = std::min(frameCount, available);
            auto* output = static_cast<f32*>(framesOut);
            for (ma_uint64 frame = 0; frame < copied; ++frame)
            {
                const auto index = ((source->readFrame + frame) % source->capacityFrames) * source->channels;
                for (u32 channel = 0; channel < source->channels; ++channel)
                {
                    output[frame * source->channels + channel] = source->ring[index + channel];
                }
            }
            if (copied < frameCount)
            {
                std::memset(output + copied * source->channels, 0,
                            (frameCount - copied) * source->channels * sizeof(f32));
            }
            source->readFrame += copied;
            source->consumedFrames += copied;
            if (framesRead != nullptr)
            {
                *framesRead = frameCount;
            }
            return MA_SUCCESS;
        }

        ma_result streamSeek(ma_data_source*, ma_uint64)
        {
            return MA_NOT_IMPLEMENTED;
        }

        ma_result streamDataFormat(ma_data_source* dataSource, ma_format* format, ma_uint32* channels,
                                   ma_uint32* sampleRate, ma_channel*, usize)
        {
            const auto* source = streamSource(dataSource);
            if (source == nullptr)
            {
                return MA_INVALID_ARGS;
            }
            if (format != nullptr)
            {
                *format = ma_format_f32;
            }
            if (channels != nullptr)
            {
                *channels = source->channels;
            }
            if (sampleRate != nullptr)
            {
                *sampleRate = source->sampleRate;
            }
            return MA_SUCCESS;
        }

        ma_result streamCursor(ma_data_source* dataSource, ma_uint64* cursor)
        {
            auto* source = streamSource(dataSource);
            if (source == nullptr || cursor == nullptr)
            {
                return MA_INVALID_ARGS;
            }
            std::lock_guard lock(source->mutex);
            *cursor = source->consumedFrames;
            return MA_SUCCESS;
        }

        ma_result streamLength(ma_data_source*, ma_uint64* length)
        {
            if (length != nullptr)
            {
                *length = 0;
            }
            return MA_NOT_IMPLEMENTED;
        }

        const ma_data_source_vtable& streamVtable() noexcept
        {
            static const ma_data_source_vtable table = [] {
                ma_data_source_vtable result{};
                result.onRead = &streamRead;
                result.onSeek = &streamSeek;
                result.onGetDataFormat = &streamDataFormat;
                result.onGetCursor = &streamCursor;
                result.onGetLength = &streamLength;
                return result;
            }();
            return table;
        }
    }

    AudioStream::AudioStream() : m_impl(std::make_unique<Impl>()) {}
    AudioStream::~AudioStream() { unload(); }
    AudioStream::AudioStream(AudioStream&& other) noexcept : m_impl(std::move(other.m_impl)) {}

    AudioStream& AudioStream::operator=(AudioStream&& other) noexcept
    {
        if (this == &other)
        {
            return *this;
        }
        unload();
        m_impl = std::move(other.m_impl);
        return *this;
    }

    bool AudioStream::load(u32 sampleRate, u32 channels, u32 bufferFrames)
    {
        unload();
        m_impl = std::make_unique<Impl>();
        if (sampleRate == 0 || channels == 0 || bufferFrames == 0)
        {
            return false;
        }
        auto& source = m_impl->source;
        source.channels = channels;
        source.sampleRate = sampleRate;
        source.capacityFrames = bufferFrames;
        source.ring.assign(static_cast<usize>(bufferFrames) * channels, 0.0f);

        ma_data_source_config config{};
        config.vtable = &streamVtable();
        if (ma_data_source_init(&config, &source.base) != MA_SUCCESS)
        {
            SLOGE("Audio: cannot create the stream data source");
            return false;
        }
        m_impl->sourceReady = true;

        ma_engine* engine = enginePtr();
        if (engine == nullptr)
        {
            warnNoDeviceOnce("Audio: stream loaded but no output device is available");
            return true;
        }
        if (ma_sound_init_from_data_source(engine, &source, 0, nullptr, &m_impl->sound) != MA_SUCCESS)
        {
            SLOGE("Audio: cannot create the stream voice");
            return false;
        }
        m_impl->soundReady = true;
        m_impl->applyParameters();
        return true;
    }

    void AudioStream::unload() noexcept
    {
        if (m_impl == nullptr)
        {
            return;
        }
        ma_engine* engine = enginePtr();
        if (engine != nullptr && m_impl->soundReady)
        {
            ma_sound_uninit(&m_impl->sound);
        }
        if (m_impl->sourceReady)
        {
            ma_data_source_uninit(&m_impl->source.base);
        }
        m_impl = std::make_unique<Impl>();
    }

    bool AudioStream::isValid() const noexcept
    {
        return m_impl != nullptr && m_impl->source.capacityFrames > 0;
    }

    bool AudioStream::push(const f32* samples, i32 frameCount) const noexcept
    {
        if (!isValid() || samples == nullptr || frameCount <= 0)
        {
            return false;
        }
        auto& source = m_impl->source;
        std::lock_guard lock(source.mutex);
        const auto count = static_cast<std::uint64_t>(frameCount);
        if (count > source.capacityFrames - (source.writeFrame - source.readFrame))
        {
            return false;
        }
        for (std::uint64_t frame = 0; frame < count; ++frame)
        {
            const auto target = ((source.writeFrame + frame) % source.capacityFrames) * source.channels;
            for (u32 channel = 0; channel < source.channels; ++channel)
            {
                source.ring[target + channel] = samples[frame * source.channels + channel];
            }
        }
        source.writeFrame += count;
        return true;
    }

    void AudioStream::clear() const noexcept
    {
        if (!isValid())
        {
            return;
        }
        auto& source = m_impl->source;
        std::lock_guard lock(source.mutex);
        source.readFrame = 0;
        source.writeFrame = 0;
    }

    i32 AudioStream::queuedFrames() const noexcept
    {
        if (!isValid())
        {
            return 0;
        }
        auto& source = m_impl->source;
        std::lock_guard lock(source.mutex);
        return static_cast<i32>(source.writeFrame - source.readFrame);
    }

    i32 AudioStream::capacityFrames() const noexcept
    {
        return isValid() ? static_cast<i32>(m_impl->source.capacityFrames) : 0;
    }

    i32 AudioStream::sampleRate() const noexcept
    {
        return isValid() ? static_cast<i32>(m_impl->source.sampleRate) : 0;
    }

    i32 AudioStream::channels() const noexcept
    {
        return isValid() ? static_cast<i32>(m_impl->source.channels) : 0;
    }

    void AudioStream::play() const
    {
        if (isValid() && m_impl->soundReady)
        {
            ma_sound_start(&m_impl->sound);
        }
    }

    void AudioStream::stop() const
    {
        if (isValid() && m_impl->soundReady)
        {
            ma_sound_stop(&m_impl->sound);
        }
        clear();
    }

    void AudioStream::pause() const
    {
        if (isValid() && m_impl->soundReady)
        {
            ma_sound_stop(&m_impl->sound);
        }
    }

    void AudioStream::resume() const
    {
        if (isValid() && m_impl->soundReady)
        {
            ma_sound_start(&m_impl->sound);
        }
    }

    bool AudioStream::isPlaying() const noexcept
    {
        return isValid() && m_impl->soundReady && ma_sound_is_playing(&m_impl->sound) != MA_FALSE;
    }

    void AudioStream::setVolume(f32 volume) const
    {
        if (m_impl != nullptr)
        {
            m_impl->volume = volume;
            m_impl->applyParameters();
        }
    }
    f32 AudioStream::volume() const noexcept { return m_impl != nullptr ? m_impl->volume : 1.0f; }
    void AudioStream::setPitch(f32 pitch) const
    {
        if (m_impl != nullptr)
        {
            m_impl->pitch = pitch;
            m_impl->applyParameters();
        }
    }
    f32 AudioStream::pitch() const noexcept { return m_impl != nullptr ? m_impl->pitch : 1.0f; }
    void AudioStream::setPan(f32 pan) const
    {
        if (m_impl != nullptr)
        {
            m_impl->pan = pan;
            m_impl->applyParameters();
        }
    }
    f32 AudioStream::pan() const noexcept { return m_impl != nullptr ? m_impl->pan : 0.0f; }
    void AudioStream::setLooping(bool looping) const
    {
        if (m_impl != nullptr)
        {
            m_impl->looping = looping;
            m_impl->applyParameters();
        }
    }
    bool AudioStream::looping() const noexcept { return m_impl != nullptr && m_impl->looping; }

    AudioStream AudioIO::createStream(u32 sampleRate, u32 channels, u32 bufferFrames) const
    {
        AudioStream stream;
        stream.load(sampleRate, channels, bufferFrames);
        return stream;
    }
}
