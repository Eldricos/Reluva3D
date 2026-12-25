// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/imuse.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/game_files.h"

#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * The music of the cut scenes: a scene starts one of CUTMUSE.TXT's
 * sequences, and the films' cues take it from place to place
 * (docs/engines/jedi/games/darkforces/systems/cut-scenes.md).
 */
class SceneMusic {
public:
    /** On a player it has to itself; both have to outlive it. */
    SceneMusic(const GameFiles &files, audio::ImusePlayer &player) : _files(files), _player(player) {}

    /** Reads the list of sequences; without it there is no music. */
    Error open();
    /** Starts a sequence, silent up to its first cue; the one there already goes on. */
    void setSequence(int number);
    /** Goes to one of the sequence's cues, from 1; 0 stops the music. */
    void cue(int number);

private:
    using Music = std::shared_ptr<const audio::MidiTracks>;

    Music find(const std::string &name) const;
    void change(const Music &to);

    const GameFiles &_files;
    audio::ImusePlayer &_player;
    std::vector<MusicSequence> _sequences;
    const MusicSequence *_sequence = nullptr;
    std::map<std::string, Music> _music; // the sequence's
    Music _playing;
    int _cue = 0;
    std::mt19937 _random;
};

} // namespace reluva::jedi
