// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's host on a System: its clock and waits, its keys, tunes on the
// mixer, a pause's picture, and leaving
// (docs/engines/familyfeud/systems/time-and-sound.md).

#include "engines/familyfeud/platform.h"
#include "common/headless_system.h"
#include "engines/familyfeud/formats/pictures.h"
#include "tests/engines/familyfeud/files.h"
#include "tests/support/test.h"

#include <algorithm>
#include <deque>
#include <optional>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

/** The headless System, with events that come at their time, and what the game asked of it. */
class TimedSystem : public HeadlessSystem {
public:
    void at(uint64_t millis, uint32_t key) {
        Event event;
        event.type = EventType::kKeyDown;
        event.key = key;
        _events.emplace_back(millis, event);
        event.type = EventType::kKeyUp;
        _events.emplace_back(millis, event);
    }
    void at(uint64_t millis, EventType type) {
        Event event;
        event.type = type;
        _events.emplace_back(millis, event);
    }
    bool pollEvent(Event &out) override {
        if (_events.empty() || _events.front().first > getMillis())
            return false;
        out = _events.front().second;
        _events.pop_front();
        return true;
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        delayMillis(frameMillis);
    }
    void setTextInput(bool on) override { typing = on; }
    void setFocusPauseScreen(FocusPauseScreen screen) override { pauseScreen = screen; }

    uint32_t frameMillis = 0; // how long the display takes over a frame
    bool typing = false;
    FocusPauseScreen pauseScreen = FocusPauseScreen::kNormal;

private:
    std::deque<std::pair<uint64_t, Event>> _events;
};

struct Table {
    Table() : picture(blank()) { CHECK(!program.load(test::MadeUpProgram().file)); }
    static Surface blank() {
        Surface picture;
        picture.create(kScreenW, kScreenH, PixelFormat::kCLUT8);
        return picture;
    }
    Platform &host() {
        if (!_host)
            _host.emplace(system, &mixer, program, settings, [this](bool toLauncher) {
                askedToLauncher = toLauncher;
                return leaves;
            });
        return *_host;
    }
    /** The loudest of the mixer's next frames. */
    int loudest(int frames) {
        std::vector<int16_t> out(size_t(frames) * 2);
        mixer.mix(out.data(), frames);
        return *std::ranges::max_element(out);
    }

    TimedSystem system;
    audio::Mixer mixer{22050};
    Program program;
    std::map<std::string, std::string> settings;
    Surface picture;
    bool leaves = true;
    std::optional<bool> askedToLauncher;

private:
    std::optional<Platform> _host;
};

void testClock(const std::filesystem::path & /*tmp*/) {
    Table table;
    // By the PC's own 18.2 ticks a second first: four of them to a sixteenth.
    table.host().wait(table.picture, 16);
    const uint64_t slow = table.system.getMillis();
    CHECK(slow > 3400 && slow < 3600);
    table.host().startClock();
    CHECK(table.host().ticks() == 0);
    table.host().wait(table.picture, 16);
    CHECK(table.system.getMillis() - slow >= 998 && table.system.getMillis() - slow <= 1003);
    CHECK(table.host().ticks() == 64);
    table.host().startClock();
    CHECK(table.host().ticks() == 0);
    // The picture is shown when it changes, and now and again if it doesn't.
    const int shown = table.system.frames();
    CHECK(shown > 40 && shown < 60);
    table.picture.pixels[0] = 1;
    table.host().wait(table.picture, 1);
    CHECK(table.system.frames() == shown + 1);
}

// The seconds for an answer are 16 waits each: they mustn't get longer by
// what the display takes.
void testSlowDisplay(const std::filesystem::path & /*tmp*/) {
    for (const uint32_t frame : {4, 17, 33}) {
        Table table;
        table.system.frameMillis = frame;
        table.host().startClock();
        const uint64_t start = table.system.getMillis();
        for (int i = 0; i < 16 * 30; ++i) {
            table.picture.pixels[0] = uint8_t(i % 7 == 0);
            CHECK(!table.host().pressed(table.picture, Asked::kLine));
            table.host().wait(table.picture, 1);
        }
        const uint64_t took = table.system.getMillis() - start;
        CHECK(took >= 29990 && took <= 30060);
    }
}

void testKeys(const std::filesystem::path & /*tmp*/) {
    Table table;
    table.system.at(100, 'x');
    table.system.at(500, '1');
    CHECK(table.host().key(table.picture, Asked::kChoice) == kOtherKey);
    CHECK(table.host().key(table.picture, Asked::kChoice) == '1' && table.system.getMillis() == 500);
    CHECK(!table.system.typing && table.system.pauseScreen == FocusPauseScreen::kDimmed);

    // A key pressed in a wait is for what's asked after it. While time
    // goes on, a pause hides what's shown.
    table.system.at(600, key::kReturn);
    table.host().startClock();
    table.host().wait(table.picture, 8);
    CHECK(table.system.pauseScreen == FocusPauseScreen::kBlack);
    CHECK(table.host().pressed(table.picture, Asked::kLine) == kReturnKey);
    CHECK(!table.host().pressed(table.picture, Asked::kLine));
    CHECK(table.system.typing && table.system.pauseScreen == FocusPauseScreen::kBlack);
    table.system.at(table.system.getMillis() + 50, 'a');
    CHECK(table.host().key(table.picture, Asked::kRing) == 'A');
    CHECK(!table.system.typing && table.system.pauseScreen == FocusPauseScreen::kBlack);
}

void testLeaving(const std::filesystem::path & /*tmp*/) {
    Table table;
    table.leaves = false;
    table.system.at(100, EventType::kQuit);
    table.system.at(200, ' ');
    CHECK(table.host().key(table.picture, Asked::kRing) == ' ' && !table.host().left());
    CHECK(table.askedToLauncher == false);
    table.leaves = true;
    table.system.at(300, EventType::kReturnToLauncher);
    table.system.at(300, ' ');
    (void)table.host().key(table.picture, Asked::kRing);
    CHECK(table.host().left() && table.askedToLauncher == true && table.system.getMillis() == 300);
    table.host().wait(table.picture, 100);
    CHECK(!table.host().pressed(table.picture, Asked::kRing) && table.system.getMillis() == 300);
}

void testTunes(const std::filesystem::path & /*tmp*/) {
    Table table;
    table.host().play(TuneId::kTheme); // a second, again and again
    CHECK(table.loudest(1000) > 0);
    table.loudest(22050 * 3);
    CHECK(table.loudest(1000) > 0);
    // Another takes its place, and the clock's start silences it.
    table.host().play(TuneId::kKey);
    CHECK(table.loudest(100) > 0);
    table.loudest(22050);
    CHECK(table.loudest(1000) == 0);
    for (const bool byClock : {true, false}) {
        table.host().play(TuneId::kTheme);
        CHECK(table.loudest(100) > 0);
        if (byClock)
            table.host().startClock();
        else
            table.host().silence();
        table.loudest(100);
        CHECK(table.loudest(1000) == 0);
    }

    Platform silent(table.system, nullptr, table.program, {}, [](bool) { return true; });
    silent.play(TuneId::kTheme);
    silent.startClock();
    silent.silence();
}

// The picture fills a 4:3 screen: every five rows make twelve.
void testFrame(const std::filesystem::path & /*tmp*/) {
    Surface picture = Table::blank();
    std::fill_n(picture.row(0), kScreenW, uint8_t(3));
    picture.row(199)[319] = 1;
    const Surface frame = frameOf(picture);
    CHECK(frame.w == 640 && frame.h == 480 && frame.format == PixelFormat::kRGBA32);
    const auto red = [&](int y) { return int(frame.row(y)[0]); };
    CHECK(red(0) == 255 && red(1) == 255 && red(2) == 255 * 2 / 5 && red(3) == 0);
    const uint8_t *last = frame.row(479) + 639 * 4;
    CHECK(last[0] == 85 && last[1] == 255 && last[2] == 85 && last[3] == 255 && last[-8] == 0);
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.platform", {{"clock", testClock},
                                                             {"a slow display", testSlowDisplay},
                                                             {"keys", testKeys},
                                                             {"leaving", testLeaving},
                                                             {"tunes", testTunes},
                                                             {"the frame", testFrame}});
