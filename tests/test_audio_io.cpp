//
// Tests for the AudioIO facade and the Wave/Sound/Music classes.
// No output device is required: decoding must work headlessly.
//
#include <catch_amalgamated.hpp>

#include <SGL/Audio.hpp>
#include <SGL/AudioIO.hpp>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace
{
    using namespace SGL;

    std::string audioPath(const char* name)
    {
        return std::string(SGL_AUDIO_TEST_DATA) + "/" + name;
    }

    std::vector<u8> readBytes(const char* name)
    {
        std::ifstream file(audioPath(name), std::ios::binary | std::ios::ate);
        if (!file)
        {
            return {};
        }
        const auto size = file.tellg();
        std::vector<u8> bytes(static_cast<std::size_t>(size));
        file.seekg(0);
        file.read(reinterpret_cast<char*>(bytes.data()), size);
        return bytes;
    }

    void requireWave(const Wave& wave)
    {
        REQUIRE(wave.isValid());
        CHECK(wave.sampleRate() > 0);
        CHECK(wave.channels() > 0);
        CHECK(wave.frameCount() > 0);
        CHECK(wave.sampleCount() == wave.frameCount() * wave.channels());
        CHECK(wave.duration() > 0.0f);
        CHECK(wave.samples().size() == static_cast<std::size_t>(wave.sampleCount()));
    }
}

TEST_CASE("AudioIO decodes every supported file format", "[audio][io]")
{
    const AudioIO& io = AudioIO::instance();
    for (const char* name : {"coin.wav", "sound.wav", "target.ogg", "target.qoa", "mini1111.xm"})
    {
        DYNAMIC_SECTION(name)
        {
            requireWave(io.loadWave(audioPath(name)));
        }
    }
}

TEST_CASE("AudioIO decodes from memory", "[audio][io]")
{
    const AudioIO& io = AudioIO::instance();
    const std::vector<std::pair<const char*, const char*>> files{
        {"coin.wav", ".wav"}, {"target.qoa", ".qoa"}, {"mini1111.xm", ".xm"}};

    for (const auto& [name, extension] : files)
    {
        DYNAMIC_SECTION(name)
        {
            const std::vector<u8> bytes = readBytes(name);
            REQUIRE_FALSE(bytes.empty());
            requireWave(io.loadWaveFromMemory(bytes.data(), bytes.size(), extension));
        }
    }
}

TEST_CASE("Sound and Music load from decoded data and files", "[audio][io]")
{
    const AudioIO& io = AudioIO::instance();
    const Wave wave = io.loadWave(audioPath("coin.wav"));
    REQUIRE(wave.isValid());

    const Sound sound = io.loadSoundFromWave(wave, 4);
    REQUIRE(sound.isValid());
    CHECK(sound.voiceCount() == 4);
    CHECK(sound.duration() == Catch::Approx(wave.duration()));
    CHECK_FALSE(sound.isPlaying());
    sound.setVolume(0.5f);
    sound.setPitch(1.2f);
    sound.setPan(-0.25f);
    sound.setLooping(true);
    CHECK(sound.volume() == Catch::Approx(0.5f));
    CHECK(sound.pitch() == Catch::Approx(1.2f));
    CHECK(sound.pan() == Catch::Approx(-0.25f));
    CHECK(sound.looping());

    const Music music = io.loadMusic(audioPath("coin.wav"));
    REQUIRE(music.isValid());
    CHECK(music.timeLength() > 0.0f);
    CHECK_FALSE(music.isPlaying());
    CHECK_FALSE(music.isPaused());
    music.setVolume(0.75f);
    music.setPitch(0.9f);
    music.setPan(0.5f);
    music.setLooping(true);
    CHECK(music.volume() == Catch::Approx(0.75f));
    CHECK(music.pitch() == Catch::Approx(0.9f));
    CHECK(music.pan() == Catch::Approx(0.5f));
    CHECK(music.looping());
    music.seek(0.01f);
    CHECK(music.timePlayed() >= 0.0f);

    if (io.isReady())
    {
        sound.play();
        music.play();
        CHECK(sound.isPlaying());
        CHECK(music.isPlaying());
        sound.stop();
        music.stop();
        CHECK_FALSE(sound.isPlaying());
        CHECK_FALSE(music.isPlaying());
    }
}

TEST_CASE("AudioStream accepts generated PCM", "[audio][stream]")
{
    AudioIO& io = AudioIO::instance();
    AudioStream stream = io.createStream(48000, 2, 4096);
    REQUIRE(stream.isValid());
    CHECK(stream.sampleRate() == 48000);
    CHECK(stream.channels() == 2);
    CHECK(stream.capacityFrames() == 4096);
    CHECK(stream.queuedFrames() == 0);

    std::vector<f32> samples(512 * 2, 0.0f);
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        samples[i] = std::sin(static_cast<f64>(i) * 0.01);
    }
    for (i32 chunk = 0; chunk < 8; ++chunk)
    {
        REQUIRE(stream.push(samples.data(), 512));
    }
    CHECK(stream.queuedFrames() == 4096);
    CHECK_FALSE(stream.push(samples.data(), 512));

    stream.clear();
    CHECK(stream.queuedFrames() == 0);
    stream.setVolume(0.5f);
    stream.setPitch(1.1f);
    stream.setPan(0.25f);
    stream.setLooping(true);
    CHECK(stream.volume() == Catch::Approx(0.5f));
    CHECK(stream.pitch() == Catch::Approx(1.1f));
    CHECK(stream.pan() == Catch::Approx(0.25f));
    CHECK(stream.looping());

    if (io.isReady())
    {
        stream.play();
        CHECK(stream.isPlaying());
        stream.stop();
        CHECK_FALSE(stream.isPlaying());
    }
}

TEST_CASE("Wave cropping and saving round-trip", "[audio][io]")
{
    const AudioIO& io = AudioIO::instance();
    Wave wave = io.loadWave(audioPath("coin.wav"));
    REQUIRE(wave.isValid());
    const i32 frames = wave.frameCount();
    REQUIRE(frames > 8);

    REQUIRE(wave.crop(2, 9));
    CHECK(wave.frameCount() == 8);
    CHECK_FALSE(wave.crop(-1, 3));
    CHECK_FALSE(wave.crop(5, 2));

    const std::string output = std::string(SGL_AUDIO_TEST_DATA) + "/cropped_test.wav";
    REQUIRE(wave.saveToFile(output));
    const Wave reloaded = io.loadWave(output);
    REQUIRE(reloaded.isValid());
    CHECK(reloaded.frameCount() == 8);
    CHECK(reloaded.sampleRate() == wave.sampleRate());
    CHECK(reloaded.channels() == wave.channels());
    std::remove(output.c_str());
}

TEST_CASE("AudioIO master volume and lifecycle", "[audio][io]")
{
    AudioIO& io = AudioIO::instance();
    io.setMasterVolume(0.35f);
    CHECK(io.masterVolume() == Catch::Approx(0.35f));

    io.init();
    io.init();
    io.shutdown();
    io.shutdown();
    CHECK_FALSE(io.isReady());
}
