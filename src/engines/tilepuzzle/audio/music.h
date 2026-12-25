// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_file.h"
#include "audio/midi_player.h"
#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/system.h"
#include "common/types.h"

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tilepuzzle {

/** What a tune's file ends in: MIDI files first, then recordings. */
std::span<const std::string_view> tuneEndings();

/** A tune read from its file: notes to be played, or a recording. */
struct Tune {
    std::shared_ptr<const audio::MidiFile> notes;
    std::shared_ptr<const audio::Sound> recording;
};
/** Reads a tune of any kind tuneEndings() has, told by its file's name and what's in it. */
Error loadTune(const std::filesystem::path &file, Tune &out);

/** The music: one tune at a time, over and over. */
class Music {
public:
    /**
     * @param mixer       Null for no music; outlives this otherwise.
     * @param folder      The game's.
     * @param instruments The player's own for MIDI files (settings::kMidiInstruments); empty for the FM synthesizer.
     */
    Music(System &sys, audio::Mixer *mixer, std::filesystem::path folder, std::filesystem::path instruments);
    /** Stops the tune. */
    ~Music();
    Music(const Music &) = delete;
    Music &operator=(const Music &) = delete;

    /**
     * Plays the file of that name from its start, and nothing for an empty
     * one or one that can't be played; the tune that's playing goes on if
     * it's asked for again.
     */
    void play(const std::string &file);
    /** Has the tune asked for last read and started afresh if its file has changed, or couldn't be played. */
    void refresh();
    /** Why the tune asked for last can't be played; empty if it can. */
    const std::string &problem() const { return _problem; }

private:
    // A tune kept for the next time it's asked for, unless its file has changed.
    struct Kept {
        std::string file;
        std::filesystem::file_time_type written;
        Tune tune;
    };
    const Tune *read(const std::string &file);
    const audio::MidiPlayer::MakeSynth &synth();

    System &_sys;
    audio::Mixer *_mixer;
    std::filesystem::path _folder;
    std::filesystem::path _instruments;
    audio::MidiPlayer::MakeSynth _makeSynth; // empty until there's a tune for it
    std::vector<Kept> _kept;                 // the last played first
    std::string _file;                       // asked for last
    bool _stale = false;                     // it's to be played afresh
    std::string _problem;
    audio::SoundHandle _playing = audio::kNoSound;
};

} // namespace reluva::tilepuzzle
