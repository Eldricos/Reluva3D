// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/unfinished.h"

#include "engines/tilepuzzle/formats/text_file.h"

#include <algorithm>
#include <charconv>
#include <cinttypes>
#include <cstdio>
#include <string_view>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kFirstLine = "tilepuzzle unfinished 1";
constexpr size_t kMostText = 1000000; // readTextFile takes little more

// FNV-1a over the level's file, without what a game doesn't go by.
uint64_t hashOf(Level level) {
    level.title.clear();
    level.hint.clear();
    level.solution.clear();
    level.medals = {};
    uint64_t hash = 0xcbf29ce484222325;
    for (const char c : writeLevel(level))
        hash = (hash ^ uint8_t(c)) * 0x100000001b3;
    return hash;
}

template<typename Number>
bool parseWhole(std::string_view word, int base, Number &out) {
    const char *end = word.data() + word.size();
    const auto [at, error] = std::from_chars(word.data(), end, out, base);
    return error == std::errc() && at == end;
}

} // namespace

Unfinished::Unfinished(const std::filesystem::path &folder) : _file(folder / "unfinished.txt") {
    std::string text;
    if (readTextFile(_file, text))
        return;
    LineReader in(text);
    if (!in.next() || in.line() != kFirstLine)
        return;
    // "<when> <level's hash> <moves> <run> <level's file>": the file may have spaces in its name.
    while (in.next()) {
        std::string_view line = in.line();
        std::string_view words[4];
        for (std::string_view &word : words) {
            word = line.substr(0, line.find(' '));
            line.remove_prefix(std::min(word.size() + 1, line.size()));
        }
        Game game;
        if (line.empty() || !parseWhole(words[0], 10, game.left) || !parseWhole(words[1], 16, game.level) ||
            !parseNumber(words[2], game.moves))
            continue;
        game.run = words[3];
        _games[std::string(line)] = std::move(game);
    }
}

const Unfinished::Game *Unfinished::find(const std::string &file, const Level &level) const & {
    const auto at = _games.find(file);
    return at == _games.end() || at->second.level != hashOf(level) ? nullptr : &at->second;
}

std::string Unfinished::last() const {
    const auto at = std::max_element(_games.begin(), _games.end(),
                                     [](const auto &a, const auto &b) { return a.second.left < b.second.left; });
    return at == _games.end() ? "" : at->first;
}

Error Unfinished::keep(const std::string &file, const Level &level, const Playthrough &game, int64_t now) {
    if (game.world().moves() == 0 || game.world().status() != Status::kPlaying)
        return Error::success();
    Recording again;
    std::string run = game.recording().text();
    if (Error err = Recording::parse(run, again))
        return err;
    _games[file] = {now, hashOf(level), game.world().moves(), std::move(run)};
    return save();
}

Error Unfinished::drop(const std::string &file) {
    return _games.erase(file) == 0 ? Error::success() : save();
}

Error Unfinished::save() const {
    std::vector<const std::pair<const std::string, Game> *> latest;
    for (const auto &entry : _games)
        latest.push_back(&entry);
    std::stable_sort(latest.begin(), latest.end(),
                     [](const auto *a, const auto *b) { return a->second.left > b->second.left; });
    std::string text(kFirstLine);
    text += '\n';
    for (const auto *entry : latest) {
        const Game &game = entry->second;
        char start[64];
        std::snprintf(start, sizeof start, "%" PRId64 " %016" PRIx64 " %d ", game.left, game.level, game.moves);
        const std::string line = start + game.run + " " + entry->first + "\n";
        // The oldest go when there's no more room.
        if (text.size() + line.size() > kMostText)
            break;
        text += line;
    }
    return writeTextFile(_file, text);
}

std::optional<Playthrough> resumed(const Level &level, const Unfinished::Game &game) {
    Recording run;
    if (Recording::parse(game.run, run))
        return std::nullopt;
    Playthrough again(level);
    Recording::Place at;
    for (int left = run.ticks(); left > 0; --left)
        again.tick(run.next(at));
    if (again.world().status() != Status::kPlaying || again.world().moves() != game.moves)
        return std::nullopt;
    return again;
}

} // namespace reluva::tilepuzzle
