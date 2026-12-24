// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/level.h"

#include "engines/tilepuzzle/formats/text_file.h"

#include <algorithm>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kFirstLine = "tilepuzzle level 1";
constexpr std::string_view kDirectionWords[] = {"up", "right", "down", "left"};
constexpr size_t kSolutionLine = 100; // characters, so that a diff stays readable

bool directionFromWord(std::string_view word, Direction &out) {
    for (Direction d : kDirections)
        if (kDirectionWords[size_t(d)] == word) {
            out = d;
            return true;
        }
    return false;
}

Error readCreature(const LineReader &in, Level &level) {
    const std::vector<std::string_view> words = splitWords(in.line());
    ThingKind kind;
    if (!creatureFromWord(words[0], kind))
        return in.fail("unknown creature \"" + std::string(words[0]) + "\"");
    int x = 0;
    int y = 0;
    Direction facing;
    if (words.size() != 4 || !parseNumber(words[1], x) || !parseNumber(words[2], y) ||
        !directionFromWord(words[3], facing))
        return in.fail("a creature is written as <name> <column> <row> <up, right, down or left>");
    if (!level.inside(x, y))
        return in.fail("the creature is outside the level");
    if (level.thing(x, y).kind != ThingKind::kNone)
        return in.fail("the creature is on another thing");
    if (kind == ThingKind::kSnake && stepX(facing) == 0)
        return in.fail("a snake looks left or right");
    level.setThing(x, y, {kind, facing});
    return Error::success();
}

} // namespace

Level::Level(int width, int height)
    : _width(width), _height(height), _ground(size_t(width) * size_t(height), Ground::kFloor),
      _things(size_t(width) * size_t(height)) {
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            if (x == 0 || y == 0 || x == width - 1 || y == height - 1)
                setGround(x, y, Ground::kWall);
}

void Level::rearrange(int newWidth, int newHeight, int dx, int dy) {
    std::vector<Ground> ground(size_t(newWidth) * size_t(newHeight), Ground::kFloor);
    std::vector<Thing> things(ground.size());
    for (int y = 0; y < newHeight; ++y)
        for (int x = 0; x < newWidth; ++x) {
            if (!inside(x - dx, y - dy))
                continue;
            const size_t to = size_t(y) * size_t(newWidth) + size_t(x);
            ground[to] = this->ground(x - dx, y - dy);
            things[to] = thing(x - dx, y - dy);
        }
    _width = newWidth;
    _height = newHeight;
    _ground = std::move(ground);
    _things = std::move(things);
}

int Level::count(ThingKind kind) const {
    return int(std::count_if(_things.begin(), _things.end(), [kind](const Thing &t) { return t.kind == kind; }));
}

Error parseLevel(std::string_view text, Level &out) {
    LineReader in(text);
    if (!in.next() || in.line() != kFirstLine)
        return in.fail("a level file starts with \"" + std::string(kFirstLine) + "\"");

    Level level;
    bool sized = false;
    bool ground = false;
    bool things = false;
    // One grid of the level's size, each cell given to `take`.
    const auto readGrid = [&](const char *what, const auto &take) {
        if (!sized)
            return in.fail("\"size:\" has to come before the grids");
        for (int y = 0; y < level.height(); ++y) {
            if (!in.nextRaw())
                return in.fail(std::string(what) + " has too few rows");
            if (in.line().size() != size_t(level.width()))
                return in.fail(std::string(what) + ": this row has " + std::to_string(in.line().size()) +
                               " cells, not " + std::to_string(level.width()));
            for (int x = 0; x < level.width(); ++x)
                if (!take(x, y, in.line()[size_t(x)]))
                    return in.fail(std::string(what) + ": unknown code '" + in.line()[size_t(x)] + "' at column " +
                                   std::to_string(x));
        }
        return Error::success();
    };
    while (in.next()) {
        std::string_view key;
        std::string_view value;
        if (!splitKey(in.line(), key, value)) {
            if (!things)
                return in.fail("expected \"<name>: <value>\"");
            if (Error err = readCreature(in, level))
                return err;
        } else if (key == "title") {
            level.title = value;
        } else if (key == "hint") {
            level.hint = value;
        } else if (key == "gems") {
            if (value == "all")
                level.gemsNeeded = -1;
            else if (!parseNumber(value, level.gemsNeeded))
                return in.fail("\"gems:\" is \"all\" or a number");
        } else if (key == "time") {
            if (!parseNumber(value, level.timeLimit))
                return in.fail("\"time:\" is a number of seconds");
        } else if (key == "size") {
            const std::vector<std::string_view> words = splitWords(value);
            int w = 0;
            int h = 0;
            if (words.size() != 2 || !parseNumber(words[0], w) || !parseNumber(words[1], h) ||
                std::min(w, h) < kMinLevelSize || std::max(w, h) > kMaxLevelSize)
                return in.fail("\"size:\" is a width and a height, each " + std::to_string(kMinLevelSize) + " to " +
                               std::to_string(kMaxLevelSize));
            if (sized)
                return in.fail("\"size:\" is given twice");
            level.rearrange(w, h, 0, 0);
            sized = true;
        } else if (key == "ground") {
            const Error err = readGrid("ground", [&level](int x, int y, char code) {
                Ground g;
                if (!groundFromCode(code, g))
                    return false;
                level.setGround(x, y, g);
                return true;
            });
            if (err)
                return err;
            ground = true;
        } else if (key == "things") {
            const Error err = readGrid("things", [&level](int x, int y, char code) {
                ThingKind kind;
                if (!thingFromCode(code, kind))
                    return false;
                level.setThing(x, y, {kind, Direction::kNone});
                return true;
            });
            if (err)
                return err;
            things = true;
        } else if (key == "solution") {
            level.solution += value; // over as many lines as it takes
        } else {
            return in.fail("unknown name \"" + std::string(key) + "\"");
        }
    }
    if (!ground || !things)
        return in.fail(std::string("the level has no \"") + (ground ? "things" : "ground") + ":\" grid");
    out = std::move(level);
    return Error::success();
}

std::string writeLevel(const Level &level) {
    std::string out(kFirstLine);
    out += "\ntitle: " + level.title;
    out += "\nhint: " + level.hint;
    out += "\ngems: " + (level.gemsNeeded < 0 ? std::string("all") : std::to_string(level.gemsNeeded));
    out += "\ntime: " + std::to_string(level.timeLimit);
    out += "\nsize: " + std::to_string(level.width()) + " " + std::to_string(level.height());
    out += "\nground:\n";
    std::string things;
    std::string creatures;
    for (int y = 0; y < level.height(); ++y) {
        for (int x = 0; x < level.width(); ++x) {
            out += info(level.ground(x, y)).code;
            const Thing t = level.thing(x, y);
            things += info(isCreature(t.kind) ? ThingKind::kNone : t.kind).code;
            if (isCreature(t.kind))
                creatures += std::string(info(t.kind).word) + " " + std::to_string(x) + " " + std::to_string(y) + " " +
                             std::string(kDirectionWords[size_t(t.facing)]) + "\n";
        }
        out += '\n';
        things += '\n';
    }
    out += "things:\n" + things + creatures;
    for (size_t at = 0; at < level.solution.size(); at += kSolutionLine)
        out += "solution: " + level.solution.substr(at, kSolutionLine) + "\n";
    return out;
}

} // namespace reluva::tilepuzzle
