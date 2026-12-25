// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/detection.h"
#include "engines/paganitzu/formats/font.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/formats/picture_library.h"
#include "engines/paganitzu/formats/pictures.h"
#include "engines/paganitzu/formats/program.h"
#include "engines/paganitzu/formats/rooms.h"

#include <filesystem>
#include <string_view>
#include <vector>

namespace reluva::paganitzu {

/** What a part is drawn with, on the display it was loaded for. */
struct Artwork {
    int part = 1; ///< 1 to 3.
    Display display = Display::kEga;
    Rooms rooms;
    std::vector<Surface> tiles;     ///< A room's.
    std::vector<Surface> digits;    ///< 0 to 9.
    std::vector<Surface> menuTiles; ///< The menu's two pictures, answers, and "Game over".
    /** The scenes' in the middle of play, column by column but for the dream's: empty for what a part hasn't. */
    ///@{
    std::vector<Surface> inscriptionTiles; ///< Part 1's: the stone that inscriptions are on.
    std::vector<Surface> faceTiles;        ///< Part 2's: the face that tells the hints,
    std::vector<Surface> mouthTiles;       ///< and beside it, with its mouths.
    std::vector<Surface> dreamTiles;
    std::vector<Surface> sceneTiles; ///< Part 2's, in its middle scene: flames, and Al's eyes. EGA alone has them.
    ///@}
    std::vector<Surface> otherTiles; ///< Part 3's: `tiles` as its other world has them.
    Font font;
    Messages messages;
    /** The programs' texts, empty for one that Reluva doesn't know their places in. */
    ///@{
    ProgramTexts program;
    TitleTexts titleTexts;
    EndingTexts endingTexts; ///< Part 3's, whose ending is a third program.
    ///@}
    PictureLibrary opening; ///< The logos and the story's backdrop.
    PictureLibrary title;   ///< The title, and the pages from its menu.
    PictureLibrary ending;

    /** The display's kind of a picture that `name` is EGA's of, in one of the libraries above; null if it isn't there. */
    const PictureLibrary::Entry *find(const PictureLibrary &library, std::string_view name) const;

    /** Fails for a file that's missing or can't be read, naming it. */
    Error load(const Part &part, const std::filesystem::path &dir, Display display = Display::kEga);
};

} // namespace reluva::paganitzu
