// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game_data.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <iterator>
#include <string>

namespace reluva::wof {

namespace {

// `all`'s pictures shared out among the rounds, which follow each other in the file.
std::array<std::vector<Surface>, kRounds> byRound(std::vector<Surface> &&all) {
    std::array<std::vector<Surface>, kRounds> rounds;
    const auto each = std::ptrdiff_t(all.size() / rounds.size());
    auto from = std::make_move_iterator(all.begin());
    for (std::vector<Surface> &round : rounds) {
        round.assign(from, from + each);
        from += each;
    }
    return rounds;
}

} // namespace

Error GameData::open(const std::filesystem::path &folder) {
    std::vector<uint8_t> bytes;
    // Reads a file for `use`, and puts its name before what `use` says is wrong.
    const auto with = [&](const char *name, const auto &use) {
        const auto path = fs::findFile(folder, name);
        if (!path || !readFile(*path, bytes))
            return Error::fail(std::string(name) + (path ? " can't be read" : " is missing"));
        const Error e = use();
        return e ? Error::fail(std::string(name) + ": " + e.message) : e;
    };
    std::vector<Surface> pictures;

    if (Error e = with("MENU.EXE", [&] { return readProgram(bytes, program); }))
        return e;
    if (Error e = with("WHEELS.DAT", [&] { return readPictures(bytes, kRounds * kWheelPictures, 72, 72, pictures); }))
        return e;
    wheels = byRound(std::move(pictures));
    if (Error e = with("VALUES.DAT", [&] { return readPictures(bytes, kRounds * kWedges, 20, 75, pictures); }))
        return e;
    wedges = byRound(std::move(pictures));
    // A round's are in the file from its last to its first (0x0efc).
    for (std::vector<Surface> &round : wedges)
        std::reverse(round.begin(), round.end());
    if (Error e = with("CHAMPS.DAT", [&] { return readPictures(bytes, 1, 320, 32, pictures); }))
        return e;
    championsHeading = std::move(pictures[0]);
    if (Error e = with("GIRL.DAT", [&] { return readHostess(bytes, program.hostess, hostess); }))
        return e;
    if (Error e = with("ANSWERS.DAT", [&] {
            if (Error bad = puzzles.parse(bytes))
                return bad;
            const int damaged = puzzles.firstDamaged(program.rowKeys);
            return damaged < 0 ? Error::success() : Error::fail("Puzzle " + std::to_string(damaged) + " is damaged");
        }))
        return e;
    champions.clear();
    if (!fs::findFile(folder, "CLIST.DAT"))
        return Error::success();
    return with("CLIST.DAT", [&] { return readChampions(bytes, champions); });
}

} // namespace reluva::wof
