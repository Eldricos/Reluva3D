// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Sprite tables (`.spr`): the sprites cut from textures, their animations,
// the lights and particle emitters built from them, and the damage decals'
// materials, as Mad3D's text file parser reads them. See
// docs/engines/stlegacy/formats/spr.md.

#include "common/types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::stlegacy {

/** A sprite: a rectangle of a texture, measured in the reference size in force. */
struct Sprite {
    std::string name;
    /** The texture's name, without an extension: GameFiles::findTexture() finds it. */
    std::string texture;
    int32_t u = 0;
    int32_t v = 0;
    int32_t width = 0;
    int32_t height = 0;
    /** How many of the six fields from the name to the height the line had: the rest are 0. */
    int fields = 0;
    /** The `@referenceWidth` and `@referenceHeight` in force; 0 where the file set none. */
    int32_t referenceWidth = 0;
    int32_t referenceHeight = 0;
    /** The `@tmaterial` in force: "default" where the file set none (0x58ccfe). */
    std::string material = "default";
    /** Kinds of Flags. */
    uint32_t flags = 0;
    /** The animations its `@anim` options name, in order. */
    std::vector<std::string> animations;
    /** Its `@effect` option's shader, empty when none. */
    std::string effect;
    float originX = 0;
    float originY = 0;
    int line = 0;

    /** Its options with no value (0x58c760). */
    enum Flags : uint32_t {
        kCursor = 0x1,
        kOrigin = 0x2,
        kTileU = 0x4,
        kTileV = 0x8,
        kSnapToPixel = 0x10,
        kOverbright = 0x20,
    };
};

/** What an animation changes, by its channel line's first word (0x58d770). */
enum class SpriteChannel { kDraw, kIntensity, kColor, kSpriteColor, kOffset, kUOffset, kVOffset, kWidth, kTexture };

/** How an animation's keys are read: the value kind 0x58d770 gives each channel. */
enum class SpriteKeyKind {
    kSwitch, ///< an integer, on when not 0 (draw)
    kColor,  ///< `(r,g,b)` (color, sprite_color)
    kPoint,  ///< two integers, in the reference's pixels (offset)
    kReal,   ///< a number (intensity, u_offset, v_offset, width)
    kNone,   ///< no key lines: made from the texture (texture)
};

/** A key: its time, given when the animation has a length, and its value's numbers. */
struct SpriteKey {
    float time = 0;
    std::vector<float> value;
};

/** An `@animation` block. */
struct SpriteAnimation {
    std::string name;
    SpriteChannel channel = SpriteChannel::kDraw;
    int32_t keyCount = 0;
    /** Seconds; 0 means the key lines give no times. */
    float length = 0;
    /** As the file spells it: step, linear, tiled_linear, blend or exponential. */
    std::string interpolation;
    /** `exponential`'s rate. */
    float rate = 0;
    /** `@auto`'s pattern (square, row, column or scalar), which makes the keys; empty when none. */
    std::string autoKeys;
    /** `@textureaddress`: clamp, wrap or mirror; empty when none. */
    std::string textureAddress;
    bool noLoop = false;
    bool realTime = false;
    /** The keys read from lines, when the channel takes them and there's no `@auto`. */
    std::vector<SpriteKey> keys;
    /** Of those, the lines that were blank: the program reads one as a key of 0. */
    int blankKeys = 0;
    int line = 0;
};

/** An `@sprite_node`: a light or a sprite placed by a model's sprite node. */
struct SpriteNode {
    std::string name;
    std::string sprite;
    /** "const" for none. */
    std::string animation;
    float size[2] = {};
    float color[3] = {};
    /** The last field: "light", "billboard", or empty. */
    std::string kind;
    int line = 0;
};

/** An `@emitter` or `@decalmaterial` block: its name and its settings, in order. */
struct SpriteBlock {
    std::string name;
    /** Each line's first word and the one after it, as the file has them. */
    std::vector<std::pair<std::string, std::string>> settings;
    /** Whether its end line (`@end_emitter`, `@end`) came before the file's end. */
    bool ended = false;
    int line = 0;
};

/** Something in a table the program would warn of, by line. */
struct SpriteProblem {
    int line = 0;
    std::string message;
};

/** One thing a table defines or includes, in the file's order. */
struct SpriteItem {
    enum class Kind { kInclude, kSprite, kAnimation, kNode, kEmitter, kDecal };
    Kind kind = Kind::kSprite;
    /** Into the table's list of that kind. */
    size_t index = 0;
};

/** A sprite table, read as Mad3D's text file parser reads one (0x590370). */
struct SpriteTable {
    std::vector<std::string> includes;
    std::vector<Sprite> sprites;
    std::vector<SpriteAnimation> animations;
    std::vector<SpriteNode> nodes;
    std::vector<SpriteBlock> emitters;
    std::vector<SpriteBlock> decals;
    std::vector<SpriteItem> order;
    std::vector<SpriteProblem> problems;
};

/**
 * Reads a sprite table. Lines split on LF, a CR before it dropped; a line
 * whose first character but blanks is `#` is passed over (0x590100). Words
 * end at white space or `=`, which goes with them (0x590050). The first
 * line must start `sprite_table`; then each line is an `@include`, a
 * directive (0x58dd80), or a sprite. Lines the program warns of, and
 * blocks it drops, go in `problems`; the rest is read as it reads it.
 * @return An error only when the file isn't a sprite table.
 */
Error parseSpriteTable(std::string_view text, SpriteTable &out);

/** A channel's key kind. */
SpriteKeyKind spriteKeyKind(SpriteChannel channel);

/** A channel's name, as the file spells it. */
const char *spriteChannelName(SpriteChannel channel);

} // namespace reluva::stlegacy
