# AudioIO API

`SGL::AudioIO` owns the single output device. All methods are camelCase; the returned audio objects are move-only and release their native voices on destruction.

## AudioIO

| Method | Description |
|---|---|
| `static AudioIO& instance()` | Process-wide instance. |
| `bool init()` / `void shutdown()` | Opens/closes the output device; safe to repeat. `init()` registers an `atexit` handler, so normal program exit releases the device automatically. |
| `bool isReady()` | True when playback is available. |
| `void setMasterVolume(f32)` / `f32 masterVolume()` | Master gain clamped to 0..1. |
| `Wave loadWave(path)` / `loadWaveFromMemory(data, size, ext)` | Decoded PCM. |
| `Sound loadSound(path, voices)` / `loadSoundFromWave(wave, voices)` | Short effect with 1..N voices. |
| `Music loadMusic(path)` / `loadMusicFromMemory(data, size, ext)` | Streamed music. |

## Wave

`loadFromFile`, `loadFromMemory`, `setSamples`, `unload`, `isValid`, `frameCount`, `sampleRate`, `channels`, `sampleSize`, `sampleCount`, `duration`, `samples`, `copy`, `crop(first, last)` and `saveToFile`. Samples are interleaved 32-bit float. `saveToFile` writes 16-bit WAV, or QOA for a `.qoa` extension.

## Sound

`loadFromFile`, `loadFromWave`, `unload`, `isValid`, `data`, `duration`, `voiceCount`, `play`, `stop`, `pause`, `resume`, `isPlaying`, `setVolume`/`volume`, `setPitch`/`pitch`, `setPan`/`pan`, `setLooping`/`looping`. `play()` picks the next free voice.

## Music

`loadFromFile`, `loadFromMemory`, `unload`, `isValid`, `isStreaming`, `play`, `stop`, `pause`, `resume`, `isPlaying`, `isPaused`, `seek(seconds)`, `timeLength`, `timePlayed`, and the same volume/pitch/pan/looping accessors. WAV/FLAC/MP3/OGG are streamed; QOA and XM are rendered to PCM first. Without a device, objects stay valid and silent.

## AudioStream

`SGL::AudioStream` is a caller-filled interleaved float ring buffer. `AudioIO::createStream(sampleRate, channels, bufferFrames)` creates one; `push(samples, frameCount)` appends frames and fails only when the buffer is full. `queuedFrames()`, `clear()`, `play()`, `stop()`, `pause()`, `resume()` and the volume/pitch/pan/looping accessors behave like the other playback objects. `./build-final/examples/sgl_audio_stream [file] [--seconds N]` decodes the bundled MP3 (`Linked_NCS.mp3`), feeds its PCM into the stream in real time and plays it; the whole track runs by default, `--seconds 2` limits the preview.

## Formats and tests

Supported: WAV, FLAC, MP3, OGG (miniaudio/stb_vorbis), QOA, XM. `tests/test_audio_io.cpp` decodes all formats from disk and memory, exercises Sound/Music parameters, WAV round-trip and device lifecycle. Run `./build-final/tests/sgl_core_tests '[audio]'`.

`./build-final/examples/sgl_audio_io [file] [--no-play]` loads the file, reports device/sample information and plays Sound and Music for the full duration. The default sample is `examples/AudioIO/resources/coin.wav`; `Linked_NCS.mp3` is also included (see `ATTRIBUTION.md`). Pass `--no-play` to only inspect metadata. Playback needs an output device; without one the example logs a warning and exits.
