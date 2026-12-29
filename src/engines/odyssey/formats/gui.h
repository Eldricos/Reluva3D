// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A menu's layout, a GFF of kind "GUI " (docs/engines/odyssey/games/kotor/
// formats/gui.md): a panel and the controls on it, each with its place,
// its border, its look when the pointer is over it, and its text.

#include "engines/odyssey/formats/gff.h"

#include "common/types.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::odyssey {

/** A control's kind, its CONTROLTYPE (gui.md). */
enum class GUIControlType : int32_t {
    kPanel = 2,
    kLabel = 4,
    kHighlightLabel = 5, ///< A label with a HILIGHT
    kButton = 6,
    kToggle = 7, ///< A button that stays selected
    kSlider = 8,
    kScrollBar = 9,
    kProgressBar = 10,
    kListBox = 11,
};

/** A border, a HILIGHT, a SELECTED or a HILIGHTSELECTED struct. */
struct GUIBorder {
    std::string corner; ///< Textures, by resref; "" for none.
    std::string edge;
    std::string fill;
    int32_t fillStyle = 0;
    int32_t dimension = 0; ///< The edge's width, in pixels
    int32_t innerOffset = 0;
    std::array<float, 3> color{1, 1, 1};
    bool pulsing = false;
};

/** A THUMB or DIR: a picture drawn whole, a scroll bar's arrow or thumb. */
struct GUIImage {
    std::string image;
    int32_t alignment = 0;
    int32_t drawStyle = 0;
    int32_t flipStyle = 0;
    float rotate = 0;
};

/** A control's TEXT. */
struct GUIText {
    std::string font;
    std::string text;
    uint32_t strref = 0xffffffff; ///< Into the talk table, or none
    int32_t alignment = 0;        ///< 1, 2, 4: left, centre, right; plus 8, 16, 32: top, middle, bottom
    std::optional<std::array<float, 3>> color;
    bool pulsing = false;
};

/** A place on the screen, in the layout's pixels from its top left. */
struct GUIExtent {
    int32_t left = 0;
    int32_t top = 0;
    int32_t width = 0;
    int32_t height = 0;
};

/** A control, and the parts some kinds have. */
struct GUIControl {
    int32_t type = 0; ///< A GUIControlType, kept as the file gives it
    int32_t id = -1;
    std::string tag;
    GUIExtent extent;
    std::optional<GUIBorder> border;
    std::optional<GUIBorder> highlight;
    std::optional<GUIBorder> selected;
    std::optional<GUIBorder> highlightSelected;
    std::optional<GUIText> text;
    std::optional<std::array<float, 3>> color;
    std::optional<float> alpha;
    bool isSelected = false;
    // Sliders, scroll bars and progress bars.
    int32_t maxValue = 0;
    int32_t curValue = 0;
    std::optional<GUIImage> thumb; ///< A slider's or scroll bar's
    std::optional<GUIImage> dir;   ///< A scroll bar's arrows
    int32_t drawMode = 0;          ///< A scroll bar's: 1 draws only the arrows that can be used
    std::optional<GUIBorder> progress;
    bool startFromLeft = false;
    // List boxes: the item each row copies, and its scroll bar.
    std::vector<GUIControl> protoItem; ///< One or none
    std::vector<GUIControl> scrollBar; ///< One or none
    int32_t padding = 0;
};

/** A layout: its panel, and the controls on it, in the file's order. */
class GUILayout {
public:
    /** Reads a GUI file's tree; Error if it isn't one, or has no panel. */
    Error read(const GFF &gff);

    const GUIControl &panel() const { return _panel; }
    const std::vector<GUIControl> &controls() const { return _controls; }
    /** The control tagged `tag`, case ignored; nullptr if none. */
    const GUIControl *find(std::string_view tag) const;

private:
    GUIControl _panel;
    std::vector<GUIControl> _controls;
};

/** Reads one control from its struct, with what it holds. */
GUIControl readGUIControl(const GFFStruct &s);

} // namespace reluva::odyssey
