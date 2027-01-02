// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/panels.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/phoenixvr/formats/text.h"
#include "engines/phoenixvr/game/pointers.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>

namespace reluva::phoenixvr {

namespace {

// Where the item in the hand is named, white, by the box's top left (0x421c70).
constexpr int kLabelLeft = 180;
constexpr int kLabelTop = 400;
constexpr int kLabelWidth = 400;
constexpr int kLabelHeight = 60;

// A slot's box either way from its middle (0x4312e8).
constexpr int kSlotHalfWidth = 67;
constexpr int kSlotHalfHeight = 60;

Error readPicture(const Folder &dir, const std::string &file, image::Image &out, ColourDepth colour) {
    const auto path = dir.find(file);
    std::vector<uint8_t> data;
    if (!path || !readFile(*path, data))
        return Error::fail("Couldn't read " + file);
    if (Error err = decodePicture(data, out, colour))
        return Error::fail(file + ": " + err.message);
    return Error::success();
}

// The tips' pictures (0x413a40): a black edge, and inside the box's cyan a quarter seen through.
constexpr uint8_t kTipFill[4] = {0, 255, 255, 60};
constexpr uint8_t kTipEdge[4] = {0, 0, 0, 255};
constexpr uint32_t kTipInk = 0xff0000;

// A box's question, white, from its picture's top left (0x42b7c5).
constexpr int kBoxTextLeft = 50;
constexpr int kBoxTextTop = 40;

Button button(const char *name, int x, int y, int halfWidth, int halfHeight, const char *tip = "") {
    Button b;
    b.name = name;
    b.x = x;
    b.y = y;
    b.halfWidth = halfWidth;
    b.halfHeight = halfHeight;
    b.tip = tip;
    return b;
}

// Buttons that are only a box for the mouse, and maybe a tip: they have no picture.
bool hasPicture(const Button &b) {
    return b.name != "close" && b.name != "fake";
}

image::Image tipPicture(const Font &font, const std::string &text, ColourDepth colour) {
    // A cell for each character, spaces too, and a pixel's edge round them (0x413a6b).
    const int w = int(text.size()) * font.cellWidth + 2;
    const int h = font.cellHeight + 2;
    image::Image tip{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4)};
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const bool edge = x == 0 || y == 0 || x == w - 1 || y == h - 1;
            std::copy_n(edge ? kTipEdge : kTipFill, 4, tip.pixel(x, y));
        }
    drawText(tip, font, text, kTipInk, 1, 1);
    reduceAsWritten(tip, colour);
    return tip;
}

} // namespace

Panels::Panels() {
    // 0x42a780: the main menu's save button does nothing. The tips are the program's English ones (0x47cbe0).
    _buttons[kMainMenu] = {button("b_newgame", 255, 120, 47, 40, "Start New Game"),
                           button("b_options", 387, 118, 47, 40, "Options"),
                           button("b_load", 227, 223, 48, 39, "Load"),
                           button("b_save", 419, 223, 48, 39, "Save"),
                           button("b_quit2", 388, 326, 48, 39, "Quit"),
                           button("b_credits", 258, 326, 48, 39, "Credits")};
    // 0x427f70, 0x4278f0: the frame's "notebook" opens the general menu (0x427d00).
    _buttons[kButton] = {button("inventory", 65, 425, 31, 34)};
    _buttons[kFrame] = {button("inventory", 65, 425, 31, 34), button("notebook", 155, 429, 22, 24)};
    // 0x4283c0.
    _buttons[kGeneralMenu] = {
        button("b_letters", 255, 120, 47, 40, "Letters"), button("b_notes", 387, 118, 47, 40, "Notes"),
        button("b_load", 227, 223, 48, 39, "Load"),       button("b_save", 419, 223, 48, 39, "Save"),
        button("b_quit", 317, 396, 26, 23, "Quit"),       button("b_options", 257, 327, 47, 40, "Options"),
        button("b_back", 388, 326, 48, 39, "Back")};
    // 0x429550: of its controls, the check box for the messages, the way back, and two with no picture
    // for the tips of the frame's two signs.
    _buttons[kOptions] = {button("check", 359, 250, 18, 18, "Show Notes"), button("b_back2", 319, 373, 32, 26, "Back"),
                          button("fake", 236, 249, 27, 22, "Show Notes"),
                          button("fake", 236, 156, 27, 22, "Filtering")};
    _buttons[kOptions][0].check = true;
    // 0x431120: the loading and saving menus' way back, and a "close" with no picture.
    _buttons[kLoad] = {button("close", 320, 300, 20, 20), button("b_back2", 561, 415, 32, 26, "Back")};
    _buttons[kSave] = _buttons[kLoad];
    _buttons[kInventory] = {button("arrow2", 90, 80, 12, 20), button("arrow", 90, 340, 12, 20)};
    // 0x42bd90.
    _buttons[kNotebook] = {button("arrow2", 165, 30, 12, 20), button("arrow", 165, 452, 12, 20),
                           button("b_back3", 476, 455, 19, 17)};
    // Of three steps, the filter's mode; the volumes' two are made but never shown.
    _filter.x = 357;
    _filter.y = 161;
    _filter.halfWidth = 77;
    _filter.halfHeight = 6;
    _filter.steps = 3;
    _filter.step = 1;
    _filter.tip = "Filtering";
    // 0x42b680: each box's OK and Cancel.
    _boxButtons = {button("b_active", 286, 267, 17, 13, "OK"), button("b_cancel", 354, 267, 17, 13, "Cancel")};
}

bool Slider::trackMouse(int px, int py, bool pressed) {
    const int before = step;
    if (!contains(px, py)) {
        held = false;
        return false;
    }
    held = pressed;
    if (pressed) {
        const float at = float(px - (x - halfWidth) - 10) * float(steps) / float(2 * halfWidth - 20);
        step = int(std::min(at, float(steps - 1)));
    }
    step = std::clamp(step, 0, steps - 1);
    return step != before;
}

std::pair<int, int> Slider::knobMiddle() const {
    const int along = steps > 1 ? int(float((halfWidth - 10) * step * 2) / float(steps - 1)) : 0;
    return {x - halfWidth + along + 10, y + 3};
}

bool Button::track(int px, int py, bool pressed) {
    if (!contains(px, py)) {
        if (!check)
            hovered = false;
        if (held && pressed)
            held = false;
        return false;
    }
    const bool clicked = held && !pressed;
    if (!check)
        hovered = !clicked;
    held = pressed;
    return clicked;
}

std::vector<std::string> Panels::tipTexts() {
    const Panels panels;
    std::vector<std::string> out;
    const auto add = [&](const std::string &tip) {
        if (!tip.empty() && std::find(out.begin(), out.end(), tip) == out.end())
            out.push_back(tip);
    };
    for (const std::vector<Button> &panel : panels._buttons)
        for (const Button &b : panel)
            add(b.tip);
    for (const Button &b : panels._boxButtons)
        add(b.tip);
    add(panels._filter.tip);
    return out;
}

std::vector<std::pair<std::string, int>> Panels::tipPlaces() {
    const Panels panels;
    std::vector<std::pair<std::string, int>> out;
    const auto add = [&](const std::string &tip, int x) {
        if (!tip.empty() && std::find(out.begin(), out.end(), std::pair{tip, x}) == out.end())
            out.emplace_back(tip, x);
    };
    for (const std::vector<Button> &panel : panels._buttons)
        for (const Button &b : panel)
            add(b.tip, b.x);
    for (const Button &b : panels._boxButtons)
        add(b.tip, b.x);
    add(panels._filter.tip, panels._filter.x);
    return out;
}

Error Panels::load(const Folder &game, const Folder &level, ColourDepth colour,
                   const std::map<std::string, std::string> &tips) {
    _colour = colour;
    const auto translate = [&](std::string &tip) {
        if (const auto shown = tips.find(tip); shown != tips.end())
            tip = shown->second;
    };
    for (std::vector<Button> &panel : _buttons)
        for (Button &b : panel)
            translate(b.tip);
    for (Button &b : _boxButtons)
        translate(b.tip);
    translate(_filter.tip);
    Error first = Error::success();
    const auto keep = [&](Error err) {
        if (err && !first)
            first = std::move(err);
    };
    // Its own colours: what it writes is put in the screen's colours after (reduceAsWritten).
    keep(loadFont(game, _font, ColourDepth::kTrue));
    const auto readButton = [&](Button &b) {
        if (!hasPicture(b))
            return;
        keep(readPicture(game, "data/" + b.name + ".tga", b.picture, _colour));
        // Not every button has these; one without is drawn as it is (0x403fb0).
        if (readPicture(game, "data/" + b.name + "_over.tga", b.over, _colour))
            b.over = image::Image{};
        if (readPicture(game, "data/" + b.name + "_down.tga", b.down, _colour))
            b.down = image::Image{};
    };
    for (std::vector<Button> &panel : _buttons)
        for (Button &b : panel)
            readButton(b);
    for (Button &b : _boxButtons)
        readButton(b);
    for (std::vector<Button> &panel : _buttons)
        for (Button &b : panel)
            if (!b.tip.empty())
                b.tipPicture = tipPicture(_font, b.tip, _colour);
    for (Button &b : _boxButtons)
        b.tipPicture = tipPicture(_font, b.tip, _colour);
    keep(readPicture(game, "data/Slider.tga", _filter.track, _colour));
    keep(readPicture(game, "data/SliderBall.tga", _filter.knob, _colour));
    keep(readPicture(game, "data/SliderBall_down.tga", _filter.knobDown, _colour));
    _filter.tipPicture = tipPicture(_font, _filter.tip, _colour);
    keep(readPicture(game, "data/Notes_Paper.tga", _paper, _colour));
    // The level's own, taken to come first: each level and the game's folder have one.
    if (readPicture(level, "inter.tga", _frame, _colour))
        keep(readPicture(game, "inter.tga", _frame, _colour));
    image::Image window;
    keep(readPicture(game, "data/window1.tga", window, ColourDepth::kTrue));
    std::vector<uint8_t> questions;
    std::vector<std::string> lines;
    if (const auto found = game.find("data/EN/winmsgs.txt"); found && readFile(*found, questions))
        lines = parseTextList(questions);
    else
        keep(Error::fail("Couldn't read data/EN/winmsgs.txt"));
    for (size_t n = 0; n < _boxes.size(); n++) {
        _boxes[n] = window;
        if (!window.rgba.empty())
            drawText(_boxes[n], _font, textEntry(lines, int(n) + 1), 0xffffff, kBoxTextLeft, kBoxTextTop);
        reduceAsWritten(_boxes[n], _colour);
    }
    _slotFont = Font{};
    _slotFont.cellWidth = 9;
    _slotFont.cellHeight = 17;
    keep(readPicture(game, "data/Courier9_17.tga", _slotFont.picture, ColourDepth::kTrue));
    // Only blended into a save's picture, as the file has it (0x436ae0).
    keep(readPicture(game, "data/LoadMenuClear.tga", _menuClear, ColourDepth::kTrue));
    std::vector<uint8_t> data;
    if (const auto items = game.find("data/EN/items.txt"); items && readFile(*items, data))
        _items = parseTextList(data);
    else
        keep(Error::fail("Couldn't read data/EN/items.txt"));
    return first;
}

std::string_view Panels::warpOf(int panel) {
    // The panels' warps, as each one's making names it (0x4283c0 to 0x42bd90).
    switch (panel) {
    case kGeneralMenu:
        return "General_Menu.vr";
    case kOptions:
        return "Options_Menu.vr";
    case kLoad:
    case kSave:
        return "Load_Menu.vr";
    case kInventory:
        return "Inventory.vr";
    case kLetters:
        return "letter_inventory.vr";
    case kNotebook:
        return "Notes_Menu.vr";
    default:
        return "";
    }
}

int Panels::panelOn(std::string_view warp) {
    for (int p = 0; p < kCount; p++)
        if (!warpOf(p).empty() && fs::toLower(warpOf(p)) == fs::toLower(warp))
            return p;
    return -1;
}

bool Panels::show(int panel) {
    if (panel < 0 || panel >= kCount || panel == _current)
        return false;
    _before.push_back(_current);
    _current = panel;
    return true;
}

bool Panels::hide() {
    if (_current < 0)
        return false;
    _current = _before.empty() ? -1 : _before.back();
    if (!_before.empty())
        _before.pop_back();
    return true;
}

void Panels::reset() {
    _current = -1;
    _before.clear();
    _asking = Ask::kNone;
}

void Panels::moveButton(int panel, int n, int x, int y) {
    if (panel < 0 || panel >= kCount || n < 0 || size_t(n) >= _buttons[size_t(panel)].size())
        return;
    _buttons[size_t(panel)][size_t(n)].x = x;
    _buttons[size_t(panel)][size_t(n)].y = y;
}

void Panels::setShown(int panel, std::string_view name, bool shown) {
    if (panel < 0 || panel >= kCount)
        return;
    for (Button &b : _buttons[size_t(panel)])
        if (b.name == name)
            b.shown = shown;
}

std::pair<int, int> Panels::slotMiddle(int slot) {
    static constexpr std::array<std::pair<int, int>, kSaveSlots> kMiddles{
        {{222, 85}, {418, 85}, {224, 237}, {420, 238}, {220, 395}, {417, 398}}};
    return kMiddles[size_t(slot)];
}

int Panels::slotAt(int x, int y) {
    for (int n = 0; n < kSaveSlots; n++) {
        const auto [mx, my] = slotMiddle(n);
        if (std::abs(x - mx) <= kSlotHalfWidth && std::abs(y - my) <= kSlotHalfHeight)
            return n;
    }
    return -1;
}

std::vector<Button> *Panels::tracked() {
    if (_asking != Ask::kNone)
        return &_boxButtons;
    return _current < 0 ? nullptr : &_buttons[size_t(_current)];
}

const Button *Panels::track(int x, int y, bool pressed) {
    _pointerX = x;
    _pointerY = y;
    _tipPanel = -1;
    _tipOnSlider = false;
    std::vector<Button> *list = tracked();
    if (!list)
        return nullptr;
    // Its tip whenever the pointer is on the track (0x403c35).
    if (_asking == Ask::kNone && _current == kOptions) {
        _filter.trackMouse(x, y, pressed);
        _tipOnSlider = _filter.contains(x, y);
    }
    const Button *clicked = nullptr;
    for (size_t n = 0; n < list->size(); n++) {
        Button &b = (*list)[n];
        if (!b.shown)
            continue;
        const bool click = b.track(x, y, pressed);
        if (click && !clicked)
            clicked = &b;
        // A button's tip while the pointer is over it, but not in the frame it's clicked; a check box's
        // then too (0x404314, 0x40470f).
        if (!b.tip.empty() && b.contains(x, y) && (b.check || !click)) {
            _tipPanel = _asking != Ask::kNone ? kCount : _current;
            _tipButton = n;
        }
    }
    return clicked;
}

const Button *Panels::tipShown() const {
    const std::vector<Button> *list = nullptr;
    if (_tipPanel == kCount && _asking != Ask::kNone)
        list = &_boxButtons;
    else if (_tipPanel >= 0 && _tipPanel == _current && _asking == Ask::kNone)
        list = &_buttons[size_t(_current)];
    return list && _tipButton < list->size() ? &(*list)[_tipButton] : nullptr;
}

bool Panels::onSlider(int x, int y) const {
    return _asking == Ask::kNone && _current == kOptions && _filter.contains(x, y);
}

const Button *Panels::buttonAt(int x, int y) const {
    const std::vector<Button> *list = nullptr;
    if (_asking != Ask::kNone)
        list = &_boxButtons;
    else if (_current >= 0)
        list = &_buttons[size_t(_current)];
    if (!list)
        return nullptr;
    for (const Button &b : *list)
        if (b.shown && b.contains(x, y))
            return &b;
    return nullptr;
}

const Button *Panels::findButton(std::string_view name) const {
    if (_current < 0)
        return nullptr;
    for (const Button &b : _buttons[size_t(_current)])
        if (b.name == name)
            return &b;
    return nullptr;
}

const std::string &Panels::itemName(int number) const {
    return textEntry(_items, number);
}

void Panels::drawCentred(Surface &out, const image::Image &picture, int x, int y) const {
    const float sx = float(out.w) / 640.0f;
    const float sy = float(out.h) / 480.0f;
    drawPicture(out, picture, picture.w / 2, picture.h / 2, float(x) * sx, float(y) * sy, _colour);
}

void Panels::draw(Surface &out, const PanelView &view) const {
    if (_current < 0)
        return;
    if (_current == kFrame)
        drawCentred(out, _frame, 320, 240);
    if (_current == kNotebook) {
        // The paper, and over it the page, both by their middles at the screen's (0x42c6c0).
        drawCentred(out, _paper, 320, 240);
        drawCentred(out, view.notebookPage, 320, 240);
    }
    if (_current == kOptions) {
        drawCentred(out, _filter.track, _filter.x, _filter.y);
        const auto [kx, ky] = _filter.knobMiddle();
        drawCentred(out, _filter.held && !_filter.knobDown.rgba.empty() ? _filter.knobDown : _filter.knob, kx, ky);
    }
    for (const Button &b : _buttons[size_t(_current)])
        if (b.shown)
            drawButton(out, b, b.check && view.messagesOn);
    if (_current == kInventory)
        drawInventory(out, view);
    if (_current == kLoad || _current == kSave) {
        // A saved game's picture, by its top left (0x431fb0); an empty slot's is missing from the release.
        const float sx = float(out.w) / 640.0f;
        const float sy = float(out.h) / 480.0f;
        for (int n = 0; n < kSaveSlots; n++)
            if (const image::Image &p = view.slotPictures[size_t(n)]; !p.rgba.empty()) {
                const auto [mx, my] = slotMiddle(n);
                drawPicture(out, p, 0, 0, float(mx - kSlotHalfWidth) * sx, float(my - kSlotHalfHeight) * sy, _colour);
            }
    }
    // The box by its middle at the screen's, its buttons over it (0x42bc00), taken to be over the panel.
    if (_asking != Ask::kNone) {
        drawCentred(out, _boxes[size_t(_asking)], 320, 240);
        for (const Button &b : _boxButtons)
            drawButton(out, b, false);
    }
    // By its middle, over the pointer's place by the font's height and two (0x40432e).
    if (const Button *b = tipShown())
        drawCentred(out, b->tipPicture, _pointerX, _pointerY - _font.cellHeight - 2);
    else if (_tipOnSlider && _current == kOptions && _asking == Ask::kNone)
        drawCentred(out, _filter.tipPicture, _pointerX, _pointerY - _font.cellHeight - 2);
}

void Panels::drawButton(Surface &out, const Button &b, bool on) const {
    // Held down, its down picture; held or over, its over one; a check box only on or off (0x404420, 0x404840).
    const image::Image *p = &b.picture;
    if (b.check)
        p = on ? &b.down : &b.picture;
    else if (b.held && !b.down.rgba.empty())
        p = &b.down;
    else if (b.hovered && !b.over.rgba.empty())
        p = &b.over;
    if (!p->rgba.empty())
        drawCentred(out, *p, b.x, b.y);
}

void Panels::drawInventory(Surface &out, const PanelView &view) const {
    const Inventory &inventory = view.inventory;
    const float sx = float(out.w) / 640.0f;
    const float sy = float(out.h) / 480.0f;
    // Each item as Sprite_Screen puts it, its frame by its hot point at the cell's middle; the one
    // in the hand leaves its cell empty (0x421c70).
    for (int slot = 0; slot < Inventory::kColumns * Inventory::kRows; slot++) {
        const Item *item = inventory.inSlot(slot);
        if (!item || (item->state & Item::kInHand))
            continue;
        const Sprite *sprite = view.sprites.find(item->name);
        if (!sprite || sprite->frames.empty())
            continue;
        const Inventory::Rect r = Inventory::slotRect(slot);
        const size_t frame = size_t(item->frame) < sprite->frames.size() ? size_t(item->frame) : 0;
        drawPicture(out, sprite->frames[frame], sprite->hotX, sprite->hotY, float((r.left + r.right) / 2) * sx,
                    float((r.top + r.bottom) / 2) * sy, _colour);
    }
    if (const Item *held = inventory.held()) {
        image::Image label{kLabelWidth, kLabelHeight, std::vector<uint8_t>(size_t(kLabelWidth) * kLabelHeight * 4)};
        drawText(label, _font, itemName(held->number), 0xffffff, 0, 0);
        reduceAsWritten(label, _colour);
        drawPicture(out, label, 0, 0, float(kLabelLeft) * sx, float(kLabelTop) * sy, _colour);
    }
}

} // namespace reluva::phoenixvr
