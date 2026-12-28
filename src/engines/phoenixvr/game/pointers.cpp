// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/pointers.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <cmath>

namespace reluva::phoenixvr {

namespace {

constexpr int kScreenWidth = 640;
constexpr int kScreenHeight = 480;

struct CursorFile {
    const char *name;
    int hotX;
    int hotY;
};

// Load_Cursors' table, pointer by pointer (0x4124b5 to 0x4125cc).
constexpr std::array<CursorFile, 5> kCursorFiles{{
    {"cursor_none.tga", 12, 19},
    {"cursor_action.tga", 4, 6},
    {"cursor_take.tga", 10, 16},
    {"cursor_look.tga", 10, 11},
    {"cursor_tool.tga", 1, 7},
}};

// A picture over the screen as the software drawer blends it (0x442c80):
// alpha 0 left, 255 copied, else each channel's two parts each cut by >> 8,
// so a part-clear pixel comes out a little darker.
void blend(Surface &out, const image::Image &picture, int x, int y, ColourDepth colour) {
    for (int row = std::max(0, -y); row < picture.h && y + row < out.h; ++row) {
        uint8_t *to = out.row(y + row);
        for (int col = std::max(0, -x); col < picture.w && x + col < out.w; ++col) {
            const uint8_t *from = picture.pixel(col, row);
            const int a = from[3];
            uint8_t *d = to + size_t(x + col) * 4;
            if (a == 0)
                continue;
            if (a == 255)
                std::copy_n(from, 3, d);
            else
                blendPixel(d, from, a, colour);
            d[3] = 255;
        }
    }
}

} // namespace

void drawPicture(Surface &out, const image::Image &from, int hotX, int hotY, float x, float y, ColourDepth colour) {
    if (from.w == 0 || from.h == 0)
        return;
    const int width = int(std::lround(float(out.w) / kScreenWidth * float(from.w)));
    const int height = int(std::lround(float(out.h) / kScreenHeight * float(from.h)));
    if (width <= 0 || height <= 0)
        return;
    image::Image sized{width, height, std::vector<uint8_t>(size_t(width) * height * 4)};
    for (int row = 0; row < height; ++row)
        for (int col = 0; col < width; ++col)
            std::copy_n(from.pixel(col * from.w / width, row * from.h / height), 4, sized.pixel(col, row));
    const float sizedHotX = float(hotX) * float(width) / float(from.w);
    const float sizedHotY = float(hotY) * float(height) / float(from.h);
    blend(out, sized, int(std::lround(x - sizedHotX)), int(std::lround(y - sizedHotY)), colour);
}

void Pointers::load(int n, image::Image picture) {
    if (n < 0 || n >= kCount)
        return;
    Pointer &p = _pointers[size_t(n)].emplace();
    p.hotX = picture.w / 2;
    p.hotY = picture.h / 2;
    p.picture = std::move(picture);
}

void Pointers::setHotPoint(int n, int x, int y) {
    if (n < 0 || n >= kCount || !_pointers[size_t(n)])
        return;
    _pointers[size_t(n)]->hotX = x;
    _pointers[size_t(n)]->hotY = y;
}

void Pointers::close(int n) {
    if (n >= 0 && n < kCount)
        _pointers[size_t(n)].reset();
}

std::optional<std::pair<int, int>> Pointers::chooseByItem(std::optional<int> itemState, int state, int n) {
    static constexpr std::array kStates{0, 1, 3, 5};
    if (state < 0 || state >= int(kStates.size()))
        return std::nullopt;
    std::pair<int, int> chosen{kOnTest, n};
    if (itemState)
        chosen = *itemState == kStates[size_t(state)] ? std::pair{kOnIdle, n} : std::pair{kOnTest, 0};
    choose(chosen.first, chosen.second);
    return chosen;
}

void Pointers::carry(image::Image sprite, int dx, int dy) {
    _carried = Carried{std::move(sprite), dx, dy};
}

void Pointers::choose(int kind, int n) {
    (kind == kOnTest ? _test : _idle) = n;
}

const Pointer *Pointers::pointer(int n) const {
    if (n < 0 || n >= kCount || !_pointers[size_t(n)])
        return nullptr;
    return &*_pointers[size_t(n)];
}

const Pointer *Pointers::shown(bool overHotSpot) const {
    if (overHotSpot && pointer(_test))
        return pointer(_test);
    return pointer(_idle);
}

Error loadCursors(const std::filesystem::path &game, Pointers &pointers) {
    for (size_t n = 0; n < kCursorFiles.size(); ++n) {
        const auto path = fs::findFile(game, std::string("data/Sprites/") + kCursorFiles[n].name);
        std::vector<uint8_t> data;
        image::Image picture;
        if (!path || !readFile(*path, data))
            return Error::fail(std::string("Couldn't read data/Sprites/") + kCursorFiles[n].name);
        if (Error err = decodePicture(data, picture, pointers.colour()))
            return err;
        pointers.load(int(n), std::move(picture));
        pointers.setHotPoint(int(n), kCursorFiles[n].hotX, kCursorFiles[n].hotY);
    }
    return Error::success();
}

Error loadCursor(const std::filesystem::path &level, int n, const std::string &file,
                 std::optional<std::pair<int, int>> hot, Pointers &pointers) {
    if (n < 0 || n >= Pointers::kCount)
        return Error::fail("'" + std::to_string(n) + "' not a cursor number (0 - 63)");
    const auto path = fs::findFile(level, file);
    std::vector<uint8_t> data;
    image::Image picture;
    if (!path || !readFile(*path, data))
        return Error::fail("Couldn't read " + file);
    if (Error err = decodePicture(data, picture, pointers.colour()))
        return err;
    pointers.load(n, std::move(picture));
    if (hot)
        pointers.setHotPoint(n, hot->first, hot->second);
    return Error::success();
}

std::optional<std::pair<float, float>> pointerPlace(const Look &look, int width, int height) {
    switch (look.mode()) {
    case PointerMode::kSystem:
        return std::nullopt;
    case PointerMode::kFollow:
        // (320, 240) in the game, a 640 x 480 window's middle.
        return std::pair{float(width) / 2, float(height) / 2};
    default:
        return std::pair{(look.pointerX() + 1) * float(width) / 2, (look.pointerY() + 1) * float(height) / 2};
    }
}

void drawPointer(Surface &out, const Pointer &pointer, float x, float y, ColourDepth colour) {
    drawPicture(out, pointer.picture, pointer.hotX, pointer.hotY, x, y, colour);
}

void drawCarried(Surface &out, const Carried &carried, float x, float y, ColourDepth colour) {
    // A sprite's hot point is its middle (0x44b760).
    drawPicture(out, carried.picture, carried.picture.w / 2, carried.picture.h / 2, x + float(carried.dx),
                y + float(carried.dy), colour);
}

} // namespace reluva::phoenixvr
