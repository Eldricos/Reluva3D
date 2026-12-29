// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Angel Game Engine's unit tests: the game: lessons, the player's
// record, the menus' layout, music, options, replays, drivers, cruising,
// and Control Options' warning for a controller that isn't there.
// Every file is built in the test.

#include "common/headless_system.h"
#include "common/config.h"
#include "engines/age/filesystem.h"
#include "engines/age/formats/lang.h"
#include "engines/age/ui/game_menus.h"
#include "engines/age/ui/screen.h"
#include "tests/engines/age/support.h"
#include "tests/support/native_binding_contract.h"
#include "tests/support/zip_writer.h"

#include <limits>
#include <memory>
#include <fstream>
#include <iterator>
#include <set>

using namespace reluva;
using namespace reluva::age;
using namespace reluva::age::test_support;

namespace {

void testLessons() {
    LessonSettings l;
    CHECK(!parseLessonSettings("Filename,Event,Checkpoints,TimeLimit,AmbDensity,extra,extra,extra,extra,etra,\r\n"
                               "corner0waypoints,4,1,0,0,50,0,0,0,0,0\r\n",
                               l));
    CHECK(l.file == "corner0waypoints" && l.event == LessonEvent::kMinimumSpeed && l.timeLimit == 0 &&
          l.extra[0] == 50);
    LessonSettings none;
    CHECK(parseLessonSettings("Filename,Event\r\n", none));
    // A lesson's checkpoints' fifth column is a radius whatever it's called.
    std::vector<Waypoint> w;
    CHECK(!parseWaypoints("x,y,z,a,poly count,frane rate\n0,0,0,0,7,0\n10,0,0,0,9,0\n", w, true) && w[1].radius == 9);
    CHECK(!parseWaypoints("x,y,z,a,poly count,frane rate\n0,0,0,0,7,0\n10,0,0,0,9,0\n", w) && w[1].radius == 0);

    using R = LessonJudge::Result;
    LessonJudge j;
    LessonJudge::Frame f;
    f.dt = 0.1f;
    // Minimum speed: too slow at a checkpoint fails.
    j.start(l);
    CHECK(j.message() == 232 && j.minimumSpeed() == 50);
    f.clock = 1;
    f.speedMph = 55;
    CHECK(j.step(f) == R::kGoing && j.message() == 237); // up to speed
    f.checkpoint = true;
    f.speedMph = 40;
    CHECK(j.step(f) == R::kFailed && j.message() == 238);

    // Destroy: rammed into submission, done; with police, then lose them
    // at the end; the car at its destination first fails.
    LessonSettings destroy;
    destroy.event = LessonEvent::kDestroy;
    destroy.timeLimit = 100;
    j.start(destroy);
    CHECK(j.message() == 619);
    f = {};
    f.dt = 0.1f;
    f.clock = 5;
    f.finished = true; // the checkpoint's no use yet
    CHECK(j.step(f) == R::kGoing);
    f.targetStopped = true;
    CHECK(j.step(f) == R::kPassed && j.message() == 620);
    j.start(destroy);
    f.police = 6;
    f.finished = false;
    CHECK(j.step(f) == R::kGoing && j.message() == 652); // "Get going!  Lose the tail"
    f.finished = true;
    f.chasing = 1;
    CHECK(j.step(f) == R::kGoing);
    f.chasing = 0;
    CHECK(j.step(f) == R::kPassed && j.message() == 196);
    j.start(destroy);
    f = {};
    f.clock = 5;
    f.targetDone = true;
    CHECK(j.step(f) == R::kFailed && j.message() == 621);

    // No touching: a car touched after the start fails.
    LessonSettings touch;
    touch.event = LessonEvent::kNoTouching;
    j.start(touch);
    f = {};
    f.carTouches = 2; // before the start
    f.clock = 1;
    CHECK(j.step(f) == R::kGoing);
    f.carTouches = 3;
    CHECK(j.step(f) == R::kFailed && j.message() == 230);

    // Cop chase: the end counts once the police are lost; busted fails.
    LessonSettings chase;
    chase.event = LessonEvent::kCopChase;
    chase.timeLimit = 100;
    j.start(chase);
    f = {};
    f.dt = 4; // the opening message gone
    f.clock = 10;
    f.finished = true;
    f.chasing = 2;
    CHECK(j.step(f) == R::kGoing && j.message() == 197);
    f.chasing = 0;
    CHECK(j.step(f) == R::kPassed && j.message() == 196);
    j.start(chase);
    f.busted = true;
    CHECK(j.step(f) == R::kFailed);

    // Follow: escaped fails; kept up with to its end passes, however long
    // (its TimeLimit isn't a clock).
    LessonSettings follow;
    follow.event = LessonEvent::kFollow;
    follow.timeLimit = 36;
    j.start(follow);
    f = {};
    f.clock = 5;
    f.targetDistance = 50;
    CHECK(j.step(f) == R::kGoing);
    f.targetDistance = LessonJudge::kEscape + 1;
    CHECK(j.step(f) == R::kFailed && j.message() == 222);
    j.start(follow);
    f.targetDistance = 30;
    f.clock = 88;
    CHECK(j.step(f) == R::kGoing && j.timeLeft(f.clock) < 0);
    f.targetDone = true;
    CHECK(j.step(f) == R::kPassed && j.message() == 221);

    // Gates: in time, or not.
    LessonSettings gates;
    gates.event = LessonEvent::kGates;
    gates.timeLimit = 22;
    j.start(gates);
    f = {};
    f.clock = 22.5f;
    CHECK(j.step(f) == R::kFailed && j.message() == 244);
}

void testRecord() {
    PlayerRecord r;
    CHECK(!r.parse("# a comment\nrace sf checkpoint 2 a 3\nrace sf checkpoint 2 a 1\nlesson london 3\nnonsense\n"));
    CHECK(r.bestPlace("sf", RaceKind::kCheckpoint, 2, false) == 1 &&
          r.bestPlace("sf", RaceKind::kCheckpoint, 2, true) == 0);
    r.raced("sf", RaceKind::kCheckpoint, 2, false, 4); // not better
    CHECK(r.bestPlace("sf", RaceKind::kCheckpoint, 2, false) == 1);
    CHECK(r.hasPassed("london", 3) && !r.hasPassed("sf", 3));
    PlayerRecord again;
    CHECK(!again.parse(r.text()) && again.bestPlace("sf", RaceKind::kCheckpoint, 2, false) == 1 &&
          again.hasPassed("london", 3));

    // Races open three at a time, each group once every race before is
    // placed 3rd or better; lessons one after another.
    PlayerRecord p;
    CHECK(raceOpen(p, "sf", RaceKind::kBlitz, 2, false, 3, 3) && !raceOpen(p, "sf", RaceKind::kBlitz, 3, false, 3, 3));
    for (int i = 0; i < 3; ++i)
        p.raced("sf", RaceKind::kBlitz, i, false, i == 2 ? 4 : 2);
    CHECK(!raceOpen(p, "sf", RaceKind::kBlitz, 3, false, 3, 3));
    p.raced("sf", RaceKind::kBlitz, 2, true, 3); // a professional's result counts for amateurs
    CHECK(raceOpen(p, "sf", RaceKind::kBlitz, 5, false, 3, 3) && !raceOpen(p, "sf", RaceKind::kBlitz, 6, false, 3, 3));
    CHECK(!raceOpen(p, "sf", RaceKind::kBlitz, 3, true, 3, 3));
    // Lessons in any order; the Final once the three Midterms are passed.
    CHECK(raceOpen(p, "sf", RaceKind::kCrashCourse, 0, false, 3, 3) &&
          raceOpen(p, "sf", RaceKind::kCrashCourse, 11, false, 3, 3) &&
          !raceOpen(p, "sf", RaceKind::kCrashCourse, 12, false, 3, 3));
    p.passed("sf", 3);
    p.passed("sf", 7);
    CHECK(!raceOpen(p, "sf", RaceKind::kCrashCourse, 12, false, 3, 3));
    p.passed("sf", 11);
    CHECK(raceOpen(p, "sf", RaceKind::kCrashCourse, 12, false, 3, 3));

    // Unlocking, as the pictures say.
    const RaceCount twelve = [](const std::string &, RaceKind) { return 12; };
    PlayerRecord u;
    CHECK(unlocked(u, "vpbug", -1, false, twelve)); // no rule: open
    CHECK(!unlocked(u, "vpauditt", -1, false, twelve));
    for (int i = 0; i < 6; ++i)
        u.raced("sf", RaceKind::kCheckpoint, i, false, 3);
    CHECK(unlocked(u, "vpauditt", -1, false, twelve) && !unlocked(u, "vpauditt", -1, true, twelve));
    CHECK(!unlocked(u, "vpauditt", 4, false, twelve)); // all twelve for the paint job
    CHECK(!unlocked(u, "vp4x4", -1, false, twelve));
    u.passed("sf", 12);
    CHECK(unlocked(u, "vp4x4", -1, false, twelve));
    for (const UnlockRule &rule : unlockRules())
        if (rule.car == "vpauditt" && rule.paintJob < 0) {
            CHECK(unlockText(rule, false) ==
                  "To unlock this vehicle, place 1st, 2nd, or 3rd in six San Francisco Checkpoint Races");
            CHECK(unlockText(rule, true) ==
                  "To unlock this vehicle, finish first in six San Francisco Checkpoint Races");
        } else if (rule.car == "vpcab") {
            CHECK(unlockText(rule, false) ==
                  "To unlock this custom paint job, pass London Crash Course Midterm Exam Two");
        }
    // race/<city>/<city>_rewards.csv: the results screen's words.
    const std::vector<Reward> rewards =
        parseRewards("RaceType,RaceNum,CarName,VariantNum (zero if it unlocks a car),\r\n"
                     "blitz,half,vpsemi,0,Good Job! You've unlocked the Freightliner Fire Truck!,\r\n"
                     "crash,3,vpvwcup,6,Congrats!  Mystery paint job for the New Beetle RSi!,\r\n"
                     "circuit,half,vpvwcup,0,Congratulations! You've unlocked the New Beetle RSi!\r\n");
    CHECK(rewards.size() == 3 && rewards[0].kind == "blitz" && rewards[0].which == "half" &&
          rewards[0].car == "vpsemi" && rewards[0].paintJob == 0 &&
          rewards[0].message == "Good Job! You've unlocked the Freightliner Fire Truck!");
    CHECK(rewards[1].which == "3" && rewards[1].paintJob == 6 &&
          rewards[2].message == "Congratulations! You've unlocked the New Beetle RSi!");
}

void testWidgets() {
    std::vector<Widget> w;
    CHECK(!parseWidgets("MENU NAME,ID,WIDGET NAME,ID,X,Y,W,H,DESC\r\n"
                        "Main Menu,1,dvrcc,0,439,242,230,90,4 State crash\r\n"
                        "Main Menu,1,DRIVER NAME,4,177,128,205,24,\r\n"
                        "short,line\r\n",
                        w));
    CHECK(w.size() == 2 && w[0].menu == "Main Menu" && w[0].name == "dvrcc" && w[0].x == 439 && w[0].h == 90 &&
          w[0].desc == "4 State crash" && w[1].desc.empty());
    CHECK(parseWidgets("MENU NAME,ID\r\n", w));
}

void testMusic(const std::filesystem::path &tmp) {
    // The tunes' segments by state (aud/dmusic/csv_files): the race file's
    // and the cruising file's columns differ in order.
    const auto race =
        parseMusicSets("Start Music,Return Music,Idle Race Music,Idle Cop Music,Cop chase music,"
                       "Pause Music,Race results Music,Big air Motif style,Big Air Motif name,Big Air Motif Band\r\n"
                       "EnemyStart,EnemyReturn,EnemyIdle,EnemyIdleCops,EnemyCops,Pause,Results1,GrooverStyle,BigAir,"
                       "BigAir\r\n",
                       true);
    CHECK(race.size() == 1 && race[0].idleCops == "EnemyIdleCops" && race[0].cops == "EnemyCops" &&
          race[0].results == "Results1" && race[0].airStyle == "GrooverStyle" && race[0].airMotif == "BigAir" &&
          race[0].airBand == "BigAir");
    const auto roam = parseMusicSets("Start Music,Return Music,Idle Music,Cop Chase Music,idle cop music,Pause Music\n"
                                     "SunroofStart,SunRoofReturn,SunRoofIdle,SunRoofCops,SunIdleCops,Pause\n",
                                     false);
    CHECK(roam.size() == 1 && roam[0].cops == "SunRoofCops" && roam[0].idleCops == "SunIdleCops");

    // Which segment it asks for as things happen (the segments themselves
    // aren't there: only the choice is checked).
    std::filesystem::remove_all(tmp);
    test::writeFile(tmp / "aud" / "dmusic" / "csv_files" / "singleroam.csv",
                    toBytes("Start,Return,Idle,Cops,IdleCops,Pause\nS,R,I,C,IC,P\n"));
    SearchSet files;
    auto loose = std::make_unique<DirectoryArchive>();
    CHECK(!loose->open(tmp));
    files.add(std::move(loose), 1);
    audio::Mixer mixer(22050);
    GameMusic music;
    CHECK(!music.start(files, mixer, false, 0) && music.segment() == "S");
    GameMusic::State st;
    st.speed = 20;
    music.update(1, st);
    CHECK(music.segment() == "S"); // on the move from the start: the start plays on
    st.speed = 0;
    for (int i = 0; i < 5; ++i)
        music.update(1, st);
    CHECK(music.segment() == "I"); // stopped a while
    st.chased = true;
    music.update(1, st);
    CHECK(music.segment() == "IC");
    st.speed = 20;
    music.update(1, st);
    CHECK(music.segment() == "C"); // chased on the move
    st.chased = false;
    music.update(1, st);
    CHECK(music.segment() == "R"); // the chase over
    st.lastStretch = true;
    music.update(1, st);
    CHECK(music.segment() == "C"); // the final lap
    st.lastStretch = false;
    music.update(1, st);
    CHECK(music.segment() == "R");
    st.paused = true;
    music.update(1, st);
    CHECK(music.segment() == "P");
    // The race restarted: the tune plays on, not from its start.
    CHECK(!music.start(files, mixer, false, 0) && music.segment() == "P");
    music.stop();
    CHECK(music.segment().empty());
    CHECK(music.start(files, mixer, true, 0)); // no race list
}

void testOptions(const std::filesystem::path &tmp) {
    // The defaults: the game's (its help's keyboard table), its names.
    GameOptions o;
    CHECK(o.controlOf(key::kUp) == Control::kThrottle && o.controlOf('w') == Control::kWideAngle &&
          o.controlOf(' ') == Control::kHandbrake && o.controlOf(key::kReturn) == Control::kHorn &&
          o.controlOf('q') == Control::kFullScreenMap && o.controlOf(key::kTab) == Control::kMapToggle &&
          o.controlOf('h') == Control::kHudToggle && o.controlOf(key::kBackspace) == Control::kRearViewMirror &&
          o.controlOf('s') == Control::kNextCheckpoint && o.controlOf('a') == Control::kShiftUp &&
          o.controlOf('v') == Control::kThrillCam && o.controlOf(key::kKp0 + 2) == Control::kLookBack &&
          o.controlOf('f') == Control::kRotatingMap && o.controlOf('5') == Control::kCdNext &&
          o.controlOf('i') == Control::kOpponentPosition && o.keys[size_t(Control::kCameraPan)][0] == 0);
    CHECK(controlStringId(Control::kThrottle) == 280 && controlStringId(Control::kRearViewMirror) == 305 &&
          keyName(key::kUp, GameStrings()) == "Up" && keyName('w', GameStrings()) == "W" &&
          keyName(key::kF1 + 2, GameStrings()) == "F3");
    CHECK(o.otherWith('z', Control::kThrottle) == Control::kShiftDown &&
          o.otherWith('z', Control::kShiftDown) == Control::kCount);

    GameOptions translated;
    std::vector<std::string> tokens;
    CHECK(readControlBindings(translated, Control::kThrottle, tokens));
    CHECK(tokens == std::vector<std::string>{"key:UpArrow"});
    CHECK(replaceControlBindings(translated, Control::kHorn, {"key:G", "key:J"}));
    CHECK(readControlBindings(translated, Control::kHorn, tokens));
    CHECK((tokens == std::vector<std::string>{"key:G", "key:J"}));
    CHECK(!replaceControlBindings(translated, Control::kHorn, {"key:W"}));
    CHECK(!replaceControlBindings(translated, Control::kHorn, {"key:Ctrl+G"}));
    CHECK(!replaceControlBindings(translated, Control::kHorn, {"key:G", "key:G"}));
    CHECK(!replaceControlBindings(translated, Control::kHorn, {"key:G", "key:J", "key:K"}));
    CHECK(readControlBindings(translated, Control::kHorn, tokens));
    CHECK((tokens == std::vector<std::string>{"key:G", "key:J"}));
    CHECK(replaceControlBindings(translated, Control::kHorn, {}));
    CHECK(readControlBindings(translated, Control::kHorn, tokens) && tokens.empty());
    CHECK(!readControlBindings(translated, Control::kLookBack, tokens));
    translated.keys[size_t(Control::kHorn)] = {0, 'g'};
    CHECK(!readControlBindings(translated, Control::kHorn, tokens));
    CHECK(!replaceControlBindings(translated, Control::kHorn, {}));

    GameOptions batch;
    const auto original = batch.keys;
    CHECK(replaceControlBindingBatch(batch,
                                     {{Control::kThrottle, {"key:DownArrow"}}, {Control::kBrakes, {"key:UpArrow"}}}));
    CHECK(batch.controlOf(key::kDown) == Control::kThrottle);
    CHECK(batch.controlOf(key::kUp) == Control::kBrakes);
    const auto swapped = batch.keys;
    CHECK(!replaceControlBindingBatch(batch, {{Control::kThrottle, {"key:G"}}, {Control::kBrakes, {"key:G"}}}));
    CHECK(batch.keys == swapped);
    CHECK(!replaceControlBindingBatch(batch, {{Control::kThrottle, {"key:Q"}}, {Control::kBrakes, {}}}));
    CHECK(batch.keys == swapped);
    CHECK(!replaceControlBindingBatch(batch, {{Control::kThrottle, {}}, {Control::kLookBack, {}}}));
    CHECK(batch.keys == swapped);
    CHECK(replaceControlBindingBatch(batch,
                                     {{Control::kThrottle, {"key:UpArrow"}}, {Control::kBrakes, {"key:DownArrow"}}}));
    CHECK(batch.keys == original);

    const auto catalogue = RaceScreen::inputActions();
    const auto mapping = RaceScreen::nativeBindingControls();
    CHECK(mapping.size() == catalogue.size());
    std::set<Control> mapped;
    for (const auto &action : catalogue) {
        const auto it = mapping.find(input::bindingKey(action));
        CHECK(it != mapping.end());
        if (it != mapping.end())
            CHECK(mapped.insert(it->second).second);
    }
    CHECK(mapping.at("binding.driving.accelerator") == Control::kThrottle);
    CHECK(mapping.at("binding.driving.brake") == Control::kBrakes);
    CHECK(mapping.at("binding.driving.horn") == Control::kHorn);
    CHECK(!mapped.count(Control::kFullScreenMap));
    CHECK(!mapped.count(Control::kCdPlay));
    CHECK(!mapped.count(Control::kChat));

    GameOptions runtimeOptions;
    const std::map<std::string, std::string> runtimeSettings{{"binding.driving.accelerator", "key:UpArrow"},
                                                             {"binding.driving.brake", "axis:4+"},
                                                             {"binding.driving.horn", "key:G"},
                                                             {"binding.driving.camera_pan", ""}};
    const input::BindingSnapshot acknowledged{{"binding.driving.accelerator", {"key:UpArrow"}},
                                              {"binding.driving.horn", {"key:G"}},
                                              {"binding.driving.camera_pan", {}}};
    CHECK(RaceScreen::nativeRuntimeSettings(runtimeSettings, acknowledged, runtimeOptions) == runtimeSettings);
    runtimeOptions.controller = GameOptions::kKeyboardOnly;
    const auto filtered = RaceScreen::nativeRuntimeSettings(runtimeSettings, acknowledged, runtimeOptions);
    CHECK(filtered.at("binding.driving.accelerator") == "key:UpArrow");
    CHECK(!filtered.count("binding.driving.camera_pan"));
    CHECK(filtered.at("binding.driving.brake") == "axis:4+");
    CHECK(filtered.at("binding.driving.horn") == "key:G");
    CHECK(RaceScreen::nativeRuntimeSettings(runtimeSettings, {}, runtimeOptions) == runtimeSettings);

    // Recompute from the complete launcher settings on every mode change.
    // A filtered runtime copy must never become the persistent source.
    runtimeOptions.controller = GameOptions::kGamePad;
    CHECK(RaceScreen::nativeRuntimeSettings(runtimeSettings, acknowledged, runtimeOptions) == runtimeSettings);
    runtimeOptions.controller = GameOptions::kKeyboardOnly;
    CHECK(RaceScreen::nativeRuntimeSettings(runtimeSettings, acknowledged, runtimeOptions) == filtered);

    // A native edit invalidates the equivalence of an acknowledged empty slot.
    CHECK(replaceControlBindings(runtimeOptions, Control::kCameraPan, {"key:G"}));
    CHECK(RaceScreen::nativeRuntimeSettings(runtimeSettings, acknowledged, runtimeOptions) == runtimeSettings);
    CHECK(replaceControlBindings(runtimeOptions, Control::kCameraPan, {}));
    auto changedBaseline = acknowledged;
    changedBaseline["binding.driving.camera_pan"] = {"key:G"};
    CHECK(RaceScreen::nativeRuntimeSettings(runtimeSettings, changedBaseline, runtimeOptions) == runtimeSettings);
    auto changedSettings = runtimeSettings;
    changedSettings["binding.driving.camera_pan"] = "key:G";
    CHECK(RaceScreen::nativeRuntimeSettings(changedSettings, acknowledged, runtimeOptions) == changedSettings);
    CHECK(runtimeSettings.at("binding.driving.camera_pan").empty());

    const auto adapterFolder = tmp / "binding-adapter";
    GameOptions persisted;
    CHECK(!persisted.load(adapterFolder));
    OptionsBindingAdapter adapter(
        persisted, adapterFolder,
        {{"binding.driving.accelerator", Control::kThrottle}, {"binding.driving.brake", Control::kBrakes}});
    const auto expected = adapter.readBindings();
    const input::BindingSnapshot changes{{"binding.driving.accelerator", {"key:DownArrow"}},
                                         {"binding.driving.brake", {"key:UpArrow"}}};
    CHECK(expected.size() == 2);
    persisted.music = !persisted.music;
    CHECK(!adapter.storageUnchanged());
    CHECK(!adapter.canApplyBindings(expected, changes));
    CHECK(!adapter.applyBindings(expected, changes));
    CHECK(!std::filesystem::exists(adapterFolder / GameOptions::kFileName));
    persisted.music = !persisted.music;
    OptionsBindingAdapter duplicate(persisted, adapterFolder,
                                    {{"first", Control::kThrottle}, {"second", Control::kThrottle}});
    CHECK(!duplicate.storageUnchanged());
    CHECK(duplicate.readBindings().empty());
    CHECK(adapter.canApplyBindings(expected, changes));
    CHECK(adapter.applyBindings(expected, changes));
    CHECK(adapter.readBindings() == changes);
    CHECK(!adapter.applyBindings(expected, changes));
    CHECK(adapter.rollbackBindings(changes, expected));
    CHECK(!std::filesystem::exists(adapterFolder / GameOptions::kFileName));
    CHECK(adapter.readBindings() == expected);
    CHECK(adapter.applyBindings(expected, changes));
    adapter.finishTransaction();
    CHECK(adapter.applyBindings(changes, expected));
    CHECK(adapter.rollbackBindings(expected, changes));
    CHECK(adapter.readBindings() == changes);
    GameOptions disk;
    CHECK(!disk.load(adapterFolder));
    CHECK(disk.keys == persisted.keys);
    {
        std::ofstream out(adapterFolder / GameOptions::kFileName, std::ios::app);
        out << "future_setting 1\n";
    }
    CHECK(!adapter.storageUnchanged());
    CHECK(!persisted.load(adapterFolder));
    CHECK(!adapter.storageUnchanged());
    CHECK(adapter.readBindings().empty());
    CHECK(!adapter.applyBindings({}, changes));

    // Exercise the real launcher and native stores through the AGE entry point.
    const auto syncFolder = tmp / "binding-coordinator";
    Config config;
    CHECK(!config.load(tmp / "age-binding-sync.ini"));
    config.set("mm2-test", "engine", "age");
    const std::vector<input::Action> actions{{"horn", "Horn", "driving", {}, false, true}};
    const auto horn = input::bindingKey(actions.front());
    const std::map<std::string, Control> controls{{horn, Control::kHorn}};
    CHECK(!config.save());
    GameOptions nativeOptions;
    CHECK(!nativeOptions.load(syncFolder));
    auto reconcile = [&](std::optional<input::BindingSyncAuthority> authority = std::nullopt,
                         const input::BindingConflictResolution *review = nullptr) {
        return synchronizeOptionsBindings(config, "mm2-test", nativeOptions, syncFolder, actions, controls, authority,
                                          review)
            .status;
    };
    CHECK(reconcile(input::BindingSyncAuthority::kNative) == input::BindingSyncStatus::kApplied);
    CHECK(config.get("mm2-test", horn) == "key:Enter");
    input::ConfigBindingAdapter launcher(config, "mm2-test", actions);
    std::set<std::string> invalid;
    CHECK(launcher.readBaseline(invalid) == launcher.readBindings() && invalid.empty());

    config.set("mm2-test", horn, "key:G");
    CHECK(!config.save());
    CHECK(reconcile() == input::BindingSyncStatus::kApplied);
    CHECK(nativeOptions.controlOf('g') == Control::kHorn);
    CHECK(replaceControlBindings(nativeOptions, Control::kHorn, {"key:J"}));
    CHECK(!nativeOptions.save(syncFolder));
    CHECK(reconcile() == input::BindingSyncStatus::kApplied);
    CHECK(config.get("mm2-test", horn) == "key:J");

    config.set("mm2-test", horn, "key:G");
    CHECK(!config.save());
    CHECK(replaceControlBindings(nativeOptions, Control::kHorn, {}));
    CHECK(!nativeOptions.save(syncFolder));
    const auto baseline = launcher.readBaseline(invalid);
    OptionsBindingAdapter native(nativeOptions, syncFolder, controls);
    input::BindingConflictResolution review{
        baseline, launcher.readBindings(), native.readBindings(), {{horn, input::BindingSyncAuthority::kNative}}};
    review.confirmed = true;
    CHECK(reconcile() == input::BindingSyncStatus::kConflict);
    CHECK(launcher.readBaseline(invalid) == baseline);
    CHECK(config.get("mm2-test", horn) == "key:G");
    auto staleReview = review;
    staleReview.native[horn] = {"key:J"};
    CHECK(reconcile(std::nullopt, &staleReview) == input::BindingSyncStatus::kRejected);
    CHECK(launcher.readBaseline(invalid) == baseline);
    CHECK(reconcile(std::nullopt, &review) == input::BindingSyncStatus::kApplied);
    CHECK(config.has("mm2-test", horn) && config.get("mm2-test", horn).empty());
    CHECK(launcher.readBaseline(invalid) == native.readBindings());
    GameOptions reopenedOptions;
    CHECK(!reopenedOptions.load(syncFolder));
    CHECK(readControlBindings(reopenedOptions, Control::kHorn, tokens) && tokens.empty());

    // Fail baseline persistence after the actual native adapter writes.
    class RejectBaseline final : public input::ConfigBindingAdapter {
    public:
        using input::ConfigBindingAdapter::ConfigBindingAdapter;
        bool saveBaseline(const input::BindingSnapshot &) override {
            attempted = true;
            return false;
        }
        bool attempted = false;
    };
    for (bool existing : {false, true}) {
        const auto folder = tmp / (existing ? "rollback-existing" : "rollback-absent");
        GameOptions options;
        CHECK(!options.load(folder));
        if (existing) {
            options.music = false;
            CHECK(!options.save(folder));
        }
        const auto originalText = options.text();
        const auto originalKeys = options.keys;
        config.set("mm2-test", horn, "key:G");
        CHECK(!config.save());
        RejectBaseline failing(config, "mm2-test", actions);
        OptionsBindingAdapter nativeStore(options, folder, controls);
        const auto originalNative = nativeStore.readBindings();
        const auto originalLauncher = failing.readBindings();
        const auto originalBaseline = failing.readBaseline(invalid);
        input::BindingSyncCoordinator coordinator;
        const auto result = coordinator.synchronize(actions, originalNative, failing, nativeStore, {}, true);
        CHECK(failing.attempted);
        CHECK(result.status == input::BindingSyncStatus::kFailed);
        CHECK(options.keys == originalKeys && options.text() == originalText);
        CHECK(nativeStore.storageUnchanged());
        CHECK(nativeStore.readBindings() == originalNative);
        CHECK(failing.readBindings() == originalLauncher);
        CHECK(failing.readBaseline(invalid) == originalBaseline);
        CHECK(std::filesystem::exists(folder / GameOptions::kFileName) == existing);
        if (existing) {
            std::ifstream in(folder / GameOptions::kFileName, std::ios::binary);
            const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            CHECK(bytes == originalText);
        }
        // A restored adapter must permit a fresh transaction.
        input::ConfigBindingAdapter retry(config, "mm2-test", actions);
        CHECK(coordinator.synchronize(actions, originalNative, retry, nativeStore, {}, true).status ==
              input::BindingSyncStatus::kApplied);
        CHECK(options.controlOf('g') == Control::kHorn);
    }

    // An external writer during baseline persistence must not be overwritten
    // by rollback, even when the native transaction originally created the file.
    class ExternalBaselineFailure final : public input::ConfigBindingAdapter {
    public:
        using input::ConfigBindingAdapter::ConfigBindingAdapter;
        std::filesystem::path path;
        bool injected = false;
        bool saveBaseline(const input::BindingSnapshot &) override {
            std::ofstream out(path, std::ios::binary | std::ios::app);
            out << "external_setting 1\n";
            out.close();
            injected = bool(out);
            return false;
        }
    };
    const auto recoveryFolder = tmp / "rollback-external";
    GameOptions recoveryOptions;
    CHECK(!recoveryOptions.load(recoveryFolder));
    config.set("mm2-test", horn, "key:G");
    CHECK(!config.save());
    ExternalBaselineFailure external(config, "mm2-test", actions);
    external.path = recoveryFolder / GameOptions::kFileName;
    OptionsBindingAdapter recoveryNative(recoveryOptions, recoveryFolder, controls);
    const auto recoveryBaseline = external.readBaseline(invalid);
    const auto recoveryLauncher = external.readBindings();
    const auto recoveryOriginal = recoveryNative.readBindings();
    input::BindingSyncCoordinator recoveryCoordinator;
    CHECK(recoveryCoordinator.synchronize(actions, recoveryOriginal, external, recoveryNative, {}, true).status ==
          input::BindingSyncStatus::kRecoveryRequired);
    CHECK(external.injected);
    CHECK(!recoveryNative.storageUnchanged());
    CHECK(external.readBaseline(invalid) == recoveryBaseline);
    CHECK(external.readBindings() == recoveryLauncher);
    CHECK(std::filesystem::exists(external.path));
    std::ifstream recoveryFile(external.path, std::ios::binary);
    const std::string recoveryBytes((std::istreambuf_iterator<char>(recoveryFile)), std::istreambuf_iterator<char>());
    CHECK(recoveryBytes == recoveryOptions.text() + "external_setting 1\n");
    recoveryFile.close();
    CHECK(recoveryCoordinator.synchronize(actions, recoveryOriginal, external, recoveryNative, {}, true).status ==
          input::BindingSyncStatus::kRejected);

    // Changed, saved and read back.
    o.music = false;
    o.effectsVolume = 0.25f;
    o.balance = -0.5f;
    o.resolution = 2;
    o.objectDetail = 1;
    o.textureQuality = 2;
    o.cloudShadows = 1;
    o.startInCar = true;
    o.controller = GameOptions::kSteeringWheel;
    o.deadZone = 0.6f;
    o.keys[size_t(Control::kHorn)] = {'g', 'j'};
    CHECK(!o.save(tmp));
    GameOptions back;
    CHECK(!back.load(tmp));
    CHECK(!back.music && back.ambient && std::fabs(back.effectsVolume - 0.25f) < 1e-6f &&
          std::fabs(back.balance + 0.5f) < 1e-6f && back.resolution == 2 && back.objectDetail == 1 &&
          back.textureQuality == 2 && back.cloudShadows == 1 && back.startInCar &&
          back.controlOf('j') == Control::kHorn && back.controlOf(key::kReturn) == Control::kCount &&
          back.controller == GameOptions::kSteeringWheel && std::fabs(back.deadZone - 0.6f) < 1e-6f);
    // A stale edit must not overwrite a newer saved copy.
    auto stale = back;
    back.music = true;
    CHECK(!back.save(tmp));
    CHECK(stale.save(tmp));
    CHECK(!stale.fileUnchanged(tmp));
    const auto path = tmp / GameOptions::kFileName;
    std::filesystem::remove(path);
    CHECK(back.save(tmp));
    std::filesystem::create_directory(path);
    GameOptions unreadable;
    CHECK(unreadable.load(tmp));
    CHECK(unreadable.save(tmp));
    std::filesystem::remove(path);
    CHECK(!unreadable.load(tmp));
    CHECK(!unreadable.save(tmp));
    back.music = false;
    back.resetControls();
    CHECK(back.controlOf(key::kReturn) == Control::kHorn && !back.startInCar && !back.music); // the audio stays
    GameOptions none;
    CHECK(!none.load(tmp / "nothing") && none.music); // no file yet: the defaults
    CHECK(GameOptions().farClip() == 4000 && o.steerRate() == 1);

    // Auto reverse: the throttle held against a wall backs the car away
    // once a second's passed; let go, it's in first again.
    CollisionWorld walled;
    walled.add({-300, 0, -300}, {-300, 0, 300}, {300, 0, 300});
    walled.add({-300, 0, -300}, {300, 0, 300}, {300, 0, -300});
    walled.add({-50, 0, -8}, {50, 0, -8}, {50, 10, -8});
    walled.add({-50, 0, -8}, {50, 10, -8}, {-50, 10, -8});
    walled.build(16);
    for (bool assist : {false, true}) {
        CarSim car;
        car.reset(testCar(), {0, 0, 0}, 0);
        car.autoReverse = assist;
        CarControls go;
        go.throttle = 1;
        for (int i = 0; i < 60; ++i)
            car.step(go, walled, 0.05f);
        const float atWall = car.position[2];
        for (int i = 0; i < 40; ++i)
            car.step(go, walled, 0.05f);
        if (assist)
            CHECK(car.gear < 0 && car.position[2] > atWall + 1);
        else
            CHECK(car.gear > 0 && car.position[2] < atWall + 0.5f);
        go.throttle = 0;
        car.step(go, walled, 0.05f);
        CHECK(car.gear > 0);
    }
}

void testReplays(const std::filesystem::path &tmp) {
    Replay r;
    r.name = "Mini: a race / of mine";
    r.city = "london";
    r.kind = int(RaceKind::kCircuit);
    r.race = 3;
    r.level = 1;
    r.car = "vpbug";
    r.paint = 2;
    r.autoReverse = true;
    r.steerRate = 1.25f;
    r.pedestrians = 0;
    for (int i = 0; i < 130; ++i)
        r.frames.push_back({0.05f, uint16_t(i % 7), int8_t(i % 3 - 1), uint8_t(i == 5 ? kReplayManual : 0)});
    r.marks = {{1, 2, 3}, {4, 5, 6}};
    CHECK(std::fabs(r.duration() - 6.5f) < 1e-3f);
    r.changed = true; // run in its conditions as changed on the race menu
    r.laps = 7;
    r.opponents = 2;
    r.timeOfDay = 3;
    r.weather = 2;
    r.cops = 4;
    r.traffic = 0.6f;
    r.peds = 0.2f;

    r.frames[7].padSteer = -90; // a game controller's stick and trigger
    r.frames[7].padThrottle = 200;
    r.frames[8].flags = kReplayManual | kReplayDirectGear;
    r.frames[8].requestedGear = -1;
    r.frames[8].clutch = .812345f;
    r.frames[8].clutchThreshold = .75f;
    // Written and read back as it was.
    Replay back;
    CHECK(!decodeReplay(encodeReplay(r), back));
    CHECK(back.name == r.name && back.city == "london" && back.kind == int(RaceKind::kCircuit) && back.race == 3 &&
          back.level == 1 && back.car == "vpbug" && back.paint == 2 && back.autoReverse &&
          std::fabs(back.steerRate - 1.25f) < 1e-6f && back.pedestrians == 0 && back.frames.size() == 130 &&
          back.frames[5].flags == kReplayManual && back.frames[4].shift == 0 && back.frames[6].keys == 6 &&
          back.marks.size() == 2 && back.marks[1][2] == 6 && back.frames[7].padSteer == -90 &&
          back.frames[7].padThrottle == 200 && back.frames[7].padBrake == 0);
    CHECK(back.changed && back.laps == 7 && back.opponents == 2 && back.timeOfDay == 3 && back.weather == 2 &&
          back.cops == 4 && std::fabs(back.traffic - 0.6f) < 1e-6f && std::fabs(back.peds - 0.2f) < 1e-6f);
    CHECK(back.frames[8].flags == (kReplayManual | kReplayDirectGear) && back.frames[8].requestedGear == -1 &&
          back.frames[8].clutch == .812345f && back.frames[8].clutchThreshold == .75f);
    // A third-version replay has no direct gear or clutch data.
    // A first-version replay (no conditions) still reads, unchanged.
    std::vector<uint8_t> v1 = encodeReplay(r);
    v1[7] = 1;
    // The magic and version (8), the name, city, kind, race, level, car,
    // paint, auto reverse, steering and pedestrians: then the conditions'
    // 14 bytes, which version 1 hadn't.
    const std::ptrdiff_t start =
        8 + std::ptrdiff_t(1 + r.name.size() + 1 + r.city.size() + 1 + 2 + 1 + 1 + r.car.size() + 1 + 1 + 4 + 4);
    auto v3 = encodeReplay(r);
    v3[7] = 3;
    for (size_t i = 0; i < r.frames.size(); ++i) {
        const auto at = start + 14 + 4 + std::ptrdiff_t(i * 11) + 11;
        v3.erase(v3.begin() + at, v3.begin() + at + 9);
    }
    Replay old3;
    CHECK(!decodeReplay(v3, old3) && old3.frames[8].clutch == 0 && !(old3.frames[8].flags & kReplayDirectGear) &&
          old3.frames[7].padThrottle == 200);
    v1 = v3;
    v1[7] = 1;
    v1.erase(v1.begin() + start, v1.begin() + start + 14);
    // Nor each frame's game controller bytes (version 3): 8 bytes a frame
    // after the count.
    for (size_t i = 0; i < r.frames.size(); ++i) {
        const std::ptrdiff_t at = start + 4 + std::ptrdiff_t(i * 8) + 8;
        v1.erase(v1.begin() + at, v1.begin() + at + 3);
    }
    Replay old;
    CHECK(!decodeReplay(v1, old) && !old.changed && old.pedestrians == 0 && old.frames.size() == 130 &&
          old.frames[6].keys == 6 && old.marks.size() == 2);
    r.frames[8].requestedGear = 9;
    CHECK(decodeReplay(encodeReplay(r), back));
    r.frames[8].requestedGear = -1;
    r.frames[8].clutch = 2;
    CHECK(decodeReplay(encodeReplay(r), back));
    r.frames[8].clutch = .812345f;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    for (float dt : {-0.01f, 0.101f, nan, infinity}) {
        Replay invalid = r;
        invalid.frames.front().dt = dt;
        CHECK(decodeReplay(encodeReplay(invalid), back));
        CHECK(back.frames.size() == r.frames.size() && back.frames.front().dt == r.frames.front().dt);
    }
    for (float dt : {0.0f, 0.1f}) {
        Replay valid = r;
        valid.frames.front().dt = dt;
        CHECK(!decodeReplay(encodeReplay(valid), back));
        CHECK(back.frames.front().dt == dt);
    }
    Replay invalid = r;
    invalid.marks.front()[0] = infinity;
    CHECK(decodeReplay(encodeReplay(invalid), back));
    invalid = r;
    invalid.steerRate = nan;
    CHECK(decodeReplay(encodeReplay(invalid), back));
    std::vector<uint8_t> cut = encodeReplay(r);
    cut.resize(cut.size() / 2);
    CHECK(decodeReplay(cut, back) && decodeReplay({1, 2, 3}, back));

    // Every incomplete prefix must fail without replacing the active replay.
    const auto complete = encodeReplay(r);
    CHECK(!decodeReplay(complete, back));
    for (size_t size = 0; size < complete.size(); ++size) {
        const std::vector<uint8_t> prefix(complete.begin(), complete.begin() + size);
        CHECK(decodeReplay(prefix, back));
        CHECK(back.name == r.name && back.frames.size() == r.frames.size() && back.marks.size() == r.marks.size());
    }
    for (float value : {nan, infinity, -infinity}) {
        Replay malformed = r;
        malformed.traffic = value;
        CHECK(decodeReplay(encodeReplay(malformed), back));
        malformed = r;
        malformed.peds = value;
        CHECK(decodeReplay(encodeReplay(malformed), back));
        malformed = r;
        malformed.frames.back().clutch = value;
        CHECK(decodeReplay(encodeReplay(malformed), back));
        malformed = r;
        malformed.frames.back().clutchThreshold = value;
        CHECK(decodeReplay(encodeReplay(malformed), back));
    }

    // Saved under its name, listed, renamed, deleted.
    std::filesystem::remove_all(tmp);
    CHECK(replayFileName(r.name) == "Mini_ a race _ of mine.rpl" && replayFileName("") == "replay.rpl");
    CHECK(!saveReplay(tmp, r));
    r.name = "Another";
    CHECK(!saveReplay(tmp, r));
    auto list = listReplays(tmp);
    CHECK(list.size() == 2 && list[0].name == "Another" && list[1].name == "Mini: a race / of mine" &&
          list[1].race == 3 && std::fabs(list[1].duration - 6.5f) < 1e-3f);
    CHECK(renameReplay(tmp, list[1], "Another"));
    CHECK(listReplays(tmp).size() == 2);
    CHECK(!renameReplay(tmp, list[1], "Best lap"));
    list = listReplays(tmp);
    CHECK(list.size() == 2 && list[1].name == "Best lap" &&
          !std::filesystem::exists(replayFolder(tmp) / "Mini_ a race _ of mine.rpl"));
    CHECK(!deleteReplay(list[0]) && listReplays(tmp).size() == 1);
    // Letters past ASCII kept in the file's name: two names, two files.
    CHECK(replayFileName("Šárka?") == "Šárka_.rpl" && replayFileName("Žárka ×") == "Žárka _.rpl");
    r.name = "Šárka";
    CHECK(!saveReplay(tmp, r));
    r.name = "Žárka";
    CHECK(!saveReplay(tmp, r));
    list = listReplays(tmp);
    CHECK(list.size() == 3 && list[1].name == "Šárka" && list[2].name == "Žárka");
    CHECK(listReplays(tmp / "none").empty());
}

void testDrivers(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    // A record saved without drivers becomes the first driver's.
    PlayerRecord old;
    CHECK(!old.load(tmp));
    old.raced("sf", RaceKind::kBlitz, 2, false, 1, 61.5f);
    old.raced("sf", RaceKind::kBlitz, 2, false, 3, 70.0f); // the best kept
    old.setLastRace("london", RaceKind::kCircuit, 4);
    CHECK(!old.save());
    DriverRoster roster;
    CHECK(!roster.load(tmp));
    CHECK(roster.drivers().size() == 1 && roster.driver().name == "Player" && roster.driver().file == "record.txt");
    PlayerRecord first;
    CHECK(!first.load(tmp, roster.driver().file));
    CHECK(first.bestPlace("sf", RaceKind::kBlitz, 2, false) == 1 &&
          std::fabs(first.bestTime("sf", RaceKind::kBlitz, 2, false) - 61.5f) < 0.01f &&
          first.bestTime("sf", RaceKind::kBlitz, 3, false) < 0);
    std::string city;
    RaceKind kind = RaceKind::kBlitz;
    int index = 0;
    CHECK(first.lastRace(city, kind, index) && city == "london" && kind == RaceKind::kCircuit && index == 4);

    // A new driver: theirs alone, a record of their own; no name twice.
    CHECK(!roster.add("Bob", true) && roster.current() == 1 && roster.driver().professional &&
          roster.driver().file == "record-1.txt");
    CHECK(roster.add("bob", false) && roster.has("BOB") && roster.drivers().size() == 2);
    // Case past ASCII too.
    CHECK(!roster.add("Šárka", false) && roster.has("ŠÁRKA") && roster.add("šárka", false) && !roster.has("Žárka"));
    CHECK(!roster.remove(2));
    roster.setCurrent(1);
    PlayerRecord bob;
    CHECK(!bob.load(tmp, roster.driver().file));
    CHECK(bob.bestPlace("sf", RaceKind::kBlitz, 2, false) == 0 && !bob.lastRace(city, kind, index));
    bob.raced("sf", RaceKind::kBlitz, 2, true, 2, 55);
    CHECK(!bob.save() && !roster.save());
    DriverRoster again;
    CHECK(!again.load(tmp));
    CHECK(again.drivers().size() == 2 && again.current() == 1 && again.drivers()[1].name == "Bob" &&
          again.drivers()[1].professional);

    // Deleted, with the record; never the only one.
    CHECK(!again.remove(0) && again.drivers().size() == 1 && again.current() == 0 &&
          !std::filesystem::exists(tmp / "record.txt") && std::filesystem::exists(tmp / "record-1.txt"));
    CHECK(again.remove(0) && again.drivers().size() == 1);
}

// The race menu's Cruise: the cruise, and the stunt where the city has
// accel0's points; their aimaps; always open; Quick Race remembers it.
void testCruise(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    test::writeFile(tmp / "race" / "sf" / "accel0waypoints.csv",
                    toBytes("x,y,z,a,poly count,frane rate,state changes,texture changes,msg\n"
                            "-1283.6,40.0,854.1,39.6,15,0,0,0,\n-1.2,-0.8,-3.5,47.6,15,0,0,0,\n"));
    SearchSet files;
    auto loose = std::make_unique<DirectoryArchive>();
    CHECK(!loose->open(tmp));
    files.add(std::move(loose), 1);
    const auto sf = raceNames(files, "sf", RaceKind::kCruise);
    const auto london = raceNames(files, "london", RaceKind::kCruise);
    CHECK(sf.size() == 2 && sf[0] == "Cruise" && sf[1] == "Stunt Mode: Acceleration");
    CHECK(london.size() == 1);
    RaceDefinition cruise;
    RaceDefinition stunt;
    CHECK(!loadRace(files, "london", RaceKind::kCruise, kCruiseRace, cruise));
    CHECK(cruise.waypoints.empty() && cruise.settings[0].cops == 4 && cruise.opponents[0].empty());
    CHECK(!loadRace(files, "sf", RaceKind::kCruise, kStuntRace, stunt));
    CHECK(stunt.waypoints.size() == 2 && std::fabs(stunt.waypoints[1].radius - 15) < 0.01f &&
          stunt.settings[1].cops == 0);
    CHECK(raceAiMapName("sf", RaceKind::kCruise, kCruiseRace, true) == "race/sf/roam.aimap_p");
    PlayerRecord record;
    CHECK(raceOpen(record, "sf", RaceKind::kCruise, kStuntRace, false, 3, 3));
    record.setLastRace("sf", RaceKind::kCruise, kStuntRace);
    std::string city;
    RaceKind kind = RaceKind::kBlitz;
    int index = 0;
    CHECK(record.lastRace(city, kind, index) && kind == RaceKind::kCruise && index == kStuntRace);
}

// An 8 x 8 baseline JPEG (dark purple), made for this test: the menus
// won't open without their background picture.
const std::vector<uint8_t> kTinyJpeg = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00,
    0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x10, 0x0b, 0x0c, 0x0e, 0x0c, 0x0a, 0x10, 0x0e, 0x0d, 0x0e, 0x12, 0x11, 0x10,
    0x13, 0x18, 0x28, 0x1a, 0x18, 0x16, 0x16, 0x18, 0x31, 0x23, 0x25, 0x1d, 0x28, 0x3a, 0x33, 0x3d, 0x3c, 0x39, 0x33,
    0x38, 0x37, 0x40, 0x48, 0x5c, 0x4e, 0x40, 0x44, 0x57, 0x45, 0x37, 0x38, 0x50, 0x6d, 0x51, 0x57, 0x5f, 0x62, 0x67,
    0x68, 0x67, 0x3e, 0x4d, 0x71, 0x79, 0x70, 0x64, 0x78, 0x5c, 0x65, 0x67, 0x63, 0xff, 0xdb, 0x00, 0x43, 0x01, 0x11,
    0x12, 0x12, 0x18, 0x15, 0x18, 0x2f, 0x1a, 0x1a, 0x2f, 0x63, 0x42, 0x38, 0x42, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0xff, 0xc0, 0x00, 0x11, 0x08, 0x00, 0x08, 0x00, 0x08, 0x03, 0x01, 0x22, 0x00,
    0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xff, 0xc4, 0x00, 0x1f, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a,
    0x0b, 0xff, 0xc4, 0x00, 0xb5, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05, 0x05, 0x04, 0x04, 0x00,
    0x00, 0x01, 0x7d, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
    0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08, 0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0, 0x24, 0x33, 0x62,
    0x72, 0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x34, 0x35, 0x36, 0x37,
    0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a,
    0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85,
    0x86, 0x87, 0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6,
    0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7,
    0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7,
    0xe8, 0xe9, 0xea, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa, 0xff, 0xc4, 0x00, 0x1f, 0x01, 0x00,
    0x03, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03,
    0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0xff, 0xc4, 0x00, 0xb5, 0x11, 0x00, 0x02, 0x01, 0x02, 0x04, 0x04,
    0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77, 0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31,
    0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xa1, 0xb1, 0xc1, 0x09,
    0x23, 0x33, 0x52, 0xf0, 0x15, 0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a,
    0x26, 0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a,
    0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74, 0x75,
    0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96,
    0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7,
    0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8,
    0xd9, 0xda, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9,
    0xfa, 0xff, 0xda, 0x00, 0x0c, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3f, 0x00, 0xe2, 0x68, 0xa2, 0x8a,
    0xf4, 0x0d, 0x8f, 0xff, 0xd9};

// A HeadlessSystem with a game controller plugged in, or not.
class ControllerSystem : public HeadlessSystem {
public:
    bool connected = false;
    bool readGamepad(GamepadState &out) override {
        out = {};
        return connected;
    }
};

// Control Options' CONTROLLERS: leaving the keyboard for a controller
// that isn't there asks first (Control Warning); Esc goes back to the
// keyboard, OK keeps the choice; with one connected it doesn't ask.
void testControlWarning(const std::filesystem::path &tmp) {
    const std::string widgets = "MENU NAME,ID,WIDGET NAME,ID,X,Y,W,H,DESC\r\n"
                                "Control Options,5,opt_def,0,346,379,225,35,4 State\r\n"
                                "Control Options,5,ctrl_aut,3,40,64,22,22,5 State autorev\r\n"
                                "Control Options,5,ctrl_pov,4,40,91,22,22,5 State pov\r\n"
                                "Control Options,5,ctrl_fbk,5,40,118,22,22,5 State force\r\n"
                                "Control Options,5,CONTROLLERS,6,404,74,205,19,\r\n"
                                "Control Options,5,Steering Sensitivity,7,450,108,186,29,\r\n"
                                "Control Options,5,Joystick Dead Zone,8,450,142,186,29,\r\n"
                                "Control Options,5,ctrl_cus,12,348,315,230,35,4 State\r\n"
                                "Control Warning,21,dlg_ok,0,180,176,79,34,4 State\r\n"
                                "Control Warning,21,dlg_cancel,1,18,176,79,34,4 State\r\n";
    const std::filesystem::path install = tmp / "mm2";
    std::filesystem::create_directories(install);
    test::writeFile(install / "mm2core.ar",
                    buildAr({{"tune/widget.csv", test::toBytes(widgets), {}}, {"jpg/opt_bk.jpg", kTinyJpeg, {}}}));
    SearchSet files;
    std::vector<std::string> warnings;
    CHECK(!mountGame(files, install, warnings));
    const GameStrings strings; // none: the menus' own words
    const GameOptions before = currentOptions();
    auto key = [](GameMenus &menus, uint32_t k) {
        Event ev;
        ev.type = EventType::kKeyDown;
        ev.key = k;
        menus.handle(ev);
    };

    ControllerSystem sys;
    GameMenus menus(sys, files, strings, nullptr, tmp / "save");
    CHECK(menus.loaded());
    menus.open(GameMenus::Screen::kControl);
    for (int i = 0; i < 3; ++i) // to CONTROLLERS, past the three checks
        key(menus, key::kDown);
    key(menus, key::kLeft); // Game Pad (the default) to Joystick: no warning, not from the keyboard
    CHECK(menus.screen() == GameMenus::Screen::kControl);
    key(menus, key::kLeft);  // to Keyboard
    key(menus, key::kRight); // to Joystick, with none connected
    CHECK(menus.screen() == GameMenus::Screen::kControlWarning);
    Surface screen;
    screen.create(640, 480, PixelFormat::kRGBA32);
    menus.draw(screen, 0); // the dialog's box drawn over the screen, its purple at its middle
    const uint8_t *middle = &screen.pixels[size_t(127 + 112) * size_t(screen.pitch) + size_t(170 + 150) * 4];
    CHECK(middle[0] == 20 && middle[1] == 0 && middle[2] == 64);
    key(menus, key::kEscape); // back to the keyboard
    CHECK(menus.screen() == GameMenus::Screen::kControl);
    key(menus, key::kUp); // to Done, and keep it
    key(menus, key::kReturn);
    CHECK(currentOptions().controller == GameOptions::kKeyboardOnly);

    menus.open(GameMenus::Screen::kControl);
    for (int i = 0; i < 3; ++i)
        key(menus, key::kDown);
    key(menus, key::kRight); // Keyboard to Joystick, none connected: asks
    CHECK(menus.screen() == GameMenus::Screen::kControlWarning);
    key(menus, key::kReturn); // OK: kept
    CHECK(menus.screen() == GameMenus::Screen::kControl);
    key(menus, key::kUp);
    key(menus, key::kReturn);
    CHECK(currentOptions().controller == GameOptions::kJoystick);

    // With one connected, from the keyboard again: no question.
    sys.connected = true;
    menus.open(GameMenus::Screen::kControl);
    for (int i = 0; i < 3; ++i)
        key(menus, key::kDown);
    key(menus, key::kLeft);  // Joystick to Keyboard
    key(menus, key::kRight); // and back, with one there
    CHECK(menus.screen() == GameMenus::Screen::kControl);
    setCurrentOptions(before);
}

// The adapter holds the options it reads by reference; this one owns them.
struct OwnedOptions {
    std::unique_ptr<GameOptions> options = std::make_unique<GameOptions>();
};
class OwnedOptionsAdapter : private OwnedOptions, public OptionsBindingAdapter {
public:
    explicit OwnedOptionsAdapter(const std::filesystem::path &folder)
        : OptionsBindingAdapter(*options, folder, RaceScreen::nativeBindingControls()) {
        CHECK(!options->load(folder));
    }
};

static void testControlsContract(const std::filesystem::path &tmp) {
    const auto folder = tmp / "controls-contract";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    test::NativeBindingFixture f;
    f.name = "age";
    f.actions = RaceScreen::inputActions();
    f.open = [folder] { return std::make_unique<OwnedOptionsAdapter>(folder); };
    f.stored = [folder] {
        std::ifstream in(folder / GameOptions::kFileName, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    f.action = "binding.driving.horn";
    f.setBehind = [folder](const std::vector<std::string> &keys) {
        GameOptions menu;
        CHECK(!menu.load(folder));
        CHECK(replaceControlBindings(menu, Control::kHorn, keys));
        CHECK(!menu.save(folder));
    };
    f.freeKeys = {"key:K"};
    f.otherFreeKeys = {"key:J", "key:G"};
    f.takenKeys = {"key:Q"}; // Full Screen Map's, which the launcher doesn't list
    test::checkNativeAdapter(f);
    test::checkNativeSynchronization(tmp, f);
}

} // namespace

static const reluva::test::Suite
    kSuite("age.unit.game", {
                                {"lessons", [](const std::filesystem::path &) { testLessons(); }},
                                {"record", [](const std::filesystem::path &) { testRecord(); }},
                                {"widgets", [](const std::filesystem::path &) { testWidgets(); }},
                                {"music", [](const std::filesystem::path &tmp) { testMusic(tmp); }},
                                {"options", [](const std::filesystem::path &tmp) { testOptions(tmp); }},
                                {"replays", [](const std::filesystem::path &tmp) { testReplays(tmp); }},
                                {"drivers", [](const std::filesystem::path &tmp) { testDrivers(tmp); }},
                                {"cruise", [](const std::filesystem::path &tmp) { testCruise(tmp); }},
                                {"control warning", [](const std::filesystem::path &tmp) { testControlWarning(tmp); }},
                                {"control sync contract", testControlsContract},
                            });
