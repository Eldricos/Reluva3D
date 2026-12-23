// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/sprites.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/phoenixvr/game/pointers.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace reluva::phoenixvr {

namespace {

std::string upper(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

// game.exe rounds a frame half away from 0 (0x44be89 to 0x44bea2).
int rounded(float f) {
    return static_cast<int>(f >= 0 ? f + 0.5f : f - 0.5f);
}

} // namespace

int Sprites::index(std::string_view name) const {
    const std::string wanted = upper(name);
    for (size_t i = 0; i < _sprites.size(); i++)
        if (_sprites[i].name == wanted)
            return static_cast<int>(i);
    return -1;
}

const Sprite *Sprites::find(std::string_view name) const {
    const int i = index(name);
    return i < 0 ? nullptr : &_sprites[size_t(i)];
}

Error Sprites::load(const std::filesystem::path &level, std::string_view name, const std::string &file,
                    std::optional<int> frame, std::optional<std::pair<int, int>> hot) {
    const auto path = fs::findFile(level, file);
    std::vector<uint8_t> data;
    image::Image picture;
    if (!path || !readFile(*path, data))
        return Error::fail("Couldn't read " + file);
    if (Error err = decodePicture(data, picture, _colour))
        return Error::fail(file + ": " + err.message);
    return add(name, std::move(picture), frame, hot);
}

Error Sprites::add(std::string_view name, image::Image picture, std::optional<int> frame,
                   std::optional<std::pair<int, int>> hot) {
    if (name.empty())
        return Error::fail("a sprite without a name");
    if (name.size() > 63)
        return Error::fail("a sprite's name longer than 63 letters");
    if (frame && *frame < 0)
        frame.reset();
    int i = index(name);
    if (i < 0) {
        if (_sprites.size() >= size_t(kCount))
            return Error::fail("no room for another sprite (256)");
        _sprites.push_back({upper(name), {}, 0, 0});
        i = static_cast<int>(_sprites.size()) - 1;
    } else if (!frame) {
        // Loaded again without a frame: a new picture, its frames gone (0x43dada).
        _sprites[size_t(i)].frames.clear();
    }
    Sprite &s = _sprites[size_t(i)];
    const size_t n = size_t(frame.value_or(0));
    if (s.frames.size() <= n)
        s.frames.resize(n + 1);
    const bool first = std::all_of(s.frames.begin(), s.frames.end(), [](const image::Image &f) { return f.w == 0; });
    if (first) {
        s.hotX = picture.w / 2;
        s.hotY = picture.h / 2;
    }
    s.frames[n] = std::move(picture);
    if (hot) {
        s.hotX = hot->first;
        s.hotY = hot->second;
    }
    return Error::success();
}

void Sprites::close(std::string_view name) {
    const int i = index(name);
    if (i < 0)
        return;
    for (auto *slots : {&_warp, &_screen})
        for (Shown &shown : *slots) {
            if (shown.sprite == i)
                shown = {};
            else if (shown.sprite > i)
                shown.sprite--;
        }
    _sprites.erase(_sprites.begin() + i);
}

bool Sprites::show(bool inWarp, int slot, std::string_view name, const Shown &place) {
    if (slot < 0 || slot >= kSlots)
        return false;
    std::array<Shown, kSlots> &slots = inWarp ? _warp : _screen;
    if (name.empty()) {
        slots[size_t(slot)] = {};
        return true;
    }
    const int i = index(name);
    if (i < 0)
        return false;
    Shown &shown = slots[size_t(slot)];
    shown = place;
    shown.sprite = i;
    shown.frame = float(place.first);
    return true;
}

void Sprites::hide(bool inWarp, int slot) {
    show(inWarp, slot, "", {});
}

void Sprites::hideWarp() {
    _warp.fill({});
}

void Sprites::hideScreen() {
    // The slots past 100 are kept.
    std::fill_n(_screen.begin(), 101, Shown{});
}

const Shown *Sprites::slot(bool inWarp, int slot) const {
    if (slot < 0 || slot >= kSlots)
        return nullptr;
    return &(inWarp ? _warp : _screen)[size_t(slot)];
}

std::vector<bool> Sprites::under(const ViewAngles &view, int width, int height, float yaw, float pitch) const {
    std::vector<bool> out(size_t(kSlots), false);
    float px = 0;
    float py = 0;
    if (!screenPoint(view, width, height, yaw, pitch, px, py))
        return out;
    for (size_t i = 0; i < out.size(); i++) {
        const image::Image *pic = picture(_warp[i]);
        float sx = 0;
        float sy = 0;
        if (!pic || !screenPoint(view, width, height, _warp[i].x, _warp[i].y, sx, sy))
            continue;
        const Sprite &s = _sprites[size_t(_warp[i].sprite)];
        // In whole pixels, as the game's are (0x44bc6d).
        const int left = int(sx) - s.hotX;
        const int top = int(sy) - s.hotY;
        const int x = int(px);
        const int y = int(py);
        // Both edges taken, so a column past the picture and a row below it count (0x44bc7c).
        out[i] = x >= left && x <= left + pic->w && y >= top && y <= top + pic->h;
    }
    return out;
}

void Sprites::step(float seconds) {
    for (auto *slots : {&_warp, &_screen})
        for (Shown &shown : *slots) {
            if (shown.sprite < 0 || shown.loop < 0)
                continue;
            shown.frame += seconds * shown.rate;
            if (rounded(shown.frame) > shown.last)
                shown.frame = float(shown.loop);
        }
}

const image::Image *Sprites::picture(const Shown &shown) const {
    if (shown.sprite < 0 || size_t(shown.sprite) >= _sprites.size())
        return nullptr;
    const Sprite &s = _sprites[size_t(shown.sprite)];
    const int n = rounded(shown.frame);
    if (n < 0 || size_t(n) >= s.frames.size() || s.frames[size_t(n)].w == 0)
        return nullptr;
    return &s.frames[size_t(n)];
}

void Sprites::draw(Surface &out, const ViewAngles &view) const {
    drawWarp(out, view);
    drawScreen(out);
}

void Sprites::drawWarp(Surface &out, const ViewAngles &view) const {
    for (int i = kSlots - 1; i >= 0; i--) {
        const Shown &shown = _warp[size_t(i)];
        const image::Image *pic = picture(shown);
        float x = 0;
        float y = 0;
        if (pic && screenPoint(view, out.w, out.h, shown.x, shown.y, x, y))
            drawPicture(out, *pic, _sprites[size_t(shown.sprite)].hotX, _sprites[size_t(shown.sprite)].hotY, x, y,
                        _colour);
    }
}

void Sprites::drawScreen(Surface &out) const {
    // The screen's are placed in the window as on a 640 x 480 one.
    const float sx = float(out.w) / 640.0f;
    const float sy = float(out.h) / 480.0f;
    for (int i = kSlots - 1; i >= 0; i--) {
        const Shown &shown = _screen[size_t(i)];
        if (const image::Image *pic = picture(shown))
            drawPicture(out, *pic, _sprites[size_t(shown.sprite)].hotX, _sprites[size_t(shown.sprite)].hotY,
                        shown.x * sx, shown.y * sy, _colour);
    }
}

int Sprites::number(std::string_view name) {
    for (size_t i = 0; i < _numbered.size(); i++)
        if (_numbered[i] == name)
            return static_cast<int>(i);
    _numbered.emplace_back(name);
    return static_cast<int>(_numbered.size()) - 1;
}

std::string Sprites::numbered(float n) const {
    if (n < 0 || n >= float(_numbered.size()))
        return "";
    return _numbered[size_t(n)];
}

} // namespace reluva::phoenixvr
