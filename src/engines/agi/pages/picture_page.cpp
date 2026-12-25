// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/events.h"
#include "engines/agi/graphics/canvas.h"
#include "engines/agi/graphics/screen.h"
#include "engines/agi/pages/viewers.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr int kScale = kViewerWidth / kPictureWidth;
constexpr int kRowScale = 2;
constexpr uint64_t kStepMs = 20;

} // namespace

PicturePage::PicturePage(const Resources &resources) : _choice(resources, ResourceType::kPicture) {
    if (!empty())
        load();
}

void PicturePage::load() {
    std::span<const uint8_t> data;
    _picture = {};
    _error = _choice.find(data);
    if (!_error)
        _error = parsePicture(data, _picture);
    _steps = _picture.steps.size();
    _playing = false;
}

void PicturePage::draw(Surface &screen) {
    Picture drawn;
    drawn.steps.assign(_picture.steps.begin(), _picture.steps.begin() + std::ptrdiff_t(_steps));
    Canvas canvas;
    canvas.draw(drawn);
    for (int y = 0; y < kPictureHeight; ++y)
        for (int x = 0; x < kPictureWidth; ++x)
            fill(screen, {x * kScale, y * kRowScale, (x + 1) * kScale, (y + 1) * kRowScale},
                 kColours[_priorities ? canvas.priority(x, y) : canvas.colour(x, y)]);
    drawInfo(screen, _choice.text() + (_priorities ? ", its priorities" : ""),
             _error ? _error.message
                    : "step " + std::to_string(_steps) + " of " + std::to_string(_picture.steps.size()) +
                          "   Up/Down: steps   Space: draw it   P: priorities   Tab: next page");
}

bool PicturePage::handleKey(uint32_t key) {
    if (_choice.handleKey(key)) {
        load();
        return true;
    }
    switch (key) {
    case key::kUp:
        _steps -= std::min<size_t>(_steps, 1);
        _playing = false;
        return true;
    case key::kDown:
        _steps = std::min(_steps + 1, _picture.steps.size());
        _playing = false;
        return true;
    case key::kSpace:
        _playing = !_playing;
        if (_playing && _steps == _picture.steps.size())
            _steps = 0;
        return true;
    case 'p':
        _priorities = !_priorities;
        return true;
    default:
        return false;
    }
}

bool PicturePage::update(uint64_t nowMs) {
    if (!_playing || nowMs < _nextStep)
        return false;
    _nextStep = nowMs + kStepMs;
    _steps = std::min(_steps + 1, _picture.steps.size());
    _playing = _steps < _picture.steps.size();
    return true;
}

} // namespace reluva::agi
