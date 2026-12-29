// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The scripts' sprites: pictures loaded by name, shown in the warp at
// angles or on the screen at a place, their frames played. See
// docs/engines/phoenixvr/games/shmummy/systems/sprites.md.

#include "common/types.h"
#include "engines/phoenixvr/game/folder.h"
#include "engines/phoenixvr/render/panorama.h"
#include "image/image.h"

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::phoenixvr {

/** A picture the scripts load by name (`Sprite_Load`), with its frames and its hot point. */
struct Sprite {
    std::string name;                 // in upper case, as the game keeps it
    std::vector<image::Image> frames; // one not loaded is empty
    int hotX = 0;                     // the point placed, from the first frame's top left
    int hotY = 0;
};

/**
 * A sprite shown in a slot: where, and the frames it plays. Frames run
 * from `first` at `rate` a second; past `last` they go back to `loop`,
 * and with `loop` below 0 they don't run.
 */
struct Shown {
    int sprite = -1; // in Sprites, or -1 for none
    float x = 0;     // on the screen, in pixels of the 640 x 480 window; in the warp, the yaw in radians
    float y = 0;     // the same down, or the pitch
    int first = 0;
    int last = 0;
    int loop = -1;
    float rate = 25;
    float frame = 0; // the frame now, a fraction on the way to the next
};

/**
 * The sprites the scripts load (256, by name: 0x43d8b0), and the ones
 * shown: 127 slots in the warp, at angles (0x43de50), and 127 on the
 * screen (0x43dd20).
 */
class Sprites {
public:
    static constexpr int kCount = 256;
    static constexpr int kSlots = 127;

    /** The colours the sprites' pictures are read and drawn in (kHigh at first). */
    void setColour(ColourDepth colour) { _colour = colour; }

    /**
     * `Sprite_Load(name, file[, frame[, hotX, hotY]])` (0x447500,
     * 0x43d8b0): the level's picture `file` as the sprite's frame
     * (`frame` 0 when not given, and the sprite then loaded afresh), its
     * hot point the middle unless given.
     */
    Error load(const Folder &level, std::string_view name, const std::string &file, std::optional<int> frame,
               std::optional<std::pair<int, int>> hot);

    /** Puts a picture in as a sprite's frame, as load() does with a file's. */
    Error add(std::string_view name, image::Image picture, std::optional<int> frame,
              std::optional<std::pair<int, int>> hot);

    /** `Sprite_Load(name)`: the sprite let go (0x43dc00), and taken out of the slots showing it. */
    void close(std::string_view name);

    /** A sprite by its name, in any case, or nullptr. */
    const Sprite *find(std::string_view name) const;

    /**
     * Shows a sprite in a warp slot (`inWarp`, its place yaw and pitch in
     * radians) or a screen one, or, with the name "", empties the slot.
     * False, and the slot kept, if there is no such slot or sprite.
     */
    bool show(bool inWarp, int slot, std::string_view name, const Shown &place);

    /** Empties a slot. */
    void hide(bool inWarp, int slot);

    /** Empties every warp slot, as going to a warp does (0x43d490). */
    void hideWarp();

    /** Empties screen slots 0 to 100, as showing or taking away a panel does (0x40c4aa, 0x40c59c). */
    void hideScreen();

    /** A slot, or nullptr if there's no such slot. */
    const Shown *slot(bool inWarp, int slot) const;

    /**
     * Whether the pointer, at (yaw, pitch), is over each warp slot's
     * sprite (0x44bbf0): within its picture, placed where its angles are
     * seen less its hot point, in pixels of a `width` x `height` view
     * not sized as the drawing is.
     */
    std::vector<bool> under(const ViewAngles &view, int width, int height, float yaw, float pitch) const;

    /** Plays the shown sprites' frames on by `seconds` (0x44be50). */
    void step(float seconds);

    /**
     * Draws the shown sprites over a view (0x44bf90): the warp's, put
     * where their angles are seen, then the screen's, each kind from the
     * last slot to the first, so the first is on top.
     */
    void draw(Surface &out, const ViewAngles &view) const;

    /** The warp's half of draw(), and the screen's. */
    ///@{
    void drawWarp(Surface &out, const ViewAngles &view) const;
    void drawScreen(Surface &out) const;
    ///@}

    /**
     * `Sprite_LoadV`'s number for a sprite's name (0x434500): its place in
     * a list of the names it has loaded, added at the end the first time.
     */
    int number(std::string_view name);

    /** The name numbered `n`, or "" if none is. */
    std::string numbered(float n) const;

    /** The picture a slot shows now, or nullptr. */
    const image::Image *picture(const Shown &shown) const;

    /** The sprite numbered `n`, as a slot's `sprite` gives it, or nullptr. */
    const Sprite *at(int n) const { return n >= 0 && size_t(n) < _sprites.size() ? &_sprites[size_t(n)] : nullptr; }

private:
    int index(std::string_view name) const;

    std::vector<Sprite> _sprites;
    ColourDepth _colour = ColourDepth::kHigh;
    std::array<Shown, kSlots> _warp;
    std::array<Shown, kSlots> _screen;
    std::vector<std::string> _numbered;
};

} // namespace reluva::phoenixvr
