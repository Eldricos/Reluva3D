// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/game_data.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/cluemd/detection.h"

#include <cstdint>
#include <string>

namespace reluva::cluemd {

namespace {

// Reads a file of the game's with `read`, which is given its bytes.
template<typename Read>
Error load(const std::filesystem::path &dir, const std::string &name, Read read) {
    const auto path = fs::findFile(dir, name);
    if (!path)
        return Error::fail(name + " is missing");
    std::vector<uint8_t> bytes;
    if (!readFile(*path, bytes))
        return Error::fail(name + " can't be read");
    if (const Error err = read(bytes))
        return Error::fail(name + ": " + err.message);
    return Error::success();
}

} // namespace

const char *screenName(Screen screen) {
    constexpr const char *kNames[kScreens] = {"TITLE", "ALIVE", "DEAD", "BOARD"};
    return kNames[screen];
}

Error loadPictures(const std::filesystem::path &dir, Display display, Pictures &out) {
    const std::string extension = display == Display::kEga ? ".EGA" : ".CGA";
    for (int i = 0; i < kScreens; ++i) {
        const auto read = [&](const auto &bytes) { return readScreen(bytes, display, out.screens[size_t(i)]); };
        if (Error err = load(dir, screenName(Screen(i)) + extension, read))
            return err;
    }
    if (Error err =
            load(dir, "CARDS" + extension, [&](const auto &bytes) { return readCards(bytes, display, out.cards); }))
        return err;
    return load(dir, "SPRITES" + extension,
                [&](const auto &bytes) { return readFigures(bytes, display, out.figures); });
}

Error loadFont(const std::filesystem::path &dir, std::vector<Surface> &out) {
    return load(dir, "CHARSET", [&](const auto &bytes) { return readFont(bytes, out); });
}

Error loadProgramData(const std::filesystem::path &dir, GameText &text, Board &board) {
    return load(dir, kProgram, [&](const auto &bytes) { return readProgramData(bytes, text, board); });
}

} // namespace reluva::cluemd
