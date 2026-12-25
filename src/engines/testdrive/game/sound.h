// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the game has the PC's speaker play:
// docs/engines/testdrive/systems/sound.md.

#include "audio/pc_speaker.h"
#include "engines/testdrive/formats/tunes.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/tune_player.h"
#include "engines/testdrive/game_data.h"

#include <cstdint>

namespace reluva::testdrive {

/** The game's sound, a tick at a time: one of its tunes, or a drive's noises. */
class Sound {
public:
    /** The screens with a tune of their own. */
    enum class Screen : uint8_t { kIntro, kCars, kName, kGasStation };

    /** `data` has to outlive this. */
    explicit Sound(const GameData &data);

    /** That screen's tune, from its start. */
    void playTune(Screen screen);
    /** At the end of the note that's playing. */
    void stopTune() { _player.stop(); }

    /** The engine and the tyres are heard by turns, from here on. */
    void startDriving(const DrivingState &state);
    /** What they're to sound like now: once a tick. */
    void follow(const DrivingState &state);
    /** The radar detector's. */
    void beep() { _player.play(_beep); }
    /** At the end of the note that's playing. */
    void stopDriving() { _player.stopBoth(); }
    /** At once. */
    void cut() { _player.cut(); }

    void setOn(bool isOn) { _player.setOn(isOn); }
    void setPaused(bool isPaused) { _isPaused = isPaused; }

    /** What the speaker is given for the next tick. */
    audio::SpeakerTone tick();

private:
    const GameData &_data;
    const Tune _driving;
    const Tune _beep;
    TunePlayer _player;
    bool _isPaused = false;
};

} // namespace reluva::testdrive
