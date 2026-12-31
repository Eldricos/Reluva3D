// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Rooms: that a scene and its sprites answer and tell the scripts what they do
// in the original program, whose log is in data/scripts/, how sprites are
// drawn, and how particles are made and move.

#include "engines/tgb/formats/effect.h"
#include "engines/tgb/interface/painter.h"
#include "engines/tgb/scene/particles.h"
#include "engines/tgb/scene/placement.h"

#include "tests/engines/tgb/played.h"
#include "tests/support/test.h"

#include <cmath>
#include <limits>

using namespace reluva;
using namespace reluva::tgb;
using tgb::test::kKeyText;
using tgb::test::Played;
using tgb::test::playAsProgram;

namespace {

namespace stdfs = std::filesystem;

constexpr Colour kRed{255, 0, 0, 255};
constexpr Colour kGreen{0, 255, 0, 255};
constexpr Colour kBlue{0, 0, 255, 255};
constexpr Colour kWhite{255, 255, 255, 255};
constexpr Colour kBlack{0, 0, 0, 255};
constexpr Colour kPlain{255, 255, 255, 255}; // a tint that changes nothing

// Four parts, each `size` wide and high: red and green, over blue and white.
image::Image quarters(int size) {
    image::Image picture;
    picture.w = picture.h = size * 2;
    for (int y = 0; y < size * 2; y++)
        for (int x = 0; x < size * 2; x++) {
            const Colour colour = y < size ? (x < size ? kRed : kGreen) : (x < size ? kBlue : kWhite);
            picture.rgba.insert(picture.rgba.end(), {colour.r, colour.g, colour.b, colour.a});
        }
    return picture;
}

void testAsProgram(const stdfs::path &tmp) {
    Played played(tmp);
    played.add("ghost_hunter/data/images/particles5.xpng", tgb::test::writePicture(quarters(64), kKeyText));
    playAsProgram(played, "scenes");
}

// Rooms of the same day have pictures of the same names.
void testNamesUsedAgain(const stdfs::path &tmp) {
    Played played(tmp);
    played.add("ghost_hunter/one.xpng", tgb::test::writePicture(quarters(64), kKeyText));
    played.add("ghost_hunter/two.xpng", tgb::test::writePicture(quarters(32), kKeyText));
    playAsProgram(played, "reuse");
}

// A picture drawn on black by a camera that shows a unit as a pixel, 0, 0 in the middle.
class Canvas40 {
public:
    Canvas40() {
        _surface.create(40, 40, PixelFormat::kRGBA32);
        Painter(_surface).fill(_window, kBlack);
    }
    void draw(const image::Image &picture, const Placement &placement, Colour tint = kPlain, Rect part = {}) {
        if (part.isEmpty())
            part = Rect(0, 0, picture.w, picture.h);
        const Camera camera{{0, 0}, {40, 40}};
        Painter(_surface).quad(picture, part, camera.toScreen(_window, placement), tint);
    }
    Colour at(int x, int y) const {
        const uint8_t *const pixel = _surface.row(y + 20) + ptrdiff_t(x + 20) * 4;
        return {pixel[0], pixel[1], pixel[2], pixel[3]};
    }
    // The colours around the middle, as a clock's hand goes from half past ten.
    std::vector<Colour> around(int from) const {
        return {at(-from, -from), at(from, -from), at(from, from), at(-from, from)};
    }

private:
    Rect _window{0, 0, 40, 40};
    Surface _surface;
};

void testSprites() {
    const image::Image picture = quarters(8);
    using Colours = std::vector<Colour>;
    const auto shown = [&](float degrees, bool flipX, bool flipY) {
        Canvas40 canvas;
        canvas.draw(picture, {{0, 0}, {16, 16}, degrees, flipX, flipY});
        return canvas.around(5);
    };
    CHECK(shown(0, false, false) == (Colours{kRed, kGreen, kWhite, kBlue}));
    CHECK(shown(0, true, false) == (Colours{kGreen, kRed, kBlue, kWhite}));
    CHECK(shown(0, false, true) == (Colours{kBlue, kWhite, kGreen, kRed}));
    // Clockwise, after it's turned over.
    CHECK(shown(90, false, false) == (Colours{kBlue, kRed, kGreen, kWhite}));
    CHECK(shown(90, true, false) == (Colours{kWhite, kGreen, kRed, kBlue}));

    // From the first pixel whose middle it covers to the last, and nothing past them.
    Canvas40 canvas;
    canvas.draw(picture, {{0, 0}, {16, 16}});
    CHECK(canvas.at(-8, -8) == kRed && canvas.at(7, 7) == kWhite);
    CHECK(canvas.at(-9, 0) == kBlack && canvas.at(8, 0) == kBlack && canvas.at(0, -9) == kBlack);
    CHECK(canvas.at(0, 8) == kBlack);

    // Half through a row and a column: a pixel is of the two around it.
    Canvas40 between;
    between.draw(picture, {{0.5f, 0}, {16, 16}});
    CHECK(between.at(0, -4).r > 120 && between.at(0, -4).r < 135 && between.at(0, -4).g > 120);

    // One part, with nothing of its neighbours at its sides.
    Canvas40 part;
    part.draw(picture, {{0, 0}, {30, 30}}, kPlain, Rect(8, 0, 16, 8));
    CHECK(part.at(-15, -15) == kGreen && part.at(14, 14) == kGreen);

    Canvas40 tinted;
    tinted.draw(picture, {{0, 0}, {16, 16}}, {128, 255, 255, 128});
    CHECK(tinted.at(-4, -4) == (Colour{64, 0, 0, 255}));

    // Off the window, and of no size, it's nothing at all.
    Canvas40 off;
    off.draw(picture, {{500, 0}, {16, 16}});
    off.draw(picture, {{0, 0}, {0, 16}});
    off.draw(picture, {{0, 0}, {16, std::numeric_limits<float>::infinity()}});
    CHECK(off.around(1) == (Colours{kBlack, kBlack, kBlack, kBlack}));
}

// A turned sprite and one that isn't are drawn in two ways, that have to agree.
void testTurnedAlike() {
    const image::Image picture = quarters(5);
    for (const float size : {7.3f, 10.0f, 23.7f}) {
        Canvas40 straight;
        Canvas40 turned;
        straight.draw(picture, {{0.3f, -0.6f}, {size, size}});
        turned.draw(picture, {{0.3f, -0.6f}, {size, size}, 0.0005f});
        int most = 0;
        for (int y = -20; y < 20; y++)
            for (int x = -20; x < 20; x++) {
                const Colour a = straight.at(x, y);
                const Colour b = turned.at(x, y);
                most = std::max({most, std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b)});
            }
        CHECK(most <= 2);
    }
}

Graph graph(const std::string &name, std::vector<Graph::Point> points, float greatest = 1000) {
    Graph made;
    made.name = name;
    made.longest = 10;
    made.greatest = greatest;
    made.points = std::move(points);
    return made;
}

void testGraphs() {
    Graph made = graph("a", {{1, 10}, {3, 20}});
    made.scale = 2;
    CHECK(made.at(0) == 20 && made.at(1) == 20 && made.at(2) == 30 && made.at(3) == 40 && made.at(99) == 40);
    made.repeats = 2;
    CHECK(made.at(1) == 30); // twice as fast
    CHECK(Graph().at(1) == 0);
}

void testParticles() {
    Effect effect;
    Emitter emitter;
    emitter.fixedAspect = true;
    emitter.graphs = {graph("quantity_base", {{0, 10}}),      graph("particlelife_base", {{0, 1}}),
                      graph("sizex_base", {{0, 40}}, 50),     graph("sizex_life", {{0, 0}, {0.5f, 2}, {1, 1}}),
                      graph("speed_base", {{0, 3}}),          graph("emissionforce_base", {{0, 5}}),
                      graph("emissionangle_base", {{0, 90}}), graph("red_life", {{0, 1}, {1, 0}}),
                      graph("visibility_life", {{0, 0.5f}})};
    ParticleStream stream(effect, emitter, [] { return 0.5f; });
    const auto places = [&stream] {
        std::vector<float> across;
        for (const ParticleStream::Particle &particle : stream.particles())
            across.push_back(std::round(particle.place.x * 100) / 100);
        return across;
    };
    constexpr float kFrame = 0.25f;
    // Ten a second: two in the first quarter, and half of one is kept for the next.
    stream.advance(kFrame, kFrame, true, {100, 7});
    CHECK(places() == (std::vector<float>{100, 100}));
    CHECK(stream.particles()[0].size.x == 0 && stream.particles()[0].colour == (Colour{255, 255, 255, 128}));
    stream.advance(kFrame, kFrame * 2, true, {0, 7});
    // To the right, at 5 x 3 a second.
    CHECK(places() == (std::vector<float>{103.75f, 103.75f, 0, 0, 0}));
    CHECK(stream.particles()[0].size.x == 40 && stream.particles()[0].size.y == 40);
    CHECK(std::abs(stream.particles()[0].place.y - 7) < 0.001f);
    // No more are made, no larger than the graph goes, and each goes when its second is over.
    stream.advance(kFrame, kFrame * 3, false, {0, 7});
    CHECK(stream.particles().size() == 5 && stream.particles()[0].size.x == 50);
    CHECK(stream.particles()[0].colour.r == 128);
    stream.advance(kFrame * 2.5f, kFrame * 5, false, {0, 7});
    CHECK(stream.particles().size() == 3);
    stream.advance(1, 3, false, {0, 7});
    CHECK(stream.particles().empty());

    emitter.shape = Emitter::Shape::kArea;
    CHECK(!unsupportedPart(effect, emitter).empty());
}

void testEffect(const stdfs::path &tmp) {
    Played played(tmp);
    played.add("ghost_hunter/orbs.eff",
               tgb::test::writeEffect(
                   {{"quantity_base", {0, 20}}, {"particlelife_base", {0, 0.5f}}, {"sizex_base", {0, 40}}}));
    played.add("ghost_hunter/orb.xpng", tgb::test::writePicture(quarters(8), kKeyText));
    played.run("new t2dImageMapDatablock(orbImageMap) { imageName = \"ghost_hunter/orb\"; imageMode = \"CELL\";"
               " cellWidth = 8; cellHeight = 8; };"
               "new t2dSceneWindow(W) { position = \"0 0\"; extent = \"1024 768\"; }; Page.add(W);"
               "new t2dSceneGraph(G) { new t2dStaticSprite(S) { position = \"100 50\"; };"
               " new t2dParticleEffect(E) { effectFile = \"ghost_hunter/orbs.eff\"; size = \"10 10\"; }; };"
               "function E::onStopEffect(%this) { $stopped++; }"
               "W.setSceneGraph(G); W.setCurrentCameraPosition(\"0 0\", \"1024 768\"); Canvas.setContent(Page);");
    constexpr Colour kBack{10, 20, 30, 255};
    const auto at = [&](int x, int y) { return played.at(x + 512, y + 384); };
    played.wait(200);
    CHECK(at(0, 0) == kBack); // until it's played
    played.run("E.playEffect(0);");
    played.wait(200);
    CHECK(at(0, 0) == kWhite && at(19, 19) == kWhite && at(21, 0) == kBack);
    // Its new ones come from where it is now.
    played.run("E.mount(S, \"0\", \"0\", \"0\", \"0\", \"1\", \"0\", \"0\");");
    played.wait(100);
    CHECK(at(0, 0) == kWhite && at(100, 50) == kWhite);
    played.run("E.stopEffect(1, 0);");
    played.wait(200);
    CHECK(at(100, 50) == kWhite && played.run("return $stopped;").empty());
    played.wait(500);
    CHECK(at(100, 50) == kBack && played.run("return $stopped;") == "1");
    // At once, and only if it plays.
    played.run("E.playEffect(0);");
    played.wait(200);
    played.run("E.stopEffect(0, 0); E.stopEffect(0, 0);");
    CHECK(at(100, 50) == kBack && played.run("return $stopped;") == "2");
    CHECK(played.run("return new t2dParticleEffect(Loose).loadEffect(\"ghost_hunter/none.eff\");") == "0");
    played.run("Loose.playEffect(0);");
    CHECK(played.log.find("no emitters!") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("tgb.unit.scene",
                                        {
                                            {"as the program", testAsProgram},
                                            {"names used again", testNamesUsedAgain},
                                            {"sprites", [](const stdfs::path &) { testSprites(); }},
                                            {"turned alike", [](const stdfs::path &) { testTurnedAlike(); }},
                                            {"graphs", [](const stdfs::path &) { testGraphs(); }},
                                            {"particles", [](const stdfs::path &) { testParticles(); }},
                                            {"effect", testEffect},
                                        });
