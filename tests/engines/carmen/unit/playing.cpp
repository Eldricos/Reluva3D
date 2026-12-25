// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Which of Carmen Sandiego's sounds plays on which device, which stops
// which, how long each lasts, and turning them off.

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/tools/player.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

using Ids = std::vector<uint16_t>;

constexpr uint16_t kBell = 10010;               // the speaker's and a digitised one
constexpr uint16_t kMoving = 10225;             // no notes for the speaker, and a digitised one that repeats
constexpr uint16_t kOpening = 10250;            // the speaker's alone
constexpr uint16_t kTitle = 13000;              // the speaker's and a tune
constexpr uint16_t kLooped = test::kCarmenLoop; // the speaker's alone, and repeats

struct Fixture {
    GameData data;
    Player player;
    std::optional<Sounds> sounds;

    Fixture(const std::filesystem::path &tmp, const char *device) {
        CHECK(!data.open({test::makeCarmen(tmp, true)}, tmp));
        player.keepSound();
        sounds.emplace(player, data, std::map<std::string, std::string>{{kSoundDevice, device}});
    }

    // How loud it is at its loudest for the next so many milliseconds.
    int loudest(uint32_t millis) {
        const size_t from = player.sound().size();
        player.delayMillis(millis);
        int most = 0;
        for (size_t i = from; i < player.sound().size(); ++i)
            most = std::max(most, std::abs(int(player.sound()[i])));
        return most;
    }
    bool playing(const Ids &ids) const { return sounds->playing() == ids; }
};

void testSoundBlaster(const std::filesystem::path &tmp) {
    Fixture f(tmp, "");
    CHECK(f.sounds->digitised() && f.playing({}) && f.loudest(50) == 0);
    // Digitised for 300 ms, where the speaker's would be 200.
    f.sounds->play(kBell);
    CHECK(f.playing({kBell}) && f.loudest(250) > 10000 && f.playing({kBell}));
    f.loudest(60);
    CHECK(f.playing({}) && f.loudest(50) == 0);
    // One goes on along with the title's tune, but another takes its place.
    f.sounds->play(kTitle);
    f.sounds->play(kMoving);
    f.loudest(1000);
    CHECK(f.playing({kMoving, kTitle}));
    f.sounds->play(kBell);
    CHECK(f.playing({kBell, kTitle}));
    // The speaker's stops the tune, and not the digitised one.
    f.sounds->play(kOpening);
    CHECK(f.playing({kOpening, kBell}));
    f.sounds->play(kTitle);
    CHECK(f.playing({kBell, kTitle}));
    f.sounds->stop();
    CHECK(f.playing({}));
}

void testAdLib(const std::filesystem::path &tmp) {
    Fixture f(tmp, kAdLibWord);
    CHECK(!f.sounds->digitised());
    f.sounds->play(kTitle);
    CHECK(f.playing({kTitle}) && f.loudest(200) > 1000);
    f.loudest(10000); // longer than the speaker's
    CHECK(f.playing({kTitle}));
    // Beeps for 200 ms, where the digitised one would be 300; and it stops the tune.
    f.sounds->play(kBell);
    CHECK(f.playing({kBell}) && f.loudest(190) > 1000);
    f.loudest(20);
    CHECK(f.playing({}));
}

void testSpeaker(const std::filesystem::path &tmp) {
    Fixture f(tmp, kSpeakerWord);
    CHECK(!f.sounds->digitised());
    f.sounds->play(kTitle);
    CHECK(f.playing({kTitle}) && f.loudest(1900) > 5000);
    f.loudest(200);
    CHECK(f.playing({}));
    // One without notes only stops the one there was, and an unknown one nothing.
    f.sounds->play(kLooped);
    f.loudest(5000);
    f.sounds->play(2);
    CHECK(f.playing({kLooped}));
    f.sounds->play(kMoving);
    CHECK(f.playing({}));
    f.loudest(50);
    CHECK(f.loudest(100) == 0);
    // The program's own.
    f.sounds->play(kBeep);
    CHECK(f.playing({kBeep}) && f.loudest(150) > 5000 && f.playing({}));
}

void testOff(const std::filesystem::path &tmp) {
    Fixture f(tmp, kSoundBlasterWord);
    f.sounds->play(kMoving);
    CHECK(f.sounds->on() && f.loudest(100) > 10000);
    // It goes on without being heard, and so does one started meanwhile.
    f.sounds->turn(false);
    f.loudest(50);
    CHECK(!f.sounds->on() && f.playing({kMoving}) && f.loudest(100) == 0);
    f.sounds->play(kLooped);
    CHECK(f.loudest(100) == 0);
    f.sounds->turn(true);
    f.loudest(50);
    CHECK(f.playing({kLooped, kMoving}) && f.loudest(100) > 10000);
}

// With nothing to hear it on, it all takes the same time.
void testNoOutput(const std::filesystem::path &tmp) {
    GameData data;
    CHECK(!data.open({test::makeCarmen(tmp, true)}, tmp));
    HeadlessSystem sys;
    Sounds sounds(sys, data, {});
    sounds.play(kTitle);
    sounds.play(kBell);
    sys.delayMillis(310);
    CHECK(sounds.playing() == Ids{kTitle});
    sounds.turn(false);
    sounds.stop();
    CHECK(sounds.playing().empty());
}

} // namespace

static const test::Suite kSuite("carmen.unit.playing", {{"Sound Blaster", testSoundBlaster},
                                                        {"AdLib", testAdLib},
                                                        {"speaker", testSpeaker},
                                                        {"off and on", testOff},
                                                        {"no output", testNoOutput}});
