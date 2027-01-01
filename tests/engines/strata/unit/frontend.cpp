// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's front end: menus clicked with the mouse, the options the
// launcher and the game's own Options menu both set, the tally's pace at
// any frame rate, the ending, the view following the mouse between
// ticks, the world's ticks the same at any frame rate, and the status bar
// for a weapon with no ammunition.

#include "common/config.h"
#include "common/headless_system.h"
#include "common/maths.h"
#include "engines/strata/app/audio_out.h"
#include "engines/strata/app/canvas.h"
#include "engines/strata/app/content.h"
#include "engines/strata/app/controls.h"
#include "engines/strata/app/face.h"
#include "engines/strata/app/game.h"
#include "engines/strata/app/menu.h"
#include "engines/strata/app/recording.h"
#include "engines/strata/app/saves.h"
#include "engines/strata/content/sounds.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/world_rules.h"
#include "engines/strata/net/loopback_play.h"
#include "engines/strata/net/session.h"
#include "engines/strata/project.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

// The status bar's face: bruised more as health falls, looking where a hit came from for a second, grinning at a
// pickup, shining when invulnerable, and dead; each drawn differently from the others.
void testFace(const std::filesystem::path &) {
    CHECK(faceFor(100, 10, 0, 0, 0, false) == Face{});
    CHECK(faceFor(79, 10, 0, 0, 0, false).hurt == 1 && faceFor(40, 10, 0, 0, 0, false).hurt == 2);
    CHECK(faceFor(39, 10, 0, 0, 0, false).hurt == 3 && faceFor(39, 10, 0, 0, 0, false).mouth == FaceMouth::kGrim);
    CHECK(faceFor(1, 10, 0, 0, 0, false).hurt == 4);
    const Face dead = faceFor(0, 10, 0, 0, 0, true);
    CHECK(dead.dead && !dead.glow);
    // Hit from the left, the right and ahead, then a second on: looking about again.
    CHECK(faceFor(100, 100, 90, 1.0f, 0, false).look == FaceLook::kLeft);
    CHECK(faceFor(100, 100, 90, -1.0f, 0, false).look == FaceLook::kRight);
    CHECK(faceFor(100, 100, 90, -1.0f, 0, false).mouth == FaceMouth::kGrim);
    CHECK(faceFor(100, 100, 90, 0.2f, 5, false).mouth == FaceMouth::kOuch);
    CHECK(faceFor(100, 100 + kTicRate, 100, 1.0f, 0, false).mouth == FaceMouth::kCalm);
    CHECK(faceFor(100, 100, 0, 0, 5, false).mouth == FaceMouth::kGrin);
    CHECK(faceFor(100, 100, 0, 0, 0, true).glow);
    // Now and then a glance: some of every nine seconds to each side.
    int left = 0;
    int right = 0;
    for (uint32_t t = 0; t < 9 * kTicRate; ++t) {
        left += faceFor(100, t, 0, 0, 0, false).look == FaceLook::kLeft;
        right += faceFor(100, t, 0, 0, 0, false).look == FaceLook::kRight;
    }
    CHECK(left == 90 && right == 90);

    Canvas canvas;
    CHECK(!canvas.init());
    const std::vector<Face> faces = {
        Face{},
        {1, FaceLook::kAhead, FaceMouth::kCalm, false, false},
        {2, FaceLook::kAhead, FaceMouth::kCalm, false, false},
        {3, FaceLook::kAhead, FaceMouth::kGrim, false, false},
        {4, FaceLook::kAhead, FaceMouth::kGrim, false, false},
        {0, FaceLook::kLeft, FaceMouth::kCalm, false, false},
        {0, FaceLook::kRight, FaceMouth::kCalm, false, false},
        {0, FaceLook::kAhead, FaceMouth::kOuch, false, false},
        {0, FaceLook::kAhead, FaceMouth::kGrin, false, false},
        {0, FaceLook::kAhead, FaceMouth::kCalm, false, true},
        {4, FaceLook::kAhead, FaceMouth::kCalm, true, false},
    };
    std::vector<std::vector<uint8_t>> drawn;
    for (const Face &f : faces) {
        Surface s;
        s.create(84, 84, PixelFormat::kRGBA32);
        canvas.target(s);
        drawFace(canvas, 6, 0, 84, f);
        CHECK(std::count(s.pixels.begin(), s.pixels.end(), uint8_t(0)) < int(s.pixels.size()) / 2);
        drawn.push_back(s.pixels);
    }
    for (size_t i = 0; i < drawn.size(); ++i)
        for (size_t j = i + 1; j < drawn.size(); ++j)
            if (drawn[i] == drawn[j])
                test::fail("faces " + std::to_string(i) + " and " + std::to_string(j) + " are drawn the same");
}

// A line that can't be chosen chooses nothing when clicked: not the line selected before it.
void testDisabledLine(const std::filesystem::path &) {
    Canvas canvas;
    CHECK(!canvas.init());
    Surface screen;
    screen.create(1280, 800, PixelFormat::kRGBA32);
    canvas.target(screen);
    std::string chosen;
    MenuStack menus;
    Menu m;
    m.title = "Load Game";
    for (const char *name : {"Slot 1", "Slot 2", "Slot 3"}) {
        MenuItem item;
        item.label = name;
        item.choose = [&chosen, name] { chosen = name; };
        item.enabled = std::string(name) != "Slot 2";
        m.items.push_back(item);
    }
    menus.push(m);
    menus.draw(canvas);
    // Clicked all the way down the middle, with Slot 1 selected each time.
    int one = 0;
    int three = 0;
    for (int y = 0; y < 800; ++y) {
        chosen.clear();
        menus.top().selected = 0;
        menus.click(640, y);
        one += chosen == "Slot 1" ? 1 : 0;
        three += chosen == "Slot 3" ? 1 : 0;
    }
    CHECK(one > 0 && three > 0);
    CHECK(std::abs(one - three) <= 1); // Slot 2's line chose neither

    // A menu just opened has no lines drawn to click yet.
    menus.push(m);
    for (int y = 0; y < 800; ++y)
        CHECK(!menus.click(640, y));
}

// The launcher's options start the game's; one changed in the game holds until the launcher's changes.
void testLauncherOptions(const std::filesystem::path &tmp) {
    const auto file = tmp / "options.ini";
    std::map<std::string, std::string> launcher{{"strata_detail", "low"}, {"strata_autoaim", "0"}};
    Options o;
    o.load(launcher, file);
    CHECK(o.detail == 0);
    CHECK(!o.autoaim);
    // Changed in the game, with something else: kept over the launcher's next time.
    o.detail = 2;
    o.musicVolume = 30;
    o.save(file);
    Options again;
    again.load(launcher, file);
    CHECK(again.detail == 2);
    CHECK(!again.autoaim);
    CHECK(again.musicVolume == 30);
    // The launcher's changed since: it wins, for that option only.
    launcher["strata_autoaim"] = "1";
    Options after;
    after.load(launcher, file);
    CHECK(after.autoaim);
    CHECK(after.detail == 2);
    launcher["strata_detail"] = "high";
    Options last;
    last.load(launcher, file);
    CHECK(last.detail == 1);
    CHECK(last.musicVolume == 30);
    // Back in the launcher to what it was when the game changed it: the launcher's latest still wins.
    launcher["strata_detail"] = "low";
    Options back;
    back.load(launcher, file);
    CHECK(back.detail == 0);
}

// The accessibility options are kept, and a value out of range or between the steps is brought into them.
void testAccessibilityOptions(const std::filesystem::path &tmp) {
    const auto file = tmp / "options.ini";
    Options o;
    o.viewBob = 25;
    o.lessFlashing = true;
    o.textSize = 150;
    o.captions = true;
    o.save(file);
    Options again;
    again.load({}, file);
    CHECK(again.viewBob == 25 && again.lessFlashing && again.textSize == 150 && again.captions);
    Config ini;
    CHECK(!ini.load(file));
    ini.set("options", "view_bob", "60");
    ini.set("options", "text_size", "400");
    ini.save();
    Options odd;
    odd.load({}, file);
    CHECK(odd.viewBob == 50 && odd.textSize == 150);
}

// Brightness: the launcher's, then the game's over it until the launcher's changes, as the other shared options; an
// out-of-range value refused. On the screen, black and white stay, every other colour rises, the darker the more,
// and the curve comes before the tint.
void testBrightness(const std::filesystem::path &tmp) {
    const auto file = tmp / "options.ini";
    std::map<std::string, std::string> launcher{{"strata_brightness", "2"}};
    Options o;
    o.load(launcher, file);
    CHECK(o.brightness == 2);
    o.brightness = 4;
    o.save(file);
    Options again;
    again.load(launcher, file);
    CHECK(again.brightness == 4);
    launcher["strata_brightness"] = "1";
    Options after;
    after.load(launcher, file);
    CHECK(after.brightness == 1);
    Options odd;
    odd.load({{"strata_brightness", "9"}}, tmp / "none.ini");
    CHECK(odd.brightness == kMaxBrightness);

    const Palette palette;
    Canvas canvas;
    CHECK(!canvas.init());
    Frame frame;
    frame.create(256, 1);
    for (int i = 0; i < 256; ++i)
        frame.px[size_t(i)] = uint8_t(i);
    constexpr Rgba kClear{0, 0, 0, 0};
    const auto shown = [&](int brightness, Rgba tint) {
        Surface screen;
        screen.create(256, 1, PixelFormat::kRGBA32);
        canvas.target(screen);
        canvas.picture(frame, palette, 0, 0, 1, tint, brightness);
        return std::vector<uint8_t>(screen.row(0), screen.row(0) + 256 * 4);
    };
    const std::vector<uint8_t> plain = shown(0, kClear);
    for (int i = 0; i < 256; ++i) {
        const Color c = palette.colors()[size_t(i)];
        CHECK(plain[size_t(i) * 4] == c.r && plain[size_t(i) * 4 + 1] == c.g && plain[size_t(i) * 4 + 2] == c.b);
    }
    std::vector<uint8_t> last = plain;
    for (int b = 1; b <= kMaxBrightness; ++b) {
        const std::vector<uint8_t> now = shown(b, kClear);
        for (size_t i = 0; i < now.size(); ++i) {
            if (i % 4 == 3)
                continue;
            if (plain[i] == 0 || plain[i] == 255) {
                CHECK(now[i] == plain[i]);
            } else if (now[i] < last[i] || (plain[i] >= 8 && plain[i] <= 247 && now[i] <= last[i])) {
                test::fail("a colour didn't rise at brightness " + std::to_string(b));
                break;
            }
        }
        last = now;
    }
    // A quarter of full, at the brightest, comes out at 44%.
    bool quarter = false;
    for (int i = 0; i < 256; ++i)
        if (plain[size_t(i) * 4] == 64) {
            quarter = true;
            CHECK(last[size_t(i) * 4] == 111);
        }
    CHECK(quarter);
    // A full tint covers the colours whatever the brightness.
    CHECK(shown(4, {10, 20, 30, 255}) == shown(0, {10, 20, 30, 255}));
}

// Sound through a level: in the listener's room, and straight through an opening, as without a level; round to a
// room only the long way reaches, quieter and a little muffled; through a wall blocking sound or a shut door,
// quieter and muffled; through only solid walls, quieter still and wholly muffled. A small low room has no echo, a
// big high hall a long one, and out of doors a little.
void testAcoustics(const std::filesystem::path &) {
    Palette palette;
    TextureSet textures{palette};
    edit::SectorStyle style;
    style.sector.ceilZ = 128;
    style.sector.floorTex = textures.find("FLOOR_TILE");
    style.sector.ceilTex = textures.find("CEIL_TILE");
    style.wall = textures.find("TECH");
    Level level;
    std::string error;
    // A and C open onto B, not onto each other; D touches none.
    for (const auto &[from, to] : std::vector<std::pair<Vec2, Vec2>>{
             {{0, 0}, {128, 128}}, {{128, 0}, {256, 384}}, {{0, 256}, {128, 384}}, {{512, 0}, {640, 128}}})
        CHECK(edit::drawRectangle(level, from, to, style, error) != kNone);
    level.rebuild();
    const Vec2 ear{64, 64};
    const auto heard = [&](Vec2 pos, const Acoustics *a) {
        const auto h = hear({SoundEvent{Sound::kShotgun, pos, kNone, false, false}}, ear, 0, a);
        return h.empty() ? Heard{} : h[0];
    };
    Acoustics a = listen(level, level.sectorAt(ear), ear);
    for (Vec2 p : {Vec2{100, 100}, Vec2{192, 64}}) {
        const Heard h = heard(p, &a);
        CHECK(h.volume == heard(p, nullptr).volume && h.muffle == 0);
    }
    const Heard round = heard({64, 320}, &a);
    CHECK(round.volume < heard({64, 320}, nullptr).volume && round.muffle > 0 && round.muffle <= 0.3f);
    const Heard walled = heard({576, 64}, &a);
    CHECK(walled.volume > 0 && walled.volume < heard({576, 64}, nullptr).volume && walled.muffle == 1);

    const int ab = [&] {
        for (size_t i = 0; i < level.walls.size(); ++i)
            if (level.walls[i].twoSided() && level.start(level.walls[i]).y < 200)
                return int(i);
        return int(kNone);
    }();
    CHECK(ab != kNone);
    level.walls[size_t(ab)].flags |= wallflag::kBlockSound;
    a = listen(level, level.sectorAt(ear), ear);
    const Heard blocked = heard({192, 64}, &a);
    CHECK(blocked.volume < heard({192, 64}, nullptr).volume && blocked.muffle >= 0.7f);
    level.walls[size_t(ab)].flags &= ~wallflag::kBlockSound;
    Sector &c = level.sectors[size_t(level.sectorAt({64, 320}))];
    c.ceilZ = c.floorZ;
    a = listen(level, level.sectorAt(ear), ear);
    const Heard door = heard({64, 320}, &a);
    CHECK(door.volume < round.volume && door.muffle >= 0.7f);

    CHECK(a.reverb.mix == 0);
    Level hall;
    style.sector.ceilZ = 512;
    CHECK(edit::drawRectangle(hall, {0, 0}, {2048, 2048}, style, error) != kNone);
    hall.rebuild();
    const Acoustics big = listen(hall, 0, {1024, 1024});
    CHECK(big.reverb.mix > 0.2f && big.reverb.seconds > 2);
    const Acoustics outside = listen(hall, 0, {1024, 1024}, hall.sectors[0].ceilTex);
    CHECK(outside.reverb.mix > 0 && outside.reverb.mix < 0.1f && outside.reverb.seconds < 1);
    // No level: as without one.
    CHECK(!listen(hall, kNone, {}).level && heard({192, 64}, nullptr).muffle == 0);
}

// A frame's sounds: one started again near its first, or the player's own again, merged into one louder but never
// past the top; apart, or another sound, kept apart; too far off, not heard. At most kMaxVoices play, a new one
// cutting the quietest of the world's, or left out if it's the quietest, the player's own always played. A monster's
// cry cuts its last, a merged cry's every monster's next cutting it, and its attack cuts nothing.
void testVoices(const std::filesystem::path &) {
    using audio::kMaxVolume;
    const auto at = [](Sound s, Vec2 pos, int actor = kNone, bool cry = false) {
        return SoundEvent{s, pos, actor, false, cry};
    };
    const Vec2 ear{0, 0};
    std::vector<Heard> h = hear({at(Sound::kShotgun, {600, 0}), at(Sound::kShotgun, {600, 100})}, ear, 0);
    const int one = hear({at(Sound::kShotgun, {600, 0})}, ear, 0)[0].volume;
    CHECK(h.size() == 1 && h[0].volume > one && h[0].volume < 2 * one);
    h = hear({at(Sound::kShotgun, {600, 0}), at(Sound::kShotgun, {600, 200}), at(Sound::kRifle, {600, 0})}, ear, 0);
    CHECK(h.size() == 3);
    h = hear({at(Sound::kShotgun, {0, 0}), at(Sound::kShotgun, {0, 1}), at(Sound::kShotgun, {1, 0})}, ear, 0);
    CHECK(h.size() == 1 && h[0].volume == kMaxVolume);
    h = hear({{Sound::kItem, {}, 0, true, false}, {Sound::kItem, {}, 0, true, false}}, ear, 0);
    CHECK(h.size() == 1 && h[0].local);
    CHECK(hear({at(Sound::kShotgun, {2000, 0})}, ear, 0).empty());
    h = hear({at(Sound::kHumanSight, {600, 0}, 3, true), at(Sound::kHumanSight, {600, 50}, 4, true)}, ear, 0);
    CHECK(h.size() == 1 && h[0].criers == std::vector<int>({3, 4}));

    HeadlessSystem sys;
    AudioOut audio;
    audio.start(sys, {});
    const SoundBank bank;
    // Forty, each further off than the last, on a spiral that keeps every two more than kMergeWithin apart.
    std::vector<SoundEvent> many;
    for (int i = 0; i < 40; ++i) {
        const float d = 160.0f + 40.0f * float(i);
        many.push_back(at(Sound::kShotgun, {d * maths::cos(0.9f * float(i)), d * maths::sin(0.9f * float(i))}));
    }
    audio.play(bank, many, ear, 0);
    const std::vector<int> loudest = audio.voices();
    CHECK(loudest.size() == kMaxVoices);
    const std::vector<Heard> all = hear(many, ear, 0);
    CHECK(all.size() > kMaxVoices + 4);
    CHECK(loudest.front() == all.front().volume && loudest.back() == all[kMaxVoices - 1].volume);
    audio.play(bank, {at(Sound::kRifle, {1700, 0})}, ear, 0);
    CHECK(audio.voices() == loudest);
    audio.play(bank, {{Sound::kItem, {}, 0, true, false}}, ear, 0);
    std::vector<int> now = audio.voices();
    CHECK(now.size() == kMaxVoices && now.back() == kMaxVolume);
    CHECK(std::find(now.begin(), now.end(), loudest.back()) == now.end());

    audio.stopEffects();
    CHECK(audio.voices().empty());
    audio.play(bank, {at(Sound::kHumanSight, {300, 0}, 5, true)}, ear, 0);
    audio.play(bank, {at(Sound::kHumanPain, {300, 0}, 5, true)}, ear, 0);
    CHECK(audio.voices().size() == 1);
    audio.play(bank, {at(Sound::kPistol, {300, 0}, 5)}, ear, 0);
    CHECK(audio.voices().size() == 2);
    audio.play(bank, {at(Sound::kDroneSight, {300, 0}, 6, true), at(Sound::kDroneSight, {300, 10}, 7, true)}, ear, 0);
    CHECK(audio.voices().size() == 3);
    audio.play(bank, {at(Sound::kDronePain, {300, 0}, 7, true)}, ear, 0);
    CHECK(audio.voices().size() == 3);
}

// A system with pads, as a test sets them: readGamepad(i) is pads[i].
struct PadSystem : HeadlessSystem {
    std::vector<GamepadState> pads;
    std::shared_ptr<net::LoopbackNetwork> network; // its sockets, when set: machines in one test, together
    Error openUdp(uint16_t port, std::unique_ptr<net::UdpSocket> &out) override {
        if (!network)
            return HeadlessSystem::openUdp(port, out);
        out = network->open(port);
        return out ? Error::success() : Error::fail("The port is taken");
    }
    bool resolveHost(const std::string &host, uint32_t &ip) override {
        net::Address a;
        if (!net::parseAddress(host, 0, a))
            return false;
        ip = a.ip;
        return true;
    }
    bool readGamepad(GamepadState &out) override { return readGamepad(0, out); }
    bool readGamepad(int index, GamepadState &out) override {
        if (index < 0 || size_t(index) >= pads.size())
            return false;
        out = pads[size_t(index)];
        return true;
    }
};

// The demo, made in `tmp` with `things` as its things.ini, and played from New Game, a frame at a time at `fps`.
struct Run {
    Project project;
    Content content;
    Canvas canvas;
    Surface screen;
    GameTarget target;
    PadSystem sys;
    AudioOut audio;
    std::unique_ptr<Game> game;
    int fps;

    Run(const std::filesystem::path &tmp, int fps, bool lastMap, const std::string &things = "") : fps(fps) {
        const auto dir = tmp / ("game" + std::to_string(fps) + (lastMap ? "last" : ""));
        CHECK(!writeStarterProject(dir, false));
        if (!things.empty())
            std::ofstream(dir / kThingsFile) << things;
        CHECK(!Project::load(dir, project));
        // With the next map gone, the first map's exit ends the game.
        if (lastMap)
            std::filesystem::remove(project.mapFile("map02"));
        content.load(project);
        CHECK(!canvas.init());
        screen.create(1280, 800, PixelFormat::kRGBA32);
        canvas.target(screen);
        target.path = dir;
        target.savePath = dir / "saves"; // the next map's autosave goes there, not in the working folder
        game = std::make_unique<Game>(sys, content, target, audio, canvas);
        CHECK(!game->newGame(0, 0));
    }

    void frames(uint64_t millis) {
        for (const uint64_t end = sys.getMillis() + millis; sys.getMillis() < end;) {
            sys.delayMillis(1000 / uint32_t(fps));
            game->update(sys.getMillis());
            game->draw(screen);
        }
    }

    void key(EventType type, uint32_t which = key::kReturn) const {
        Event e;
        e.type = type;
        e.key = which;
        game->event(e);
    }

    // The mouse moved, in its own units: left and up are negative.
    void mouse(float x, float y) const {
        Event e;
        e.type = EventType::kMouseMove;
        e.moveX = x;
        e.moveY = y;
        game->event(e);
    }

    // Enter pressed and held a while, as a key is, then let go.
    void tap() {
        key(EventType::kKeyDown);
        frames(60);
        key(EventType::kKeyUp);
        frames(60);
    }

    // The exit switch used, as map01's test uses it.
    void exitMap() {
        frames(100);
        World &world = *game->world();
        world.placePlayer({832, 830}, kPi / 2);
        TickInput use;
        use.use = true;
        world.tick(use);
        frames(100);
    }
};

// Classic Rules: a death costs a life and starts the map again with a pistol and the score it started with; the
// last one lost, the game's over, to the title. A map's bonus is 10,000 for each of all its kills, items and
// secrets, and 500 a second under par, and goes on with the score to the next map, with the lives.
void testClassicRules(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    CHECK(!r.game->world()->rules().classic);
    r.game->options().classicRules = true;
    CHECK(!r.game->newGame(0, 0));
    r.frames(100);
    CHECK(r.game->world()->rules().classic && r.game->world()->playerState().lives == 3);
    const auto die = [&r] {
        World &w = *r.game->world();
        w.god = false;
        w.level().sectors[size_t(w.player().sector)].damage = 1000;
        for (int i = 0; i < 10 * kTicRate && w.player().health > 0; ++i)
            r.frames(20);
        CHECK(w.player().health <= 0);
        r.frames(1500);
        TickInput use;
        use.use = true;
        w.tick(use);
        r.frames(100);
    };
    {
        World &w = *r.game->world();
        w.giveAll();
        w.award(0, 1234);
    }
    die();
    CHECK(r.game->playing() && r.game->mapName() == "map01");
    {
        const World &w = *r.game->world();
        CHECK(w.playerState().lives == 2 && w.playerState().score == 0 && w.player().health == 100);
        CHECK(!w.playerState().weapons[kLauncher] && w.playerState().weapons[kPistol]);
    }
    die();
    CHECK(r.game->playing() && r.game->world()->playerState().lives == 1);
    die();
    CHECK(!r.game->playing() && !r.game->world());

    // Every kill and item but no secret, 20 seconds under par.
    Run b(tmp / "bonus", 60, false);
    b.game->options().classicRules = true;
    CHECK(!b.game->newGame(0, 0));
    b.frames(100);
    World &w = *b.game->world();
    w.god = true;
    w.killAll();
    const int par = int(w.time() / kTicRate) + 20;
    Game::Bonus bonus = Game::bonusFor(w, par);
    CHECK(bonus.kills == 10000 && bonus.items == 0 && bonus.secrets == 0 && bonus.time == 20 * 500);
    const int before = w.playerState().score;
    w.level().info.par = 0;
    b.exitMap();
    b.frames(3000);
    b.tap();
    b.frames(200);
    CHECK(b.game->playing() && b.game->mapName() == "map02");
    CHECK(b.game->world()->playerState().score == before + 10000 && b.game->world()->playerState().lives == 3);
}

// The pack's keys: R uses the chosen item, ] and [ choose through the pack; the chosen one is on a strip above
// the bar.
void testPackKeys(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    r.frames(100);
    World &w = *r.game->world();
    Inventory inv = w.inventory(0);
    inv.pack = {{"field_kit", 2}, {"shield_charge", 1}};
    w.carry(inv, 0);
    const auto press = [&r](uint32_t which) {
        r.key(EventType::kKeyDown, which);
        r.frames(50);
        r.key(EventType::kKeyUp, which);
        r.frames(50);
    };
    press('r');
    CHECK(w.playerState().message == "You don't need the field kit now." && w.playerState().pack[0].count == 2);
    press(']');
    CHECK(w.playerState().chosen == 1);
    press('r');
    CHECK(w.playerState().shieldTics > 0 && w.playerState().pack.size() == 1);
    press('[');
    CHECK(w.playerState().chosen == 0);
}

// Split screen: two players a half each, the second on the first pad, saved and loaded; the tally a row each.
void testSplitScreen(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    CHECK(!r.game->newSplitGame({PlayMode::kCoop, 2}, "map01", 0));
    CHECK(r.game->newSplitGame({PlayMode::kSingle, 2}, "map01", 0));
    r.frames(200);
    World &world = *r.game->world();
    CHECK(world.players() == 2 && world.rules().mode == PlayMode::kCoop);
    const std::vector<Panel> panels = r.game->panels(1280, 800);
    CHECK(panels.size() == 2 && panels[0].h == 400 && panels[1].y == 400 && panels[1].w == 1280);
    // Each half its own player's view: their two cameras are where they stand.
    CHECK(length(r.game->camera(1).pos - world.player(1).pos) < 0.01f);
    // The line between them.
    const uint8_t *edge = r.screen.row(400) + 640 * 4;
    CHECK(edge[0] == 80 && edge[1] == 190 && edge[2] == 180);

    const Vec2 first = world.player(0).pos;
    const Vec2 second = world.player(1).pos;
    GamepadState pad;
    pad.axes[1] = -1;
    r.sys.pads = {pad};
    r.frames(500);
    CHECK(length(world.player(1).pos - second) > 40);
    CHECK(length(world.player(0).pos - first) < 0.01f);

    r.sys.pads.clear();
    r.frames(50);
    // Where player 2 is as the save is made, as they may still be moving after.
    const Vec2 there = world.player(1).pos;
    r.key(EventType::kKeyDown, key::kF1 + 5); // quicksave
    r.frames(50);
    r.key(EventType::kKeyUp, key::kF1 + 5);
    CHECK(world.playerState(0).message == "Quicksaved.");
    SaveHeader saved;
    CHECK(!readSaveHeader(saveFile(r.target.savePath, kQuickSave), saved));
    CHECK(saved.label.find(", co-op for 2, ") != std::string::npos);
    // Player 2 walks on, then the quickload puts them back: a split screen game, both players as they were.
    r.sys.pads = {pad};
    r.frames(300);
    r.sys.pads.clear();
    CHECK(length(r.game->world()->player(1).pos - there) > 20);
    CHECK(!r.game->loadGame(kQuickSave));
    CHECK(r.game->world()->players() == 2 && r.game->world()->rules().mode == PlayMode::kCoop);
    CHECK(length(r.game->world()->player(1).pos - there) < 0.01f);
    CHECK(r.game->panels(1280, 800).size() == 2);

    r.exitMap();
    CHECK(!r.game->playing());
    r.frames(1000);
    r.tap();
    // The next map, both players still: a split game goes on as any other.
    CHECK(r.game->playing() && r.game->world()->players() == 2);
}

// A split screen game recorded from the pause menu, player 2 walking on the first pad: the demo keeps both
// players, and plays back split as it was played, player 2 going where they went.
void testSplitRecording(const std::filesystem::path &tmp) {
    Run r(tmp, 120, false);
    const auto press = [&](uint32_t which) {
        r.key(EventType::kKeyDown, which);
        r.frames(30);
        r.key(EventType::kKeyUp, which);
        r.frames(30);
    };
    CHECK(!r.game->newSplitGame({PlayMode::kCoop, 2}, "map01", 0));
    r.frames(100);
    press(key::kEscape);
    press(key::kUp);
    press(key::kReturn);
    CHECK(r.game->recording() && r.game->world()->players() == 2 && r.game->world()->time() < 30);
    const Vec2 from = r.game->world()->player(1).pos;
    // Set once the menus are gone: the first pad works them too.
    GamepadState pad;
    pad.axes[1] = -1;
    r.sys.pads = {pad};
    r.frames(1500);
    r.sys.pads.clear();
    r.frames(300);
    press(key::kEscape);
    press(key::kUp);
    r.key(EventType::kKeyDown, key::kReturn);
    r.frames(1);
    CHECK(!r.game->recording());
    const Vec2 stopped = r.game->world()->player(1).pos;
    const uint32_t ticks = r.game->world()->time();
    CHECK(length(stopped - from) > 40);
    Recording rec;
    CHECK(!readRecording(r.game->lastRecording(), rec));
    CHECK(rec.header.rules == GameRules({PlayMode::kCoop, 2}) && rec.ticks.size() == ticks);
    CHECK(std::all_of(rec.ticks.begin(), rec.ticks.end(), [](const RecordedTick &t) { return t.others.size() == 1; }));
    CHECK(std::any_of(rec.ticks.begin(), rec.ticks.end(),
                      [](const RecordedTick &t) { return !t.others.empty() && t.others[0].forward > 0.5f; }));

    CHECK(!r.game->playDemo(r.game->lastRecording()));
    for (int i = 0; i < 20 * 120 && r.game->playingDemo() && r.game->world()->time() < ticks; ++i)
        r.frames(1);
    CHECK(r.game->playingDemo() && r.game->world()->time() == ticks);
    CHECK(r.game->world()->players() == 2 && r.game->world()->player(1).pos == stopped);
    CHECK(r.game->panels(1280, 800).size() == 2);
}

// The lockstep test: each player's world on its own, all the same through a map's play and onto the next map.
void testLockstepSplit(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    CHECK(!r.game->newSplitGame({PlayMode::kCoop, 3}, "map01", 0, 50));
    LoopbackPlay *play = r.game->loopback();
    CHECK(play && play->players() == 3 && play->delay() == 5);
    if (!play)
        return;
    GamepadState pad;
    pad.axes[1] = -1;
    pad.axes[5] = 1; // firing
    GamepadState other;
    other.axes[0] = 1;
    r.sys.pads = {pad, other};
    r.key(EventType::kKeyDown, key::kUp);
    r.frames(1500);
    r.key(EventType::kKeyUp, key::kUp);
    r.frames(1500);
    World &first = *r.game->world();
    CHECK(&first == &play->world(0));
    CHECK(first.time() > 150);
    CHECK(!play->desync());
    // The others' worlds as far as the first's, and no more than its delay ahead.
    for (int p = 1; p < 3; ++p) {
        const uint32_t t = play->world(p).time();
        CHECK(t >= first.time() && t <= first.time() + uint32_t(play->delay()));
    }
    CHECK(play->lockstep(0).taken() == first.time());
    // One world changed on its own is told of.
    World &third = play->world(2);
    third.placePlayer(third.player(2).pos + Vec2{1, 0}, third.player(2).angle, 2);
    r.frames(1000);
    CHECK(play->desync() && play->desync()->player == 2);
    CHECK(first.playerState(0).message.starts_with("Out of step with player 3's world at tick "));

    r.sys.pads.clear();
    r.exitMap();
    r.frames(1000);
    r.tap();
    // The next map is played in lockstep as well, its worlds made afresh.
    CHECK(r.game->playing() && r.game->loopback());
    r.frames(1000);
    CHECK(r.game->loopback() && !r.game->loopback()->desync() && r.game->world()->time() > 50);
}

// A network deathmatch chosen in the host's lobby: the joiner is told, each machine shows the frags, and the delay
// is the lobby's.
void testNetworkDeathmatch(const std::filesystem::path &tmp) {
    auto network = net::LoopbackNetwork::create();
    Run a(tmp / "a", 60, false);
    Run b(tmp / "b", 60, false);
    a.sys.network = network;
    b.sys.network = network;
    const auto both = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 16) {
            a.frames(16);
            b.frames(16);
        }
    };
    const auto press = [&](uint32_t which) {
        a.key(EventType::kKeyDown, which);
        both(50);
        a.key(EventType::kKeyUp, which);
        both(50);
    };
    CHECK(!a.game->hostNetwork());
    CHECK(!b.game->joinNetwork({0x7f000001, kNetPort}));
    both(1000);
    // From Start up past the limits, skill, monsters and map to the game, which goes to a deathmatch.
    for (int i = 0; i < 6; ++i)
        press(key::kUp);
    press(key::kRight);
    both(1000);
    CHECK(b.game->network() && b.game->network()->settings().rules.mode == PlayMode::kDeathmatch);
    for (int i = 0; i < 6; ++i)
        press(key::kDown);
    const Menu *lobby = a.game->topMenu();
    CHECK(lobby && lobby->items[size_t(lobby->selected)].label == "Start");
    press(key::kReturn);
    both(1500);
    CHECK(a.game->world() && b.game->world());
    if (!a.game->world() || !b.game->world())
        return;
    CHECK(a.game->world()->rules().mode == PlayMode::kDeathmatch && b.game->world()->players() == 2);
    CHECK(a.game->network()->started().delay == b.game->network()->started().delay);
    CHECK(a.game->network()->started().delay >= 3 && a.game->network()->started().delay <= 4);
    CHECK(b.game->world()->time() > 40 && !b.game->network()->lockstep()->desync());
}

// A network game recorded on one machine from its pause menu, the game going on: from the world as it was, both
// players' inputs and their names kept. Played back on another machine, on its own, the world goes as it went,
// on one screen split between the two, the players' names kept.
void testNetworkRecording(const std::filesystem::path &tmp) {
    auto network = net::LoopbackNetwork::create();
    Run a(tmp / "a", 60, false);
    Run b(tmp / "b", 60, false);
    a.sys.network = network;
    b.sys.network = network;
    a.game->options().netName = "Ann";
    b.game->options().netName = "Bo";
    const auto both = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 16) {
            a.frames(16);
            b.frames(16);
        }
    };
    const auto press = [&](uint32_t which) {
        b.key(EventType::kKeyDown, which);
        both(50);
        b.key(EventType::kKeyUp, which);
        both(50);
    };
    CHECK(!a.game->hostNetwork());
    CHECK(!b.game->joinNetwork({0x7f000001, kNetPort}));
    both(1000);
    CHECK(a.game->startNetwork());
    both(1500);
    World *wb = b.game->world();
    CHECK(wb && wb->players() == 2);
    if (!wb)
        return;
    press(key::kEscape);
    press(key::kUp);
    press(key::kReturn);
    CHECK(b.game->recording() && !b.game->topMenu() && wb->time() > 60);
    CHECK(b.game->world() == wb); // not started again
    const Vec2 from = wb->player(1).pos;
    b.key(EventType::kKeyDown, key::kUp);
    both(1500);
    b.key(EventType::kKeyUp, key::kUp);
    both(500);
    // Bo's machine alone: waiting for Ann's input, its world stops, so the recording is stopped on its last tick.
    const auto alone = [&](uint32_t which) {
        b.key(EventType::kKeyDown, which);
        b.frames(50);
        b.key(EventType::kKeyUp, which);
        b.frames(50);
    };
    b.frames(300);
    const uint32_t end = wb->time();
    alone(key::kEscape);
    alone(key::kUp);
    alone(key::kReturn);
    CHECK(!b.game->recording() && wb->time() == end);
    Recording rec;
    CHECK(!readRecording(b.game->lastRecording(), rec));
    CHECK(rec.header.rules.players == 2 && rec.header.names == std::vector<std::string>({"Ann", "Bo"}));
    CHECK(!rec.header.start.empty() && rec.ticks.size() > 120);
    const uint32_t checksum = wb->checksum();
    const Vec2 stopped = wb->player(1).pos;
    CHECK(length(stopped - from) > 40);

    Run c(tmp / "c", 120, false);
    CHECK(!c.game->playDemo(b.game->lastRecording()));
    CHECK(c.game->playingDemo() && c.game->world()->players() == 2);
    CHECK(c.game->world()->time() + rec.ticks.size() == end);
    for (int i = 0; i < 20 * 120 && c.game->playingDemo() && c.game->world()->time() < end; ++i)
        c.frames(1);
    CHECK(c.game->playingDemo() && c.game->world()->time() == end);
    if (!c.game->world())
        return;
    CHECK(c.game->world()->checksum() == checksum && c.game->world()->player(1).pos == stopped);
    CHECK(c.game->panels(1280, 800).size() == 2);
}

// A network game of two machines: one hosts, the other joins its lobby by address, and both play the host's game,
// each its own player in its own world, kept in step; a menu doesn't stop it; one leaving ends it for the other.
void testNetworkGame(const std::filesystem::path &tmp) {
    auto network = net::LoopbackNetwork::create();
    Run a(tmp / "a", 60, false);
    Run b(tmp / "b", 60, false);
    a.sys.network = network;
    b.sys.network = network;
    a.game->options().netName = "Ann";
    b.game->options().netName = "Bo";
    const auto both = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 16) {
            a.frames(16);
            b.frames(16);
        }
    };
    CHECK(!a.game->hostNetwork());
    CHECK(a.game->topMenu() && a.game->topMenu()->title == "Hosting a Game");
    // Nobody to play with, nothing starts.
    CHECK(!a.game->startNetwork());
    CHECK(!b.game->joinNetwork({0x7f000001, kNetPort}));
    both(1000);
    NetSession *host = a.game->network();
    NetSession *joiner = b.game->network();
    CHECK(host && joiner);
    if (!host || !joiner)
        return;
    CHECK(host->names() == std::vector<std::string>({"Ann", "Bo"}) && joiner->me() == 1);
    CHECK(joiner->state() == NetSession::State::kLobby && joiner->settings().map == "map01");
    CHECK(a.game->startNetwork());
    both(1500);
    World *wa = a.game->world();
    World *wb = b.game->world();
    CHECK(wa && wb && wa->players() == 2 && wb->players() == 2 && wa->rules().mode == PlayMode::kCoop);
    CHECK(b.game->me() == 1 && wb->time() > 40);
    if (!wa || !wb)
        return;
    // Each sees from their own player, on the whole screen.
    CHECK(b.game->panels(1280, 800).size() == 1);
    CHECK(length(b.game->camera(1).pos - wb->player(1).pos) < 0.01f);

    // Ann's keys move Ann, in both worlds; Bo's, Bo: away from each other, side by side as they start.
    const Vec2 annFrom = wb->player(0).pos;
    const Vec2 boFrom = wa->player(1).pos;
    a.key(EventType::kKeyDown, key::kDown);
    b.key(EventType::kKeyDown, key::kUp);
    both(1500);
    a.key(EventType::kKeyUp, key::kDown);
    b.key(EventType::kKeyUp, key::kUp);
    both(500);
    CHECK(length(wb->player(0).pos - annFrom) > 40 && length(wa->player(0).pos - annFrom) > 40);
    CHECK(length(wa->player(1).pos - boFrom) > 40);
    CHECK(host->lockstep() && !host->lockstep()->desync() && !joiner->lockstep()->desync());

    // Under Bo's menu, the game goes on, and Ann's not kept waiting.
    b.key(EventType::kKeyDown, key::kEscape);
    both(100);
    b.key(EventType::kKeyUp, key::kEscape);
    const uint32_t before = wa->time();
    both(1000);
    CHECK(b.game->topMenu() && wa->time() > before + 40 && wb->time() > before + 30);

    // Saving isn't offered.
    a.key(EventType::kKeyDown, key::kF1 + 5);
    both(50);
    a.key(EventType::kKeyUp, key::kF1 + 5);
    CHECK(wa->playerState(0).message == "A network game can't be saved.");

    // Bo says something, the game going on while he types; both read it, and the worlds call him by his name.
    b.key(EventType::kKeyDown, key::kEscape);
    both(50);
    b.key(EventType::kKeyUp, key::kEscape);
    both(50);
    CHECK(!b.game->topMenu());
    b.key(EventType::kKeyDown, uint32_t('t'));
    both(50);
    b.key(EventType::kKeyUp, uint32_t('t'));
    CHECK(b.game->topMenu() && b.game->topMenu()->title == "Say");
    const uint32_t typing = wa->time();
    Event text;
    text.type = EventType::kTextInput;
    std::snprintf(text.text, sizeof text.text, "%s", "Go left.");
    b.game->event(text);
    both(500);
    CHECK(wa->time() > typing + 20 && wb->time() > typing + 10);
    b.key(EventType::kKeyDown, key::kReturn);
    both(50);
    b.key(EventType::kKeyUp, key::kReturn);
    both(500);
    CHECK(!b.game->topMenu());
    CHECK(a.game->chatShown() == std::vector<std::string>({"Bo: Go left."}));
    CHECK(b.game->chatShown() == std::vector<std::string>({"Bo: Go left."}));
    CHECK(wa->nameOf(1) == "Bo" && wb->nameOf(0) == "Ann");

    // The exit used, on both: each tally goes on by itself after ten seconds, to the next map for both.
    for (Run *r : {&a, &b}) {
        World &w = *r->game->world();
        w.placePlayer({832, 830}, kPi / 2);
        TickInput use;
        use.use = true;
        w.tick(use);
    }
    both(500);
    CHECK(!a.game->playing() && !b.game->playing());
    both(11000);
    CHECK(a.game->playing() && b.game->playing());
    if (!a.game->playing() || !b.game->playing())
        return;
    both(1000);
    CHECK(b.game->world() && b.game->world()->players() == 2 && b.game->world()->time() > 30);
    CHECK(a.game->network() && a.game->network()->lockstep() && !a.game->network()->lockstep()->desync());
    CHECK(b.game->world() && b.game->world()->level().info.title == a.game->world()->level().info.title);

    // Bo goes; Ann is told, back at the title.
    b.game.reset();
    a.frames(500);
    CHECK(!a.game->network() && !a.game->playing());
    CHECK(a.game->topMenu() && a.game->topMenu()->footer == "Bo left the game.");
}

// The tally takes no key to go on for its first half second, at 30 frames a second as at 240.
void testTallyPace(const std::filesystem::path &tmp) {
    for (const int fps : {30, 240}) {
        Run r(tmp, fps, false);
        r.exitMap();
        CHECK(!r.game->playing());
        r.frames(200);
        r.key(EventType::kKeyDown);
        r.key(EventType::kKeyUp);
        r.frames(50);
        CHECK(!r.game->playing());
        r.frames(300);
        r.key(EventType::kKeyDown);
        r.key(EventType::kKeyUp);
        r.frames(100);
        CHECK(r.game->playing());
    }
}

// The ending holds its first second, though the key that left the tally is still down; then a key goes on.
void testFinale(const std::filesystem::path &tmp) {
    Run r(tmp, 60, true);
    r.exitMap();
    r.frames(600);
    r.tap();
    CHECK(!r.game->playing());
    // Had the ending gone by, these would be New Game and its skill on the title.
    r.tap();
    r.tap();
    CHECK(!r.game->playing());
    r.frames(1000);
    r.tap();
    r.tap();
    r.tap();
    CHECK(r.game->playing());
}

// Leaves the tally once it takes a key, onto the next map.
void throughTally(Run &r) {
    r.frames(600);
    r.key(EventType::kKeyDown);
    r.key(EventType::kKeyUp);
    r.frames(100);
}

// From one map to the next the player keeps their health, armour, weapons, ammunition, backpack and the weapon in
// hand, but not their keys or powerups (gameplay.md).
void testCarried(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    r.frames(100);
    World &first = *r.game->world();
    first.giveAll();
    first.revealMap();
    TickInput pick;
    pick.weapon = 4;
    first.tick(pick);
    const Inventory had = first.inventory();
    CHECK(had.weapon == 4 && had.backpack && had.armor == 200);
    r.exitMap();
    throughTally(r);
    CHECK(r.game->playing());
    const World &next = *r.game->world();
    CHECK(next.level().info.title == "Reactor Depths");
    const PlayerState &ps = next.playerState();
    CHECK(next.player().health == had.health);
    CHECK(ps.armor == 200 && ps.armorClass == 2);
    CHECK(ps.weapons == had.weapons);
    CHECK(ps.ammo == had.ammo && ps.maxAmmo == had.maxAmmo);
    CHECK(ps.backpack);
    CHECK(ps.weapon == 4);
    CHECK(ps.keys == (std::array<bool, 3>{}));
    CHECK(!ps.scanner);
    CHECK(ps.kills == 0 && ps.secrets == 0);
}

// A secret exit goes to the map's secret next map; an ordinary exit of the same map to its next.
void testSecretExit(const std::filesystem::path &tmp) {
    for (const bool secret : {false, true}) {
        Run r(tmp / (secret ? "secret" : "plain"), 60, false);
        r.frames(100);
        Level &level = r.game->world()->level();
        level.info.secretNext = "map03";
        int exits = 0;
        for (Wall &w : level.walls)
            if (w.special.action == Action::kExit && secret) {
                w.special.action = Action::kSecretExit;
                ++exits;
            }
        CHECK(exits == (secret ? 1 : 0));
        r.exitMap();
        throughTally(r);
        CHECK(r.game->playing());
        CHECK(r.game->world()->level().info.title == (secret ? "Command Spire" : "Reactor Depths"));
    }
}

// Sets off a travel to `floor` from where the player is: a long enough one-sided wall of their room with no special
// of its own made one, the player put before it, facing it, and pressing Use.
void travelFrom(Run &r, int floor) {
    World &world = *r.game->world();
    Level &level = world.level();
    const int sector = world.player().sector;
    for (Wall &w : level.walls) {
        if (w.twoSided() || w.front != sector || w.special)
            continue;
        const Vec2 a = level.start(w);
        const Vec2 d = level.end(w) - a;
        const float len = length(d);
        if (len < 64)
            continue;
        const Vec2 mid = a + d * 0.5f;
        for (const float side : {1.0f, -1.0f}) {
            const Vec2 at = mid + Vec2{-d.y, d.x} * (side * 24 / len);
            if (level.sectorAt(at) != sector)
                continue;
            w.special = {Trigger::kUseRepeat, Action::kTravel};
            w.tag = floor;
            world.placePlayer(at, angleOf(mid - at));
            TickInput use;
            use.use = true;
            world.tick(use);
            r.frames(100);
            return;
        }
    }
    test::fail("no wall to travel from");
}

// Where the player comes to on `map` from floor `from`: the first destination tagged so, if there's one.
const Thing *destination(const Level &map, int from) {
    for (const Thing &t : map.things)
        if (t.type == "teleport_dest" && t.tag == from)
            return &t;
    return nullptr;
}

// An episode's floors: travelling goes to another without a tally, carrying what the player has; the floor left is
// kept as it was, and come back to so; one is come to at its destination for the floor left, or where it was left;
// the floors offered are those reached and the next; a death starts a floor again as it was come to; a save keeps
// them all; and an exit from one ends them, as a travel from a map that isn't one goes nowhere.
void testFloors(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    r.content.project.episodes[0].floors = {"map01", "map02", "MAP03"};
    // Floor 2 has a destination for those coming from floor 1.
    Level two;
    CHECK(!loadMap(r.project.mapFile("map02"), r.content.textures, two));
    if (!destination(two, 1)) {
        const auto start =
            std::find_if(two.things.begin(), two.things.end(), [](const Thing &t) { return t.type == "player1"; });
        CHECK(start != two.things.end());
        const Vec2 at = start->pos + direction(radians(start->angle)) * 48;
        CHECK(two.sectorAt(at) != kNone);
        two.things.push_back({"teleport_dest", at, 180, thingflag::kAllSkills, 1});
        CHECK(!saveMap(r.project.mapFile("map02"), two, r.content.textures));
    }
    const Vec2 arrival = destination(two, 1)->pos;
    const float facing = radians(destination(two, 1)->angle);
    r.frames(100);

    // Floor 3 isn't offered before floor 2 is reached: Down from floor 2 goes past it, to Stay Here.
    travelFrom(r, 0);
    CHECK(r.game->menuTitle() == "Floors" && !r.game->playing());
    r.key(EventType::kKeyDown, key::kDown);
    r.frames(50);
    r.key(EventType::kKeyUp, key::kDown);
    r.frames(50);
    r.tap();
    CHECK(r.game->playing() && r.game->mapName() == "map01" && r.game->keptFloors().left.empty());

    World &one = *r.game->world();
    one.giveAll();
    one.killAll();
    const int kills = one.playerState().kills;
    CHECK(kills > 0);
    const Inventory had = one.inventory();
    travelFrom(r, 2);
    CHECK(r.game->playing() && r.game->mapName() == "map02");
    CHECK(r.game->keptFloors().left.size() == 1 && r.game->keptFloors().left[0].first == "map01");
    CHECK(!r.game->keptFloors().arrival.empty());
    {
        World &w = *r.game->world();
        CHECK(length(w.player().pos - arrival) < 1);
        CHECK(std::fabs(wrapAngle(w.player().angle - facing)) < 1e-3f);
        const Inventory now = w.inventory();
        CHECK(now.weapons == had.weapons && now.ammo == had.ammo && now.armor == had.armor);
        CHECK(w.playerState().kills == 0);
    }

    // A death on floor 2 starts it again as it was come to.
    {
        World &w = *r.game->world();
        w.level().sectors[size_t(w.player().sector)].damage = 1000;
        for (int i = 0; i < 10 * kTicRate && w.player().health > 0; ++i)
            r.frames(20);
        CHECK(w.player().health <= 0);
        r.frames(1500);
        TickInput use;
        use.use = true;
        w.tick(use);
        r.frames(100);
    }
    CHECK(r.game->playing() && r.game->mapName() == "map02");
    CHECK(length(r.game->world()->player().pos - arrival) < 1);
    CHECK(r.game->world()->player().health == had.health);
    CHECK(r.game->world()->level().sectors[size_t(r.game->world()->player().sector)].damage != 1000);

    // Back to floor 1: as it was left, its monsters still dead.
    travelFrom(r, 1);
    CHECK(r.game->mapName() == "map01");
    CHECK(r.game->world()->playerState().kills == kills);
    CHECK(r.game->keptFloors().left.size() == 1 && r.game->keptFloors().left[0].first == "map02");

    // The panel now offers floor 2, which it opens on, and floor 3 above the highest reached.
    travelFrom(r, 0);
    CHECK(r.game->menuTitle() == "Floors");
    r.tap();
    CHECK(r.game->mapName() == "map02");
    travelFrom(r, 0);
    r.tap();
    CHECK(r.game->mapName() == "MAP03" && r.game->keptFloors().left.size() == 2);

    // The save made coming to a floor keeps the others.
    travelFrom(r, 1);
    CHECK(r.game->mapName() == "map01");
    CHECK(!r.game->loadGame(kAutoSave));
    CHECK(r.game->mapName() == "map01" && r.game->keptFloors().left.size() == 2);
    CHECK(r.game->world()->playerState().kills == kills);
    r.frames(100);
    travelFrom(r, 3);
    CHECK(r.game->mapName() == "MAP03");

    // A floor not in the list, or a map that isn't one, goes nowhere.
    travelFrom(r, 4);
    CHECK(r.game->playing() && r.game->mapName() == "MAP03");
    CHECK(r.game->world()->playerState().message.find("There's no floor 4.") != std::string::npos);
    r.content.project.episodes[0].floors = {"map02"};
    travelFrom(r, 1);
    CHECK(r.game->playing() && r.game->mapName() == "MAP03");
    CHECK(r.game->world()->playerState().message.find("isn't one of the episode's floors") != std::string::npos);

    // An exit ends the floors: the next map starts with none kept.
    r.content.project.episodes[0].floors = {"map01", "map02", "MAP03"};
    travelFrom(r, 1);
    CHECK(r.game->mapName() == "map01");
    r.exitMap();
    CHECK(!r.game->playing() && r.game->keptFloors().left.empty());
    throughTally(r);
    CHECK(r.game->playing() && r.game->mapName() == "map02" && r.game->keptFloors().left.empty());
}

bool nearly(float a, float b) {
    return std::fabs(a - b) < 1e-4f;
}

bool sameWay(float a, float b) {
    return std::fabs(wrapAngle(a - b)) < 1e-4f;
}

// The view turns and looks with the mouse as it moves, before a tick takes the motion, the world only as it does;
// that tick moves the view no further; and a dead player's view doesn't follow the mouse.
void testMouseView(const std::filesystem::path &tmp) {
    Run r(tmp, 240, false);
    r.frames(300);
    World &world = *r.game->world();
    world.god = true;
    const float angle = world.player().angle;
    const float pitch = world.playerState().pitch;
    const Camera before = r.game->camera();
    CHECK(sameWay(before.angle, angle));
    r.mouse(-40, -30);
    r.game->update(r.sys.getMillis()); // no time gone, so no tick
    CHECK(world.player().angle == angle);
    CHECK(world.playerState().pitch == pitch);
    const Camera shown = r.game->camera();
    CHECK(sameWay(shown.angle, angle + 40 * 0.0025f));
    CHECK(nearly(shown.pitch, pitch + 30 * 0.0016f));
    for (const uint32_t at = world.time(); world.time() < at + 3;) {
        r.sys.delayMillis(1);
        r.game->update(r.sys.getMillis());
        CHECK(sameWay(r.game->camera().angle, shown.angle));
        CHECK(nearly(r.game->camera().pitch, shown.pitch));
    }
    CHECK(sameWay(world.player().angle, shown.angle));
    CHECK(nearly(world.playerState().pitch, shown.pitch));

    // Looked up past the most there is: the view stops there, as the world does.
    r.mouse(0, -1000);
    r.game->update(r.sys.getMillis());
    CHECK(nearly(r.game->camera().pitch, rules::kMaxPitch));
    r.frames(20);
    CHECK(nearly(world.playerState().pitch, rules::kMaxPitch));
    CHECK(nearly(r.game->camera().pitch, rules::kMaxPitch));

    // Killed by their own rockets, fired at the closed door ahead.
    world.god = false;
    world.giveAll();
    world.placePlayer({480, 192}, 0);
    TickInput fire;
    fire.weapon = kLauncher;
    for (int i = 0; i < 2000 && world.player().health > 0; ++i) {
        world.tick(fire);
        fire.weapon = -1;
        fire.fire = i > kTicRate && i % 30 == 0;
    }
    CHECK(world.player().health <= 0);
    const Camera dead = r.game->camera();
    r.mouse(-40, -30);
    r.game->update(r.sys.getMillis());
    CHECK(r.game->camera().angle == dead.angle);
    CHECK(r.game->camera().pitch == dead.pitch);
}

// What decides play, a tick at a time: every actor, the player's view and every sector.
std::vector<float> fingerprint(const World &world) {
    std::vector<float> f;
    for (const Actor &a : world.actors())
        f.insert(f.end(), {a.pos.x, a.pos.y, a.z, a.angle, float(a.state), float(a.health), float(a.flags)});
    const PlayerState &ps = world.playerState();
    f.insert(f.end(), {ps.pitch, ps.viewHeight, ps.bob, ps.bobPhase});
    for (const Sector &s : world.level().sectors)
        f.insert(f.end(), {s.floorZ, s.ceilZ, float(s.light)});
    return f;
}

// The same keys held, the world's ticks are the same drawn at 30 frames a second as at 240.
void testFrameRate(const std::filesystem::path &tmp) {
    std::map<uint32_t, std::vector<float>> ticks[2];
    for (int run = 0; run < 2; ++run) {
        const int fps = run == 0 ? 30 : 240;
        Run r(tmp, fps, false);
        r.game->update(r.sys.getMillis()); // in play: keys held from here count
        for (const uint32_t k : {key::kUp, key::kLeft, key::kPageUp})
            r.key(EventType::kKeyDown, k);
        for (const uint64_t end = r.sys.getMillis() + 1500; r.sys.getMillis() < end;) {
            r.sys.delayMillis(1000 / uint32_t(fps));
            r.game->update(r.sys.getMillis());
            r.game->draw(r.screen);
            ticks[run][r.game->world()->time()] = fingerprint(*r.game->world());
        }
    }
    int compared = 0;
    for (const auto &[time, state] : ticks[0])
        if (const auto other = ticks[1].find(time); other != ticks[1].end()) {
            CHECK(other->second == state);
            ++compared;
        }
    CHECK(compared > 40);
    CHECK(ticks[0].rbegin()->second != ticks[0].begin()->second); // it moved
}

// The status bar names a weapon with no ammunition to count in the ammunition's slot, whichever weapon it is.
void testNoAmmoWeapon(const std::filesystem::path &tmp) {
    const auto bar = [&](const std::string &label) {
        Run r(tmp / label, 60, false, "[weapon:pistol]\nammo=none\nlabel=" + label + "\n");
        r.frames(100);
        CHECK(r.game->world() && r.game->world()->playerState().weapon == kPistol);
        // Below the weapon's label, at 800 pixels high.
        return std::vector<uint8_t>(r.screen.row(740), r.screen.row(r.screen.h));
    };
    CHECK(bar("Sidearm") != bar("Revolver"));
}

// A tick that teleports the player while the mouse looks up is drawn as it left the view, not looked past it and
// eased back.
void testMouseThroughTeleport(const std::filesystem::path &tmp) {
    Run r(tmp, 240, false);
    Level map02;
    CHECK(!loadMap(r.project.mapFile("map02"), r.content.textures, map02));
    Camera from;
    from.pos = {384, 1420};
    from.angle = kPi / 2;
    r.game->testPlay(map02, "map02", from, 0);
    r.game->update(r.sys.getMillis());
    r.key(EventType::kKeyDown, key::kUp);
    World &world = *r.game->world();
    bool teleported = false;
    for (int i = 0; i < 400 && !teleported; ++i) {
        r.mouse(0, -4);
        r.sys.delayMillis(4);
        r.game->update(r.sys.getMillis());
        teleported = length(world.player().pos - Vec2{64, 960}) < 32;
    }
    CHECK(teleported);
    CHECK(world.playerState().pitch > 0);
    for (int i = 0; i < 4; ++i) {
        CHECK(nearly(r.game->camera().pitch, world.playerState().pitch));
        CHECK(sameWay(r.game->camera().angle, world.player().angle));
        r.sys.delayMillis(4);
        r.game->update(r.sys.getMillis());
    }
}

// Updates until a tick has been played, a millisecond at a time.
void untilTick(Run &r) {
    for (const uint32_t at = r.game->world()->time(); r.game->world()->time() == at;) {
        r.sys.delayMillis(1);
        r.game->update(r.sys.getMillis());
    }
}

// Looked up past the most there is by a tick, then down before the next: the view looks down as the mouse moves,
// not held at the top until the tick. And looked up just before a tick that centres the view: it eases level from
// where it was drawn, not from where it was before the mouse moved.
void testMouseLookFromTop(const std::filesystem::path &tmp) {
    Run r(tmp, 240, false);
    r.frames(300);
    World &world = *r.game->world();
    world.god = true;
    untilTick(r);
    r.mouse(0, -1000);
    untilTick(r);
    CHECK(nearly(world.playerState().pitch, rules::kMaxPitch));
    r.mouse(0, 60);
    r.game->update(r.sys.getMillis()); // no time gone, so no tick
    const float down = rules::kMaxPitch - 60 * 0.0016f;
    CHECK(nearly(r.game->camera().pitch, down));
    untilTick(r);
    CHECK(nearly(world.playerState().pitch, down));

    r.mouse(0, -30);
    r.game->update(r.sys.getMillis());
    const float shown = r.game->camera().pitch;
    CHECK(nearly(shown, down + 30 * 0.0016f));
    r.key(EventType::kKeyDown, key::kEnd);
    untilTick(r);
    r.key(EventType::kKeyUp, key::kEnd);
    CHECK(world.playerState().pitch == 0);
    CHECK(r.game->camera().pitch > down); // a millisecond in: barely eased from shown, above where the mouse found it
}

// The mouse's motion drawn before a tick takes it, then Escape: the paused view keeps it, not turned back, and the
// first tick after the menu takes it. A quickload that finds no quicksave keeps it too.
void testMouseIntoPause(const std::filesystem::path &tmp) {
    Run r(tmp, 240, false);
    r.frames(300);
    World &world = *r.game->world();
    world.god = true;
    untilTick(r);
    const float angle = world.player().angle;
    r.mouse(-40, 0);
    r.game->update(r.sys.getMillis()); // no time gone, so no tick
    const float shown = r.game->camera().angle;
    CHECK(sameWay(shown, angle + 40 * 0.0025f));
    r.key(EventType::kKeyDown, key::kEscape);
    r.game->update(r.sys.getMillis());
    r.key(EventType::kKeyUp, key::kEscape);
    CHECK(!r.game->playing());
    CHECK(world.player().angle == angle);
    CHECK(sameWay(r.game->camera().angle, shown));
    r.frames(100);
    CHECK(sameWay(r.game->camera().angle, shown));
    r.key(EventType::kKeyDown, key::kEscape);
    r.frames(20);
    r.key(EventType::kKeyUp, key::kEscape);
    CHECK(r.game->playing());
    untilTick(r);
    CHECK(sameWay(world.player().angle, shown));
    CHECK(sameWay(r.game->camera().angle, shown));

    r.mouse(-40, 0);
    r.game->update(r.sys.getMillis());
    const float again = r.game->camera().angle;
    CHECK(sameWay(again, shown + 40 * 0.0025f));
    r.key(EventType::kKeyDown, key::kF1 + 8); // quickload
    r.game->update(r.sys.getMillis());
    r.key(EventType::kKeyUp, key::kF1 + 8);
    CHECK(r.game->world() == &world); // there's no quicksave
    CHECK(sameWay(r.game->camera().angle, again));
    untilTick(r);
    CHECK(sameWay(world.player().angle, again));
}

// Walking and turning with the keys, paused late in a tick and resumed: the view goes on from where the pause held
// it, not back towards the last tick's start.
void testResumeFromPause(const std::filesystem::path &tmp) {
    Run r(tmp, 144, false);
    r.game->update(r.sys.getMillis());
    r.key(EventType::kKeyDown, key::kUp);
    r.key(EventType::kKeyDown, key::kLeft);
    r.frames(500);
    World &world = *r.game->world();
    world.god = true;
    untilTick(r);
    r.sys.delayMillis(14); // nearly the next tick
    r.game->update(r.sys.getMillis());
    const Vec2 along = world.player().pos - world.player().prevPos;
    CHECK(length(along) > 1);
    const Camera before = r.game->camera();
    r.key(EventType::kKeyDown, key::kEscape);
    r.sys.delayMillis(7);
    r.game->update(r.sys.getMillis());
    CHECK(!r.game->playing());
    r.key(EventType::kKeyUp, key::kEscape);
    r.sys.delayMillis(7);
    r.game->update(r.sys.getMillis());
    r.key(EventType::kKeyDown, key::kEscape);
    r.sys.delayMillis(7);
    r.game->update(r.sys.getMillis());
    r.key(EventType::kKeyUp, key::kEscape);
    CHECK(sameWay(r.game->camera().angle, before.angle));
    r.sys.delayMillis(7);
    r.game->update(r.sys.getMillis());
    CHECK(r.game->playing());
    const Camera resumed = r.game->camera();
    CHECK(dot(resumed.pos - before.pos, along) >= 0);
    CHECK(wrapAngle(resumed.angle - before.angle) >= 0);
}

// Saving over a used slot asks first, as do Restart after a few seconds on the map, and Load and Quit to the Title
// after a few seconds since the last save; No, chosen first, changes nothing.
void testConfirm(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    const auto press = [&](uint32_t which, int times = 1) {
        for (int i = 0; i < times; ++i) {
            r.key(EventType::kKeyDown, which);
            r.frames(50);
            r.key(EventType::kKeyUp, which);
            r.frames(50);
        }
    };
    // The pause menu's lines: Resume, Save Game, Load Game, Options, Restart the Map, Cheats, Quit to the Title.
    const auto pauseLine = [&](int line) {
        press(key::kEscape);
        CHECK(r.game->menuTitle() == "Paused");
        press(key::kDown, line);
        press(key::kReturn);
    };
    r.game->world()->god = true;
    r.frames(100);
    pauseLine(6);
    CHECK(r.game->world() == nullptr); // the map just started: nothing to lose
    CHECK(!r.game->newGame(0, 0));
    r.game->world()->god = true;
    r.frames(6000);
    const uint32_t played = r.game->world()->time();
    pauseLine(6);
    CHECK(r.game->menuTitle() == "Are You Sure?");
    press(key::kReturn); // No
    CHECK(r.game->menuTitle() == "Paused");
    CHECK(r.game->world() != nullptr && r.game->world()->time() == played);
    press(key::kEscape);
    CHECK(r.game->playing());

    pauseLine(1);
    CHECK(r.game->menuTitle() == "Save Game");
    press(key::kReturn);
    CHECK(r.game->menuTitle() == "Name the Save");
    press(key::kReturn); // slot 1, empty: saved once named
    CHECK(r.game->playing());
    pauseLine(1);
    press(key::kReturn);
    press(key::kReturn);
    CHECK(r.game->menuTitle() == "Are You Sure?");
    press(key::kUp);
    press(key::kReturn); // Yes
    CHECK(r.game->playing());
    // Just saved: Load asks nothing, but Restart still would lose the map's play.
    pauseLine(4);
    CHECK(r.game->menuTitle() == "Are You Sure?");
    press(key::kEscape);
    CHECK(r.game->menuTitle() == "Paused");
    press(key::kEscape);
    r.frames(6000);
    pauseLine(2);
    CHECK(r.game->menuTitle() == "Load Game");
    press(key::kReturn);
    CHECK(r.game->menuTitle() == "Are You Sure?");
    press(key::kUp);
    press(key::kReturn);
    CHECK(r.game->playing());
    CHECK(r.game->world()->time() < played + 7 * kTicRate);
    pauseLine(6);
    CHECK(r.game->world() == nullptr); // just loaded
}

// A save named as typed, keys that are menu bindings (W, Space) typing too, Backspace taking whole characters
// off and Escape going back unsaved; it keeps a picture of the view and when it was written, which the Load menu
// shows beside its slot. A version 6 save, with no picture, still loads.
void testSaveNames(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    const auto press = [&](uint32_t which) {
        r.key(EventType::kKeyDown, which);
        r.frames(50);
        r.key(EventType::kKeyUp, which);
        r.frames(50);
    };
    const auto type = [&](const char *text) {
        Event e;
        e.type = EventType::kTextInput;
        std::snprintf(e.text, sizeof e.text, "%s", text);
        r.game->event(e);
        r.frames(20);
    };
    r.game->world()->god = true;
    r.frames(1000);
    press(key::kEscape);
    press(key::kDown);
    press(key::kReturn);
    CHECK(r.game->menuTitle() == "Save Game");
    press(key::kReturn);
    CHECK(r.game->menuTitle() == "Name the Save");
    for (int i = 0; i < 40; ++i)
        r.key(EventType::kKeyDown, key::kBackspace);
    press(key::kEscape);
    CHECK(r.game->menuTitle() == "Save Game");
    press(key::kReturn);
    for (int i = 0; i < 60; ++i)
        r.key(EventType::kKeyDown, key::kBackspace);
    type("Wide w");
    type(" \xc3\xa9");
    r.key(EventType::kKeyDown, key::kBackspace); // the é, both its bytes
    r.key(EventType::kKeyDown, key::kBackspace); // and the space
    type("ay");
    CHECK(r.game->menuTitle() == "Name the Save");
    press(key::kReturn);
    CHECK(r.game->playing());

    SaveHeader h;
    CHECK(!readSaveHeader(saveFile(r.target.savePath, "slot1"), h));
    CHECK(h.label == "Wide way");
    CHECK(h.thumbnail.w == kThumbnailWidth && h.thumbnail.h > 0 && h.thumbnail.h < kThumbnailWidth);
    CHECK(h.written > 0);
    // The picture is the view, not blank.
    CHECK(std::count(h.thumbnail.px.begin(), h.thumbnail.px.end(), h.thumbnail.px[0]) < int(h.thumbnail.px.size()));
    const auto listed = listSaves(r.target.savePath, r.project.title);
    CHECK(std::any_of(listed.begin(), listed.end(), [](const SavedGameInfo &s) { return s.label == "Wide way"; }));

    // The Load menu, its box beside showing slot 1, is drawn without trouble.
    press(key::kEscape);
    press(key::kDown);
    press(key::kDown);
    press(key::kReturn);
    CHECK(r.game->menuTitle() == "Load Game");
    r.frames(100);
    press(key::kEscape);
    press(key::kEscape);

    // Versions 6 and 7, as older Stratas wrote: read and played, 6 with no picture, neither with noises.
    for (const uint32_t version : {6u, 7u}) {
        CHECK(!writeSave(r.target.savePath, "slot2", h, Inventory(), *r.game->world(), version));
        SaveHeader old;
        CHECK(!readSaveHeader(saveFile(r.target.savePath, "slot2"), old));
        CHECK(old.label == "Wide way" && (old.thumbnail.w == 0) == (version == 6));
        CHECK(!r.game->loadGame("slot2"));
    }
    // Older, or newer, aren't read.
    std::ifstream in(saveFile(r.target.savePath, "slot2"), std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    SaveHeader old;
    for (const uint8_t version : {uint8_t(5), uint8_t(kSaveVersion + 1)}) {
        bytes[8] = version;
        std::ofstream(saveFile(r.target.savePath, "slot3"), std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        CHECK(readSaveHeader(saveFile(r.target.savePath, "slot3"), old));
    }
    CHECK(writeSave(r.target.savePath, "slot3", h, Inventory(), *r.game->world(), 5));
}

// Options ends in Controls, a page too long for the screen that scrolls to every line and back; Escape goes back.
void testControlsPage(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    const auto press = [&](uint32_t which, int times = 1) {
        for (int i = 0; i < times; ++i) {
            r.key(EventType::kKeyDown, which);
            r.frames(30);
            r.key(EventType::kKeyUp, which);
            r.frames(30);
        }
    };
    r.frames(100);
    press(key::kEscape);
    press(key::kDown, 3);
    press(key::kReturn);
    CHECK(r.game->menuTitle() == "Options");
    press(key::kUp); // round to the last line
    press(key::kReturn);
    CHECK(r.game->menuTitle() == "Controls");
    press(key::kDown, int(controls().size()) + 2);
    CHECK(r.game->menuTitle() == "Controls");
    press(key::kEscape);
    CHECK(r.game->menuTitle() == "Options");
}

// The window holds the pointer in play, which the mouse turns, and lets it go in the menus.
void testMouseHeld(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    r.frames(100);
    CHECK(r.game->playing() && r.sys.mouseConfinementAllowed());
    r.key(EventType::kKeyDown, key::kEscape);
    r.frames(20);
    r.key(EventType::kKeyUp, key::kEscape);
    r.frames(100);
    CHECK(!r.game->playing());
    if (r.sys.mouseConfinementAllowed())
        test::fail("the pause menu kept the pointer in the window");
    r.key(EventType::kKeyDown, key::kEscape);
    r.frames(20);
    r.key(EventType::kKeyUp, key::kEscape);
    r.frames(100);
    CHECK(r.game->playing() && r.sys.mouseConfinementAllowed());
}

// The pause menu's last line records the map from its start; chosen again, it writes the demo. Played back, the
// world goes as it went, to the tick the recording stopped at; a key ends it, at the title.
void testRecordDemo(const std::filesystem::path &tmp) {
    // 120 frames a second: a tick each frame at most, to stop on the one the recording stopped at.
    Run r(tmp, 120, false);
    const auto press = [&](uint32_t which) {
        r.key(EventType::kKeyDown, which);
        r.frames(30);
        r.key(EventType::kKeyUp, which);
        r.frames(30);
    };
    r.frames(100);
    press(key::kEscape);
    press(key::kUp); // round to the last line
    press(key::kReturn);
    CHECK(r.game->recording() && r.game->playing());
    CHECK(r.game->world()->time() < 30);
    r.key(EventType::kKeyDown, key::kUp);
    r.key(EventType::kKeyDown, key::kLCtrl);
    r.mouse(-40, 0);
    r.frames(1500);
    r.key(EventType::kKeyUp, key::kLCtrl);
    r.mouse(25, 0);
    r.frames(700);
    r.key(EventType::kKeyUp, key::kUp);
    r.frames(200);
    press(key::kEscape);
    press(key::kUp);
    // Read in the frame the menu's line is chosen in, before the world goes on.
    r.key(EventType::kKeyDown, key::kReturn);
    r.frames(1);
    CHECK(!r.game->recording() && r.game->playing());
    const Actor stopped = r.game->world()->player();
    const uint32_t ticks = r.game->world()->time();
    const auto file = r.game->lastRecording();
    CHECK(file.parent_path() == r.target.savePath / kDemosFolder && std::filesystem::exists(file));
    CHECK(file.filename() == "map01-1.sdem");
    Recording rec;
    CHECK(!readRecording(file, rec));
    CHECK(rec.ticks.size() == ticks && ticks > 120);
    for (const Thing &th : r.game->world()->level().things)
        if (th.type == "player1" && length(stopped.pos - th.pos) < 64)
            test::fail("the player didn't go anywhere in the recording");

    CHECK(!r.game->playDemo(file));
    CHECK(r.game->playingDemo() && r.game->playing());
    for (int i = 0; i < 20 * 120 && r.game->playingDemo() && r.game->world()->time() < ticks; ++i)
        r.frames(1);
    CHECK(r.game->playingDemo() && r.game->world()->time() == ticks);
    const Actor played = r.game->world()->player();
    CHECK(played.pos == stopped.pos && played.angle == stopped.angle && played.health == stopped.health);
    // Escape, which would open the pause menu in play, ends the demo.
    press(key::kEscape);
    CHECK(!r.game->playingDemo() && !r.game->playing() && !r.game->world());
    CHECK(r.game->menuTitle().empty()); // the title's own menu
}

// Left at the title twenty seconds, untouched, the game plays the project's demos; a motion of the mouse waits
// again. A demo played to its end goes back to the title.
void testAttractMode(const std::filesystem::path &tmp) {
    Run r(tmp, 10, false);
    r.frames(100);
    // A short demo of the first map, as the project's own.
    {
        std::unique_ptr<Level> level;
        std::unique_ptr<World> world;
        RecordingRun run(r.project, r.content.textures, r.content.things, level, world);
        RecordingHeader h;
        h.project = r.project.title;
        h.map = "map01";
        CHECK(!run.record(h));
        TickInput in;
        in.forward = 1;
        for (int t = 0; t < 3 * kTicRate; ++t)
            run.tick(in, 0);
        CHECK(!writeRecording(r.project.folder(kDemosFolder) / "first.sdem", run.recording()));
    }
    r.game->showTitle();
    r.frames(15000);
    CHECK(!r.game->playingDemo());
    r.mouse(3, 3);
    r.frames(15000);
    CHECK(!r.game->playingDemo());
    r.frames(6000);
    CHECK(r.game->playingDemo());
    r.frames(4000);
    CHECK(!r.game->playingDemo() && !r.game->playing());
    r.frames(21000);
    CHECK(r.game->playingDemo());
    r.key(EventType::kMouseDown);
    CHECK(!r.game->playingDemo());
    // One of a map changed since isn't played; the title waits on.
    std::ofstream(r.project.mapFile("map01"), std::ios::app) << "\n";
    r.frames(21000);
    CHECK(!r.game->playingDemo() && r.game->menuTitle().empty());
}

// The title offers the Level Editor two up from New Game, past Quit; a packed game's has no Level Editor, so two up
// is Options.
void testPackedTitle(const std::filesystem::path &tmp) {
    for (const bool packed : {false, true}) {
        Run r(tmp / (packed ? "packed" : "folder"), 60, false);
        if (packed)
            r.content.project.pack = tmp / "game.spak";
        r.game->showTitle();
        r.frames(100);
        for (int i = 0; i < 2; ++i) {
            r.key(EventType::kKeyDown, key::kUp);
            r.frames(50);
            r.key(EventType::kKeyUp, key::kUp);
            r.frames(50);
        }
        r.tap();
        CHECK((r.game->request() == Game::Request::kEditor) == !packed);
        CHECK((r.game->menuTitle() == "Options") == packed);
    }
}

// Hurt by a monster behind them, the view shows a red arc around the crosshair toward where the monster was,
// gone a second later.
void testHurtArc(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    r.frames(100);
    // Before a monster, in its room, facing away from it.
    World &w = *r.game->world();
    bool placed = false;
    for (const Actor &a : w.actors()) {
        if (placed || a.health <= 0 || w.catalog()[a.def].name != "grunt")
            continue;
        for (float d : {320.0f, 256.0f, 192.0f, 128.0f}) {
            const Vec2 at = a.pos + Vec2{maths::cos(a.angle), maths::sin(a.angle)} * d;
            if (!placed && w.level().sectorAt(at) == a.sector) {
                w.placePlayer(at, a.angle);
                placed = true;
            }
        }
    }
    CHECK(placed);
    for (int i = 0; i < 60 * 20 && w.playerState().hurtAt == 0; ++i)
        r.frames(16);
    const PlayerState &ps = w.playerState();
    CHECK(ps.hurtAt != 0 && w.time() - ps.hurtAt < 3);
    const Actor &p = r.game->world()->player();
    const float toward = angleOf(ps.hurtFrom - p.pos) - p.angle;
    const float cy = float(800 - 92) / 2;
    const auto red = [&](float a, float out) {
        const int x = int(640 - maths::sin(a) * cy * 0.66f * out);
        const int y = int(cy - maths::cos(a) * cy * 0.66f * out);
        const uint8_t *px = r.screen.row(y) + size_t(x) * 4;
        return px[0] > px[1] + 80 && px[0] > px[2] + 80;
    };
    CHECK(red(toward, 1));
    // Not on the far side, nor off the arc's line.
    CHECK(!red(toward + kPi, 1) && !red(toward, 0.5f));
    // A second on, unless hurt again.
    const uint32_t first = ps.hurtAt;
    r.frames(1100);
    if (ps.hurtAt == first)
        CHECK(!red(toward, 1));
}

// With Captions off, no sound is captioned; turned on in the Options menu, the player's shot is, and each
// sound heard says where it's from, the same again moving to the newest, five at most, gone after three seconds.
void testCaptions(const std::filesystem::path &tmp) {
    Run r(tmp, 60, false);
    const auto press = [&](uint32_t which, int times = 1) {
        for (int i = 0; i < times; ++i) {
            r.key(EventType::kKeyDown, which);
            r.frames(30);
            r.key(EventType::kKeyUp, which);
            r.frames(30);
        }
    };
    const auto shown = [&](const std::string &line) {
        const auto lines = r.game->captionLines();
        return std::find(lines.begin(), lines.end(), line) != lines.end();
    };
    r.frames(100);
    press(key::kLCtrl);
    CHECK(r.game->captionLines().empty());
    press(key::kEscape);
    press(key::kDown, 3);
    press(key::kReturn);
    CHECK(r.game->menuTitle() == "Options");
    press(key::kUp, 3); // past Controls and Classic Rules
    press(key::kReturn);
    press(key::kEscape, 2);
    CHECK(r.game->playing());
    r.frames(1000); // the pistol ready again
    press(key::kLCtrl);
    CHECK(shown("Pistol fires"));
    r.frames(3500);
    CHECK(!shown("Pistol fires"));

    const auto heard = [](Sound s, float bearing) {
        Heard h;
        h.sound = s;
        h.volume = 100;
        h.bearing = bearing;
        return h;
    };
    r.game->caption({heard(Sound::kDoorOpen, kPi / 2), heard(Sound::kLift, -kPi / 2), heard(Sound::kSwitch, 0.1f),
                     heard(Sound::kTeleport, 3), heard(Sound::kMenu, 0)});
    std::vector<std::string> lines = r.game->captionLines();
    CHECK((lines == std::vector<std::string>{"< Door opens", "Lift moves >", "^ Switch", "v Teleport"}));
    r.game->caption({heard(Sound::kDoorOpen, -kPi / 2), heard(Sound::kExplode, kPi), heard(Sound::kClaw, 1)});
    lines = r.game->captionLines();
    CHECK(
        (lines == std::vector<std::string>{"^ Switch", "v Teleport", "Door opens >", "v Explosion", "< Claws slash"}));
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.frontend",
           {
               {"disabled line", [](const std::filesystem::path &tmp) { testDisabledLine(tmp); }},
               {"launcher options", [](const std::filesystem::path &tmp) { testLauncherOptions(tmp); }},
               {"brightness", [](const std::filesystem::path &tmp) { testBrightness(tmp); }},
               {"confirm", [](const std::filesystem::path &tmp) { testConfirm(tmp); }},
               {"save names", [](const std::filesystem::path &tmp) { testSaveNames(tmp); }},
               {"controls page", [](const std::filesystem::path &tmp) { testControlsPage(tmp); }},
               {"record a demo", [](const std::filesystem::path &tmp) { testRecordDemo(tmp); }},
               {"attract mode", [](const std::filesystem::path &tmp) { testAttractMode(tmp); }},
               {"accessibility options", [](const std::filesystem::path &tmp) { testAccessibilityOptions(tmp); }},
               {"acoustics", [](const std::filesystem::path &tmp) { testAcoustics(tmp); }},
               {"voices", [](const std::filesystem::path &tmp) { testVoices(tmp); }},
               {"tally pace", [](const std::filesystem::path &tmp) { testTallyPace(tmp); }},
               {"split screen", [](const std::filesystem::path &tmp) { testSplitScreen(tmp); }},
               {"split recording", [](const std::filesystem::path &tmp) { testSplitRecording(tmp); }},
               {"lockstep split", [](const std::filesystem::path &tmp) { testLockstepSplit(tmp); }},
               {"face", [](const std::filesystem::path &tmp) { testFace(tmp); }},
               {"pack keys", [](const std::filesystem::path &tmp) { testPackKeys(tmp); }},
               {"classic rules", [](const std::filesystem::path &tmp) { testClassicRules(tmp); }},
               {"network deathmatch", [](const std::filesystem::path &tmp) { testNetworkDeathmatch(tmp); }},
               {"network game", [](const std::filesystem::path &tmp) { testNetworkGame(tmp); }},
               {"network recording", [](const std::filesystem::path &tmp) { testNetworkRecording(tmp); }},
               {"carried", [](const std::filesystem::path &tmp) { testCarried(tmp); }},
               {"secret exit", [](const std::filesystem::path &tmp) { testSecretExit(tmp); }},
               {"floors", [](const std::filesystem::path &tmp) { testFloors(tmp); }},
               {"finale", [](const std::filesystem::path &tmp) { testFinale(tmp); }},
               {"mouse view", [](const std::filesystem::path &tmp) { testMouseView(tmp); }},
               {"frame rate", [](const std::filesystem::path &tmp) { testFrameRate(tmp); }},
               {"no ammunition", [](const std::filesystem::path &tmp) { testNoAmmoWeapon(tmp); }},
               {"mouse through teleport", [](const std::filesystem::path &tmp) { testMouseThroughTeleport(tmp); }},
               {"mouse look from top", [](const std::filesystem::path &tmp) { testMouseLookFromTop(tmp); }},
               {"mouse into pause", [](const std::filesystem::path &tmp) { testMouseIntoPause(tmp); }},
               {"resume from pause", [](const std::filesystem::path &tmp) { testResumeFromPause(tmp); }},
               {"mouse held in play", [](const std::filesystem::path &tmp) { testMouseHeld(tmp); }},
               {"hurt arc", [](const std::filesystem::path &tmp) { testHurtArc(tmp); }},
               {"packed title", [](const std::filesystem::path &tmp) { testPackedTitle(tmp); }},
               {"captions", [](const std::filesystem::path &tmp) { testCaptions(tmp); }},
           });
