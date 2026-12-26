// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/adlib_song.h"
#include "common/types.h"
#include "engines/noid/formats/picture.h"
#include "engines/noid/formats/program.h"
#include "engines/noid/formats/speaker_sounds.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::noid {

/** The pictures of a `.XYZ` file. */
struct PictureFile {
    std::string name;
    std::vector<Picture> pictures;
};

/** Everything in the game's files, read and unpacked. */
struct GameData {
    Card card = Card::kEga; ///< What the pictures and sprites are for.
    std::vector<PictureFile> pictures;
    std::vector<Sprite> player; ///< MAN.XXZ
    std::vector<Sprite> noids;  ///< NOID.XXZ
    std::vector<audio::AdLibInstrument> instruments;
    std::vector<audio::AdLibSong> songs;
    std::vector<SpeakerSound> effects; ///< SOUNDS.SND
    std::vector<SpeakerSound> laughs;  ///< LAUGH2
    ProgramTables tables;

    /** A picture by its file and its place there; null if there's no such. */
    const Picture *picture(const std::string &file, int index = 0) const;
};

/**
 * Reads version 1.1's files in `dir`, whatever the case of their names.
 * Fails, naming the file, at the first that's missing or can't be read.
 */
Error loadGameData(const std::filesystem::path &dir, GameData &out);
/** Has all its pictures and sprites, which are for the EGA, for another card. */
void drawFor(GameData &data, Card card);

/** A floor as it's first shown: its picture, doors, furniture and keys. */
Picture drawFloor(const GameData &data, int floor);
/** The same with other doors shut; the one that's locked is like any other. */
Picture drawFloor(const GameData &data, int floor, const Doors &doors);
/** Parts of it by themselves, which the game draws again over whoever passes behind them. */
///@{
void drawDoors(Picture &screen, const GameData &data, int floor, const Doors &doors);
void drawFurniture(Picture &screen, const GameData &data, int floor);
///@}

} // namespace reluva::noid
