// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/imuse.h"
#include "audio/mixer.h"
#include "audio/stream.h"
#include "engines/gamepp/game_files.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

namespace reluva::gamepp {

class SettingsCommands;

/** Plays another stream, louder and softer over a time. */
class FadingStream : public audio::Stream {
public:
    /** It starts silent, for fadeTo to bring in. */
    explicit FadingStream(std::shared_ptr<audio::Stream> stream) : _stream(std::move(stream)) {}

    /** How loud it is to get, 0 to 1, and in how long. Once it's silent again it has ended. */
    void fadeTo(float volume, uint32_t milliseconds);

    int read(int16_t *out, int samples) override;
    bool stereo() const override { return _stream->stereo(); }
    int rate() const override { return _stream->rate(); }
    bool ended() const override;

private:
    std::shared_ptr<audio::Stream> _stream;
    mutable std::mutex _mutex;
    float _from = 0;
    float _to = 0;
    size_t _length = 0; ///< Of the fade, in frames.
    size_t _done = 0;
    bool _started = false;
};

/**
 * The scripts' commands for the music (docs/engines/gamepp/systems/music.md):
 * they say what's happening in the game by a number, and each has its piece.
 */
class MusicCommands {
public:
    /** What a state's number does to the music. */
    enum class Change {
        kNothing, ///< What's playing goes on.
        kSilence,
        kPiece,
    };
    struct State {
        Change change = Change::kNothing;
        std::string_view piece; ///< Its file's name, without the extension.
    };

    /** Gives them to the machine, which this and the others have to outlast. */
    MusicCommands(ScriptMachine &machine, const GameFiles &files, const SettingsCommands &settings);

    /** What to play on; nullptr for nothing. It has to outlast this, or be taken away again. */
    void setMixer(audio::Mixer *mixer);

    /** The music of a state; a number that isn't one is silence. */
    static State stateOf(uint32_t number);

    /** What's to be played, for a new one that has no mixer yet. */
    void keep(Snapshot &s) { s(_state); }

private:
    void enter(uint32_t number);
    void change(const State &state);
    void leave(uint32_t milliseconds);
    int volume() const;

    const GameFiles &_files;
    const SettingsCommands &_settings;
    audio::Mixer *_mixer = nullptr;
    uint32_t _state = kNoMusic;
    std::string _piece; ///< Playing, or fading out.
    std::shared_ptr<audio::ImuseStream> _music;
    std::shared_ptr<FadingStream> _fading;
    audio::SoundHandle _handle = audio::kNoSound;

    static constexpr uint32_t kNoMusic = 1000;
};

} // namespace reluva::gamepp
