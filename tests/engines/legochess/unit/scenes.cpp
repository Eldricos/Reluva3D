// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What makes up a scene (texture lists, cameras, sounds), on files built here.

#include "engines/legochess/formats/scene.h"
#include "tests/engines/legochess/unit/bytes.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::legochess;
using legochess_test::Bytes;

void testTextureList() {
    // Two pages, the first with a key colour and an alpha picture; one picture on the second.
    Bytes b;
    b.u32({2, 40, 1}).text("cut", 32).u32({52, 68});
    b.u32({0x01ff8000, 2, 0x00ff8000, 0}).u16({1}).u8({16, 32, 255, 0});
    TextureList list;
    CHECK(!list.parse(b.data) && list.base == 40 && list.name == "cut" && list.pages.size() == 2);
    CHECK(list.pages[0].key && (*list.pages[0].key)[0] == 0xff && (*list.pages[0].key)[1] == 0x80 &&
          list.pages[0].alphaPicture == 2);
    CHECK(!list.pages[1].key && list.tiles[0].width == 256 && list.tiles[0].height == 1 && list.tiles[0].y == 32);
    CHECK(list.pictureName(12) == "cut0012.BMP");
    test::eachDamaged(b.data, 400, [&](const std::vector<uint8_t> &damaged) { (void)list.parse(damaged); });
    b.data[68] = 2; // a page that isn't there
    CHECK(list.parse(b.data));
    CHECK(list.parse({}));
}

void testCapture() {
    Bytes camera;
    camera.u32({1}).f32({640}).u32({0xffffabcb}).f32({1, 2, 3, 4, 5, 6});
    CameraPath path;
    CHECK(!path.parse(camera.data) && path.frames.size() == 1);
    CHECK(path.frames[0].lens == 640 && path.frames[0].roll == -21557 && path.frames[0].target[2] == 6);
    camera.data[0] = 2;
    CHECK(path.parse(camera.data) && path.frames.empty());

    Bytes cues;
    cues.u8({0, 0, 0, 0, 0x14, 3, 200, 0});
    SoundCues sounds;
    CHECK(!sounds.parse(cues.data) && sounds.frames.size() == 2);
    CHECK(sounds.frames[1].action == SoundCues::Action::kLoop && sounds.frames[1].volume == 200);
    cues.data[5] = 9;
    CHECK(sounds.parse(cues.data));
    cues.data.pop_back();
    CHECK(sounds.parse(cues.data));

    Bytes names;
    names.u32({0x13}).text("splash", 35).u32({0x14}).text("oar", 35).u32({0x92}).text("sea", 35);
    SoundNames palette;
    CHECK(!palette.parse(names.data) && palette.sounds.size() == 3);
    CHECK(palette.find(0x13)->folder() == std::string() && palette.find(0x14)->folder() == std::string("hb/"));
    CHECK(palette.find(0x92)->name == "sea" && palette.find(0x92)->folder() == std::string("Ambient/"));
    CHECK(!palette.find(1));
    names.data.pop_back();
    CHECK(palette.parse(names.data));
}

void testObjectList() {
    const std::string text = "Sea\r\n\r\nRaft one\r\nSun";
    const std::vector<std::string> names = parseObjectList({text.begin(), text.end()});
    CHECK(names == std::vector<std::string>({"Sea", "Raft one", "Sun"}));
    CHECK(parseObjectList({}).empty());
}

} // namespace

static const reluva::test::Suite kSuite("legochess.unit.scenes",
                                        {
                                            {"textures", [](const std::filesystem::path &) { testTextureList(); }},
                                            {"capture", [](const std::filesystem::path &) { testCapture(); }},
                                            {"objects", [](const std::filesystem::path &) { testObjectList(); }},
                                        });
