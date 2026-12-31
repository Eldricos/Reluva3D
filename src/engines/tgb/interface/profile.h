// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/fields.h"
#include "engines/tgb/interface/painter.h"
#include "image/image.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::tgb {

class Interface;

/** GuiControlProfile: how a kind of control looks, and some of how it acts. */
class Profile : public FieldObject<Object> {
public:
    enum Justify { kLeft, kRight, kCenter };
    /** Places in `fontColors` that the program itself uses. */
    enum FontColour { kText, kTextOver, kTextOff, kTextSelected, kLink, kLinkOver };

    Profile(Name className, const Fields &fields, Interface &interface);
    static void describe(Fields &fields);

    const Font *font() const;
    /** The theme's picture, and its parts; null and none if the profile hasn't got one. */
    ///@{
    std::shared_ptr<const image::Image> theme() const;
    const std::vector<Rect> &themeParts() const;
    ///@}

    bool tab = false;
    bool takesKeys = false;
    bool isModal = true;
    bool isOpaque = false;
    bool overIsSelected = false;
    Colour fill = {211, 211, 211, 255};
    Colour fillOver = {244, 244, 244, 255};
    Colour fillOff = {244, 244, 244, 255};
    int border = 1;
    int borderThickness = 1;
    Colour borderColour = {40, 40, 40, 100};
    Colour borderColourOver = {128, 128, 128, 255};
    Colour borderColourOff = {64, 64, 64, 255};
    Colour cursorColour;
    std::string fontName = "Arial";
    int fontSize = 14;
    TextColours fontColours = {};
    int justify = kLeft;
    Point textOffset;
    bool fitsWidth = false;
    bool fitsHeight = false;
    bool returnIsTab = false;
    bool numbersOnly = false;
    PathName bitmap;
    Name soundDown = nullptr;
    Name soundOver = nullptr;
    std::string charset = "ANSI";
    std::string profileForChildren;

private:
    Interface &_interface;
    mutable std::string _partsOf; // the picture that the parts are of
    mutable std::vector<Rect> _parts;
};

/** GuiCursor: a mouse pointer. */
class PointerObject : public FieldObject<Object> {
public:
    using FieldObject::FieldObject;
    static void describe(Fields &fields);

    PathName bitmap;
    Point hotSpot;
    float renderOffset[2] = {0, 0}; ///< How far off it's drawn, in its widths, down as well as across.
};

} // namespace reluva::tgb
