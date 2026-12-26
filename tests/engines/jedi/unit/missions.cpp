// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Missions as the player has them: the keys and the mouse, the words on the
// screen, the sounds, and dying, giving up and reaching the end.

#include "audio/fm_synth.h"
#include "audio/imuse.h"
#include "engines/jedi/game/mission_play.h"
#include "tests/engines/jedi/films.h"
#include "tests/engines/jedi/menus.h"
#include "tests/engines/jedi/missions.h"

#include <array>
#include <cstdlib>
#include <iterator>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

Event keyEvent(EventType type, uint32_t key) {
    Event event;
    event.type = type;
    event.key = key;
    return event;
}
Event mouseEvent(EventType type, MouseButton button, float x = 0, float y = 0) {
    Event event;
    event.type = type;
    event.button = button;
    event.moveX = x;
    event.moveY = y;
    return event;
}

void testControls(const std::filesystem::path &) {
    GameSettings settings;
    MissionControls controls;
    controls.set(settings);
    const auto press = [&controls](uint32_t key) { controls.handle(keyEvent(EventType::kKeyDown, key)); };
    const auto letGo = [&controls](uint32_t key) { controls.handle(keyEvent(EventType::kKeyUp, key)); };
    press(key::kUp);
    press(key::kLeft);
    press('x');
    PlayerControls hands = controls.take();
    CHECK(hands.forward && hands.turnLeft && hands.jump && !hands.stepLeft && !hands.back && !hands.use);
    // With Alt, the arrows step aside.
    press(key::kLAlt);
    letGo('x');
    hands = controls.take();
    CHECK(hands.forward && !hands.turnLeft && hands.stepLeft && !hands.jump);
    controls.handle(Event{.type = EventType::kFocusLost});
    hands = controls.take();
    CHECK(!hands.forward && !hands.stepLeft);

    // The mouse turns and walks; what's less than a step is kept.
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 100, -100));
    hands = controls.take();
    CHECK(hands.mouseTurn == 280 && hands.mouseForward == 60 << 6 && hands.mouseStep == 0);
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 0.5F, 0));
    CHECK(controls.take().mouseTurn == 0);
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 0.5F, 0));
    CHECK(controls.take().mouseTurn == 2 && controls.take().mouseTurn == 0);
    // The right button walks, and the middle one has the mouse step aside.
    controls.handle(mouseEvent(EventType::kMouseDown, MouseButton::kRight));
    controls.handle(mouseEvent(EventType::kMouseDown, MouseButton::kMiddle));
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 100, 0));
    hands = controls.take();
    CHECK(hands.forward && hands.mouseTurn == 0 && hands.mouseStep == 140 << 7);
    controls.handle(mouseEvent(EventType::kMouseUp, MouseButton::kRight));
    CHECK(!controls.take().forward);

    // Without the mouse it does nothing; and other keys can be chosen.
    settings.mouseSensitivity = 0;
    settings.file[201 + 2] = 0x11; // W
    controls.release();
    controls.set(settings);
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 100, 100));
    controls.handle(mouseEvent(EventType::kMouseDown, MouseButton::kRight));
    press(key::kUp);
    hands = controls.take();
    CHECK(!hands.forward && hands.mouseTurn == 0 && hands.mouseForward == 0);
    press('w');
    CHECK(controls.take().forward);
}

/** The made-up level with all that a mission needs, one's words and sounds too. */
std::vector<Packed> makeMission(const MadeUpLevel &made) {
    std::vector<Packed> files = makeLevel(made);
    std::ranges::move(makeWords(), std::back_inserter(files));
    std::ranges::move(makeDisplay(), std::back_inserter(files));
    files.push_back({"HUM.VOC", makeVoice(0xc0)});
    return files;
}

void testWords(const std::filesystem::path &tmp) {
    makeDarkForces(tmp);
    writeBytes(tmp / "DARK.GOB", makeGob(makeWords()));
    GameFiles files;
    MissionWords words;
    CHECK(!files.open(tmp) && !words.open(files));
    /** How far to the right the words go; 0 without any. */
    const auto widthAt = [&words](uint32_t clock) {
        Surface screen;
        screen.create(320, 200, PixelFormat::kCLUT8);
        words.draw(screen, clock);
        int most = 0;
        for (int x = 0; x < screen.w; ++x)
            if (screen.row(10)[x] == kWordsPaint)
                most = x + 1;
        return most;
    };
    CHECK(widthAt(0) == 0);
    words.show(9999, 0);
    CHECK(widthAt(0) == 0);
    // Seven places of a gap or four and a gap, the blank three.
    words.show(300, 1000);
    constexpr int kRedKey = 4 + 6 * 5 + 3 - 1;
    constexpr int kPlans = 4 + 5 * 5 - 1;
    constexpr int kDone = 4 + 4 * 5 - 1;
    CHECK(widthAt(1000) == kRedKey && widthAt(1000 + 0x1b4) == kRedKey);
    // What matters less waits for nobody; what matters more takes its place, and for longer.
    words.show(500, 1100);
    CHECK(widthAt(1100) == kRedKey);
    words.show(400, 1200);
    CHECK(widthAt(1200) == kPlans);
    words.show(300, 1300);
    CHECK(widthAt(1200 + 0x48d) == kPlans);
    words.show(461, 1400);
    CHECK(widthAt(1400) == kDone);
    // The last time it's drawn is just after its time.
    CHECK(widthAt(1401 + 0x48d) == kDone && widthAt(1402 + 0x48d) == 0);
}

void testSounds(const std::filesystem::path &tmp) {
    makeDarkForces(tmp);
    writeBytes(tmp / "DARK.GOB", makeGob({{"HUM.VOC", makeVoice(0xc0)}, {"REMOTE-2.VOC", makeVoice(0xc0)}}));
    GameFiles files;
    CHECK(!files.open(tmp));
    audio::Mixer mixer(10000);
    MissionSounds sounds(&mixer, files);
    sounds.setVolume(audio::kImuseMaxVolume);
    /** How loud it is on the left and on the right. */
    const auto hear = [&mixer] {
        std::array<int16_t, 200> out{};
        mixer.mix(out.data(), int(out.size() / 2));
        return std::pair(std::abs(int(out[198])), std::abs(int(out[199])));
    };
    CHECK(sounds.play("GONE.VOC") == 0);
    const int near = sounds.play("hum.voc");
    const auto [left, right] = hear();
    CHECK(near > 0 && left > 1000 && std::abs(left - right) < left / 20);
    sounds.pause(true);
    CHECK(hear() == std::pair(0, 0));
    sounds.pause(false);
    CHECK(hear().first == left);
    sounds.stop(near);
    CHECK(hear() == std::pair(0, 0));

    // Looking north, what's in the east is on the right; and from far away nothing is heard.
    Camera ears;
    sounds.listenFrom(ears);
    const int east = sounds.playAt("hum.voc", {60 * kOne, 0, 0}, true);
    const auto [far, close] = hear();
    CHECK(close > far && close < 2 * right && close > 0);
    ears.yaw = kFullTurn / 2;
    sounds.listenFrom(ears);
    CHECK(hear().first > hear().second);
    ears.place.x = -100 * kOne;
    sounds.listenFrom(ears);
    CHECK(hear() == std::pair(0, 0));
    ears.place.x = 60 * kOne;
    sounds.listenFrom(ears);
    const auto there = hear();
    CHECK(there.first + there.second > far + close);
    sounds.stop(east);
    // One that doesn't go on and on stays as it was.
    const int once = sounds.playAt("hum.voc", {60 * kOne, 0, 0}, false);
    const auto before = hear();
    ears.place.x = -200 * kOne;
    sounds.listenFrom(ears);
    CHECK(before.first > 0 && hear() == before);

    sounds.stop(once);

    // One can be made quieter than its place makes it, and some always are.
    sounds.listenFrom({});
    const int jet = sounds.playAt("hum.voc", {}, true);
    const int whole = hear().first;
    sounds.move(jet, {}, kOne / 4);
    const int quarter = hear().first;
    CHECK(quarter > 0 && quarter < whole * 2 / 3);
    sounds.listenFrom({});
    CHECK(hear().first == quarter);
    sounds.stop(jet);
    const int remote = sounds.playAt("remote-2.voc", {}, true);
    CHECK(hear().first > 0 && hear().first < whole * 2 / 3);
    sounds.stop(remote);

    MissionSounds none(nullptr, files);
    none.listenFrom(ears);
    CHECK(none.play("hum.voc") == 0);
}

using Outcome = MissionPlay::Outcome;

/** Plays the made-up level. */
void play(const std::filesystem::path &dir, const MadeUpLevel &made, MenuPlayer &player, Outcome expected) {
    makeDarkForces(dir);
    makeMenus(dir);
    writeBytes(dir / "DARK.GOB", makeGob(makeMission(made)));
    GameFiles files;
    CHECK(!files.open(dir));
    MenuScreen screen(player, files);
    CHECK(!screen.open());
    PlayerFiles kept(dir, {});
    audio::Mixer mixer(22050);
    audio::ImusePlayer music([](int rate) { return std::make_unique<audio::FMSynth>(rate); });
    Outcome outcome{};
    Belongings carried = Belongings::first();
    Cheats cheats;
    CHECK(!MissionPlay(player, files, screen, &mixer, music, kept, cheats)
               .run("ONE", 1, Difficulty::kMedium, carried, outcome));
    CHECK(outcome == expected && player.idle());
}

void testPlaying(const std::filesystem::path &tmp) {
    // The window closed.
    MenuPlayer leaver;
    leaver.wait(500).look([&] { CHECK(leaver.at(160, 150) != 0 && leaver.at(160, 190) == 0); });
    play(tmp / "leaver", {}, leaver, Outcome::kLeft);

    // The menu opens over the picture and stops the time; then it's given up.
    MenuPlayer quitter;
    quitter.wait(300).press({key::kEscape, 'r'}).wait(300).press({key::kEscape, 'a', 'y'});
    play(tmp / "quitter", {}, quitter, Outcome::kGivenUp);

    // F1 opens the data pad at the map; its keys go through the pages, and it closes by itself.
    MenuPlayer reader;
    reader.wait(300)
        .look([&] { CHECK(reader.at(2, 170) == kStatusPaint && reader.at(170, 145) == kHandPaint); })
        .press({key::kF1})
        .wait(300)
        .look([&] { CHECK(reader.at(30, 183) == 141 && reader.at(5, 183) == 120 && reader.at(100, 100) != 0); })
        .press({key::kSpace, key::kSpace, key::kEscape})
        .wait(300)
        .look([&] { CHECK(reader.at(2, 170) == kStatusPaint); })
        .press({key::kEscape, 'a', 'y'});
    play(tmp / "reader", {}, reader, Outcome::kGivenUp);

    // The far room is the end.
    MadeUpLevel made;
    made.machines = "ITEM: SECTOR NAME: far\nSEQ\nCLASS: ELEVATOR MOVE_CEILING\nEVENT_MASK: 4\nSPEED: 0\nSTOP: 8 HOLD\n"
                    "STOP: 9 COMPLETE\nSEQEND\n";
    MenuPlayer winner;
    winner.wait(300)
        .press({key::kUp})
        .wait(1000)
        .release({key::kUp})
        .look([&] { CHECK(winner.at(4, 10) == kWordsPaint); })
        .press({key::kEscape, 'n', 'y'});
    play(tmp / "winner", made, winner, Outcome::kDone);
}

void testDying(const std::filesystem::path &tmp) {
    // Each life ends in the pit, but for the one that's left at the end: three can be started again.
    MadeUpLevel made;
    made.farFloor = 120;
    MenuPlayer faller;
    for (int life = 0; life < 4; ++life)
        faller.press({key::kUp}).wait(4000).release({key::kUp}).press({key::kSpace});
    play(tmp, made, faller, Outcome::kDied);
}

void testCheating(const std::filesystem::path &tmp) {
    // Neither the keys of a word nor those after "la" do what they do otherwise.
    MenuPlayer skipper;
    skipper.wait(300).press({'l', 'a', 's', 'k', 'i', 'p'});
    play(tmp / "skipper", {}, skipper, Outcome::kDone);
    MenuPlayer warper;
    warper.wait(300).press({'l', 'a', 't', 'a', 'l', 'a', 'y'});
    play(tmp / "warper", {}, warper, Outcome::kOther);

    // Where the player is, over the picture.
    MenuPlayer finder;
    finder.wait(300)
        .look([&] { CHECK(finder.at(166, 12) != kWordsPaint); })
        .press({'l', 'a', 'd', 'a', 't', 'a'})
        .wait(300)
        .look([&] { CHECK(finder.at(166, 12) == kWordsPaint); })
        .press({key::kEscape, 'a', 'y'});
    play(tmp / "finder", {}, finder, Outcome::kGivenUp);
}

} // namespace

static const test::Suite kSuite("jedi.unit.missions", {{"controls", testControls},
                                                       {"words", testWords},
                                                       {"sounds", testSounds},
                                                       {"playing", testPlaying},
                                                       {"dying", testDying},
                                                       {"cheating", testCheating}});
