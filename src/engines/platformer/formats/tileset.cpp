// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/tileset.h"

#include "common/text.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/text_file.h"

#include <algorithm>

namespace reluva::platformer {

namespace {

const char *const kSlopeNames[kSlopes] = {"flat", "up", "down", "up-low", "up-high", "down-high", "down-low"};
const char *const kKindNames[kTileKinds] = {"none",           "pole",   "hazard", "ice",      "conveyor-left",
                                            "conveyor-right", "spring", "water",  "breakable"};

constexpr std::string_view kGroupSection = "group ";

// A list of tiles, `<tile> <tile> ...`: those past the picture's end, `count` tiles, left out.
bool parseTileList(std::string_view text, int count, size_t most, std::vector<uint16_t> &out) {
    std::vector<std::string> words;
    if (!splitWords(text, words) || words.size() > most)
        return false;
    out.clear();
    for (const std::string &word : words) {
        int tile = 0;
        if (!parseNumber(word, tile, 1, kMaxTiles - 1))
            return false;
        if (tile < count)
            out.push_back(uint16_t(tile));
    }
    return true;
}

std::string writeTileList(const std::vector<uint16_t> &tiles) {
    std::string out;
    for (const uint16_t t : tiles)
        out += (out.empty() ? "" : " ") + std::to_string(t);
    return out;
}

// A [group <name>] section's lines into a group; false, with the line, for one it can't read.
bool parseGroup(const TextSection &section, int count, TileGroup &group, int &badLine) {
    for (size_t i = 0; i < section.lines.size(); ++i) {
        badLine = section.lineNumbers[i];
        std::string key;
        std::string value;
        if (!keyValue(section.lines[i], key, value))
            return false;
        if (key == "joins") {
            if (!parseTileList(value, count, kMaxTiles, group.joins))
                return false;
        } else if (key == "edge") {
            if (value != "open" && value != "group")
                return false;
            group.openEdge = value == "open";
        } else {
            TileRule rule;
            if (!parsePattern(key, rule) || !parseTileList(value, count, kMaxRuleTiles, rule.tiles) ||
                group.rules.size() >= size_t(kMaxRules))
                return false;
            // With its tiles all past the picture's end, it gives none.
            if (!rule.tiles.empty())
                group.rules.push_back(std::move(rule));
        }
    }
    return true;
}

} // namespace

bool TileGroup::isPiece(uint16_t tile) const {
    return std::any_of(rules.begin(), rules.end(), [tile](const TileRule &r) {
        return std::find(r.tiles.begin(), r.tiles.end(), tile) != r.tiles.end();
    });
}

bool TileGroup::has(uint16_t tile) const {
    return tile != 0 && (isPiece(tile) || std::find(joins.begin(), joins.end(), tile) != joins.end());
}

uint16_t TileGroup::pick(uint8_t neighbours, int x, int y) const {
    for (const TileRule &rule : rules)
        if (rule.matches(neighbours) && !rule.tiles.empty())
            return rule.tiles[placeHash(x, y, 1) % rule.tiles.size()];
    return 0;
}

uint32_t placeHash(int x, int y, int seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(seed) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

std::string writePattern(const TileRule &rule) {
    const int length = ((rule.same | rule.other) & ~neighbour::kSides) != 0 ? 8 : 4;
    std::string out;
    for (int i = 0; i < length; ++i) {
        const uint8_t bit = uint8_t(1 << i);
        out += (rule.same & bit) != 0 ? '1' : (rule.other & bit) != 0 ? '0' : '*';
    }
    return out;
}

bool parsePattern(std::string_view text, TileRule &out) {
    if (text.size() != 4 && text.size() != 8)
        return false;
    out.same = out.other = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const uint8_t bit = uint8_t(1 << i);
        if (text[i] == '1')
            out.same |= bit;
        else if (text[i] == '0')
            out.other |= bit;
        else if (text[i] != '*')
            return false;
    }
    return true;
}

int slopeHeight(Slope slope, int x) {
    x = x < 0 ? 0 : x > 15 ? 15 : x;
    switch (slope) {
    case Slope::kUp:
        return 15 - x;
    case Slope::kDown:
        return x;
    case Slope::kUpLow:
        return 15 - x / 2;
    case Slope::kUpHigh:
        return 7 - x / 2;
    case Slope::kDownHigh:
        return x / 2;
    case Slope::kDownLow:
        return 8 + x / 2;
    default:
        return 0;
    }
}

const char *slopeName(Slope slope) {
    return kSlopeNames[int(slope) < kSlopes ? int(slope) : 0];
}

const char *tileKindName(TileKind kind) {
    return kKindNames[int(kind) < kTileKinds ? int(kind) : 0];
}

bool parseSlope(std::string_view name, Slope &out) {
    for (int i = 0; i < kSlopes; ++i)
        if (name == kSlopeNames[i]) {
            out = Slope(i);
            return true;
        }
    return false;
}

bool parseTileKind(std::string_view name, TileKind &out) {
    for (int i = 0; i < kTileKinds; ++i)
        if (name == kKindNames[i]) {
            out = TileKind(i);
            return true;
        }
    return false;
}

int tilesInImage(int width, int height) {
    const int tiles = (width / kTileSize) * (height / kTileSize);
    return tiles < kMaxTiles ? tiles : kMaxTiles;
}

Error parseTileInfo(std::string_view text, std::vector<TileInfo> &info, std::vector<TileGroup> *groups) {
    std::vector<TextSection> sections;
    if (Error err = splitSections(text, sections))
        return err;
    std::vector<TileInfo> read = info;
    std::vector<TileGroup> readGroups;
    for (const TextSection &section : sections) {
        if (section.name.starts_with(kGroupSection)) {
            TileGroup group;
            group.name = text::trim(std::string_view(section.name).substr(kGroupSection.size()));
            if (group.name.empty() || group.name.size() > size_t(kMaxGroupName))
                return Error::fail(text::format("a group's name is 1 to %d characters", kMaxGroupName));
            if (std::any_of(readGroups.begin(), readGroups.end(),
                            [&](const TileGroup &g) { return g.name == group.name; }))
                return Error::fail("a second group named " + group.name);
            if (readGroups.size() >= size_t(kMaxGroups))
                return Error::fail(text::format("more than %d groups", kMaxGroups));
            int bad = 0;
            if (!parseGroup(section, int(info.size()), group, bad))
                return Error::fail(text::format("line %d: a group's line is joins=<tiles>, edge=open or group, or "
                                                "<neighbours>=<tiles>",
                                                bad));
            readGroups.push_back(std::move(group));
            continue;
        }
        if (section.name != "tiles")
            continue;
        for (size_t i = 0; i < section.lines.size(); ++i) {
            const int line = section.lineNumbers[i];
            std::string key;
            std::string value;
            int tile = 0;
            if (!keyValue(section.lines[i], key, value) || !parseNumber(key, tile, 1, kMaxTiles - 1))
                return Error::fail(text::format("line %d: not a tile of the tileset", line));
            TileInfo t;
            std::vector<std::string> words;
            splitWords(value, words);
            for (const std::string &word : words) {
                std::string what;
                std::string arg;
                const bool hasArg = keyValue(word, what, arg);
                if (!hasArg)
                    what = word;
                bool good = true;
                if (what == "top") {
                    t.solid |= side::kTop;
                } else if (what == "bottom") {
                    t.solid |= side::kBottom;
                } else if (what == "left") {
                    t.solid |= side::kLeft;
                } else if (what == "right") {
                    t.solid |= side::kRight;
                } else if (what == "solid") {
                    t.solid |= side::kAll;
                } else if (what == "front") {
                    t.front = true;
                } else if (what == "slope") {
                    good = hasArg && parseSlope(arg, t.slope);
                } else if (what == "kind") {
                    good = hasArg && parseTileKind(arg, t.kind);
                } else if (what == "anim") {
                    // anim=<next tile>:<ticks>
                    const size_t colon = arg.find(':');
                    good = hasArg && colon != std::string::npos &&
                           parseNumber(std::string_view(arg).substr(0, colon), t.animNext, 0, kMaxTiles - 1) &&
                           parseNumber(std::string_view(arg).substr(colon + 1), t.animTicks, 1, 6000);
                    // Into a tile the picture hasn't, it can't be shown: none.
                    if (good && t.animNext >= int(info.size())) {
                        t.animNext = -1;
                        t.animTicks = 0;
                    }
                } else {
                    good = false;
                }
                if (!good)
                    return Error::fail(text::format("line %d: \"%s\" isn't something a tile does", line, word.c_str()));
            }
            // Past the picture's end, as when it's been made smaller, the line is for no tile.
            if (tile < int(read.size()))
                read[size_t(tile)] = t;
        }
    }
    info = std::move(read);
    if (groups)
        *groups = std::move(readGroups);
    return Error::success();
}

std::string writeTileInfo(const std::vector<TileInfo> &info, const std::vector<TileGroup> &groups) {
    std::string out = "# What each tile does (docs/engines/platformer/formats/tiles-ini.md).\n[tiles]\n";
    for (size_t i = 1; i < info.size(); ++i) {
        const TileInfo &t = info[i];
        std::string words;
        const auto add = [&](const std::string &word) { words += (words.empty() ? "" : " ") + word; };
        if (t.solid == side::kAll) {
            add("solid");
        } else {
            if (t.solid & side::kTop)
                add("top");
            if (t.solid & side::kBottom)
                add("bottom");
            if (t.solid & side::kLeft)
                add("left");
            if (t.solid & side::kRight)
                add("right");
        }
        if (t.slope != Slope::kNone)
            add(std::string("slope=") + slopeName(t.slope));
        if (t.kind != TileKind::kNone)
            add(std::string("kind=") + tileKindName(t.kind));
        if (t.front)
            add("front");
        // An animation of no ticks doesn't play (animatedTile), and the file can't have one.
        if (t.animNext >= 0 && t.animTicks > 0)
            add("anim=" + std::to_string(t.animNext) + ":" + std::to_string(t.animTicks));
        if (!words.empty())
            out += std::to_string(i) + "=" + words + "\n";
    }
    for (const TileGroup &group : groups) {
        out += "\n[group " + group.name + "]\n";
        if (!group.joins.empty())
            out += "joins=" + writeTileList(group.joins) + "\n";
        if (group.openEdge)
            out += "edge=open\n";
        for (const TileRule &rule : group.rules)
            out += writePattern(rule) + "=" + writeTileList(rule.tiles) + "\n";
    }
    return out;
}

Error parseSpriteFrames(std::string_view text, int width, int height, SpriteFrames &out) {
    out.clear();
    std::vector<TextSection> sections;
    if (Error err = splitSections(text, sections))
        return err;
    for (const TextSection &section : sections) {
        if (section.name != "frames")
            continue;
        for (size_t i = 0; i < section.lines.size(); ++i) {
            const int line = section.lineNumbers[i];
            std::string name;
            std::string value;
            std::vector<std::string> words;
            SpriteFrame f;
            if (!keyValue(section.lines[i], name, value) || !splitWords(value, words) || words.size() != 6 ||
                !parseNumber(words[0], f.x, 0, width - 1) || !parseNumber(words[1], f.y, 0, height - 1) ||
                !parseNumber(words[2], f.w, 1, width - f.x) || !parseNumber(words[3], f.h, 1, height - f.y) ||
                !parseNumber(words[4], f.handleX, -1024, 1024) || !parseNumber(words[5], f.handleY, -1024, 1024))
                return Error::fail(text::format("line %d: a frame is <name>=<x> <y> <w> <h> <handle x> <handle y>, "
                                                "inside the picture",
                                                line));
            out[name] = f;
        }
    }
    return Error::success();
}

std::string writeSpriteFrames(const SpriteFrames &frames) {
    std::string out = "# Where each sprite frame is in sprites.png (docs/engines/platformer/formats/sprites-ini.md).\n"
                      "[frames]\n";
    for (const auto &[name, f] : frames)
        out += text::format("%s=%d %d %d %d %d %d\n", name.c_str(), f.x, f.y, f.w, f.h, f.handleX, f.handleY);
    return out;
}

} // namespace reluva::platformer
