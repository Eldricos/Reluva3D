// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Strata reads from a project, damaged: maps and things.ini cut short,
// with bytes changed, and far too big, each refused with an error or read
// into something the game plays and the editor checks; pictures replacing
// built-in textures and sprite frames; the built-in music, the same every
// time. Saves are tried the same way in strata.unit.world.

#include "engines/strata/content/palette.h"
#include "engines/strata/content/sounds.h"
#include "engines/strata/content/sprites.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/starter/demo.h"
#include "image/image.h"
#include "common/random.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <tuple>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

// Whether a warning starts with `start`.
bool warned(const std::vector<std::string> &warnings, const std::string &start) {
    return std::any_of(warnings.begin(), warnings.end(), [&](const std::string &w) { return w.rfind(start, 0) == 0; });
}

void write(const std::filesystem::path &file, const std::string &text) {
    std::ofstream(file, std::ios::binary) << text;
}

// Every number a map holds for another part of it names one there is.
bool wellFormed(const Level &level) {
    const auto sector = [&](int s, bool none) {
        return (none && s == kNone) || (s >= 0 && size_t(s) < level.sectors.size());
    };
    for (const Wall &w : level.walls)
        if (w.v1 < 0 || w.v2 < 0 || size_t(w.v1) >= level.vertices.size() || size_t(w.v2) >= level.vertices.size() ||
            !sector(w.front, false) || !sector(w.back, true))
            return false;
    return true;
}

// A map that was read: the editor checks it, and it plays a second, the player moving and firing.
void plays(Level level, const TextureSet &textures, const ThingCatalog &things) {
    level.rebuild();
    checkMap(level, textures, things);
    World world(level, things, textures, kStandard, Inventory(), 99);
    TickInput in;
    in.forward = 1;
    in.turn = 0.03f;
    in.fire = true;
    in.use = true;
    for (int t = 0; t < 60; ++t)
        world.tick(in);
}

// `text` with `count` of its bytes changed to others, chosen by `rng`.
std::string damaged(std::string text, Rng &rng, int count) {
    for (int i = 0; i < count && !text.empty(); ++i) {
        const size_t at = random::below(rng, uint32_t(text.size()));
        // Mostly bytes a map has, so more of them get past the first line read.
        const char kinds[] = "0123456789-. =\n#abcxyz";
        const bool any = random::below(rng, 4) == 0;
        const uint32_t pick = random::below(rng, any ? 256u : uint32_t(sizeof kinds - 1));
        text[at] = any ? char(pick) : kinds[pick];
    }
    return text;
}

// Every demo map cut short at a sixtieth of its length after another, and with bytes changed: each is refused, or
// read into a map that names only what it has, which the checks take and the game plays.
void testDamagedMaps(const std::filesystem::path &) {
    Palette palette;
    TextureSet textures(palette);
    const ThingCatalog things;
    Rng rng;
    int read = 0;
    int refused = 0;
    for (const auto &[name, level] : Demo::build(textures).maps) {
        const std::string text = writeMap(level, textures);
        const auto attempt = [&](const std::string &t) {
            Level out;
            if (parseMap(t, textures, out)) {
                CHECK(out.vertices.empty() && out.walls.empty() && out.sectors.empty());
                ++refused;
                return;
            }
            ++read;
            CHECK(wellFormed(out));
            if (wellFormed(out))
                plays(out, textures, things);
        };
        for (size_t cut = 0; cut < text.size(); cut += std::max<size_t>(1, text.size() / 60))
            attempt(text.substr(0, cut));
        for (int i = 0; i < 40; ++i)
            attempt(damaged(text, rng, 1 + int(random::below(rng, 8))));
    }
    CHECK(read > 0 && refused > 0);
}

// Too much of everything: a coordinate past the limit and numbers no float holds are refused; a line a megabyte
// long and a hundred thousand vertices are read or refused, either way quickly.
void testOversizedMaps(const std::filesystem::path &) {
    Palette palette;
    TextureSet textures(palette);
    const std::string head = std::string(kMapMagic) + "\n";
    Level out;
    CHECK(parseMap(head + "vertex 99999 0\n", textures, out));
    CHECK(parseMap(head + "vertex 1e40 0\n", textures, out));
    CHECK(parseMap(head + "vertex nan 0\n", textures, out));
    CHECK(parseMap(head + "vertex 0 " + std::string(1 << 20, '7') + "\n", textures, out));
    std::string many = head;
    for (int i = 0; i < 100000; ++i)
        many += "vertex " + std::to_string(i % 30000) + " " + std::to_string(i / 30000) + "\n";
    if (!parseMap(many, textures, out))
        CHECK(out.vertices.size() == 100000 && wellFormed(out));
    std::string name = head + "sector 0 128 " + std::string(100000, 'A') + " - 192\n";
    if (!parseMap(name, textures, out))
        CHECK(out.sectors.size() == 1);
}

// Every state, kind and weapon of the catalog names states and kinds it has.
bool wellFormed(const ThingCatalog &things) {
    const int states = int(things.states().size());
    const auto state = [&](int s) { return s >= -1 && s < states; };
    for (const State &s : things.states())
        if (!state(s.next))
            return false;
    for (const ThingDef &d : things.defs())
        if (!state(d.spawn) || !state(d.see) || !state(d.melee) || !state(d.missile) || !state(d.pain) ||
            !state(d.death) || d.firstState < 0 || d.firstState + d.stateCount > states)
            return false;
    return true;
}

// A things.ini making new things and changing weapons, cut short and with bytes changed: whatever's left of it
// applies, with warnings for the rest, and the things it makes play on a demo map.
void testDamagedThingsIni(const std::filesystem::path &tmp) {
    const std::string text = "[captain]\nbase=guard\nlabel=Captain\n"
                             "[guard]\nbase=grunt\nframes=GUARD\nhealth=45\nflags=+shadow,-countkill\n"
                             "category=Guards\nsight_sound=human_pain\neditor_frame=guard_aim\n"
                             "[grunt]\ndrop=gem\nspeed=3\nradius=18\n"
                             "[dead_guard]\nbase=dead_grunt\nframes=GUARD\n"
                             "[gem]\nbase=key_red\nframes=KEY_RED:GEM\nkind=decoration\nflags=solid\n"
                             "[orb]\nbase=plasma\nframes=ORB\n"
                             "[drone]\nprojectile=orb\n[weapon:plasma_gun]\nprojectile=orb\n"
                             "[weapon:pistol]\ndamage_min=4\ndamage_max=9\npellets=2\nspread=3\ncooldown=12\n";
    Palette palette;
    TextureSet textures(palette);
    Level map02;
    for (auto &[name, level] : Demo::build(textures).maps)
        if (name == "map02")
            map02 = level;
    Rng rng;
    const auto attempt = [&](const std::string &t) {
        write(tmp / "things.ini", t);
        ThingCatalog things;
        things.applyOverrides(tmp / "things.ini");
        CHECK(wellFormed(things));
        if (wellFormed(things))
            plays(map02, textures, things);
    };
    for (size_t cut = 0; cut <= text.size(); cut += 23)
        attempt(text.substr(0, cut));
    for (int i = 0; i < 60; ++i)
        attempt(damaged(text, rng, 1 + int(random::below(rng, 6))));
    // Bases that go round in a circle, and one far too deep.
    std::string deep = "[a]\nbase=b\n[b]\nbase=a\n";
    for (int i = 0; i < 300; ++i)
        deep += "[n" + std::to_string(i + 1) + "]\nbase=" + (i == 0 ? std::string("grunt") : "n" + std::to_string(i)) +
                "\n";
    attempt(deep);
    attempt(std::string(1 << 20, '['));
}

void writePicture(const std::filesystem::path &file, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    image::Image img;
    img.w = w;
    img.h = h;
    img.rgba.resize(size_t(w) * size_t(h) * 4);
    for (size_t i = 0; i < img.rgba.size(); i += 4) {
        img.rgba[i] = r;
        img.rgba[i + 1] = g;
        img.rgba[i + 2] = b;
        img.rgba[i + 3] = 255;
    }
    const auto png = image::encodePng(img);
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
}

// A project's picture named as a built-in texture takes its place, at its number, so maps naming it show the
// picture; sides that aren't powers of two are brought to them. An animated built-in (WATER) replaced by one
// picture stands still, as its one picture. A picture that isn't one, or is too big, is left out with a warning and
// the built-in kept.
// What a things.ini sets of a thing and a weapon, as settingsText lists them.
bool sameSettings(const ThingCatalog &a, const ThingCatalog &b) {
    if (a.defs().size() != b.defs().size())
        return false;
    for (size_t i = 0; i < a.defs().size(); ++i) {
        const ThingDef &x = a.defs()[i];
        const ThingDef &y = b.defs()[i];
        if (std::tie(x.name, x.label, x.category, x.flags, x.radius, x.height, x.speed, x.health, x.painChance) !=
                std::tie(y.name, y.label, y.category, y.flags, y.radius, y.height, y.speed, y.health, y.painChance) ||
            std::tie(x.pellets, x.damageMin, x.damageMax, x.spread, x.meleeMin, x.meleeMax, x.splash, x.projectile) !=
                std::tie(y.pellets, y.damageMin, y.damageMax, y.spread, y.meleeMin, y.meleeMax, y.splash,
                         y.projectile) ||
            std::tie(x.drop, x.amount, x.pickup, x.sub, x.message, x.editorFrame) !=
                std::tie(y.drop, y.amount, y.pickup, y.sub, y.message, y.editorFrame) ||
            std::tie(x.sightSound, x.activeSound, x.attackSound, x.painSound, x.deathSound) !=
                std::tie(y.sightSound, y.activeSound, y.attackSound, y.painSound, y.deathSound))
            return false;
    }
    for (int s = 0; s < kWeapons; ++s) {
        const WeaponDef &x = a.weapon(s);
        const WeaponDef &y = b.weapon(s);
        if (std::tie(x.label, x.ammo, x.perShot, x.cooldown, x.frames, x.pellets, x.damageMin, x.damageMax) !=
                std::tie(y.label, y.ammo, y.perShot, y.cooldown, y.frames, y.pellets, y.damageMin, y.damageMax) ||
            std::tie(x.spread, x.refireSpread, x.refireShots, x.steadyFirst, x.projectile, x.sound, x.flash) !=
                std::tie(y.spread, y.refireSpread, y.refireShots, y.steadyFirst, y.projectile, y.sound, y.flash) ||
            std::tie(x.flashLight, x.berserk) != std::tie(y.flashLight, y.berserk))
            return false;
    }
    return true;
}

// The settings reluva-tool strata things lists, read back as a things.ini: Strata's own change nothing, without
// a warning, and those a project changed make Strata's own the same again, to the last bit of a float.
void testSettingsListed(const std::filesystem::path &tmp) {
    const ThingCatalog own;
    const std::string listed = own.settingsText();
    CHECK(listed.find("\n[grunt]\n") != std::string::npos && listed.find("\n[weapon:pistol]\n") != std::string::npos);
    std::ofstream(tmp / "own.ini") << listed;
    ThingCatalog again;
    CHECK(again.applyOverrides(tmp / "own.ini").empty());
    CHECK(sameSettings(own, again));

    ThingCatalog changed;
    std::ofstream(tmp / "changed.ini") << "[grunt]\nhealth=33\nspeed=2.7\nspread=0.123\nflags=solid shootable\n"
                                          "death_sound=-\ndrop=-\n[health_station]\ngives=shells\n"
                                          "[weapon:pistol]\ndamage_min=4\nsound=-\n";
    CHECK(changed.applyOverrides(tmp / "changed.ini").empty());
    CHECK(!sameSettings(own, changed));
    std::ofstream(tmp / "listed.ini") << changed.settingsText();
    ThingCatalog fromList;
    CHECK(fromList.applyOverrides(tmp / "listed.ini").empty());
    CHECK(sameSettings(changed, fromList));
}

void testTexturesReplaced(const std::filesystem::path &tmp) {
    Palette palette;
    TextureSet textures(palette);
    const int tech = textures.find("TECH");
    const int water = textures.find("WATER");
    const int count = textures.size();
    CHECK(tech != kNone && water != kNone && textures[water].frames.size() > 1);
    const auto dir = tmp / "textures";
    std::filesystem::create_directories(dir);
    writePicture(dir / "tech.png", 100, 30, 250, 10, 10);
    writePicture(dir / "WATER.png", 64, 64, 10, 10, 250);
    writePicture(dir / "NEWONE.png", 32, 32, 10, 250, 10);
    write(dir / "BRICK.png", "not a picture");
    writePicture(dir / "HUGE.png", 8192, 4, 0, 0, 0);
    std::vector<std::string> warnings;
    textures.loadFolder(dir, warnings);
    CHECK(warnings.size() == 2);
    CHECK(textures.find("TECH") == tech && textures.find("WATER") == water);
    CHECK(textures[tech].width == 128 && textures[tech].height == 32 && !textures[tech].builtIn);
    CHECK(textures[tech].pixels(0)[0] == palette.quantize({250, 10, 10}));
    CHECK(textures[water].frames.size() == 1 && textures[water].pixels(0) == textures[water].pixels(1000));
    CHECK(textures.size() == count + 1 && textures.find("NEWONE") == count);
    CHECK(textures.find("BRICK") != kNone && textures[textures.find("BRICK")].builtIn);
    CHECK(textures.find("HUGE") == kNone);
}

// textures.ini paints textures as Strata paints its own, the same each time, and sets the speed and use of those
// there are; NAME_1, NAME_2 and on in textures/ are one animated texture, each frame the first's size, a gap ending
// them, and one alone a texture of its own name. What textures.ini can't use is warned of by its line.
void testProjectTextures(const std::filesystem::path &tmp) {
    const auto dir = tmp / "textures";
    std::filesystem::create_directories(dir);
    writePicture(dir / "GLOW_1.png", 32, 32, 250, 10, 10);
    writePicture(dir / "glow_2.png", 64, 64, 10, 250, 10);
    writePicture(dir / "GLOW_3.png", 32, 32, 10, 10, 250);
    writePicture(dir / "GLOW_5.png", 32, 32, 250, 250, 250);
    writePicture(dir / "LONE_1.png", 32, 32, 250, 250, 10);
    writePicture(dir / "SKYWIDE.png", 512, 128, 100, 100, 200);
    write(
        tmp / kTexturesFile,
        "# Painted by Strata\n[GLOW]\nticks=5\n[SKYWIDE]\nuse=wall\n[CRATE]\nuse=flat\n[LAVA_ROCK]\npaint=noise\nramp=orange\nshade=9\nframes=4\nticks=12\nuse=flat\nsize=128\n[rustwall]\npaint=bricks\nramp=brown\nsecond=gray\ncell=16x8\nrust=0.4\nseed=12\n[TECH]\npaint=plates\nramp=teal\n[BAD]\npaint=wood\n[NOPE]\nuse=wall\n[SKY]\npaint=noise\n[ODD]\npaint=tiles\nsize=100\nramp=mauve\nglitter=1\nshade=20\nnonsense line\n");
    const auto load = [&](TextureSet &textures, std::vector<std::string> &warnings) {
        textures.loadFolder(dir, warnings);
        textures.loadSettings(tmp / kTexturesFile, warnings);
    };
    Palette palette;
    TextureSet textures(palette);
    const int tech = textures.find("TECH");
    std::vector<std::string> warnings;
    load(textures, warnings);

    const int glow = textures.find("GLOW");
    CHECK(glow != kNone);
    const Texture &g = textures[glow];
    CHECK(g.frames.size() == 3 && g.width == 32 && g.height == 32 && g.frameTicks == 5 && !g.builtIn);
    CHECK(g.pixels(0)[0] == palette.quantize({250, 10, 10}) && g.pixels(5)[0] == palette.quantize({10, 250, 10}));
    CHECK(g.pixels(10)[0] == palette.quantize({10, 10, 250}) && g.pixels(15) == g.pixels(0));
    CHECK(textures.find("GLOW_1") == kNone && textures.find("GLOW_3") == kNone);
    CHECK(textures.find("GLOW_5") != kNone && textures.find("LONE_1") != kNone && textures.find("LONE") == kNone);
    CHECK(textures.use(textures.find("SKYWIDE")) == TextureUse::kWall);
    CHECK(textures.use(textures.find("CRATE")) == TextureUse::kFlat);

    const int lava = textures.find("LAVA_ROCK");
    CHECK(lava != kNone && textures.use(lava) == TextureUse::kFlat);
    const Texture &l = textures[lava];
    CHECK(l.frames.size() == 4 && l.width == 128 && l.height == 128 && l.frameTicks == 12 && !l.masked);
    CHECK(l.frames[0] != l.frames[1]);
    CHECK(std::all_of(l.frames[2].begin(), l.frames[2].end(), [](uint8_t i) { return i / 16 == kOrange; }));
    const Texture &r = textures[textures.find("RUSTWALL")];
    CHECK(r.width == 64 && r.frames.size() == 1 && textures.use(textures.find("RUSTWALL")) == TextureUse::kWall);
    for (Ramp ramp : {kBrown, kGray, kRust})
        if (std::none_of(r.frames[0].begin(), r.frames[0].end(), [&](uint8_t i) { return i / 16 == ramp; }))
            test::fail("the rusty bricks have no colour of ramp " + std::to_string(int(ramp)));
    CHECK(textures.find("TECH") == tech && !textures[tech].builtIn);
    CHECK(textures[tech].frames[0][100] / 16 == kTeal);
    CHECK(textures.find("ODD") != kNone && textures[textures.find("ODD")].width == 64);

    Palette again;
    TextureSet same(again);
    std::vector<std::string> ignored;
    load(same, ignored);
    CHECK(same[same.find("RUSTWALL")].frames == r.frames && same[same.find("LAVA_ROCK")].frames == l.frames);

    CHECK(warnings.size() == 9);
    for (const std::string &w : {
             std::string("textures.ini line 27: [BAD] paint: wood"),
             std::string("textures.ini line 26: [BAD] no texture is named BAD"),
             std::string("textures.ini line 28: [NOPE] no texture is named NOPE"),
             std::string("textures.ini line 30: [SKY] marks the sky"),
             std::string("textures.ini line 34: [ODD] size: 100 isn't a power of two"),
             std::string("textures.ini line 35: [ODD] ramp: no ramp is named mauve"),
             std::string("textures.ini line 36: [ODD] no setting is named glitter"),
             std::string("textures.ini line 37: [ODD] shade: 20 isn't a number from 0 to 15"),
             std::string("textures.ini line 38: not key=value"),
         })
        if (!warned(warnings, w))
            test::fail("no warning " + w);
}

// A project's picture named as a built-in sprite frame, in any case, takes its place, standing on its bottom row's
// centre; a new name is a new frame; one that isn't a picture is left out with a warning.
void testSpritesReplaced(const std::filesystem::path &tmp) {
    Palette palette;
    SpriteSet sprites(palette);
    const std::vector<std::string> names = sprites.names();
    CHECK(!names.empty());
    const std::string first = names.front();
    const auto dir = tmp / "sprites";
    std::filesystem::create_directories(dir);
    std::string lower = first;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    writePicture(dir / (lower + ".png"), 20, 40, 250, 250, 10);
    writePicture(dir / "ZZ_NEW.png", 8, 8, 10, 10, 10);
    write(dir / "BROKEN.png", "\x89PNG but not");
    std::vector<std::string> warnings;
    sprites.loadFolder(dir, warnings);
    CHECK(warnings.size() == 1);
    const SpriteFrame &f = sprites.get(first);
    CHECK(f.w == 20 && f.h == 40 && f.originX == 10 && f.originY == 40);
    CHECK(sprites.has("zz_new") && sprites.names().size() == names.size() + 1);
    CHECK(!sprites.has("BROKEN"));
}

// A project's picture of a monster's frame stands for it from every side, the built-in frame's other sides gone,
// unless the project gives that side as well, FRAME@n.
void testSpriteViews(const std::filesystem::path &tmp) {
    Palette palette;
    SpriteSet sprites(palette);
    CHECK(sprites.has("GRUNT_STAND@3") && sprites.has("GRUNT_WALK1@5") && sprites.has("BRUTE_AIM@2"));
    const auto dir = tmp / "sprites";
    std::filesystem::create_directories(dir);
    writePicture(dir / "grunt_stand.png", 20, 40, 250, 250, 10);
    writePicture(dir / "GRUNT_WALK1.png", 20, 40, 250, 250, 10);
    writePicture(dir / "GRUNT_WALK1@5.png", 20, 40, 10, 10, 250);
    writePicture(dir / "DRONE1@3.png", 30, 30, 10, 250, 10);
    std::vector<std::string> warnings;
    sprites.loadFolder(dir, warnings);
    CHECK(warnings.empty());
    bool flip = false;
    for (int v = 2; v <= 8; ++v) {
        CHECK(!sprites.has(viewName("GRUNT_STAND", v)));
        CHECK(&sprites.view("GRUNT_STAND", v, flip) == &sprites.get("GRUNT_STAND") && !flip);
    }
    CHECK(&sprites.view("GRUNT_WALK1", 5, flip) == &sprites.get("GRUNT_WALK1@5") && !flip);
    CHECK(sprites.get("GRUNT_WALK1@5").w == 20 && !sprites.has("GRUNT_WALK1@3"));
    // Another side alone replaces just that side; the frame's others are still the built-in ones.
    CHECK(sprites.get("DRONE1@3").w == 30 && sprites.has("DRONE1@5"));
    CHECK(&sprites.view("DRONE1", 7, flip) == &sprites.get("DRONE1@3") && flip);
    CHECK(sprites.has("BRUTE_AIM@2"));
}

// The built-in music is composed the same every time, each piece its own, and nothing for a name it doesn't know.
void testMusicSame(const std::filesystem::path &) {
    const auto same = [](const audio::MidiFile &a, const audio::MidiFile &b) {
        if (a.events.size() != b.events.size() || a.ticks != b.ticks)
            return false;
        for (size_t i = 0; i < a.events.size(); ++i)
            if (a.events[i].tick != b.events[i].tick || a.events[i].status != b.events[i].status ||
                a.events[i].data1 != b.events[i].data1 || a.events[i].data2 != b.events[i].data2)
                return false;
        return true;
    };
    std::vector<std::shared_ptr<audio::MidiFile>> pieces;
    for (const std::string &name : builtInMusic()) {
        const auto a = composeMusic(name);
        const auto b = composeMusic(name);
        CHECK(a && b && !a->events.empty() && same(*a, *b));
        if (a)
            pieces.push_back(a);
    }
    CHECK(pieces.size() > 1);
    for (size_t i = 1; i < pieces.size(); ++i)
        CHECK(!same(*pieces[0], *pieces[i]));
    CHECK(!composeMusic("no such music"));
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.robustness",
           {
               {"damaged maps", [](const std::filesystem::path &tmp) { testDamagedMaps(tmp); }},
               {"oversized maps", [](const std::filesystem::path &tmp) { testOversizedMaps(tmp); }},
               {"damaged things.ini", [](const std::filesystem::path &tmp) { testDamagedThingsIni(tmp); }},
               {"settings listed", [](const std::filesystem::path &tmp) { testSettingsListed(tmp); }},
               {"textures replaced", [](const std::filesystem::path &tmp) { testTexturesReplaced(tmp); }},
               {"project textures", [](const std::filesystem::path &tmp) { testProjectTextures(tmp); }},
               {"sprites replaced", [](const std::filesystem::path &tmp) { testSpritesReplaced(tmp); }},
               {"sprite views", [](const std::filesystem::path &tmp) { testSpriteViews(tmp); }},
               {"music the same", [](const std::filesystem::path &tmp) { testMusicSame(tmp); }},
           });
