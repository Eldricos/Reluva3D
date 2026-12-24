// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: the game's files found by name, and
// the data viewer's pages.

#include "engines/starfighter/pages/pages.h"

#include "common/events.h"
#include "tests/engines/starfighter/install.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::starfighter;

namespace {

// A 2 x 2 picture, all `red`.
std::string makePicture(int red) {
    test::Bytes out;
    out.byte(0).byte(0).byte(2);
    for (int i = 0; i < 9; ++i)
        out.byte(0);
    out.word(2).word(2).byte(24).byte(0);
    for (int i = 0; i < 4; ++i)
        out.byte(0).byte(0).byte(red);
    return out.data;
}

std::string makeSound() {
    test::Bytes out;
    out.text("RIFF").dword(36 + 200).text("WAVEfmt ").dword(16).word(1).word(1).dword(22050).dword(44100);
    out.word(2).word(16).text("data").dword(200);
    for (int i = 0; i < 100; ++i)
        out.word(i % 2 ? 9000 : -9000);
    return out.data;
}

void writeGame(const std::filesystem::path &dir) {
    const std::vector<uint8_t> ship = test::makePackfile(
        {{"ship.mdl", "MODEL\r\n1.6\r\nModel Hull 0 0 0 0 0 0 0 1 0\r\nship-hull.msh 0 0\r\n"},
         {"ship-hull.msh", test::makeMesh("ship-a.mtl")},
         {"ship-a.mtl", "MATERIAL\r\n1.3\r\nmap M red.tga 0 0 0\r\ndiffuse 9 9 9 1 fixedblend M 1 \r\n"
                        "material false true false false false\r\n"}});
    test::writeFile(
        dir / "game" / "Resource.pak",
        test::makePackfile({{"model\\Ship.pmdl", std::string(ship.begin(), ship.end())},
                            {"model\\broken.pmdl", "Europa"},
                            {"tex\\red.tga", makePicture(250)},
                            {"sfx\\beep.wav", makeSound()},
                            {"mission\\m1.wrl", "CreateInstance { class \"CWing\" name \"a\" position [ 0 0 0 ] }\n"
                                                "CreateInstance { class \"CWaypoint\" name \"b\" position [ 9 9 0 ] }"},
                            {"font\\a.font", "FileType = font\r\nHeight = 4\r\nTexture1 = red.tga\r\n"
                                             "Char65 = 0,0,2,0,0,0,1,1\r\n"},
                            {"script\\a.con", "set a = 1\r\n"}}));
    test::Bytes weapon;
    weapon.nul("LucasArts Class File").dword(0x0200041a).nul("WLaser").nul("WBase").byte(0).byte(0);
    test::writeFile(dir / "game" / "common.pak", test::makePackfile({{"lib\\wlaser.c3po", weapon.data}}));
    test::writeFile(dir / "game" / "english.pak", test::makePackfile({}));
    test::writeFile(dir / "game" / "Streams" / "Dialog" / "Bad.mp3", test::toBytes("no sound"));
}

void testData(const std::filesystem::path &tmp) {
    GameData data;
    CHECK(data.open(tmp / "none"));
    writeGame(tmp);
    CHECK(!data.open(tmp) && data.filesEnding(".pmdl").size() == 2);
    const GameData::File *sound = data.find("bad.MP3");
    std::string text;
    CHECK(sound && sound->packfile == GameData::kOnDisk && !data.readText(*sound, text) && text == "no sound");
    CHECK(data.find("A.con") && !data.readText(*data.find("A.con"), text) && text == "set a = 1\r\n");
    CHECK(!data.find("script\\a.con"));
}

// How many of the part's pixels that show what's chosen are red.
int redPixels(const Surface &screen) {
    int count = 0;
    for (int y = 0; y < kViewH; ++y)
        for (int x = kListW; x < kPageW; ++x) {
            const uint8_t *p = screen.row(y) + size_t(x) * 4;
            count += p[0] > 100 && p[1] < 80 && p[2] < 80 ? 1 : 0;
        }
    return count;
}

void testPages(const std::filesystem::path &tmp) {
    writeGame(tmp);
    GameData data;
    CHECK(!data.open(tmp));
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    const std::vector<std::unique_ptr<Page>> pages = makePages(screen, data, nullptr);
    CHECK(pages.size() == 8);
    const auto page = [&](const std::string &name) -> Page & {
        for (const std::unique_ptr<Page> &p : pages)
            if (p->name() == name) {
                p->activate(0);
                return *p;
            }
        test::fail("no page " + name);
        return *pages[0];
    };
    Page &models = page("Models"); // at the broken one, which only says so
    CHECK(models.count() == 2 && redPixels(screen) == 0);
    models.handleKey(key::kDown, 0);
    CHECK(models.title() == "Star Wars: Starfighter Models: Ship" && redPixels(screen) > 5000);
    models.handleKey('b', 0);
    CHECK(models.title().ends_with("broken") && models.choose("SHIP", 0) && !models.choose("none", 0));
    page("Pictures");
    CHECK(redPixels(screen) == 64); // four times as large
    page("Fonts");
    CHECK(redPixels(screen) == 4);
    Page &sounds = page("Sounds");
    CHECK(sounds.count() == 2);
    page("Classes");
    CHECK(page("Missions").count() == 1 && page("Movies").count() == 0 && page("Texts").count() == 3);
    // Every key on every page, with nothing chosen too.
    for (const std::unique_ptr<Page> &p : pages) {
        p->activate(0);
        for (const uint32_t key :
             {key::kEnd, key::kHome, key::kPageDown, key::kPageUp, key::kLeft, key::kRight, key::kSpace, key::kReturn,
              uint32_t('+'), uint32_t('-'), uint32_t('['), uint32_t('z')})
            p->handleKey(key, 10);
        p->update(500);
        p->deactivate();
    }
}

} // namespace

static const reluva::test::Suite kSuite("starfighter.unit.pages",
                                        {
                                            {"data", [](const std::filesystem::path &tmp) { testData(tmp); }},
                                            {"pages", [](const std::filesystem::path &tmp) { testPages(tmp); }},
                                        });
