// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/render/renderer.h"
#include "engines/strata/starter/demo.h"
#include "engines/strata/world/geometry.h"

#include "tests/support/test.h"

#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::strata;

struct Kit {
    Palette palette;
    TextureSet textures{palette};
    std::vector<std::pair<std::string, Level>> maps = Demo::build(textures).maps;
    Renderer renderer{palette, textures};

    const Level &map(const char *name) const {
        for (const auto &[n, level] : maps)
            if (n == name)
                return level;
        return maps.front().second;
    }
};

// A view from `at` in its sector, at eye height.
Camera view(const Level &level, Vec2 at, float angle, float pitch = 0) {
    Camera c;
    c.pos = at;
    c.angle = angle;
    c.pitch = pitch;
    c.sector = level.sectorAt(at);
    if (c.sector != kNone)
        c.z = level.sectors[size_t(c.sector)].floorZ + 41;
    return c;
}

// How many pixels of the last frame nothing was drawn on.
int undrawn(const Renderer &r, const Frame &f) {
    int n = 0;
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x)
            if (r.pick(x, y).kind == Pick::kNothing)
                ++n;
    return n;
}

// Every pixel of every view of the demo maps is drawn: from each corner and the middle of each wall, where a
// view stands on the wall itself and its rays leave by the wall or the corner, and from places between, all
// round and looking up and down. Before, a view on a wall left half its picture or more undrawn.
void testNoHoles(const std::filesystem::path &) {
    Kit k;
    k.renderer.picking = true;
    Frame f;
    for (const auto &[name, level] : k.maps) {
        std::vector<Vec2> places;
        for (const Wall &w : level.walls) {
            places.push_back(level.start(w));
            places.push_back((level.start(w) + level.end(w)) * 0.5f);
        }
        Box box;
        for (const Vec2 &v : level.vertices)
            box.add(v);
        for (float x = box.min.x + 24; x < box.max.x; x += 64)
            for (float y = box.min.y + 24; y < box.max.y; y += 64)
                places.push_back({x, y});
        int views = 0;
        int holed = 0;
        for (const Vec2 at : places) {
            const int s = level.sectorAt(at);
            if (s == kNone || level.sectors[size_t(s)].ceilZ - level.sectors[size_t(s)].floorZ < 48)
                continue;
            for (int a = 0; a < 8; ++a) {
                f.create(96, 60);
                k.renderer.render(level, view(level, at, float(a) * kPi / 4, a % 3 == 0 ? 0.3f : 0), {}, 0, f);
                ++views;
                if (undrawn(k.renderer, f) > 0 && ++holed <= 3)
                    test::fail(name + ": nothing drawn on part of the view from " + std::to_string(int(at.x)) + " " +
                               std::to_string(int(at.y)) + ", facing " + std::to_string(a * 45));
            }
        }
        CHECK(views > 1000);
        CHECK(holed == 0);
    }
}

uint64_t fnv(const Frame &f) {
    uint64_t h = 14695981039346656037ull;
    for (const uint8_t b : f.px)
        h = (h ^ b) * 1099511628211ull;
    return h;
}

// Fixed views of the demo maps draw what they drew when this was written, to the pixel, so that a change to the
// renderer meant to keep the picture shows that it does. A change meant to alter it updates these: the
// failure gives each new value.
void testChecksums(const std::filesystem::path &) {
    Kit k;
    // From each map's player start, turned and looking up or down.
    struct Shot {
        const char *map;
        float turn; // degrees, from the start's facing
        float pitch;
        uint64_t hash;
    };
    const Shot shots[] = {
        {"map01", 0, 0, 0x1281901716eb084eull}, {"map01", 30, 0.25f, 0x5569acc568338eccull},
        {"map02", 0, 0, 0xeb658e1eb30028b0ull}, {"map02", -40, -0.2f, 0x4e7f5a5b8d594eedull},
        {"map03", 0, 0, 0x132490e4fe228ed0ull}, {"map03", 180, 0, 0x7252fb8521814b69ull},
    };
    Frame f;
    for (const Shot &s : shots) {
        const Level &level = k.map(s.map);
        const Thing *start = nullptr;
        for (const Thing &t : level.things)
            if (t.type == "player1")
                start = &t;
        CHECK(start);
        if (!start)
            continue;
        const Camera c = view(level, start->pos, radians(start->angle + s.turn), s.pitch);
        f.create(320, 200);
        k.renderer.render(level, c, {}, 0, f);
        if (fnv(f) != s.hash) {
            char text[160];
            std::snprintf(text, sizeof text, "%s turned %d, pitch %.2f, drew 0x%016" PRIx64 ", not 0x%016" PRIx64,
                          s.map, int(s.turn), double(s.pitch), fnv(f), s.hash);
            test::fail(text);
        }
    }
}

} // namespace

static const reluva::test::Suite kSuite("strata.unit.render",
                                        {
                                            {"no holes", [](const std::filesystem::path &tmp) { testNoHoles(tmp); }},
                                            {"checksums", [](const std::filesystem::path &tmp) { testChecksums(tmp); }},
                                        });
