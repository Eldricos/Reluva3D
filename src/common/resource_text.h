// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

// The text in a Windows program's menu and dialog resources, read and
// written again (T30), from Microsoft's published descriptions of the
// templates (MENUITEMTEMPLATE, DLGTEMPLATE and DLGTEMPLATEEX, and the
// resource compiler's DLGINIT). Text is UTF-8 here, UTF-16 in a template.

namespace reluva {

/**
 * Each item's text of a menu template (RT_MENU, the standard one), in
 * order, a popup's before its items; a separator's is empty. Fails for an
 * extended template, or one cut short.
 */
Error readMenuText(const std::vector<uint8_t> &menu, std::vector<std::string> &out);

/** The menu with each item's text replaced by the one at its place in `text`; fails if their counts differ. */
Error writeMenuText(const std::vector<uint8_t> &menu, const std::vector<std::string> &text, std::vector<uint8_t> &out);

/**
 * A dialog template's text (DLGTEMPLATE or DLGTEMPLATEEX): its caption,
 * then each item's title, in order; a title given as a number (an icon's,
 * a bitmap's) is empty. Fails for a template cut short.
 */
Error readDialogText(const std::vector<uint8_t> &dialog, std::vector<std::string> &out);

/**
 * The dialog with its caption and titles replaced by `text`, in
 * readDialogText's order; a title given as a number is kept, its place
 * left empty. Fails if the counts differ, or for a number's place with
 * text.
 */
Error writeDialogText(const std::vector<uint8_t> &dialog, const std::vector<std::string> &text,
                      std::vector<uint8_t> &out);

/**
 * A Windows 3 dialog template's text (an NE program's), as readDialogText
 * gives a PE one's: its caption, then each item's title, in order, as the
 * template's bytes, in the program's code page; a title given as a number
 * is empty. Fails for a template cut short.
 */
Error readWin3DialogText(const std::vector<uint8_t> &dialog, std::vector<std::string> &out);

/**
 * The Windows 3 dialog with its caption and titles replaced by `text`, in
 * readWin3DialogText's order and code page; a title given as a number is
 * kept, its place left empty. Fails if the counts differ, for a number's
 * place with text, or for a text with a 0 byte.
 */
Error writeWin3DialogText(const std::vector<uint8_t> &dialog, const std::vector<std::string> &text,
                          std::vector<uint8_t> &out);

/**
 * Where a dialog template's window and controls are, in dialog units,
 * and what each control is.
 */
struct DialogLayout {
    /** A place: its left, top, width and height. */
    struct Box {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };
    struct Control {
        /** Its class by name, lower case; a predefined one given as a number by its name ("static"). */
        std::string className;
        uint32_t style = 0;
        Box box;
        /** The id the program knows it by (a DLGINIT entry's control). */
        uint32_t id = 0;
    };
    uint32_t style = 0;
    Box box;
    std::vector<Control> controls;
};

/** The template's layout (DLGTEMPLATE or DLGTEMPLATEEX); fails for one cut short. */
Error readDialogLayout(const std::vector<uint8_t> &dialog, DialogLayout &out);

/**
 * A Windows 3 template's layout, as readDialogLayout's: the classes named
 * by number given by their names ("static"); fails for one cut short.
 */
Error readWin3DialogLayout(const std::vector<uint8_t> &dialog, DialogLayout &out);

/**
 * The dialog with the places in `layout`, its own and each control's;
 * the rest kept. Fails if the counts of controls differ.
 */
Error writeDialogLayout(const std::vector<uint8_t> &dialog, const DialogLayout &layout, std::vector<uint8_t> &out);

/**
 * An entry of a dialog's DLGINIT resource: a message sent to one of its
 * controls as it opens, as a combo box's lines are added (0x403, the
 * 16-bit CB_ADDSTRING, which the resource compiler writes).
 */
struct DialogInitEntry {
    uint16_t control = 0;
    uint16_t message = 0;
    /** The message's data, a line in the program's code page, its 0 left out. */
    std::string data;
};

/** The entries of a DLGINIT resource, to its 0 end. */
Error readDialogInit(const std::vector<uint8_t> &init, std::vector<DialogInitEntry> &out);

/** A DLGINIT resource of these entries. */
std::vector<uint8_t> writeDialogInit(const std::vector<DialogInitEntry> &entries);

} // namespace reluva
