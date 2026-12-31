// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/bitmap.h"
#include "engines/director/pages/viewers.h"

#include <algorithm>

namespace reluva::director {

namespace {

constexpr Color kElsewhere = {120, 120, 140}; // a film, or a film loop
constexpr Color kMissing = {230, 60, 60};

void outline(Surface &out, int left, int top, int width, int height, Color color) {
    const auto set = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= out.w || y >= out.h)
            return;
        uint8_t *pixel = out.row(y) + ptrdiff_t(x) * 4;
        pixel[0] = color.r;
        pixel[1] = color.g;
        pixel[2] = color.b;
    };
    for (int x = 0; x < width; ++x) {
        set(left + x, top);
        set(left + x, top + height - 1);
    }
    for (int y = 0; y < height; ++y) {
        set(left, top + y);
        set(left + width - 1, top + y);
    }
}

void stretch(const Surface &picture, const Sprite &sprite, int left, int top, Surface &out) {
    const bool clearsWhite = sprite.ink == kInkMatte || sprite.ink == kInkBackgroundTransparent;
    const int solid = sprite.ink == kInkBlend ? 255 - sprite.blend : 255;
    for (int y = std::max(0, -top); y < sprite.height && top + y < out.h; ++y)
        for (int x = std::max(0, -left); x < sprite.width && left + x < out.w; ++x) {
            const uint8_t *from =
                picture.row(int(int64_t(y) * picture.h / sprite.height)) + int64_t(x) * picture.w / sprite.width * 4;
            if (clearsWhite && from[0] == 255 && from[1] == 255 && from[2] == 255)
                continue;
            uint8_t *to = out.row(top + y) + ptrdiff_t(left + x) * 4;
            for (int c = 0; c < 3; ++c)
                to[c] = uint8_t((from[c] * solid + to[c] * (255 - solid)) / 255);
        }
}

} // namespace

void sketchFrame(const Frame &frame, const FindMember &find, Surface &out) {
    for (const Sprite &sprite : frame.sprites) {
        if (sprite.empty())
            continue;
        const Movie::Found found = find(sprite.what);
        Bitmap bitmap;
        Surface picture;
        if (!found.member || found.member->kind != MemberKind::kBitmap ||
            readBitmap(found.member->details, found.cast->media(*found.member, "BITD"), bitmap) ||
            !toFullColor(bitmap, picture)) {
            // A field is placed by its corner, the rest by their middle.
            const bool byCorner = found.member && found.member->kind == MemberKind::kField;
            outline(out, sprite.x - (byCorner ? 0 : sprite.width / 2), sprite.y - (byCorner ? 0 : sprite.height / 2),
                    sprite.width, sprite.height, found.member ? kElsewhere : kMissing);
            continue;
        }
        if (picture.w < 1 || picture.h < 1)
            continue;
        stretch(picture, sprite, sprite.x - bitmap.registrationX * sprite.width / picture.w,
                sprite.y - bitmap.registrationY * sprite.height / picture.h, out);
    }
}

} // namespace reluva::director
