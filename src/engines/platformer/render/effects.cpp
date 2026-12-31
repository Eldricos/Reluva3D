// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/render/effects.h"

#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/canvas.h"

#include <algorithm>

namespace reluva::platformer {

namespace {

// Each kind of weather: how many pieces to a kWeatherField square, and how they move, in 16ths of a pixel a tick:
// falling and drifting right, each from its least by up to its spread more; and swaying from side to side (or, for
// dust, up and down) by so many pixels over so many ticks.
struct WeatherKind {
    int count;
    int fall;
    int fallSpread;
    int drift;
    int driftSpread;
    int sway;
    int swayTicks;
};

const WeatherKind kKinds[kWeathers] = {
    {0, 0, 0, 0, 0, 0, 1},       // none
    {400, 96, 32, 16, 8, 0, 1},  // rain, fast and slanting
    {240, 8, 10, 0, 0, 6, 160},  // snow, drifting down
    {40, 6, 6, 10, 10, 12, 120}, // leaves, carried along as they fall
    {150, 0, 2, 24, 24, 4, 90},  // dust, blown across
};

int wrapped(int64_t value, int by) {
    return int(((value % by) + by) % by);
}

// From -sway/2 to sway/2 and back over `period` ticks, `phase` along.
int swayAt(uint64_t ticks, int phase, int sway, int period) {
    if (sway == 0)
        return 0;
    const int at = int((ticks + uint64_t(phase)) % uint64_t(period));
    const int up = at < period / 2 ? at : period - at;
    return up * 2 * sway / period - sway / 2;
}

// Where in the view a piece wrapping round kWeatherField can show: from a few pixels before it to a few past.
template<typename Each>
void eachPlace(int at, int view, Each each) {
    constexpr int kMargin = 4;
    for (int v = at - kWeatherField; v < view + kMargin; v += kWeatherField)
        if (v >= -kMargin)
            each(v);
}

// The most whole pixels across from a middle whose square is no more than `most`.
int halfWidth(int64_t most) {
    int low = 0;
    int high = 1 << 16; // past any int's square root
    while (low + 1 < high) {
        const int mid = (low + high) / 2;
        if (int64_t(mid) * mid <= most)
            low = mid;
        else
            high = mid;
    }
    return low;
}

void piece(Surface &s, int x, int y, int w, int h, Color c, int ox, int oy, int scale, int shrink) {
    const auto to = [&](int v) { return scale > 1 ? v * scale : v / shrink; };
    canvas::fill(s, ox + to(x), oy + to(y), std::max(1, to(w)), std::max(1, to(h)), c);
}

} // namespace

int weatherCount(const LevelEffects &effects, Effects shown) {
    if (shown == Effects::kOff)
        return 0;
    const int count = kKinds[std::clamp(int(effects.weather), 0, kWeathers - 1)].count * effects.density / 100;
    return shown == Effects::kReduced ? count / 4 : count;
}

std::vector<WeatherBit> weatherIn(const LevelEffects &effects, uint32_t seed, uint64_t ticks, int viewX, int viewY,
                                  int viewW, int viewH, Effects shown) {
    std::vector<WeatherBit> bits;
    const WeatherKind &kind = kKinds[std::clamp(int(effects.weather), 0, kWeathers - 1)];
    const int count = weatherCount(effects, shown);
    const auto t = int64_t(ticks);
    for (int i = 0; i < count; ++i) {
        // Each piece its own numbers, the same each time for the level, and its place from them at the tick.
        const auto number = [&](int which) { return placeHash(i, which, int(seed)); };
        const int fall = kind.fall + int(number(2) % uint32_t(kind.fallSpread + 1));
        const int drift = kind.drift + int(number(3) % uint32_t(kind.driftSpread + 1));
        const int phase = int(number(4) % uint32_t(kind.swayTicks));
        const int sway = swayAt(ticks, phase, kind.sway, kind.swayTicks);
        const bool dust = effects.weather == Weather::kDust;
        const int x = wrapped(int64_t(number(0) % kWeatherField) + drift * t / 16 + (dust ? 0 : sway), kWeatherField);
        const int y = wrapped(int64_t(number(1) % kWeatherField) + fall * t / 16 + (dust ? sway : 0), kWeatherField);
        const int look = int(number(5) % 4);
        eachPlace(wrapped(x - int64_t(viewX), kWeatherField), viewW, [&](int vx) {
            eachPlace(wrapped(y - int64_t(viewY), kWeatherField), viewH,
                      [&](int vy) { bits.push_back({vx, vy, look}); });
        });
    }
    return bits;
}

void drawWeather(Surface &s, Weather weather, const std::vector<WeatherBit> &bits, int x, int y, int scale,
                 int shrink) {
    // In the game's sixteen colours: rain light cyan, snow white and grey, leaves in autumn's, dust grey and brown.
    const Color white = {255, 255, 255};
    const Color grey = {170, 170, 170};
    const Color brown = {170, 85, 0};
    const Color leaves[] = {brown, {255, 255, 85}, {255, 85, 85}, brown};
    for (const WeatherBit &b : bits) {
        switch (weather) {
        case Weather::kRain:
            // A streak behind the drop, up and to the left of it as it falls slanting right.
            for (int i = 0; i < 4; ++i)
                piece(s, b.x - i / 2, b.y - i, 1, 1, b.look == 3 ? white : Color{85, 255, 255}, x, y, scale, shrink);
            break;
        case Weather::kSnow:
            if (b.look == 0)
                piece(s, b.x, b.y, 2, 2, white, x, y, scale, shrink);
            else
                piece(s, b.x, b.y, 1, 1, b.look == 3 ? grey : white, x, y, scale, shrink);
            break;
        case Weather::kLeaves:
            piece(s, b.x, b.y, 2, 1, leaves[b.look], x, y, scale, shrink);
            piece(s, b.x + (b.look % 2), b.y + 1, 1, 1, leaves[b.look], x, y, scale, shrink);
            break;
        case Weather::kDust:
            piece(s, b.x, b.y, b.look == 0 ? 2 : 1, 1, b.look % 2 ? brown : grey, x, y, scale, shrink);
            break;
        case Weather::kNone:
            break;
        }
    }
}

std::vector<Light> objectLights(const Level &level) {
    std::vector<Light> lights;
    for (const LevelObject &o : level.objects)
        if (o.type == "light" && objectProp(o, "on") != "off")
            lights.push_back({o.x * kTileSize + kTileSize / 2, o.y * kTileSize + kTileSize / 2,
                              std::clamp(objectNumber(o, "radius", 48), 8, kMaxLight)});
    // A platform's lamp is at its middle, two tiles wide and half a tile high.
    for (const LevelObject &o : level.objects)
        if (const int radius = objectNumber(o, "light"); o.type == "platform" && radius > 0)
            lights.push_back({(o.x + 1) * kTileSize, o.y * kTileSize + kTileSize / 4, radius});
    return lights;
}

std::vector<Light> levelLights(const Level &level, const TileSet &tiles, int viewX, int viewY, int viewW, int viewH,
                               const std::vector<Light> *objects) {
    std::vector<Light> lights;
    const auto reaches = [&](const Light &l) {
        return l.x + l.radius > viewX && l.x - l.radius < viewX + viewW && l.y + l.radius > viewY &&
               l.y - l.radius < viewY + viewH;
    };
    const std::vector<Light> atStart = objects ? std::vector<Light>{} : objectLights(level);
    for (const Light &l : objects ? *objects : atStart)
        if (reaches(l) && int(lights.size()) < kMaxLights)
            lights.push_back(l);
    // Only the tiles near enough the view to light it.
    const int x0 = std::max(0, (viewX - kMaxLight) / kTileSize);
    const int y0 = std::max(0, (viewY - kMaxLight) / kTileSize);
    const int x1 = std::min(level.width - 1, (viewX + viewW + kMaxLight) / kTileSize);
    const int y1 = std::min(level.height - 1, (viewY + viewH + kMaxLight) / kTileSize);
    for (int ty = y0; ty <= y1; ++ty)
        for (int tx = x0; tx <= x1; ++tx)
            for (int p = 0; p < kPlanes; ++p) {
                const uint16_t t = level.tile(Plane(p), tx, ty);
                const int radius = t > 0 && t < tiles.count() ? tiles.at(t).light : 0;
                const Light l = {tx * kTileSize + kTileSize / 2, ty * kTileSize + kTileSize / 2, radius};
                if (radius > 0 && reaches(l) && int(lights.size()) < kMaxLights)
                    lights.push_back(l);
            }
    return lights;
}

int lightAt(int dx, int dy, int radius, int dark) {
    const int unlit = 256 - 256 * std::clamp(dark, 0, 100) / 100;
    const int64_t d2 = int64_t(dx) * dx + int64_t(dy) * dy;
    const int64_t r2 = int64_t(radius) * radius;
    if (radius <= 0 || d2 >= r2)
        return unlit;
    const int64_t inner2 = int64_t(radius / 2) * (radius / 2);
    if (d2 <= inner2)
        return 256;
    // Three rings between the whole light and none, the inner brightest: as the genre's few colours would have it.
    const int ring = 1 + int((r2 - d2) * 3 / (r2 - inner2));
    return unlit + (256 - unlit) * ring / 4;
}

void drawDarkness(Surface &s, int dark, const std::vector<Light> &lights, int x, int y, int w, int h) {
    if (dark <= 0 || s.format != PixelFormat::kRGBA32)
        return;
    const int x0 = std::max(x, 0);
    const int y0 = std::max(y, 0);
    const int x1 = std::min(x + w, s.w);
    const int y1 = std::min(y + h, s.h);
    if (x0 >= x1 || y0 >= y1)
        return;
    const int bw = x1 - x0;
    const int unlit = lightAt(0, 0, 0, dark);
    std::vector<int> bright(size_t(bw) * size_t(y1 - y0), unlit);
    for (const Light &l : lights) {
        if (l.radius <= 0)
            continue;
        // lightAt's rings as the squared distances they end at, so that each row is a few runs of one brightness, not
        // a division a pixel: ring k is reached where (r2 - d2) * 3 >= (k - 1) * (r2 - inner2).
        const int64_t r2 = int64_t(l.radius) * l.radius;
        const int64_t inner2 = int64_t(l.radius / 2) * (l.radius / 2);
        const int64_t span = r2 - inner2;
        const int64_t ends[4] = {r2 - 1, r2 - (span + 2) / 3, r2 - (2 * span + 2) / 3, inner2};
        const int lit[4] = {unlit + (256 - unlit) / 4, unlit + (256 - unlit) * 2 / 4, unlit + (256 - unlit) * 3 / 4,
                            256};
        for (int py = std::max(y0, l.y - l.radius); py < std::min(y1, l.y + l.radius + 1); ++py) {
            const int64_t dy2 = int64_t(py - l.y) * (py - l.y);
            int *row = &bright[size_t(py - y0) * size_t(bw)];
            // Each ring's run, at both sides of the brighter ones inside it, and the whole light in the middle.
            const auto raise = [&](int from, int to, int b) {
                from = std::max(x0, from);
                to = std::min(x1, to);
                if (from >= to)
                    return;
                for (int *at = row + (from - x0), *end = row + (to - x0); at < end; ++at)
                    *at = std::max(*at, b);
            };
            int outer = -1;
            for (int k = 0; k < 4; ++k) {
                const int half = ends[k] >= dy2 ? halfWidth(ends[k] - dy2) : -1;
                if (k > 0 && outer > half) {
                    raise(l.x - outer, l.x - half, lit[k - 1]);
                    raise(l.x + half + 1, l.x + outer + 1, lit[k - 1]);
                }
                if (k == 3 && half >= 0)
                    raise(l.x - half, l.x + half + 1, lit[3]);
                outer = half;
            }
        }
    }
    for (int py = y0; py < y1; ++py) {
        uint8_t *p = s.row(py) + size_t(x0) * 4;
        const int *b = &bright[size_t(py - y0) * size_t(bw)];
        for (int px = 0; px < bw; ++px, p += 4) {
            p[0] = uint8_t(p[0] * b[px] >> 8);
            p[1] = uint8_t(p[1] * b[px] >> 8);
            p[2] = uint8_t(p[2] * b[px] >> 8);
        }
    }
}

int shownDark(const LevelEffects &effects, Effects shown) {
    return shown == Effects::kOff ? 0 : shown == Effects::kReduced ? effects.dark / 2 : effects.dark;
}

} // namespace reluva::platformer
