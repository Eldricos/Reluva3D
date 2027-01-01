// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/stream.h"
#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/script/machine.h"
#include "image/image.h"
#include "video/sanm.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::gamepp {

class SettingsCommands;

/**
 * The scripts' commands for the cut scenes
 * (docs/engines/gamepp/systems/cut-scenes.md): one plays over the whole
 * screen while the scripts go on, and ask whether it still does.
 */
class MovieCommands {
public:
    /** Reads a movie by its file's name. */
    using Read = std::function<Error(const std::string &name, std::vector<uint8_t> &data)>;

    /** Gives them to the machine, which this and the settings have to outlast. */
    MovieCommands(ScriptMachine &machine, Read read, const SettingsCommands &settings);

    /** Until it's told to show them, each is over at once. */
    void setShown(bool shown) { _isShown = shown; }
    bool isShown() const { return _isShown; }
    /** What to play their sound on; nullptr for nothing. It has to outlast this, or be taken away again. */
    void setMixer(audio::Mixer *mixer);
    /** One step's time has gone by. */
    void step();

    bool isPlaying() const { return _movie != nullptr; }
    /** The movie's picture, as a view that fills the screen; while one plays. */
    SceneView view() const;

private:
    void play(const std::string &name);
    void stop();
    void nextFrame();

    Read _read;
    const SettingsCommands &_settings;
    bool _isShown = false;
    audio::Mixer *_mixer = nullptr;
    float _guard = 0; ///< How much of the picture's height is black, in hundredths: half above, half below.
    std::unique_ptr<sanm::Decoder> _movie;
    std::shared_ptr<const image::Image> _picture;
    uint64_t _micros = 0; ///< Since it began.
    std::shared_ptr<audio::QueuingStream> _sound;
    uint64_t _queued = 0; ///< Of the sound, in samples.
    audio::SoundHandle _handle = audio::kNoSound;
};

} // namespace reluva::gamepp
