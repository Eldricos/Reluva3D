// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/monitor.h"

#include "graphics/ega.h"

#include <algorithm>

namespace reluva::keen {

Monitor::Monitor(System &system, const std::map<std::string, std::string> &settings) : _sys(system) {
    const auto setting = settings.find(kBorderSetting);
    _showsBorder = setting == settings.end() || setting->second != "0";
}

Error Monitor::start() {
    _sys.setPixelHeight(1.2F);
    if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8))
        return err;
    _screen.create(kWidth, kHeight, PixelFormat::kCLUT8);
    showColors();
    update();
    return Error::success();
}

void Monitor::setColors(std::span<const uint8_t> registers) {
    std::copy_n(registers.begin(), _registers.size(), _registers.begin());
    showColors();
    update();
}

void Monitor::setBorder(uint8_t value) {
    if (value == _border)
        return;
    _border = value;
    const Color color = ega::registerColor(value);
    const bool black = !color.r && !color.g && !color.b;
    if (_wide == (black || !_showsBorder))
        resize();
    showColors();
    update();
}

void Monitor::resize() {
    const int width = _wide ? kWidth : kWidth + 2 * kSide;
    const int height = _wide ? kHeight : kHeight + 2 * kAbove;
    // Without the room for it there's only no border.
    if (_sys.initGraphics(width, height, PixelFormat::kCLUT8))
        return;
    Surface before = _screen;
    const bool wasWide = _wide;
    _wide = !_wide;
    _screen.create(width, height, PixelFormat::kCLUT8);
    // The border's own colour, after the picture's 16.
    std::ranges::fill(_screen.pixels, uint8_t(_registers.size()));
    for (int y = 0; y < kHeight; ++y)
        std::copy_n(before.row(y + (wasWide ? kAbove : 0)) + (wasWide ? kSide : 0), kWidth, row(y));
}

void Monitor::showColors() {
    std::array<Color, ega::kColors + 1> palette;
    for (size_t i = 0; i < _registers.size(); ++i)
        palette[i] = ega::registerColor(_registers[i]);
    palette.back() = ega::registerColor(_border);
    _sys.setPalette(palette.data(), 0, int(palette.size()));
}

} // namespace reluva::keen
