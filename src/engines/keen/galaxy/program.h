// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What episodes 4 and 5 keep in their programs: where everything is in
// their other files, and what each tile does. See
// docs/engines/keen/formats/galaxy-program.md.

#include "common/types.h"
#include "engines/keen/galaxy/huffman.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::keen::galaxy {

/** What a chunk of EGAGRAPH after the tiles holds. */
enum class ExtraKind { kText, kLetters, kDosScreen, kStars, kDemo };

/** Which chunks of EGAGRAPH hold what: the same in every copy of a release. */
struct GraphicsLayout {
    size_t chunks = 0;
    size_t glyphs = 0;      ///< The chunk of all 8x8 tiles; the masked ones are in the next.
    size_t tiles = 0;       ///< The first 16x16 tile's chunk: one to a tile from here on.
    size_t tileCount = 0;   ///< Then come the masked ones.
    size_t maskedCount = 0; ///< Then everything in `extras`.
    std::vector<ExtraKind> extras;
    size_t frame = 0; ///< The first of five pictures round a page of text: top, left, right and two bottoms.
};

/** What a tile of the back layer does. */
struct BackTile {
    uint8_t ticks = 0; ///< How long it stays before the next one, in 70ths of a second; 0 for ever.
    int8_t next = 0;   ///< Which tile comes then, counted from it.
};

/** What a tile of the front layer does. */
struct FrontTile {
    // How each side stops or carries who comes at it: 0 not at all, 1 flat, more for slopes.
    uint8_t top = 0;
    uint8_t right = 0;
    uint8_t bottom = 0;
    uint8_t left = 0;
    int8_t next = 0;       ///< As BackTile's.
    uint8_t behaviour = 0; ///< What it is to who touches it; its top bit has it drawn before all that moves.
    uint8_t ticks = 0;     ///< As BackTile's.
};

/** A program unpacked, and what Reluva reads from it. */
class Program {
public:
    /** Unpacks one; fails if it isn't the release Reluva knows of that episode. */
    Error load(std::span<const uint8_t> file, int episode);

    /** Which of EGAGRAPH's chunks are what. */
    const GraphicsLayout &layout() const { return _layout; }
    /** Where each chunk starts in its file, and the last one ends. */
    ///@{
    const std::vector<uint32_t> &graphicsOffsets() const { return _graphicsOffsets; }
    const std::vector<uint32_t> &audioOffsets() const { return _audioOffsets; }
    ///@}
    /** What the two files are packed with. */
    ///@{
    const Dictionary &graphicsDictionary() const { return _graphicsDictionary; }
    const Dictionary &audioDictionary() const { return _audioDictionary; }
    ///@}
    /** GAMEMAPS' mark for a run, and where each level's header is in it (0 for a number without one). */
    ///@{
    uint16_t mapMark() const { return _mapMark; }
    const std::vector<uint32_t> &mapOffsets() const { return _mapOffsets; }
    ///@}
    /** How many sounds AUDIO has of each kind. */
    size_t sounds() const { return _sounds; }
    /** Each tile's, in the order of the layers' tiles. */
    ///@{
    const std::vector<BackTile> &backTiles() const { return _backTiles; }
    const std::vector<FrontTile> &frontTiles() const { return _frontTiles; }
    ///@}
    /** The text screen it starts with: 25 rows of 80 characters, each with its colours. */
    std::span<const uint8_t> startScreen() const { return _startScreen; }

private:
    std::vector<uint8_t> _image;
    GraphicsLayout _layout;
    std::vector<uint32_t> _graphicsOffsets;
    std::vector<uint32_t> _audioOffsets;
    Dictionary _graphicsDictionary;
    Dictionary _audioDictionary;
    uint16_t _mapMark = 0;
    std::vector<uint32_t> _mapOffsets;
    size_t _sounds = 0;
    std::vector<BackTile> _backTiles;
    std::vector<FrontTile> _frontTiles;
    std::span<const uint8_t> _startScreen;
};

} // namespace reluva::keen::galaxy
