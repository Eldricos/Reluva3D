// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/tileset.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace reluva::platformer {

/** What a change in the editor is to: the level open, the tiles' settings and groups (tiles.ini), game.ini. */
enum class Part { kLevel, kTiles, kGame };
/** How many Parts there are. */
constexpr int kParts = 3;
/** Some Parts, a bit for each. */
using Parts = uint8_t;
/** A Part's bit in Parts. */
constexpr Parts partBit(Part part) {
    return Parts(1 << int(part));
}

/**
 * The editor's undo and redo. Each step keeps only what it changed: the
 * runs of tiles that changed alike, the objects from the first changed to
 * the last, the level's own settings, tiles' settings, the tile groups and
 * game.ini, each as it was and as it became (docs/engines/platformer/systems/editor.md).
 * What a step changed is found by comparing what's edited with a copy of
 * it as the last step left it, so that no change can be missed.
 */
class EditHistory {
public:
    /** The most it keeps, in steps and in bytes: the oldest steps go first, past either; the newest stays. */
    ///@{
    static constexpr size_t kMaxSteps = 1000;
    static constexpr size_t kMaxBytes = size_t(32) << 20;
    ///@}

    /**
     * Starts afresh from what's edited as it is: nothing to undo or redo,
     * and nothing marked saved. Of the tiles, only their settings and
     * groups are kept, never their picture.
     */
    void reset(const Level &level, const TileSet &tiles, const Project &game);
    /** A change begins: all that changes from here until it's taken is one step. One under way is taken first. */
    void begin(Level &level, TileSet &tiles, Project &game);
    /**
     * Takes the change under way, if any, as a step; one that changed
     * nothing is dropped. What was undone can't be redone after a step.
     */
    void take(Level &level, TileSet &tiles, Project &game);
    /**
     * Undoes the last step, or redoes the last undone, the change under
     * way taken first.
     * @return What it changed; none with nothing to undo or redo.
     */
    ///@{
    Parts undo(Level &level, TileSet &tiles, Project &game);
    Parts redo(Level &level, TileSet &tiles, Project &game);
    ///@}
    /** Marks the part as saved as it is now, with no change under way. */
    void saved(Part part);
    /** Whether the part is as it was when marked saved: no step done or undone since then changed it. */
    bool isSaved(Part part) const;
    /** The tiles' settings and groups, read again from their files, as they are now; no step. */
    void retile(const TileSet &tiles);

    /** Whether a step to undo or redo has a tile numbered `first` or more in the level, before it or after. */
    bool hasTileFrom(int first) const;

    /** Whether a change is under way, not taken yet. */
    bool changing() const { return _changing; }
    /** The steps that can be undone, and redone. */
    ///@{
    size_t undoSteps() const { return _undo.size(); }
    size_t redoSteps() const { return _redo.size(); }
    ///@}
    /** What they all keep, in bytes, about: the sizes of what they hold, and of its text. */
    size_t bytes() const { return _bytes; }

private:
    // Tiles of a plane changed alike: `count` in a row from `at`, in the plane's order, each `before` and now
    // `after`. A fill, or a box drawn with one tile, is a run a row of it, or one for all.
    struct TileRun {
        uint32_t at;
        uint32_t count;
        uint16_t before;
        uint16_t after;
    };
    struct TileChange {
        int tile;
        TileInfo before;
        TileInfo after;
    };
    // What a step changed, as it was and as it became; nothing of what it didn't.
    struct Step {
        uint64_t id = 0; // the history's point once it's done
        Parts changes = 0;
        size_t bytes = 0;
        std::array<std::vector<TileRun>, kPlanes> runs;
        // The planes in full, instead of runs: when the level's size changed, or when runs would take more room.
        bool whole = false;
        std::array<std::vector<uint16_t>, kPlanes> planesBefore;
        std::array<std::vector<uint16_t>, kPlanes> planesAfter;
        std::optional<Level> settingsBefore; // the level's own settings and size, with no tiles or objects
        std::optional<Level> settingsAfter;
        size_t objectsAt = 0; // the objects from here that it replaced, and those it put there
        std::vector<LevelObject> objectsBefore;
        std::vector<LevelObject> objectsAfter;
        std::vector<TileChange> tiles;
        std::optional<std::vector<TileGroup>> groupsBefore; // whole, as there are few
        std::optional<std::vector<TileGroup>> groupsAfter;
        std::optional<Project> gameBefore;
        std::optional<Project> gameAfter;
    };

    static void apply(const Step &step, bool forward, Level &level, std::vector<TileInfo> &tiles,
                      std::vector<TileGroup> &groups, Project &game);
    static size_t bytesOf(const Step &step);
    void trim();
    uint64_t now() const { return _undo.empty() ? _baseId : _undo.back().id; }

    // What's edited as the last step left it.
    Level _level;
    std::vector<TileInfo> _tiles;
    std::vector<TileGroup> _groups;
    Project _game;
    bool _changing = false;
    std::deque<Step> _undo;
    std::vector<Step> _redo; // the last undone at the back
    size_t _bytes = 0;
    uint64_t _lastId = 0;
    uint64_t _baseId = 0;                    // the point with nothing to undo
    std::array<uint64_t, kParts> _savedAt{}; // the point each part was saved at; 0: none in the history
};

} // namespace reluva::platformer
