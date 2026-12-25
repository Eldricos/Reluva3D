// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: what the view of a world shows, as
// render/view.cpp draws it: the backdrop layers behind a level, and the
// camera on a screen wider than the genre's
// (docs/engines/platformer/formats/lvl.md#backdrops, systems/front-end.md).

#include "common/stream.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"
#include "image/image.h"

#include "tests/support/test.h"

#include <filesystem>

using namespace reluva;
using namespace reluva::platformer;

namespace {

// An 8 x 8 picture whose pixel at (x, y) is coloured (x * 10, y * 10, blue): where it's drawn tells which of it shows.
void writePicture(const std::filesystem::path &file, uint8_t blue) {
    image::Image img;
    img.w = 8;
    img.h = 8;
    img.rgba.clear();
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            img.rgba.insert(img.rgba.end(), {uint8_t(x * 10), uint8_t(y * 10), blue, 255});
    std::filesystem::create_directories(file.parent_path());
    CHECK(writeFile(file, image::encodePng(img)));
}

// A level of no tiles, 100 x 40, with its backdrops, drawn from (cx, cy) on a 320 x 200 screen.
Surface drawnFrom(const std::filesystem::path &game, const std::vector<Backdrop> &backdrops, int cx, int cy) {
    Level level;
    level.create(100, 40);
    level.sky = {1, 2, 3};
    level.backdrops = backdrops;
    level.objects.push_back({"start", 3, 11, 1, 1, {}});
    Art art;
    art.load(game);
    const Project project;
    const World world(level, "test.lvl", art.tiles(), project, 1, Carried{});
    Surface s;
    s.create(320, 200, PixelFormat::kRGBA32);
    Camera camera;
    camera.x = cx;
    camera.y = cy;
    drawWorld(s, world, art, camera);
    return s;
}

Color at(const Surface &s, int x, int y) {
    const uint8_t *p = s.row(y) + size_t(x) * 4;
    return {p[0], p[1], p[2]};
}

bool same(Color a, Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

// The picture's pixel (x, y), as writePicture made it.
Color picture(int x, int y, uint8_t blue) {
    return {uint8_t(x * 10), uint8_t(y * 10), blue};
}

// Every layer's settings written and read back; the old single `backdrop` key read as one layer at half speed;
// values out of range, and a ninth layer, refused.
void testBackdropFormat() {
    Level level;
    level.create(4, 2);
    Backdrop far;
    far.file = "sky.png";
    Backdrop hills;
    hills.file = "hills.png";
    hills.speed = 25;
    hills.vspeed = 0;
    hills.bottom = true;
    hills.y = -12;
    hills.repeat = BackdropRepeat::kAcross;
    Backdrop sun;
    sun.file = "sun.png";
    sun.speed = 0;
    sun.repeat = BackdropRepeat::kNone;
    level.backdrops = {far, hills, sun};
    const std::string text = writeLevel(level);
    CHECK(text.find("backdrop=sky.png\nbackdrop=hills.png speed=25 vspeed=0 anchor=bottom y=-12 repeat=across\n"
                    "backdrop=sun.png speed=0 repeat=none\n") != std::string::npos);
    Level back;
    CHECK(!parseLevel(text, back));
    CHECK(back.backdrops == level.backdrops);
    CHECK(writeLevel(back) == text);

    const auto read = [](const std::string &lines, Level &out) {
        return !parseLevel("[level]\nwidth=2\nheight=1\n" + lines + "[background]\n0 0\n[foreground]\n0 0\n", out);
    };
    Level old;
    CHECK(read("backdrop=sky.png\n", old));
    CHECK(old.backdrops.size() == 1 && old.backdrops[0] == far);
    CHECK(read("backdrop=\n", old) && old.backdrops.empty());
    for (const char *bad :
         {"backdrop=sky.png speed=201\n", "backdrop=sky.png anchor=middle\n", "backdrop=sky.png repeat=up\n",
          "backdrop=sky.png y=5000\n", "backdrop=sky.png fast\n", "backdrop=../sky.png\n"})
        CHECK(!read(bad, old));
    std::string nine;
    for (int i = 0; i <= kMaxBackdrops; ++i)
        nine += "backdrop=sky.png\n";
    CHECK(!read(nine, old));
    CHECK(read(nine.substr(nine.find('\n') + 1), old) && int(old.backdrops.size()) == kMaxBackdrops);
}

// Each layer moves by its own share of the view's move, from the level's top or its foot, repeated as it says;
// the later drawn over the earlier.
void testBackdropLayers(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writePicture(game / "far.png", 200);
    writePicture(game / "near.png", 100);
    const Color sky = {1, 2, 3};

    // The old single layer: half speed both ways, repeated both ways. From (30, 50) it's 15 and 25 pixels
    // moved, so the screen's corner is the picture's (7, 1).
    Backdrop far;
    far.file = "far.png";
    Surface s = drawnFrom(game, {far}, 30, 50);
    CHECK(same(at(s, 0, 0), picture(7, 1, 200)));
    CHECK(same(at(s, 1, 7), picture(0, 0, 200)));
    CHECK(same(at(s, 319, 199), picture((319 + 7) % 8, (199 + 1) % 8, 200)));

    // A layer at a quarter of the speed across, still up and down, by the level's foot, repeated only across.
    Backdrop near;
    near.file = "near.png";
    near.speed = 25;
    near.vspeed = 0;
    near.bottom = true;
    near.repeat = BackdropRepeat::kAcross;
    s = drawnFrom(game, {near}, 40, 100);
    // 10 pixels moved across; its foot at the screen's foot, wherever the view is up and down.
    CHECK(same(at(s, 0, 195), picture(2, 3, 100)));
    CHECK(same(at(s, 0, 191), sky));
    const Surface lower = drawnFrom(game, {near}, 40, 300);
    CHECK(same(at(lower, 0, 195), picture(2, 3, 100)) && same(at(lower, 0, 191), sky));
    // Moving with the level up and down, its foot is the level's: 640 pixels down, out of a view at the top.
    near.vspeed = 100;
    CHECK(same(at(drawnFrom(game, {near}, 40, 0), 0, 195), sky));
    CHECK(same(at(drawnFrom(game, {near}, 40, 440), 0, 195), picture(2, 3, 100)));
    // Raised by y, from its anchor.
    near.vspeed = 0;
    near.y = -20;
    s = drawnFrom(game, {near}, 40, 100);
    CHECK(same(at(s, 0, 175), picture(2, 3, 100)) && same(at(s, 0, 195), sky));

    // Not repeated: one picture, where it is, and the sky beside it.
    Backdrop sun;
    sun.file = "near.png";
    sun.speed = 0;
    sun.vspeed = 0;
    sun.y = 20;
    sun.repeat = BackdropRepeat::kNone;
    s = drawnFrom(game, {sun}, 500, 100);
    CHECK(same(at(s, 3, 24), picture(3, 4, 100)));
    CHECK(same(at(s, 9, 24), sky) && same(at(s, 3, 29), sky));

    // In order, the nearest last: over the far one where it is, the far one beside it.
    s = drawnFrom(game, {far, sun}, 30, 50);
    CHECK(same(at(s, 3, 24), picture(3, 4, 100)));
    CHECK(same(at(s, 9, 24), picture((9 + 7) % 8, (24 + 1) % 8, 200)));
    // A picture that isn't there draws nothing, and the rest still do.
    Backdrop gone;
    gone.file = "gone.png";
    CHECK(drawnFrom(game, {gone, far}, 30, 50).pixels == drawnFrom(game, {far}, 30, 50).pixels);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.view",
           {
               {"backdrop format", [](const std::filesystem::path &) { testBackdropFormat(); }},
               {"backdrop layers", [](const std::filesystem::path &tmp) { testBackdropLayers(tmp); }},
           });
