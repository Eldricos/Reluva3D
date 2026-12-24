// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Starfleet Academy's file readers, on files made up here.
//
//   reluva-tests stacademy.unit.formats

#include "common/bytes.h"
#include "engines/stacademy/formats/dat.h"
#include "engines/stacademy/formats/definitions.h"
#include "engines/stacademy/formats/fonts.h"
#include "engines/stacademy/formats/masks.h"
#include "engines/stacademy/formats/palettes.h"
#include "engines/stacademy/formats/scenes.h"
#include "engines/stacademy/formats/scripts.h"
#include "engines/stacademy/formats/sounds.h"
#include "engines/stacademy/formats/strings.h"
#include "engines/stacademy/formats/systems.h"
#include "engines/stacademy/game/object_model.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stacademy;

namespace {

// Bytes as the game's own files have them, the highest first.
struct Writer {
    std::vector<uint8_t> bytes;
    Writer &u8(int v) {
        bytes.push_back(uint8_t(v));
        return *this;
    }
    Writer &u16(int v) { return u8(v >> 8).u8(v); }
    Writer &u32(uint32_t v) { return u16(int(v >> 16)).u16(int(v & 0xffff)); }
    Writer &f32(float v) {
        uint32_t bits;
        std::memcpy(&bits, &v, sizeof bits);
        return u32(bits);
    }
    Writer &text(const std::string &s) {
        bytes.insert(bytes.end(), s.begin(), s.end());
        return *this;
    }
    // Its length, itself, and what fills it to 4 bytes.
    Writer &counted(const std::string &s) {
        u32(uint32_t(s.size() + 1)).text(s).u8(0);
        while (bytes.size() % 4)
            u8(0);
        return *this;
    }
    Writer &add(const Writer &other) {
        bytes.insert(bytes.end(), other.bytes.begin(), other.bytes.end());
        return *this;
    }
    // An IFF file's or its parts': a name, a length, and the rest.
    Writer &chunk(const std::string &tag, const Writer &body) {
        text(tag).u32(uint32_t(body.bytes.size())).add(body);
        return bytes.size() % 2 ? u8(0) : *this;
    }
};

// Each part of a file cut short is an error, or was all there.
template<typename Read>
void checkCutShort(const std::vector<uint8_t> &whole, Read &&read) {
    for (size_t size = 0; size < whole.size(); ++size) {
        const std::vector<uint8_t> part(whole.begin(), whole.begin() + std::ptrdiff_t(size));
        (void)read(part); // under the sanitizers: nothing past its end is touched
    }
}

void writeFile(const std::filesystem::path &path, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

struct Packed {
    std::string folder;
    std::string name;
    std::vector<uint8_t> stored;
    uint32_t size; // unpacked; 0 for one that isn't packed
};

// An archive of files that are each in a folder of their own.
std::vector<uint8_t> makeDat(const std::vector<Packed> &files) {
    const auto head = [&files](uint32_t first) {
        Writer out;
        out.u32(uint32_t(files.size())).u32(0).u32(0).u32(0);
        for (const Packed &f : files)
            out.u8(int(f.folder.size())).text(f.folder);
        for (const Packed &f : files) {
            out.u32(1).u32(0).u32(0).u32(0).u8(int(f.name.size())).text(f.name);
            const auto stored = uint32_t(f.stored.size());
            out.u32(f.size ? 0x40 : 0x20).u32(first).u32(f.size ? f.size : stored).u32(f.size ? stored : 0);
            first += stored;
        }
        return out;
    };
    Writer out = head(uint32_t(head(0).bytes.size()));
    for (const Packed &f : files)
        out.bytes.insert(out.bytes.end(), f.stored.begin(), f.stored.end());
    return out.bytes;
}

void testDat(const std::filesystem::path &tmp) {
    // "abab" and spaces: two bytes, a copy of them, and one from the window as it starts.
    Writer packed;
    packed.u16(7).u8(3).text("ab").u8(0xee).u8(0xf0).u8(0x00).u8(0x01);
    packed.u16(0x8003).text("end");
    const std::string unpacked = "ababa    end";
    writeFile(tmp / "data.dat", makeDat({{".", "TOP.TXT", {'t', 'o', 'p'}, 0},
                                         {"SHIPS\\ENT", "ENT.SHP", packed.bytes, uint32_t(unpacked.size())},
                                         {"BAD", "BAD.TXT", packed.bytes, 99}}));
    DatArchive archive;
    CHECK(!archive.open(tmp / "data.dat"));
    CHECK((archive.list() == std::vector<std::string>{"TOP.TXT", "SHIPS/ENT/ENT.SHP", "BAD/BAD.TXT"}));
    CHECK(archive.has("ships\\ent\\ent.shp") && !archive.has("ent.shp"));
    std::vector<uint8_t> data;
    CHECK(!archive.read("top.txt", data) && std::string(data.begin(), data.end()) == "top");
    CHECK(!archive.read("ships/ent/ent.shp", data) && std::string(data.begin(), data.end()) == unpacked);
    CHECK(archive.read("bad/bad.txt", data));
    CHECK(archive.read("none", data));
    checkCutShort(packed.bytes, [&](const std::vector<uint8_t> &part) {
        return unpackDat(part.data(), part.size(), unpacked.size(), data);
    });
    writeFile(tmp / "not.dat", {1, 2, 3});
    CHECK(archive.open(tmp / "not.dat"));
    std::vector<uint8_t> cut = makeDat({{".", "TOP.TXT", {'t', 'o', 'p'}, 0}});
    cut.pop_back();
    writeFile(tmp / "cut.dat", cut);
    CHECK(archive.open(tmp / "cut.dat"));
}

void testSound(const std::filesystem::path &) {
    // Four samples of ACM's, all 0, the first two of them kept plain.
    std::vector<uint8_t> acm(14 + 8);
    writeLE32(acm.data(), 0x01032897);
    writeLE32(acm.data() + 4, 4);
    writeLE16(acm.data() + 8, 1);
    writeLE16(acm.data() + 10, 22050);
    writeLE16(acm.data() + 12, 4 << 4);
    audio::Sound sound;
    CHECK(!decodeGameSound(acm.data(), acm.size(), sound));
    CHECK((sound.samples == std::vector<int16_t>{0, 0, 0, 0}));
    Writer file;
    file.text("SFAD").u32(4).u8(5).u8(0).u8(0xff).u8(0xff);
    file.bytes.insert(file.bytes.end(), acm.begin(), acm.end());
    CHECK(!decodeGameSound(file.bytes.data(), file.bytes.size(), sound));
    CHECK((sound.samples == std::vector<int16_t>{5, -1, 0, 0}));
    CHECK(decodeGameSound(file.bytes.data(), 10, sound));
}

void testFonts(const std::filesystem::path &) {
    Writer aaf;
    aaf.text("AAFF").u16(9).u16(1).u16(4).u16(3);
    for (int i = 0; i < 256; ++i)
        aaf.u16(i == 'A' ? 2 : 0).u16(i == 'A' ? 1 : 0).u32(0);
    aaf.u8(0).u8(7);
    Font font;
    CHECK(!readAaf(aaf.bytes.data(), aaf.bytes.size(), font));
    CHECK(font.height == 9 && font.gap == 1 && font.spaceWidth == 4 && font.lineGap == 3);
    CHECK((font.glyphs['A'].coverage == std::vector<uint8_t>{0, 255}));
    CHECK(readAaf(aaf.bytes.data(), aaf.bytes.size() - 1, font));

    // One character of 9 by 2: a byte and a bit to a row.
    std::vector<uint8_t> fon(20 + 8);
    writeLE32(fon.data(), 1);
    writeLE32(fon.data() + 4, 2);
    writeLE32(fon.data() + 8, 1);
    writeLE32(fon.data() + 20, 9);
    fon.insert(fon.end(), {0x80, 0x80, 0x01, 0x00});
    CHECK(!readFon(fon.data(), fon.size(), font));
    const std::vector<uint8_t> &c = font.glyphs[0].coverage;
    CHECK(font.glyphs.size() == 1 && c.size() == 18 && c[0] == 255 && c[1] == 0 && c[8] == 255 && c[9 + 7] == 255);
    CHECK(readFon(fon.data(), fon.size() - 1, font));
}

void testStrings(const std::filesystem::path &) {
    Writer file;
    file.text("SDBA").u32(1).u32(2).u32(20).u32(28).counted("Hi").counted("Captain");
    std::vector<std::string> strings;
    CHECK(!readStrings(file.bytes.data(), file.bytes.size(), strings));
    CHECK((strings == std::vector<std::string>{"Hi", "Captain"}));
    checkCutShort(file.bytes, [&](const std::vector<uint8_t> &part) {
        const Error e = readStrings(part.data(), part.size(), strings);
        CHECK(e);
        return e;
    });
}

void testSystem(const std::filesystem::path &) {
    Writer sun;
    sun.f32(0).f32(0).f32(0).u32(7).counted("planet 9").counted("Sol");
    const auto body = [](const std::string &object, const std::string &name, float x) {
        Writer w;
        w.u32(1).f32(x).f32(2).f32(3).u32(5).counted(object).counted(name);
        for (int i = 0; i < 6; ++i)
            w.f32(float(i));
        return w;
    };
    Writer place;
    for (uint32_t i = 0; i < 9; ++i)
        place.u32(i);
    Writer parts;
    parts.text("SFAS").chunk("NAME", Writer().counted("Sol")).chunk("QSS ", place).chunk("SUN ", sun);
    parts.chunk("PLAN", body("planet 3", "Earth", 100)).chunk("MOON", body("planet 1", "Luna", 110));
    Writer file;
    file.chunk("FORM", parts);
    StarSystem system;
    CHECK(!readSystem(file.bytes.data(), file.bytes.size(), system));
    CHECK(system.name == "Sol" && system.place[8] == 8 && system.bodies.size() == 3);
    if (system.bodies.size() == 3) {
        CHECK(system.bodies[0].kind == SystemBody::Kind::kSun && system.bodies[0].object == "planet 9");
        CHECK(system.bodies[1].name == "Earth" && system.bodies[1].position[0] == 100.0f);
        CHECK(system.bodies[1].movement[5] == 5.0f && system.bodies[1].parent == -1);
        CHECK(system.bodies[2].kind == SystemBody::Kind::kMoon && system.bodies[2].parent == 1);
    }
    checkCutShort(file.bytes,
                  [&](const std::vector<uint8_t> &part) { return readSystem(part.data(), part.size(), system); });
}

// Two procedures: one that calls debug("hi") if a variable of another
// script's holds, and one of another script.
Writer makeScript() {
    const auto table = [](const std::vector<std::string> &texts) {
        Writer entries;
        for (const std::string &s : texts) {
            const size_t size = (s.size() + 2) / 2 * 2; // an even number, NUL and all
            entries.u16(int(size)).text(s);
            for (size_t i = s.size(); i < size; ++i)
                entries.u8(0);
        }
        return Writer().u32(uint32_t(entries.bytes.size())).add(entries).u32(0xffffffff);
    };
    const Writer names = table({"start", "other", "ready"}); // at 6, 14 and 22
    const Writer strings = table({"hi"});                    // at 6
    const auto code = uint32_t(46 + 2 * 24 + names.bytes.size() + strings.bytes.size());
    Writer out;
    out.u16(0x8002).u16(0xc001).u32(18);
    while (out.bytes.size() < 42)
        out.u8(0);
    out.u32(2);
    for (const uint32_t v : {6u, uint32_t(ScriptProcedure::kCritical), 0u, 0u, code, 0u})
        out.u32(v);
    for (const uint32_t v : {14u, uint32_t(ScriptProcedure::kImported), 0u, 0u, 0u, 0u})
        out.u32(v);
    out.add(names).add(strings);
    out.u16(0xc001).u32(code + 28).u16(0x9001).u32(22).u16(0x8014).u16(0x802f);
    out.u16(0x9001).u32(6).u16(0x80e4).u16(0xa001).f32(0.5f);
    out.u16(0xc001).u32(code).u16(0x8004).u16(0x818e);
    return out;
}

void testScript(const std::filesystem::path &) {
    const Writer file = makeScript();
    Script script;
    CHECK(isScript(file.bytes.data(), file.bytes.size()));
    CHECK(!readScript(file.bytes.data(), file.bytes.size(), script));
    CHECK(script.procedures.size() == 2 && script.procedures[0].name == "start" && script.ops.size() == 10);
    std::string text;
    for (const std::string &line : disassemble(script))
        text += line.substr(line.size() > 8 && line[0] == '0' ? 8 : 0) + "\n";
    CHECK(text.find("imported other\n\nprocedure start, critical\n") == 0);
    CHECK(text.find("push ready\nfetch_external\nif\npush \"hi\"\ndebug\npush 0.5\n") != std::string::npos);
    CHECK(text.find("jmp\nop_818e\n") != std::string::npos);
    checkCutShort(file.bytes,
                  [&](const std::vector<uint8_t> &part) { return readScript(part.data(), part.size(), script); });
    const std::string list = "1:Advanced Cruiser\r\n2:Alien Vessel\r\n3:Asteroid Ship\r\n";
    CHECK(!isScript(reinterpret_cast<const uint8_t *>(list.data()), list.size()));
}

void testMask(const std::filesystem::path &) {
    Writer file;
    file.text("MRA0").u32(18).u32(18).u16(4).u16(2);
    file.u32(14).u16(0x8001).u16(1).u8(128).u8(0xaa).u16(0x4002).u16(0x4004);
    file.u16(0); // past the last row
    file.u16(0);
    FilmMask mask;
    CHECK(!readMask(file.bytes.data(), file.bytes.size(), mask));
    CHECK(mask.w == 4 && mask.h == 2 && mask.frames.size() == 1);
    CHECK(mask.frames.size() == 1 && (mask.frames[0] == std::vector<uint8_t>{0, 128, 255, 255, 255, 255, 255, 255}));
    checkCutShort(file.bytes,
                  [&](const std::vector<uint8_t> &part) { return readMask(part.data(), part.size(), mask); });
    file.bytes[file.bytes.size() - 5] = 5; // a row past its end
    CHECK(readMask(file.bytes.data(), file.bytes.size(), mask));
}

void testPalette(const std::filesystem::path &) {
    std::vector<uint8_t> file(768 + 32768);
    file[0] = 255;
    file[3] = 63;
    file[4] = 32;
    std::array<Color, 256> colors;
    CHECK(readPalette(file.data(), file.size(), colors));
    for (const char c : {'C', 'W', 'E', 'N'})
        file.push_back(uint8_t(c));
    CHECK(!readPalette(file.data(), file.size(), colors));
    CHECK(colors[0].r == 255 && colors[1].r == 255 && colors[1].g == 130 && colors[1].b == 0);
}

void testDefinitions(const std::filesystem::path &) {
    const std::string ship =
        "# A ship\r\nName: Bird of Prey\r\nGenerator: Main Power:14500:40 # the largest\r\n\r\n\x1a";
    const auto lines = readObjectDefinition(reinterpret_cast<const uint8_t *>(ship.data()), ship.size());
    CHECK(lines.size() == 2 && lines[0].key == "Name" && lines[0].values[0] == "Bird of Prey");
    CHECK(lines.size() == 2 && (lines[1].values == std::vector<std::string>{"Main Power", "14500", "40"}));
    const std::string screen = "background simcom.gfx\r\nregion go-right 640,352 Room\r\n";
    const auto parts = readScreenDefinition(reinterpret_cast<const uint8_t *>(screen.data()), screen.size());
    CHECK(parts.size() == 2 && parts[1].key == "region" && parts[1].values.size() == 3);
}

// A square of side 2 facing the way it's looked at from, with a picture on it.
Writer makeModel() {
    Writer points;
    for (const auto &p :
         {std::array{-1.0f, 1.0f}, std::array{1.0f, 1.0f}, std::array{1.0f, -1.0f}, std::array{-1.0f, -1.0f}})
        points.f32(p[0]).f32(p[1]).f32(0);
    Writer square;
    square.u16(4).u16(0).u16(1).u16(2).u16(3).u16(1);
    Writer surface;
    surface.text("Hull").u16(0).text("COLR").u16(4).u8(10).u8(20).u8(30).u8(0);
    surface.text("CTEX").u16(18).text("Planar Image Map").u16(0).text("TIMG").u16(14).text("C:\\art\\H.iff").u16(0);
    surface.text("TFLG").u16(2).u16(4).text("TSIZ").u16(12).f32(2).f32(2).f32(2);
    Writer parts;
    parts.text("LWOB").chunk("PNTS", points).chunk("SRFS", Writer().text("Hull").u16(0));
    parts.chunk("POLS", square).chunk("SURF", surface);
    return Writer().chunk("FORM", parts);
}

std::string makeScene() {
    return "LWSC\r\n1\r\n\r\nFirstFrame 1\r\nLastFrame 20\r\nFramesPerSecond 10.0\r\n"
           "AddNullObject Middle\r\nObjectMotion (unnamed)\r\n  9\r\n  2\r\n"
           "  0 0 10 0 0 0 1 1 1\r\n  0 0 0 0 0\r\n  0 0 30 90 0 0 1 1 1\r\n  20 0 0 0 0\r\nEndBehavior 1\r\n"
           "LoadObject D:\\art\\Wing.lwo\r\nObjectMotion (unnamed)\r\n  9\r\n  1\r\n"
           "  5 0 0 0 0 0 2 2 2\r\n  0 0 0 0 0\r\nParentObject 1\r\n"
           "LoadObject D:\\art\\Gone.lwo\r\n\r\nAddLight\r\nLightMotion (unnamed)\r\n";
}

// A picture of 2 by 1, red and green.
std::vector<uint8_t> makePcx() {
    std::vector<uint8_t> out(128);
    out[0] = 10;
    out[1] = 5;
    out[2] = 1;
    out[3] = 8;
    out[8] = 1;
    out[65] = 1;
    out[66] = 2;
    out.insert(out.end(), {0, 1, 12, 255, 0, 0, 0, 255, 0});
    out.resize(out.size() + 762);
    return out;
}

void testScene(const std::filesystem::path &) {
    const std::string text = makeScene();
    Scene scene;
    CHECK(!readScene(reinterpret_cast<const uint8_t *>(text.data()), text.size(), scene));
    CHECK(scene.lastFrame == 20 && scene.framesPerSecond == 10.0f && scene.objects.size() == 3);
    if (scene.objects.size() == 3) {
        CHECK(scene.objects[0].name == "Middle" && scene.objects[0].keys.size() == 2);
        CHECK(scene.objects[0].keys[1].frame == 20 && scene.objects[0].keys[1].angles[0] == 90.0f);
        CHECK(scene.objects[1].parent == 0 && scene.objects[1].keys[0].scale[1] == 2.0f);
    }
    const std::string bad = "LWSC\n1\nLoadObject a\nParentObject 9\n";
    CHECK(readScene(reinterpret_cast<const uint8_t *>(bad.data()), bad.size(), scene));
}

void testObject(const std::filesystem::path &tmp) {
    const std::string scene = makeScene();
    const auto stored = [](std::vector<uint8_t> bytes) { return bytes; };
    writeFile(tmp / "data.dat", makeDat({{"SHIPS\\X\\HIGH", "X_DEF.LWS", stored({scene.begin(), scene.end()}), 0},
                                         {"SHIPS\\X\\HIGH\\OBJ", "WING.LWO", makeModel().bytes, 0},
                                         {"SHIPS\\X\\TEXTURE", "H.PCX", makePcx(), 0}}));
    writeFile(tmp / "cd1" / "MOVIES" / "ONE.MVE", {1});
    writeFile(tmp / "cd1" / "MOVIES" / "ONE.002", {1});
    GameFiles files;
    CHECK(files.open(tmp / "none"));
    CHECK(!files.open(tmp));
    CHECK(files.has("cd1/movies/one.mve") && files.namesOf({".lws", ".lwo"}).size() == 2);
    CHECK(isFilmName("ONE.002") && isFilmName("a/ONE.mve") && !isFilmName("ONE.S02"));

    ObjectModel model;
    CHECK(!loadObjectModel(files, "ships/x/high/x_def.lws", 0, model));
    CHECK(model.triangles.size() == 2 && model.pictures.size() == 1);
    CHECK(model.missing.size() == 1); // Gone.lwo
    if (model.triangles.size() == 2) {
        const ObjectTriangle &t = model.triangles[0];
        CHECK(t.picture == 0 && t.color.g == 20);
        // Its corner at -1, 1 made twice as large, 5 along and 10 away; facing back at us.
        CHECK((t.corners[0].position == std::array<float, 3>{3, 2, 10}));
        CHECK(t.normal[2] == -1.0f);
        CHECK(t.corners[0].texture[0] == 0.0f && t.corners[0].texture[1] == 0.0f);
        CHECK(t.corners[1].texture[0] == 1.0f);
    }
    // At frame 20 what it hangs from has turned right: what was along is towards us.
    CHECK(!loadObjectModel(files, "ships/x/high/x_def.lws", 20, model));
    if (model.triangles.size() == 2) {
        const std::array<float, 3> &p = model.triangles[0].corners[0].position;
        CHECK(std::abs(p[0]) < 0.001f && std::abs(p[1] - 2.0f) < 0.001f && std::abs(p[2] - 27.0f) < 0.001f);
    }
    CHECK(!loadObjectModel(files, "ships/x/high/obj/wing.lwo", 0, model));
    CHECK(model.triangles.size() == 2);
    const std::vector<uint8_t> whole = makeModel().bytes;
    Model part;
    checkCutShort(whole,
                  [&](const std::vector<uint8_t> &bytes) { return readModel(bytes.data(), bytes.size(), part); });
}

} // namespace

static const reluva::test::Suite kSuite("stacademy.unit.formats", {{"dat", testDat},
                                                                   {"sound", testSound},
                                                                   {"fonts", testFonts},
                                                                   {"strings", testStrings},
                                                                   {"system", testSystem},
                                                                   {"script", testScript},
                                                                   {"mask", testMask},
                                                                   {"palette", testPalette},
                                                                   {"definitions", testDefinitions},
                                                                   {"scene", testScene},
                                                                   {"object", testObject}});
