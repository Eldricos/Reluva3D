// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/dialog_screen.h"

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <algorithm>

namespace reluva::odyssey {

namespace {

// The text's colours as the original draws them at 800 x 600: the line
// and the replies blue, the highlighted reply yellow. The program takes
// them from colours it sets at run time (0x799164, 0x7991b8), which the
// file doesn't hold (seen, not traced).
constexpr std::array<float, 3> kBlue{0.0f, 0.651f, 0.969f};
constexpr std::array<float, 3> kYellow{0.969f, 0.988f, 0.0f};

// The list's row: its prototype item, if the layout gives one with text.
const GUIControl *rowOf(const GUILayout &layout) {
    const GUIControl *list = layout.find("lb_replies");
    if (!list || list->protoItem.empty() || !list->protoItem[0].text)
        return nullptr;
    return &list->protoItem[0];
}

} // namespace

Error DialogScreen::open(const kotor::Resources &resources, GUIPainter &painter, int width, int height) {
    _painter = &painter;
    _width = width;
    _height = height;
    std::vector<uint8_t> bytes;
    GFF gff;
    Error err = resources.read("dialog", resourceTypeOf("gui"), bytes);
    if (!err)
        err = gff.read(bytes);
    if (!err)
        err = _layout.read(gff);
    if (err)
        return Error::fail("dialog.gui: " + err.message);
    return Error::success();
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

std::vector<int> DialogScreen::replyRows() const {
    std::vector<int> rows{0};
    const GUIControl *row = rowOf(_layout);
    if (!row || !_painter)
        return rows;
    const int width = panel().width - row->extent.left;
    const int line = _painter->lineHeight(row->text->font);
    for (const std::string &r : _replies)
        rows.push_back(rows.back() + line * std::max(1, _painter->lineCount(row->text->font, r, width)));
    return rows;
}

int DialogScreen::replyAt(int x, int y) const {
    if (!_showingReplies)
        return -1;
    const GUIExtent p = panel();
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
void DialogScreen::draw(Surface &overlay) const {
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
