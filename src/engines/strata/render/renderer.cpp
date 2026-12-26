// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/render/renderer.h"

#include "common/maths.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace reluva::strata {

namespace {

constexpr float kFar = 1e30f;
constexpr float kNearest = 0.25f; // map units: nearer walls are drawn as if this near
constexpr int kMaxPortals = 256;  // sectors one column's ray may cross
// Map units: a view nearer a wall of its sector than this has its rays start this far inside it.
constexpr float kOnWall = 1e-3f;

// The first row whose centre is at or below `y`.
int rowAt(float y) {
    if (y < -1e6f)
        return -1000000;
    if (y > 1e6f)
        return 1000000;
    return int(std::ceil(y - 0.5f));
}

uint32_t pickValue(Pick::Kind kind, int index, bool back) {
    return uint32_t(kind) << 28 | uint32_t(index) << 1 | (back ? 1u : 0u);
}

} // namespace

int Renderer::lightLevel(int light, float depth) const {
    float f = float(light) / 255;
    if (fade > 0)
        f *= 1.25f * fade / (fade + std::max(depth, 0.0f));
    return std::clamp(int(f * (kLightLevels - 1) + 0.5f), 0, kLightLevels - 1);
}

void Renderer::render(const Level &level, const Camera &camera, std::span<const SpriteInstance> sprites, uint32_t tick,
                      Frame &out, std::vector<int> *seen, std::span<const PlaneHeights> planes) {
    _level = &level;
    if (planes.size() == level.sectors.size()) {
        _planes.assign(planes.begin(), planes.end());
    } else {
        _planes.resize(level.sectors.size());
        for (size_t s = 0; s < level.sectors.size(); ++s)
            _planes[s] = {level.sectors[s].floorZ, level.sectors[s].ceilZ};
    }
    _out = &out;
    _cam = camera;
    _tick = tick;
    _seen = seen;
    const int w = out.w;
    const int h = out.h;
    _columns.assign(size_t(w) * size_t(h), rampIndex(kGray, 1));
    _depth.assign(size_t(w) * size_t(h), kFar);
    if (picking) {
        _pick.assign(size_t(w) * size_t(h), 0);
        _spriteDepth.assign(size_t(w) * size_t(h), kFar);
    }
    _forward = direction(camera.angle);
    _right = {_forward.y, -_forward.x};
    _focal = float(w) / 2 / float(maths::tan(radians(std::clamp(fov, 30.0f, 150.0f)) / 2));
    _horizon = float(h) / 2 + camera.pitch * float(h);
    _skyTex = _textures.find(level.info.sky);
    if (_skyTex == kNone || _textures[_skyTex].missing)
        _skyTex = _textures.find("SKY1");
    _skyColumn.resize(size_t(w));
    if (_skyTex != kNone) {
        const Texture &sky = _textures[_skyTex];
        const int sw = sky.width;
        for (int x = 0; x < w; ++x) {
            const float a = camera.angle - float(maths::atan((float(x) + 0.5f - float(w) / 2) / _focal));
            _skyColumn[size_t(x)] = int(std::floor(-a / (2 * kPi) * float(sw))) & (sw - 1);
        }
        // Above its top the sky is one colour, its top row's commonest: that row repeated would streak.
        std::array<int, 256> count{};
        const uint8_t *px = sky.pixels(_tick);
        for (int x = 0; x < sw; ++x)
            ++count[px[size_t(x) * size_t(sky.height)]];
        _skyTop = uint8_t(std::max_element(count.begin(), count.end()) - count.begin());
    }
    _seenWalls.assign(level.walls.size(), 0);
    _cam.sector = level.sectorAt(camera.pos, camera.sector);
    // From a wall itself, a ray leaving the sector by it, or by one of its corners, finds no wall past where it
    // starts, and the column is left undrawn.
    if (_cam.sector != kNone) {
        Vec2 in;
        for (int wi : level.sectors[size_t(_cam.sector)].walls) {
            const Wall &wall = level.walls[size_t(wi)];
            const Vec2 a = level.start(wall);
            const Vec2 b = level.end(wall);
            if (wall.front == wall.back || distanceToSegment(camera.pos, a, b) >= kOnWall)
                continue;
            // The front is on the left, going from a to b.
            const Vec2 left = normalized({a.y - b.y, b.x - a.x});
            in += wall.front == _cam.sector ? left : left * -1.0f;
        }
        const Vec2 moved = camera.pos + normalized(in) * kOnWall;
        if (length(in) > 0 && level.sectorAt(moved, _cam.sector) == _cam.sector)
            _cam.pos = moved;
    }
    if (_cam.sector != kNone)
        for (int x = 0; x < w; ++x)
            column(level, x);

    std::vector<size_t> order(sprites.size());
    std::iota(order.begin(), order.end(), size_t(0));
    std::vector<float> depths(sprites.size());
    for (size_t i = 0; i < sprites.size(); ++i)
        depths[i] = dot(sprites[i].pos - camera.pos, _forward);
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return depths[a] > depths[b]; });
    if (_cam.sector != kNone)
        for (size_t i : order)
            drawSprite(sprites[i]);

    // Into the picture, row by row, in blocks small enough that a block's rows and columns stay in the cache.
    constexpr int kBlock = 32;
    for (int x0 = 0; x0 < w; x0 += kBlock)
        for (int y0 = 0; y0 < h; y0 += kBlock)
            for (int y = y0; y < std::min(h, y0 + kBlock); ++y) {
                uint8_t *row = out.row(y);
                for (int x = x0; x < std::min(w, x0 + kBlock); ++x)
                    row[x] = _columns[cell(x, y)];
            }

    if (seen)
        for (size_t i = 0; i < _seenWalls.size(); ++i)
            if (_seenWalls[i])
                seen->push_back(int(i));
}

void Renderer::column(const Level &level, int x) {
    const int h = _out->h;
    const Vec2 dir = _forward + _right * ((float(x) + 0.5f - float(_out->w) / 2) / _focal);
    int s = _cam.sector;
    float entry = 0;
    int from = kNone;
    int top = 0;
    int bottom = h;
    _masked.clear();
    for (int portals = 0; portals < kMaxPortals; ++portals) {
        const Sector &sec = level.sectors[size_t(s)];
        const PlaneHeights &here = _planes[size_t(s)];
        int best = kNone;
        float bestT = kFar;
        float bestU = 0;
        for (int wi : sec.walls) {
            if (wi == from)
                continue;
            const Wall &w = level.walls[size_t(wi)];
            if (w.front == w.back)
                continue;
            float t;
            float u;
            // Past the way in, so as not to meet its neighbours again where it came in.
            if (raySegment(_cam.pos, dir, level.start(w), level.end(w), t, u) && t > entry + 1e-4f && t < bestT) {
                best = wi;
                bestT = t;
                bestU = u;
            }
        }
        // But a ray in by a corner may leave at once, by a wall from that corner, which it meets too nearly
        // along for where to be worked out: the one through the way in.
        if (best == kNone && from != kNone) {
            const Vec2 in = _cam.pos + dir * entry;
            float nearest = kOnWall;
            for (int wi : sec.walls) {
                const Wall &w = level.walls[size_t(wi)];
                const Vec2 a = level.start(w);
                const Vec2 b = level.end(w);
                if (wi == from || w.front == w.back || distanceToSegment(in, a, b) >= nearest)
                    continue;
                nearest = distanceToSegment(in, a, b);
                best = wi;
                bestT = entry;
                bestU = std::clamp(dot(in - a, b - a) / dot(b - a, b - a), 0.0f, 1.0f);
            }
        }
        if (best == kNone)
            break;

        // A wall within the sector, with it on both sides: only a grate or a window shows.
        for (int wi : sec.walls) {
            const Wall &w = level.walls[size_t(wi)];
            float t;
            float u;
            if (w.front != w.back || w.frontSide.middle == kNone ||
                !raySegment(_cam.pos, dir, level.start(w), level.end(w), t, u) || t <= entry || t >= bestT)
                continue;
            const Texture &tex = _textures[w.frontSide.middle];
            const float len = length(level.end(w) - level.start(w));
            const int texU = int(std::floor(u * len + w.frontSide.offsetX));
            const float topZ = std::min(here.ceilZ, here.floorZ + float(tex.height)) - w.frontSide.offsetY;
            _masked.push_back({x, std::max(t, kNearest), w.frontSide.middle, texU, topZ, 0, 0, top, bottom,
                               lightLevel(sec.light, t), pickValue(Pick::kMiddle, wi, false)});
        }

        const float t = std::max(bestT, kNearest);
        const Wall &w = level.walls[size_t(best)];
        const int other = w.other(s);
        _seenWalls[size_t(best)] = 1;
        _dir = dir;

        const bool sky = sec.ceilTex == _textures.sky();
        const int ceilEnd = std::clamp(rowAt(project(here.ceilZ, t)), top, bottom);
        if (ceilEnd > top) {
            if (sky)
                drawSky(x, top, ceilEnd, pickValue(Pick::kCeiling, s, false));
            else
                drawPlane(x, top, ceilEnd, here.ceilZ, sec.ceilTex, sec.light, pickValue(Pick::kCeiling, s, false));
        }
        const int floorStart = std::clamp(rowAt(project(here.floorZ, t)), top, bottom);
        if (floorStart < bottom)
            drawPlane(x, floorStart, bottom, here.floorZ, sec.floorTex, sec.light, pickValue(Pick::kFloor, s, false));
        top = std::max(top, ceilEnd);
        bottom = std::min(bottom, floorStart);

        const bool back = s == w.back && w.back != w.front;
        const Side &side = back ? w.backSide : w.frontSide;
        const Vec2 a = level.start(w);
        const Vec2 b = level.end(w);
        const float len = length(b - a);
        const int texU = int(std::floor((back ? 1 - bestU : bestU) * len + side.offsetX));
        int lightAt = lightLevel(sec.light, t);
        if (fakeContrast)
            lightAt += std::fabs(b.x - a.x) > std::fabs(b.y - a.y) ? 1 : -1;
        lightAt = std::clamp(lightAt, 0, kLightLevels - 1);

        if (other == kNone) {
            if (top < bottom && side.middle != kNone) {
                const Texture &tex = _textures[side.middle];
                const float topZ = (w.flags & wallflag::kLowerUnpegged) ? here.floorZ + float(tex.height) : here.ceilZ;
                drawWall(x, top, bottom, tex, texU, topZ - side.offsetY, t, lightAt,
                         pickValue(Pick::kMiddle, best, back));
            } else if (top < bottom && picking) {
                for (int y = top; y < bottom; ++y)
                    _pick[cell(x, y)] = pickValue(Pick::kMiddle, best, back);
            }
            break;
        }

        const Sector &o = level.sectors[size_t(other)];
        const PlaneHeights &there = _planes[size_t(other)];
        const bool otherSky = o.ceilTex == _textures.sky();
        if (there.ceilZ < here.ceilZ) {
            const int upEnd = std::clamp(rowAt(project(there.ceilZ, t)), top, bottom);
            if (upEnd > top) {
                if (sky && otherSky) {
                    drawSky(x, top, upEnd, pickValue(Pick::kCeiling, s, false));
                } else if (side.upper != kNone) {
                    const Texture &tex = _textures[side.upper];
                    const float topZ =
                        (w.flags & wallflag::kUpperUnpegged) ? here.ceilZ : there.ceilZ + float(tex.height);
                    drawWall(x, top, upEnd, tex, texU, topZ - side.offsetY, t, lightAt,
                             pickValue(Pick::kUpper, best, back));
                } else if (picking) {
                    for (int y = top; y < upEnd; ++y)
                        _pick[cell(x, y)] = pickValue(Pick::kUpper, best, back);
                }
            }
            top = std::max(top, upEnd);
        }
        if (there.floorZ > here.floorZ) {
            const int lowStart = std::clamp(rowAt(project(there.floorZ, t)), top, bottom);
            if (lowStart < bottom) {
                if (side.lower != kNone) {
                    const Texture &tex = _textures[side.lower];
                    const float topZ = (w.flags & wallflag::kLowerUnpegged) ? here.ceilZ : there.floorZ;
                    drawWall(x, lowStart, bottom, tex, texU, topZ - side.offsetY, t, lightAt,
                             pickValue(Pick::kLower, best, back));
                } else if (picking) {
                    for (int y = lowStart; y < bottom; ++y)
                        _pick[cell(x, y)] = pickValue(Pick::kLower, best, back);
                }
            }
            bottom = std::min(bottom, lowStart);
        }
        if (side.middle != kNone && top < bottom) {
            const Texture &tex = _textures[side.middle];
            const float openTop = std::min(here.ceilZ, there.ceilZ);
            const float openBottom = std::max(here.floorZ, there.floorZ);
            const float topZ =
                ((w.flags & wallflag::kLowerUnpegged) ? openBottom + float(tex.height) : openTop) - side.offsetY;
            _masked.push_back({x, t, side.middle, texU, topZ, openTop, openBottom, top, bottom, lightAt,
                               pickValue(Pick::kMiddle, best, back)});
        }
        if (top >= bottom)
            break;
        from = best;
        entry = bestT;
        s = other;
    }
    for (auto it = _masked.rbegin(); it != _masked.rend(); ++it)
        drawMasked(*it);
}

void Renderer::drawWall(int x, int y0, int y1, const Texture &tex, int u, float topZ, float depth, int level,
                        uint32_t pickId) {
    const uint8_t *column = tex.pixels(_tick) + size_t((u & (tex.width - 1)) * tex.height);
    const uint8_t *shade = _palette.shade(level);
    const int mask = tex.height - 1;
    // The texture's row at each pixel's centre, in 1/65536ths of a texel.
    const float step = depth / _focal;
    const float v0 = topZ - (_cam.z - (float(y0) + 0.5f - _horizon) * step);
    int64_t v = int64_t(std::floor(double(v0) * 65536));
    const int64_t dv = int64_t(double(step) * 65536);
    uint8_t *px = _columns.data() + cell(x, y0);
    float *zb = _depth.data() + cell(x, y0);
    for (int y = y0; y < y1; ++y) {
        *px++ = shade[column[int(v >> 16) & mask]];
        *zb++ = depth;
        if (picking)
            _pick[cell(x, y)] = pickId;
        v += dv;
    }
}

void Renderer::drawPlane(int x, int y0, int y1, float planeZ, int texIndex, int light, uint32_t pickId) {
    if (texIndex == kNone)
        return;
    const Texture &tex = _textures[texIndex];
    const uint8_t *pixels = tex.pixels(_tick);
    const int wmask = tex.width - 1;
    const int hmask = tex.height - 1;
    const float height = _cam.z - planeZ;
    // The rows drawn and their distances. Those with the plane ahead are all on one side of the horizon, so their
    // distances only fall, or only rise, down the span.
    _planeRows.clear();
    _planeDepths.clear();
    for (int y = y0; y < y1; ++y) {
        const float dy = float(y) + 0.5f - _horizon;
        if (dy == 0)
            continue;
        const float d = height * _focal / dy;
        if (d <= 0)
            continue;
        _planeRows.push_back(y);
        _planeDepths.push_back(d);
    }
    const size_t n = _planeRows.size();
    if (n == 0)
        return;
    // So do their light levels, lightLevel() being monotonic: between two rows of one level, every row has it,
    // which leaves a few calls a span, not one a pixel, for the same levels.
    _planeLevels.resize(n);
    _planeLevels[0] = lightLevel(light, _planeDepths[0]);
    _planeLevels[n - 1] = lightLevel(light, _planeDepths[n - 1]);
    fillLevels(light, 0, n - 1);
    for (size_t i = 0; i < n; ++i) {
        const float d = _planeDepths[i];
        const Vec2 p = _cam.pos + _dir * d;
        const int u = int(std::floor(p.x)) & wmask;
        const int v = int(std::floor(-p.y)) & hmask;
        const int y = _planeRows[i];
        _columns[cell(x, y)] = _palette.shade(_planeLevels[i])[pixels[size_t(u * tex.height + v)]];
        _depth[cell(x, y)] = d;
        if (picking)
            _pick[cell(x, y)] = pickId;
    }
}

void Renderer::fillLevels(int light, size_t a, size_t b) {
    while (b - a > 1) {
        if (_planeLevels[a] == _planeLevels[b]) {
            std::fill(_planeLevels.begin() + std::ptrdiff_t(a) + 1, _planeLevels.begin() + std::ptrdiff_t(b),
                      _planeLevels[a]);
            return;
        }
        const size_t m = a + (b - a) / 2;
        _planeLevels[m] = lightLevel(light, _planeDepths[m]);
        fillLevels(light, a, m);
        a = m;
    }
}

void Renderer::drawSky(int x, int y0, int y1, uint32_t pickId) {
    if (_skyTex == kNone) {
        for (int y = y0; y < y1; ++y) {
            _columns[cell(x, y)] = rampIndex(kBlue, 8);
            if (picking)
                _pick[cell(x, y)] = pickId;
        }
        return;
    }
    const Texture &tex = _textures[_skyTex];
    const uint8_t *column = tex.pixels(_tick) + size_t(_skyColumn[size_t(x)] * tex.height);
    // The texture's lowest rows at the horizon, its top the same angle above
    // it at any field of view or shape of picture: at Full detail and 90
    // degrees, a little over two thirds of the picture up.
    constexpr float kSkyRise = 0.7744f; // its height in pixels, per pixel of focal length
    const float scale = float(tex.height) / (_focal * kSkyRise);
    const float atHorizon = float(tex.height) - 8;
    for (int y = y0; y < y1; ++y) {
        const float v = atHorizon + (float(y) + 0.5f - _horizon) * scale;
        _columns[cell(x, y)] = v < 0 ? _skyTop : column[std::min(int(v), tex.height - 1)];
        if (picking)
            _pick[cell(x, y)] = pickId;
    }
}

void Renderer::drawMasked(const Masked &m) {
    const Texture &tex = _textures[m.tex];
    const uint8_t *column = tex.pixels(_tick) + size_t((m.texColumn & (tex.width - 1)) * tex.height);
    const uint8_t *shade = _palette.shade(m.light);
    const float step = m.depth / _focal;
    for (int y = m.top; y < m.bottom; ++y) {
        const float z = _cam.z - (float(y) + 0.5f - _horizon) * step;
        const int v = int(std::floor(m.topZ - z));
        if (v < 0 || v >= tex.height)
            continue;
        const uint8_t c = column[v];
        const size_t slot = cell(m.x, y);
        if (c == kTransparent || m.depth >= _depth[slot])
            continue;
        _columns[slot] = shade[c];
        _depth[slot] = m.depth;
        if (picking)
            _pick[slot] = m.pickId;
    }
}

void Renderer::drawSprite(const SpriteInstance &s) {
    if (!s.frame || s.frame->w == 0 || s.frame->h == 0)
        return;
    const SpriteFrame &f = *s.frame;
    const Vec2 rel = s.pos - _cam.pos;
    const float depth = dot(rel, _forward);
    if (depth < 2)
        return;
    const int w = _out->w;
    const int h = _out->h;
    const float lateral = dot(rel, _right);
    const float perTexel = _focal / depth * s.scale;
    const float cx = float(w) / 2 + lateral * _focal / depth;
    const float x0 = cx - float(f.originX) * perTexel;
    const float x1 = x0 + float(f.w) * perTexel;
    const float yTop = project(s.z + float(f.originY) * s.scale, depth);
    const float y1 = yTop + float(f.h) * perTexel;
    const int cStart = std::max(0, rowAt(x0));
    const int cEnd = std::min(w, rowAt(x1));
    const int rStart = std::max(0, rowAt(yTop));
    const int rEnd = std::min(h, rowAt(y1));
    if (cStart >= cEnd || rStart >= rEnd)
        return;
    const int light = s.sector == kNone ? 160 : _level->sectors[size_t(s.sector)].light;
    const int level = f.fullbright || s.bright ? kLightLevels - 1 : lightLevel(light, depth);
    const uint8_t *shade = _palette.shade(level);
    const uint8_t *dark = _palette.shade(std::max(0, level - 10));
    // A row's texel row is the same in every column.
    _spriteRows.resize(size_t(rEnd - rStart));
    for (int row = rStart; row < rEnd; ++row)
        _spriteRows[size_t(row - rStart)] = std::clamp(int((float(row) + 0.5f - yTop) / perTexel), 0, f.h - 1);
    for (int col = cStart; col < cEnd; ++col) {
        int tx = std::clamp(int((float(col) + 0.5f - x0) / perTexel), 0, f.w - 1);
        if (s.flip)
            tx = f.w - 1 - tx;
        const uint8_t *texels = f.px.data() + size_t(tx * f.h);
        for (int row = rStart; row < rEnd; ++row) {
            const uint8_t c = texels[_spriteRows[size_t(row - rStart)]];
            const size_t slot = cell(col, row);
            if (c == kTransparent || depth >= _depth[slot])
                continue;
            if (s.shadow) {
                // Every other pixel, the picture behind darkened: a shimmer.
                if (((row + col + int(_tick)) & 3) == 0)
                    _columns[slot] = dark[_columns[slot]];
            } else {
                _columns[slot] = shade[c];
            }
            if (picking) {
                _pick[slot] = pickValue(Pick::kSprite, int(s.id), false);
                _spriteDepth[slot] = depth;
            }
        }
    }
}

Pick Renderer::pick(int x, int y) const {
    Pick p;
    if (!_out || x < 0 || y < 0 || x >= _out->w || y >= _out->h || _pick.empty())
        return p;
    const size_t at = cell(x, y);
    const uint32_t v = _pick[at];
    p.kind = Pick::Kind(v >> 28);
    p.index = p.kind == Pick::kNothing ? kNone : int((v & 0x0fffffffu) >> 1);
    p.backSide = (v & 1) != 0;
    p.depth = p.kind == Pick::kSprite ? _spriteDepth[at] : _depth[at];
    if (p.kind == Pick::kFloor || p.kind == Pick::kCeiling) {
        p.sector = p.index;
    } else if (p.kind != Pick::kSprite && p.kind != Pick::kNothing && _level &&
               size_t(p.index) < _level->walls.size()) {
        const Wall &w = _level->walls[size_t(p.index)];
        p.sector = p.backSide ? w.back : w.front;
    }
    return p;
}

Vec2 Renderer::pointAt(int x, float depth) const {
    if (!_out)
        return _cam.pos;
    const Vec2 dir = _forward + _right * ((float(x) + 0.5f - float(_out->w) / 2) / _focal);
    return _cam.pos + dir * depth;
}

} // namespace reluva::strata
