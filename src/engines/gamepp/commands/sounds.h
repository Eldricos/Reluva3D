// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "engines/gamepp/game_files.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"
#include "engines/gamepp/world/sound_environment.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace reluva::gamepp {

class SettingsCommands;

/**
 * The scripts' commands for sound effects and speech
 * (docs/engines/gamepp/systems/sound.md). With nothing to play them on,
 * each still lasts as long as it would.
 */
class SoundCommands {
public:
    /** Gives them to the machine, which this and the others have to outlast. */
    SoundCommands(ScriptMachine &machine, const GameFiles &files, const SettingsCommands &settings);

    /** What to play on; nullptr for nothing. It has to outlast this, or be taken away again. */
    void setMixer(audio::Mixer *mixer) { _mixer = mixer; }
    const SoundEnvironment &environment() const { return _environment; }

    void keep(Snapshot &s) { s(_environment, _fadeDistance); }

private:
    using Kind = SoundEnvironment::Kind;
    struct Played {
        std::shared_ptr<const audio::Sound> sound; ///< nullptr for one that isn't there.
        audio::SoundHandle handle = audio::kNoSound;
    };

    void addDirect();
    void addEnvironment();
    void addSpeech();
    std::string fileAt(const ScriptCall &call, size_t word) const;
    std::shared_ptr<const audio::Sound> effect(const std::string &file);
    Played play(Kind kind, const std::string &file, bool loops, float volume, float pan);
    void stopEffect(const std::string &file);
    /** Frames since the start, through pauses too. */
    uint64_t frame() const;
    std::string subtitle() const;

    ScriptMachine &_machine;
    const GameFiles &_files;
    const SettingsCommands &_settings;
    audio::Mixer *_mixer = nullptr;
    SoundEnvironment _environment;
    float _fadeDistance = 10000; ///< Where a sound played at a place is no longer heard.
    std::map<std::string, std::shared_ptr<const audio::Sound>> _effects; ///< nullptr for one that isn't there.
    std::multimap<std::string, audio::SoundHandle> _playing;             ///< Those a script can stop by their file.
    audio::SoundHandle _speech = audio::kNoSound;
    std::map<std::string, std::string> _subtitles; ///< By a file's name in capitals, without its extension.
};

} // namespace reluva::gamepp
