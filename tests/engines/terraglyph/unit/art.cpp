// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TerraGlyph's unit tests: the art file, on one built here, and the
// order a room's objects are drawn in.
//
//   reluva-tests terraglyph.unit.art

#include "common/bytes.h"
#include "engines/terraglyph/formats/art.h"
#include "engines/terraglyph/formats/draw_order.h"
#include "engines/terraglyph/formats/objects.h"

#include "tests/support/test.h"

#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::terraglyph;

namespace {

constexpr uint32_t kHeaderBlocks = 64;
constexpr uint32_t kObjects = 258; // past 256, for objects whose keys are alike

void putName(uint8_t *p, const std::string &name) {
    std::memcpy(p, name.c_str(), name.size() + 1);
}

// An object: one animation of two steps, a picture and a blank, a hit
// area, and a 3 by 2 frame with a literal, a run, and a pixel whose high
// byte is F0 written as a run of one.
std::vector<uint8_t> makeObject() {
    std::vector<uint8_t> b(kArtBlock, 0);
    const uint32_t header[9] = {kArtBlock, 1, 0x24, 2, 0x28, 1, 0x30, 1, 0x34};
    for (int i = 0; i < 9; i++)
        writeLE32(&b[i * 4], header[i]);
    writeLE32(&b[0x24], 0x40);
    writeLE32(&b[0x28], 0x60);
    writeLE32(&b[0x2c], 0x70);
    writeLE32(&b[0x30], 0x80);
    writeLE32(&b[0x34], 0x100);

    writeLE32(&b[0x40], 8 + 2 * 12);
    writeLE16(&b[0x44], 2);
    writeLE32(&b[0x4c], 0x80100000);
    writeLE32(&b[0x50], 0x80);
    writeLE32(&b[0x58], 0x80100001);

    writeLE32(&b[0x60], 16);
    writeLE32(&b[0x64], 1);
    writeLE16(&b[0x68], uint16_t(-3));
    writeLE16(&b[0x6a], uint16_t(-4));
    writeLE32(&b[0x6c], 0x100);
    writeLE32(&b[0x70], 8);

    writeLE32(&b[0x80], 32);
    writeLE32(&b[0x84], 4);
    writeLE16(&b[0x8c], 3);
    writeLE16(&b[0x8e], 2);
    const int16_t points[8] = {0, 0, 3, 0, 3, 2, 0, 2};
    for (int i = 0; i < 8; i++)
        writeLE16(&b[0x90 + i * 2], uint16_t(points[i]));

    writeLE16(&b[0x104], 3);
    writeLE16(&b[0x106], 2);
    writeLE32(&b[0x110], 256);
    const uint8_t pixels[] = {0xf8, 0x00, 0xf0, 0x04, 0x07, 0xe0, 0xf0, 0x01, 0xf0, 0x12};
    std::memcpy(&b[0x118], pixels, sizeof pixels);
    writeLE32(&b[0x100], 24 + sizeof pixels + 2);
    return b;
}

// A room 4 by 1, placing one object, its background a run of zeros.
std::vector<uint8_t> makeRoom() {
    std::vector<uint8_t> b(kArtBlock, 0);
    writeLE32(&b[0], kArtBlock);
    writeLE32(&b[8], 0x90000000);
    writeLE16(&b[0x0c], 4);
    writeLE16(&b[0x0e], 1);
    writeLE32(&b[0x80], 0x300);
    writeLE32(&b[0xc0], 1);
    writeLE32(&b[0xc4], 0xd8);
    putName(&b[0xd8], "OBJ_ONE");
    putName(&b[0xd8 + 64], "ANIM_ONEWALKS");
    writeLE16(&b[0xd8 + 132], 10);
    writeLE16(&b[0xd8 + 134], 20);
    writeLE32(&b[0xd8 + 136], 2);
    const uint32_t frame = 0xd8 + 0x94;
    writeLE16(&b[frame + 4], 4);
    writeLE16(&b[frame + 6], 1);
    const uint8_t run[] = {0xf0, 0x04, 0x00, 0x00};
    std::memcpy(&b[frame + 24], run, sizeof run);
    writeLE32(&b[0x300], 16);
    writeLE32(&b[0x30c], frame);
    return b;
}

// The header, the room in block 64 and every object sharing block 65.
// Objects 1 and 257 are named so their animations' keys are alike, and
// 257's name begins with 1's.
std::vector<uint8_t> makeFile() {
    std::vector<uint8_t> out(kHeaderBlocks * kArtBlock, 0);
    size_t p = 0;
    writeLE32(&out[p], 1);
    writeLE32(&out[p + 4], (kHeaderBlocks << 14) | 1);
    p += 8;
    writeLE32(&out[p], kObjects);
    for (uint32_t i = 0; i < kObjects; i++)
        writeLE32(&out[p + 4 + i * 4], ((kHeaderBlocks + 1) << 14) | 1);
    p += 4 + kObjects * 4;
    const std::vector<std::pair<uint32_t, std::string>> names = {
        {0x10000000, "ROOM_TEST"},          {0x20000001, "OBJ_ONE"},         {0x20000101, "OBJ_ONE_B"},
        {0x30100000, "ANIM_ONEWALKS"},      {0x30100000, "ANIM_ONE_BWALKS"}, {0x30100001, "ANIM_ONE_BRUNS"},
        {0x30200000, "ANIM_NOBODYS_WALKS"},
    };
    writeLE32(&out[p], uint32_t(names.size()));
    for (size_t i = 0; i < names.size(); i++) {
        writeLE32(&out[p + 4 + i * 0x44], names[i].first);
        putName(&out[p + 8 + i * 0x44], names[i].second);
    }
    for (const auto &block : {makeRoom(), makeObject()})
        out.insert(out.end(), block.begin(), block.end());
    return out;
}

std::filesystem::path save(const std::filesystem::path &tmp, const std::vector<uint8_t> &bytes) {
    const auto path = tmp / "TGIFILE.ART";
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    return path;
}

void testDirectory(const std::filesystem::path &tmp) {
    ArtFile file;
    CHECK(!file.open(save(tmp, makeFile())));
    CHECK(file.rooms().size() == 1 && file.objects().size() == kObjects);
    CHECK(file.rooms()[0].start == kHeaderBlocks && file.rooms()[0].length == 1);
    CHECK(file.nameOf(ArtKind::kRoom, 0) == "ROOM_TEST");
    CHECK(file.nameOf(ArtKind::kObject, 257) == "OBJ_ONE_B");
    CHECK(file.nameOf(ArtKind::kObject, 2).empty());
    const ArtName *walks = file.find("anim_onewalks");
    CHECK(walks && walks->kind() == ArtKind::kAnimation && walks->ownerLow() == 1 && walks->number() == 0);
}

// Objects 1 and 257 give their animations the same keys: the names say
// whose each is, the longer name winning where both begin it.
void testOwners(const std::filesystem::path &tmp) {
    ArtFile file;
    CHECK(!file.open(save(tmp, makeFile())));
    CHECK(file.ownerOf(*file.find("ANIM_ONEWALKS")) == 1);
    CHECK(file.ownerOf(*file.find("ANIM_ONE_BWALKS")) == 257);
    CHECK(file.ownerOf(*file.find("ANIM_NOBODYS_WALKS")) == -1);
    CHECK(file.animationName(1, 0) == "ANIM_ONEWALKS");
    CHECK(file.animationName(257, 0) == "ANIM_ONE_BWALKS");
    CHECK(file.animationName(257, 1) == "ANIM_ONE_BRUNS");
    CHECK(file.animationName(1, 1).empty());
}

void testObject(const std::filesystem::path &tmp) {
    ArtFile file;
    CHECK(!file.open(save(tmp, makeFile())));
    ArtObject object;
    CHECK(!file.readObject(1, object));
    CHECK(object.animations.size() == 1 && object.animations[0].steps.size() == 2);
    CHECK(object.animations[0].steps[0].cel == 0 && object.animations[0].steps[0].area == 0x80);
    CHECK(object.animations[0].steps[1].cel == 1 && object.animations[0].steps[1].area == 0);
    CHECK(object.cels.size() == 2 && !object.cels[0].blank && object.cels[1].blank);
    CHECK(object.cels[0].x == -3 && object.cels[0].y == -4 && object.cels[0].frame == 0x100);
    CHECK(object.areas.size() == 1 && object.areas[0].width == 3 && object.areas[0].height == 2);
    CHECK(object.areas[0].points.size() == 4);
    CHECK(object.areas[0].points[2].first == 3 && object.areas[0].points[2].second == 2);
    CHECK(file.readObject(kObjects, object));
}

void testFrame(const std::filesystem::path &tmp) {
    ArtFile file;
    CHECK(!file.open(save(tmp, makeFile())));
    ArtObject object;
    CHECK(!file.readObject(0, object));
    ArtFrame frame;
    CHECK(!object.frame(object.frames[0], frame));
    CHECK(frame.width == 3 && frame.height == 2);
    CHECK((frame.pixels == std::vector<uint16_t>{0xf800, 0x07e0, 0x07e0, 0x07e0, 0x07e0, 0xf012}));
    const image::Image img = frame.toImage();
    CHECK(img.pixel(0, 0)[0] == 255 && img.pixel(0, 0)[1] == 0 && img.pixel(0, 0)[3] == 255);
    CHECK(img.pixel(1, 0)[1] == 255 && img.pixel(1, 0)[0] == 0);
    // Pixels running past the block are refused.
    std::vector<uint8_t> bytes = object.data;
    bytes.resize(0x118 + 3);
    CHECK(decodeArtFrame(bytes, 0x100, frame));
}

void testRoom(const std::filesystem::path &tmp) {
    ArtFile file;
    CHECK(!file.open(save(tmp, makeFile())));
    ArtRoom room;
    CHECK(!file.readRoom(0, room));
    CHECK(room.width == 4 && room.height == 1);
    CHECK(room.placements.size() == 1);
    CHECK(room.placements[0].object == "OBJ_ONE" && room.placements[0].animation == "ANIM_ONEWALKS");
    CHECK(room.placements[0].x == 10 && room.placements[0].y == 20 && room.placements[0].layer == 2);
    ArtFrame frame;
    CHECK(!room.backgroundFrame(frame));
    CHECK(frame.width == 4 && (frame.pixels == std::vector<uint16_t>(4, 0)));
    // Pixel 0 is see-through in an object's frame, black in a background.
    CHECK(frame.toImage().pixel(0, 0)[3] == 0);
    CHECK(frame.toImage(false).pixel(0, 0)[3] == 255);
    CHECK(file.readRoom(1, room));
}

void testRefused(const std::filesystem::path &tmp) {
    ArtFile file;
    std::vector<uint8_t> bytes = makeFile();
    bytes.resize(kHeaderBlocks * kArtBlock + kArtBlock); // the objects' block cut off
    CHECK(file.open(save(tmp, bytes)));
    bytes.resize(kArtBlock);
    CHECK(file.open(save(tmp, bytes)));
    CHECK(file.open(tmp / "missing.art"));
}

// Characters by where they stand, behind what the room itself holds;
// equal keys in the file's order, the first in front.
void testDrawOrder() {
    ObjectIni ini;
    ini.load("[OBJ_EXIT]\nID=exitobject\n"
             "[OBJ_HOT]\nID=clickableobject\nlayer=1\npriority=5\n"
             "[OBJ_DEEP]\nID=clickableobject\nlayer=0\npriority=-200000\n");
    std::vector<ArtPlacement> placed = {
        {"OBJ_FRED_A", "", 40, 320, 0}, {"OBJ_SCOOBY", "", 280, 330, 0}, {"OBJ_OVERLAY", "", 0, 0, 0},
        {"OBJ_EXIT", "", 0, 0, 0},      {"OBJ_HOT", "", 0, 0, 0},        {"OBJ_DEEP", "", 0, 0, 0},
        {"OBJ_TABLE", "", 0, 0, 0},
    };
    CHECK(drawSlot("ROOM_X", placed[0], ini).key == 120 && drawSlot("ROOM_X", placed[0], ini).inBackground);
    CHECK(!drawSlot("ROOM_X", placed[4], ini).inBackground && drawSlot("ROOM_X", placed[4], ini).key == 5);
    const std::vector<size_t> expected = {5, kBackgroundPicture, 3, 0, 1, 6, 2, 4};
    CHECK(drawOrder("ROOM_X", placed, ini) == expected);

    // A room's own code: the maze's fountain stays behind the gang.
    const ArtPlacement water{"OBJ_P23_MAZE_CENTER_WATER", "", 0, 0, 0};
    CHECK(!drawSlot("ROOM_X", water, ini).inBackground);
    CHECK(drawSlot("ROOM_P23_Maze_Center", water, ini).inBackground);
    CHECK(drawSlot("ROOM_P23_Maze_Center", water, ini).key == -1500);
    // Brad's armour over his body, its pieces stacked by their numbers:
    // the third in front, the first second from the back.
    const ArtPlacement body{"OBJ_BRADARMOR_BODY", "", 0, 0, 0};
    const ArtPlacement third{"OBJ_BRADARMOR_MED", "ANIM_BRADARMOR_MED3", 264, 187, 0};
    const ArtPlacement first{"OBJ_BRADARMOR_MED", "ANIM_BRADARMOR_MED1", 347, 219, 0};
    CHECK(drawSlot("ROOM_Brad_SPOOKIER", first, ini).key > drawSlot("ROOM_Brad_SPOOKIER", body, ini).key);
    CHECK(drawSlot("ROOM_Brad_SPOOKIER", third, ini).key == 8);
    CHECK(drawSlot("ROOM_Brad_SPOOKIER", first, ini).key == 2);
}

} // namespace

static const reluva::test::Suite kSuite("terraglyph.unit.art",
                                        {
                                            {"directory", [](const std::filesystem::path &tmp) { testDirectory(tmp); }},
                                            {"owners", [](const std::filesystem::path &tmp) { testOwners(tmp); }},
                                            {"object", [](const std::filesystem::path &tmp) { testObject(tmp); }},
                                            {"frame", [](const std::filesystem::path &tmp) { testFrame(tmp); }},
                                            {"room", [](const std::filesystem::path &tmp) { testRoom(tmp); }},
                                            {"refused", [](const std::filesystem::path &tmp) { testRefused(tmp); }},
                                            {"draw order", [](const std::filesystem::path &) { testDrawOrder(); }},
                                        });
