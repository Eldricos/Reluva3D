// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/pages/viewers.h"

#include "common/events.h"

namespace reluva::paganitzu {

TextPage::TextPage(const Part &part, const std::filesystem::path &dir) {
    std::vector<uint8_t> file;
    if (!readPartFile(part, dir, ".003", file) || _font.read(file) || !readPartFile(part, dir, ".005", file) ||
        _messages.read(file))
        return;
    bool begins = true;
    for (size_t i = 0; i < _messages.lines().size(); ++i) {
        if (begins)
            _numbers.push_back(i + 1);
        begins = _messages.lines()[i].last;
    }
}

void TextPage::handleKey(uint32_t key) {
    if (key == 'c')
        _display = _display == Display::kEga ? Display::kCga : Display::kEga;
}

void TextPage::draw(Surface &screen) const {
    const size_t number = _numbers[_current];
    drawPicture(screen, drawMessage(_font, _messages.message(number), _display), _display);
    drawHeading(screen, "Message " + std::to_string(number));
    drawKeys(screen, "Left/Right: message  C: EGA or CGA");
}

} // namespace reluva::paganitzu
