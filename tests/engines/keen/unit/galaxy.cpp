// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episodes 4 and 5's files (src/engines/keen/galaxy/), all made here.
//
//   reluva-tests keen.unit.galaxy

#include "audio/pc_speaker.h"
#include "common/bytes.h"
#include "common/stream.h"
#include "engines/keen/dos_screen.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/text.h"
#include "tests/engines/keen/fake_data.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::keen;
using keen::test::Bytes;

namespace {

void testDictionary() {
    // A is 0, B is 10 and C is 11, from the bottom bit of each byte up.
    Bytes data(galaxy::Dictionary::kBytes);
    writeLE16(&data[254 * 4], 'A');
    writeLE16(&data[254 * 4 + 2], 256 + 253);
    writeLE16(&data[253 * 4], 'B');
    writeLE16(&data[253 * 4 + 2], 'C');
    galaxy::Dictionary dictionary;
    CHECK(!dictionary.load(data));
    Bytes out;
    CHECK(dictionary.unpack(Bytes{0x1a, 0xff}, 4, out) == 1);
    CHECK(out == keen::test::fromText("ABCA"));
    CHECK(dictionary.unpack(Bytes{0x1a}, 7, out) == 0);
    CHECK(dictionary.unpack(Bytes{0xff}, 4, out) == 1);
    CHECK(out == keen::test::fromText("CCCC"));
    CHECK(dictionary.load(std::span(data).first(100)));
    writeLE16(&data[253 * 4], 256 + 254); // round and round
    CHECK(dictionary.load(data));
}

void testCarmack() {
    Bytes out;
    // Words 1 2 3; two from 2 back; one from the second on; a7ffh and a805h as themselves.
    const Bytes packed = {16, 0, 1, 0, 2, 0, 3, 0, 2, 0xa7, 2, 1, 0xa8, 1, 0, 0, 0xa7, 0xff, 0, 0xa8, 5};
    CHECK(!galaxy::uncarmack(packed, out));
    CHECK(out == keen::test::fromWords({1, 2, 3, 2, 3, 2, 0xa7ff, 0xa805}));
    CHECK(galaxy::uncarmack(std::span(packed).first(packed.size() - 1), out));
    CHECK(galaxy::uncarmack(Bytes{4, 0, 1, 0, 1, 0xa7, 2}, out));    // from before the start
    CHECK(galaxy::uncarmack(Bytes{4, 0, 1, 0, 1, 0xa8, 1, 0}, out)); // from what isn't there yet
    CHECK(galaxy::uncarmack(Bytes{4, 0, 1, 0, 9, 0xa7, 1}, out));    // too many
    CHECK(galaxy::uncarmack({}, out));
}

void testLetters() {
    Bytes chunk;
    for (const int word : {2, 8, 8, 14, 3, 5, 0xffff, 0, 2, 0xffff})
        keen::test::add16(chunk, word);
    Picture picture;
    CHECK(!galaxy::readLetters(chunk, picture));
    CHECK(picture.width == 8 && picture.height == 2);
    CHECK((picture.pixels == std::vector<uint8_t>{0, 0, 0, 15, 15, 15, 15, 15, 15, 15, 0, 0, 0, 0, 0, 0}));
    chunk[8] = 9; // a run past the edge
    CHECK(galaxy::readLetters(chunk, picture));
    CHECK(galaxy::readLetters(std::span(chunk).first(12), picture));
}

void testDemo() {
    galaxy::Demo demo;
    CHECK(!galaxy::readDemo(Bytes{3, 0, 4, 0, 10, 2, 20, 0x15, 1, 1}, demo));
    CHECK(demo.level == 3 && demo.keys.size() == 2);
    CHECK(demo.keys[1].steps == 20 && demo.keys[1].held == 0x15);
    CHECK(galaxy::readDemo(Bytes{3, 0, 4, 0, 10, 2}, demo));
    CHECK(galaxy::readDemo(Bytes{3}, demo));

    demo = {.level = 2, .keys = {}};
    for (int i = 0; i < 300; ++i)
        demo.add(5);
    demo.add(9);
    CHECK((galaxy::packDemo(demo) == Bytes{2, 0, 6, 0, 255, 5, 45, 5, 1, 9}));
}

// A font whose letters are all 6 wide, and one picture 40 by 30.
galaxy::Graphics makeGraphics() {
    galaxy::Graphics graphics;
    galaxy::Font font;
    font.height = 10;
    for (auto &glyph : font.glyphs)
        glyph = {6, std::vector<uint8_t>(60, 1)};
    graphics.fonts.push_back(font);
    graphics.pictures.push_back(keen::test::makePicture(40, 30, 0));
    return graphics;
}

void testPages() {
    const galaxy::Graphics graphics = makeGraphics();
    const auto layOut = [&](const std::string &text, std::vector<galaxy::TextPage> &pages) {
        return galaxy::layOutText(keen::test::fromText(text), graphics, pages);
    };
    std::vector<galaxy::TextPage> pages;
    CHECK(!layOut("^P\nab  cd\n^C1ef\n^P\n^E", pages));
    CHECK(pages.size() == 2 && pages[0].words.size() == 3 && pages[1].words.empty());
    const auto &words = pages[0].words;
    CHECK(words[0].x == 10 && words[0].y == 10 && words[0].color == 14 && words[0].text == "ab");
    CHECK(words[1].x == 10 + 12 + 14 && words[1].y == 10); // two spaces of 7
    CHECK(words[2].x == 10 && words[2].y == 20 && words[2].color == 1);

    // A picture on the left moves the words beside it over, and one on the right cuts them short.
    CHECK(!layOut("^P\n^G10,8,6\nab\nc\nd\ne\n^E", pages));
    CHECK(pages[0].images.size() == 1 && pages[0].images[0].picture == 0);
    CHECK(pages[0].words[0].x == 8 + 40 + 8 && pages[0].words[2].x == 56 && pages[0].words[3].x == 56);
    CHECK(!layOut("^P\n^G10,200,6\n" + std::string(20, 'x') + " " + std::string(20, 'y') + "\n^E", pages));
    CHECK(pages[0].words[1].x == 10 && pages[0].words[1].y == 20);

    // Places, bars and pictures that come later.
    CHECK(!layOut("^p\n^L 57,99\nx\n^B 1,2,3,4\n^T5,17,6,70\n^E", pages));
    CHECK(pages[0].words[0].x == 99 && pages[0].words[0].y == 50);
    CHECK(pages[0].bars[0].y == 1 && pages[0].bars[0].x == 2 && pages[0].bars[0].width == 3);
    CHECK(pages[0].images[0].x == 16 && pages[0].images[0].ticks == 70);

    using enum galaxy::TextPage::Part;
    CHECK(pages[0].order == std::vector({kWord, kBar, kImage}));

    // What doesn't fit on 18 lines is left out.
    CHECK(!layOut("^P\n" + std::string(25, '\n') + "gone\n^P\nseen\n^E", pages));
    CHECK(pages.size() == 2 && pages[0].words.empty() && pages[1].words.size() == 1);

    CHECK(layOut("no page", pages));
    CHECK(layOut("^P\nno end", pages));
    CHECK(layOut("^P\n^G1,1,99\n^E", pages));
    CHECK(layOut("^P\n" + std::string(90, 'w') + "\n^E", pages));

    CHECK(!layOut("^P\n^G10,8,6\nab\n^E", pages));
    const Picture drawn = galaxy::drawPage(pages[0], graphics, 1000);
    CHECK(drawn.width == 320 && drawn.height == 200);
    CHECK(drawn.at(0, 0) == galaxy::kPageColor && drawn.at(9, 10) == 1 && drawn.at(56, 10) == 14);
    CHECK(galaxy::drawPage(pages[0], graphics, 1000, true, 1).at(56, 10) == galaxy::kPageColor);
    // A bar clears only what was there before it.
    CHECK(!layOut("^P\nab\n^B 10,10,20,10\n^L 10,30\nab\n^E", pages));
    const Picture cleared = galaxy::drawPage(pages[0], graphics, 1000);
    CHECK(cleared.at(10, 10) == galaxy::kPageColor && cleared.at(30, 10) == 14);
}

void testSong() {
    const auto song = std::make_shared<galaxy::Song>();
    song->writes = {{0x23, 0x21, 0},  {0x63, 0xf0, 0},  {0xa0, 0x80, 0},
                    {0xb0, 0x31, 30}, {0xb0, 0x11, 20}, {0xb0, 0x11, 500}};
    CHECK(galaxy::songTicks(*song) == 51); // without the wait after the last write
    constexpr int kRate = 22050;
    galaxy::SongStream twice(song, kRate, 2);
    std::vector<int16_t> all;
    std::vector<int16_t> part(1000);
    while (!twice.ended()) {
        const int read = twice.read(part.data(), int(part.size()));
        all.insert(all.end(), part.begin(), part.begin() + read);
    }
    // It ends as its last tick begins.
    const auto ticks = [](int count) {
        return int(int64_t(count) * galaxy::kSongClocks * kRate / audio::kPcTimerClock);
    };
    CHECK(std::abs(int(all.size()) - ticks(101)) <= 2);
    CHECK(std::any_of(all.begin(), all.end(), [](int16_t s) { return s > 1000; }));
    CHECK(twice.read(part.data(), 10) == 0);
}

void testSounds() {
    galaxy::SpeakerSound speaker{1, {20, 20, 0, 30, 255}};
    const audio::Sound beep = galaxy::toSound(speaker, 44100);
    // The last note isn't heard.
    CHECK(beep.samples.size() == size_t(4LL * galaxy::kSoundClocks * 44100 / audio::kPcTimerClock));
    CHECK(*std::max_element(beep.samples.begin(), beep.samples.end()) > 4000);
    galaxy::AdLibSound note;
    note.instrument = {0x21, 0x21, 0x3f, 0, 0xf0, 0xf0, 0x7f, 0x7f, 0, 0};
    note.block = 4;
    note.notes.assign(20, 0x80);
    const audio::Sound tone = galaxy::toSound(note, 44100);
    CHECK(tone.samples.size() > size_t(19LL * galaxy::kSoundClocks * 44100 / audio::kPcTimerClock));
    CHECK(*std::max_element(tone.samples.begin(), tone.samples.end()) > 1000);
    CHECK(galaxy::toSound(galaxy::SpeakerSound{}, 44100).samples.empty());
}

void testLoad(const std::filesystem::path &tmp) {
    for (int episode = 4; episode <= 5; ++episode) {
        const std::filesystem::path dir = tmp / std::to_string(episode);
        keen::test::makeGalaxy(dir, episode);
        galaxy::Data data;
        const Error err = galaxy::load(dir, episode, data);
        if (err)
            return reluva::test::fail(err.message);
        const galaxy::Graphics &graphics = data.graphics;
        CHECK(graphics.pictures.size() == (episode == 4 ? 118 : 96) && graphics.maskedPictures == 3);
        CHECK(graphics.pictures[1].pixels == keen::test::makePicture(32, 20, 1).pixels);
        CHECK(graphics.pictures[2].pixels.empty());
        CHECK(graphics.pictures[graphics.pictures.size() - 3].pixels == keen::test::makePicture(16, 6, 0, true).pixels);
        CHECK(graphics.sprites.size() == (episode == 4 ? 397 : 346));
        const galaxy::Sprite &sprite = graphics.sprites[1];
        CHECK(sprite.picture.pixels == keen::test::makePicture(16, 12, 1, true).pixels);
        CHECK(sprite.originX == -32 && sprite.originY == 16 && sprite.left == -16 && sprite.bottom == 180);
        CHECK(sprite.shifts == 4);
        CHECK(graphics.glyphs.size() == 6 && graphics.maskedGlyphs.size() == 6);
        CHECK(graphics.maskedGlyphs[5].pixels == keen::test::makePicture(8, 8, 5, true).pixels);
        CHECK(graphics.tiles[3].pixels == keen::test::makePicture(16, 16, 3).pixels &&
              graphics.tiles[4].pixels.empty());
        CHECK(graphics.maskedTiles[3].pixels == keen::test::makePicture(16, 16, 3, true).pixels);
        CHECK(graphics.fonts.size() == 3 && graphics.fonts[0].glyphs['A'].width == 6);
        CHECK(graphics.fonts[0].glyphs['A'].pixels[6] == 1 && graphics.fonts[0].glyphs['A'].pixels[7] == 0);
        CHECK(graphics.extras.size() == (episode == 4 ? 16 : 17));
        for (const galaxy::Extra &extra : graphics.extras) {
            if (extra.kind == galaxy::ExtraKind::kText) {
                std::vector<galaxy::TextPage> pages;
                CHECK(!galaxy::layOutText(extra.bytes, graphics, pages) && pages.size() == 2);
            } else if (extra.kind == galaxy::ExtraKind::kStars) {
                std::vector<galaxy::Star> stars;
                CHECK(!galaxy::readStars(extra.bytes, stars) && stars.size() == 4000);
                CHECK(stars[1].x == 100 && stars[1].y == 200 && stars[1].speedX == 3 && stars[1].speedY == -3);
            } else if (extra.kind == galaxy::ExtraKind::kDosScreen) {
                CHECK(dosRow(readDosScreen(extra.bytes), 0) == std::string(80, 'G'));
            }
        }
        CHECK(data.maps.size() == 2 && data.maps[1].number == 1 && data.maps[0].name == "Level 5");
        const galaxy::Map &map = data.maps[0];
        CHECK(map.width == 5 && map.height == 4 && map.back.size() == 20);
        CHECK(map.back[0] == 2 && map.back[1] == 1 && map.front[2] == 3 && map.info[1] == 0xa701);
        CHECK(map.info[2] == 0xabcd && map.info[3] == 0);
        CHECK(data.audio.speaker.size() == (episode == 4 ? 52 : 64) &&
              data.audio.songs.size() == (episode == 4 ? 6 : 14));
        CHECK(data.audio.speaker[3].priority == 3 && data.audio.speaker[3].notes.size() == 30);
        CHECK(data.audio.adLib[3].instrument[4] == 0xf0 && data.audio.adLib[3].block == 4);
        CHECK(data.audio.songs[0].writes.size() == 19 && galaxy::songTicks(data.audio.songs[0]) == 231);
        CHECK(data.program.backTiles()[12].ticks == 1);
        const size_t front = data.program.backTiles().size() * 2;
        CHECK(data.program.frontTiles()[1].top == (front + 1) % 11);
        CHECK(dosRow(data.program.startScreen(), 0) == std::string(80, 'G'));
        CHECK(galaxy::load(dir, 3, data));
    }
}

// Every file cut short, or with a byte changed: an error that names it, or something read, and no crash.
void testDamaged(const std::filesystem::path &tmp) {
    keen::test::makeGalaxy(tmp, 4);
    galaxy::Data data;
    for (const char *name : {"KEEN4E.EXE", "EGAGRAPH.CK4", "GAMEMAPS.CK4", "AUDIO.CK4"}) {
        Bytes whole;
        CHECK(readFile(tmp / name, whole));
        for (const size_t part : {0, 1, 2, 3}) {
            reluva::test::writeFile(tmp / name,
                                    Bytes(whole.begin(), whole.begin() + ptrdiff_t(whole.size() * part / 4)));
            CHECK(galaxy::load(tmp, 4, data).message.starts_with(name));
        }
        for (size_t at = 0; at < whole.size(); at += whole.size() / 60) {
            Bytes changed = whole;
            changed[at] = uint8_t(~changed[at]);
            reluva::test::writeFile(tmp / name, changed);
            if (!galaxy::load(tmp, 4, data))
                for (const galaxy::Extra &extra : data.graphics.extras) {
                    std::vector<galaxy::TextPage> pages;
                    if (extra.kind == galaxy::ExtraKind::kText &&
                        !galaxy::layOutText(extra.bytes, data.graphics, pages))
                        for (const galaxy::TextPage &page : pages)
                            (void)galaxy::drawPage(page, data.graphics, data.program.layout().frame);
                }
        }
        std::filesystem::remove(tmp / name);
        CHECK(galaxy::load(tmp, 4, data).message == std::string(name) + " is missing");
        reluva::test::writeFile(tmp / name, whole);
    }
    CHECK(!galaxy::load(tmp, 4, data));
}

} // namespace

static const reluva::test::Suite
    kSuite("keen.unit.galaxy", {
                                   {"a dictionary", [](const std::filesystem::path &) { testDictionary(); }},
                                   {"copied words", [](const std::filesystem::path &) { testCarmack(); }},
                                   {"giant letters", [](const std::filesystem::path &) { testLetters(); }},
                                   {"a recording", [](const std::filesystem::path &) { testDemo(); }},
                                   {"pages of text", [](const std::filesystem::path &) { testPages(); }},
                                   {"a song", [](const std::filesystem::path &) { testSong(); }},
                                   {"sounds", [](const std::filesystem::path &) { testSounds(); }},
                                   {"whole games", [](const std::filesystem::path &tmp) { testLoad(tmp); }},
                                   {"damaged files", [](const std::filesystem::path &tmp) { testDamaged(tmp); }},
                               });
