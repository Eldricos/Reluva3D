// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/pages/viewers.h"

#include "graphics/font.h"

#include <algorithm>

namespace reluva::ishell {

namespace {

constexpr int kLineHeight = 10;
constexpr size_t kLinesShown = size_t((kViewerHeight - 2 * kHeadingHeight) / kLineHeight);

} // namespace

DocumentPage::DocumentPage(const std::filesystem::path &content) {
    if (_db.open(content))
        _db = {};
}

void DocumentPage::select(size_t index) {
    _current = index;
    _first = 0;
    _lines.assign(1, {});
    std::string text;
    if (!_db.read(_db.entries()[index].name, text))
        text = "can't be read";
    for (const char c : text) {
        if (c == '\r' || c == '\n')
            _lines.emplace_back();
        else if (c == '\t')
            _lines.back() += "  ";
        else
            _lines.back() += c;
    }
}

void DocumentPage::handleKey(uint32_t key) {
    const size_t last = _lines.size() - std::min(_lines.size(), kLinesShown);
    if (key == key::kDown)
        _first = std::min(_first + 1, last);
    else if (key == key::kUp)
        _first -= std::min<size_t>(_first, 1);
    else if (key == key::kSpace)
        _first = std::min(_first + kLinesShown, last);
}

void DocumentPage::draw(Surface &screen, uint64_t /*now*/) {
    drawHeading(screen, std::to_string(_current + 1) + "/" + std::to_string(count()) + "  " +
                            _db.entries()[_current].name + "  line " + std::to_string(_first + 1) + " of " +
                            std::to_string(_lines.size()));
    for (size_t n = 0; n < kLinesShown && _first + n < _lines.size(); n++)
        font::drawText(screen, 4, kHeadingHeight + int(n) * kLineHeight, _lines[_first + n], {200, 210, 200});
    drawKeys(screen, "Left/Right: document  Up/Down, Space: scroll");
}

} // namespace reluva::ishell
