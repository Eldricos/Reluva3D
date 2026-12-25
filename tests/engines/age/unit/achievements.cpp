// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Midtown Madness 2's achievements are judged by, on records and races
// made up here, the set earned by it, and what fair play takes.
//
//   reluva-tests age.unit.achievements

#include "common/achievements.h"
#include "engines/achievement_sets.h"
#include "engines/age/game/play_files.h"
#include "engines/age/game/progress.h"
#include "engines/registry.h"
#include "tests/engines/age/support.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::age;
using namespace reluva::age::test_support;

namespace {

using Ids = std::set<std::string>;

int racesOf(const std::string & /*city*/, RaceKind kind) {
    return kind == RaceKind::kCheckpoint ? 12 : 10;
}

// A driver at the wheel, the game's own set judged on what they do.
class Driver {
public:
    Driver() {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("age", "mm2", set))
            test::fail(err.message);
        for (const achievements::Achievement &achievement : set.achievements)
            all.insert(achievement.id);
        _session = std::make_unique<achievements::Session>(
            "age/mm2", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.insert(event.achievement->id);
            },
            [] { return 1; });
        progress.setRecord(record, racesOf);
    }

    void line(RaceKind kind) {
        now = {};
        now.kind = kind;
        now.car = "vpbug";
        progress.start();
        step(0.1f);
    }
    void step(float dt) {
        progress.step(now, dt);
        _session->tick([this](const std::string &name) { return progress.fact(name); });
    }
    // Over the line, as RaceScreen::recordResult takes it.
    void finish(int index, int place = 1) {
        const std::string city = now.london ? "london" : "sf";
        now.finished = true;
        now.place = place;
        if (now.kind == RaceKind::kCrashCourse)
            record.passed(city, index);
        else if (now.kind != RaceKind::kCruise)
            record.raced(city, now.kind, index, now.professional, place, 60);
        progress.setRecord(record, racesOf);
        step(0.1f);
    }
    int64_t fact(const std::string &name) const { return progress.fact(name).value_or(-1); }

    DriverProgress progress;
    PlayerRecord record;
    RaceStanding now;
    Ids earned;
    Ids all;

private:
    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
};

void testFacts() {
    Driver d;
    const auto names = DriverProgress::facts();
    CHECK(!d.progress.fact("race.finished").has_value());
    CHECK(d.fact("sf.blitz") == 0);
    // Between them, a Blitz and the stunt have a value for each.
    d.line(RaceKind::kBlitz);
    d.now.timeLeft = 12.7f;
    d.step(0.1f);
    Ids answered;
    const auto ask = [&] {
        for (const std::string &name : names)
            if (d.progress.fact(name))
                answered.insert(name);
    };
    ask();
    CHECK(d.fact("race.time-left") == 12);
    d.line(RaceKind::kCruise);
    d.now.stunt = true;
    d.now.shortOf = 4.2f;
    d.step(0.1f);
    ask();
    CHECK(answered.size() == names.size());
    CHECK(d.fact("race.kind") == 5);
    CHECK(d.fact("race.short-of") == 5);
    CHECK(!d.progress.fact("sf.").has_value());
    CHECK(!d.progress.fact("race").has_value());
    // The launcher offers fair play by the same list.
    const MetaEngine *engine = findEngine("age");
    CHECK(engine && engine->gameplayCapabilities("mm2").achievementFacts == names);
}

void testRecord() {
    Driver d;
    d.line(RaceKind::kCircuit);
    d.now.london = true;
    d.finish(0, 3);
    CHECK(d.fact("london.circuit") == 0); // third isn't won
    // A Professional's win is one at either level.
    d.line(RaceKind::kCircuit);
    d.now.london = d.now.professional = true;
    d.finish(0);
    CHECK(d.fact("london.circuit") == 1);
    CHECK(d.fact("london.professional") == 1);
    CHECK(d.fact("sf.circuit") == 0);
    // Five of London's circuits open the RSi, the rest its paint job.
    for (int i = 1; i < 10; ++i) {
        CHECK(d.fact("garage.cars") == (i < 5 ? 0 : 1));
        d.record.raced("london", RaceKind::kCircuit, i, false, 2);
        d.progress.setRecord(d.record, racesOf);
    }
    CHECK(d.fact("garage.cars") == 1);
    CHECK(d.fact("garage.paint-jobs") == 1);
    d.record.passed("sf", 12);
    d.record.passed("london", 3);
    d.progress.setRecord(d.record, racesOf);
    CHECK(d.fact("lessons") == 2);
    CHECK(d.fact("sf.final") == 1);
    CHECK(d.fact("london.final") == 0);
    CHECK(d.fact("garage.cars") == 2);
}

void testRace() {
    Driver d;
    d.line(RaceKind::kCruise);
    d.now.speed = 50; // 111.8 mph
    d.now.damage = 0.001f;
    d.step(0.1f);
    d.now.speed = 10;
    d.step(0.1f);
    CHECK(d.fact("race.top-speed") == 111);
    CHECK(d.fact("race.damage") == 1);
    // The longest jump that landed: not one onto the roof, nor a fall into
    // the water, after which the car's put back.
    const auto fly = [&](float seconds) {
        d.now.airborne = true;
        d.now.grounded = false;
        d.step(seconds / 2);
        d.step(seconds / 2);
        d.now.airborne = false;
    };
    fly(1.5f);
    CHECK(d.fact("race.longest-jump") == 0);
    d.now.grounded = true;
    d.step(0.1f);
    CHECK(d.fact("race.longest-jump") == 1500);
    fly(4);
    d.step(0.1f);
    d.now.grounded = true;
    d.step(0.1f);
    CHECK(d.fact("race.longest-jump") == 1500);
    fly(8);
    ++d.now.putBack;
    d.now.grounded = true;
    d.step(0.1f);
    CHECK(d.fact("race.longest-jump") == 1500);
    // The next race starts from nothing.
    d.progress.start();
    CHECK(!d.progress.fact("race.top-speed").has_value());
    d.line(RaceKind::kBlitz);
    CHECK(d.fact("race.top-speed") == 0);
    CHECK(DriverProgress::carNumber("vpbug") == 1);
    CHECK(DriverProgress::carNumber("vpddbus") == 11);
    CHECK(DriverProgress::carNumber("vpvwcup") == 20);
    CHECK(DriverProgress::carNumber("vptaxi") == 0);
}

void testChase() {
    Driver d;
    d.line(RaceKind::kCruise);
    const auto chase = [&](int cars) {
        d.now.chasing = cars;
        d.step(0.1f);
        return d.fact("chase.state");
    };
    CHECK(chase(0) == 0);
    CHECK(chase(1) == 1);
    CHECK(chase(3) == 1);
    CHECK(chase(1) == 1);
    CHECK(chase(0) == 2);
    CHECK(d.fact("chase.cars") == 3);
    // Another chase counts its own cars.
    CHECK(chase(1) == 1);
    CHECK(d.fact("chase.cars") == 1);
    // Sunk and put back isn't getting away.
    ++d.now.putBack;
    CHECK(chase(1) == 3);
    CHECK(chase(1) == 3); // though they're still coming
    CHECK(chase(0) == 0);
    CHECK(chase(1) == 1);
    d.now.busted = true;
    CHECK(chase(1) == 3);
    d.now.busted = false;
    CHECK(chase(0) == 0);
}

void testSet() {
    Driver d;
    const auto got = [&](const Ids &ids) {
        const bool same = d.earned == ids;
        if (!same)
            for (const std::string &id : d.earned)
                test::fail("earned " + id);
        d.earned.clear();
        return same;
    };

    // A Blitz, in a bus, then on the last second, then with time in hand.
    d.line(RaceKind::kBlitz);
    d.now.car = "vpbus";
    d.now.timeLeft = 5;
    d.finish(0);
    CHECK(got({"ahead-of-the-clock", "hold-very-tight"}));
    d.line(RaceKind::kBlitz);
    d.now.timeLeft = 0.4f;
    d.now.car = "vpsemi";
    d.finish(1);
    CHECK(got({"down-to-the-wire", "wheres-the-fire"}));
    d.line(RaceKind::kBlitz);
    d.now.timeLeft = 10;
    d.now.professional = true;
    d.finish(1);
    CHECK(got({"turning-professional", "early-for-once"}));

    // A circuit lost, then won in the rain.
    d.line(RaceKind::kCircuit);
    d.now.weather = 3;
    d.finish(0, 2);
    CHECK(got({}));
    d.line(RaceKind::kCircuit);
    d.now.weather = 3;
    d.finish(0);
    CHECK(got({"round-the-block", "wet-weather-driver"}));

    // A checkpoint race through traffic with a scratch, one without, and
    // one with the police behind.
    d.line(RaceKind::kCheckpoint);
    d.now.traffic = 0.2f;
    d.now.touches = 1;
    d.now.damage = 0.004f;
    d.finish(0);
    CHECK(got({"your-own-way"}));
    d.line(RaceKind::kCheckpoint);
    d.now.traffic = 0.2f;
    d.finish(1);
    CHECK(got({"showroom-condition", "excuse-me"}));
    d.line(RaceKind::kCheckpoint);
    d.now.damage = 0.1f;
    d.now.chasing = 2;
    d.step(0.1f);
    d.finish(1);
    CHECK(got({"with-an-escort"}));

    // A cruise: fast, off the ground, and away from the police; not in a
    // lesson, which is about nothing else.
    d.line(RaceKind::kCrashCourse);
    d.now.chasing = 3;
    d.step(1);
    d.now.chasing = 0;
    d.step(1);
    CHECK(got({}));
    d.line(RaceKind::kCruise);
    d.now.speed = 68;
    d.step(1);
    CHECK(got({"hundred-and-fifty"}));
    d.now.airborne = true;
    d.now.grounded = false;
    d.step(2);
    d.now.airborne = false;
    d.now.grounded = true;
    d.step(0.1f);
    CHECK(got({"wheels-up"}));
    for (int cars : {1, 0}) {
        d.now.chasing = cars;
        d.step(1);
    }
    CHECK(got({"nothing-to-see-here"}));
    for (int cars : {1, 3, 2, 0}) {
        d.now.chasing = cars;
        d.step(1);
    }
    CHECK(got({"rush-hour"}));

    // The stunt: too short, then on the edge.
    for (float shortOf : {80.0f, 9.5f}) {
        CHECK(got({}));
        d.line(RaceKind::kCruise);
        d.now.stunt = true;
        d.now.shortOf = shortOf;
        d.finish(0);
    }
    CHECK(got({"end-of-the-pier"}));
}

void testRest() {
    Driver d;
    Ids earned;
    for (const bool london : {false, true}) {
        for (const RaceKind kind : {RaceKind::kBlitz, RaceKind::kCircuit, RaceKind::kCheckpoint})
            for (int i = 0; i < racesOf("", kind); ++i) {
                d.line(kind);
                d.now.london = london;
                d.now.professional = true;
                d.now.damage = 0.5f;
                d.finish(i);
            }
        for (int i = 0; i < 13; ++i) {
            d.line(RaceKind::kCrashCourse);
            d.now.london = london;
            d.finish(i);
        }
    }
    // Those for the record alone: the rest are the test before's.
    for (const char *id : {"no-time-for-the-view", "laps-of-the-bay", "over-every-hill", "mind-the-clock", "ring-road",
                           "the-full-tour", "king-of-the-hills", "toast-of-the-town", "learner-driver", "stunt-licence",
                           "cabbies-badge", "nothing-left-to-teach", "new-keys", "full-garage", "fresh-paint"})
        CHECK(d.earned.count(id) == 1);
    CHECK(d.all.size() == size_t(32));
}

void testPlayFiles(const std::filesystem::path &dir) {
    std::filesystem::remove_all(dir);
    const auto write = [&](const std::string &name, const std::string &text) {
        std::filesystem::create_directories((dir / name).parent_path());
        test::writeFile(dir / name, toBytes(text));
    };
    const auto digests = [&] {
        std::vector<std::string> out;
        for (const PlayFiles &f : playFiles(dir))
            out.push_back(f.digest);
        return out;
    };
    std::filesystem::create_directories(dir);
    test::writeFile(dir / "MM2CORE.AR", buildAr({{"tune/vpbug.info", toBytes("slow"), {}}}));
    write("Midtown2.exe", "program");
    write("players/driver1.plr", "the original's driver");
    const auto whole = digests();
    CHECK(whole.size() == size_t(2));
    CHECK(whole[1] == std::string("d41d8cd98f00b204e9800998ecf8427e")); // none loose
    // A file over an archive's, or a new one among them, in any letter case.
    write("Tune/VPBUG.info", "faster");
    const auto over = digests();
    CHECK(over[0] == whole[0]);
    CHECK(over[1] != whole[1]);
    write("tune/vpmine.info", "a new car");
    CHECK(digests()[1] != over[1]);
    std::filesystem::remove_all(dir / "Tune");
    std::filesystem::remove_all(dir / "tune");
    CHECK(digests() == whole);
    // Another archive, whose files would be read before the rest.
    write("zz.ar", "not one, but there");
    CHECK(digests()[0] != whole[0]);
    // And what's made up here is no release's.
    GameTarget target;
    target.gameId = "mm2";
    target.path = dir;
    CHECK(!findEngine("age")->fairPlayProblems(target).empty());
    std::filesystem::remove_all(dir);
}

const test::Suite kSuite("age.unit.achievements",
                         {
                             {"facts", [](const std::filesystem::path &) { testFacts(); }},
                             {"the record", [](const std::filesystem::path &) { testRecord(); }},
                             {"a race", [](const std::filesystem::path &) { testRace(); }},
                             {"the police", [](const std::filesystem::path &) { testChase(); }},
                             {"the set", [](const std::filesystem::path &) { testSet(); }},
                             {"the rest of it", [](const std::filesystem::path &) { testRest(); }},
                             {"play files", testPlayFiles},
                         });

} // namespace
