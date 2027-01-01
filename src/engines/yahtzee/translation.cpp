// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/translation.h"

#include "engines/yahtzee/gdi.h"
#include "engines/yahtzee/ui_fonts.h"

#include "common/fs.h"
#include "common/own_text.h"
#include "common/pe.h"
#include "common/resource_text.h"
#include "common/stream.h"
#include "emulation/x86/win32.h"
#include "graphics/font_letters.h"
#include "graphics/help_viewer.h"
#include "graphics/text_letters.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <utility>

namespace reluva::yahtzee {

namespace {

constexpr uint32_t kMenu = 4;
constexpr uint32_t kDialog = 5;
constexpr uint32_t kDialogInit = 240;

// The words before a resource's number in a key: "menu 158.4".
std::string_view kindName(uint32_t type) {
    switch (type) {
    case kMenu:
        return "menu";
    case kDialog:
        return "dialog";
    default:
        return "combo";
    }
}

std::string itemKey(uint32_t type, uint32_t name, size_t index) {
    return std::string(kindName(type)) + " " + std::to_string(name) + "." + std::to_string(index);
}

// A key's resource and place: "dialog 376.7" is dialog 376's eighth text.
struct ItemPlace {
    uint32_t type = 0;
    uint32_t name = 0;
    size_t index = 0;
};

std::optional<ItemPlace> itemPlace(std::string_view key) {
    for (const uint32_t type : {kMenu, kDialog, kDialogInit}) {
        const std::string prefix = std::string(kindName(type)) + " ";
        if (key.substr(0, prefix.size()) != prefix)
            continue;
        const std::string rest(key.substr(prefix.size()));
        char *end = nullptr;
        const unsigned long name = std::strtoul(rest.c_str(), &end, 10);
        if (*end != '.')
            return std::nullopt;
        const char *index = end + 1;
        const unsigned long at = std::strtoul(index, &end, 10);
        if (*end || end == index)
            return std::nullopt;
        return ItemPlace{type, uint32_t(name), size_t(at)};
    }
    return std::nullopt;
}

// A string that names one of the game's files ("english\clstop.bmp"),
// which it opens by it: no words to translate.
bool fileName(std::string_view text) {
    const size_t dot = text.rfind('.');
    return text.find(' ') == std::string_view::npos && dot != std::string_view::npos && dot > 0 &&
           text.size() - dot == 4;
}

// What the program fills into a line, which a translation has to keep in
// order: printf's conversions ("%d", "%-5.2f") and MFC's numbered places
// ("%1").
std::string conversions(std::string_view text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '%')
            continue;
        // printf's: flags, width, precision, size, then its letter.
        size_t end = i + 1;
        const auto skip = [&](std::string_view of) {
            while (end < text.size() && of.find(text[end]) != std::string_view::npos)
                ++end;
        };
        skip("-+ #0");
        skip("0123456789");
        if (end < text.size() && text[end] == '.') {
            ++end;
            skip("0123456789");
        }
        skip("hlL");
        if (end >= text.size() || std::string_view("%cdiouxXsSeEfgGpn").find(text[end]) == std::string_view::npos) {
            // MFC's: a number alone. Anything else is a plain '%'.
            end = i + 1;
            skip("0123456789");
            if (end == i + 1)
                continue;
            out += text.substr(i, end - i);
            i = end - 1;
            continue;
        }
        if (text[end] != '%') // "%%" is a '%', nothing filled in
            out += text.substr(i, end - i + 1);
        i = end;
    }
    return out;
}

// One resource's texts as the adapter reads them, for text() and fill().
Error resourceText(uint32_t type, const std::vector<uint8_t> &data, std::vector<std::string> &out) {
    if (type == kMenu)
        return readMenuText(data, out);
    if (type == kDialog)
        return readDialogText(data, out);
    std::vector<DialogInitEntry> entries;
    if (Error e = readDialogInit(data, entries))
        return e;
    out.clear();
    // The program's English edition is in Windows-1252.
    for (const DialogInitEntry &entry : entries)
        out.push_back(text::windows1252ToUtf8(entry.data));
    return Error::success();
}

// The program builds its menus itself, from the template, keeping each
// UTF-16 unit's low byte as its letter, up to 99 of them and stopping at a
// 0 (0x40aebb). So a menu's text is written as its bytes in the code page,
// each as the unit U+00XX, which that gives back.
constexpr size_t kMenuLetters = 99;

std::string menuUnits(std::string_view utf8, text::CodePage codePage) {
    std::string out;
    for (const char byte : text::toCodePage(utf8, codePage)) {
        const auto b = uint8_t(byte);
        if (b < 0x80) {
            out.push_back(char(b));
        } else {
            out.push_back(char(0xc0 | b >> 6));
            out.push_back(char(0x80 | (b & 0x3f)));
        }
    }
    return out;
}

// DS_SETFONT: the emulator's dialog units, then, are MS Sans Serif's
// (Win32Process::makeDialog).
constexpr uint32_t kDialogSetFont = 0x40;

// How a control's title is drawn (gdi.cpp's control painting): the
// pixels its area leaves out across and down, and whether it wraps.
struct LabelArea {
    int across = 0;
    int down = 0;
    bool wrap = false;
};

std::optional<LabelArea> labelArea(const DialogLayout::Control &control) {
    const uint32_t type = control.style & 0x1f;
    if (control.className == "static")
        return LabelArea{0, 0, type <= 2};
    if (control.className != "button")
        return std::nullopt;
    switch (control.style & 0xf) {
    case 0:
    case 1: // a push button's, inside its edge; BS_MULTILINE wraps
        return LabelArea{6, 4, (control.style & 0x2000) != 0};
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 9: // beside a check box or a radio button
        return LabelArea{18, 0, false};
    case 7: // a group box's, on its top edge
        return LabelArea{10, 0, false};
    default: // owner-drawn: its title isn't drawn
        return std::nullopt;
    }
}

bool labelFits(std::string_view title, const DialogLayout::Control &control, const LabelArea &area, int width,
               int height, const font::ExtraLetters &letters) {
    const std::string caption =
        (control.className == "static" && (control.style & 0x80)) ? std::string(title) : captionText(title);
    const int across = width - area.across;
    const auto lines = textLines(caption, kDialogFont, across, area.wrap, &letters);
    for (const auto line : lines)
        if (kDialogFont.measure(line, letters) > across)
            return false;
    // A group box's title sits on its edge: one line, whatever its height.
    if ((control.style & 0xf) == 7 && control.className == "button")
        return lines.size() == 1;
    return kDialogFont.inkHeight() + (int(lines.size()) - 1) * kDialogLineHeight <= height - area.down;
}

bool overlaps(int a, int aSize, int b, int bSize) {
    return a < b + bSize && b < a + aSize;
}

bool encloses(const DialogLayout::Box &outer, const DialogLayout::Box &inner) {
    return outer.x <= inner.x && outer.y <= inner.y && inner.x + inner.width <= outer.x + outer.width &&
           inner.y + inner.height <= outer.y + outer.height;
}

/**
 * The dialog with each control whose title (`text`, as readDialogText
 * orders it, drawn with `letters` where Reluva's font has none) doesn't
 * fit made wider, then taller, then, a left-aligned label, moved left,
 * as far as its dialog, its group box and its neighbours leave room;
 * one alone in its row with the dialog made wider too. `unfit` gets the
 * places in `text` of those that still don't.
 */
Error fitLabels(const std::vector<uint8_t> &dialog, const std::vector<std::string> &text,
                const font::ExtraLetters &letters, std::vector<uint8_t> &out, std::vector<size_t> *unfit = nullptr) {
    out = dialog;
    DialogLayout layout;
    if (Error e = readDialogLayout(dialog, layout))
        return e;
    if (text.size() != layout.controls.size() + 1)
        return Error::fail("The dialog has " + std::to_string(layout.controls.size() + 1) + " texts, not " +
                           std::to_string(text.size()));
    const bool shell = layout.style & kDialogSetFont;
    const int baseX = shell ? 6 : 8;
    const int baseY = shell ? 13 : 16;
    const auto px = [baseX](int units) { return units * baseX / 4; };
    const auto py = [baseY](int units) { return units * baseY / 8; };
    bool changed = false;
    for (size_t i = 0; i < layout.controls.size(); ++i) {
        DialogLayout::Control &control = layout.controls[i];
        const std::string &title = text[i + 1];
        const auto area = labelArea(control);
        if (!area || title.empty())
            continue;
        const auto fits = [&](const DialogLayout::Box &b) {
            return labelFits(title, control, *area, px(b.width), py(b.height), letters);
        };
        if (fits(control.box))
            continue;
        // As far as the dialog's margin, the label's own on its side up
        // to the usual 7 units, and the controls beside it.
        const DialogLayout::Box was = control.box;
        int left = std::min(was.x, 7);
        int right = layout.box.width - std::min(was.x, 7);
        int bottom = layout.box.height - std::min(was.x, 7);
        // Whether a control is beside it or a group box around it: the
        // dialog can't grow for it then.
        bool alone = true;
        const auto limitsBeside = [&](const DialogLayout::Box &b) {
            for (size_t j = 0; j < layout.controls.size(); ++j) {
                const DialogLayout::Box &other = layout.controls[j].box;
                if (j == i)
                    continue;
                const bool group = layout.controls[j].className == "button" && (layout.controls[j].style & 0xf) == 7;
                if (group && encloses(other, was)) {
                    left = std::max(left, other.x + 4);
                    right = std::min(right, other.x + other.width - 4);
                    bottom = std::min(bottom, other.y + other.height - 4);
                    alone = false;
                    continue;
                }
                if (overlaps(other.y, other.height, b.y, b.height)) {
                    if (other.x >= was.x + was.width) {
                        right = std::min(right, other.x - 2);
                        alone = false;
                    } else if (other.x + other.width <= was.x) {
                        left = std::max(left, other.x + other.width + 2);
                        alone = false;
                    }
                }
                if (overlaps(other.x, other.width, b.x, b.width) && other.y >= was.y + was.height)
                    bottom = std::min(bottom, other.y - 1);
            }
        };
        limitsBeside(was);
        // A static label by its alignment, a push button's title centred;
        // a check box's or a group box's stays where it starts.
        const bool label = control.className == "static";
        const bool pushButton = !label && (control.style & 0xf) <= 1;
        const uint32_t type = control.style & 0x1f;
        const int align = label ? (type == 1 || type == 2 ? int(type) : 0) : pushButton ? 1 : 0;
        DialogLayout::Box box = was;
        // Wider: a centred title both ways, a right-aligned one leftwards,
        // a left-aligned one rightwards.
        while (!fits(box)) {
            const bool growLeft = align == 2 || (align == 1 && box.x - left >= right - (box.x + box.width));
            if (growLeft && box.x > left)
                --box.x, ++box.width;
            else if (align != 2 && box.x + box.width < right)
                ++box.width;
            else if (align != 0 && box.x > left)
                --box.x, ++box.width;
            else
                break;
        }
        // Then taller, if it wraps.
        if (!fits(box) && area->wrap) {
            limitsBeside(box);
            while (!fits(box) && box.y + box.height < bottom)
                ++box.height;
        }
        // Then a left-aligned label leftwards, out of line with those
        // above and below it, rather than cut.
        if (label && align == 0)
            while (!fits(box) && box.x > left)
                --box.x, ++box.width;
        // Alone in its row, the dialog wider, up to most of the screen
        // (640 pixels): the rest moved by half as much, to stay centred.
        if (!fits(box) && alone) {
            int grown = 0;
            DialogLayout::Box wider = box;
            while (!fits(wider) && px(layout.box.width + grown + 1) <= 600) {
                ++grown;
                ++wider.width;
            }
            if (fits(wider)) {
                layout.box.width += grown;
                for (size_t j = 0; j < layout.controls.size(); ++j)
                    if (j != i)
                        layout.controls[j].box.x += grown / 2;
                box = wider;
                changed = true;
            }
        }
        if (!fits(box) && unfit)
            unfit->push_back(i + 1);
        if (box.x != was.x || box.width != was.width || box.height != was.height) {
            control.box = box;
            changed = true;
        }
    }
    return changed ? writeDialogLayout(dialog, layout, out) : Error::success();
}

Error writeResourceText(uint32_t type, const std::vector<uint8_t> &data, const std::vector<std::string> &textIn,
                        text::CodePage codePage, const font::ExtraLetters &letters, std::vector<uint8_t> &out) {
    if (type == kMenu) {
        std::vector<std::string> units;
        for (const std::string &line : textIn)
            units.push_back(menuUnits(line, codePage));
        return writeMenuText(data, units, out);
    }
    if (type == kDialog) {
        std::vector<uint8_t> written;
        if (Error e = writeDialogText(data, textIn, written))
            return e;
        return fitLabels(written, textIn, letters, out);
    }
    std::vector<DialogInitEntry> entries;
    if (Error e = readDialogInit(data, entries))
        return e;
    for (size_t i = 0; i < entries.size() && i < textIn.size(); ++i)
        entries[i].data = text::toCodePage(textIn[i], codePage);
    out = writeDialogInit(entries);
    return Error::success();
}

// A pack's table keeps no CR: a line the English ends with CR LF has
// them back.
std::string withLineEnds(std::string_view translation, std::string_view english) {
    if (english.find("\r\n") == std::string_view::npos)
        return std::string(translation);
    std::string out;
    for (const char c : translation) {
        if (c == '\n')
            out.push_back('\r');
        out.push_back(c);
    }
    return out;
}

bool translatable(uint32_t type) {
    return type == kMenu || type == kDialog || type == kDialogInit;
}

// How a line of Reluva's own is measured where it's drawn: in the Save and
// Load dialog's fonts, or in the help viewer's fixed font::kAdvance a
// letter, at twice that for its larger lines, or by letters where the
// viewer cuts a line to so many.
enum class Measure { kDialog, kDialogTitle, kViewer, kViewerLarge, kViewerLetters };

struct OwnRoom {
    std::string_view english;
    Measure measure;
    int room; // pixels, or letters for kViewerLetters
    std::string_view where;
};

// The rooms are those of gdi.cpp's Save and Load dialog, a box 394 pixels
// wide, and of graphics/help_viewer.cpp's rectangles. Not here, as neither
// is drawn: "Illustration unavailable." goes only into the HTML a page is
// saved for print as, and "Tab: next link  Enter: follow" only into a
// viewer without printing, and Yahtzee always gives it printing (host.cpp:591).
constexpr OwnRoom kOwnRooms[] = {
    // The title bar, from 10 pixels in to 10 before the box's right (gdi.cpp:598).
    {"Save Game", Measure::kDialogTitle, 374, "the dialog's title"},
    {"Load Game", Measure::kDialogTitle, 374, "the dialog's title"},
    // The list's first row, 5 pixels in from each side of it (gdi.cpp:603).
    {"No saved games", Measure::kDialog, 360, "the list's row"},
    // The line above the name's field, and the one below it (gdi.cpp:617, 634).
    {"File name", Measure::kDialog, 370, "the line"},
    {"Enter a valid filename.", Measure::kDialog, 370, "the line"},
    {"Choose an existing saved game.", Measure::kDialog, 370, "the line"},
    {"A save with this name already exists.", Measure::kDialog, 370, "the line"},
    // The buttons, centred (gdi.cpp:637, 639).
    {"Cancel", Measure::kDialog, 78, "the button"},
    {"Replace", Measure::kDialog, 78, "the button"},
    {"Save", Measure::kDialog, 78, "the button"},
    {"Load", Measure::kDialog, 78, "the button"},
    // The list's heading, cut to half the page's letters (help_viewer.cpp:910).
    {"Yahtzee Help", Measure::kViewerLetters, 49, "the help's title"},
    // The print box's lines, 16 pixels in from each side (help_viewer.cpp:438, 439).
    {"Check that the save folder is writable.", Measure::kViewer, 540, "the print box's line"},
    {"Saved for print", Measure::kViewerLarge, 540, "the print box's line"},
    {"Couldn't save for print", Measure::kViewerLarge, 540, "the print box's line"},
    {"Open this HTML file in a browser and choose Print.", Measure::kViewer, 540, "the print box's line"},
    // Its button, centred (help_viewer.cpp:445).
    {"Done", Measure::kViewer, 90, "the button"},
    // The tabs, from 9 pixels in (help_viewer.cpp:932).
    {"Contents", Measure::kViewer, 79, "the tab"},
    {"Index", Measure::kViewer, 79, "the tab"},
    {"Find", Measure::kViewer, 79, "the tab"},
    // The search field, from 5 pixels in (help_viewer.cpp:941).
    {"Type a keyword", Measure::kViewer, 587, "the search field"},
    {"Search help text", Measure::kViewer, 587, "the search field"},
    // Under the field, to the list's scroll bar (help_viewer.cpp:944).
    {"No matching topics", Measure::kViewer, 576, "the list's row"},
    // The foot, to the Close button beside it (help_viewer.cpp:967).
    {"Up/Down, Enter: read   Esc: close", Measure::kViewer, 499, "the foot"},
    // The buttons, centred (help_viewer.cpp:914-918).
    {"Save for Print", Measure::kViewer, 116, "the button"},
    {"Back", Measure::kViewer, 80, "the button"},
    {"Topics", Measure::kViewer, 85, "the button"},
    {"Close", Measure::kViewer, 93, "the button"},
    // After the page's "lines/lines", to the Print button (help_viewer.cpp:1022).
    {"Tab/Enter: follow link", Measure::kViewer, 135, "the foot"},
};

// A line of Reluva's own too long for where it's drawn, and for its
// English, were that over: what's past the room isn't shown.
std::optional<std::string> ownTooLong(std::string_view english, std::string_view written,
                                      const font::ExtraLetters &letters) {
    const auto place = std::find_if(std::begin(kOwnRooms), std::end(kOwnRooms),
                                    [&](const OwnRoom &r) { return r.english == english; });
    if (place == std::end(kOwnRooms))
        return std::nullopt;
    const auto measure = [&](std::string_view s) {
        switch (place->measure) {
        case Measure::kDialog:
            return kDialogFont.measure(s, letters);
        case Measure::kDialogTitle:
            return kDialogTitleFont.measure(s, letters);
        case Measure::kViewer:
            return int(font::length(s)) * font::kAdvance;
        case Measure::kViewerLarge:
            return int(font::length(s)) * font::kAdvance * 2;
        case Measure::kViewerLetters:
            return int(font::length(s));
        }
        return 0;
    };
    const int room = std::max(place->room, measure(english));
    const int size = measure(written);
    if (size <= room)
        return std::nullopt;
    if (place->measure == Measure::kViewerLetters)
        return std::to_string(size) + " letters, " + std::string(place->where) + " shows its first " +
               std::to_string(room) + ": the rest is cut";
    return std::to_string(size) + " pixels wide, " + std::string(place->where) + " holds " + std::to_string(room);
}

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {
            "the players' names and the Save and Load dialog's name: in the pack's code page; a save's file is named with its bytes"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        for (const std::string_view file : {kProgram, kMfc}) {
            std::vector<uint8_t> bytes;
            PeImage image;
            std::map<uint32_t, std::string> strings;
            std::map<PeResourceId, std::vector<uint8_t>> resources;
            if (files.read(file, bytes) || parsePe(bytes, image) || readPeResources(bytes, image, resources))
                continue;
            if (!readPeStrings(bytes, image, strings))
                for (const auto &[id, english] : strings)
                    if (!english.empty() && !fileName(english))
                        out.push_back(
                            {{std::string(file), std::to_string(id), ""}, english, std::string(kTranslationFont)});
            for (const auto &[id, data] : resources) {
                std::vector<std::string> items;
                if (!translatable(id.first) || resourceText(id.first, data, items))
                    continue;
                for (size_t i = 0; i < items.size(); ++i)
                    if (!items[i].empty())
                        out.push_back({{std::string(file), itemKey(id.first, id.second, i), ""},
                                       items[i],
                                       std::string(kTranslationFont)});
            }
        }
        if (files.has(kOwnTextFile))
            for (const std::string_view line : ownLines())
                out.push_back({{std::string(kOwnTextFile), std::string(line), ""},
                               std::string(line),
                               std::string(kTranslationFont)});
        if (std::vector<uint8_t> bytes; !files.read(kHelpTextFile, bytes))
            for (const auto &[key, english] :
                 readHelpWords(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size())))
                out.push_back({{std::string(kHelpTextFile), key, ""}, english, std::string(kTranslationFont)});
        return out;
    }

    std::string table(std::string_view file) const override {
        if (file == kOwnTextFile)
            return std::string(kOwnTextTable);
        if (file == kHelpTextFile)
            return std::string(kHelpTable);
        return file == kMfc ? "mfc40.tsv" : "yahtzee.tsv";
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        if (filled)
            *filled = 0;
        // Reluva's own files are UTF-8, as Reluva draws them, not the pack's code page.
        if (file == kOwnTextFile) {
            const std::string own = fillOwnText(ownLines(), applied, filled);
            out.assign(own.begin(), own.end());
            return Error::success();
        }
        if (file == kHelpTextFile) {
            const std::string words = writeHelpWords(
                std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), applied, filled);
            out.assign(words.begin(), words.end());
            return Error::success();
        }
        if (file != kProgram && file != kMfc) {
            out = bytes;
            return Error::success();
        }
        PeImage image;
        std::map<PeResourceId, std::vector<uint8_t>> resources;
        if (Error e = parsePe(bytes, image); e || (e = readPeResources(bytes, image, resources)))
            return Error::fail(std::string(file) + ": " + e.message);
        std::map<uint32_t, std::string> english;
        readPeStrings(bytes, image, english);
        std::map<uint32_t, std::string> strings;
        std::map<PeResourceId, std::vector<std::string>> items;
        size_t count = 0;
        for (const auto &[key, translation] : applied) {
            if (key.file != file)
                continue;
            if (const auto place = itemPlace(key.key)) {
                const auto resource = resources.find({place->type, place->name});
                if (resource == resources.end())
                    continue;
                auto [it, fresh] = items.try_emplace(resource->first);
                if (fresh && resourceText(place->type, resource->second, it->second))
                    return Error::fail(std::string(file) + ": resource " + std::to_string(place->name) +
                                       " can't be read");
                if (place->index >= it->second.size() || it->second[place->index].empty())
                    continue;
                it->second[place->index] = translation;
                ++count;
                continue;
            }
            const auto id = uint32_t(std::strtoul(key.key.c_str(), nullptr, 10));
            if (const auto line = english.find(id);
                line != english.end() && conversions(line->second) == conversions(translation)) {
                strings[id] = withLineEnds(translation, line->second);
                ++count;
            }
        }
        std::map<PeResourceId, std::vector<uint8_t>> changed;
        if (Error e = peStringTables(bytes, image, strings, changed))
            return Error::fail(std::string(file) + ": " + e.message);
        font::ExtraLetters letters;
        if (std::any_of(items.begin(), items.end(), [](const auto &item) { return item.first.first == kDialog; }))
            if (Error e = dialogLetters(letters))
                return e;
        for (const auto &[id, texts] : items)
            if (Error e = writeResourceText(id.first, resources.at(id), texts, codePage(), letters, changed[id]))
                return Error::fail(std::string(file) + ": resource " + std::to_string(id.second) + ": " + e.message);
        if (changed.empty()) {
            out = bytes;
            return Error::success();
        }
        if (Error e = replacePeResources(bytes, changed, out))
            return Error::fail(std::string(file) + ": " + e.message);
        if (filled)
            *filled = count;
        return Error::success();
    }

    Error letters(const Archive & /*files*/, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        out.emplace(std::string(kTranslationFont), [extra = font::translationLetters(std::move(made))](
                                                       uint32_t letter) { return font::drawsLetter(letter, extra); });
        return Error::success();
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out = unfitLabels(files, applied);
        font::ExtraLetters letters;
        (void)dialogLetters(letters); // unreadable, it's measured without: the check says so
        for (const TranslatableText &line : text) {
            const auto it = applied.find(line.key);
            if (it == applied.end())
                continue;
            if (line.key.file == kOwnTextFile) {
                if (!ownTextFits(it->second))
                    out.push_back({line.key, "a line here can't hold a line's end or a tab: shown in English"});
                else if (const auto detail = ownTooLong(line.english, it->second, letters))
                    out.push_back({line.key, *detail});
                continue;
            }
            if (line.key.file == kHelpTextFile) {
                if (!helpWordsFit(line.english, it->second))
                    out.push_back({line.key, "a help's line keeps its pictures and links ({picture N}, "
                                             "{link N}...{/link}), each link closed: shown in English"});
                continue;
            }
            const auto place = itemPlace(line.key.key);
            if (!place && conversions(line.english) != conversions(it->second))
                out.push_back({line.key, "the program fills in its " + conversions(line.english) +
                                             ", which a translation has to keep in order: shown in English"});
            if (place && place->type == kMenu && text::toCodePage(it->second, codePage()).size() > kMenuLetters)
                out.push_back({line.key, "the program reads a menu's first " + std::to_string(kMenuLetters) +
                                             " letters: the rest is cut"});
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }

private:
    // The letters dialogs draw where Reluva's font has none, as the game is given them.
    Error dialogLetters(font::ExtraLetters &out) const {
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        out = font::translationLetters(std::move(made));
        return Error::success();
    }

    // A combo box's lines (its dialog's DLGINIT, by the same number) as its
    // closed field shows the one picked: one line from 4 pixels in to the
    // arrow's 18 and 2 more, cut there (gdi.cpp). Its list grows to fit.
    static std::vector<TranslationOverflow>
    unfitComboLines(std::string_view file, const std::map<PeResourceId, std::vector<uint8_t>> &resources,
                    uint32_t dialogName, const std::vector<uint8_t> &dialog,
                    const std::map<TranslationKey, std::string> &applied, const font::ExtraLetters &letters) {
        std::vector<TranslationOverflow> out;
        const auto init = resources.find({kDialogInit, dialogName});
        std::vector<DialogInitEntry> entries;
        DialogLayout layout;
        if (init == resources.end() || readDialogInit(init->second, entries) || readDialogLayout(dialog, layout))
            return out;
        const int baseX = layout.style & kDialogSetFont ? 6 : 8;
        constexpr int kFieldLeaves = 4 + x86::Win32Process::kComboArrowWidth + 2;
        for (size_t i = 0; i < entries.size(); ++i) {
            const TranslationKey key{std::string(file), itemKey(kDialogInit, dialogName, i), ""};
            const auto found = applied.find(key);
            const auto control =
                std::find_if(layout.controls.begin(), layout.controls.end(), [&](const DialogLayout::Control &c) {
                    return c.id == entries[i].control && c.className == "combobox";
                });
            if (found == applied.end() || control == layout.controls.end())
                continue;
            const std::string english = text::codePageToUtf8(entries[i].data, text::CodePage::kWindows1252);
            const int room =
                std::max(control->box.width * baseX / 4 - kFieldLeaves, kDialogFont.measure(english, letters));
            if (const int width = kDialogFont.measure(found->second, letters); width > room)
                out.push_back({key, std::to_string(width) + " pixels wide, the combo box's field shows " +
                                        std::to_string(room) + ": its end cut"});
        }
        return out;
    }

    // The dialogs' titles that don't fit, their controls made as large as their places allow.
    std::vector<TranslationOverflow> unfitLabels(const Archive &files,
                                                 const std::map<TranslationKey, std::string> &applied) const {
        std::vector<TranslationOverflow> out;
        font::ExtraLetters letters;
        if (dialogLetters(letters))
            return out;
        for (const std::string_view file : {kProgram, kMfc}) {
            std::vector<uint8_t> bytes;
            PeImage image;
            std::map<PeResourceId, std::vector<uint8_t>> resources;
            if (files.read(file, bytes) || parsePe(bytes, image) || readPeResources(bytes, image, resources))
                continue;
            for (const auto &[id, data] : resources) {
                std::vector<std::string> items;
                if (id.first != kDialog || readDialogText(data, items))
                    continue;
                bool translated = false;
                for (size_t i = 0; i < items.size(); ++i)
                    if (const auto it = applied.find({std::string(file), itemKey(kDialog, id.second, i), ""});
                        it != applied.end() && !items[i].empty()) {
                        items[i] = it->second;
                        translated = true;
                    }
                for (TranslationOverflow &wide : unfitComboLines(file, resources, id.second, data, applied, letters))
                    out.push_back(std::move(wide));
                std::vector<uint8_t> fitted;
                std::vector<size_t> unfit;
                if (!translated || fitLabels(data, items, letters, fitted, &unfit))
                    continue;
                for (const size_t i : unfit)
                    out.push_back({{std::string(file), itemKey(kDialog, id.second, i), ""},
                                   "doesn't fit in its dialog, even with its control made as large as the "
                                   "controls around it allow: its end isn't shown"});
            }
        }
        return out;
    }
};

// The programs from the game's folder, by the adapter's names.
class ProgramFiles : public Archive {
public:
    explicit ProgramFiles(std::filesystem::path game) : _game(std::move(game)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const std::string_view name : {kProgram, kMfc, kOwnTextFile, kHelpTextFile})
            if (has(name))
                out.emplace_back(name);
        return out;
    }
    bool has(std::string_view name) const override {
        if (name == kOwnTextFile)
            return true;
        if (name == kHelpTextFile)
            return fs::findFile(_game, kHelp).has_value();
        return (name == kProgram || name == kMfc) && fs::findFile(_game, name);
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        if (name == kOwnTextFile) {
            const std::string text = ownTextFile(ownLines());
            out.assign(text.begin(), text.end());
            return Error::success();
        }
        if (name == kHelpTextFile) {
            // The words of the help the English edition shows, its contents' among them.
            std::vector<uint8_t> help;
            std::vector<uint8_t> contents;
            const auto file = fs::findFile(_game, kHelp);
            if (!file || !readFile(*file, help))
                return Error::fail("Couldn't read " + std::string(kHelp) + " in " + _game.string());
            if (const auto toc = fs::findFile(_game, kHelpContents))
                readFile(*toc, contents);
            const std::string text =
                helpTextFile(help, std::string_view(reinterpret_cast<const char *>(contents.data()), contents.size()));
            if (text.empty())
                return Error::fail(std::string(kHelp) + " can't be read as a help");
            out.assign(text.begin(), text.end());
            return Error::success();
        }
        const auto file = has(name) ? fs::findFile(_game, name) : std::nullopt;
        if (!file || !readFile(*file, out))
            return Error::fail("Couldn't read " + std::string(name) + " in " + _game.string());
        return Error::success();
    }
    std::string describe() const override { return "Ultimate Yahtzee's programs"; }

private:
    std::filesystem::path _game;
};

} // namespace

std::vector<std::string_view> ownLines() {
    std::vector<std::string_view> out(kFileDialogText.begin(), kFileDialogText.end());
    out.insert(out.end(), kHelpText.begin(), kHelpText.end());
    const std::vector<std::string_view> viewer = HelpViewer::ownText();
    out.insert(out.end(), viewer.begin(), viewer.end());
    return out;
}

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    return std::make_shared<Adapter>();
}

std::unique_ptr<Archive> programFiles(const std::filesystem::path &game) {
    return std::make_unique<ProgramFiles>(game);
}

Error translatePrograms(const std::filesystem::path &game, const ContentSession *session,
                        const std::filesystem::path &pack, std::vector<std::string> &log, TranslatedPrograms &out) {
    out = TranslatedPrograms{};
    if (!session && pack.empty())
        return Error::success();
    std::unique_ptr<Archive> files = programFiles(game);
    TranslationLettering lettering;
    if (Error e = session ? applyTranslation(translationAdapter(), *session, files, &log, &lettering)
                          : applyTranslationFolder(translationAdapter(), pack, pack.string(), files, &log, &lettering))
        return e;
    if (!lettering.adapter)
        return Error::success();
    if (!files->has(kProgram))
        return Error::fail("A translation is shown over the English edition, whose YAHTZEE.EXE isn't in " +
                           game.string());
    for (const std::string_view name : {kProgram, kMfc}) {
        std::vector<uint8_t> bytes;
        if (files->has(name) && !files->read(name, bytes))
            out.images.emplace(std::string(name), std::move(bytes));
    }
    out.codePage = lettering.codePage();
    std::vector<uint8_t> words;
    if (!files->read(kOwnTextFile, words))
        out.own = readOwnText(std::string_view(reinterpret_cast<const char *>(words.data()), words.size()));
    if (!files->read(kHelpTextFile, words))
        if (const std::string_view text(reinterpret_cast<const char *>(words.data()), words.size());
            helpTranslated(text))
            out.help = readHelpWords(text);
    std::shared_ptr<ttf::Font> made;
    if (Error e = lettersFont(*lettering.adapter, made))
        return e;
    out.letters = font::translationLetters(std::move(made));
    return Error::success();
}

} // namespace reluva::yahtzee
