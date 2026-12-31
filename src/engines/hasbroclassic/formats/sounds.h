// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "audio/wav.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::hasbroclassic {

/** A sound that classic.ds names. */
struct SoundEntry {
    std::string name;      // "cardflip.wav"
    bool separate = false; // in a file of its own, in a Wav folder
    size_t offset = 0;     // in classic.ds, as is its size; neither for a separate one
    size_t size = 0;
    audio::WavFormat format;
};

/** The sound effects' file: docs/engines/hasbroclassic/games/classiccard/formats/ds.md. */
class SoundBank {
public:
    /** Reads the entries; on an error it has none. */
    Error open(std::vector<uint8_t> data);
    const std::vector<SoundEntry> &sounds() const { return _sounds; }
    /** Unpacks sound `index`; an error for a separate one. */
    Error decode(size_t index, audio::Sound &out) const;

private:
    std::vector<uint8_t> _data;
    std::vector<SoundEntry> _sounds;
};

} // namespace reluva::hasbroclassic
