// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::platformer {

/** One instrument's part of a tune, in a short notation (sample/music.cpp says how it reads). */
struct MusicPart {
    int channel = 0; // 9 for drums
    int program = 0; // the General MIDI instrument, from 0
    int velocity = 96;
    std::string notes;
};

/** A tune: its parts, all as long as each other or looping within the longest. */
struct Tune {
    int tempo = 120; // quarter notes a minute
    std::vector<MusicPart> parts;
};

/**
 * Writes a tune as a standard MIDI file of one track, for the game's
 * music/ folder.
 * @return An empty vector when a part can't be read; `error` then says why.
 */
std::vector<uint8_t> writeMidi(const Tune &tune, std::string *error = nullptr);

/** The sample game's tunes, the engine's own: "title", "map", "meadow" and "caves". */
Tune sampleTune(const std::string &name);

} // namespace reluva::platformer
