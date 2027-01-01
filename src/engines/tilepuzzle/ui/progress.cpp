// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/progress.h"

#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/game/solution.h"
#include "engines/tilepuzzle/game/world.h"

#include <algorithm>
#include <cstdio>
#include <string_view>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kFirstLine = "tilepuzzle progress 3";
constexpr std::string_view kSecondFirstLine = "tilepuzzle progress 2"; // from before treasures
constexpr std::string_view kHubFirstLine = "tilepuzzle hub 1";
constexpr std::string_view kLivesFirstLine = "tilepuzzle lives 1";
constexpr std::string_view kUnknown = "-";

// Takes the first word off a line.
std::string_view takeWord(std::string_view &line) {
    const size_t end = std::min(line.find(' '), line.size());
    const std::string_view word = line.substr(0, end);
    line.remove_prefix(std::min(end + 1, line.size()));
    return word;
}

} // namespace

Progress::Progress(const std::filesystem::path &folder)
    : _file(folder / "progress.txt"), _hubFile(folder / "hub.txt"), _livesFile(folder / "lives.txt") {
    std::string text;
    if (!readTextFile(_hubFile, text)) {
        LineReader in(text);
        if (in.next() && in.line() == kHubFirstLine && in.next())
            _lastDoor = in.line();
    }
    if (!readTextFile(_livesFile, text)) {
        LineReader in(text);
        int lives = 0;
        if (in.next() && in.line() == kLivesFirstLine && in.next() && parseNumber(in.line(), lives) && lives > 0 &&
            lives <= kMostLives)
            _lives = lives;
    }
    if (readTextFile(_file, text))
        return;
    LineReader in(text);
    // "<ticks> <moves> <treasures> <run> <level's file>": the file may have
    // spaces in its name. Without the first line, it's from before moves were kept.
    bool old = true;
    bool treasures = false;
    while (in.next()) {
        std::string_view line = in.line();
        if (line == kFirstLine || line == kSecondFirstLine) {
            treasures = line == kFirstLine;
            old = false;
            continue;
        }
        Best best;
        if (!parseNumber(takeWord(line), best.ticks))
            continue;
        if (!old) {
            if (const std::string_view moves = takeWord(line); !parseNumber(moves, best.moves) && moves != kUnknown)
                continue;
            if (treasures && !parseNumber(takeWord(line), best.treasures))
                continue;
            if (const std::string_view run = takeWord(line); run != kUnknown)
                best.run = run;
        }
        if (!line.empty())
            _best[std::string(line)] = best;
    }
}

Progress::Best Progress::best(const std::string &file) const {
    const auto at = _best.find(file);
    return at == _best.end() ? Best{} : at->second;
}

Error Progress::won(const std::string &file, const Level &level, const std::string &run) {
    const Proof win = proveRun(level, run);
    if (!win.solved)
        return Error::success();
    Best best = this->best(file);
    if (!best.run.empty() && !proveRun(level, best.run).solved)
        best = {};
    bool better = false;
    const int fastestRun = best.run.empty() ? -1 : proveRun(level, best.run).ticks;
    if (best.moves < 0 || win.moves < best.moves || (win.moves == best.moves && win.ticks < fastestRun)) {
        best.moves = win.moves;
        best.run = run;
        better = true;
    }
    if (best.ticks < 0 || win.ticks < best.ticks) {
        best.ticks = win.ticks;
        better = true;
    }
    if (win.treasures > best.treasures) {
        best.treasures = win.treasures;
        better = true;
    }
    if (!better)
        return Error::success();
    _best[file] = best;
    return save();
}

Error Progress::save() const {
    std::string text(kFirstLine);
    text += '\n';
    for (const auto &[name, b] : _best)
        text += std::to_string(b.ticks) + " " + (b.moves < 0 ? std::string(kUnknown) : std::to_string(b.moves)) + " " +
                std::to_string(b.treasures) + " " + (b.run.empty() ? std::string(kUnknown) : b.run) + " " + name + "\n";
    return writeTextFile(_file, text);
}

Error Progress::forget(const std::vector<std::string> &files) {
    size_t gone = 0;
    for (const std::string &file : files)
        gone += _best.erase(file);
    return gone == 0 ? Error::success() : save();
}

Error Progress::setLives(int lives) {
    _lives = lives;
    return writeTextFile(_livesFile, std::string(kLivesFirstLine) + "\n" + std::to_string(lives) + "\n");
}

Error Progress::setLastDoor(const std::string &file) {
    if (file == _lastDoor)
        return Error::success();
    _lastDoor = file;
    return writeTextFile(_hubFile, std::string(kHubFirstLine) + "\n" + file + "\n");
}

std::string timeText(int ticks) {
    const int seconds = ticks / kTicksPerSecond;
    char text[24];
    std::snprintf(text, sizeof text, "%d:%02d", seconds / 60, seconds % 60);
    return text;
}

std::string movesText(int moves) {
    return std::to_string(moves) + (moves == 1 ? " move" : " moves");
}

std::string livesText(int lives) {
    return std::to_string(lives) + (lives == 1 ? " life" : " lives");
}

std::string treasuresText(int found, const Level &level) {
    const int all = level.count(ThingKind::kTreasure);
    return std::to_string(std::min(found, all)) + " of " + std::to_string(all) +
           (all == 1 ? " treasure" : " treasures");
}

std::string bestText(const Progress::Best &best) {
    return "Best: " + (best.moves < 0 ? "" : movesText(best.moves) + ", ") + timeText(best.ticks);
}

} // namespace reluva::tilepuzzle
