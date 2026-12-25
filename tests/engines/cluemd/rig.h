// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the tests of the screens share: a stage on a made-up install, whose
// letters can be read back off the screen.

#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/ui/stage.h"
#include "tests/engines/cluemd/install.h"
#include "tests/engines/cluemd/pressing.h"
#include "tests/support/test.h"

#include <map>
#include <string>

namespace reluva::test {

/** The game's data and a stage of its own, for one case. */
struct Rig {
    explicit Rig(const std::filesystem::path &tmp, const std::map<std::string, std::string> &settings = {},
                 cluemd::Display display = cluemd::Display::kEga)
        : stage(system, loaded(tmp, display), settings) {}

    const cluemd::GameData &loaded(const std::filesystem::path &tmp, cluemd::Display display) {
        makeCluemd(tmp);
        if (const Error err = cluemd::loadGame(tmp, display, data))
            fail(err.message);
        return data;
    }

    PressingSystem system;
    cluemd::GameData data;
    cluemd::Stage stage;
};

/** What's written from a cell on: install.h's font has each letter's code in its top line. */
inline std::string read(const Surface &screen, int column, int row, int length) {
    std::string out;
    for (int i = 0; i < length; ++i) {
        int c = 0;
        for (int x = 0; x < cluemd::kLetterSize; ++x)
            c = c << 1 | (screen.row(row * cluemd::kLetterSize)[(column + i) * cluemd::kLetterSize + x] != 0);
        out += char(c);
    }
    return out;
}

/** A step that checks what's written on the screen. */
inline Step reads(int column, int row, const std::string &text) {
    return {[=](const Surface &shown) {
        const std::string found = read(shown, column, row, int(text.size()));
        if (found != text)
            fail("\"" + found + "\" instead of \"" + text + "\"");
    }};
}

/** A step that checks that something is written on the screen, wherever it is. */
inline Step shows(const std::string &text) {
    return {[=](const Surface &shown) {
        for (int row = 0; row < cluemd::kRows; ++row)
            if (read(shown, 0, row, cluemd::kColumns).find(text) != std::string::npos)
                return;
        fail("\"" + text + "\" isn't on the screen");
    }};
}

} // namespace reluva::test
