// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/app/face.h"

#include "engines/strata/app/canvas.h"
#include "engines/strata/game/world.h"

#include <algorithm>

namespace reluva::strata {

namespace {

// How far off ahead a hit has to come from for the face to look that way, in radians: about 30 degrees.
constexpr float kSideways = 0.5f;
// How long it looks at what hit it, and how often it glances about, in ticks.
constexpr uint32_t kLookAtHitTics = kTicRate;
constexpr uint32_t kGlanceTics = 90;

constexpr int kWide = 12;
constexpr int kHigh = 14;

const Rgba kHelmet{48, 92, 96, 255};
const Rgba kHelmetLight{86, 150, 148, 255};
const Rgba kSkin{214, 170, 130, 255};
const Rgba kShade{168, 124, 94, 255};
const Rgba kDeadSkin{140, 144, 136, 255};
const Rgba kDeadShade{104, 108, 102, 255};
const Rgba kDark{36, 30, 30, 255};
const Rgba kWhite{238, 236, 226, 255};
const Rgba kShine{255, 222, 96, 255};
const Rgba kMouth{96, 40, 40, 255};
const Rgba kTeeth{240, 234, 220, 255};
const Rgba kBruise{142, 70, 96, 255};
const Rgba kBlood{176, 24, 24, 255};

} // namespace

Face faceFor(int health, uint32_t time, uint32_t hurtAt, float toward, int bonusFlash, bool invulnerable) {
    Face f;
    f.hurt = health >= 80 ? 0 : health >= 60 ? 1 : health >= 40 ? 2 : health >= 20 ? 3 : 4;
    f.glow = invulnerable;
    if (health <= 0) {
        f.dead = true;
        f.hurt = 4;
        f.glow = false;
        return f;
    }
    if (hurtAt != 0 && time >= hurtAt && time - hurtAt < kLookAtHitTics) {
        f.look = toward > kSideways ? FaceLook::kLeft : toward < -kSideways ? FaceLook::kRight : FaceLook::kAhead;
        f.mouth = f.look == FaceLook::kAhead ? FaceMouth::kOuch : FaceMouth::kGrim;
        return f;
    }
    if (bonusFlash > 0) {
        f.mouth = FaceMouth::kGrin;
        return f;
    }
    // Mostly ahead, now and then to one side or the other.
    const uint32_t glance = (time / kGlanceTics) % 6;
    f.look = glance == 4 ? FaceLook::kLeft : glance == 5 ? FaceLook::kRight : FaceLook::kAhead;
    f.mouth = f.hurt >= 3 ? FaceMouth::kGrim : FaceMouth::kCalm;
    return f;
}

void drawFace(Canvas &c, int x, int y, int height, const Face &face) {
    const int s = height / kHigh;
    if (s < 1)
        return;
    const int left = x + (height * kWide / kHigh - s * kWide) / 2;
    const auto block = [&](int col, int row, int w, int h, Rgba colour) {
        c.fill(left + col * s, y + row * s, w * s, h * s, colour);
    };
    const Rgba skin = face.dead ? kDeadSkin : kSkin;
    const Rgba shade = face.dead ? kDeadShade : kShade;

    // The helmet, its rim, and the face under it.
    block(2, 0, 8, 1, kHelmet);
    block(1, 1, 10, 3, kHelmet);
    block(3, 1, 3, 1, kHelmetLight);
    block(0, 4, 12, 1, kHelmetLight);
    block(2, 5, 8, 8, skin);
    block(3, 13, 6, 1, shade);
    block(1, 6, 1, 4, shade);
    block(10, 6, 1, 4, shade);
    block(5, 9, 2, 1, shade);

    // The brows: lower at the middle when it hurts.
    const bool frown = face.mouth == FaceMouth::kGrim || face.mouth == FaceMouth::kOuch || face.hurt >= 3;
    block(3, 5, 2, 1, kDark);
    block(7, 5, 2, 1, kDark);
    if (frown) {
        block(4, 6, 1, 1, kDark);
        block(7, 6, 1, 1, kDark);
    }

    // The eyes.
    if (face.dead) {
        for (const int col : {3, 7}) {
            const float ex = float(left + col * s);
            const float ey = float(y + 7 * s);
            for (int t = 0; t < std::max(1, s / 2); ++t) {
                c.line(ex + float(t), ey, ex + float(2 * s + t), ey + float(s), kDark);
                c.line(ex + float(t), ey + float(s), ex + float(2 * s + t), ey, kDark);
            }
        }
    } else {
        const Rgba white = face.glow ? kShine : kWhite;
        block(3, 7, 2, 1, face.hurt >= 4 ? kBruise : white);
        block(7, 7, 2, 1, white);
        if (!face.glow) {
            // A pupil a block wide, half a block in from either side when ahead.
            const int shift = face.look == FaceLook::kLeft ? 0 : face.look == FaceLook::kRight ? s : s / 2;
            for (const int col : {3, 7})
                if (!(col == 3 && face.hurt >= 4))
                    c.fill(left + col * s + shift, y + 7 * s, s, s, kDark);
        }
    }

    // The mouth.
    switch (face.dead ? FaceMouth::kOuch : face.mouth) {
    case FaceMouth::kCalm:
        block(4, 11, 4, 1, kMouth);
        break;
    case FaceMouth::kGrim:
        block(4, 11, 4, 1, kMouth);
        block(3, 12, 1, 1, kMouth);
        block(8, 12, 1, 1, kMouth);
        break;
    case FaceMouth::kOuch:
        block(5, 10, 2, 3, kMouth);
        break;
    case FaceMouth::kGrin:
        block(3, 10, 1, 1, kMouth);
        block(8, 10, 1, 1, kMouth);
        block(3, 11, 6, 1, kTeeth);
        block(4, 12, 4, 1, kMouth);
        break;
    }

    // What it's been through: a bruise, a cut, blood from the nose, a swollen eye.
    if (face.hurt >= 1)
        block(8, 9, 1, 1, kBruise);
    if (face.hurt >= 2)
        block(2, 6, 1, 2, kBlood);
    if (face.hurt >= 3) {
        block(6, 10, 1, 1, kBlood);
        block(9, 11, 1, 1, kBruise);
    }
    if (face.hurt >= 4) {
        block(3, 8, 2, 1, kBruise);
        block(7, 12, 1, 1, kBlood);
    }
}

} // namespace reluva::strata
