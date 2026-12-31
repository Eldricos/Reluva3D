// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The demo's maps are built here with the editor's operations, as a
// person would draw them, rather than kept as files: they then always
// match what the editor makes, and their making is tested with it.

#include "engines/strata/starter/demo.h"

#include "common/fs.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/project.h"
#include "engines/strata/render/renderer.h"
#include "engines/strata/world/specials.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <system_error>

namespace reluva::strata {

namespace {

class Builder {
public:
    Builder(Level &level, TextureSet &textures) : _level(level), _tex(textures) {}

    edit::SectorStyle style(float floorZ, float ceilZ, const char *floorTex, const char *ceilTex, const char *wall,
                            int light) const {
        edit::SectorStyle s;
        s.sector.floorZ = floorZ;
        s.sector.ceilZ = ceilZ;
        s.sector.floorTex = _tex.find(floorTex);
        s.sector.ceilTex = _tex.find(ceilTex);
        s.sector.light = light;
        s.wall = _tex.find(wall);
        s.upper = s.wall;
        s.lower = s.wall;
        return s;
    }

    int room(float x0, float y0, float x1, float y1, const edit::SectorStyle &s) {
        std::string error;
        const int sector = edit::drawRectangle(_level, {x0, y0}, {x1, y1}, s, error);
        if (sector == kNone)
            std::fprintf(stderr, "Strata demo: room at %g,%g: %s\n", double(x0), double(y0), error.c_str());
        return sector;
    }

    int poly(const std::vector<Vec2> &points, const edit::SectorStyle &s) {
        std::string error;
        const int sector = edit::drawSector(_level, points, s, error);
        if (sector == kNone)
            std::fprintf(stderr, "Strata demo: sector: %s\n", error.c_str());
        return sector;
    }

    void thing(const char *type, float x, float y, float angle = 0, uint32_t flags = thingflag::kAllSkills,
               int tag = 0) {
        Thing t;
        t.type = type;
        t.pos = {x, y};
        t.angle = angle;
        t.flags = flags;
        t.tag = tag;
        _level.things.push_back(t);
    }

    // The walls of `sector` facing `other`.
    std::vector<int> wallsBetween(int sector, int other) const {
        std::vector<int> out;
        for (int wi : _level.sectors[size_t(sector)].walls)
            if (_level.walls[size_t(wi)].other(sector) == other)
                out.push_back(wi);
        return out;
    }

    // The solid walls of `sector` whose middle is between x0..x1 and y0..y1.
    std::vector<int> solidWallsIn(int sector, float x0, float y0, float x1, float y1) const {
        std::vector<int> out;
        for (int wi : _level.sectors[size_t(sector)].walls) {
            const Wall &w = _level.walls[size_t(wi)];
            const Vec2 m = (_level.start(w) + _level.end(w)) * 0.5f;
            if (!w.twoSided() && m.x >= x0 && m.x <= x1 && m.y >= y0 && m.y <= y1)
                out.push_back(wi);
        }
        return out;
    }

    // The two-sided walls of `sector`.
    std::vector<int> openings(int sector) const {
        std::vector<int> out;
        for (int wi : _level.sectors[size_t(sector)].walls)
            if (_level.walls[size_t(wi)].twoSided())
                out.push_back(wi);
        return out;
    }

    // A tag no sector has yet.
    int newTag() const {
        int tag = 1;
        for (const Sector &s : _level.sectors)
            tag = std::max(tag, s.tag + 1);
        return tag;
    }

    // A door, made one once the map is done, so that it works from rooms drawn after it too.
    int door(float x0, float y0, float x1, float y1, int key = 0) {
        const int d = room(x0, y0, x1, y1, style(0, 128, "FLOOR_PLATE", "CEIL_METAL", "DOOR_TRACK", 160));
        if (d != kNone)
            _doors.push_back({d, key, nullptr});
        return d;
    }

    // A door that looks like the wall it's in, and isn't on the map.
    int secretDoor(float x0, float y0, float x1, float y1, const char *wall) {
        const int d = room(x0, y0, x1, y1, style(0, 128, "FLOOR_PLATE", "CEIL_METAL", "DOOR_TRACK", 160));
        if (d != kNone)
            _doors.push_back({d, 0, wall});
        return d;
    }

    // Makes the doors: call when every room is drawn.
    void finish() {
        for (const PendingDoor &p : _doors) {
            edit::makeDoor(_level, p.sector, _tex, p.key);
            if (!p.secretWall)
                continue;
            for (int wi : openings(p.sector)) {
                Wall &w = _level.walls[size_t(wi)];
                w.flags |= wallflag::kSecret;
                w.sideFacing(w.other(p.sector)).upper = tex(p.secretWall);
            }
        }
        _doors.clear();
    }

    // A sector whose sides do `special` to whoever walks onto it (a teleporter's to its front's side only).
    int pad(float x0, float y0, float x1, float y1, const edit::SectorStyle &s, const char *special, int tag) {
        const int p = room(x0, y0, x1, y1, s);
        if (p == kNone)
            return p;
        for (int wi : openings(p)) {
            if (_level.walls[size_t(wi)].front == p)
                edit::flipWall(_level, wi);
            _level.walls[size_t(wi)].special = specialNamed(special).value_or(Special());
            _level.walls[size_t(wi)].tag = tag;
        }
        return p;
    }

    // A shallow alcove with a switch on its back wall: its longest solid one, as it's wider than it's deep.
    int switchAlcove(float x0, float y0, float x1, float y1, const char *special, int tag) {
        const int a = room(x0, y0, x1, y1, style(0, 72, "FLOOR_PLATE", "CEIL_METAL", "METAL", 176));
        if (a == kNone)
            return a;
        int back = kNone;
        float longest = -1;
        for (int wi : _level.sectors[size_t(a)].walls) {
            const Wall &w = _level.walls[size_t(wi)];
            const float d = length(_level.end(w) - _level.start(w));
            if (!w.twoSided() && d > longest) {
                longest = d;
                back = wi;
            }
        }
        if (back != kNone) {
            Wall &w = _level.walls[size_t(back)];
            w.frontSide.middle = tex("SWITCH_OFF");
            w.special = specialNamed(special).value_or(Special());
            w.tag = tag;
        }
        return a;
    }

    // A pillar: a hole in the sector it's drawn in, faced with `wall`.
    void pillar(float x0, float y0, float x1, float y1, const char *wall) {
        const int p = room(x0, y0, x1, y1, style(0, 128, "FLOOR_TILE", "CEIL_TILE", wall, 192));
        if (p != kNone)
            edit::deleteSector(_level, p, tex(wall));
    }

    int tex(const char *name) const { return _tex.find(name); }
    Level &level() { return _level; }
    TextureSet &textures() { return _tex; }

private:
    struct PendingDoor {
        int sector;
        int key;
        const char *secretWall; // a secret door's disguise, or null
    };

    Level &_level;
    TextureSet &_tex;
    std::vector<PendingDoor> _doors;
};

constexpr uint32_t kAll = thingflag::kAllSkills;
constexpr uint32_t kNotEasy = thingflag::kMedium | thingflag::kHard;
constexpr uint32_t kHardOnly = thingflag::kHard;

// Arrival: the outpost's upper hall, a corridor, a store, a courtyard
// with a lift to a ledge, and the way down past it; a secret closet.
Level map01(TextureSet &textures) {
    Level level;
    level.info.title = "Arrival";
    level.info.music = "@pulse";
    level.info.sky = "SKY1";
    level.info.next = "map02";
    level.info.par = 90;
    level.info.messages = {
        "OUTPOST STRATA - SECURITY LOG||The outpost stopped answering three days ago. Whatever came up from the "
        "lower levels is still here.||The way down is past the courtyard, north: the switch in the exit room."};
    Builder b(level, textures);

    const int hall = b.room(0, 0, 512, 384, b.style(0, 160, "FLOOR_TILE", "CEIL_TILE", "LAB_STRIPE", 192));
    b.room(64, 224, 192, 352, b.style(24, 160, "CARPET_BLUE", "CEIL_LIGHT", "LAB_TILE", 224));
    b.pillar(352, 160, 416, 224, "SUPPORT");
    b.secretDoor(224, -16, 288, 0, "LAB_STRIPE");
    const int closet = b.room(192, -160, 320, -16, b.style(0, 96, "FLOOR_PLATE", "CEIL_METAL", "METAL", 112));
    level.sectors[size_t(closet)].flags |= sectorflag::kSecret;
    (void)hall;

    b.door(512, 160, 528, 224);
    const int corridor = b.room(528, 160, 1024, 224, b.style(0, 128, "FLOOR_GRATE", "CEIL_METAL", "METAL", 144));
    level.sectors[size_t(corridor)].lightFx = LightFx::kFlicker;
    b.room(1024, 64, 1280, 352, b.style(0, 192, "FLOOR_CONCRETE", "CEIL_METAL", "BRICK_GRAY", 176));
    const int window = b.room(704, 224, 832, 288, b.style(48, 96, "FLOOR_PLATE", "CEIL_METAL", "METAL", 144));
    b.room(640, 288, 1024, 640, b.style(-16, 320, "GRASS", kSkyTexture, "BRICK", 224));
    for (int wi : b.openings(window)) {
        Wall &w = level.walls[size_t(wi)];
        w.frontSide.middle = b.tex("GRATE");
        w.backSide.middle = b.tex("GRATE");
        w.flags |= wallflag::kImpassable;
    }
    b.room(896, 512, 1024, 640, b.style(64, 320, "FLOOR_PLATE", kSkyTexture, "BRICK", 224));
    const int lift = b.room(848, 544, 896, 608, b.style(64, 320, "FLOOR_PLATE", kSkyTexture, "SUPPORT", 224));
    edit::makeLift(level, lift, textures);

    b.door(768, 640, 896, 656);
    b.room(704, 656, 960, 848, b.style(0, 128, "FLOOR_TILE", "CEIL_LIGHT", "TECH", 208));
    b.switchAlcove(800, 848, 864, 864, "exit", 0);

    b.thing("player1", 128, 120, 0);
    b.thing("terminal", 128, 320, 270, kAll, 1);
    b.thing("clip", 300, 300);
    b.thing("stimpack", 460, 40);
    b.thing("lamp", 32, 32);
    b.thing("lamp", 480, 352);
    b.thing("armor_light", 256, -96);
    b.thing("health_bonus", 220, -130);
    b.thing("health_bonus", 292, -130);
    b.thing("grunt", 900, 192, 180);
    b.thing("grunt", 1180, 300, 180);
    b.thing("grunt", 1220, 110, 135, kNotEasy);
    b.thing("crate", 1080, 110);
    b.thing("crate", 1124, 110);
    b.thing("crate", 1230, 300);
    b.thing("scattergun", 1150, 200);
    b.thing("shells", 1250, 160);
    b.thing("grunt", 720, 450, 0);
    b.thing("grunt", 960, 400, 180, kNotEasy);
    b.thing("enforcer", 800, 600, 270, kNotEasy);
    b.thing("barrel", 680, 600);
    b.thing("barrel", 706, 620);
    b.thing("plant", 660, 320);
    b.thing("plant", 1000, 320);
    b.thing("medkit", 670, 360);
    b.thing("backpack", 960, 580);
    b.thing("armor_bonus", 930, 540);
    b.thing("armor_bonus", 990, 540);
    b.thing("crawler", 830, 780, 270, kNotEasy | thingflag::kAmbush);
    b.thing("shells", 740, 690);
    b.thing("lamp", 724, 828);
    b.thing("lamp", 940, 828);
    b.finish();
    return level;
}

// Reactor Depths: a hub around a coolant pit, a balcony up steps with the
// blue keycard, the reactor behind the blue door with the red, a
// teleporter back, and the exit behind the red door; a secret store.
Level map02(TextureSet &textures) {
    Level level;
    level.info.title = "Reactor Depths";
    level.info.music = "@depths";
    level.info.sky = "SKY2";
    level.info.next = "map03";
    level.info.par = 180;
    level.info.messages = {"REACTOR LEVEL - MAINTENANCE NOTE||Blue keycard left on the east balcony. The red one "
                           "is with the reactor crew, past the blue door.||Mind the coolant pit: there's a hazard "
                           "suit in the hub's corner."};
    Builder b(level, textures);

    b.room(0, 0, 384, 384, b.style(0, 128, "FLOOR_PLATE", "CEIL_METAL", "METAL_RUST", 144));
    b.secretDoor(384, 128, 400, 192, "METAL_RUST");
    const int store = b.room(400, 64, 560, 256, b.style(0, 96, "FLOOR_PLATE", "CEIL_METAL", "METAL", 112));
    level.sectors[size_t(store)].flags |= sectorflag::kSecret;
    const int corridor = b.room(160, 384, 224, 768, b.style(0, 112, "FLOOR_GRATE", "CEIL_METAL", "PIPES", 128));
    level.sectors[size_t(corridor)].lightFx = LightFx::kFlicker;
    b.room(0, 768, 512, 1152, b.style(0, 256, "FLOOR_CONCRETE", "CEIL_TILE", "CONCRETE", 176));
    const int pit = b.room(192, 896, 320, 1024, b.style(-24, 256, "SLIME", "CEIL_TILE", "HAZARD", 176));
    level.sectors[size_t(pit)].damage = 10;
    level.sectors[size_t(pit)].lightFx = LightFx::kGlow;

    b.door(512, 896, 528, 1024);
    const int east = b.room(528, 800, 864, 1120, b.style(0, 160, "FLOOR_TILE", "CEIL_LIGHT", "LAB_TILE", 160));
    level.sectors[size_t(east)].lightFx = LightFx::kStrobeSlow;
    b.room(768, 864, 800, 1056, b.style(16, 160, "STEP", "CEIL_LIGHT", "LAB_TILE", 160));
    b.room(800, 864, 832, 1056, b.style(32, 160, "STEP", "CEIL_LIGHT", "LAB_TILE", 160));
    b.room(832, 864, 864, 1056, b.style(48, 160, "STEP", "CEIL_LIGHT", "LAB_TILE", 160));
    b.room(864, 800, 1024, 1120, b.style(64, 192, "FLOOR_PLATE", "CEIL_METAL", "LAB_TILE", 176));

    b.door(192, 1152, 320, 1168, 2);
    b.room(64, 1168, 448, 1552, b.style(0, 320, "FLOOR_PLATE", "CEIL_METAL", "TECH", 128));
    b.pillar(192, 1296, 320, 1424, "COMPUTER");
    const int portal =
        b.pad(352, 1456, 416, 1520, b.style(0, 320, "TELEPORT", "CEIL_METAL", "TECH", 255), "teleport", 1);
    (void)portal;

    b.door(-16, 896, 0, 1024, 1);
    b.room(-384, 832, -16, 1088, b.style(0, 128, "FLOOR_WOOD", "CEIL_TILE", "WOOD", 192));
    b.switchAlcove(-400, 928, -384, 992, "exit", 0);

    b.thing("player1", 192, 96, 90);
    b.thing("terminal", 40, 340, 0, kAll, 1);
    b.thing("clip", 300, 60);
    b.thing("stimpack", 340, 340);
    b.thing("autorifle", 480, 160);
    b.thing("bullet_box", 520, 100);
    b.thing("shield", 520, 220, 0, kAll);
    b.thing("grunt", 190, 700, 270);
    b.thing("suit", 40, 1110);
    b.thing("teleport_dest", 64, 960, 0, kAll, 1);
    b.thing("grunt", 420, 1000, 180);
    b.thing("grunt", 100, 850, 90);
    b.thing("drone", 256, 1100, 270, kNotEasy);
    b.thing("barrel", 460, 800);
    b.thing("barrel", 480, 830);
    b.thing("barrel", 30, 800);
    b.thing("medkit", 560, 830);
    b.thing("grunt", 600, 1050, 0);
    b.thing("crawler", 700, 1000, 180, kNotEasy);
    b.thing("key_blue", 960, 960);
    b.thing("enforcer", 960, 850, 180, kNotEasy);
    b.thing("enforcer", 960, 1070, 180);
    b.thing("shell_box", 990, 1100);
    b.thing("cell", 900, 830);
    b.thing("key_red", 256, 1500);
    b.thing("drone", 120, 1500, 0);
    b.thing("drone", 400, 1250, 180, kNotEasy);
    b.thing("crawler", 400, 1400, 180);
    b.thing("stalker", 120, 1250, 0, kHardOnly);
    b.thing("cell_pack", 100, 1200);
    b.thing("hanging_light", 130, 1360);
    b.thing("hanging_light", 380, 1360);
    b.thing("crawler", -200, 960, 0);
    b.thing("grunt", -300, 860, 0, kNotEasy);
    b.thing("medkit", -340, 1050);
    b.thing("bones", -150, 1060);
    b.finish();
    return level;
}

// Command Spire: an arena under the open sky with the brute in it, a
// trench of fire beyond, and a bridge raised by the switch in the
// arena's west wall, or by the brute's death; the end of the episode.
Level map03(TextureSet &textures) {
    Level level;
    level.info.title = "Command Spire";
    level.info.music = "@siege";
    level.info.sky = "SKY3";
    level.info.par = 150;
    level.info.messages = {"COMMAND SPIRE||What broke the outpost waits in the arena.||Raise the bridge over the "
                           "trench with the switch in the arena's west wall, or by bringing down what waits, "
                           "and get out."};
    Builder b(level, textures);

    b.room(0, 0, 256, 256, b.style(0, 128, "MARBLE", "CEIL_LIGHT", "MARBLE", 192));
    b.secretDoor(-16, 96, 0, 160, "MARBLE");
    const int vault = b.room(-160, 32, -16, 224, b.style(0, 96, "CARPET_RED", "CEIL_LIGHT", "MARBLE", 176));
    level.sectors[size_t(vault)].flags |= sectorflag::kSecret;
    b.room(96, 256, 160, 512, b.style(0, 128, "MARBLE", "CEIL_LIGHT", "MARBLE", 176));
    b.door(96, 512, 160, 528);
    const int arena = b.room(-256, 528, 512, 1056, b.style(0, 384, "DIRT", kSkyTexture, "SANDSTONE", 208));
    b.pillar(-128, 656, -64, 720, "STONE");
    b.pillar(320, 656, 384, 720, "STONE");
    b.pillar(-128, 912, -64, 976, "STONE");
    b.pillar(320, 912, 384, 976, "STONE");
    b.switchAlcove(-272, 768, -256, 832, "floor_raise_switch", 0);

    const auto fire = b.style(-64, 384, "LAVA", kSkyTexture, "SANDSTONE", 255);
    const int west = b.room(-256, 1056, 96, 1120, fire);
    const int bridge = b.room(96, 1056, 160, 1120, b.style(-64, 384, "FLOOR_PLATE", kSkyTexture, "SUPPORT", 208));
    const int east = b.room(160, 1056, 512, 1120, fire);
    for (int s : {west, east}) {
        level.sectors[size_t(s)].damage = 20;
        level.sectors[size_t(s)].lightFx = LightFx::kGlow;
    }
    const int tag = b.newTag();
    level.sectors[size_t(bridge)].tag = tag;
    for (Wall &w : level.walls)
        if (w.special == specialNamed("floor_raise_switch"))
            w.tag = tag;
    // For a player who'd sooner fight than look for the switch; the brute has the bridge's tag too.
    Wall &edge = level.walls[size_t(b.wallsBetween(arena, bridge).at(0))];
    edge.special = {Trigger::kKilled, Action::kFloorRaise};
    edge.tag = tag;
    b.room(-256, 1120, 512, 1376, b.style(0, 384, "STONE", kSkyTexture, "SANDSTONE", 208));
    b.pad(96, 1296, 160, 1360, b.style(0, 384, "TELEPORT", kSkyTexture, "SANDSTONE", 255), "exit_walk", 0);

    b.thing("player1", 128, 64, 90);
    b.thing("terminal", 220, 220, 225, kAll, 1);
    b.thing("launcher", 128, 200);
    b.thing("rocket_box", 60, 200);
    b.thing("cell_pack", 200, 200, 0, kNotEasy);
    b.thing("plasma_gun", 128, 400);
    b.thing("armor_heavy", -88, 128);
    b.thing("adrenaline", -120, 190);
    b.thing("brute", 128, 900, 270, kAll, tag);
    b.thing("grunt", -180, 600, 45);
    b.thing("grunt", 440, 600, 135);
    b.thing("enforcer", -180, 1000, 315, kNotEasy);
    b.thing("enforcer", 440, 1000, 225, kNotEasy);
    b.thing("drone", 0, 1088, 270, kNotEasy);
    b.thing("drone", 300, 1088, 270);
    b.thing("medkit", -220, 560);
    b.thing("medkit", 480, 560);
    b.thing("rocket_ammo", -96, 800);
    b.thing("rocket_ammo", 352, 800);
    b.thing("torch", -240, 1040);
    b.thing("torch", 496, 1040);
    b.thing("column", -96, 1200);
    b.thing("column", 352, 1200);
    b.finish();
    return level;
}

// What a new project's readme says: where everything is, and the editor's main keys.
constexpr const char *kReadme = R"(This folder is a game for Strata, Reluva's engine for first-person
shooters. Add the folder to Reluva's library to play it, or choose
"Start in: Level editor" in its Game Options to change it.

strata.ini   the game's title, author and episodes
maps/        the maps, as .smap text files the editor reads and writes
             and a map's script, if it has one, beside it as a .script
             text file, written in any text editor
textures/    PNG pictures to use on walls, floors and ceilings, by name
sprites/     PNG pictures replacing the built-in monsters and items
sounds/      WAV or OGG sounds replacing the built-in ones, or new ones
music/       MIDI, tracker modules or recordings a map can play
things.ini   changes to the built-in monsters, weapons and items

In the editor:
  1-4        work on vertices, walls, sectors or things
  D, R       draw a sector point by point, or a rectangle
  Ins        add a thing, or split the wall under the mouse
  O, J       make the selected sector a door, or a lift
  Tab        walk the map in 3D; Tab or Esc again to go back
  F5         check the map for mistakes
  F9         play the map; Esc and "Back to the Editor" to return
  Ctrl+S     save; Ctrl+Z and Ctrl+Y undo and redo
  F1         every key
)";

// The launcher's icon: the first map from its player's start, square.
Error writeIcon(const std::filesystem::path &file, const Level &level, const Palette &palette,
                const TextureSet &textures) {
    Camera cam;
    for (const Thing &t : level.things)
        if (t.type == "player1") {
            cam.pos = t.pos;
            cam.angle = radians(t.angle);
        }
    cam.sector = level.sectorAt(cam.pos);
    if (cam.sector != kNone)
        cam.z = level.sectors[size_t(cam.sector)].floorZ + 41;
    Renderer renderer(palette, textures);
    Frame frame;
    frame.create(128, 128);
    renderer.render(level, cam, {}, 0, frame);
    image::Image img;
    img.w = frame.w;
    img.h = frame.h;
    img.rgba.reserve(frame.px.size() * 4);
    for (const uint8_t i : frame.px) {
        const Color c = palette.colors()[i];
        img.rgba.insert(img.rgba.end(), {c.r, c.g, c.b, 255});
    }
    const auto png = image::encodePng(img);
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    return out ? Error::success() : Error::fail("couldn't write " + file.string());
}

} // namespace

Demo Demo::build(TextureSet &textures) {
    Demo demo;
    demo.maps.emplace_back("map01", map01(textures));
    demo.maps.emplace_back("map02", map02(textures));
    demo.maps.emplace_back("map03", map03(textures));
    return demo;
}

Error writeStarterProject(const std::filesystem::path &dir, bool empty) {
    std::error_code ec;
    if (std::filesystem::exists(dir / kProjectFile, ec))
        return Error::fail(dir.string() + " already has a project: a new one goes in a folder of its own");
    for (const auto &entry : std::filesystem::directory_iterator(dir / kMapsFolder, ec))
        if (fs::toLower(entry.path().extension().string()) == kMapExtension) // found in any case, so written over
            return Error::fail(dir.string() + " already has maps: a new project goes in a folder of its own");
    ec.clear();
    std::filesystem::create_directories(dir / kMapsFolder, ec);
    if (ec)
        return Error::fail(dir.string() + ": " + ec.message());
    for (const char *folder : {kTexturesFolder, kSpritesFolder, kSoundsFolder, kMusicFolder})
        std::filesystem::create_directories(dir / folder, ec);
    Palette palette;
    TextureSet textures(palette);
    Project project;
    project.dir = dir;
    if (empty) {
        project.title = "New Strata Game";
        Level level;
        level.info.title = "First Map";
        Builder b(level, textures);
        b.room(0, 0, 512, 512, b.style(0, 128, "FLOOR_TILE", "CEIL_TILE", "STONE", 192));
        b.thing("player1", 256, 256, 90);
        project.episodes.push_back({project.title, "map01"});
        if (Error e = saveMap(project.mapFile("map01"), level, textures))
            return e;
        if (Error e = writeIcon(dir / "icon.png", level, palette, textures))
            return e;
    } else {
        project.title = "Outpost Strata";
        project.author = "The Reluva contributors";
        project.description = "Strata's demo: an outpost overrun, to fight through and to change in the editor.";
        const Demo demo = Demo::build(textures);
        project.episodes.push_back({"Outpost Strata", demo.maps.front().first});
        for (const auto &[name, level] : demo.maps)
            if (Error e = saveMap(project.mapFile(name), level, textures))
                return e;
        if (Error e = writeIcon(dir / "icon.png", demo.maps.front().second, palette, textures))
            return e;
    }
    std::ofstream readme(dir / kReadmeFile, std::ios::binary);
    readme << kReadme;
    if (!readme)
        return Error::fail("couldn't write " + (dir / kReadmeFile).string());
    return project.save();
}

} // namespace reluva::strata
