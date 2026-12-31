// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Encrypted pictures, fonts, particle effects and rooms.

#include "engines/tgb/formats/effect.h"
#include "engines/tgb/formats/font.h"
#include "engines/tgb/formats/picture.h"
#include "engines/tgb/formats/room.h"

#include "tests/engines/tgb/game_writer.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::tgb;

namespace {

void testKey() {
    crypto::Key key{};
    const std::string text = "made up";
    CHECK(!readCipherKey(tgb::test::writeProgram(text), key));
    CHECK(key == crypto::sha256(reinterpret_cast<const uint8_t *>(text.data()), text.size()));
    CHECK(bool(readCipherKey(tgb::test::writeProgram(""), key)));      // nothing there
    CHECK(bool(readCipherKey(tgb::test::writeProgram("a\x01"), key))); // not text
    std::vector<uint8_t> small = tgb::test::writeProgram(text);
    small.resize(0x300); // the text is past its end
    CHECK(bool(readCipherKey(small, key)));
    CHECK(bool(readCipherKey({'M', 'Z'}, key)));
}

void testPictures() {
    const image::Image picture = tgb::test::plainPicture(7, 5, {1, 2, 3, 255}, {200, 100, 50, 40});
    crypto::Key key{};
    CHECK(!readCipherKey(tgb::test::writeProgram("k"), key));
    const std::vector<uint8_t> file = tgb::test::writePicture(picture, "k");
    image::Image out;
    CHECK(!decodePicture(file, key, out));
    CHECK(out.w == 7 && out.h == 5 && out.rgba == picture.rgba);
    CHECK(!decodePicture(image::encodePng(picture), std::nullopt, out) && out.rgba == picture.rgba);
    CHECK(bool(decodePicture(file, std::nullopt, out)) && out.rgba.empty());
    CHECK(bool(decodePicture(file, crypto::Key{}, out)));
    std::vector<uint8_t> cut = file;
    cut.pop_back();
    CHECK(bool(decodePicture(cut, key, out)));
    CHECK(bool(decodePicture({}, key, out)));
}

void testFonts() {
    const std::vector<uint8_t> file = tgb::test::writeFont();
    Font font;
    CHECK(!font.read(file));
    CHECK(font.name == "Test" && font.size == 12 && font.lineHeight == 10 && font.foot == 8 && font.depth == 2);
    CHECK(font.pictures.size() == 1 && font.pictures[0].w == 16);
    const Font::Letter *a = font.letter('A');
    const Font::Letter *c = font.letter('C');
    CHECK(a && a->x == 0 && a->width == 4 && a->height == 6 && a->across == 1 && a->up == 6 && a->advance == 6);
    CHECK(c && c->x == 8 && c->up == 5);
    CHECK(!font.letter('B') && !font.letter('@') && !font.letter('D'));

    CHECK(bool(font.read(tgb::test::writeFont(13)))); // a letter across the picture's side
    CHECK(font.letters.empty() && font.name.empty());
    for (size_t size = 0; size < file.size(); size++)
        CHECK(bool(font.read({file.begin(), file.begin() + ptrdiff_t(size)})));
    reluva::test::eachDamaged(file, 5000, [](const std::vector<uint8_t> &damaged) {
        Font other;
        if (!other.read(damaged))
            for (uint32_t n = 0; n < 256; n++)
                other.letter(n);
    });
}

void testEffects() {
    const std::vector<uint8_t> file = tgb::test::writeEffect();
    Effect effect;
    CHECK(!effect.read(file));
    CHECK(effect.graphs.size() == 1 && effect.emitters.size() == 1);
    if (effect.graphs.size() != 1 || effect.emitters.size() != 1)
        return;
    const Graph &whole = effect.graphs[0];
    CHECK(whole.name == "quantity_scale" && whole.longest == 1000 && whole.least == -5 && whole.greatest == 5);
    const Emitter &emitter = effect.emitters[0];
    CHECK(emitter.name == "orbs" && emitter.picture == "orbImageMap" && emitter.frame == 3);
    CHECK(emitter.fixedAspect && emitter.forceAngle == 90 && emitter.turned == Emitter::Turned::kFixed);
    CHECK(emitter.randomArc == 360 && emitter.shape == Emitter::Shape::kArea);
    CHECK(emitter.pivotX == 0.5f && emitter.pivotY == 0.25f);
    CHECK(emitter.intense && emitter.firstInFront && !emitter.single && emitter.blended);
    CHECK(emitter.blendSource == 770 && emitter.blendTarget == 1);
    CHECK((listEffect(effect) == std::vector<std::string>{
                                     "Ending: stops after 1.5",
                                     "The whole effect (time, value):",
                                     "  quantity_scale, -5 to 5: (0, 1)",
                                     "Emitter orbs: picture orbImageMap frame 3, from an area, turned fixed, as high "
                                     "as wide, intense, blended 770 1",
                                     "  sizex_life, -5 to 5: (0, 0.5) (1, 2)",
                                 }));
    for (size_t size = 0; size < file.size(); size++)
        CHECK(bool(effect.read({file.begin(), file.begin() + ptrdiff_t(size)})));
    std::vector<uint8_t> longer = file;
    longer.push_back(0);
    CHECK(bool(effect.read(longer)) && effect.emitters.empty());
    reluva::test::eachDamaged(file, 20000, [](const std::vector<uint8_t> &damaged) {
        Effect other;
        if (!other.read(damaged))
            listEffect(other);
    });
}

void testRooms(const std::filesystem::path &tmp) {
    tgb::test::makeGame(tmp);
    CHECK(roomNames(tmp) == std::vector<std::string>{"shed"});
    CHECK(roomNames(tmp / "common").empty());
    Room room;
    CHECK(!room.read(tmp, "shed"));
    CHECK(room.sprites.size() == 4);
    if (room.sprites.size() != 4)
        return;
    // The highest layer first, then as the script has them.
    CHECK(room.sprites[0].name == "wall" && room.sprites[1].name == "lamp" && room.sprites[2].name == "hat" &&
          room.sprites[3].name == "box");
    const Sprite &lamp = room.sprites[1];
    CHECK(lamp.picture == "ghost_hunter/data/images/Shed/Lamp" && lamp.kind == "clutter");
    CHECK(lamp.x == -100.25f && lamp.y == 50 && lamp.width == 80.5f && lamp.height == 120 && lamp.rotation == 30);
    CHECK(lamp.flipX && !lamp.flipY && lamp.visible && lamp.usesMouse && lamp.layer == 3);
    CHECK(lamp.outline.size() == 3 && lamp.outline[2].x == 0 && lamp.outline[2].y == 1);
    CHECK(room.sprites[2].picture.empty());
    CHECK(room.sprites[0].x == 0 && !room.sprites[3].visible);
    CHECK(bool(room.read(tmp, "attic")) && room.sprites.empty());
}

} // namespace

static const reluva::test::Suite kSuite("tgb.unit.formats",
                                        {
                                            {"key", [](const std::filesystem::path &) { testKey(); }},
                                            {"pictures", [](const std::filesystem::path &) { testPictures(); }},
                                            {"fonts", [](const std::filesystem::path &) { testFonts(); }},
                                            {"effects", [](const std::filesystem::path &) { testEffects(); }},
                                            {"rooms", [](const std::filesystem::path &tmp) { testRooms(tmp); }},
                                        });
