// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tpw/ui/prize_show.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace reluva::tpw {

namespace {

constexpr float kTwoPi = 6.2831853f;

// The rosette, on the 640 × 480 screen, as the recording's frames place it
// (ch012 14:01 to 14:05, at 8 a second): held in the advisor's hand, thrown
// up to the left with a turn as it grows, hung there swaying, then off the
// top, shrinking. The hold's length is his (inferred), the rest measured.
constexpr uint32_t kHeldMillis = 1200;
constexpr uint32_t kThrownMillis = 1600;
constexpr uint32_t kHungMillis = 4000;
constexpr float kHandX = 525;
constexpr float kHandY = 395;
constexpr float kHandHeight = 24;
constexpr float kHungX = 205;
constexpr float kHungY = 190;
constexpr float kHungHeight = 155;
constexpr float kGoneX = 360;
constexpr float kGoneY = -40;
constexpr float kGoneHeight = 30;

// The ticket (ch012 6:19 to 6:23): up from the bottom right, growing and
// turning to face us; waving in the middle, tilted up to the right; then
// shrinking away up and left as it breaks into sparkles that fall.
constexpr uint32_t kRiseMillis = 750;
constexpr uint32_t kWaveMillis = 2900;
constexpr uint32_t kGoneMillis = 3750;
constexpr float kRiseX = 510;
constexpr float kRiseY = 374;
constexpr float kRiseHeight = 40;
constexpr float kWaveX = 370;
constexpr float kWaveY = 245;
constexpr float kWaveHeight = 190;
constexpr float kTilt = -0.3f;
constexpr float kLastX = 300;
constexpr float kLastY = 200;
constexpr int kSparkles = 70;
constexpr uint32_t kSparkleMillis = 900;

float mix(float a, float b, float t) {
    return a + (b - a) * t;
}

// Fast at first, slowing to its end.
float easeOut(float t) {
    return 1 - (1 - t) * (1 - t);
}

std::string ribbon(size_t award) {
    return "Award_ribbon0" + std::to_string(award + 1);
}

// A number from 0 to 1 for a sparkle, the same each frame.
float jitter(int i, int salt) {
    uint32_t h = uint32_t(i) * 2654435761u + uint32_t(salt) * 40503u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return float(h & 0xffff) / 65535.0f;
}

// A four-pointed star, yellow going white at its heart, added to what's there.
void sparkle(Surface &screen, int cx, int cy, int arm, float bright) {
    for (int d = -arm; d <= arm; ++d) {
        const float fall = bright * (1 - float(std::abs(d)) / float(arm + 1));
        const int add[3] = {int(255 * fall), int(220 * fall), int(90 * fall)};
        for (const auto &[x, y] : {std::pair{cx + d, cy}, std::pair{cx, cy + d}}) {
            if (x < 0 || y < 0 || x >= screen.w || y >= screen.h)
                continue;
            uint8_t *p = screen.row(y) + x * 4;
            for (int i = 0; i < 3; ++i)
                p[i] = uint8_t(std::min(255, p[i] + add[i]));
        }
    }
}

} // namespace

void PrizeShow::award(size_t award) {
    _queue.push_back({false, award});
}

void PrizeShow::ticket() {
    _queue.push_back({true, 0});
}

void PrizeShow::advance(uint32_t ms, Advisor &advisor) {
    while (!_queue.empty()) {
        if (!_begun) {
            _begun = true;
            _elapsed = 0;
            if (!_queue.front().ticket)
                advisor.present(ribbon(_queue.front().award), kHeldMillis);
        }
        const uint32_t length = _queue.front().ticket ? kTicketMillis : kAwardMillis;
        if (_elapsed + ms < length) {
            _elapsed += ms;
            return;
        }
        ms -= length - _elapsed;
        _queue.pop_front();
        _begun = false;
    }
}

void PrizeShow::draw(Surface &screen, const Advisor &advisor) const {
    if (_queue.empty() || !_begun)
        return;
    const Prize &prize = _queue.front();
    const float t = float(_elapsed);
    if (!prize.ticket) {
        if (_elapsed < kHeldMillis)
            return;
        const std::string prop = ribbon(prize.award);
        if (_elapsed < kThrownMillis) {
            const float f = easeOut((t - kHeldMillis) / float(kThrownMillis - kHeldMillis));
            advisor.drawProp(screen, prop, int(mix(kHandX, kHungX, f)), int(mix(kHandY, kHungY, f)),
                             int(mix(kHandHeight, kHungHeight, f)), kTwoPi * (1 - f));
        } else if (_elapsed < kHungMillis) {
            advisor.drawProp(screen, prop, int(kHungX), int(kHungY), int(kHungHeight), 0,
                             0.06f * std::sin(kTwoPi * (t - kThrownMillis) / 1000));
        } else {
            const float f = std::min(1.0f, (t - kHungMillis) / float(kAwardMillis - kHungMillis));
            advisor.drawProp(screen, prop, int(mix(kHungX, kGoneX, f)), int(mix(kHungY, kGoneY, f)),
                             int(mix(kHungHeight, kGoneHeight, f)));
        }
        return;
    }
    if (_elapsed < kRiseMillis) {
        const float f = easeOut(t / kRiseMillis);
        advisor.drawProp(screen, "Ticket", int(mix(kRiseX, kWaveX, f)), int(mix(kRiseY, kWaveY, f)),
                         int(mix(kRiseHeight, kWaveHeight, f)), 1.2f * (1 - f), kTilt);
    } else if (_elapsed < kWaveMillis) {
        const float w = t - kRiseMillis;
        advisor.drawProp(screen, "Ticket", int(kWaveX + 20 * std::sin(kTwoPi * w / 1800)),
                         int(kWaveY + 8 * std::sin(kTwoPi * w / 1100)), int(kWaveHeight),
                         0.25f * std::sin(kTwoPi * w / 1700), kTilt + 0.12f * std::sin(kTwoPi * w / 1300));
    } else if (_elapsed < kGoneMillis) {
        const float f = (t - kWaveMillis) / float(kGoneMillis - kWaveMillis);
        advisor.drawProp(screen, "Ticket", int(mix(kWaveX, kLastX, f)), int(mix(kWaveY, kLastY, f)),
                         int(kWaveHeight * (1 - f)), 0, kTilt);
    }
    // The sparkles, each let go from the ticket as it goes, falling as they fade.
    for (int i = 0; i < kSparkles; ++i) {
        const float born = kWaveMillis + jitter(i, 1) * float(kGoneMillis - kWaveMillis);
        const float age = (t - born) / kSparkleMillis;
        if (age < 0 || age >= 1)
            continue;
        const float from = (born - kWaveMillis) / float(kGoneMillis - kWaveMillis);
        const float spread = kWaveHeight * (1 - from) * 0.8f;
        const float x0 = mix(kWaveX, kLastX, from) + (jitter(i, 2) - 0.5f) * 2 * spread;
        const float y0 = mix(kWaveY, kLastY, from) + (jitter(i, 3) - 0.5f) * spread;
        const float x = x0 + (jitter(i, 4) - 0.5f) * 60 * age;
        const float y = y0 + 120 * age * age + 20 * age;
        sparkle(screen, int(x), int(y), 2 + int(jitter(i, 5) * 4), 1 - age);
    }
}

} // namespace reluva::tpw
