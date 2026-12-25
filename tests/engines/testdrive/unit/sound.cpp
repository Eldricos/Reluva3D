// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Test Drive has the speaker play, tick by tick: tunes made up here,
// and a drive's noises. That it's what the original plays is checked with
// its program (tools/testdrive-re/).

#include "audio/pc_speaker.h"
#include "common/headless_system.h"
#include "engines/testdrive/formats/tunes.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/game.h"
#include "engines/testdrive/game/player_driver.h"
#include "engines/testdrive/game/sound.h"
#include "engines/testdrive/game/tune_player.h"
#include "engines/testdrive/game_data.h"
#include "tests/engines/testdrive/install.h"
#include "tests/support/test.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::testdrive;

namespace {

using Kind = TuneStep::Kind;
using Notes = std::vector<int>;

int noteOf(const audio::SpeakerTone &tone) {
    return tone.isOn ? tone.divisor : 0;
}

TuneStep note(int number, int ticks) {
    return {.note = number, .ticks = ticks};
}

TuneStep gap(int shift) {
    return {.kind = Kind::kGap, .shift = shift};
}

TuneStep repeat(int level, int times) {
    return {.kind = Kind::kRepeat, .level = level, .times = times};
}

TuneStep step(Kind kind, int level) {
    return {.kind = kind, .level = level};
}

/** Notes 1 to 9, whose divisors are a hundred times their numbers. */
TunePlayer makePlayer() {
    std::vector<uint16_t> divisors;
    for (int i = 0; i < 10; ++i)
        divisors.push_back(uint16_t(i * 100));
    return TunePlayer(divisors);
}

/** What's heard at each of the next ticks: divisors, or 0. */
Notes listen(TunePlayer &player, int ticks) {
    Notes out;
    for (int i = 0; i < ticks; ++i) {
        player.tick();
        out.push_back(noteOf(player.tone()));
    }
    return out;
}

void testNotes() {
    TunePlayer player = makePlayer();
    CHECK(listen(player, 3) == Notes(3, 0));
    // A note lasts a tick more than it says, and stops short by its last eighth, or as the tune has it.
    const Tune tune{"",
                    {note(1, 8), gap(1), note(2, 4), gap(0), note(3, 1), note(0, 1), note(4, 0), gap(2), note(5, 3)}};
    player.play(tune);
    CHECK(listen(player, 9) == Notes({100, 100, 100, 100, 100, 100, 100, 100, 0}));
    CHECK(listen(player, 5) == Notes({200, 200, 200, 0, 0}));
    CHECK(listen(player, 5) == Notes({300, 300, 0, 0, 400}));
    CHECK(listen(player, 6) == Notes({500, 500, 500, 500, 0, 0}));
    // One that isn't in the table yet.
    const Tune high{"", {gap(0), note(12, 0)}};
    player.setNote(12, 77);
    player.play(high);
    CHECK(listen(player, 2) == Notes({77, 0}));
}

void testRepeats() {
    TunePlayer player = makePlayer();
    // Three times over, but the last time only up to where it leaves; and one inside another.
    const Tune tune{"",
                    {gap(0), repeat(0, 2), note(1, 0), step(Kind::kLeave, 0), repeat(1, 1), note(2, 0),
                     step(Kind::kRepeatEnd, 1), step(Kind::kRepeatEnd, 0), note(3, 0)}};
    player.play(tune);
    CHECK(listen(player, 9) == Notes({100, 200, 200, 100, 200, 200, 100, 300, 0}));
    // A file that's damaged may go round without end.
    const Tune endless{
        "", {repeat(0, 65535), repeat(1, 65535), step(Kind::kRepeatEnd, 1), step(Kind::kRepeatEnd, 0), note(1, 0)}};
    player.play(endless);
    CHECK(listen(player, 2) == Notes({0, 0}));
}

void testBehind() {
    const Tune behind{"", {gap(0), note(1, 1), note(2, 0)}};
    const Tune over{"", {gap(0), note(5, 0), note(6, 0)}};
    TunePlayer player = makePlayer();
    // The one behind goes round, and starts anew after the other.
    player.playBehind(behind);
    CHECK(listen(player, 7) == Notes({100, 100, 200, 100, 100, 200, 100}));
    player.play(over);
    CHECK(listen(player, 5) == Notes({100, 500, 600, 100, 100}));
    // Stopped, the note's played to its end.
    player.play(over);
    player.stop();
    CHECK(listen(player, 3) == Notes({100, 100, 200}));
    CHECK(listen(player, 1) == Notes({100}));
    player.stopBoth();
    CHECK(listen(player, 3) == Notes({100, 0, 0}));
    // Cut, there's silence, though what's left of the note still has to pass.
    player.playBehind(behind);
    listen(player, 1);
    player.cut();
    CHECK(listen(player, 3) == Notes(3, 0));
    player.playBehind(behind);
    CHECK(listen(player, 3) == Notes({0, 100, 100}));
}

void testOnOff() {
    const Tune behind{"", {gap(0), note(1, 1), note(2, 1)}};
    const Tune over{"", {gap(0), note(5, 1), note(6, 1)}};
    TunePlayer player = makePlayer();
    // Off and on again within a note does nothing.
    player.play(over);
    listen(player, 1);
    player.setOn(false);
    player.setOn(true);
    CHECK(listen(player, 4) == Notes({500, 600, 600, 0}));
    // For longer, the tune's gone.
    player.play(over);
    listen(player, 1);
    player.setOn(false);
    CHECK(listen(player, 2) == Notes({500, 0}));
    player.setOn(true);
    CHECK(listen(player, 2) == Notes({0, 0}));
    // What's behind goes on where it was.
    player.playBehind(behind);
    listen(player, 2);
    player.setOn(false);
    CHECK(listen(player, 3) == Notes(3, 0));
    player.setOn(true);
    CHECK(listen(player, 3) == Notes({200, 200, 100}));
    // Muted, the rest of the note is silent.
    player.mute();
    CHECK(listen(player, 3) == Notes({0, 200, 200}));
}

GameData makeGame(const std::filesystem::path &dir) {
    GameData data;
    test::makeTestDrive(dir);
    CHECK(!data.open(dir));
    data.program.roadKinds[0] = {};
    for (auto &road : data.program.roads)
        road.assign(130, 0);
    return data;
}

void testDriving(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp);
    Sound sound(data);
    const auto next = [&](int ticks) {
        Notes out;
        for (int i = 0; i < ticks; ++i)
            out.push_back(noteOf(sound.tick()));
        return out;
    };
    // The engine for four ticks, by its revs, then the tyres for two.
    DrivingState state;
    state.noteRevs = 800;
    sound.startDriving(state);
    CHECK(next(7) == Notes({49716, 49716, 49716, 49716, 65535, 65535, 49716}));
    state.noteRevs = 8000;
    state.noise = TyreNoise::kSkidding;
    sound.follow(state);
    CHECK(next(7) == Notes({49716, 49716, 49716, 2280, 2280, 4773, 4773}));
    state.noise = TyreNoise::kSpinning;
    sound.follow(state);
    CHECK(next(4) == Notes({4773, 4773, 1140, 1140}));
    // The detector cuts in after the note.
    next(1);
    sound.beep();
    CHECK(next(6) == Notes({4773, 4773, 4773, 900, 900, 4773}));
    sound.setPaused(true);
    CHECK(next(5) == Notes(5, 0));
    sound.setPaused(false);
    CHECK(next(4) == Notes({0, 0, 0, 1140}));
    sound.stopDriving();
    CHECK(next(3) == Notes({1140, 0, 0}));
    // Of the made-up install's tunes the intro's is a note that's a tick long.
    sound.playTune(Sound::Screen::kIntro);
    const Notes tune = next(3);
    CHECK(tune[0] == data.program.noteDivisors[12] && tune[1] == tune[0] && tune[2] == 0);
    sound.playTune(Sound::Screen::kCars); // which isn't there
    CHECK(next(2) == Notes({0, 0}));
}

/** Types keys at their ticks, some with Ctrl, and keeps what's heard. */
class ListeningSystem : public HeadlessSystem {
public:
    struct Key {
        uint64_t tick;
        uint32_t key;
        bool withControl;
    };
    explicit ListeningSystem(std::vector<Key> keys) : _keys(std::move(keys)) {}

    void hear(const audio::SpeakerTone &tone) { notes.push_back(noteOf(tone)); }
    bool pollEvent(Event &event) override {
        constexpr uint64_t kTickMillis = 10;
        constexpr uint64_t kMost = 100000;
        const uint64_t tick = getMillis() / kTickMillis;
        if (tick > kMost) {
            event = Event{EventType::kQuit};
            return true;
        }
        if (_next == _keys.size() || _keys[_next].tick > tick)
            return false;
        event = Event{EventType::kKeyDown};
        event.key = _keys[_next].key;
        event.mods = _keys[_next].withControl ? keymod::kCtrl : 0;
        _next++;
        return true;
    }
    /** Whether anything's heard from one tick to another. */
    bool isHeard(size_t from, size_t to) const {
        for (size_t i = from; i < to && i < notes.size(); ++i)
            if (notes[i] != 0)
                return true;
        return false;
    }

    Notes notes;

private:
    std::vector<Key> _keys;
    size_t _next = 0;
};

// Ctrl-Q and Ctrl-S work everywhere and are no other key, and a pause is silent.
void testKeys(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp);
    {
        ListeningSystem system(
            {{20, 'q', true}, {40, 's', true}, {60, 'p', true}, {80, 'q', true}, {90, 'x', false}, {95, 's', false}});
        Display display(system, data, [&](const audio::SpeakerTone &tone) { system.hear(tone); });
        CHECK(!display.open());
        DrivingState state;
        state.noteRevs = 800;
        display.sound().startDriving(state);
        display.startWait(200);
        CHECK(display.waitForKey() == 's' && system.getMillis() == 950);
        CHECK(system.isHeard(0, 1) && system.isHeard(19, 20) && !system.isHeard(26, 40) && system.isHeard(40, 41));
        CHECK(system.isHeard(59, 60) && !system.isHeard(60, 95));
    }
    ListeningSystem system({{80, 'q', true},
                            {160, 's', true},
                            {200, 'p', false},
                            {250, 's', true},
                            {300, 'x', false},
                            {400, 'p', true},
                            {450, 'x', false},
                            {500, key::kEscape, false}});
    Display display(system, data, [&](const audio::SpeakerTone &tone) { system.hear(tone); });
    CHECK(!display.open());
    PlayerDriver driver(display, data);
    StageEnd end;
    CHECK(!driver.drive({}, end) && end.way == StageEnd::Way::kLeft);
    CHECK(system.isHeard(0, 1) && !system.isHeard(86, 160) && system.isHeard(160, 162) && system.isHeard(199, 200));
    CHECK(!system.isHeard(200, 300) && system.isHeard(300, 306) && !system.isHeard(400, 450));
    CHECK(system.isHeard(480, 500) && driver.state().ticks < 360);
    // A drive leaves no sound behind.
    display.sound().cut();
    const size_t before = system.notes.size();
    display.pause(50);
    CHECK(system.notes.size() == before + 50 && !system.isHeard(before, before + 50));
}

} // namespace

static const test::Suite kSuite("testdrive.unit.sound",
                                {{"notes", [](const std::filesystem::path &) { testNotes(); }},
                                 {"repeats", [](const std::filesystem::path &) { testRepeats(); }},
                                 {"one behind another", [](const std::filesystem::path &) { testBehind(); }},
                                 {"on and off", [](const std::filesystem::path &) { testOnOff(); }},
                                 {"driving", [](const std::filesystem::path &tmp) { testDriving(tmp); }},
                                 {"keys", [](const std::filesystem::path &tmp) { testKeys(tmp); }}});
