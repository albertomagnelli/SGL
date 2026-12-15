//
// AudioIO example: load a wave, create a sound and stream the same file as music.
// Playback runs by default; use --no-play to only inspect the loaded data.
//
#include <SGL/AudioIO.hpp>
#include <SGL/Log.hpp>
#include <SGL/LogSinks.hpp>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

int main(int argc, char** argv)
{
    using namespace SGL;

    Logger::instance().addSink(std::make_unique<ConsoleSink>());
    Logger::instance().setLevel(LogLevel::Info);

    AudioIO& audio = AudioIO::instance();
    const bool deviceReady = audio.init();

    const bool firstIsPath = argc > 1 && argv[1][0] != '-';
    const std::string path = firstIsPath ? argv[1] : SGL_EXAMPLE_AUDIO;
    const bool noPlay = (argc > 1 && std::string_view(argv[1]) == "--no-play") ||
                        (argc > 2 && std::string_view(argv[2]) == "--no-play");
    const bool play = !noPlay;

    const Wave wave = audio.loadWave(path);
    if (!wave.isValid())
    {
        SLOGE("Audio: cannot load {}", path);
        return 1;
    }

    std::cout << "Audio device: " << (deviceReady ? "ready" : "unavailable") << '\n';
    std::cout << "Wave: " << wave.frameCount() << " frames, " << wave.sampleRate() << " Hz, "
              << wave.channels() << " channels, " << wave.duration() << " s\n";

    const Sound sound = audio.loadSoundFromWave(wave);
    const Music music = audio.loadMusic(path);
    std::cout << "Sound: " << sound.voiceCount() << " voices, valid=" << sound.isValid() << '\n';
    std::cout << "Music: valid=" << music.isValid() << ", streaming=" << music.isStreaming()
              << ", length=" << music.timeLength() << " s\n";

    if (play && deviceReady)
    {
        sound.play();
        music.play();
        const auto seconds = std::max(wave.duration(), music.timeLength());
        std::cout << "Playing for " << seconds << " s ...\n";
        std::this_thread::sleep_for(std::chrono::milliseconds(
            static_cast<i32>(seconds * 1000.0f) + 250));
        sound.stop();
        music.stop();
    }
    else if (play)
    {
        SLOGW("Audio: no output device, playback is silent");
    }

    // AudioIO::init() registers an atexit handler; no explicit shutdown needed.
    return 0;
}
