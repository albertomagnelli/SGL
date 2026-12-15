//
// AudioStream example: decode the bundled MP3 into PCM and feed it to a
// caller-filled AudioStream in real time.
//
#include <SGL/AudioIO.hpp>
#include <SGL/Log.hpp>
#include <SGL/LogSinks.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

int main(int argc, char** argv)
{
    using namespace SGL;

    Logger::instance().addSink(std::make_unique<ConsoleSink>());
    Logger::instance().setLevel(LogLevel::Info);

    std::string path = SGL_EXAMPLE_MP3;
    f64 limitSeconds = 0.0;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg(argv[i]);
        if (arg == "--seconds" && i + 1 < argc)
        {
            limitSeconds = std::stod(argv[++i]);
        }
        else if (!arg.empty() && arg.front() != '-')
        {
            path = std::string(arg);
        }
    }

    AudioIO& audio = AudioIO::instance();
    const bool deviceReady = audio.init();
    std::cout << "Audio device: " << (deviceReady ? "ready" : "unavailable") << '\n';

    const Wave wave = audio.loadWave(path);
    if (!wave.isValid())
    {
        SLOGE("Audio: cannot load {}", path);
        return 1;
    }

    const u32 sampleRate = static_cast<u32>(wave.sampleRate());
    const u32 channels = static_cast<u32>(wave.channels());
    const i32 chunkFrames = 1024;
    AudioStream stream = audio.createStream(sampleRate, channels, 8192);
    if (!stream.isValid())
    {
        SLOGE("Audio: cannot create the stream");
        return 1;
    }

    std::cout << "File: " << path << '\n';
    std::cout << "Wave: " << wave.frameCount() << " frames, " << sampleRate << " Hz, "
              << channels << " channels, " << wave.duration() << " s\n";
    std::cout << "Stream: " << stream.capacityFrames() << " frames capacity\n";

    stream.setVolume(0.6f);
    std::vector<f32> chunk(static_cast<std::size_t>(chunkFrames) * channels);
    i32 frame = 0;
    const auto start = std::chrono::steady_clock::now();
    stream.play();

    while (frame < wave.frameCount())
    {
        if (limitSeconds > 0.0 &&
            std::chrono::steady_clock::now() - start >= std::chrono::duration<f64>(limitSeconds))
        {
            break;
        }
        if (deviceReady)
        {
            while (stream.queuedFrames() + chunkFrames > stream.capacityFrames())
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        const i32 count = std::min(chunkFrames, wave.frameCount() - frame);
        const auto first = wave.samples().begin() + static_cast<std::ptrdiff_t>(frame) * channels;
        std::copy_n(first, static_cast<std::size_t>(count) * channels, chunk.begin());
        if (!stream.push(chunk.data(), count))
        {
            SLOGW("Audio: stream buffer full");
            break;
        }
        frame += count;
        std::this_thread::sleep_for(std::chrono::milliseconds(count * 1000 / sampleRate));
    }

    if (deviceReady)
    {
        const i32 queued = stream.queuedFrames();
        std::this_thread::sleep_for(std::chrono::milliseconds(queued * 1000 / sampleRate + 50));
    }
    stream.stop();
    std::cout << "Stream playback finished after "
              << static_cast<f32>(frame) / static_cast<f32>(sampleRate) << " s\n";
    // AudioIO::init() registered the atexit handler; no explicit shutdown needed.
    return 0;
}
