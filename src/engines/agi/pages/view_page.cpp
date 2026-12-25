// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/events.h"
#include "engines/agi/graphics/screen.h"
#include "engines/agi/pages/viewers.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr uint64_t kCelMs = 200;
constexpr Color kBehind{0x48, 0x48, 0x58};

} // namespace

ViewPage::ViewPage(const Resources &resources) : _choice(resources, ResourceType::kView) {
    if (!empty())
        load();
}

void ViewPage::load() {
    std::span<const uint8_t> data;
    _view = {};
    _error = _choice.find(data);
    if (!_error)
        _error = parseView(data, _view);
    _loop = 0;
    _cel = 0;
}

void ViewPage::draw(Surface &screen) {
    const Rect area{0, 0, screen.w, screen.h - kInfoHeight};
    fill(screen, area, kBehind);
    if (_loop >= _view.loops.size() || _cel >= _view.loops[_loop].cels.size()) {
        drawInfo(screen, _choice.text(), _error ? _error.message : "it has no cels");
        return;
    }
    const std::vector<Cel> &cels = _view.loops[_loop].cels;
    const Cel &cel = cels[_cel];
    // Twice as wide as high, as on the original's screen. Every cel of the
    // loop is at the same size, its feet in the same place.
    int width = 1;
    int height = 1;
    for (const Cel &other : cels) {
        width = std::max(width, int(other.width));
        height = std::max(height, int(other.height));
    }
    const int scale = std::max(1, std::min(area.width() / (width * 2), area.height() / height));
    const int left = (area.width() - width * scale * 2) / 2;
    const int top = (area.height() + height * scale) / 2 - cel.height * scale;
    for (int y = 0; y < cel.height; ++y) {
        for (int x = 0; x < cel.width; ++x) {
            const uint8_t colour = cel.pixels[size_t(y) * size_t(cel.width) + size_t(x)];
            if (colour != cel.transparent)
                fill(screen, {left + x * scale * 2, top + y * scale, left + (x + 1) * scale * 2, top + (y + 1) * scale},
                     kColours[colour]);
        }
    }
    std::string first = _choice.text() + ", loop " + std::to_string(_loop) + " of " +
                        std::to_string(_view.loops.size()) + ", cel " + std::to_string(_cel) + " of " +
                        std::to_string(cels.size()) + ": " + std::to_string(cel.width) + " x " +
                        std::to_string(cel.height) + (cel.mirrored ? ", mirrored" : "");
    if (!_view.description.empty())
        first += "   \"" + _view.description + "\"";
    drawInfo(screen, first, "Up/Down: loop   , and .: cel   Space: play or stop   Tab: next page");
}

bool ViewPage::handleKey(uint32_t key) {
    if (_choice.handleKey(key)) {
        load();
        return true;
    }
    const size_t loops = _view.loops.size();
    const size_t cels = _loop < loops ? _view.loops[_loop].cels.size() : 0;
    if (!cels)
        return false;
    switch (key) {
    case key::kUp:
    case key::kDown:
        _loop = (_loop + (key == key::kDown ? 1 : loops - 1)) % loops;
        _cel = 0;
        return true;
    case ',':
    case '.':
        _cel = (_cel + (key == '.' ? 1 : cels - 1)) % cels;
        _playing = false;
        return true;
    case key::kSpace:
        _playing = !_playing;
        return true;
    default:
        return false;
    }
}

bool ViewPage::update(uint64_t nowMs) {
    if (!_playing || nowMs < _nextCel || _loop >= _view.loops.size() || _view.loops[_loop].cels.size() < 2)
        return false;
    _nextCel = nowMs + kCelMs;
    _cel = (_cel + 1) % _view.loops[_loop].cels.size();
    return true;
}

} // namespace reluva::agi
