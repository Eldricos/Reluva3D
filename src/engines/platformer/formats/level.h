// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/platformer/formats/text_file.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** A tile's size, in pixels, each way. */
constexpr int kTileSize = 16;
/** The most tiles a level has each way. */
constexpr int kMaxLevelSize = 1024;
/** The most tiles a tileset has; 0 is always the empty one. */
constexpr int kMaxTiles = 4096;
/** The most objects a level has. */
constexpr int kMaxObjects = 20000;

/** The longest par a level has, in seconds: ten hours. */
constexpr int kMaxPar = 36000;

/** A level's two planes of tiles: the one behind, and the one in front that's solid. */
enum Plane { kBackPlane, kFrontPlane, kPlanes };

/** The most backdrop layers a level has. */
constexpr int kMaxBackdrops = 8;
/** The fastest a backdrop layer moves, in percent of the view's move. */
constexpr int kMaxBackdropSpeed = 200;
/** The furthest a backdrop layer is moved up or down from its anchor, in pixels. */
constexpr int kMaxBackdropY = 4096;

/** How a backdrop layer repeats to fill the view. */
enum class BackdropRepeat { kBoth, kAcross, kNone };

/**
 * One picture behind a level's tiles, moving at a speed of its own as the
 * view does, for depth (docs/engines/platformer/formats/lvl.md#backdrops).
 */
struct Backdrop {
    std::string file;    // a picture in the project's folder
    int speed = 50;      // across, in percent of the view's move: 0 stays put, 100 moves with the tiles
    int vspeed = 50;     // up and down, the same
    bool bottom = false; // its foot placed by the level's foot, else its top by the level's top
    int y = 0;           // pixels further down from there
    BackdropRepeat repeat = BackdropRepeat::kBoth;

    /** Equal when every field is. */
    bool operator==(const Backdrop &) const = default;
};

/** What a level is: one played from the side, or a world map walked over from above. */
enum class LevelKind { kLevel, kMap };

/**
 * A thing placed in a level, at a tile: the player's start, an item, an
 * enemy, a mechanism. What each type is and which properties it takes is
 * game/objects.h's.
 */
struct LevelObject {
    std::string type;
    int x = 0; // in tiles, its top left
    int y = 0;
    int w = 1; // in tiles: a door's or a bridge's area; 1 for most
    int h = 1;
    std::map<std::string, std::string> props;

    /** A property's value, or `fallback` when it isn't set. */
    std::string prop(const std::string &key, const std::string &fallback = {}) const;
    /** A property as a whole number, or `fallback` when it isn't set or isn't one. */
    int number(const std::string &key, int fallback) const;
    /** Equal when every field is. */
    bool operator==(const LevelObject &) const = default;
};

/** One level or world map of a game, as its .lvl file holds it. */
struct Level {
    std::string name = "Untitled";
    LevelKind kind = LevelKind::kLevel;
    int width = 0;
    int height = 0;
    std::string music;                                 // a file in the project's music/ folder; empty: none
    Color sky = {0, 0, 0};                             // behind every tile
    std::vector<Backdrop> backdrops;                   // the farthest first
    std::string next;                                  // the level that follows, in a game without a map
    bool final = false;                                // leaving it by its exit wins the game
    int par = 0;                                       // seconds to finish it in for a time bonus; 0: none
    std::array<std::vector<uint16_t>, kPlanes> planes; // width x height tile numbers, rows top first
    std::vector<LevelObject> objects;
    UnusedLines unused; // [level]'s keys and the sections the engine doesn't know

    /** Makes it `w` x `h` tiles, every one empty, with no objects. */
    void create(int w, int h);
    /**
     * Makes it `w` x `h` tiles, keeping the tiles and objects that still
     * fit, moved by (`dx`, `dy`) tiles: grown on the left by giving dx > 0.
     */
    void resize(int w, int h, int dx = 0, int dy = 0);

    /** Whether (x, y) is a tile of the level. */
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < width && y < height; }
    /** A plane's tile at (x, y); 0 outside the level. */
    uint16_t tile(Plane plane, int x, int y) const {
        return inside(x, y) ? planes[plane][size_t(y) * size_t(width) + size_t(x)] : 0;
    }
    /** Sets a plane's tile at (x, y); nothing outside the level. */
    void setTile(Plane plane, int x, int y, uint16_t tile) {
        if (inside(x, y))
            planes[plane][size_t(y) * size_t(width) + size_t(x)] = tile;
    }

    /** Equal when every field is. */
    bool operator==(const Level &) const = default;
};

/**
 * Reads a level from its text: a [level] section of properties, a
 * [background] and a [foreground] section of rows of tile numbers, and an
 * [objects] section, a line for each (docs/engines/platformer/formats/lvl.md).
 * Other keys of [level], and other sections, are kept in Level::unused.
 * @param tiles How many tiles the tileset has: a larger number is refused.
 * @return An error naming the line at fault; `out` is then empty.
 */
Error parseLevel(std::string_view text, Level &out, int tiles = kMaxTiles);

/**
 * Reads the [background] and [foreground] rows (with `planes`) and the
 * [objects] lines of a file's sections into `level`, made its size
 * already, as parseLevel does: a stamp's are a level's
 * (docs/engines/platformer/formats/stamp.md).
 * @return An error naming the line at fault.
 */
Error parseLevelParts(const std::vector<TextSection> &sections, Level &level, int tiles, bool planes);
/** The sections parseLevelParts reads, written: each after a blank line. */
std::string writeLevelParts(const Level &level, bool planes);

/** A level as parseLevel reads it back. */
std::string writeLevel(const Level &level);

/** Reads a level's file; the same as parseLevel, its name in the message. */
Error loadLevel(const std::filesystem::path &file, Level &out, int tiles = kMaxTiles);

/**
 * Writes a level's file, the old one replaced only once the new one is
 * whole, with the comments of the file it replaces kept (keepComments).
 * @param commentsFrom The file whose comments to keep, when it isn't `file` (a level saved under a new name).
 */
Error saveLevel(const std::filesystem::path &file, const Level &level, const std::filesystem::path &commentsFrom = {});

/** How a level file's sections' lines are matched, to keep comments with them: rows, objects or keys. */
LineKind levelLines(std::string_view section);

/**
 * A backdrop layer as a level file's `backdrop` key gives it: the
 * picture's file, then any of speed=, vspeed=, anchor=, y= and repeat=.
 * @return Whether it's one.
 */
bool parseBackdrop(std::string_view value, Backdrop &out);
/** A backdrop layer as parseBackdrop reads it back: only what isn't the default after the file. */
std::string writeBackdrop(const Backdrop &backdrop);

/** The name for a LevelKind in a level's file, and back. */
///@{
const char *levelKindName(LevelKind kind);
bool parseLevelKind(std::string_view name, LevelKind &out);
///@}

} // namespace reluva::platformer
