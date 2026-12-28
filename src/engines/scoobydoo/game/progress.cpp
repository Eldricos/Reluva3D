// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/game/progress.h"

#include "common/random.h"
#include "common/stream.h"

#include <algorithm>
#include <cctype>
#include <random>
#include <system_error>
#include <utility>

namespace reluva::scoobydoo {

namespace {

constexpr uint32_t kLevelVariable = 3;
constexpr uint32_t kFirstGoneFlagstone = 16; // and 17: 5 for none
constexpr uint32_t kNamedSuspect = 8;        // 5 until one is named at the finale
constexpr uint32_t kNoSuspect = 5;
constexpr uint32_t kTreasureSuspect = 5; // the suspect the treasure's clue points to
constexpr uint32_t kTreasureClue = 8;    // finalTreasureClue's number (0x401814)
constexpr uint32_t kClues = 5;
constexpr uint32_t kSuspects = 5;
constexpr uint32_t kFlagstones = 4; // drawn from, of the five (0x401428)
constexpr size_t kFlags = 91;
constexpr size_t kVariables = 26;
constexpr size_t kScenes = 52;
constexpr size_t kHieroglyphs = 5;

// A shuffled bag of the numbers below `size`: none comes twice until it is
// empty, and then it is filled again (0x42ba60, 0x42bab0).
class Bag {
public:
    Bag(uint32_t size, std::mt19937 &random) : _size(size), _random(random) {}

    uint32_t draw() {
        if (_left.empty()) {
            for (uint32_t i = 0; i < _size; ++i)
                _left.push_back(i);
            random::shuffle(_random, _left);
        }
        const uint32_t n = _left.back();
        _left.pop_back();
        return n;
    }

private:
    uint32_t _size;
    std::mt19937 &_random;
    std::vector<uint32_t> _left;
};

// Whether a clue may be given at `level` (0x4015f1).
bool givenAt(const Clue &clue, int32_t level) {
    if (clue.levels == 0)
        return true;
    return clue.levels == 1 ? level == 0 : level != 0;
}

// The Sphinx door's groups at the save's level, or none if it can't be read.
std::vector<Hieroglyph> doorGroups(const ScriptFile &scripts, int32_t level) {
    DoorPuzzle puzzle;
    if (readDoorPuzzle(scripts, uint32_t(std::clamp(level, 0, 2)), puzzle))
        return {};
    return puzzle.hieroglyphs;
}

} // namespace

void setUpMystery(ScenePlayer &game, const std::vector<Clue> &clues, std::optional<uint32_t> culprit, uint32_t seed) {
    std::mt19937 random(seed);
    const int32_t level = game.variable(kLevelVariable);
    // The flagstones the level takes away (0x4013f5 to 0x401423).
    const int32_t gone1 = level == 0 ? 3 : level == 1 ? 4 : 5;
    const int32_t gone2 = level == 0 ? 4 : 5;
    game.setVariable(kFirstGoneFlagstone, gone1);
    game.setVariable(kFirstGoneFlagstone + 1, gone2);
    // One taken away is drawn again, twice at most (0x401428 to 0x401465).
    Bag flagstones(kFlagstones, random);
    uint32_t marked = flagstones.draw();
    for (int again = 0; again < 2 && (int32_t(marked) == gone1 || int32_t(marked) == gone2); ++again)
        marked = flagstones.draw();
    game.setVariable(kMarkedFlagstone, int32_t(marked));

    const uint32_t who = culprit && *culprit < kSuspects ? *culprit : uint32_t(random() % kSuspects); // 0x401531
    game.setVariable(kCulprit, int32_t(who));
    game.setVariable(kNamedSuspect, int32_t(kNoSuspect));

    std::vector<const Clue *> theirs;
    std::vector<const Clue *> others;
    for (const Clue &c : clues) {
        if (c.suspect == kTreasureSuspect || !givenAt(c, level))
            continue;
        (c.suspect == who ? theirs : others).push_back(&c);
    }
    // One of the five places goes to another suspect's clue at Spooky,
    // two above it (0x4016ea to 0x40172a).
    Bag places(kClues, random);
    const int32_t other1 = level >= 0 && level <= 2 ? int32_t(places.draw()) : -1;
    const int32_t other2 = level == 1 || level == 2 ? int32_t(places.draw()) : -1;
    Bag theirBag(uint32_t(theirs.size()), random);
    Bag otherBag(uint32_t(others.size()), random);
    for (uint32_t i = 0; i < kClues; ++i) {
        const bool other = int32_t(i) == other1 || int32_t(i) == other2;
        const std::vector<const Clue *> &from = other ? others : theirs;
        if (from.empty())
            continue;
        const uint32_t drawn = other ? otherBag.draw() : theirBag.draw();
        game.setVariable(kFirstClue + i, int32_t(from[drawn]->id));
    }
    game.setVariable(kFinalClue, int32_t(kTreasureClue));

    const int32_t snacks = level == 0 ? 2 : level == 1 ? 3 : 4; // 0x40181f to 0x40185e
    game.setVariable(kPyramidSnacksNeeded, snacks);
    game.setVariable(kSnacksNeeded, snacks);
}

Error saveGame(const ScriptFile &scripts, const ScenePlayer &game, const std::string &name,
               const std::set<uint32_t> &seen, SavedGame &out) {
    out = newSavedGame(name);
    for (size_t f = 0; f < kFlags; ++f)
        out.flags[f] = game.flag(uint32_t(f));
    for (size_t v = 0; v < kVariables; ++v)
        out.variables[v] = game.variable(uint32_t(v));
    // The toolbar's slots, which keep the first four given.
    const std::vector<uint32_t> &items = game.items();
    out.items.assign(items.begin(), items.begin() + std::ptrdiff_t(std::min<size_t>(items.size(), 4)));
    for (const uint32_t place : seen)
        if (place < kScenes)
            out.scenesSeen[place] = 1;
    if (!game.hieroglyphs().empty()) {
        const std::vector<Hieroglyph> groups = doorGroups(scripts, game.variable(kLevelVariable));
        for (size_t i = 0; i < game.hieroglyphs().size() && i < kHieroglyphs; ++i) {
            const uint32_t row = game.hieroglyphs()[i];
            out.hieroglyphs[i] = row < groups.size() ? groups[row].entry : -1;
        }
    }
    std::vector<uint8_t> bytes;
    return writeSavedGame(out, bytes);
}

Error loadGame(const ScriptFile &scripts, const SavedGame &save, ScenePlayer &game, std::set<uint32_t> &seen) {
    if (save.flags.size() > kFlags || save.variables.size() > kVariables || save.scenesSeen.size() > kScenes)
        return Error::fail("the save has more than the game keeps");
    for (size_t f = 0; f < kFlags; ++f)
        game.setFlag(uint32_t(f), f < save.flags.size() && save.flags[f]);
    for (size_t v = 0; v < kVariables; ++v)
        game.setVariable(uint32_t(v), v < save.variables.size() ? save.variables[v] : 0);
    for (const uint32_t item : std::vector<uint32_t>(game.items()))
        game.setItem(item, false);
    for (const uint32_t item : save.items)
        game.setItem(item, true);
    seen.clear();
    for (size_t place = 0; place < save.scenesSeen.size(); ++place)
        if (save.scenesSeen[place])
            seen.insert(uint32_t(place));
    // A group the level's puzzle doesn't have leaves none kept, and the
    // door draws them anew.
    std::vector<uint32_t> rows;
    const std::vector<Hieroglyph> groups = doorGroups(scripts, game.variable(kLevelVariable));
    for (const int32_t entry : save.hieroglyphs) {
        if (entry < 0)
            continue;
        const auto at =
            std::find_if(groups.begin(), groups.end(), [entry](const Hieroglyph &g) { return g.entry == entry; });
        if (at == groups.end()) {
            rows.clear();
            break;
        }
        rows.push_back(uint32_t(at - groups.begin()));
    }
    game.setHieroglyphs(std::move(rows));
    return Error::success();
}

std::filesystem::path saveFolder(const std::filesystem::path &driveC) {
    return driveC / "My Documents" / "The Learning Company" / "Jinx At The Sphinx";
}

std::filesystem::path savePath(const std::filesystem::path &folder, const std::string &name) {
    return folder / (name + ".sav");
}

std::vector<SavedPlayer> savedPlayers(const std::filesystem::path &folder) {
    std::vector<SavedPlayer> out;
    std::error_code ec;
    for (const auto &file : std::filesystem::directory_iterator(folder, ec)) {
        std::string ext = file.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        std::vector<uint8_t> bytes;
        SavedGame save;
        if (ext != ".sav" || !readFile(file.path(), bytes) || readSavedGame(bytes, save))
            continue;
        const int32_t place = size_t(kScene) < save.variables.size() ? save.variables[kScene] : 0;
        out.push_back({save.name, uint32_t(std::max(place, 0))});
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const SavedPlayer &a, const SavedPlayer &b) { return a.name < b.name; });
    return out;
}

} // namespace reluva::scoobydoo
