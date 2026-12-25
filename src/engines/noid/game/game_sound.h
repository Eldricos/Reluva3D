// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the game sounds like: songs on an AdLib or tunes on the PC's
// speaker, and on that alone, tones and sampled sounds
// (docs/engines/noid/systems/sound.md).

#pragma once

#include "audio/mixer.h"
#include "audio/pc_speaker.h"
#include "engines/noid/formats/speaker_sounds.h"
#include "engines/noid/game/command.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::audio {
class AdLibPlayer;
}

namespace reluva::noid {

struct GameData;

/** What plays the music. */
enum class MusicDevice { kAdLib, kSpeaker };

/** The game's sound. The speaker's is made as the game's time passes, so that it keeps to it. */
class GameSound {
public:
    /** Both have to outlast it. Without a mixer nothing is heard, but everything lasts as long. */
    GameSound(audio::Mixer *mixer, const GameData &data, MusicDevice device);
    ~GameSound();
    GameSound(const GameSound &) = delete;
    GameSound &operator=(const GameSound &) = delete;

    /** Turns something on or off, if that's what the player asks for. */
    void obey(Command command);
    /** Whether tones are heard. */
    bool tonesOn() const { return _tonesOn; }
    bool musicOn() const { return _musicOn; }

    /** Starts song `n` over; with the music off, only makes it the next one heard. */
    void play(int n);
    /** Stops the song where it is, or goes on with it if the music's on. */
    ///@{
    void holdMusic();
    void resumeMusic();
    ///@}

    /** Starts a tone on the speaker, or changes its pitch, in Hz; too low a one changes nothing. */
    void tone(int pitch);
    /** Stops whatever the speaker plays. A tune goes on with its next note. */
    void quiet();
    /** Starts a sampled sound; how long it lasts, in microseconds, which has to be the next time to pass. */
    int64_t sample(const SpeakerSound &sound);

    /** Lets time pass, in microseconds: call it as each wait begins. */
    void pass(int64_t micros);

private:
    void makeSpeaker(int64_t until, std::vector<int16_t> &out);
    void tick();
    void keepAhead(std::vector<int16_t> &samples);

    audio::Mixer *_mixer;
    const GameData &_data;
    MusicDevice _device;
    bool _musicOn = true;
    bool _tonesOn = true;
    bool _samplesOn = true;
    bool _clipped = false; // a tune's notes are cut to a tick

    std::shared_ptr<audio::AdLibPlayer> _song;
    audio::SoundHandle _songHandle = audio::kNoSound;

    // The tune, played by the PC's clock.
    const std::vector<audio::SpeakerNote> *_tune = nullptr;
    size_t _note = 0;
    int _untilNote = 0; // ticks
    bool _held = false;

    std::shared_ptr<audio::SoundStream> _stream; // the speaker's, a little ahead of what's heard
    audio::SoundHandle _streamHandle = audio::kNoSound;
    audio::PcSpeaker _speaker;
    const SpeakerSound *_sample = nullptr;
    size_t _bit = 0;       // of it, the next
    double _untilBit = 0;  // the timer's clocks
    int64_t _time = 0;     // microseconds
    int64_t _nextTick = 1; // of the PC's clock
};

} // namespace reluva::noid
