//
// QOA and XM decoding through the vendored single-header codecs.
//
#include "AudioCodecs.hpp"

#include <SGL/Log.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>

#include <qoa.h>

extern "C" {
typedef struct jar_xm_context_s jar_xm_context_t;

int jar_xm_create_context_from_file(jar_xm_context_t** context, uint32_t rate, const char* filename);
int jar_xm_create_context_safe(jar_xm_context_t** context, const char* moduleData,
                               std::size_t moduleDataLength, uint32_t rate);
void jar_xm_free_context(jar_xm_context_t* context);
void jar_xm_generate_samples(jar_xm_context_t* context, float* output, std::size_t sampleCount);
uint64_t jar_xm_get_remaining_samples(jar_xm_context_t* context);
void jar_xm_reset(jar_xm_context_t* context);
void jar_xm_set_max_loop_count(jar_xm_context_t* context, uint8_t loopCount);
}

namespace SGL::detail
{
    namespace
    {
        constexpr f32 kPcmScale = 32768.0f;

        bool readFileBytes(std::string_view path, std::vector<u8>& bytes)
        {
            bytes.clear();
            std::ifstream stream(std::string(path), std::ios::binary | std::ios::ate);
            if (!stream)
            {
                return false;
            }
            const std::streamoff size = stream.tellg();
            if (size <= 0)
            {
                return false;
            }
            bytes.resize(static_cast<usize>(size));
            stream.seekg(0, std::ios::beg);
            if (!stream.read(reinterpret_cast<char*>(bytes.data()), size))
            {
                bytes.clear();
                return false;
            }
            return true;
        }

        bool decodeXmContext(jar_xm_context_t* context, std::vector<f32>& samples,
                             i32& sampleRate, i32& channels, u32 renderRate)
        {
            if (context == nullptr)
            {
                return false;
            }

            jar_xm_set_max_loop_count(context, 0);
            const u64 frames = jar_xm_get_remaining_samples(context);
            jar_xm_reset(context);
            jar_xm_set_max_loop_count(context, 0);

            if (frames == 0 || frames > static_cast<u64>(std::numeric_limits<i32>::max()))
            {
                jar_xm_free_context(context);
                return false;
            }
            if (frames > (std::numeric_limits<usize>::max() / 2))
            {
                jar_xm_free_context(context);
                return false;
            }

            const auto frameCount = static_cast<usize>(frames);
            samples.resize(frameCount * 2);
            jar_xm_generate_samples(context, samples.data(), frameCount);
            jar_xm_free_context(context);

            sampleRate = static_cast<i32>(renderRate);
            channels = 2;
            return true;
        }
    }

    bool isQoaMemory(const u8* data, usize size) noexcept
    {
        return data != nullptr && size >= 4 && std::memcmp(data, "qoaf", 4) == 0;
    }

    bool decodeQoaMemory(const u8* data, usize size, std::vector<f32>& samples,
                         i32& sampleRate, i32& channels)
    {
        samples.clear();
        sampleRate = 0;
        channels = 0;
        if (!isQoaMemory(data, size) || size > static_cast<usize>(std::numeric_limits<int>::max()))
        {
            return false;
        }

        qoa_desc description{};
        short* pcm = qoa_decode(data, static_cast<int>(size), &description);
        if (pcm == nullptr)
        {
            return false;
        }
        const usize count = static_cast<usize>(description.samples) *
                            static_cast<usize>(description.channels);
        samples.resize(count);
        for (usize i = 0; i < count; ++i)
        {
            samples[i] = static_cast<f32>(pcm[i]) / kPcmScale;
        }
        std::free(pcm);

        sampleRate = static_cast<i32>(description.samplerate);
        channels = static_cast<i32>(description.channels);
        return !samples.empty() && sampleRate > 0 && channels > 0;
    }

    bool decodeQoaFile(std::string_view path, std::vector<f32>& samples,
                       i32& sampleRate, i32& channels)
    {
        std::vector<u8> bytes;
        if (!readFileBytes(path, bytes))
        {
            return false;
        }
        return decodeQoaMemory(bytes.data(), bytes.size(), samples, sampleRate, channels);
    }

    bool encodeQoaFile(std::string_view path, const std::vector<f32>& samples,
                       i32 sampleRate, i32 channels)
    {
        if (samples.empty() || sampleRate <= 0 || channels <= 0 ||
            samples.size() % static_cast<usize>(channels) != 0)
        {
            return false;
        }
        std::vector<short> pcm(samples.size());
        for (usize i = 0; i < samples.size(); ++i)
        {
            pcm[i] = static_cast<short>(std::lround(
                std::clamp(samples[i], -1.0f, 1.0f) * 32767.0f));
        }
        qoa_desc description{};
        description.channels = static_cast<unsigned int>(channels);
        description.samplerate = static_cast<unsigned int>(sampleRate);
        description.samples = static_cast<unsigned int>(samples.size() / static_cast<usize>(channels));
        return qoa_write(std::string(path).c_str(), pcm.data(), &description) > 0;
    }

    bool isXmMemory(const u8* data, usize size) noexcept
    {
        constexpr char kMagic[] = "Extended Module: ";
        return data != nullptr && size >= sizeof(kMagic) - 1 &&
               std::memcmp(data, kMagic, sizeof(kMagic) - 1) == 0;
    }

    bool decodeXmMemory(const u8* data, usize size, std::vector<f32>& samples,
                        i32& sampleRate, i32& channels, u32 renderRate)
    {
        samples.clear();
        sampleRate = 0;
        channels = 0;
        if (!isXmMemory(data, size))
        {
            return false;
        }
        jar_xm_context_t* context = nullptr;
        if (jar_xm_create_context_safe(&context, reinterpret_cast<const char*>(data),
                                       size, renderRate) != 0)
        {
            jar_xm_free_context(context);
            SLOGW("Audio: invalid XM module in memory");
            return false;
        }
        return decodeXmContext(context, samples, sampleRate, channels, renderRate);
    }

    bool decodeXmFile(std::string_view path, std::vector<f32>& samples,
                      i32& sampleRate, i32& channels, u32 renderRate)
    {
        samples.clear();
        sampleRate = 0;
        channels = 0;
        jar_xm_context_t* context = nullptr;
        if (jar_xm_create_context_from_file(&context, renderRate,
                                            std::string(path).c_str()) != 0)
        {
            jar_xm_free_context(context);
            SLOGW("Audio: cannot open XM module {}", path);
            return false;
        }
        return decodeXmContext(context, samples, sampleRate, channels, renderRate);
    }
}
