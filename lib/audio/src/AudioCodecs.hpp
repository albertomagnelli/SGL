#pragma once
//
// Codec helpers not covered by miniaudio's built-in decoders.
//
#include <SGL/Types.hpp>

#include <string_view>
#include <vector>

namespace SGL::detail
{
    [[nodiscard]] bool isQoaMemory(const u8* data, usize size) noexcept;
    bool decodeQoaFile(std::string_view path, std::vector<f32>& samples, i32& sampleRate, i32& channels);
    bool decodeQoaMemory(const u8* data, usize size, std::vector<f32>& samples,
                         i32& sampleRate, i32& channels);
    bool encodeQoaFile(std::string_view path, const std::vector<f32>& samples,
                       i32 sampleRate, i32 channels);

    [[nodiscard]] bool isXmMemory(const u8* data, usize size) noexcept;
    bool decodeXmFile(std::string_view path, std::vector<f32>& samples, i32& sampleRate,
                      i32& channels, u32 renderRate = 44100);
    bool decodeXmMemory(const u8* data, usize size, std::vector<f32>& samples,
                        i32& sampleRate, i32& channels, u32 renderRate = 44100);
}
