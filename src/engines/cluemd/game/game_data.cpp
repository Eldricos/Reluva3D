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

Error loadProgramData(const std::filesystem::path &dir, Display display, ProgramData &out) {
    return load(dir, display == Display::kEga ? kProgram : kCgaProgram,
                [&](const auto &bytes) { return readProgramData(bytes, display, out); });
}

Error loadGame(const std::filesystem::path &dir, Display display, GameData &out) {
    out.display = display;
    if (Error err = loadPictures(dir, display, out.pictures))
        return err;
    if (Error err = loadFont(dir, out.font))
        return err;
    if (Error err = loadProgramData(dir, display, out.program))
        return err;
    if (out.program.text.messages.size() != kMessages)
        return Error::fail(std::string(display == Display::kEga ? kProgram : kCgaProgram) +
                           ": Its messages aren't the ones Reluva knows");
    return Error::success();
}

const std::string &message(const GameText &text, Message which) {
    return text.messages[size_t(which)];
}

} // namespace reluva::cluemd
