// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/maths.h"
#include "engines/strata/app/view.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/sprites.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/render/renderer.h"
#include "engines/strata/starter/demo.h"
#include "engines/strata/world/geometry.h"

#include "tests/support/test.h"

#include <cinttypes>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <set>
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

bool nearly(float a, float b, float within) {
    return std::fabs(a - b) <= within;
}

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

// The courtyard of map01 with its monsters and lamps in it, as play draws them, at 640 by 400: drawn on every
// core, each strip of columns with the things clipped to it, to the checksum of the picture drawn on one.
void testThingsChecksum(const std::filesystem::path &) {
    Kit k;
    SpriteSet sprites(k.palette);
    ThingCatalog catalog;
    Level level = k.map("map01");
    World world(level, catalog, k.textures, 2, Inventory(), 1);
    std::vector<SpriteInstance> drawn;
    worldSprites(world, sprites, 0, {700, 300}, drawn);
    CHECK(drawn.size() > 5);
    Frame f;
    f.create(640, 400);
    k.renderer.render(level, view(level, {700, 300}, radians(10)), drawn, 0, f);
    constexpr uint64_t kHash = 0x07732b2c0ef51c73ull;
    if (fnv(f) != kHash) {
        char text[96];
        std::snprintf(text, sizeof text, "map01's courtyard drew 0x%016" PRIx64 ", not 0x%016" PRIx64, fnv(f), kHash);
        test::fail(text);
    }
}

// Two rooms, 0 to 256 and 320 to 576 along x, 128 deep and high, a solid wall each side of the gap between;
// and a sprite 8 wide and 32 tall, all one colour.
struct Rooms {
    Kit k;
    Level level;
    SpriteFrame frame;
    int first = kNone;
    int second = kNone;

    Rooms() {
        edit::SectorStyle s;
        s.sector.ceilZ = 128;
        s.sector.floorTex = k.textures.find("FLOOR_TILE");
        s.sector.ceilTex = k.textures.find("CEIL_TILE");
        s.wall = k.textures.find("TECH");
        std::string error;
        first = edit::drawRectangle(level, {0, 0}, {256, 128}, s, error);
        second = edit::drawRectangle(level, {320, 0}, {576, 128}, s, error);
        CHECK(first != kNone && second != kNone);
        level.rebuild();
        frame.w = 8;
        frame.h = 32;
        frame.originX = 4;
        frame.originY = 32;
        frame.px.assign(size_t(frame.w * frame.h), uint8_t(rampIndex(kRed, 10)));
        frame.fullbright = true;
        k.renderer.picking = true;
    }

    SpriteInstance sprite(Vec2 at) const {
        SpriteInstance s;
        s.pos = at;
        s.frame = &frame;
        s.sector = level.sectorAt(at);
        s.id = 7;
        return s;
    }

    // From (64, 64) facing east, the sprites among it; kept, as pick() reads the frame last drawn.
    Frame shown;
    std::vector<uint8_t> draw(std::vector<SpriteInstance> sprites = {}, uint32_t tick = 0) {
        shown.create(160, 100);
        k.renderer.render(level, view(level, {64, 64}, 0), sprites, tick, shown);
        return shown.px;
    }
};

// What a pixel shows: the wall ahead, the floor below it and the ceiling above, each with the sector it's seen
// from; and a sprite, by the id it was given, nearer than the wall.
void testPicks(const std::filesystem::path &) {
    Rooms r;
    r.draw();
    const Pick wall = r.k.renderer.pick(80, 50);
    CHECK(wall.kind == Pick::kMiddle && wall.sector == r.first);
    const Wall &w = r.level.walls[size_t(wall.index)];
    CHECK(r.level.start(w).x == 256 && r.level.end(w).x == 256);
    CHECK(nearly(wall.depth, 192, 0.5f));
    const Pick floor = r.k.renderer.pick(80, 99);
    CHECK(floor.kind == Pick::kFloor && floor.index == r.first && floor.sector == r.first);
    const Pick ceiling = r.k.renderer.pick(80, 0);
    CHECK(ceiling.kind == Pick::kCeiling && ceiling.index == r.first);

    r.draw({r.sprite({160, 64})});
    const Pick sprite = r.k.renderer.pick(80, 70);
    CHECK(sprite.kind == Pick::kSprite && sprite.index == 7);
    CHECK(nearly(sprite.depth, 96, 0.5f));
    CHECK(r.k.renderer.pick(80, 30).kind == Pick::kMiddle); // above its head
}

// A floor's offset moves its texture and only it: by the texture's own size, back as it was. A ceiling's moves the
// ceiling alone. A floor's scroll is its offset growing with the tick, a whole texel a second for each unit, back
// as it began after 4096 seconds.
void testFlatOffsets(const std::filesystem::path &) {
    Rooms r;
    Sector &s = r.level.sectors[size_t(r.first)];
    const Texture &floor = r.k.textures[s.floorTex];
    const std::vector<uint8_t> plain = r.draw();
    std::vector<Pick::Kind> kinds;
    for (int i = 0; i < 160 * 100; ++i)
        kinds.push_back(r.k.renderer.pick(i % 160, i / 160).kind);
    // Which kinds of pixel differ from the plain picture.
    const auto differ = [&](const std::vector<uint8_t> &px) {
        std::set<Pick::Kind> out;
        for (size_t i = 0; i < px.size(); ++i)
            if (px[i] != plain[i])
                out.insert(kinds[i]);
        return out;
    };
    s.floorOffset = {float(floor.width), -float(floor.height)};
    CHECK(differ(r.draw()).empty());
    s.floorOffset = {3, 0};
    const std::vector<uint8_t> east = r.draw();
    CHECK(differ(east) == std::set<Pick::Kind>{Pick::kFloor});
    s.floorOffset = {0, 5};
    CHECK(differ(r.draw()) == std::set<Pick::Kind>{Pick::kFloor});
    s.floorOffset = {};
    s.ceilOffset = {5, 7};
    CHECK(differ(r.draw()) == std::set<Pick::Kind>{Pick::kCeiling});
    s.ceilOffset = {};

    s.floorScroll = {3, 0};
    CHECK(differ(r.draw({}, 0)).empty());
    CHECK(r.draw({}, 60) == east);
    CHECK(differ(r.draw({}, 60 * 4096)).empty());
    s.floorScroll = {-8, 6};
    const std::vector<uint8_t> scrolled = r.draw({}, 30);
    s.floorScroll = {};
    s.floorOffset = {-4, 3};
    CHECK(r.draw() == scrolled);
}

// A sprite behind a wall isn't drawn, nor picked: one in the room past the gap leaves the picture as it was,
// while the same sprite in the near room shows.
void testSpriteBehindWall(const std::filesystem::path &) {
    Rooms r;
    const std::vector<uint8_t> empty = r.draw();
    CHECK(r.draw({r.sprite({448, 64})}) == empty);
    CHECK(r.k.renderer.pick(80, 60).kind == Pick::kMiddle);
    CHECK(r.draw({r.sprite({200, 64})}) != empty);
    CHECK(r.k.renderer.pick(80, 60).kind == Pick::kSprite);
}

// Half of one colour and half of another is between them: black and white make a middle grey, a colour with
// itself is itself or near it.
void testBlend(const std::filesystem::path &) {
    Palette palette;
    const auto &c = palette.colors();
    const uint8_t black = rampIndex(kGray, 1);
    const uint8_t white = rampIndex(kGray, 15);
    const Color grey = c[palette.blend(white, black)];
    CHECK(grey.r > 100 && grey.r < 155 && grey.r == grey.g && grey.g == grey.b);
    CHECK(palette.blend(black, white) == palette.blend(white, black));
    for (int i = 1; i < kFullbright; i += 7) {
        const Color a = c[size_t(i)];
        const Color b = c[palette.blend(uint8_t(i), uint8_t(i))];
        CHECK(std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b) < 40);
    }
}

// A grate between two rooms, flagged half see-through: each of its pixels is half itself and half what the
// picture shows without it, a thing behind it included; a thing before it covers it, wholly. A half see-through
// thing is half itself and half what's behind it.
void testTranslucent(const std::filesystem::path &) {
    Kit k;
    Level level;
    edit::SectorStyle s;
    s.sector.ceilZ = 128;
    s.sector.floorTex = k.textures.find("FLOOR_TILE");
    s.sector.ceilTex = k.textures.find("CEIL_TILE");
    s.wall = k.textures.find("TECH");
    std::string error;
    CHECK(edit::drawRectangle(level, {0, 0}, {256, 128}, s, error) != kNone);
    CHECK(edit::drawRectangle(level, {256, 0}, {512, 128}, s, error) != kNone);
    level.rebuild();
    int grate = kNone;
    for (size_t i = 0; i < level.walls.size(); ++i)
        if (level.walls[i].twoSided())
            grate = int(i);
    CHECK(grate != kNone);
    SpriteFrame frame;
    frame.w = 8;
    frame.h = 32;
    frame.originX = 4;
    frame.originY = 32;
    frame.px.assign(size_t(frame.w * frame.h), uint8_t(rampIndex(kRed, 10)));
    const auto sprite = [&](Vec2 at, bool translucent) {
        SpriteInstance i;
        i.pos = at;
        i.frame = &frame;
        i.sector = level.sectorAt(at);
        i.translucent = translucent;
        return i;
    };
    k.renderer.picking = true;
    Frame shown;
    std::vector<Pick> picks;
    const auto draw = [&](std::vector<SpriteInstance> sprites) {
        shown.create(160, 100);
        k.renderer.render(level, view(level, {64, 64}, 0), sprites, 0, shown);
        picks.clear();
        for (int i = 0; i < 160 * 100; ++i)
            picks.push_back(k.renderer.pick(i % 160, i / 160));
        return shown.px;
    };
    // Behind it, a little to the right and up where the grate hangs; before it, a little to the left.
    std::vector<SpriteInstance> things = {sprite({400, 72}, false), sprite({200, 56}, false)};
    things[0].z = 80;
    const std::vector<uint8_t> without = draw(things);
    const std::vector<Pick> withoutPicks = picks;
    level.walls[size_t(grate)].frontSide.middle = k.textures.find("GRATE");
    const std::vector<uint8_t> solid = draw(things);
    const std::vector<Pick> solidPicks = picks;
    level.walls[size_t(grate)].flags |= wallflag::kTranslucent;
    const std::vector<uint8_t> half = draw(things);
    int onGrate = 0;
    int onThingBehind = 0;
    for (size_t i = 0; i < half.size(); ++i) {
        const bool grated = solidPicks[i].kind == Pick::kMiddle && solidPicks[i].index == grate;
        if (grated) {
            ++onGrate;
            onThingBehind += withoutPicks[i].kind == Pick::kSprite ? 1 : 0;
            if (half[i] != k.palette.blend(solid[i], without[i]))
                test::fail("a half see-through grate's pixel " + std::to_string(i) + " isn't half of each");
        } else if (half[i] != solid[i]) {
            test::fail("a pixel off the grate changed: " + std::to_string(i));
        }
    }
    CHECK(onGrate > 100);
    CHECK(onThingBehind > 0);

    level.walls[size_t(grate)].frontSide.middle = kNone;
    const std::vector<uint8_t> bare = draw({});
    const std::vector<uint8_t> opaque = draw({sprite({200, 64}, false)});
    const std::vector<Pick> thingPicks = picks;
    const std::vector<uint8_t> faint = draw({sprite({200, 64}, true)});
    int onThing = 0;
    for (size_t i = 0; i < faint.size(); ++i) {
        if (thingPicks[i].kind != Pick::kSprite) {
            CHECK(faint[i] == bare[i]);
            continue;
        }
        ++onThing;
        CHECK(faint[i] == k.palette.blend(opaque[i], bare[i]));
    }
    CHECK(onThing > 50);
}

// A sector's light's colour and fog: untinted and not yet fogged, the plain maps; wholly fogged, every colour
// the fog's; a red light makes white red, and leaves the glowing colours as they are, and black stays black.
void testLightMaps(const std::filesystem::path &) {
    Palette palette;
    const auto &c = palette.colors();
    const uint8_t white = rampIndex(kGray, 15);
    for (int fog = 1; fog < kFogs; ++fog)
        for (int level = 0; level < kLightLevels; level += 5) {
            CHECK(std::equal(palette.shade(level), palette.shade(level) + 256, palette.shade(level, 0, fog, 0)));
            const uint8_t *hidden = palette.shade(level, 0, fog, kFogSteps - 1);
            CHECK(hidden[kTransparent] == kTransparent);
            CHECK(std::all_of(hidden + 1, hidden + 256, [&](uint8_t i) { return i == hidden[1]; }));
        }
    const uint8_t *red = palette.shade(kLightLevels - 1, tintNamed("red"), 0, 0);
    const Color w = c[red[white]];
    CHECK(w.r > 200 && w.g < 140 && w.b < 140);
    CHECK(red[glow::kCyan] == glow::kCyan);
    CHECK(c[palette.shade(0, tintNamed("blue"), 0, 0)[white]].r < 20);
    CHECK(tintNamed("red") > 0 && tintNamed("white") == -1 && fogNamed("gray") > 0 && fogNamed("") == -1);
    for (int t = 1; t < kTints; ++t)
        CHECK(tintNamed(tintName(t)) == t);
    CHECK(std::string(tintName(0)).empty() && std::string(fogName(kFogs)).empty());
}

// A long room in gray fog: what's near is drawn as without it, the far end wholly the fog's colour; in red light,
// its pixels are redder than in white.
void testFogAndTint(const std::filesystem::path &) {
    Kit k;
    Level level;
    edit::SectorStyle s;
    s.sector.ceilZ = 128;
    s.sector.floorTex = k.textures.find("FLOOR_TILE");
    s.sector.ceilTex = k.textures.find("CEIL_TILE");
    s.wall = k.textures.find("TECH");
    std::string error;
    CHECK(edit::drawRectangle(level, {0, 0}, {2048, 64}, s, error) != kNone);
    level.rebuild();
    k.renderer.picking = true;
    Frame shown;
    const auto draw = [&] {
        shown.create(160, 100);
        k.renderer.render(level, view(level, {16, 32}, 0), {}, 0, shown);
        return shown.px;
    };
    const std::vector<uint8_t> plain = draw();
    level.sectors[0].fog = fogNamed("gray");
    const std::vector<uint8_t> fogged = draw();
    const uint8_t fogColour = k.palette.shade(kLightLevels - 1, 0, fogNamed("gray"), kFogSteps - 1)[1];
    int near = 0;
    int far = 0;
    for (int y = 0; y < 100; ++y)
        for (int x = 0; x < 160; ++x) {
            const Pick p = k.renderer.pick(x, y);
            const size_t i = size_t(y * 160 + x);
            if (p.depth < Renderer::kFogReach / float(kFogSteps - 1)) {
                ++near;
                CHECK(fogged[i] == plain[i]);
            } else if (p.depth >= Renderer::kFogReach) {
                ++far;
                CHECK(fogged[i] == fogColour);
            }
        }
    CHECK(near > 100 && far > 20);

    level.sectors[0].fog = 0;
    level.sectors[0].tint = tintNamed("red");
    const std::vector<uint8_t> red = draw();
    long redder = 0;
    for (size_t i = 0; i < red.size(); ++i) {
        const Color a = k.palette.colors()[plain[i]];
        const Color b = k.palette.colors()[red[i]];
        redder += (b.r - b.g) - (a.r - a.g);
    }
    CHECK(redder > long(red.size()) * 20);
}

// A muzzle flash's light, added to the room's: nothing darker, most of it lighter; a dark room lit as much as a
// lit one is with it added; the full 255 light as bright as can be, however dark the room; and none, as before.
void testExtraLight(const std::filesystem::path &) {
    Kit k;
    Level level;
    edit::SectorStyle s;
    s.sector.ceilZ = 128;
    s.sector.floorTex = k.textures.find("FLOOR_TILE");
    s.sector.ceilTex = k.textures.find("CEIL_TILE");
    s.wall = k.textures.find("TECH");
    std::string error;
    CHECK(edit::drawRectangle(level, {0, 0}, {512, 256}, s, error) != kNone);
    level.rebuild();
    Frame shown;
    const auto draw = [&](int light, int extra) {
        level.sectors[0].light = light;
        k.renderer.extraLight = extra;
        shown.create(160, 100);
        k.renderer.render(level, view(level, {16, 128}, 0), {}, 0, shown);
        return shown.px;
    };
    const auto bright = [&](uint8_t c) {
        const Color col = k.palette.colors()[c];
        return int(col.r) + col.g + col.b;
    };
    const std::vector<uint8_t> dark = draw(96, 0);
    const std::vector<uint8_t> flashed = draw(96, 48);
    int lighter = 0;
    for (size_t i = 0; i < dark.size(); ++i) {
        CHECK(bright(flashed[i]) >= bright(dark[i]));
        lighter += bright(flashed[i]) > bright(dark[i]);
    }
    CHECK(lighter > int(dark.size()) / 2);
    CHECK(draw(144, 0) == flashed);
    CHECK(draw(0, 255) == draw(255, 0));
    CHECK(draw(255, 255) == draw(255, 0));
    CHECK(draw(96, 0) == dark);
}

// A monster is seen from the side the eye is on: its front, then a step of 45 degrees at a time round to its left, to
// its back at 5; the sides a frame has no picture of are the opposite side's, mirrored; a frame with no sides at all is
// itself from everywhere. In play, one seen from behind shows its back.
void testViews(const std::filesystem::path &) {
    // Facing east: from the east its front, from the north its left side, from the west its back.
    CHECK(viewFrom({0, 0}, 0, {100, 0}) == 1);
    CHECK(viewFrom({0, 0}, 0, {100, 100}) == 2);
    CHECK(viewFrom({0, 0}, 0, {0, 100}) == 3);
    CHECK(viewFrom({0, 0}, 0, {-100, 0}) == 5);
    CHECK(viewFrom({0, 0}, 0, {0, -100}) == 7);
    CHECK(viewFrom({0, 0}, 0, {100, -100}) == 8);
    CHECK(viewFrom({0, 0}, 0, {100, -30}) == 1);
    CHECK(viewFrom({0, 0}, kPi / 2, {0, -100}) == 5);
    CHECK(viewFrom({5, 5}, 1, {5, 5}) == 1);
    CHECK(viewName("grunt_walk1", 3) == "GRUNT_WALK1@3");

    Palette palette;
    SpriteSet sprites(palette);
    bool flip = true;
    CHECK(&sprites.view("GRUNT_WALK1", 1, flip) == &sprites.get("GRUNT_WALK1") && !flip);
    for (int v = 2; v <= 5; ++v) {
        CHECK(&sprites.view("GRUNT_WALK1", v, flip) == &sprites.get(viewName("GRUNT_WALK1", v)) && !flip);
        CHECK(sprites.get(viewName("GRUNT_WALK1", v)).px != sprites.get("GRUNT_WALK1").px);
    }
    for (int v = 6; v <= 8; ++v)
        CHECK(&sprites.view("GRUNT_WALK1", v, flip) == &sprites.get(viewName("GRUNT_WALK1", 10 - v)) && flip);
    for (const char *frame : {"ENFORCER_FIRE", "BRUTE_AIM", "CRAWLER_BITE1", "DRONE_CHARGE"})
        CHECK(sprites.has(viewName(frame, 5)) && !sprites.has(viewName(frame, 6)));
    // Corpses and pickups have no sides; nor has a name with none.
    for (const char *frame : {"GRUNT_DEAD", "VIAL", "NOT_A_FRAME"})
        CHECK(&sprites.view(frame, 5, flip) == &sprites.get(frame) && !flip);
    CHECK(&sprites.view("GRUNT_WALK1", 0, flip) == &sprites.get("GRUNT_WALK1") && !flip);
    CHECK(&sprites.view("GRUNT_WALK1", 9, flip) == &sprites.get("GRUNT_WALK1") && !flip);

    Kit k;
    ThingCatalog catalog;
    Level level = k.map("map01");
    World world(level, catalog, k.textures, 2, Inventory(), 1);
    int monster = kNone;
    for (size_t i = 1; i < world.actors().size() && monster == kNone; ++i)
        if (sprites.has(viewName(catalog.states()[size_t(world.actors()[i].state)].frame, 5)))
            monster = int(i);
    CHECK(monster != kNone);
    const Actor &a = world.actors()[size_t(monster)];
    const std::string frame = catalog.states()[size_t(a.state)].frame;
    const Vec2 ahead{maths::cos(a.angle) * 200, maths::sin(a.angle) * 200};
    const Vec2 left{-ahead.y, ahead.x};
    const auto seen = [&](Vec2 eye) {
        std::vector<SpriteInstance> drawn;
        worldSprites(world, sprites, 0, eye, drawn);
        for (const SpriteInstance &s : drawn)
            if (s.id == uint32_t(monster))
                return s;
        return SpriteInstance{};
    };
    CHECK(seen(a.pos + ahead).frame == &sprites.get(frame) && !seen(a.pos + ahead).flip);
    CHECK(seen(a.pos - ahead).frame == &sprites.get(viewName(frame, 5)) && !seen(a.pos - ahead).flip);
    CHECK(seen(a.pos + left).frame == &sprites.get(viewName(frame, 3)) && !seen(a.pos + left).flip);
    CHECK(seen(a.pos - left).frame == &sprites.get(viewName(frame, 3)) && seen(a.pos - left).flip);
}

// A sprite drawn mirrored is the same picture mirrored about its place: a column left of its place drawn unmirrored
// is drawn as far to the right, not shifted by the frame's width.
void testFlip(const std::filesystem::path &) {
    Kit k;
    Level level;
    edit::SectorStyle s;
    s.sector.ceilZ = 128;
    s.sector.floorTex = k.textures.find("FLOOR_TILE");
    s.sector.ceilTex = k.textures.find("CEIL_TILE");
    s.wall = k.textures.find("TECH");
    std::string error;
    CHECK(edit::drawRectangle(level, {0, 0}, {512, 128}, s, error) != kNone);
    level.rebuild();
    // Off its centre, its place two columns in, its left half red, its right half white.
    SpriteFrame frame;
    frame.w = 12;
    frame.h = 24;
    frame.originX = 2;
    frame.originY = 24;
    frame.fullbright = true;
    for (int x = 0; x < frame.w; ++x)
        for (int y = 0; y < frame.h; ++y)
            frame.px.push_back(uint8_t(x < 6 ? rampIndex(kRed, 10) : rampIndex(kGray, 15)));
    k.renderer.picking = true;
    const auto draw = [&](bool flip) {
        SpriteInstance i;
        i.pos = {160, 64};
        i.z = 40;
        i.frame = &frame;
        i.sector = 0;
        i.flip = flip;
        i.id = 7;
        Frame f;
        f.create(161, 101);
        const std::vector<SpriteInstance> one = {i};
        k.renderer.render(level, view(level, {64, 64}, 0), one, 0, f);
        std::vector<int> px(size_t(f.w * f.h), -1);
        for (int y = 0; y < f.h; ++y)
            for (int x = 0; x < f.w; ++x)
                if (k.renderer.pick(x, y).kind == Pick::kSprite)
                    px[size_t(y * f.w + x)] = f.px[size_t(y * f.w + x)];
        return px;
    };
    const std::vector<int> plain = draw(false);
    const std::vector<int> flipped = draw(true);
    int drawn = 0;
    int mismatched = 0;
    for (int y = 0; y < 101; ++y)
        for (int x = 0; x < 161; ++x) {
            const int a = plain[size_t(y * 161 + x)];
            drawn += a >= 0 ? 1 : 0;
            // The middle column is the place's; it mirrors to itself.
            mismatched += a != flipped[size_t(y * 161 + (160 - x))] ? 1 : 0;
        }
    CHECK(drawn > 100);
    if (mismatched > drawn / 50)
        test::fail(std::to_string(mismatched) + " of " + std::to_string(drawn) + " pixels aren't mirrored");
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.render",
           {
               {"no holes", [](const std::filesystem::path &tmp) { testNoHoles(tmp); }},
               {"checksums", [](const std::filesystem::path &tmp) { testChecksums(tmp); }},
               {"things checksum", [](const std::filesystem::path &tmp) { testThingsChecksum(tmp); }},
               {"picks", [](const std::filesystem::path &tmp) { testPicks(tmp); }},
               {"flat offsets", [](const std::filesystem::path &tmp) { testFlatOffsets(tmp); }},
               {"sprite behind a wall", [](const std::filesystem::path &tmp) { testSpriteBehindWall(tmp); }},
               {"blend", [](const std::filesystem::path &tmp) { testBlend(tmp); }},
               {"translucent", [](const std::filesystem::path &tmp) { testTranslucent(tmp); }},
               {"light maps", [](const std::filesystem::path &tmp) { testLightMaps(tmp); }},
               {"extra light", [](const std::filesystem::path &tmp) { testExtraLight(tmp); }},
               {"fog and tint", [](const std::filesystem::path &tmp) { testFogAndTint(tmp); }},
               {"views", [](const std::filesystem::path &tmp) { testViews(tmp); }},
               {"flip", [](const std::filesystem::path &tmp) { testFlip(tmp); }},
           });
