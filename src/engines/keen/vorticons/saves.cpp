// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/saves.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/stream.h"
#include "engines/keen/vorticons/episode1_words.h"
#include "engines/keen/vorticons/game.h"

#include <algorithm>
#include <array>
#include <system_error>

namespace reluva::keen::vorticons {

namespace {

constexpr const char *kScores = "SCORES.CK1";
constexpr const char *kControls = "CTLPANEL.CK1";

// CTLPANEL's parts: whether there's sound, which of keyboard and joysticks is
// used, three words each for where a joystick's middle begins and ends, and
// the keys.
constexpr size_t kControlsSize = 44;
constexpr size_t kKeys = 34;
constexpr std::array<uint8_t, kKeys> kNoJoystick = {1, 0,  0, 0, 0, 0,  2, 0,  0, 0, 20, 0,  20, 0,  0, 0, 20,
                                                    0, 20, 0, 0, 0, 60, 0, 60, 0, 0, 0,  60, 0,  60, 0, 5, 0};

// One of these files: Reluva's own, or else the one beside the game.
std::optional<std::filesystem::path> find(const std::filesystem::path &saves, const std::filesystem::path &dir,
                                          const std::string &name) {
    for (const auto &folder : {saves, dir})
        if (auto file = folder.empty() ? std::nullopt : fs::findFile(folder, name))
            return file;
    return std::nullopt;
}

std::vector<uint8_t> read(const Game &game, const std::string &name) {
    std::vector<uint8_t> bytes;
    if (const auto file = find(game.saves, game.dir, name); file && !readFile(*file, bytes))
        bytes.clear();
    return bytes;
}

bool write(const Game &game, const std::string &name, const std::vector<uint8_t> &bytes) {
    if (game.saves.empty())
        return false;
    std::error_code error;
    std::filesystem::create_directories(game.saves, error);
    return writeFile(game.saves / name, bytes);
}

} // namespace

std::string saveName(char slot) {
    return std::string("SAVED") + slot + ".CK1";
}

std::optional<std::filesystem::path> findSave(const std::filesystem::path &saves, const std::filesystem::path &dir,
                                              char slot) {
    return find(saves, dir, saveName(slot));
}

bool hasSave(const Game &game, char slot) {
    return !read(game, saveName(slot)).empty();
}

bool saveGame(Game &game, char slot) {
    if (write(game, saveName(slot), game.progress.save()))
        return true;
    game.console.showError("The game couldn't be saved",
                           "Reluva couldn't write " + (game.saves / saveName(slot)).string() + ".");
    return false;
}

bool loadGame(Game &game, char slot) {
    return Progress::load(read(game, saveName(slot)), game.progress);
}

Scores loadScores(const Game &game) {
    Scores scores;
    if (Scores::load(read(game, kScores), scores))
        return scores;
    // Three names take turns (0x8adf).
    constexpr int kScore = 100;
    constexpr uint16_t kNameSize = 15;
    for (size_t i = 0; i < Scores::kCount; ++i) {
        scores.entries[i].score = kScore;
        scores.entries[i].name = game.data.program.string(uint16_t(words::kFirstNames + i % 3 * kNameSize));
    }
    return scores;
}

void saveScores(const Game &game, const Scores &scores) {
    write(game, kScores, scores.save());
}

void loadControls(Game &game) {
    const std::vector<uint8_t> bytes = read(game, kControls);
    if (bytes.size() != kControlsSize)
        return;
    game.console.setSoundOn(readLE16(bytes.data()) != 0);
    KeyChoice choice;
    std::copy_n(bytes.begin() + ptrdiff_t(kKeys), choice.size(), choice.begin());
    if (std::ranges::all_of(choice, [](uint8_t code) { return code < 128; }))
        game.console.setKeyChoice(choice);
}

void saveControls(const Game &game) {
    std::vector<uint8_t> bytes(kNoJoystick.begin(), kNoJoystick.end());
    bytes[0] = game.console.soundOn();
    const KeyChoice &choice = game.console.keyChoice();
    bytes.insert(bytes.end(), choice.begin(), choice.end());
    write(game, kControls, bytes);
}

} // namespace reluva::keen::vorticons
