// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: a level's weather and darkness, as
// render/effects.cpp works them out and draws them, the level file's keys
// for them, Options' Effects and the editor's View toggle
// (docs/engines/platformer/formats/lvl.md#effects).

#include "engines/platformer/formats/level.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/effects.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#if RELUVA_PLATFORMER_EDITOR
#include "tests/engines/platformer/unit/editing.h"
#endif

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;

namespace {

LevelEffects weather(Weather w, int density = 100) {
    LevelEffects e;
    e.weather = w;
    e.density = density;
    return e;
}

// The weather of a whole kWeatherField square, seen from (x, y), one piece to a place: what's further than the
// square's edge would be there twice.
std::vector<WeatherBit> field(const LevelEffects &e, uint64_t ticks, int x = 0, int y = 0, uint32_t seed = 7) {
    std::vector<WeatherBit> bits = weatherIn(e, seed, ticks, x, y, kWeatherField, kWeatherField, Effects::kOn);
    std::erase_if(
        bits, [](const WeatherBit &b) { return b.x < 0 || b.y < 0 || b.x >= kWeatherField || b.y >= kWeatherField; });
    std::stable_sort(bits.begin(), bits.end(), [](const WeatherBit &a, const WeatherBit &b) {
        return a.y != b.y ? a.y < b.y : a.x != b.x ? a.x < b.x : a.look < b.look;
    });
    return bits;
}

// Each piece of weather at a tick: the same each time, and as it was when this was written on any system; the same
// from the same seed and another from another; as many as the density has, a quarter of them Reduced, none Off.
void testWeatherPieces() {
    const LevelEffects snow = weather(Weather::kSnow, 50);
    CHECK(weatherCount(snow, Effects::kOn) == 120 && weatherCount(snow, Effects::kReduced) == 30 &&
          weatherCount(snow, Effects::kOff) == 0);
    CHECK(weatherCount(weather(Weather::kRain), Effects::kOn) == 400);
    CHECK(weatherCount(weather(Weather::kRain, 200), Effects::kOn) == 800);
    CHECK(weatherCount(weather(Weather::kNone), Effects::kOn) == 0);
    CHECK(field(snow, 300).size() == 120);
    CHECK(field(snow, 300) == field(snow, 300));
    CHECK(field(snow, 300) != field(snow, 300, 0, 0, 8));
    CHECK(weatherIn(snow, 7, 300, 0, 0, 320, 200, Effects::kOff).empty());
    CHECK(weatherIn(snow, 7, 300, 0, 0, 320, 200, Effects::kReduced).size() <
          weatherIn(snow, 7, 300, 0, 0, 320, 200, Effects::kOn).size());

    // The first pieces of each kind at tick 1000 from seed 7, as worked out when this was written.
    const auto first = [](Weather w) {
        const std::vector<WeatherBit> bits =
            weatherIn(weather(w), 7, 1000, 0, 0, kWeatherField, kWeatherField, Effects::kOn);
        return bits.empty() ? WeatherBit{-1, -1, -1} : bits.front();
    };
    CHECK((first(Weather::kRain) == WeatherBit{444, 381, 2}));
    CHECK((first(Weather::kSnow) == WeatherBit{93, 338, 2}));
    CHECK((first(Weather::kLeaves) == WeatherBit{209, 412, 2}));
    CHECK((first(Weather::kDust) == WeatherBit{232, 99, 2}));
}

// Weather moves as its kind does, a tick at a time in whole pixels: rain down fast and to the right; and it's carried
// round its square, so that it's the same a square further on, and the view moved shows it moved.
void testWeatherMotion() {
    const LevelEffects rain = weather(Weather::kRain, 1);
    for (int i = 0; i < 4; ++i) {
        const WeatherBit a = weatherIn(rain, 3, 160, 0, 0, kWeatherField, kWeatherField, Effects::kOn)[size_t(i)];
        const WeatherBit b = weatherIn(rain, 3, 176, 0, 0, kWeatherField, kWeatherField, Effects::kOn)[size_t(i)];
        // Sixteen ticks: 6 to 8 pixels a tick down, 1 to 1.5 across.
        const int down = (b.y - a.y + kWeatherField) % kWeatherField;
        const int across = (b.x - a.x + kWeatherField) % kWeatherField;
        CHECK(down >= 96 && down <= 128 && across >= 16 && across <= 24);
    }
    const LevelEffects snow = weather(Weather::kSnow);
    CHECK(field(snow, 50, kWeatherField, -kWeatherField) == field(snow, 50));
    CHECK(field(snow, 50, 3 * kWeatherField, 2 * kWeatherField) == field(snow, 50));
    // The view moved 10 right and 6 down shows each piece 10 left and 6 up.
    const std::vector<WeatherBit> here = weatherIn(snow, 7, 50, 0, 0, 320, 200, Effects::kOn);
    const std::vector<WeatherBit> moved = weatherIn(snow, 7, 50, 10, 6, 320, 200, Effects::kOn);
    int seen = 0;
    for (const WeatherBit &b : here)
        if (b.x >= 10 && b.y >= 6) {
            ++seen;
            CHECK(std::ranges::count(moved, WeatherBit{b.x - 10, b.y - 6, b.look}) > 0);
        }
    CHECK(seen > 20);
    // Every piece is in the view, or a few pixels from it, where its streak or its size reaches in.
    for (const WeatherBit &b : here)
        CHECK(b.x >= -4 && b.y >= -4 && b.x < 324 && b.y < 204);
}

// The dark at known distances from a light: whole within half its reach, then three rings, then the level's dark;
// the brightest light wins; drawn, each colour by its brightness.
void testDarkness() {
    CHECK(lightAt(0, 0, 40, 100) == 256 && lightAt(20, 0, 40, 100) == 256 && lightAt(0, -20, 40, 100) == 256);
    CHECK(lightAt(25, 0, 40, 100) == 192 && lightAt(30, 0, 40, 100) == 128 && lightAt(39, 0, 40, 100) == 64);
    CHECK(lightAt(40, 0, 40, 100) == 0 && lightAt(300, 300, 40, 100) == 0);
    CHECK(lightAt(30, 0, 40, 50) == 192 && lightAt(40, 0, 40, 50) == 128 && lightAt(0, 0, 0, 50) == 128);
    CHECK(lightAt(18, 24, 40, 100) == 128); // 30 away, on a slant

    Surface s;
    s.create(200, 100, PixelFormat::kRGBA32);
    std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(200));
    drawDarkness(s, 100, {{50, 50, 40}, {150, 50, 20}}, 0, 0, 200, 100);
    const auto red = [&](int x, int y) { return int(s.row(y)[size_t(x) * 4]); };
    CHECK(red(50, 50) == 200 && red(70, 50) == 200 && red(80, 50) == 100 && red(89, 50) == 50);
    CHECK(red(100, 50) == 0 && red(150, 50) == 200 && red(0, 0) == 0);
    // The alpha is left as it is, and so is all outside the box.
    CHECK(s.row(0)[3] == 200);
    std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(200));
    drawDarkness(s, 100, {}, 100, 0, 100, 100);
    CHECK(red(99, 10) == 200 && red(100, 10) == 0);
    std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(200));
    drawDarkness(s, 0, {}, 0, 0, 200, 100);
    CHECK(red(10, 10) == 200);
    // Drawn in runs of a row, each pixel as lightAt has it, the brightest light's: lights of every size, an editor's
    // zoomed one past kMaxLight among them, half off the box, over each other, and of no reach.
    for (const int depth : {100, 73, 20}) {
        const std::vector<Light> many = {{60, 40, 1},   {61, 41, 2},  {10, 90, 3},  {120, 30, 17}, {190, 95, 64},
                                         {-30, 50, 45}, {100, 50, 0}, {80, 60, 99}, {5, 5, 700}};
        for (size_t count = 1; count <= many.size(); ++count) {
            const std::vector<Light> some(many.begin(), many.begin() + std::ptrdiff_t(count));
            std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(255));
            drawDarkness(s, depth, some, 3, 2, 190, 95);
            int wrong = 0;
            for (int y = 0; y < s.h; ++y)
                for (int x = 0; x < s.w; ++x) {
                    int b = 256;
                    if (x >= 3 && y >= 2 && x < 193 && y < 97) {
                        b = lightAt(0, 0, 0, depth);
                        for (const Light &l : some)
                            b = std::max(b, lightAt(x - l.x, y - l.y, l.radius, depth));
                    }
                    wrong += red(x, y) != (255 * b >> 8);
                }
            CHECK(wrong == 0);
        }
    }
    CHECK(shownDark({Weather::kNone, 100, false, 80, 64}, Effects::kOn) == 80);
    CHECK(shownDark({Weather::kNone, 100, false, 80, 64}, Effects::kReduced) == 40);
    CHECK(shownDark({Weather::kNone, 100, false, 80, 64}, Effects::kOff) == 0);
}

// A dark level's lights: the player's at the middle of their body, a light object's, and the tiles that light, of
// either plane; only those that reach the view. Drawn by the game, Off is the level without effects, Reduced half as
// dark, and the weather is drawn over or behind the tiles; none of it changes the world.
void testLevelLights() {
    Level level;
    level.create(60, 20);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.setTile(kBackPlane, 10, 11, tile::kTorch);
    level.setTile(kFrontPlane, 58, 11, tile::kLava);
    level.objects.push_back({"start", 2, 11, 1, 1, {}});
    level.objects.push_back({"light", 6, 5, 1, 1, {{"radius", "30"}}});
    level.objects.push_back({"light", 59, 0, 1, 1, {}});
    level.effects.dark = 100;
    level.effects.light = 50;
    const TileSet &tiles = builtinTiles();
    CHECK(tiles.at(tile::kLava).light == 40 && tiles.at(tile::kTorch).light == 56 && tiles.at(tile::kGrass).light == 0);
    CHECK((levelLights(level, tiles, 0, 0, 320, 200) == std::vector<Light>{{104, 88, 30}, {168, 184, 56}}));
    CHECK((levelLights(level, tiles, 640, 0, 320, 200) == std::vector<Light>{{952, 8, 48}, {936, 184, 40}}));

    const Project project;
    World world(level, "dark.lvl", tiles, project, kNormal, Carried{});
    const Camera camera;
    const std::vector<Light> lights = worldLights(world, tiles, camera, 320, 200);
    CHECK(lights.size() == 3 && (lights[0] == Light{40, 181, 50}));
    // Two playing together: each lit, one out of play not.
    World two(level, "dark.lvl", tiles, project, kNormal, Carried{}, {}, {}, 2);
    CHECK(worldLights(two, tiles, camera, 320, 200).size() == 4);
    two.player(1).out = true;
    CHECK((worldLights(two, tiles, camera, 320, 200) == lights));
    Art art;
    Surface on;
    on.create(320, 200, PixelFormat::kRGBA32);
    Surface off = on;
    Surface reduced = on;
    Surface plain = on;
    const std::vector<std::string> before = world.saveState();
    drawWorld(on, world, art, camera, true, Effects::kOn);
    drawWorld(reduced, world, art, camera, true, Effects::kReduced);
    drawWorld(off, world, art, camera, true, Effects::kOff);
    Level lit = level;
    lit.effects = {};
    drawWorld(plain, World(lit, "dark.lvl", tiles, project, kNormal, Carried{}), art, camera);
    CHECK(off.pixels == plain.pixels && on.pixels != off.pixels && reduced.pixels != on.pixels);
    CHECK(world.saveState() == before);
    // Far from any light: black, and Reduced half as bright as Off.
    const auto red = [](const Surface &s, int x, int y) { return int(s.row(y)[size_t(x) * 4]); };
    CHECK(red(on, 300, 20) == 0 && red(reduced, 300, 20) == red(off, 300, 20) * 128 / 256);

    // Snow over everything, or behind the tiles, where the ground hides it: seen from lower down, the ground under
    // the grass from y 108.
    Camera low;
    low.y = 100;
    const auto drawn = [&](const LevelEffects &effects) {
        Level snowy = level;
        snowy.effects = effects;
        Surface s = on;
        drawWorld(s, World(snowy, "dark.lvl", tiles, project, kNormal, Carried{}), art, low);
        return std::vector<uint8_t>(s.pixels.begin() + 108 * s.w * 4, s.pixels.end());
    };
    const std::vector<uint8_t> ground = drawn({});
    CHECK(drawn({Weather::kSnow, 400, true, 0, 64}) == ground);
    CHECK(drawn({Weather::kSnow, 400, false, 0, 64}) != ground);
}

// The level file's weather and dark round trip, each value's ends with them, and what isn't one refused; tiles.ini's
// light too; a light object in a level that isn't dark is a problem for Check.
void testEffectFormat() {
    Level level;
    level.create(4, 3);
    level.effects = {Weather::kLeaves, 250, true, 85, 0};
    Level back;
    CHECK(!parseLevel(writeLevel(level), back) && back == level);
    CHECK(writeLevel(level).find("weather=leaves density=250 layer=back\ndark=85 light=0\n") != std::string::npos);
    level.effects = {};
    CHECK(!parseLevel(writeLevel(level), back) && back == level);
    CHECK(writeLevel(level).find("weather") == std::string::npos &&
          writeLevel(level).find("dark") == std::string::npos);
    // The Level panel keeps a density and a light while the weather is None and the dark 0; so does the file.
    level.effects = {Weather::kNone, 50, true, 0, 100};
    CHECK(!parseLevel(writeLevel(level), back) && back == level);
    CHECK(writeLevel(level).find("weather=none density=50 layer=back\ndark=0 light=100\n") != std::string::npos);
    LevelEffects e;
    CHECK(parseWeather("dust", e) && e.weather == Weather::kDust && e.density == 100 && !e.behind);
    CHECK(parseWeather("rain density=1 layer=front", e) && e.density == 1);
    CHECK(parseWeather("snow density=400", e) && e.density == 400);
    CHECK(parseWeather("none", e) && e.weather == Weather::kNone);
    for (const char *bad : {"", "hail", "snow density=0", "snow density=401", "snow layer=middle", "snow thick"})
        CHECK(!parseWeather(bad, e));
    CHECK(parseDark("100 light=256", e) && e.dark == 100 && e.light == 256);
    CHECK(parseDark("0", e) && e.dark == 0 && e.light == 64);
    for (const char *bad : {"", "101", "-1", "50 light=257", "50 glow=3"})
        CHECK(!parseDark(bad, e));
    const std::string head = "[level]\nwidth=1\nheight=1\n";
    const std::string rows = "[background]\n0\n[foreground]\n0\n";
    CHECK(parseLevel(head + "weather=hail\n" + rows, back).message ==
          "line 4: \"hail\" isn't a value weather can have");
    CHECK(parseLevel(head + "dark=x\n" + rows, back).message == "line 4: \"x\" isn't a value dark can have");

    std::vector<TileInfo> info(3);
    info[1].light = 40;
    info[2].light = kMaxLight;
    std::vector<TileInfo> read(3);
    CHECK(!parseTileInfo(writeTileInfo(info, {}), read) && read == info);
    CHECK(writeTileInfo(info, {}).find("1=light=40\n") != std::string::npos);
    CHECK(parseTileInfo("[tiles]\n1=light=0\n", read) && parseTileInfo("[tiles]\n1=light=257\n", read));

    Level check;
    check.create(4, 4);
    check.objects.push_back({"start", 0, 0, 1, 1, {}});
    check.objects.push_back({"exit", 3, 2, 1, 2, {}});
    check.objects.push_back({"light", 1, 1, 1, 1, {{"radius", "500"}}});
    const auto texts = [](const std::vector<Problem> &problems) {
        std::vector<std::string> out;
        for (const Problem &p : problems)
            out.push_back(p.text);
        return out;
    };
    const auto none = [](const std::string &) { return true; };
    CHECK((texts(checkLevel(check, none)) ==
           std::vector<std::string>{"The Light at 1,1 lights nothing: the level isn't dark",
                                    "The Light at 1,1 can't have Reach \"500\": the game uses 256"}));
    check.effects.dark = 50;
    check.objects[2].props["radius"] = "40";
    CHECK(checkLevel(check, none).empty());
}

// Options' Weather and Dark: On, Reduced and Off, kept in settings.ini.
void testEffectsOption(const std::filesystem::path &tmp) {
    Preferences prefs;
    CHECK(prefs.effects == Effects::kOn);
    prefs.effects = Effects::kReduced;
    savePreferences(tmp, prefs);
    Preferences read;
    loadPreferences(tmp, read);
    CHECK(read == prefs);
    std::string text;
    CHECK(readText(tmp / "settings.ini", text) && text.find("effects=reduced\n") != std::string::npos);
    CHECK(!writeText(tmp / "settings.ini", "[preferences]\neffects=off\n"));
    loadPreferences(tmp, read);
    CHECK(read.effects == Effects::kOff);
    CHECK(!writeText(tmp / "settings.ini", "[preferences]\neffects=loud\n"));
    loadPreferences(tmp, read);
    CHECK(read.effects == Effects::kOff);
}

#if RELUVA_PLATFORMER_EDITOR
// The editor's map, under its toolbar and left of its panel.
std::vector<uint8_t> mapPixels(const Surface &screen) {
    std::vector<uint8_t> out;
    for (int y = 20; y < 380; ++y)
        out.insert(out.end(), screen.row(y), screen.row(y) + 450 * 4);
    return out;
}

// The editor's View toggle, W: a dark level's map dimmed but round the start and its lights, only while it's on.
void testEditorToggle(const std::filesystem::path &tmp) {
    editing::Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(!ed.shown(Editor::Shown::kEffects));
    CHECK(ed.step());
    const std::vector<uint8_t> plain = mapPixels(ed.screen());
    e.sys.key('w');
    CHECK(ed.step());
    CHECK(ed.shown(Editor::Shown::kEffects));
    CHECK(ed.status() == "This level has no weather or darkness: the Level panel sets them (W hides them)");
    CHECK(mapPixels(ed.screen()) == plain);
    Level dark = ed.level();
    dark.effects.dark = 90;
    CHECK(!saveLevel(e.target.path / "levels" / ed.file(), dark));
    editing::Editing again(tmp, true);
    Editor &shown = again.ed();
    CHECK(shown.level().effects.dark == 90);
    shown.show(Editor::Shown::kEffects, true);
    CHECK(shown.status() == "The weather and darkness as play draws them, lit from the player's start (W hides them)");
    CHECK(shown.step());
    CHECK(mapPixels(shown.screen()) != plain);
    again.sys.key('w');
    CHECK(shown.step());
    CHECK(!shown.shown(Editor::Shown::kEffects) && mapPixels(shown.screen()) == plain);
}
#endif

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.effects",
           {
               {"weather pieces", [](const std::filesystem::path &) { testWeatherPieces(); }},
               {"weather motion", [](const std::filesystem::path &) { testWeatherMotion(); }},
               {"darkness", [](const std::filesystem::path &) { testDarkness(); }},
               {"level lights", [](const std::filesystem::path &) { testLevelLights(); }},
               {"effect format", [](const std::filesystem::path &) { testEffectFormat(); }},
               {"effects option", [](const std::filesystem::path &tmp) { testEffectsOption(tmp); }},
#if RELUVA_PLATFORMER_EDITOR
               {"editor toggle", [](const std::filesystem::path &tmp) { testEditorToggle(tmp); }},
#endif
           });
