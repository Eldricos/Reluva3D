// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/euts/euts.h"

namespace reluva::awe::euts {

const GameInfo &game() {
    static const GameInfo kGame{
        .id = "euts",
        // interface.txt's "title" row, read by 0x4017c0 for WinMain's
        // CreateWindowExW (0x401a13), as Orient Express's.
        .title = "Agatha Christie - Evil Under the Sun",
        .titleFromInterface = true,
        // Built with `reluva --hash`: the executable and the item list.
        .variants = {{"euts",
                      "Agatha Christie: Evil Under the Sun",
                      "en",
                      "windows",
                      {{"euts.exe", "a4ac241b22912d9c98a466f5d80527a6", 679936},
                       {"Text/itemlist.txt", "b4285812e7bd55092ef241dd1c6eba7e", 17516}}}},
        .fallback = {{"euts",
                      "Agatha Christie: Evil Under the Sun (unknown release)",
                      "",
                      "windows",
                      {{"euts.exe", "", -1}, {"Text/itemlist.txt", "", -1}, {"granny2.dll", "", -1}}}},
        .playable = false, // its scenes aren't read yet (docs/engines/awe/games/euts/PLAN.md)
        // Setup's typical install, as the other two games': the game, and
        // euts.exe, readme.txt and ac.ico beside it (disc 1's data1.hdr).
        .setupGroups = {"Program Executable Files", "Txt Files"},
        // Its window's client area (0x401a13: 0x400 by 0x300).
        .width = 1024,
        .height = 768,
        .granny = GrannyVersion::k27,
        .animationDigits = 2,
        // The rest as Orient Express's, to be compared in phase 3
        // (docs/engines/awe/games/euts/PLAN.md).
        .dialogue = {},
        .talk = {},
        .lighting = {},
        .fonts = {},
        .dialogueBox = {},
        .saves = {},
        .flow = {},
        .options = {},
        .yesNo = {},
        .inventory = {},
        .safe = {},
        // euts.exe's path-finder is compared in phase 3; till then no exe.
        .exe = nullptr,
        .pathFinder = {},
    };
    return kGame;
}

} // namespace reluva::awe::euts
