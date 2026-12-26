// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The missions' music, on tunes made up here: when a mission becomes a
// fight, and how the music gets from one tune to the other.

#include "audio/fm_synth.h"
#include "engines/jedi/game/mission_music.h"
#include "engines/jedi/world/fight_watch.h"
#include "tests/engines/jedi/films.h"
#include "tests/engines/jedi/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

constexpr uint32_t kBeat = 480;
constexpr uint32_t kMeasure = 4 * kBeat;

audio::MidiTrack::Event marker(uint32_t tick, const std::string &text) {
    audio::MidiTrack::Event out{tick, audio::MidiTrack::kSystemExclusive, 0, 0, {0x7d, 3}};
    out.body.insert(out.body.end(), text.begin(), text.end());
    out.body.insert(out.body.end(), {0, 0xf7});
    return out;
}

/** A track of ten measures with a note on each, that's as high as the measure's number above the track's own. */
audio::MidiTrack track(int key, std::vector<audio::MidiTrack::Event> markers) {
    for (int measure = 0; measure < 10; ++measure)
        markers.push_back({uint32_t(measure) * kMeasure, 0x90, uint8_t(key + measure + 1), 100, {}});
    std::ranges::stable_sort(markers, {}, &audio::MidiTrack::Event::tick);
    return {std::move(markers), 10 * kMeasure, false};
}

MissionTunes::Music tune(std::vector<audio::MidiTrack> tracks) {
    audio::MidiTracks out;
    out.format = 2;
    out.division = kBeat;
    out.tracks = std::move(tracks);
    return std::make_shared<audio::MidiTracks>(std::move(out));
}

struct Listener {
    std::vector<int> picks;
    std::vector<int> counts; // of what there was to pick from
    std::vector<int> keys;   // struck
    audio::ImuseSequencer sequencer{[this](uint8_t status, uint8_t key, uint8_t) {
        if ((status & 0xf0) == 0x90)
            keys.push_back(key);
    }};
    MissionTunes tunes{[this](int count) {
        counts.push_back(count);
        const int pick = picks.empty() ? 0 : picks.front();
        if (!picks.empty())
            picks.erase(picks.begin());
        return pick;
    }};

    Listener() {
        // The calm tune's keys are from 21, 41 and 61, by its tracks; the fight's from 81 and 101.
        const auto at = [](int measure, uint32_t tick = 0) { return uint32_t(measure - 1) * kMeasure + tick; };
        tunes.set(MissionMood::kStalk, tune({track(20, {marker(10, "from fight 6,8"), marker(11, "clear callback"),
                                                        marker(at(2, 100), "to C"), marker(at(7, 100), "to B")}),
                                             track(40, {marker(1, "fight trans 9"), marker(at(9, 10), "start new"),
                                                        marker(at(10, 10), "start new")}),
                                             track(60, {marker(1, "nothing"), marker(at(2, 10), "start new")})}));
        tunes.set(MissionMood::kFight,
                  tune({track(80, {marker(10, "from stalk 3, 5,0,7"), marker(at(5, 500), "to B"),
                                   marker(at(6, 100), "to Bslow")}),
                        track(100, {marker(1, "stalk trans 5.4"), marker(at(5, 10), "start new")})}));
        sequencer.onMarker([this](const std::string &text) { tunes.pass(sequencer, text); });
    }
    /** The keys struck while so many measures pass. */
    std::vector<int> pass(double measures) {
        for (double left = measures * 2; left > 1e-9;) { // at two beats a second
            const double step = std::min(left, std::max(sequencer.untilNext(), 1e-7));
            sequencer.advance(step);
            left -= step;
        }
        return std::exchange(keys, {});
    }
    void to(MissionMood mood) { tunes.setMood(sequencer, mood); }
};

using Keys = std::vector<int>;

void testTunes(const std::filesystem::path &) {
    Listener l;
    l.to(MissionMood::kStalk);
    CHECK((l.pass(0.5) == Keys{21}));
    // At the next marker it goes over to track 3, and at that one's to the
    // fight, which is entered at the second place it names, a beat before.
    l.picks = {1};
    l.to(MissionMood::kFight);
    CHECK((l.pass(0.6) == Keys{22, 61}));
    CHECK((l.pass(1.1) == Keys{62, 81, 85}));
    CHECK((l.counts == std::vector{2}));
    // The fight's end waits for the marker that's slow. The piece that
    // follows goes to one of its own places before the calm tune starts.
    l.to(MissionMood::kStalk);
    l.picks = {1, 0};
    CHECK((l.pass(2.2) == Keys{86, 101, 104, 105, 21, 26}));
    CHECK((l.counts == std::vector{2, 2, 2}));
    // The next fight isn't entered where the last was, if a third pick at most can help it.
    l.counts.clear();
    l.picks = {0, 1, 1, 0};
    l.to(MissionMood::kFight);
    CHECK((l.pass(1.15) == Keys{27, 41, 49, 81, 83}));
    CHECK((l.counts == std::vector{1, 2, 2, 2}));
}

void testSecondThoughts(const std::filesystem::path &) {
    // A fight that's over before the music has left the calm: it stays, though the marker comes.
    Listener l;
    l.to(MissionMood::kStalk);
    CHECK((l.pass(0.5) == Keys{21}));
    l.to(MissionMood::kFight);
    l.to(MissionMood::kStalk);
    CHECK((l.pass(2) == Keys{22, 23}));

    // One that's over while the music is between the tunes: it goes back to where it was.
    Listener back;
    back.to(MissionMood::kStalk);
    CHECK((back.pass(0.5) == Keys{21}));
    back.to(MissionMood::kFight);
    CHECK((back.pass(0.7) == Keys{22, 61}));
    back.to(MissionMood::kStalk);
    CHECK((back.pass(1) == Keys{62}));
    const audio::ImuseSequencer::Place at = back.sequencer.place();
    CHECK(at.track == 1 && at.measure == 2 && at.beat == 2);
    CHECK((back.pass(1) == Keys{23}));

    // One that starts as the tune does never gets the music: the first
    // marker isn't one to leave at, and no more are waited for.
    Listener early;
    early.to(MissionMood::kStalk);
    early.to(MissionMood::kFight);
    CHECK((early.pass(2.5) == Keys{21, 22, 23}));

    // Without the other tune the first plays on.
    Listener lone;
    lone.tunes.set(MissionMood::kFight, nullptr);
    lone.to(MissionMood::kStalk);
    lone.to(MissionMood::kFight);
    CHECK((lone.pass(2.5) == Keys{21, 22, 23}));
}

void testWatch(const std::filesystem::path &) {
    struct Host : MissionHost {
        void setMood(MissionMood mood) override { moods.push_back(mood); }
        std::vector<MissionMood> moods;
    } host;
    using Moods = std::vector<MissionMood>;
    FightWatch watch(host);
    // One at a time they don't make a fight; the fourth at once does.
    watch.warm(5000);
    watch.warm(5000);
    watch.keepWarm(5000); // counts only in a fight
    watch.warm(5000);
    CHECK(host.moods.empty());
    watch.warm(5000);
    CHECK((host.moods == Moods{MissionMood::kFight}));
    // It's over three seconds after the last that kept it hot.
    watch.run(5435);
    CHECK(host.moods.size() == 1);
    for (int i = 0; i < 4; ++i)
        watch.keepWarm(5435);
    watch.run(5436);
    CHECK(host.moods.size() == 1);
    watch.run(5435 + 436);
    CHECK((host.moods == Moods{MissionMood::kFight, MissionMood::kStalk}));
    // From the cold it takes four again.
    host.moods.clear();
    for (int i = 0; i < 3; ++i)
        watch.warm(9000);
    CHECK(host.moods.empty());
    watch.warm(9000);
    CHECK(host.moods.size() == 1);
}

void testPlayer(const std::filesystem::path &tmp) {
    // A long note, heard but for when it's held.
    const Bytes note = {0, 0xc0, 0, 0, 0x90, 60, 100, 0x83, 0x60, 0x90, 62, 100, 0x87, 0x40, 0x80, 62, 0};
    makeDarkForces(tmp);
    writeBytes(tmp / "DARK.GOB", makeGob({{"STALK-01.GMD", makeMusic({note})}, {"FIGHT-01.GMD", bytesOf("none")}}));
    GameFiles files;
    CHECK(!files.open(tmp));
    audio::ImusePlayer player([](int rate) { return std::make_unique<audio::FMSynth>(rate); });
    const auto loudness = [&] {
        std::vector<int16_t> out(2 * 4410);
        player.read(out.data(), 4410, 44100);
        return std::abs(int(*std::ranges::max_element(out, {}, [](int16_t v) { return std::abs(int(v)); })));
    };
    {
        MissionMusic music(player, files, 1);
        music.setVolume(100);
        CHECK(loudness() == 0);
        music.setMood(MissionMood::kStalk);
        music.setMood(MissionMood::kFight); // which can't be read
        CHECK(loudness() > 300);
        music.pause(true);
        for (int i = 0; i < 20; ++i)
            loudness();
        CHECK(loudness() < 30);
        music.setVolume(90); // as when it's changed in the menu
        CHECK(loudness() < 30);
        music.pause(false);
        CHECK(player.playing());
        int most = 0; // up to the next note: this one has died away meanwhile
        for (int i = 0; i < 8; ++i)
            most = std::max(most, loudness());
        CHECK(most > 300);
    }
    CHECK(!player.playing());
}

} // namespace

static const test::Suite kSuite("jedi.unit.music", {{"tunes", testTunes},
                                                    {"second thoughts", testSecondThoughts},
                                                    {"fight watch", testWatch},
                                                    {"player", testPlayer}});
