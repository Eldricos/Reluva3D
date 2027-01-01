// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/stage/painter.h"

#include "engines/director/formats/palette.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace reluva::director {

namespace {

constexpr int kDeepestLoop = 4; // loops in loops: against one that holds itself

/** What of a picture isn't drawn. */
enum class Clears {
    kNothing,
    kOutside,    // the white joined to the picture's edge
    kBackground, // every pixel of the background colour
};

// The player blends by its `mixed` mark and not by the ink, which then only says what is cleared (0x401f44).
Clears whatIsCleared(const Sprite &sprite) {
    if (sprite.ink == kInkBackgroundTransparent)
        return Clears::kBackground;
    return sprite.blends() || sprite.ink == kInkMatte ? Clears::kOutside : Clears::kNothing;
}

Color backgroundOf(const Sprite &sprite) {
    constexpr int kMoviePalette = -101;
    return sprite.mixed ? Color{255, 255, 255} : (*builtInPalette(kMoviePalette))[sprite.background];
}

struct Look {
    Clears clears = Clears::kNothing;
    Color background;
    const std::vector<uint8_t> *outside = nullptr; // for kOutside
    int solid = 255;
};

void drawStretched(const Surface &picture, const LoopArea &to, const Look &look, Surface &out) {
    const int left = std::max(0, -to.left);
    const int right = std::min(to.width, out.w - to.left);
    if (left >= right)
        return;
    std::vector<int> columns(size_t(right - left)); // of the picture
    for (int x = left; x < right; ++x)
        columns[size_t(x - left)] = int(int64_t(x) * picture.w / to.width);
    const bool isPlain = look.clears == Clears::kNothing && look.solid == 255 && picture.w == to.width;
    for (int y = std::max(0, -to.top); y < to.height && to.top + y < out.h; ++y) {
        const int fromY = int(int64_t(y) * picture.h / to.height);
        const uint8_t *row = picture.row(fromY);
        const uint8_t *outside =
            look.clears == Clears::kOutside ? look.outside->data() + size_t(fromY) * size_t(picture.w) : nullptr;
        uint8_t *pixel = out.row(to.top + y) + ptrdiff_t(to.left + left) * 4;
        if (isPlain) {
            std::copy_n(row + ptrdiff_t(left) * 4, columns.size() * 4, pixel);
            continue;
        }
        for (const int fromX : columns) {
            const uint8_t *from = row + ptrdiff_t(fromX) * 4;
            uint8_t *const at = std::exchange(pixel, pixel + 4);
            if (outside && outside[fromX] != 0)
                continue;
            if (look.clears == Clears::kBackground && from[0] == look.background.r && from[1] == look.background.g &&
                from[2] == look.background.b)
                continue;
            if (look.solid == 255) {
                at[0] = from[0];
                at[1] = from[1];
                at[2] = from[2];
                continue;
            }
            for (int c = 0; c < 3; ++c)
                at[c] = uint8_t((from[c] * look.solid + at[c] * (255 - look.solid) + 127) / 255);
        }
    }
}

void fill(const LoopArea &area, Color color, Surface &out) {
    for (int y = std::max(0, area.top); y < std::min(out.h, area.top + area.height); ++y) {
        for (int x = std::max(0, area.left); x < std::min(out.w, area.left + area.width); ++x) {
            uint8_t *pixel = out.row(y) + ptrdiff_t(x) * 4;
            pixel[0] = color.r;
            pixel[1] = color.g;
            pixel[2] = color.b;
        }
    }
}

/** Where something at `area` goes, `from` being stretched to `to`. */
LoopArea moved(const LoopArea &area, const LoopArea &from, const LoopArea &to) {
    if (from.width <= 0 || from.height <= 0)
        return {};
    const auto across = [&](int x) { return to.left + int(int64_t(x - from.left) * to.width / from.width); };
    const auto down = [&](int y) { return to.top + int(int64_t(y - from.top) * to.height / from.height); };
    LoopArea out;
    out.left = across(area.left);
    out.top = down(area.top);
    out.width = across(area.left + area.width) - out.left;
    out.height = down(area.top + area.height) - out.top;
    return out;
}

} // namespace

std::vector<Undrawn> Painter::paint(const Frame &frame, std::span<const Moving> moving, Surface &out, const Cast *own) {
    _undrawn.clear();
    _pictures.trim();
    paintScore(frame, moving, own, nullptr, 0, out);
    return std::move(_undrawn);
}

void Painter::paintScore(const Frame &frame, std::span<const Moving> moving, const Cast *own, const Placing *placing,
                         int depth, Surface &out) {
    for (size_t i = 0; i < frame.sprites.size(); ++i)
        if (!frame.sprites[i].empty())
            paintSprite(frame.sprites[i], i < moving.size() ? moving[i] : Moving(), own, placing, depth, out);
}

void Painter::paintSprite(const Sprite &sprite, const Moving &moving, const Cast *own, const Placing *placing,
                          int depth, Surface &out) {
    const Movie::Found found = _find(sprite.what, own);
    const LoopArea at = place(sprite, found);
    const LoopArea to = placing ? moved(at, placing->from, placing->to) : at;
    const auto undrawn = [&](const std::string &why) {
        _undrawn.push_back({sprite.what, why, to.left, to.top, to.width, to.height});
    };
    if (!found.member)
        return undrawn("isn't there");
    if (found.member->kind == MemberKind::kDigitalVideo) {
        if (moving.film)
            drawStretched(*moving.film, to, {}, out);
        else
            undrawn("is a film that isn't playing");
        return;
    }
    if (found.member->kind == MemberKind::kFilmLoop) {
        const Loop &loop = this->loop(found);
        if (!loop.problem.empty() || depth >= kDeepestLoop)
            return undrawn(loop.problem.empty() ? "is a film loop in too many others" : loop.problem);
        const std::vector<Frame> &frames = loop.score.frames();
        const Placing inside = {loop.area, to};
        const std::vector<Moving> all(frames.front().sprites.size(), Moving{moving.loopFrame, nullptr});
        paintScore(frames[moving.loopFrame % frames.size()], all, found.cast, &inside, depth + 1, out);
        return;
    }
    if (found.member->kind == MemberKind::kField) {
        // Copied, it hides what is behind it with its background.
        if (sprite.ink == kInkCopy)
            fill(to, backgroundOf(sprite), out);
        const std::string problem = _text.draw(field(found), to, out);
        if (!problem.empty())
            undrawn(problem);
        return;
    }
    if (found.member->kind != MemberKind::kBitmap)
        return undrawn("is a " + kindName(found.member->kind) + ", which isn't drawn yet");
    const Picture &picture = _pictures.get(found);
    if (!picture.problem.empty())
        return undrawn(picture.problem);
    if (picture.pixels.w < 1 || picture.pixels.h < 1)
        return;
    Look look;
    look.clears = whatIsCleared(sprite);
    look.background = backgroundOf(sprite);
    if (look.clears == Clears::kOutside)
        look.outside = &picture.outside();
    if (sprite.blends())
        look.solid = 255 - sprite.blend;
    drawStretched(picture.pixels, to, look, out);
}

LoopArea Painter::place(const Sprite &sprite, const Movie::Found &found) {
    // A film and a film loop are placed by their middle, a field by its corner.
    LoopArea at = {sprite.x - sprite.width / 2, sprite.y - sprite.height / 2, sprite.width, sprite.height};
    if (found.member && found.member->kind == MemberKind::kField) {
        at.left = sprite.x;
        at.top = sprite.y;
        at.height = _text.height(field(found), sprite.width);
    } else if (found.member && found.member->kind == MemberKind::kBitmap) {
        const Picture &picture = _pictures.get(found);
        if (picture.pixels.w > 0 && picture.pixels.h > 0) {
            if (!sprite.stretched) {
                at.width = picture.pixels.w;
                at.height = picture.pixels.h;
            }
            at.left = sprite.x - picture.registrationX * at.width / picture.pixels.w;
            at.top = sprite.y - picture.registrationY * at.height / picture.pixels.h;
        }
    }
    return at;
}

LoopArea Painter::ownSize(MemberRef what) {
    const Movie::Found found = _find(what, nullptr);
    if (!found.member)
        return {};
    if (found.member->kind == MemberKind::kFilmLoop)
        return loop(found).area;
    LoopArea size;
    if (found.member->kind == MemberKind::kBitmap) {
        const Surface &pixels = _pictures.get(found).pixels;
        size.width = pixels.w;
        size.height = pixels.h;
    }
    return size;
}

bool Painter::covers(const Sprite &sprite, int x, int y) {
    const Movie::Found found = _find(sprite.what, nullptr);
    if (!found.member)
        return false;
    const LoopArea at = place(sprite, found);
    if (x < at.left || y < at.top || x >= at.left + at.width || y >= at.top + at.height)
        return false;
    if (found.member->kind != MemberKind::kBitmap || sprite.ink != kInkMatte)
        return true;
    const Picture &picture = _pictures.get(found);
    const int column = int(int64_t(x - at.left) * picture.pixels.w / at.width);
    const int row = int(int64_t(y - at.top) * picture.pixels.h / at.height);
    const size_t pixel = size_t(row) * size_t(picture.pixels.w) + size_t(column);
    return pixel < picture.outside().size() && picture.outside()[pixel] == 0;
}

Field &Painter::field(const Movie::Found &field) {
    const auto [entry, isNew] = _fields.try_emplace(field.member);
    // One that can't be read stays empty.
    if (isNew && readField(field.cast->media(*field.member, "STXT"), entry->second))
        entry->second = {};
    // One whose box can't be read is as high as its text.
    if (isNew)
        (void)readFieldHeight(field.member->details, entry->second.height);
    return entry->second;
}

const Painter::Loop &Painter::loop(const Movie::Found &found) {
    const auto [entry, isNew] = _loops.try_emplace(found.member);
    Loop &loop = entry->second;
    if (!isNew)
        return loop;
    Error err = loop.score.read(found.cast->media(*found.member, "SCVW"));
    if (!err)
        err = readLoopArea(found.member->details, loop.area);
    if (err)
        loop.problem = err.message;
    else if (loop.score.frames().empty() || loop.area.width <= 0 || loop.area.height <= 0)
        loop.problem = "is an empty film loop";
    return loop;
}

} // namespace reluva::director
