// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episodes 1 to 3's files (src/engines/keen/vorticons/), all made here.
//
//   reluva-tests keen.unit.vorticons

#include "common/stream.h"
#include "engines/keen/dos_screen.h"
#include "engines/keen/rlew.h"
#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/lzw.h"
#include "engines/keen/vorticons/screen.h"
#include "engines/keen/vorticons/text.h"
#include "tests/engines/keen/fake_data.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::keen;
using keen::test::Bytes;

namespace {

void testRlew() {
    std::vector<uint16_t> words;
    size_t used = 0;
    const Bytes packed = keen::test::fromWords({7, 0xfefe, 3, 9, 8, 0xfefe, 1, 0xfefe, 99});
    CHECK(!unpackRlew(packed, 0xfefe, 6, words, used));
    CHECK((words == std::vector<uint16_t>{7, 9, 9, 9, 8, 0xfefe}));
    CHECK(used == packed.size() - 2);
    CHECK(unpackRlew(packed, 0xfefe, 3, words, used)); // the run doesn't fit
    CHECK(unpackRlew(packed, 0xfefe, 20, words, used));
    CHECK(unpackRlew(std::span(packed).first(6), 0xfefe, 6, words, used));
}

void testLzw() {
    // "ABABABA" by hand: A, B, then 258 (AB), then 260 (ABA) as it's being made. 9 bits each.
    const Bytes known = {7, 0, 0, 0, 12, 0, 0x20, 0x90, 0xa0, 0x50, 0x40};
    Bytes out;
    CHECK(!vorticons::unpackLzw(known, out));
    CHECK(out == keen::test::fromText("ABABABA"));
    // Long enough for the codes to grow to their longest, and stay there.
    Bytes bytes;
    for (size_t i = 0; i < 10000; ++i)
        bytes.push_back(uint8_t(i * i >> 3));
    const Bytes packed = keen::test::packLzw(bytes);
    CHECK(!vorticons::unpackLzw(packed, out));
    CHECK(out == bytes);
    CHECK(vorticons::unpackLzw(std::span(packed).first(packed.size() - 3), out));
    CHECK(vorticons::unpackLzw({}, out));
    for (const Bytes &wrong : {Bytes{7, 0, 0, 0, 8, 0, 0}, Bytes{7, 0, 0, 0, 17, 0, 0}, Bytes{7, 0, 0, 0xff, 12, 0, 0},
                               Bytes{7, 0, 0, 0, 12, 0, 0x81, 0, 0}, Bytes{7, 0, 0, 0, 12, 0, 0x80, 0x80, 0, 0}})
        CHECK(vorticons::unpackLzw(wrong, out));
}

void testLevel() {
    const std::vector<uint16_t> tiles = {1, 1, 1, 1, 1, 1, 9, 0xfefe, 2};
    const std::vector<uint16_t> objects = {0, 0, 0, 255, 0, 0, 0, 0, 3};
    const Bytes file = keen::test::makeLevel(3, tiles, objects);
    vorticons::Level level;
    CHECK(!vorticons::readLevel(file, level));
    CHECK(level.width == 3 && level.height == 3);
    CHECK(level.tiles == tiles && level.objects == objects);
    Bytes longer = file;
    longer.push_back(0);
    CHECK(vorticons::readLevel(longer, level));
    CHECK(vorticons::readLevel(std::span(file).first(file.size() - 2), level));
    CHECK(vorticons::readLevel({}, level));
}

void testScreen() {
    Bytes file;
    keen::test::add32(file, 32000);
    for (int plane = 0; plane < 4; ++plane) {
        keen::test::add(file, {0x81, uint8_t(plane == 1 ? 0x80 : 0), 0xff});
        for (int left = 7998; left > 0; left -= 129)
            keen::test::add(file, {126, 0});
    }
    Picture picture;
    // The runs go past each plane's end here, so the next plane isn't where it should be: they're all one.
    CHECK(!vorticons::readScreen(file, picture));
    CHECK(picture.width == 320 && picture.height == 200 && picture.pixels.size() == 64000);
    CHECK(picture.at(7, 0) == 0 && (picture.at(8, 0) & 1) == 1);
    Bytes spare = file;
    spare.resize(file.size() + 28);
    CHECK(!vorticons::readScreen(spare, picture));
    spare.resize(file.size() + 400);
    CHECK(vorticons::readScreen(spare, picture));
    CHECK(vorticons::readScreen(std::span(file).first(200), picture));
    CHECK(vorticons::readScreen({}, picture));
}

std::string joined(const std::vector<vorticons::TextLine> &lines) {
    std::string all;
    for (const auto &line : lines)
        all += (line.highlight ? "[" : "(") + line.text + (line.highlight ? "]" : ")");
    return all;
}

void testText() {
    const auto layOut = [](const std::string &text) {
        return joined(vorticons::layOutText(keen::test::fromText(text), 10));
    };
    CHECK(layOut("One two\r\nthree 4\x1a rest") == "(One two)(three 4)");
    // An end just past the last column isn't noticed: the line's broken before it.
    CHECK(layOut("Three four\r\n\r\nfive\x1a") == "(Three)(four)()(five)");
    CHECK(layOut("~Heading\r\n\r\nText\x1a") == "[Heading]()(Text)");
    CHECK(layOut("Stays\x1f\nhere\x1a") == "(Stays)(here)");
    CHECK(layOut("Unbreakableword\x1a") == "(Unbreakabl)(eword)");
    CHECK(layOut("") == "()");
    CHECK(vorticons::textSize(keen::test::fromText("abc\x1a"
                                                   "def")) == 4);
    CHECK(vorticons::textSize(keen::test::fromText("abc")) == 0);
}

void testSounds() {
    Bytes data = keen::test::fromText(std::string("SND\0", 4));
    keen::test::add16(data, 48 + 6);
    keen::test::add16(data, 2);
    keen::test::addName(data, "", 8);
    keen::test::add(data, {48, 0, 30, 8});
    keen::test::addName(data, "BEEP", 12);
    keen::test::add(data, {52, 0, 5, 8});
    keen::test::addName(data, "__UnNamed__", 12);
    for (const int note : {1000, 0xffff, 0xffff, 1234})
        keen::test::add16(data, note);
    std::vector<vorticons::SoundEffect> sounds;
    CHECK(!vorticons::readSounds(data, sounds));
    CHECK(sounds.size() == 1 && sounds[0].name == "BEEP" && sounds[0].priority == 30);
    CHECK(sounds[0].divisors == std::vector<uint16_t>{1000});
    // One note is a step of 8192 clocks long.
    CHECK(vorticons::toSound(sounds[0]).samples.size() == size_t(8192 * 44100LL / 1193182));
    CHECK(vorticons::readSounds(std::span(data).first(50), sounds));
    data[16] = 53; // where no end follows
    data[52] = 0;
    CHECK(vorticons::readSounds(data, sounds));
}

void testLoad(const std::filesystem::path &tmp) {
    for (int episode = 1; episode <= 3; ++episode) {
        const std::filesystem::path dir = tmp / std::to_string(episode);
        keen::test::makeVorticons(dir, episode);
        vorticons::Data data;
        const Error err = vorticons::load(dir, episode, data);
        if (err)
            reluva::test::fail(err.message);
        CHECK(data.graphics.glyphs.size() == 256 && data.graphics.tiles.size() == 8);
        CHECK(data.graphics.glyphs[65].pixels == keen::test::makePicture(8, 8, 65).pixels);
        CHECK(data.graphics.tiles[7].pixels == keen::test::makePicture(16, 16, 7).pixels);
        CHECK(data.graphics.pictures.size() == 2 && data.graphics.pictures[1].name == "PIC40");
        CHECK(data.graphics.pictures[1].picture.pixels == keen::test::makePicture(40, 10, 40).pixels);
        CHECK(data.graphics.sprites.size() == 2);
        const vorticons::Sprite &sprite = data.graphics.sprites[1];
        CHECK(sprite.name == "TALL24" && sprite.left == 1 && sprite.top == 2 && sprite.right == 14);
        CHECK(sprite.picture.pixels == keen::test::makePicture(16, 24, 24, true).pixels);
        CHECK(data.levels.size() == 19 && data.levels[18].name == "LEVEL90");
        CHECK(data.screens.size() == (episode == 1 ? 3 : 1));
        CHECK(data.sounds.size() == 2 && data.sounds[0].divisors.size() == 20);
        CHECK(data.texts.size() == 4 && data.texts[0].bytes.back() == 0x1a);
        const vorticons::TileInfo &tile = data.program.tiles()[4];
        CHECK(tile.frames == 1 && tile.behaviour == 4 && tile.top == 3 && tile.left == 0);
        CHECK(dosRow(data.program.exitScreen(), 0) == std::string(80, 'V'));
        CHECK(vorticons::load(dir, 4, data));
    }
}

// Every file cut short, or full of something else: an error that names it, or something read, and no crash.
void testDamaged(const std::filesystem::path &tmp) {
    keen::test::makeVorticons(tmp, 1);
    vorticons::Data data;
    for (const char *name : {"KEEN1.EXE", "EGAHEAD.CK1", "EGALATCH.CK1", "EGASPRIT.CK1", "LEVEL80.CK1", "FINALE.CK1",
                             "SOUNDS.CK1", "HELPTEXT.CK1"}) {
        Bytes whole;
        CHECK(readFile(tmp / name, whole));
        for (const size_t part : {0, 1, 2, 3}) {
            reluva::test::writeFile(tmp / name,
                                    Bytes(whole.begin(), whole.begin() + ptrdiff_t(whole.size() * part / 4)));
            const Error err = vorticons::load(tmp, 1, data);
            CHECK(err.message.find(std::string(name).substr(0, 5)) != std::string::npos);
        }
        for (size_t at = 0; at < 48 && at < whole.size(); ++at) {
            Bytes changed = whole;
            changed[at] = uint8_t(~changed[at]);
            reluva::test::writeFile(tmp / name, changed);
            (void)vorticons::load(tmp, 1, data);
        }
        std::filesystem::remove(tmp / name);
        CHECK(vorticons::load(tmp, 1, data).message == std::string(name) + " is missing");
        reluva::test::writeFile(tmp / name, whole);
    }
    CHECK(!vorticons::load(tmp, 1, data));
}

} // namespace

static const reluva::test::Suite
    kSuite("keen.unit.vorticons", {
                                      {"runs of words", [](const std::filesystem::path &) { testRlew(); }},
                                      {"packed graphics", [](const std::filesystem::path &) { testLzw(); }},
                                      {"a level", [](const std::filesystem::path &) { testLevel(); }},
                                      {"a full screen", [](const std::filesystem::path &) { testScreen(); }},
                                      {"lines of text", [](const std::filesystem::path &) { testText(); }},
                                      {"sounds", [](const std::filesystem::path &) { testSounds(); }},
                                      {"whole games", [](const std::filesystem::path &tmp) { testLoad(tmp); }},
                                      {"damaged files", [](const std::filesystem::path &tmp) { testDamaged(tmp); }},
                                  });
