// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/texts.h"
#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::zero {

/** A colour of the interface's: red, green, blue and alpha. */
using InterfaceColor = std::array<uint8_t, 4>;
/** Two multiplied, rounded, as the program does (0x507dc0). */
InterfaceColor multiply(const InterfaceColor &a, const InterfaceColor &b);

/** Left, top, right and bottom, in pixels. */
struct InterfaceRect {
    float left = 0;
    float top = 0;
    float right = 0;
    float bottom = 0;
};

/** What an object of the interface is. */
enum class InterfaceKind : uint8_t { kContainer, kText, kFlashyText, kImage, kMaskImage, kModel };

/**
 * A thing the scripts put on a screen, and what's within it. Its matrix puts
 * it in what it's in, in pixels: y goes down, and z towards the player
 * (docs/engines/zero/games/swbf/systems/interface.md).
 */
struct InterfaceObject {
    /** One of a kind. */
    explicit InterfaceObject(InterfaceKind what) : kind(what) {}
    virtual ~InterfaceObject() = default;
    InterfaceObject(const InterfaceObject &) = delete;
    InterfaceObject &operator=(const InterfaceObject &) = delete;

    const InterfaceKind kind;
    std::string name; ///< The last part of its full name.
    InterfaceObject *parent = nullptr;
    /** What's within it, as drawn: from the highest order to the lowest. */
    std::vector<std::unique_ptr<InterfaceObject>> children;
    uint8_t order = 128; ///< Less is in front.
    bool visible = true;
    InterfaceColor color{255, 255, 255, 255}; ///< Multiplies that of what's within it too.
    gfx::Mat4 matrix = gfx::identity();
    std::optional<InterfaceRect> hotSpot; ///< Where the mouse is over it.

    /** Adds something within it, behind what has a lower order. */
    InterfaceObject &add(std::unique_ptr<InterfaceObject> child);
    /** Changes its order, and so its place among the others there. */
    void setOrder(uint8_t value);
    /** The object with this name right within it; null without one. */
    InterfaceObject *find(const std::string &wanted) const;
    /** Where it is; `z` is left alone by the first. */
    ///@{
    void setPosition(float x, float y);
    void setPosition(float x, float y, float z);
    ///@}
    /** Turns it, before what turned it already: degrees around each axis. */
    void rotate(float x, float y, float z);
    /** What it covers, for a hot spot. */
    virtual InterfaceRect displayRect() const { return {}; }
};

/** What an object right on a screen is in: its place is a share of the screen's size. */
struct InterfaceAnchor : InterfaceObject {
    InterfaceAnchor() : InterfaceObject(InterfaceKind::kContainer) {}
    float screenX = 0;
    float screenY = 0;
    bool safeZone = true; ///< Keeps clear of a television's edges, which on the PC changes nothing.
};

/** Text in a box. */
struct InterfaceText : InterfaceObject {
    /** Where a text is in its box: from left to right, and from top to bottom. */
    ///@{
    enum class Across : uint8_t { kLeft, kRight, kCentre };
    enum class Down : uint8_t { kTop, kBottom, kCentre };
    ///@}
    /**
     * Where a line that's too long breaks. The last two make one space of
     * several, and draw what passes the box's edge.
     */
    enum class Break : uint8_t { kNone, kWord, kNoneReformat, kWordReformat };
    /** How its characters look. */
    enum class Style : uint8_t { kNormal, kGlow, kSelected };
    /** A line as it's laid out. */
    struct Line {
        std::u16string text;
        int width = 0;
    };

    /** A plain text, or the base of a flashy one. */
    explicit InterfaceText(InterfaceKind what = InterfaceKind::kText) : InterfaceObject(what) {}

    std::u16string text;
    const Font *font = nullptr; ///< Not its own; null draws nothing.
    float scaleX = 1;
    float scaleY = 1;
    int boxWidth = 0; ///< 0: none.
    int boxHeight = 0;
    int spacing = 1; ///< Between characters, and
    int leading = 0; ///< between lines.
    Across across = Across::kLeft;
    Down down = Down::kTop;
    Break breaks = Break::kWord;
    Style style = Style::kNormal;

    /** A character's advance, scaled. */
    int advance(const Glyph &glyph) const;
    /** A line's height without the leading, scaled. */
    int lineHeight() const;
    /** The text's lines, of those that fit. */
    std::vector<Line> lines() const;
    /** The width of all its characters, whatever the lines. */
    int extent() const;
    /** Where a line starts, and the top of the first of so many. */
    ///@{
    int lineLeft(const Line &line) const;
    int firstTop(size_t lines) const;
    ///@}
    /** Whether what passes the box's right edge is drawn. */
    bool passesEdge() const { return breaks == Break::kNoneReformat || breaks == Break::kWordReformat; }
    /** What a tab goes to a multiple of. */
    int tabWidth() const;
    InterfaceRect displayRect() const override;
};

/** Text on a button that unrolls, and then shows its text. */
struct InterfaceFlashyText : InterfaceText {
    /** What it's doing. */
    enum class Phase : uint8_t { kWaiting, kGrowing, kCursor, kMoving, kRevealing, kFading, kDone };

    InterfaceFlashyText() : InterfaceText(InterfaceKind::kFlashyText) {}

    float startDelay = 0; ///< Seconds before it starts.
    std::string left;     ///< The background's textures.
    std::string middle;
    std::string right;
    bool background = false;
    bool mirrored = false; ///< The background's pieces, each left to right.
    bool flipped = false;  ///< Its right end, upside down.
    bool rightJustified = false;
    int width = 0; ///< Of the background; 0: the text's.
    int tail = 0;  ///< How much further the background goes.
    /** The background's place beside the text's: across, down, and how much wider and higher. */
    std::array<int, 4> margins{-2, 1, 4, 3};
    InterfaceColor textColor{255, 255, 255, 255};
    Phase phase = Phase::kDone;
    float time = 0; ///< In its phase.

    /** Starts it again from its delay. */
    void start();
    /** Moves it on. */
    void update(float seconds);
    /** How far through its phase it is, 0 to 1. */
    float progress() const;
};

/** A picture, or part of one; as a mask image, seen through another's alpha. */
struct InterfaceImage : InterfaceObject {
    /** A picture, or one with a mask. */
    explicit InterfaceImage(InterfaceKind what = InterfaceKind::kImage) : InterfaceObject(what) {}
    std::string texture;
    std::string mask;
    InterfaceRect rect;
    InterfaceRect part{0, 0, 1, 1}; ///< Of the texture, 0 to 1.
    bool turned = false;            ///< Its top right and bottom left corners swapped.
    InterfaceRect displayRect() const override { return rect; }
};

/** A model, turning. */
struct InterfaceModel : InterfaceObject {
    InterfaceModel() : InterfaceObject(InterfaceKind::kModel) {}
    std::string model;
    float scale = 1;
    float depth = 1; ///< Nearer or further along the line from the eye.
    float turn = 0;  ///< Degrees, and
    float speed = 0; ///< how many more each frame.
    bool lit = false;
};

/**
 * What the interface is seen with: a camera for which a pixel at z 0 is one
 * of the screen's.
 */
gfx::Mat4 interfaceView(float width, float height);
/** How far the camera is from the screen's plane, in the same pixels. */
float interfaceDistance(float width);
/** Where an object is on a screen of this size: its matrix and those it's within. */
gfx::Mat4 placeOf(const InterfaceObject &object, float width, float height);
/**
 * Where a place on the screen is on an object's plane; nothing if the plane
 * is seen edge on.
 */
std::optional<std::array<float, 2>> onPlane(const InterfaceObject &object, float x, float y, float width, float height);

} // namespace reluva::zero
