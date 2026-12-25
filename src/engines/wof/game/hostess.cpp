// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/hostess.h"

#include <algorithm>
#include <cstddef>

namespace reluva::wof {

namespace {

constexpr int kStep = 4;
constexpr int kTop = 34;      // the data's 0x154
constexpr int kArmsDown = 21; // from her top to her arms' (0x0d00)

void copyPart(Surface &to, const Surface &from, const Rect &part) {
    for (int y = part.top; y < part.bottom; ++y)
        std::copy_n(from.row(y) + part.left, part.width(), to.row(y) + part.left);
}

} // namespace

void Hostess::enter(Surface &screen) {
    draw::create(_behind, screen.w, kRows);
    copyPart(_behind, screen, Rect(0, 0, screen.w, kRows));
    _drawn = {};
    stand(screen);
}

void Hostess::stand(Surface &screen) {
    // The wider picture starts 6 steps further left at the right (0x13ac).
    if (_place == kLeft)
        draw(screen, kStandAtLeft, _place);
    else
        draw(screen, kStandAtRight, _place - 6);
}

void Hostess::keepBehind(const Surface &screen, const Rect &part) {
    Rect inside = part;
    inside.clip(Rect(0, 0, _behind.w, _behind.h));
    copyPart(_behind, screen, inside);
}

void Hostess::goAway(Surface &screen) const {
    copyPart(screen, _behind, Rect(0, 0, _behind.w, _behind.h));
}

void Hostess::draw(Surface &screen, HostessPose pose, int place) {
    const HostessPicture &picture = _pictures[size_t(pose)];
    Rect now(place * kStep, kTop, place * kStep + picture.picture.w, kTop + picture.picture.h);
    now.clip(Rect(0, 0, _behind.w, _behind.h));
    // What's behind her comes back in one rectangle around where she was and where she is.
    Rect both = now;
    if (!_drawn.isEmpty())
        both = Rect(std::min(now.left, _drawn.left), std::min(now.top, _drawn.top), std::max(now.right, _drawn.right),
                    std::max(now.bottom, _drawn.bottom));
    copyPart(screen, _behind, both);
    _drawn = now;
    drawHostess(screen, place * kStep, kTop, picture);
}

void Hostess::drawArms(Surface &screen, HostessPose pose) {
    // Without a mask, as the game does: around her arms it's black anyway.
    draw::blit(screen, _pictures[size_t(pose)].picture, _place * kStep, kTop + kArmsDown);
}

} // namespace reluva::wof
