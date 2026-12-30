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
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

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
// picture stands still: a project can't give its own textures frames (KNOWN_DIFFERENCES.md). A picture that isn't
// one, or is too big, is left out with a warning and the built-in kept.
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
               {"textures replaced", [](const std::filesystem::path &tmp) { testTexturesReplaced(tmp); }},
               {"sprites replaced", [](const std::filesystem::path &tmp) { testSpritesReplaced(tmp); }},
               {"music the same", [](const std::filesystem::path &tmp) { testMusicSame(tmp); }},
           });
