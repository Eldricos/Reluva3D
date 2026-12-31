// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/dialog_screen.h"

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <algorithm>
#include <map>
#include <string>

namespace reluva::odyssey {

namespace {

// The text's colours as the original draws them at 800 x 600: the line
// and the replies blue, the highlighted reply yellow. The program takes
// them from colours it sets at run time (0x799164, 0x7991b8), which the
// file doesn't hold (seen, not traced).
constexpr std::array<float, 3> kBlue{0.0f, 0.651f, 0.969f};
constexpr std::array<float, 3> kYellow{0.969f, 0.988f, 0.0f};

// A list's row: its prototype item, if the layout gives one with text.
const GUIControl *rowOf(const GUILayout &layout, const char *tag = "lb_replies") {
    const GUIControl *list = layout.find(tag);
    if (!list || list->protoItem.empty() || !list->protoItem[0].text)
        return nullptr;
    return &list->protoItem[0];
}

Error readLayout(const kotor::Resources &resources, const std::string &name, GUILayout &layout) {
    std::vector<uint8_t> bytes;
    GFF gff;
    Error err = resources.read(name, resourceTypeOf("gui"), bytes);
    if (!err)
        err = gff.read(bytes);
    if (!err)
        err = layout.read(gff);
    if (err)
        return Error::fail(name + ".gui: " + err.message);
    return Error::success();
}

} // namespace

Error DialogScreen::open(const kotor::Resources &resources, GUIPainter &painter, int width, int height) {
    _painter = &painter;
    _width = width;
    _height = height;
    if (Error err = readLayout(resources, "dialog", _layout))
        return err;
    return readLayout(resources, "computer", _computerLayout);
}

void DialogScreen::setComputer(bool computer, bool skills) {
    _computer = computer;
    _skills = skills;
}

void DialogScreen::setLine(std::string text, std::vector<std::string> replies) {
    _text = std::move(text);
    _replies = std::move(replies);
    _showingReplies = false;
    _highlighted = -1;
    _chosen = -1;
}

void DialogScreen::showReplies() {
    _showingReplies = true;
    _highlighted = _replies.empty() ? -1 : 0;
}

// The program truncates the product toward zero (0x6f56cc).
int DialogScreen::viewHeight() const {
    return int(float(_width) * 3 / 7);
}

int DialogScreen::barHeight() const {
    return (_height - viewHeight()) / 2;
}

GUIExtent DialogScreen::panel() const {
    const int left = _layout.panel().extent.left;
    return {left, _height - barHeight(), _width - 2 * left, 100};
}

// Its panel is 640 x 480, kept in the middle (inferred, as the other
// screens of that size are).
GUIExtent DialogScreen::computerBox() const {
    return placePanel(_computerLayout.panel().extent, GUIPlacement::kCentred640, _width, _height);
}

std::vector<int> DialogScreen::replyRows() const {
    std::vector<int> rows{0};
    const GUIControl *row = rowOf(_computer ? _computerLayout : _layout);
    if (!row || !_painter)
        return rows;
    const int width = _computer ? row->extent.width : panel().width - row->extent.left;
    const int line = _painter->lineHeight(row->text->font);
    for (const std::string &r : _replies)
        rows.push_back(rows.back() + line * std::max(1, _painter->lineCount(row->text->font, r, width)));
    return rows;
}

int DialogScreen::replyAt(int x, int y) const {
    if (!_showingReplies)
        return -1;
    GUIExtent p = panel();
    if (const GUIControl *row = _computer ? rowOf(_computerLayout) : nullptr) {
        const GUIExtent box = computerBox();
        p = {box.left + row->extent.left, box.top + row->extent.top, row->extent.width, 0};
    }
    if (x < p.left || x >= p.left + p.width)
        return -1;
    const std::vector<int> rows = replyRows();
    for (size_t i = 0; i + 1 < rows.size(); ++i)
        if (y >= p.top + rows[i] && y < p.top + rows[i + 1])
            return int(i);
    return -1;
}

// The number keys give the replies listed from 1 (seen: the original
// numbers them); Escape, like any key or click, ends a line before its
// replies show (guessed).
DialogResult DialogScreen::event(const Event &ev) {
    if (!_showingReplies) {
        if ((ev.type == EventType::kKeyDown && !ev.repeat) ||
            (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft))
            return DialogResult::kSkip;
        return DialogResult::kNone;
    }
    if (ev.type == EventType::kMouseMove) {
        if (const int at = replyAt(ev.mouseX, ev.mouseY); at >= 0)
            _highlighted = at;
    } else if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
        if (const int at = replyAt(ev.mouseX, ev.mouseY); at >= 0) {
            _chosen = at;
            return DialogResult::kChosen;
        }
    } else if (ev.type == EventType::kKeyDown && !ev.repeat) {
        if (ev.key >= '1' && ev.key <= '9' && int(ev.key - '1') < int(_replies.size())) {
            _chosen = int(ev.key - '1');
            return DialogResult::kChosen;
        }
        if ((ev.key == key::kReturn || ev.key == key::kSpace) && _highlighted >= 0) {
            _chosen = _highlighted;
            return DialogResult::kChosen;
        }
        if (ev.key == key::kUp && _highlighted > 0)
            --_highlighted;
        else if (ev.key == key::kDown && _highlighted + 1 < int(_replies.size()))
            ++_highlighted;
    }
    return DialogResult::kNone;
}

// The line sits in the bottom bar until the replies show, then in the
// top bar, its last line at the bar's foot, with the replies in the
// bottom bar (seen, not traced: the original at 800 x 600).
// The screen's own panel and labels, the line in the message list's row
// and the replies in the replies' list's, in the colour the file gives
// them, the highlighted one yellow as on the bars (guessed). The cover
// over Computer Use and the spikes is drawn unless they're to show
// (guessed: what uncovers them isn't traced).
void DialogScreen::drawComputer(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    state["lbl_obscure"].hidden = _skills;
    state["scrollbar"].hidden = true;
    _painter->draw(overlay, _computerLayout, GUIPlacement::kCentred640, state);
    const GUIExtent box = computerBox();
    if (const GUIControl *message = rowOf(_computerLayout, "lb_message"); message && !_text.empty()) {
        const GUIControl *list = _computerLayout.find("lb_message");
        _painter->drawText(overlay, message->text->font, _text,
                           {box.left + message->extent.left, box.top + message->extent.top, message->extent.width,
                            list->extent.top + list->extent.height - message->extent.top},
                           message->text->alignment, message->text->color.value_or(kBlue), 1);
    }
    const GUIControl *row = rowOf(_computerLayout);
    if (!row || !_showingReplies)
        return;
    const std::vector<int> rows = replyRows();
    for (size_t i = 0; i < _replies.size(); ++i)
        _painter->drawText(overlay, row->text->font, _replies[i],
                           {box.left + row->extent.left, box.top + row->extent.top + rows[i], row->extent.width,
                            rows[i + 1] - rows[i]},
                           row->text->alignment, int(i) == _highlighted ? kYellow : row->text->color.value_or(kBlue),
                           1);
}

void DialogScreen::draw(Surface &overlay) const {
    if (_computer && _painter) {
        drawComputer(overlay);
        return;
    }
    const int bar = barHeight();
    for (int y = 0; y < overlay.h; ++y) {
        if (y >= bar && y < overlay.h - bar)
            continue;
        uint8_t *row = &overlay.pixels[size_t(y) * size_t(overlay.pitch)];
        for (int x = 0; x < overlay.w; ++x) {
            row[x * 4] = row[x * 4 + 1] = row[x * 4 + 2] = 0;
            row[x * 4 + 3] = 255;
        }
    }
    if (!_painter)
        return;
    const GUIExtent p = panel();
    if (const GUIControl *message = _layout.find("lbl_message"); message && message->text && !_text.empty()) {
        if (_showingReplies)
            _painter->drawText(overlay, message->text->font, _text, {p.left, 0, p.width, bar}, 2 | 32, kBlue, 1);
        else
            _painter->drawText(overlay, message->text->font, _text, p, message->text->alignment, kBlue, 1);
    }
    const GUIControl *row = rowOf(_layout);
    if (!_showingReplies || !row)
        return;
    const std::vector<int> rows = replyRows();
    for (size_t i = 0; i < _replies.size(); ++i)
        _painter->drawText(
            overlay, row->text->font, _replies[i],
            {p.left + row->extent.left, p.top + rows[i], p.width - row->extent.left, rows[i + 1] - rows[i]},
            row->text->alignment, int(i) == _highlighted ? kYellow : kBlue, 1);
}

} // namespace reluva::odyssey
