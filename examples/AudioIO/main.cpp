//
// AudioIO example: load a wave, create a sound and stream the same file as music.
//
#include <SGL/AudioIO.hpp>
#include <SGL/Log.hpp>

#include <iostream>
#include <string>
#include <string_view>

int main(int argc, char** argv)
{
    using namespace SGL;

    AudioIO& audio = AudioIO::instance();
    audio.init();

    const std::string path = argc > 1 ? argv[1] : SGL_EXAMPLE_AUDIO;
    const Wave wave = audio.loadWave(path);
    if (!wave.isValid())
    {
        SLOGE("Audio: cannot load {}", path);
        return 1;
    }

    std::cout << "Wave: " << wave.frameCount() << " frames, " << wave.sampleRate() << " Hz, "
              << wave.channels() << " channels, " << wave.duration() << " s\n";

    const Sound sound = audio.loadSoundFromWave(wave);
    const Music music = audio.loadMusic(path);
    std::cout << "Sound: " << sound.voiceCount() << " voices, valid=" << sound.isValid() << '\n';
    std::cout << "Music: valid=" << music.isValid() << ", streaming=" << music.isStreaming()
              << ", length=" << music.timeLength() << " s\n";

    if (argc > 2 && std::string_view(argv[2]) == "--play")
    {
        if (!audio.isReady())
        {
            SLOGW("Audio: no output device, playback is silent");
        }
        sound.play();
        music.play();
    }

    audio.shutdown();
    return 0;
}
