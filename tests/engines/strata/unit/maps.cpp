// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's maps: the .smap format read back as written, the editor's
// operations on shapes, and the checks it lists; and a project's
// things.ini and strata.ini read, checked and written back.

#include "engines/strata/content/palette.h"
#include "engines/strata/content/sounds.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/project.h"
#include "engines/strata/starter/demo.h"
#include "engines/strata/world/specials.h"

#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <fstream>

using namespace reluva;
using namespace reluva::strata;

namespace {

struct Kit {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;

    edit::SectorStyle style(float floorZ = 0, float ceilZ = 128) const {
        edit::SectorStyle s;
        s.sector.floorZ = floorZ;
        s.sector.ceilZ = ceilZ;
        s.sector.floorTex = textures.find("FLOOR_TILE");
        s.sector.ceilTex = textures.find("CEIL_TILE");
        s.wall = textures.find("TECH");
        s.upper = textures.find("METAL");
        s.lower = textures.find("STEP");
        return s;
    }
};

int countTwoSided(const Level &level) {
    return int(std::count_if(level.walls.begin(), level.walls.end(), [](const Wall &w) { return w.twoSided(); }));
}

// Every demo map, written and read back, is written the same again.
void testRoundTrip(const std::filesystem::path &tmp) {
    Kit k;
    for (const auto &[name, level] : Demo::build(k.textures).maps) {
        const std::string text = writeMap(level, k.textures);
        Level back;
        CHECK(!parseMap(text, k.textures, back));
        CHECK(writeMap(back, k.textures) == text);
        CHECK(back.walls.size() == level.walls.size());
        CHECK(back.things.size() == level.things.size());
        CHECK(back.info.title == level.info.title);
        CHECK(back.info.messages == level.info.messages);
        // Through a file too.
        const auto file = tmp / (name + kMapExtension);
        CHECK(!saveMap(file, level, k.textures));
        Level loaded;
        CHECK(!loadMap(file, k.textures, loaded));
        CHECK(writeMap(loaded, k.textures) == text);
    }
}

// What isn't a map, or is a broken one, is refused saying why.
void testBadMaps(const std::filesystem::path &) {
    Kit k;
    Level out;
    CHECK(parseMap("hello", k.textures, out));
    const Error e = parseMap("strata-map 1\nvertex 0\n", k.textures, out);
    CHECK(e && e.message.find("line 2") != std::string::npos);
    CHECK(parseMap("strata-map 1\nvertex 0 0\nvertex 1 1\nwall 0 7\n", k.textures, out));
    CHECK(out.walls.empty());
    // A newer version of the format isn't read as this one.
    CHECK(parseMap("strata-map 2\n", k.textures, out));
    // Corners far out would make a wall grid too big to hold: refused.
    const Error far = parseMap("strata-map 1\nvertex -9999999 0\nvertex 9999999 9999999\n", k.textures, out);
    CHECK(far && far.message.find("line 2") != std::string::npos);
    CHECK(!parseMap("strata-map 1\nvertex -32768 0\nvertex 32768 32768\n", k.textures, out));
    // And a level that has them anyway builds its grid at once, at no great size.
    Level wide;
    wide.vertices = {{-9999999, 0}, {9999999, 9999999}};
    const auto start = std::chrono::steady_clock::now();
    wide.rebuild();
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(1));
}

// A texture name none has is kept, and written back, so nothing is lost.
void testUnknownTexture(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::SectorStyle s = k.style();
    s.wall = k.textures.findOrAdd("MY_OWN_WALL");
    CHECK(edit::drawRectangle(level, {0, 0}, {128, 128}, s, error) == 0);
    const std::string text = writeMap(level, k.textures);
    CHECK(text.find("MY_OWN_WALL") != std::string::npos);
    Level back;
    CHECK(!parseMap(text, k.textures, back));
    CHECK(k.textures[back.walls[0].frontSide.middle].missing);

    // A name with a space, as a project's "my wall.png" makes, goes in quotes and reads back.
    s.wall = k.textures.findOrAdd("MY WALL");
    s.sector.floorTex = k.textures.findOrAdd("MY FLOOR");
    Level spaced;
    CHECK(edit::drawRectangle(spaced, {0, 0}, {128, 128}, s, error) == 0);
    const std::string quoted = writeMap(spaced, k.textures);
    CHECK(quoted.find("fm=\"MY WALL\"") != std::string::npos);
    Level again;
    CHECK(!parseMap(quoted, k.textures, again));
    CHECK(k.textures.name(again.walls[0].frontSide.middle) == "MY WALL");
    CHECK(k.textures.name(again.sectors[0].floorTex) == "MY FLOOR");
    CHECK(writeMap(again, k.textures) == quoted);
}

void write(const std::filesystem::path &file, const std::string &text) {
    std::ofstream(file, std::ios::binary) << text;
}

std::string read(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A selection dragged to the map's edge stops there whole, keeping its shape.
void testDragToEdge(const std::filesystem::path &) {
    Box room;
    room.add({32444, 0});
    room.add({32700, 256});
    CHECK(clampMove(room, {400, 0}) == Vec2(68, 0));
    CHECK(clampMove(room, {-100, -50}) == Vec2(-100, -50));
    CHECK(clampMove(room, {0, 1e6f}) == Vec2(0, kMaxCoordinate - 256));
    CHECK(clampMove(Box(), {5, 5}) == Vec2(5, 5));
}

// Deleting several walls at once deletes those, though the first merges away openings numbered before the
// others; splitting walls in half splits each at its middle.
void testManyWalls(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    const int a = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int b = edit::drawRectangle(level, {256, 0}, {512, 256}, k.style(), error);
    const int c = edit::drawRectangle(level, {0, 256}, {256, 512}, k.style(), error);
    CHECK(a != kNone && b != kNone && c != kNone);
    // The A|B opening, split in two by a vertex at its middle.
    int ab = kNone;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.twoSided() && level.start(w).x == 256 && level.end(w).x == 256)
            ab = int(i);
    }
    CHECK(ab != kNone);
    const std::vector<int> made = edit::splitInHalf(level, {ab});
    CHECK(made.size() == 1);
    CHECK(level.vertices[size_t(made[0])] == Vec2(256, 128));
    level.rebuild();
    std::vector<int> halves;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.twoSided() && level.start(w).x == 256 && level.end(w).x == 256)
            halves.push_back(int(i));
    }
    CHECK(halves.size() == 2);
    const size_t sectors = level.sectors.size();
    std::stable_sort(halves.begin(), halves.end(), [](int x, int y) { return x > y; });
    CHECK(edit::deleteWalls(level, halves, error) == 0);
    level.rebuild();
    // A and B are one; C is still its own, through its opening onto them.
    CHECK(level.sectors.size() == sectors - 1);
    CHECK(countTwoSided(level) == 1);
    // Too short to split: left alone.
    Level tiny;
    CHECK(edit::drawSector(tiny, {{0, 0}, {0.9f, 0}, {0, 20}}, k.style(), error) != kNone);
    int shortWall = kNone;
    for (size_t i = 0; i < tiny.walls.size(); ++i)
        if (length(tiny.end(tiny.walls[i]) - tiny.start(tiny.walls[i])) < 1)
            shortWall = int(i);
    CHECK(shortWall != kNone);
    const size_t vertices = tiny.vertices.size();
    const size_t walls = tiny.walls.size();
    CHECK(edit::splitInHalf(tiny, {shortWall}).empty());
    CHECK(tiny.vertices.size() == vertices && tiny.walls.size() == walls);

    // A vertex deleted though another, not joined to it, is in the same place: the one asked for goes.
    Level two;
    edit::drawRectangle(two, {0, 0}, {256, 256}, k.style(), error);
    edit::drawRectangle(two, {1000, 0}, {1256, 256}, k.style(), error);
    const auto at = [&two](Vec2 p) { return int(std::count(two.vertices.begin(), two.vertices.end(), p)); };
    for (Vec2 &v : two.vertices)
        if (v == Vec2(1000, 0))
            v = {256, 128};
    two.rebuild();
    int right = kNone;
    for (size_t i = 0; i < two.walls.size(); ++i)
        if (two.start(two.walls[i]).x == 256 && two.end(two.walls[i]).x == 256)
            right = int(i);
    CHECK(right != kNone);
    const int split = edit::splitWall(two, right, {256, 128});
    CHECK(at({256, 128}) == 2);
    CHECK(edit::deleteVertices(two, {split}, error) == 0);
    CHECK(at({256, 128}) == 1);
    int rights = 0;
    for (const Wall &w : two.walls)
        rights += two.start(w).x == 256 && two.end(w).x == 256 ? 1 : 0;
    CHECK(rights == 1); // the room's side whole again
}

// Removing a message renumbers what shows the ones after it; what showed it shows none.
void testRemoveMessage(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    level.info.messages = {"one", "two", "three"};
    level.things.push_back({"terminal", {64, 64}, 0, thingflag::kAllSkills, 3});
    level.things.push_back({"terminal", {96, 64}, 0, thingflag::kAllSkills, 2});
    level.things.push_back({"teleport_dest", {128, 64}, 0, thingflag::kAllSkills, 3});
    level.walls[0].special = lineSpecialId("message");
    level.walls[0].tag = 3;
    edit::removeMessage(level, 1, k.things);
    CHECK(level.info.messages == std::vector<std::string>({"one", "three"}));
    CHECK(level.things[0].tag == 2);
    CHECK(level.things[1].tag == 0);
    CHECK(level.things[2].tag == 3); // not a terminal: its tag is a teleporter's
    CHECK(level.walls[0].tag == 2);
}

// Whether one of `warnings` starts with `start`.
bool warned(const std::vector<std::string> &warnings, const std::string &start) {
    return std::any_of(warnings.begin(), warnings.end(), [&](const std::string &w) { return w.rfind(start, 0) == 0; });
}

// things.ini: what's out of range, the wrong way round or naming nothing is left as it was, with a warning
// naming its line.
void testThingsIni(const std::filesystem::path &tmp) {
    ThingCatalog things;
    const ThingDef grunt = things[things.find("grunt")];
    const ThingDef brute = things[things.find("brute")];
    write(tmp / "things.ini", "speed=2\n[grunt]\nhealth=40\ndamage_min=1e20\npellets=nan\nspeed=inf\nradius=-3\n"
                              "drop=no_such_thing\nprojectile=medkit\njust words\n"
                              "[brute]\ndamage_min=50\ndamage_max=40\nmelee_min=9\nmelee_max=8\n");
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    const ThingDef &g = things[things.find("grunt")];
    const ThingDef &b = things[things.find("brute")];
    CHECK(g.health == 40);
    CHECK(g.damageMin == grunt.damageMin);
    CHECK(g.pellets == grunt.pellets);
    CHECK(g.speed == grunt.speed);
    CHECK(g.radius == grunt.radius);
    CHECK(g.drop == grunt.drop);
    CHECK(g.projectile == grunt.projectile);
    CHECK(b.damageMin == brute.damageMin && b.damageMax == brute.damageMax);
    CHECK(b.meleeMin == brute.meleeMin && b.meleeMax == brute.meleeMax);
    CHECK(warnings.size() == 10);
    CHECK(warned(warnings, "things.ini line 1: "));
    CHECK(warned(warnings, "things.ini line 4: [grunt] damage_min: 1e20 is outside 0 to 10000"));
    CHECK(warned(warnings, "things.ini line 9: [grunt] projectile: "));
    CHECK(warned(warnings, "things.ini line 10: "));
    CHECK(warned(warnings, "things.ini line 13: [brute] damage_min: "));
    CHECK(warned(warnings, "things.ini line 15: [brute] melee_min: "));
}

// things.ini's weapon sections: what a weapon can't have, or no weapon has, is left as it was, with a warning.
void testWeaponsIni(const std::filesystem::path &tmp) {
    ThingCatalog things;
    const WeaponDef fist = things.weapon(kFist);
    const WeaponDef pistol = things.weapon(kPistol);
    write(tmp / "things.ini", "[weapon:sword]\ndamage_min=1\n"
                              "[weapon:fist]\npellets=3\nprojectile=rocket\nberserk=4\n"
                              "[weapon:pistol]\nberserk=2\nammo=gold\nframes=A B C D\nsound=no_such_sound\n"
                              "projectile=medkit\nspread=2\nsteady_first=2\ncooldown=0\n"
                              "damage_min=20\ndamage_max=10\nframes=BAD-NAME\n");
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warned(warnings, "things.ini line 1: no weapon called [weapon:sword]"));
    CHECK(warned(warnings, "things.ini line 4: [weapon:fist] pellets: "));
    CHECK(warned(warnings, "things.ini line 5: [weapon:fist] projectile: "));
    CHECK(warned(warnings, "things.ini line 8: [weapon:pistol] berserk: "));
    CHECK(warned(warnings, "things.ini line 17: [weapon:pistol] damage_min: more than damage_max"));
    CHECK(warnings.size() == 13);
    const WeaponDef &f = things.weapon(kFist);
    CHECK(f.pellets == fist.pellets && f.projectile.empty() && f.berserk == 4);
    const WeaponDef &w = things.weapon(kPistol);
    CHECK(w.berserk == pistol.berserk && w.ammo == pistol.ammo && w.frames == pistol.frames);
    CHECK(w.sound == pistol.sound && w.projectile == pistol.projectile && w.spread == pistol.spread);
    CHECK(w.steadyFirst == pistol.steadyFirst && w.cooldown == pistol.cooldown);
    CHECK(w.damageMin == pistol.damageMin && w.damageMax == pistol.damageMax);
}

// A WAV of `samples` 16-bit samples of silence, at 22050 a second.
std::string wav(uint32_t samples) {
    std::string w(44 + samples * 2, '\0');
    const auto le = [&](size_t at, uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i)
            w[at + size_t(i)] = char((v >> (8 * i)) & 0xff);
    };
    w.replace(0, 4, "RIFF");
    le(4, uint32_t(w.size()) - 8, 4);
    w.replace(8, 8, "WAVEfmt ");
    le(16, 16, 4);
    le(20, 1, 2); // PCM
    le(22, 1, 2); // mono
    le(24, 22050, 4);
    le(28, 44100, 4);
    le(32, 2, 2);
    le(34, 16, 2);
    w.replace(36, 4, "data");
    le(40, samples * 2, 4);
    return w;
}

// A sound file named as none of Strata's is a new sound, which things.ini gives a thing or a weapon by name.
void testSoundsByName(const std::filesystem::path &tmp) {
    const auto dir = tmp / "sounds";
    std::filesystem::create_directories(dir);
    write(dir / "Growl.wav", wav(300));
    write(dir / "pistol.wav", wav(200));
    write(dir / "zap.ogg", "not a sound");
    write(dir / "notes.txt", "not a sound either");
    SoundBank bank;
    std::vector<std::string> warnings;
    bank.loadFolder(dir, warnings);
    const std::vector<std::string> &names = bank.names();
    const size_t first = size_t(Sound::kCount);
    CHECK(names.size() == first + 2);
    CHECK(names.size() > first + 1 && names[first] == "growl" && names[first + 1] == "zap");
    CHECK(names == soundNames(dir));
    CHECK(warnings.size() == 1); // zap.ogg can't be read: a new sound, silent
    const Sound growl = Sound(first);
    const Sound zap = Sound(first + 1);
    CHECK(bank.get(growl)->samples.size() == 300);
    CHECK(bank.get(Sound::kPistol)->samples.size() == 200);
    CHECK(bank.get(zap) == bank.get(Sound::kNone));
    CHECK(bank.get(Sound(first + 2)) == bank.get(Sound::kNone));

    write(tmp / "things.ini", "[grunt]\nsight_sound=GROWL\npain_sound=-\ndeath_sound=no_such_sound\n"
                              "loud_sound=pistol\n[weapon:pistol]\nsound=zap\n");
    ThingCatalog things;
    const ThingDef before = things[things.find("grunt")];
    const auto problems = things.applyOverrides(tmp / "things.ini", names);
    const ThingDef &grunt = things[things.find("grunt")];
    CHECK(grunt.sightSound == growl);
    CHECK(grunt.painSound == Sound::kNone);
    CHECK(grunt.deathSound == before.deathSound);
    CHECK(things.weapon(kPistol).sound == zap);
    CHECK(problems.size() == 2);
    CHECK(warned(problems, "things.ini line 4: [grunt] death_sound: no sound called no_such_sound"));
    CHECK(warned(problems, "things.ini line 5: [grunt] loud_sound: no such setting"));
    // Without the project's names, only Strata's own sounds are known.
    ThingCatalog plain;
    CHECK(plain.applyOverrides(tmp / "things.ini").size() == 4);
}

// things.ini makes new things from others: their states copied with frames renamed, made in the order their
// bases need whatever the file's, and with the settings only a new thing may have.
void testNewThings(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[captain]\nbase=guard\nlabel=Captain\n"
                              "[guard]\nbase=grunt\nframes=GUARD\nhealth=45\nflags=+shadow,-countkill\n"
                              "category=Guards\nsight_sound=human_pain\neditor_frame=guard_aim\n"
                              "[grunt]\ndrop=gem\n"
                              "[dead_guard]\nbase=dead_grunt\nframes=GUARD\n"
                              "[gem]\nbase=key_red\nframes=KEY_RED:GEM\nkind=decoration\nflags=solid\n"
                              "[orb]\nbase=plasma\nframes=ORB\n"
                              "[drone]\nprojectile=orb\n[weapon:plasma_gun]\nprojectile=orb\n");
    ThingCatalog things;
    const ThingDef grunt = things[things.find("grunt")];
    CHECK(things.applyOverrides(tmp / "things.ini").empty());
    CHECK(things.find("guard") >= 0 && things.find("captain") >= 0 && things.find("gem") >= 0);
    if (things.find("guard") < 0 || things.find("captain") < 0 || things.find("gem") < 0 || things.find("orb") < 0)
        return;
    const ThingDef &guard = things[things.find("guard")];
    const auto &states = things.states();
    CHECK(guard.kind == ThingKind::kMonster && guard.health == 45 && guard.label == "guard");
    CHECK(guard.flags == ((grunt.flags | defflag::kShadow) & ~defflag::kCountKill));
    CHECK(guard.category == "Guards" && guard.editorFrame == "GUARD_AIM");
    CHECK(guard.sightSound == Sound::kHumanPain && guard.deathSound == grunt.deathSound);
    CHECK(guard.damageMin == grunt.damageMin && guard.drop == "gem"); // as its base is in this project
    CHECK(guard.stateCount == grunt.stateCount && guard.firstState != grunt.firstState);
    for (int i = 0; i < guard.stateCount; ++i) {
        const State &mine = states[size_t(guard.firstState + i)];
        const State &its = states[size_t(grunt.firstState + i)];
        CHECK(mine.frame == "GUARD" + its.frame.substr(5));
        CHECK(mine.tics == its.tics && mine.act == its.act);
        CHECK(mine.next == (its.next < 0 ? its.next : its.next - grunt.firstState + guard.firstState));
    }
    CHECK(guard.see - guard.firstState == grunt.see - grunt.firstState);

    const ThingDef &captain = things[things.find("captain")];
    CHECK(captain.label == "Captain" && captain.health == 45 && captain.firstState != guard.firstState);
    CHECK(states[size_t(captain.spawn)].frame == "GUARD_STAND");
    CHECK(states[size_t(things[things.find("dead_guard")].spawn)].frame == "GUARD_DEAD");
    const ThingDef &gem = things[things.find("gem")];
    CHECK(gem.kind == ThingKind::kDecoration && gem.flags == defflag::kSolid && gem.editorFrame == "GEM");
    CHECK(states[size_t(gem.spawn)].frame == "GEM" && states[size_t(states[size_t(gem.spawn)].next)].frame == "GEM2");
    CHECK(things[things.find("orb")].kind == ThingKind::kProjectile);
    CHECK(states[size_t(things[things.find("orb")].spawn)].frame == "ORB1");
    CHECK(things[things.find("drone")].projectile == "orb" && things.weapon(kPlasmaGun).projectile == "orb");

    // A map may hold them, and the editor's checks know them.
    Kit k;
    Level level;
    std::string error;
    CHECK(edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error) != kNone);
    level.things.push_back({"player1", {64, 64}, 0, thingflag::kAllSkills, 0});
    level.things.push_back({"guard", {128, 128}, 0, thingflag::kAllSkills, 0});
    level.rebuild();
    Level back;
    CHECK(!parseMap(writeMap(level, k.textures), k.textures, back));
    CHECK(back.things.size() == 2 && back.things[1].type == "guard");
    back.rebuild();
    for (const Problem &p : checkMap(back, k.textures, things))
        CHECK(p.text.find("isn't a kind of thing") == std::string::npos);
    bool unknown = false;
    for (const Problem &p : checkMap(back, k.textures, k.things))
        unknown = unknown || p.text.find("isn't a kind of thing") != std::string::npos;
    CHECK(unknown);
}

// What a new thing can't be made from, or can't have, is left out with a warning naming its line.
void testNewThingsRefused(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[nobase]\nhealth=3\n"                                                     // 1-2
                              "[Bad Name]\nbase=grunt\n"                                                 // 3-4
                              "[a]\nbase=b\n[b]\nbase=a\n"                                               // 5-8
                              "[c]\nbase=a\n[d]\nbase=nothing\n"                                         // 9-12
                              "[e]\nbase=grunt\nframes=bad-name\nflags=+shadow,solid\nkind=projectile\n" // 13-17
                              "editor_frame=a b\n"                                                       // 18
                              "[f]\nbase=rocket\nkind=monster\n"                                         // 19-21
                              "[grunt]\nbase=crawler\nframes=X\nkind=decoration\nflags=+nothing\n"       // 22-26
                              "[player1]\nflags=solid\n");                                               // 27-28
    ThingCatalog things;
    const ThingDef grunt = things[things.find("grunt")];
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warned(warnings, "things.ini line 1: no thing called [nobase]"));
    CHECK(warned(warnings, "things.ini line 3: [Bad Name]: "));
    CHECK(warned(warnings, "things.ini line 6: [a] base: made from itself: a from b from a"));
    CHECK(warned(warnings, "things.ini line 8: [b] base: made from itself: b from a from b"));
    CHECK(warned(warnings, "things.ini line 10: [c] base: a can't be made"));
    CHECK(warned(warnings, "things.ini line 12: [d] base: no thing called nothing"));
    CHECK(warned(warnings, "things.ini line 15: [e] frames: "));
    CHECK(warned(warnings, "things.ini line 16: [e] flags: "));
    CHECK(warned(warnings, "things.ini line 17: [e] kind: "));
    CHECK(warned(warnings, "things.ini line 18: [e] editor_frame: "));
    CHECK(warned(warnings, "things.ini line 21: [f] kind: "));
    CHECK(warned(warnings, "things.ini line 23: [grunt] base: "));
    CHECK(warned(warnings, "things.ini line 24: [grunt] frames: "));
    CHECK(warned(warnings, "things.ini line 25: [grunt] kind: "));
    CHECK(warned(warnings, "things.ini line 26: [grunt] flags: "));
    CHECK(warned(warnings, "things.ini line 28: [player1] flags: "));
    CHECK(warnings.size() == 16);
    for (const char *never : {"nobase", "Bad Name", "a", "b", "c", "d"})
        CHECK(things.find(never) < 0);
    // What's wrong in a new thing's section leaves it made, as its base.
    CHECK(things.find("e") >= 0 && things.find("f") >= 0);
    if (things.find("e") >= 0) {
        const ThingDef &e = things[things.find("e")];
        CHECK(e.kind == grunt.kind && e.flags == grunt.flags && e.editorFrame == grunt.editorFrame);
        CHECK(things.states()[size_t(e.spawn)].frame == "GRUNT_STAND");
    }
    const ThingDef &now = things[things.find("grunt")];
    CHECK(now.kind == grunt.kind && now.flags == grunt.flags && now.spawn == grunt.spawn);
    CHECK(things[things.find("player1")].flags == ThingCatalog()[things.find("player1")].flags);
}

// The states along a run: the run's first, then each it goes on to until one it's been at or the end.
std::vector<const State *> along(const ThingCatalog &things, int run) {
    std::vector<const State *> out;
    std::vector<int> seen;
    for (int st = run; st >= 0 && std::find(seen.begin(), seen.end(), st) == seen.end();
         st = things.states()[size_t(st)].next) {
        seen.push_back(st);
        out.push_back(&things.states()[size_t(st)]);
    }
    return out;
}

// things.ini gives a thing runs of states of its own, new things and Strata's: each goes where its last says,
// and what went to a run replaced goes to the new one.
void testStatesInData(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[guard]\nbase=grunt\nframes=GUARD\n"
                              "see=guard_run1 4 chase, GUARD_RUN2 4 chase bright, loop\n"
                              "pain=GUARD_OUCH 3 pain, see\n"
                              "melee=GUARD_KICK 6 face, GUARD_KICK2 6 melee, missile\n"
                              "[grunt]\ndeath=GRUNT_POP 5 scream, GRUNT_GONE 5 fall, GRUNT_GONE -1\n"
                              "[brute]\nmissile=BRUTE_AIM 10 face, BRUTE_FIRE 6 missile bright, see\n"
                              "[blinker]\nbase=lamp\nspawn=BLINK_ON 10 bright, BLINK_OFF 10, loop\n"
                              "[drone]\npain=-\n");
    ThingCatalog things;
    const ThingCatalog plain;
    CHECK(things.applyOverrides(tmp / "things.ini").empty());
    const auto &states = things.states();
    const ThingDef &guard = things[things.find("guard")];
    const auto see = along(things, guard.see);
    CHECK(see.size() == 2 && see[0]->frame == "GUARD_RUN1" && see[1]->frame == "GUARD_RUN2");
    CHECK(see.size() == 2 && see[0]->tics == 4 && see[0]->act == Act::kChase && !see[0]->bright && see[1]->bright);
    CHECK(states[size_t(guard.see + 1)].next == guard.see);
    const auto pain = along(things, guard.pain);
    CHECK(pain.size() == 3 && pain[0]->frame == "GUARD_OUCH" && pain[0]->act == Act::kPain && pain[1] == see[0]);
    const auto melee = along(things, guard.melee);
    CHECK(melee.size() >= 3 && melee[1]->act == Act::kMelee && melee[2] == &states[size_t(guard.missile)]);
    // The copied missile run, which went on to the grunt's see, goes on to the guard's new one.
    const auto missile = along(things, guard.missile);
    CHECK(missile.size() == 5 && missile[0]->frame == "GUARD_AIM" && missile[3] == see[0]);
    for (int run : {guard.spawn, guard.see, guard.melee, guard.missile, guard.pain, guard.death})
        for (const State *st : along(things, run))
            CHECK(st >= &states[size_t(guard.firstState)] && st < &states[size_t(guard.firstState + guard.stateCount)]);

    // Strata's grunt gets a death of its own; its corpse, which shared its states, keeps the one it had.
    const auto death = along(things, things[things.find("grunt")].death);
    CHECK(death.size() == 3 && death[2]->tics == -1 && death[2]->next == kNone && death[1]->act == Act::kFall);
    CHECK(states[size_t(things[things.find("dead_grunt")].spawn)].frame == "GRUNT_DEAD");
    // The brute's close attack was its missile: it's the new one too.
    const ThingDef &brute = things[things.find("brute")];
    CHECK(brute.melee == brute.missile && states[size_t(brute.missile)].frame == "BRUTE_AIM");
    CHECK(states[size_t(brute.missile)].tics == 10 && brute.missile != plain[plain.find("brute")].missile);
    const ThingDef &blinker = things[things.find("blinker")];
    CHECK(blinker.editorFrame == "BLINK_ON" && along(things, blinker.spawn).size() == 2);
    CHECK(things[things.find("drone")].pain == kNone);
}

// A run of states that can't be read, or would leave its thing stuck, is left out with a warning naming its line.
void testStatesInDataRefused(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[x]\nbase=grunt\n"                                // 1-2
                              "see=-\nspawn=-\n"                                 // 3-4
                              "pain=GRUNT_A 5 dance\n"                           // 5
                              "melee=GRUNT_A five\n"                             // 6
                              "missile=GRUNT_A 0\n"                              // 7
                              "death=GRUNT_A 5, nowhere\n"                       // 8
                              "pain=, see\n"                                     // 9
                              "melee=GRUNT_A 5 face face\n"                      // 10
                              "[y]\nbase=lamp\nspawn=Y 5 look, loop\n"           // 11-13
                              "[z]\nbase=lamp\nspawn=Z 5, Z2 5, pain\n"          // 14-16
                              "[w]\nbase=lamp\npain=W 5, see\nspawn=W 5, pain\n" // 17-20
                              "[v]\nbase=lamp\nsee=-\nspawn=V 5 bright bright\n" // 21-24
                              "[player1]\nspawn=P 5\n");                         // 25-26
    ThingCatalog things;
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warned(warnings, "things.ini line 3: [x] see: a thing can't be without its see run"));
    CHECK(warned(warnings, "things.ini line 4: [x] spawn: "));
    CHECK(warned(warnings, "things.ini line 5: [x] pain: dance "));
    CHECK(warned(warnings, "things.ini line 6: [x] melee: five "));
    CHECK(warned(warnings, "things.ini line 7: [x] missile: 0 "));
    CHECK(warned(warnings, "things.ini line 8: [x] death: nowhere "));
    CHECK(warned(warnings, "things.ini line 9: [x] pain: "));
    CHECK(warned(warnings, "things.ini line 10: [x] melee: face: a step does one thing"));
    CHECK(warned(warnings, "things.ini line 13: [y] spawn: look "));
    CHECK(warned(warnings, "things.ini line 16: [z] spawn: goes on to a pain run "));
    // The lamp has no see run, so w's pain can't go on to one; then its spawn can't go on to that pain.
    CHECK(warned(warnings, "things.ini line 19: [w] pain: goes on to a see run "));
    CHECK(warned(warnings, "things.ini line 20: [w] spawn: goes on to a pain run "));
    CHECK(warned(warnings, "things.ini line 24: [v] spawn: bright twice"));
    CHECK(warned(warnings, "things.ini line 26: [player1] spawn: a place's states stay as they are"));
    CHECK(warnings.size() == 14);
    const ThingDef &grunt = things[things.find("grunt")];
    for (const char *name : {"x", "y", "z", "w", "v"}) {
        const ThingDef &d = things[things.find(name)];
        const ThingDef &base = name[0] == 'x' ? grunt : things[things.find("lamp")];
        CHECK(d.stateCount == base.stateCount);
        CHECK(things.states()[size_t(d.spawn)].frame == things.states()[size_t(base.spawn)].frame);
        CHECK(d.pain - d.firstState == base.pain - base.firstState || (d.pain < 0 && base.pain < 0));
    }
}

// strata.ini: a lone episode's own title and keys Strata doesn't know survive a save, and a start
// no map can have is refused.
void testProjectFile(const std::filesystem::path &tmp) {
    const auto dir = tmp / "game";
    std::filesystem::create_directories(dir / kMapsFolder);
    write(dir / kProjectFile, "[game]\ntitle=Game\nwebsite=example\n\n[episode1]\ntitle=Part One\nstart=map01\n"
                              "colour=red\n\n[credits]\nmusic=Someone\n");
    Project p;
    CHECK(!Project::load(dir, p));
    CHECK(p.episodes.size() == 1 && p.episodes[0].title == "Part One");
    CHECK(!p.save());
    Project back;
    CHECK(!Project::load(dir, back));
    CHECK(back.episodes.size() == 1 && back.episodes[0].title == "Part One");
    const std::string text = read(dir / kProjectFile);
    CHECK(text.find("website=example") != std::string::npos);
    CHECK(text.find("colour=red") != std::string::npos);
    CHECK(text.find("[credits]\nmusic=Someone") != std::string::npos);
    // Named as the game, it needs no section of its own.
    back.episodes[0].title = "Game";
    CHECK(!back.save());
    CHECK(read(dir / kProjectFile).find("[episode1]\ntitle") == std::string::npos);
    back.episodes[0].start = "map 2";
    CHECK(back.save());
    CHECK(read(dir / kProjectFile).find("map 2") == std::string::npos);

    // A new project isn't written over one that's there.
    const auto made = tmp / "made";
    CHECK(!writeStarterProject(made, true));
    const std::string before = read(made / kProjectFile);
    CHECK(writeStarterProject(made, false));
    CHECK(read(made / kProjectFile) == before);
    // Nor are maps with no project, whatever the case of their names, as they're found in any case.
    const auto loose = tmp / "loose";
    std::filesystem::create_directories(loose / kMapsFolder);
    std::ofstream(loose / kMapsFolder / "MAP01.SMAP") << "mine";
    CHECK(writeStarterProject(loose, false));
    CHECK(read(loose / kMapsFolder / "MAP01.SMAP") == "mine");
}

// Two rooms side by side share their wall as an opening; one inside another is a platform in it.
void testDrawing(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    const int a = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    CHECK(a == 0);
    CHECK(countTwoSided(level) == 0);
    const int b = edit::drawRectangle(level, {256, 64}, {384, 192}, k.style(16), error);
    CHECK(b == 1);
    CHECK(countTwoSided(level) == 1);
    const int c = edit::drawRectangle(level, {64, 64}, {128, 128}, k.style(24), error);
    CHECK(c == 2);
    CHECK(countTwoSided(level) == 5);
    CHECK(level.sectorAt({96, 96}) == c);
    CHECK(level.sectorAt({32, 32}) == a);
    CHECK(level.sectorAt({300, 100}) == b);
    // The step up into b has the lower texture.
    for (const Wall &w : level.walls)
        if (w.twoSided() && (w.front == b || w.back == b))
            CHECK(w.sideFacing(a).lower == k.textures.find("STEP"));
    // A sector crossing walls can't be drawn.
    CHECK(edit::drawSector(level, {{200, 200}, {300, 300}, {200, 300}}, k.style(), error) == kNone);
    CHECK(!error.empty());
    CHECK(edit::drawSector(level, {{0, 0}, {1, 1}}, k.style(), error) == kNone);
}

// Deleting: an inner sector leaves a pillar; a vertex between two walls merges them.
void testDeleting(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int inner = edit::drawRectangle(level, {64, 64}, {128, 128}, k.style(), error);
    edit::deleteSector(level, inner, k.textures.find("SUPPORT"));
    CHECK(level.sectors.size() == 1);
    CHECK(countTwoSided(level) == 0);
    CHECK(level.sectorAt({96, 96}) == kNone);
    CHECK(level.walls.size() == 8);
    // Split a wall, then take the vertex away again.
    const size_t walls = level.walls.size();
    const int v = edit::splitWall(level, 0, (level.start(level.walls[0]) + level.end(level.walls[0])) * 0.5f);
    CHECK(level.walls.size() == walls + 1);
    CHECK(edit::deleteVertex(level, v, error));
    CHECK(level.walls.size() == walls);
    // A solid wall can't go: its sector would be open.
    CHECK(!edit::deleteWall(level, 0, error));
}

// A door is closed, with the door special on its faces; a lift is tagged with the lift special.
void testDoorAndLift(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int door = edit::drawRectangle(level, {256, 96}, {272, 160}, k.style(), error);
    edit::drawRectangle(level, {272, 0}, {528, 256}, k.style(), error);
    edit::makeDoor(level, door, k.textures, 2);
    const Sector &d = level.sectors[size_t(door)];
    CHECK(d.ceilZ == d.floorZ);
    int faces = 0;
    for (int wi : d.walls)
        if (level.walls[size_t(wi)].twoSided()) {
            CHECK(level.walls[size_t(wi)].special == lineSpecialId("door_blue"));
            ++faces;
        }
    CHECK(faces == 2);

    Level lifts;
    edit::drawRectangle(lifts, {0, 0}, {256, 256}, k.style(), error);
    const int lift = edit::drawRectangle(lifts, {64, 64}, {128, 128}, k.style(64), error);
    edit::makeLift(lifts, lift, k.textures);
    CHECK(lifts.sectors[size_t(lift)].tag != 0);
    for (int wi : lifts.sectors[size_t(lift)].walls)
        CHECK(lifts.walls[size_t(wi)].special == lineSpecialId("lift"));
}

// The checks: what stops a map playing, and what's likely a mistake.
void testChecks(const std::filesystem::path &) {
    Kit k;
    Level level;
    auto has = [&](const std::vector<Problem> &problems, const char *text, Problem::Severity sev) {
        return std::any_of(problems.begin(), problems.end(), [&](const Problem &p) {
            return p.severity == sev && p.text.find(text) != std::string::npos;
        });
    };
    level.rebuild();
    auto problems = checkMap(level, k.textures, k.things);
    CHECK(has(problems, "no player start", Problem::Severity::kError));

    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    level.things.push_back({"player1", {128, 128}, 0, thingflag::kAllSkills, 0});
    level.things.push_back({"grunt", {1000, 1000}, 0, thingflag::kAllSkills, 0});
    level.things.push_back({"no_such_thing", {64, 64}, 0, thingflag::kAllSkills, 0});
    level.things.push_back({"grunt", {4, 128}, 0, thingflag::kAllSkills, 0});
    level.walls[0].special = lineSpecialId("door_red");
    level.walls[1].special = lineSpecialId("floor_raise_switch");
    level.walls[1].tag = 9;
    problems = checkMap(level, k.textures, k.things);
    CHECK(!has(problems, "no player start", Problem::Severity::kError));
    CHECK(has(problems, "outside the map", Problem::Severity::kError));
    CHECK(has(problems, "isn't a kind of thing", Problem::Severity::kError));
    CHECK(has(problems, "stuck in a wall", Problem::Severity::kWarning));
    CHECK(has(problems, "red key door but no red keycard", Problem::Severity::kWarning));
    CHECK(has(problems, "tag 9, which no sector has", Problem::Severity::kError));
    CHECK(has(problems, "no exit", Problem::Severity::kWarning));
    // Errors come first.
    CHECK(problems.front().severity == Problem::Severity::kError);

    // The demo's maps have none.
    for (const auto &[name, map] : Demo::build(k.textures).maps)
        CHECK(checkMap(map, k.textures, k.things).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.maps",
           {
               {"round trip", [](const std::filesystem::path &tmp) { testRoundTrip(tmp); }},
               {"bad maps", [](const std::filesystem::path &tmp) { testBadMaps(tmp); }},
               {"unknown texture", [](const std::filesystem::path &tmp) { testUnknownTexture(tmp); }},
               {"drawing", [](const std::filesystem::path &tmp) { testDrawing(tmp); }},
               {"deleting", [](const std::filesystem::path &tmp) { testDeleting(tmp); }},
               {"door and lift", [](const std::filesystem::path &tmp) { testDoorAndLift(tmp); }},
               {"checks", [](const std::filesystem::path &tmp) { testChecks(tmp); }},
               {"drag to the edge", [](const std::filesystem::path &tmp) { testDragToEdge(tmp); }},
               {"many walls", [](const std::filesystem::path &tmp) { testManyWalls(tmp); }},
               {"remove message", [](const std::filesystem::path &tmp) { testRemoveMessage(tmp); }},
               {"new things", [](const std::filesystem::path &tmp) { testNewThings(tmp); }},
               {"new things refused", [](const std::filesystem::path &tmp) { testNewThingsRefused(tmp); }},
               {"states in data", [](const std::filesystem::path &tmp) { testStatesInData(tmp); }},
               {"states in data refused", [](const std::filesystem::path &tmp) { testStatesInDataRefused(tmp); }},
               {"sounds by name", [](const std::filesystem::path &tmp) { testSoundsByName(tmp); }},
               {"weapons in things.ini", [](const std::filesystem::path &tmp) { testWeaponsIni(tmp); }},
               {"things.ini", [](const std::filesystem::path &tmp) { testThingsIni(tmp); }},
               {"project file", [](const std::filesystem::path &tmp) { testProjectFile(tmp); }},
           });
