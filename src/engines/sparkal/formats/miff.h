// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::sparkal {

/** A chunk of a MIFF file: its tag, as the program spells it (`CITY`), and what follows its header. */
struct MiffChunk {
    std::string tag;
    std::vector<uint8_t> data;
};

/**
 * Maxis's chunked files, named `MIFF` at their start: the game's
 * scenarios (`.scn`) and cars (`.car`), a header naming what the file
 * is, then tagged chunks one after the other
 * (docs/engines/sparkal/games/streets/formats/miff.md).
 */
class MiffFile {
public:
    /** Reads a MIFF file. */
    Error open(const std::filesystem::path &path);
    /** Reads a file from its bytes; its chunks must fill it to the length its header gives. */
    Error read(const std::vector<uint8_t> &bytes);

    /** What the file is, by its header's two tags: `SCED` and `STSC` for a scenario, `STSC` and `SCAR` for a car. */
    ///@{
    const std::string &family() const { return _family; }
    const std::string &kind() const { return _kind; }
    ///@}
    /** Every chunk, in the file's order. */
    const std::vector<MiffChunk> &chunks() const { return _chunks; }
    /** The first chunk tagged `tag`, or null. */
    const MiffChunk *chunk(std::string_view tag) const;
    /** The first `tag` chunk's number, when it's 4 bytes. */
    std::optional<int32_t> number(std::string_view tag) const;
    /** The first `tag` chunk's text, up to its first 0, as UTF-8 from Windows-1252; empty if there's none. */
    std::string text(std::string_view tag) const;

private:
    std::string _family;
    std::string _kind;
    std::vector<MiffChunk> _chunks;
};

/** A tag as the program spells it, from its four bytes in a file, which hold it the other way round. */
std::string miffTag(const uint8_t *bytes);

} // namespace reluva::sparkal
