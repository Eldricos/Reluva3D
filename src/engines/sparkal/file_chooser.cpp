// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sparkal/file_chooser.h"

#include "graphics/font.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <utility>

namespace reluva::sparkal {

namespace {

// In the green of the game's own menus, on their black.
constexpr Color kInk{55, 190, 41};
constexpr Color kBright{183, 231, 163};
constexpr Color kEdge{96, 96, 96};
constexpr Color kSelected{24, 72, 24};
constexpr int kScale = 2; // the font's pixels
constexpr int kRowHeight = 22;
constexpr Rect kBox{100, 50, 540, 430};
constexpr int kListTop = kBox.top + 56;
constexpr int kNameTop = kListTop + FileChooser::kRows * kRowHeight + 8;
constexpr int kLongest = 30; // characters shown of a name

void fill(Surface &s, Rect r, Color c) {
    r.clip({0, 0, s.w, s.h});
    for (int y = r.top; y < r.bottom; ++y)
        for (uint8_t *p = s.row(y) + size_t(r.left) * 4, *end = p + size_t(r.width()) * 4; p < end; p += 4)
            p[0] = c.r, p[1] = c.g, p[2] = c.b, p[3] = 255;
}

void edge(Surface &s, const Rect &r, Color c) {
    fill(s, {r.left, r.top, r.right, r.top + 2}, c);
    fill(s, {r.left, r.bottom - 2, r.right, r.bottom}, c);
    fill(s, {r.left, r.top, r.left + 2, r.bottom}, c);
    fill(s, {r.right - 2, r.top, r.right, r.bottom}, c);
}

std::string shortened(const std::string &name) {
    return name.size() > size_t(kLongest) ? name.substr(0, kLongest - 2) + ".." : name;
}

} // namespace

FileChooser::FileChooser(std::string heading, std::vector<std::string> files, bool save, std::string name)
    : _heading(std::move(heading)), _files(std::move(files)), _save(save), _name(std::move(name)) {
    if (const auto it = std::find(_files.begin(), _files.end(), _name); it != _files.end())
        select(int(it - _files.begin()));
    else if (!_save && !_files.empty())
        select(0);
}

Rect FileChooser::rowArea(int row) const {
    return {kBox.left + 16, kListTop + row * kRowHeight, kBox.right - 16, kListTop + (row + 1) * kRowHeight};
}

Rect FileChooser::okArea() const {
    return {kBox.right - 216, kBox.bottom - 44, kBox.right - 120, kBox.bottom - 14};
}

Rect FileChooser::cancelArea() const {
    return {kBox.right - 112, kBox.bottom - 44, kBox.right - 16, kBox.bottom - 14};
}

void FileChooser::select(int index) {
    if (_files.empty())
        return;
    _selected = std::clamp(index, 0, int(_files.size()) - 1);
    _first = std::clamp(_first, std::max(0, _selected - kRows + 1), _selected);
    _name = _files[size_t(_selected)];
}

void FileChooser::finish(bool ok) {
    if (ok && _name.empty())
        return;
    _done = true;
    if (ok)
        _answer = _name;
}

void FileChooser::input(const Event &ev) {
    if (_done)
        return;
    const int count = int(_files.size());
    switch (ev.type) {
    case EventType::kKeyDown:
        switch (ev.key) {
        case key::kUp:
            select(_selected - 1);
            break;
        case key::kDown:
            select(_selected + 1);
            break;
        case key::kPageUp:
            select(_selected - kRows);
            break;
        case key::kPageDown:
            select(_selected + kRows);
            break;
        case key::kHome:
            select(0);
            break;
        case key::kEnd:
            select(count - 1);
            break;
        case key::kReturn:
        case key::kKpEnter:
            finish(true);
            break;
        case key::kEscape:
            finish(false);
            break;
        case key::kBackspace:
            if (_save && !_name.empty()) {
                _name.pop_back();
                _selected = -1;
            }
            break;
        default:
            // Opening, a letter or digit goes to the next file it starts.
            if (!_save && ev.key < 0x80 && std::isalnum(int(ev.key)) && count)
                for (int i = 1; i <= count; ++i) {
                    const int at = (_selected + i) % count;
                    if (std::tolower(uint8_t(_files[size_t(at)][0])) == std::tolower(int(ev.key))) {
                        select(at);
                        break;
                    }
                }
            break;
        }
        break;
    case EventType::kTextInput:
        // Saving, the name typed: what Windows allows in one.
        if (_save)
            for (const char *c = ev.text; *c; ++c)
                if (uint8_t(*c) >= 0x20 && uint8_t(*c) < 0x7f && !std::strchr("<>:\"/\\|?*", *c) && _name.size() < 64) {
                    _name += *c;
                    _selected = -1;
                }
        break;
    case EventType::kMouseWheel:
        _first = std::clamp(_first - ev.wheelY * 3, 0, std::max(0, count - kRows));
        break;
    case EventType::kMouseDown:
        if (ev.button != MouseButton::kLeft)
            break;
        if (okArea().contains(ev.mouseX, ev.mouseY))
            finish(true);
        else if (cancelArea().contains(ev.mouseX, ev.mouseY))
            finish(false);
        for (int row = 0; row < kRows; ++row)
            if (rowArea(row).contains(ev.mouseX, ev.mouseY) && _first + row < count) {
                const bool again = _selected == _first + row;
                select(_first + row);
                if (again || ev.clicks >= 2)
                    finish(true);
            }
        break;
    default:
        break;
    }
}

void FileChooser::draw(Surface &frame) const {
    fill(frame, kBox, {0, 0, 0});
    edge(frame, kBox, kEdge);
    font::drawText(frame, kBox.left + 16, kBox.top + 14, shortened(_heading), kBright, kScale);
    const int count = int(_files.size());
    if (!count)
        font::drawText(frame, rowArea(0).left + 4, rowArea(0).top + 4, "No files", kInk, kScale);
    for (int row = 0; row < kRows && _first + row < count; ++row) {
        const Rect r = rowArea(row);
        const bool on = _first + row == _selected;
        if (on)
            fill(frame, r, kSelected);
        font::drawText(frame, r.left + 4, r.top + 4, shortened(_files[size_t(_first + row)]), on ? kBright : kInk,
                       kScale);
    }
    // How far down the list the rows are.
    if (count > kRows) {
        const int top = kListTop;
        const int height = kRows * kRowHeight;
        const int thumb = std::max(12, height * kRows / count);
        const int at = top + (height - thumb) * _first / (count - kRows);
        fill(frame, {kBox.right - 12, top, kBox.right - 8, top + height}, kEdge);
        fill(frame, {kBox.right - 14, at, kBox.right - 6, at + thumb}, kInk);
    }
    if (_save) {
        const Rect field{kBox.left + 16, kNameTop, kBox.right - 16, kNameTop + 26};
        edge(frame, field, kEdge);
        font::drawText(frame, field.left + 6, field.top + 5, shortened(_name) + "_", kBright, kScale);
    }
    for (const auto &[area, label] :
         {std::pair{okArea(), _save ? "Save" : "Open"}, std::pair{cancelArea(), "Cancel"}}) {
        edge(frame, area, kEdge);
        const int width = int(std::char_traits<char>::length(label)) * font::kAdvance * kScale;
        font::drawText(frame, area.left + (area.width() - width) / 2, area.top + 6, label, kInk, kScale);
    }
}

} // namespace reluva::sparkal
