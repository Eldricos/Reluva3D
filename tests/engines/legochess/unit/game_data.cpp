// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The archives, and the game's files found loose and in them, in a game built here.

#include "engines/legochess/formats/game_data.h"
#include "engines/legochess/formats/res_archive.h"
#include "tests/engines/legochess/unit/bytes.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
using namespace reluva;
using namespace reluva::legochess;
using legochess_test::Bytes;

constexpr uint32_t kNone = 0xffffffff;

void write(const fs::path &path, const std::vector<uint8_t> &data) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
}

// An archive of one folder of files.
std::vector<uint8_t> archive(const std::string &folder,
                             const std::vector<std::pair<std::string, std::vector<uint8_t>>> &files) {
    Bytes b;
    b.u32({0});
    std::vector<uint32_t> offsets;
    for (const auto &[name, data] : files) {
        offsets.push_back(uint32_t(b.data.size()));
        b.data.insert(b.data.end(), data.begin(), data.end());
    }
    const auto directory = uint32_t(b.data.size());
    const std::vector<uint8_t> at = Bytes().u32({directory}).data;
    std::copy(at.begin(), at.end(), b.data.begin());
    b.u32({files.empty() ? kNone : uint32_t(20 + folder.size() + 1), kNone, 1, 0, 0}).text(folder, folder.size() + 1);
    for (size_t i = 0; i < files.size(); i++) {
        const auto &[name, data] = files[i];
        const auto end = uint32_t(b.data.size() - directory + 20 + name.size() + 1);
        b.u32({kNone, i + 1 < files.size() ? end : kNone, 0, uint32_t(data.size()), offsets[i]});
        b.text(name, name.size() + 1);
    }
    return b.data;
}

void testArchive(const fs::path &root) {
    const std::vector<uint8_t> file = archive("western", {{"a.cam", {1, 2, 3}}, {"B.msh", {4}}});
    write(root / "western.res", file);
    ResArchive res;
    CHECK(!res.open(root / "western.res"));
    CHECK(res.list() == std::vector<std::string>({"western/a.cam", "western/B.msh"}));
    std::vector<uint8_t> data;
    CHECK(!res.read("western/b.MSH", data) && data == std::vector<uint8_t>({4}));
    CHECK(res.has("western\\a.cam") && res.read("western/c", data) && data.empty());
    CHECK(res.open(root / "none.res"));

    // A name that would be written outside a folder, and a directory in a circle.
    write(root / "bad.res", archive("..", {}));
    CHECK(res.open(root / "bad.res"));
    std::vector<uint8_t> circle = file;
    std::fill_n(circle.begin() + 8 + 4, 4, uint8_t(0)); // the folder's next is itself
    write(root / "bad.res", circle);
    CHECK(res.open(root / "bad.res"));
    test::eachDamaged(file, 200, [&](const std::vector<uint8_t> &damaged) {
        write(root / "bad.res", damaged);
        if (!res.open(root / "bad.res"))
            for (const std::string &name : res.list())
                (void)res.read(name, data);
    });
}

// A 24-bit BMP of two pixels side by side, given as blue, green and red.
std::vector<uint8_t> twoPixels(std::initializer_list<int> colors) {
    Bytes b;
    b.u8({'B', 'M'}).u32({62, 0, 54, 40, 2, 1}).u16({1, 24}).u32({0, 8, 0, 0, 0, 0}).u8(colors).u8({0, 0});
    return b.data;
}

void testGameData(const fs::path &root) {
    // A list of one page numbered 5, white its key, with the picture after it as its alpha.
    Bytes list;
    list.u32({1, 5, 0}).text("tex", 32).u32({52, 60, 0x01ffffff, 1});
    write(root / "western.res", archive("western", {{"king.msh", {}},
                                                    {"kingbored.ani", {}},
                                                    {"queenbored.ani", {}},
                                                    {"queen.msh", {}},
                                                    {"tex.loc", list.data},
                                                    {"tex0000.bmp", twoPixels({255, 255, 255, 30, 20, 10})},
                                                    {"tex0001.bmp", twoPixels({9, 0, 0, 200, 0, 0})}}));
    write(root / "pirates.res", archive("pirates", {}));
    GameData data;
    CHECK(data.open(root)); // an archive missing
    write(root / "tutorial.res", archive("Samples", {}));
    write(root / "sounds" / "hb" / "oar.wav", {1});
    write(root / "sounds" / "sea.wav", {1});
    CHECK(!data.open(root));
    CHECK(data.has("western/KING.msh") && data.has("sounds/hb/oar.wav") && !data.has("king.msh"));
    CHECK(folderOf("a/b/c.x") == "a/b/" && folderOf("c.x").empty() && stemOf("a/c.x") == "a/c" &&
          endingOf("a.b/C.MSH") == ".msh");
    CHECK(data.modelOf("western/queenbored.ani") == "western/queen");

    CHECK(data.soundPath({0x14, "oar"}) == "sounds/hb/oar.wav");
    CHECK(data.soundPath({0x14, "sea"}) == "sounds/sea.wav" && data.soundPath({0x14, "none"}).empty());

    size_t page = 9;
    const TextureList *found = data.findTexture("western/", 5, page);
    CHECK(found && page == 0 && !data.findTexture("western/", 6, page) && !data.findTexture("pirates/", 5, page));
    image::Image picture;
    CHECK(!data.readPage("western/", *found, 0, 0, picture));
    CHECK(picture.rgba == std::vector<uint8_t>({255, 255, 255, 255, 10, 20, 30, 255}));
    CHECK(!data.readPage("western/", *found, 0, FaceSurface::kColorKey, picture));
    CHECK(picture.rgba == std::vector<uint8_t>({255, 255, 255, 0, 10, 20, 30, 255}));
    CHECK(!data.readPage("western/", *found, 0, FaceSurface::kBlended, picture));
    CHECK(picture.rgba == std::vector<uint8_t>({255, 255, 255, 9, 10, 20, 30, 200}));
}

} // namespace

static const reluva::test::Suite kSuite("legochess.unit.game_data", {
                                                                        {"archive", testArchive},
                                                                        {"files", testGameData},
                                                                    });
