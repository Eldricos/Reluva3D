// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/scores.h"

#include "common/bytes.h"
#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/saves.h"
#include "engines/keen/galaxy/world.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

// Where the program has the parts of each.
constexpr size_t kEntrySize = 64;
constexpr size_t kScore = 58;
constexpr size_t kRescued = 62;
constexpr size_t kLongestName = 57;

// On the screen, in pixels.
constexpr int kNameWidth = 0x70;
constexpr int kPictures = 0x98;
int lineOf(const ScorePlaces &places, size_t place) {
    constexpr int kApart = 16;
    return places.top + int(place) * kApart;
}

} // namespace

size_t Scores::placeOf(const Entry &entry) const {
    const auto isBetter = [&](const Entry &other) {
        return std::tie(entry.score, entry.rescued) > std::tie(other.score, other.rescued);
    };
    return size_t(std::ranges::find_if(entries, isBetter) - entries.begin());
}

void Scores::insert(size_t place, Entry entry) {
    std::shift_right(entries.begin() + ptrdiff_t(place), entries.end(), 1);
    entries[place] = std::move(entry);
}

std::array<uint8_t, Scores::kSize> Scores::save() const {
    std::array<uint8_t, kSize> bytes{};
    for (size_t i = 0; i < kCount; ++i) {
        const Entry &entry = entries[i];
        uint8_t *at = &bytes[i * kEntrySize];
        std::copy_n(entry.name.begin(), std::min(entry.name.size(), kLongestName), at);
        writeLE32(at + kScore, uint32_t(entry.score));
        writeLE16(at + kRescued, entry.rescued);
    }
    return bytes;
}

Scores Scores::load(std::span<const uint8_t> bytes) {
    Scores scores;
    for (size_t i = 0; i < kCount; ++i) {
        const std::span<const uint8_t> at = bytes.subspan(i * kEntrySize, kEntrySize);
        const auto name = at.first(kScore);
        scores.entries[i] = {std::string(name.begin(), std::ranges::find(name, uint8_t(0))),
                             int32_t(readLE32(&at[kScore])), readLE16(&at[kRescued])};
    }
    return scores;
}

void drawScores(const Game &game, Canvas &canvas) {
    // The font's own digits for them, all as wide.
    constexpr int kFirstDigit = '0' + 0x51;
    constexpr int kFace = 0x47;
    constexpr int kFaceWidth = 8;
    const ScorePlaces &places = game.episode.screens.scores;
    canvas.setColor(places.color);
    for (size_t i = 0; i < Scores::kCount; ++i) {
        const Scores::Entry &entry = game.scores.entries[i];
        const int y = lineOf(places, i);
        canvas.write(places.left, y, entry.name);
        for (int face = 0; places.showsRescued && face < entry.rescued; ++face)
            canvas.glyph(kFace, kPictures + face * kFaceWidth, y + 1);
        std::string digits = std::to_string(entry.score);
        for (char &digit : digits)
            digit = char(uint8_t(digit - '0' + kFirstDigit));
        canvas.write(places.right - canvas.measure(digits).width, y, digits);
    }
}

void enterScore(Game &game) {
    const ScorePlaces &places = game.episode.screens.scores;
    const Scores::Entry entry = {"", game.progress.score, uint16_t(game.progress.rescued)};
    const size_t place = game.scores.placeOf(entry);
    if (place == Scores::kCount)
        return;
    game.scores.insert(place, entry);
    game.showsScores = true;
    game.console.fadeOut();
    World(game, game.map(places.level)).showStill();
    Canvas canvas(game.console, game.data.graphics, game.page);
    game.console.fadeIn();
    canvas.setColor(places.color);
    const Canvas::Limits limits = {.characters = kLongestName, .width = kNameWidth};
    if (const auto name = canvas.type(places.left, lineOf(places, place), "", limits))
        game.scores.entries[place].name = *name;
    game.showsScores = false;
    game.world = nullptr;
    saveSettings(game);
}

} // namespace reluva::keen::galaxy
