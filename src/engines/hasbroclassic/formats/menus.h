// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::hasbroclassic {

// The game's menus: docs/engines/hasbroclassic/games/classiccard/formats/mnu.md.

/** A part of a menu: a button, a text, a place for cards. */
struct MenuPart {
    int id = 0;
    int type = 0;
    int font = 0; // from 1, by the script's fonts; an animation's speed
    bool active = false;
    std::vector<int> pictures; // as it is, then its other states; -1 for none
    int share = 0;             // for one with no picture: the picture whose place it takes
    int sound = 0;
    std::string text;
};

struct Menu {
    std::string file; // the .inc file it's in
    int id = 0;
    int area = 0; // which of the files of pictures loaded its pictures are in, from 0
    int type = 0;
    int picture = -1; // its background, or none
    std::string text;
    std::vector<MenuPart> parts;
};

struct MenuScript {
    std::vector<std::string> pictureFiles; // each area's to begin with
    std::vector<std::string> fonts;
    std::vector<Menu> menus;
};

/**
 * Reads the script the program starts from (ClassicCard.mnu).
 * @param include Gives the text of a file that it takes in; false if it isn't there.
 */
Error readMenuScript(std::string_view text,
                     const std::function<bool(const std::string &name, std::string &text)> &include, MenuScript &out);

/**
 * The file in Menu/ that `menu`'s pictures are in once the program shows
 * it, as its code loads them; empty if that isn't known.
 */
std::string menuPictureFile(const Menu &menu);

} // namespace reluva::hasbroclassic
