// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/agi/game/own_texts.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/zip.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace reluva::agi {

namespace {

// Interpreter 2.915's agidata.ovl, and where in it the texts are (0x24c, 0x8970).
constexpr uint32_t kChecksum = 0x5745a47b;
constexpr size_t kQuit = 0x5e3;
constexpr size_t kChooseSave = 0x190c;
constexpr size_t kReplaceSave = 0x187a;

} // namespace

OwnTexts readOwnTexts(const std::filesystem::path &dir) {
    const auto path = fs::findFile(dir, "agidata.ovl");
    std::vector<uint8_t> file;
    if (!path || !readFile(*path, file) || crc32(file.data(), file.size()) != kChecksum)
        return {
            "Enter: leave the game.\nEsc: keep playing.",
            "Which game do you want?\nUp and down arrows: choose.\nEnter: play it.  Esc: none of them.",
            "There's no room for another game.\nUp and down arrows: choose one.\nEnter: save over it.  Esc: don't."};
    const auto textAt = [&](size_t offset) {
        const auto start = file.begin() + ptrdiff_t(offset);
        return std::string(start, std::find(start, file.end(), uint8_t(0)));
    };
    return {textAt(kQuit), textAt(kChooseSave), textAt(kReplaceSave)};
}

} // namespace reluva::agi
