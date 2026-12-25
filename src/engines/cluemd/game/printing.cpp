// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/printing.h"

#include "common/save_replace.h"
#include "common/stream.h"
#include "engines/cluemd/game/game_data.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva::cluemd {

namespace {

constexpr size_t kWidth = 80;
constexpr const char *kFolder = "printed";

// The order of each kind of card in the notes (ds:2f9a, ds:2fa4, ds:2fac).
constexpr int kSuspectOrder[] = {0, 1, 2, 5, 7, 8, 6, 9, 3, 4};
constexpr int kWeaponOrder[] = {2, 0, 5, 6, 3, 7, 4, 1};
constexpr int kRoomOrder[] = {3, 7, 5, 4, 8, 1, 11, 2, 10, 0, 9, 6};

// Text put in a line of spaces, each at a column; what's after the last is left out.
std::string line(std::initializer_list<std::pair<size_t, std::string_view>> texts) {
    std::string out;
    for (const auto &[column, text] : texts) {
        if (text.empty())
            continue;
        out.resize(std::max(out.size(), column + text.size()), ' ');
        out.replace(column, text.size(), text);
    }
    return out + '\n';
}

std::string heading(const GameText &text, Message which) {
    std::string out = message(text, which);
    while (!out.empty() && uint8_t(out.back()) <= ' ') // it ends its line too
        out.pop_back();
    return out + '\n';
}

} // namespace

// 0a11:0055. The space on the right is for writing in.
std::string printedNotes(const GameText &text) {
    constexpr size_t kBoxesAt = 14;
    constexpr std::string_view kBoxes = "|_|_|_|_|_|";
    const std::string rule = std::string(kWidth, '-');
    const std::string shortRule = line({{0, std::string(kBoxesAt + kBoxes.size(), '-')}, {kWidth - 1, "|"}});

    std::string out;
    const auto part = [&](std::span<const int> order, const std::vector<std::string> &names) {
        for (const int i : order)
            out += line({{kBoxesAt, kBoxes}, {0, names[size_t(i)]}, {kWidth - 1, "|"}});
    };
    out += rule + '\n' + heading(text, Message::kPrintedSuspects) + rule + '\n';
    part(kSuspectOrder, text.suspects);
    out += shortRule + heading(text, Message::kPrintedWeapons) + shortRule;
    part(kWeaponOrder, text.weapons);
    out += shortRule + heading(text, Message::kPrintedRooms) + shortRule;
    part(kRoomOrder, text.rooms);
    return out + rule + '\n';
}

// 0a11:0347, which begins a new page with the heading again every 15 things said.
std::string printedGame(const GameText &text, const Match &match) {
    constexpr size_t kSecond = 24;
    constexpr size_t kThird = 50;
    if (match.history.empty())
        return {};
    const std::string rule = std::string(kWidth, '-') + '\n';
    std::string out = rule +
                      line({{0, message(text, Message::kSuggestor)},
                            {kSecond, message(text, Message::kSuggested)},
                            {kThird, message(text, Message::kPassedCards)}}) +
                      rule;
    for (const Said &said : match.history) {
        const std::string &typed = match.seats[said.who].name;
        const std::string player = typed.empty() ? "" : "(" + typed + ")";
        const std::string cards[] = {text.suspects[size_t(said.theory.suspect - kFirstSuspectCard)],
                                     text.rooms[size_t(said.theory.room - kFirstRoomCard)],
                                     text.weapons[size_t(said.theory.weapon - kFirstWeaponCard)]};
        std::vector<std::string> answered;
        for (int who = 0; who < kSuspects; ++who)
            if (said.answered[size_t(who)])
                answered.push_back(nameOf(text, match, who));
        answered.resize(std::size(cards));
        for (size_t i = 0; i < std::size(cards); ++i) {
            const std::string &first = i == 0 ? text.suspects[said.who] : i == 1 ? player : std::string();
            if (said.accusation)
                out += line({{0, first}, {kSecond, i ? "" : message(text, Message::kAccused)}, {kThird, cards[i]}});
            else
                out += line({{0, first}, {kSecond, cards[i]}, {kThird, answered[i]}});
        }
        out += '\n';
    }
    return out;
}

std::string storePrinted(const std::filesystem::path &folder, const std::string &name, const std::string &text) {
    if (folder.empty())
        return {};
    const std::vector<uint8_t> bytes(text.begin(), text.end());
    for (int n = 1;; ++n) {
        const std::string file = name + (n > 1 ? " " + std::to_string(n) : "") + ".txt";
        const std::filesystem::path path = folder / kFolder / file;
        std::error_code ec;
        if (std::filesystem::exists(std::filesystem::symlink_status(path, ec))) {
            std::vector<uint8_t> there;
            if (readFile(path, there) && there == bytes)
                return std::string(kFolder) + '/' + file;
            continue;
        }
        return replaceSaveFile(path, bytes) ? std::string(kFolder) + '/' + file : std::string();
    }
}

} // namespace reluva::cluemd
