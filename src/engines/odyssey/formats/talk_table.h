// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

/** A string entry's flags. */
///@{
constexpr uint32_t kTLKTextPresent = 0x1;        // BioWare's TEXT_PRESENT
constexpr uint32_t kTLKSoundPresent = 0x2;       // SND_PRESENT
constexpr uint32_t kTLKSoundLengthPresent = 0x4; // SNDLENGTH_PRESENT
constexpr uint32_t kTLKMissing = 0x8000;         // the program takes the entry as not there
///@}

/** The string reference that means none. */
constexpr uint32_t kNoStrRef = 0xffffffff;

/**
 * A talk table (`dialog.tlk`), version `V3.0`, as
 * docs/engines/odyssey/games/kotor/formats/tlk.md describes. It keeps the
 * whole file, and reads an entry when asked for it.
 */
class TalkTable {
public:
    /** One string's entry, as stored. Its text is good until the table is loaded again or goes. */
    struct Entry {
        uint32_t flags = 0;
        std::string sound;           // a resref, "" for none
        uint32_t volumeVariance = 0; // 0 in all the game's, and unused (BioWare's document)
        uint32_t pitchVariance = 0;  // likewise
        float soundLength = 0.0f;    // seconds
        std::string_view text;       // the bytes as stored, tokens and line feeds in them
    };

    /** A string as the game fetches one by its reference. Its text is good until the table is loaded again or goes. */
    struct String {
        std::string_view text;
        std::string sound; // a resref, "" for none
        float soundLength = 0.0f;
        bool found = false; // whether the program's fetch reports it found; true for kNoStrRef
    };

    /**
     * Reads a table from its bytes, which it keeps, or from a file. Every
     * entry is checked, its text inside the file.
     * @return An error naming what doesn't read; the table is then left empty.
     */
    ///@{
    Error load(std::vector<uint8_t> bytes);
    Error open(const std::filesystem::path &path);
    ///@}

    /** The language its header gives: 0 for English, in BioWare's list. */
    uint32_t language() const { return _language; }
    /** How many strings it has. */
    uint32_t size() const { return _count; }

    /** The entry for a string; `index` must be below size(). */
    Entry entry(uint32_t index) const;

    /**
     * A string as the program fetches one: by its reference's low 24 bits,
     * with its text, sound and length only where its flags say so. A string
     * past the end, or flagged kTLKMissing, is empty and not found;
     * kNoStrRef is empty and found.
     */
    String fetch(uint32_t strref) const;

private:
    void clear();

    std::vector<uint8_t> _bytes;
    uint32_t _language = 0;
    uint32_t _count = 0;
    uint32_t _textAt = 0; // where the text starts, which each entry's offset is from
};

} // namespace reluva::odyssey
