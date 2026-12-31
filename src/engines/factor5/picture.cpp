// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/picture.h"

#include "engines/factor5/host/widescreen.h"
#include "graphics/gfx3d.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::factor5 {

namespace {

constexpr int kWidth = 640;
constexpr int kHeight = 480;

std::string setting(const std::map<std::string, std::string> &settings, const char *key) {
    const auto it = settings.find(key);
    return it == settings.end() ? std::string() : it->second;
}

int number(const std::map<std::string, std::string> &settings, const char *key, int otherwise) {
    const std::string value = setting(settings, key);
    return value.empty() ? otherwise : std::clamp(std::atoi(value.c_str()), 1, 4);
}

} // namespace

Picture::Picture(System &system, const std::map<std::string, std::string> &settings)
    : _sys(system), _wantCard(setting(settings, "drawing") == "gpu"), _scale(number(settings, "renderscale", 2)),
      _samples(number(settings, "antialiasing", 4)), _wide(factor5::wideWidth(setting(settings, "widescreen"))) {
}

Picture::~Picture() {
    _scenes.setRenderer(nullptr);
}

Error Picture::open() {
    if (Error e = resize(_wide ? _wide : kWidth, kHeight))
        return e;
    if (_onCard)
        _scenes.draw(nullptr, _screen);
    else
        _sys.updateScreen(_screen);
    return Error::success();
}

Error Picture::resize(int width, int height) {
    _screen.create(width, height, PixelFormat::kRGBA32);
    _scenes.setRenderer(nullptr);
    if (_wantCard) {
        gfx::Renderer3D *renderer = nullptr;
        const Error e = _sys.init3D(width * _scale, height * _scale, renderer);
        if (!e && renderer) {
            _onCard = true;
            renderer->setMultisampling(_samples);
            _scenes.setRenderer(renderer);
            return Error::success();
        }
        // Once the game leaves its 3D out of its frames, they can't be
        // shown without a card.
        if (_onCard)
            return e ? e : Error::fail("the graphics card can't draw any more");
        _wantCard = false;
    }
    return _sys.initGraphics(width, height, PixelFormat::kRGBA32);
}

Error Picture::show(const std::vector<uint32_t> &pixels, int width, int height, const x86::DirectX::Scene *scene) {
    // The menus' width in a window as wide as flight's.
    const int wide = _wide * height / kHeight & ~1;
    const bool narrower = _wide && width * kHeight == height * kWidth;
    _margin = narrower ? (wide - width) / 2 : 0;
    if (width + 2 * _margin != _screen.w || height != _screen.h)
        if (Error e = resize(width + 2 * _margin, height))
            return e;
    if (_margin)
        for (int y = 0; y < height; ++y)
            for (uint8_t *at = _screen.row(y), *end = at + size_t(_screen.w) * 4; at < end; at += 4)
                at[0] = at[1] = at[2] = 0, at[3] = 255;
    // 0xAARRGGBB to R, G, B, A in memory.
    for (int y = 0; y < height; ++y) {
        uint8_t *row = _screen.row(y) + size_t(_margin) * 4;
        const uint32_t *from = &pixels[size_t(y) * size_t(width)];
        for (int x = 0; x < width; ++x, row += 4) {
            row[0] = uint8_t(from[x] >> 16);
            row[1] = uint8_t(from[x] >> 8);
            row[2] = uint8_t(from[x]);
            row[3] = _onCard && scene ? uint8_t(from[x] >> 24) : 255;
        }
    }
    if (_onCard)
        _scenes.draw(scene, _screen, _margin);
    else
        _sys.updateScreen(_screen);
    return Error::success();
}

void Picture::toGame(Event &event) const {
    if (_onCard) {
        event.mouseX /= _scale;
        event.mouseY /= _scale;
        event.moveX /= float(_scale);
        event.moveY /= float(_scale);
    }
    if (_margin)
        event.mouseX = std::clamp(event.mouseX - _margin, 0, _screen.w - 2 * _margin - 1);
}

} // namespace reluva::factor5
