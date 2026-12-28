// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/save_replace.h"
#include "engines/registry.h"
#include "engines/testbed/diagnostics.h"
#include "gui/library_maintenance.h"
#include "gui/library_layout.h"
#include "gui/game_metadata.h"
#include "common/pause_clock.h"
#include "common/frame_pacer.h"
#include "emulation/x86/pause_gate.h"
#include <thread>
#include "gui/desktop_integration.h"
#include "common/developer.h"
#include "gui/discord_presence.h"
#include "gui/system_info.h"
#include "tests/support/test.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <limits>
#include <tuple>

namespace {
using namespace reluva;
namespace fs = std::filesystem;

void testDiagnosticExport(const fs::path &tmp) {
    const std::string report = "Testbed: report_begin version=1\nTestbed: frames=1\nTestbed: report_end\n";
    CHECK(!testbed::exportReport({}, report));
    CHECK(!testbed::exportReport(tmp, "incomplete"));
    CHECK(!fs::exists(tmp / "testbed-diagnostics.txt"));
    CHECK(testbed::exportReport(tmp, report));
    const auto file = tmp / "testbed-diagnostics.txt";
    {
        std::ifstream in(file, std::ios::binary);
        const std::string actual{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        CHECK(actual == report);
    }
    CHECK(!testbed::exportReport(tmp, "Testbed: report_begin version=1\n"));
    CHECK(fs::file_size(file) == report.size());
    const std::string replacement = "Testbed: report_begin version=1\nTestbed: frames=20\nTestbed: report_end\n";
    CHECK(testbed::exportReport(tmp, replacement));
    CHECK(fs::file_size(file) == replacement.size());
    CHECK(testbed::validReport(replacement));
    CHECK(!testbed::exportReport(tmp, report + replacement));
    CHECK(!testbed::exportReport(tmp, "Testbed: report_begin version=1\nTestbed: report_end\n"));
    CHECK(!testbed::exportReport(tmp, "Testbed: report_begin version=1\nforeign line\nTestbed: report_end\n"));
    CHECK(!testbed::exportReport(tmp, "Testbed: report_begin version=1\nTestbed: bad\r\nTestbed: report_end\n"));
    CHECK(!testbed::exportReport(tmp, "Testbed: report_begin version=2\nTestbed: frames=1\nTestbed: report_end\n"));
    {
        std::ifstream in(file, std::ios::binary);
        const std::string actual{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        CHECK(actual == replacement);
    }
    const auto blocked = tmp / "blocked-export";
    fs::create_directories(blocked / "testbed-diagnostics.txt");
    CHECK(!testbed::exportReport(blocked, report));
    CHECK(fs::is_directory(blocked / "testbed-diagnostics.txt"));
}

void testHeldHistory(const fs::path &) {
    testbed::HeldHistory<int> history;
    history.down(1);
    history.down(1);
    history.down(2);
    CHECK(history.held.size() == 2 && history.downs == 3 && history.duplicateDowns == 1);
    history.up(3);
    CHECK(history.unmatchedUps == 1 && history.held.size() == 2);
    history.resetCounts();
    CHECK(history.held.size() == 2 && history.downs == 0 && history.unmatchedUps == 0);
    history.up(1);
    history.clear();
    history.clear();
    CHECK(history.held.empty() && history.cleared == 1 && history.ups == 1);
    history.up(2);
    CHECK(history.unmatchedUps == 1);
    history.down(2);
    history.up(2);
    CHECK(history.held.empty() && history.duplicateDowns == 0);
}

void testFrameHistory(const fs::path &) {
    testbed::FrameHistory history;
    CHECK(history.fps() == 0);
    for (double ms : {0.0, 5.0, 8.0, 25.0, 100.0})
        history.observe(ms);
    CHECK(history.count == 5 && history.sum == 138);
    CHECK(history.minimum == 0 && history.maximum == 100);
    CHECK(history.buckets[0] == 2 && history.buckets[1] == 1);
    CHECK(history.buckets[2] == 1 && history.buckets[3] == 1);
    CHECK(std::abs(history.fps() - 5000.0 / 138) < 0.001);
    history.observe(-1);
    history.observe(std::numeric_limits<double>::infinity());
    history.observe(std::numeric_limits<double>::quiet_NaN());
    CHECK(history.rejected == 3 && history.count == 5 && history.sum == 138);
    history = {};
    for (int i = 0; i < 1000; ++i)
        history.observe(20);
    CHECK(history.count == 1000 && history.fps() == 50);
    CHECK(history.minimum == 20 && history.maximum == 20);
    history = {};
    history.observe(std::numeric_limits<double>::max());
    history.observe(std::numeric_limits<double>::max());
    CHECK(history.count == 1 && history.rejected == 1);
    CHECK(std::isfinite(history.sum) && std::isfinite(history.fps()));
    history = {};
    history.observe(std::numeric_limits<double>::min());
    CHECK(history.fps() == 0);
}

void testDiagnosticHistory(const fs::path &) {
    testbed::ControllerHistory history;
    const std::array<float, 2> first{-.5f, .25f};
    const std::array<float, 2> second{.5f, .75f};
    history.observe(true, false, 1, first);
    CHECK(history.changes == 1 && history.samples == 0);
    history.observe(true, true, 1, first);
    history.observe(true, true, 1, second);
    CHECK(history.samples == 2 && history.readyChanges == 1);
    CHECK(history.minimum[0] == -.5f && history.maximum[0] == .5f);
    CHECK(history.minimum[1] == .25f && history.maximum[1] == .75f);
    const std::array<float, 2> invalid{0, std::numeric_limits<float>::quiet_NaN()};
    history.observe(true, true, 1, invalid);
    CHECK(history.samples == 2 && history.rejected == 1 && history.suppressed == 1);
    history.observe(false, true, 1, first);
    CHECK(!history.ready && history.samples == 0 && history.instance == 0);
    history.observe(true, true, 2, second);
    CHECK(history.changes == 3 && history.samples == 1);
    CHECK(history.minimum[0] == .5f);
    const std::array<float, 33> oversized{};
    history.observe(true, true, 2, oversized);
    CHECK(history.samples == 1 && history.rejected == 2 && history.suppressed == 2);
    const std::array<float, 1> changedAxes{-.75f};
    history.observe(true, true, 2, changedAxes);
    CHECK(history.axisCount == 1 && history.samples == 1 && history.minimum[0] == -.75f);
    history.observe(true, false, 2, changedAxes);
    CHECK(!history.ready && history.samples == 1);
    history.observe(true, true, 3, first);
    CHECK(history.instance == 3 && history.samples == 1 && history.axisCount == 2);
    CHECK(history.minimum[0] == -.5f && history.maximum[0] == -.5f);
    history = {};
    CHECK(history.changes == 0 && history.samples == 0);
    testbed::PauseHistory pause;
    pause.observe(false, 0, 0, 0);
    pause.observe(true, 10, 100, 200);
    pause.observe(true, 20, 110, 210);
    CHECK(pause.pending && pause.requests == 1 && pause.completed == 0);
    pause.observe(false, 1010, 102, 204);
    pause.observe(false, 2010, 200, 300);
    CHECK(!pause.pending && pause.completed == 1);
    CHECK(pause.wallMs == 1000 && pause.gameMs == 2 && pause.audioFrames == 4);
    pause.observe(true, 3000, 300, 400);
    pause.observe(false, 2999, 299, 399);
    CHECK(pause.completed == 2 && pause.wallMs == 1000);
    CHECK(pause.gameMs == 2 && pause.audioFrames == 4);
    CHECK(pause.invalidIntervals == 1);
    pause.observe(true, std::numeric_limits<double>::infinity(), 400, 500);
    pause.observe(false, 5000, 400, 500);
    CHECK(pause.invalidIntervals == 2 && pause.wallMs == 1000);
    CHECK(testbed::elapsedCounter(0, 1) == 0);
    CHECK(testbed::elapsedCounter(10, 10) == 0);
    CHECK(testbed::elapsedCounter(20, 10) == 10);
    pause = {};
    CHECK(!pause.pending && pause.requests == 0 && pause.wallMs == 0);
    for (unsigned i = 0; i < 100; ++i) {
        pause.observe(true, i * 100.0, i * 10, i * 20);
        pause.observe(true, i * 100.0 + 1, i * 10, i * 20);
        pause.observe(false, i * 100.0 + 50, i * 10, i * 20);
        pause.observe(false, i * 100.0 + 51, i * 10, i * 20);
    }
    CHECK(pause.requests == 100 && pause.completed == 100 && !pause.pending);
    CHECK(pause.wallMs == 5000 && pause.gameMs == 0 && pause.audioFrames == 0);
    CHECK(pause.invalidIntervals == 0);
    pause = {};
    const auto largest = std::numeric_limits<uint64_t>::max();
    const auto largestWall = std::numeric_limits<double>::max();
    pause.observe(true, -largestWall, 0, 0);
    pause.observe(false, largestWall, largest, largest);
    CHECK(pause.invalidIntervals == 1 && pause.wallMs == 0);
    CHECK(pause.gameMs == largest && pause.audioFrames == largest);
    pause.observe(true, 0, 0, 0);
    pause.observe(false, largestWall, 1, 1);
    CHECK(pause.invalidIntervals == 2 && pause.wallMs == largestWall);
    CHECK(pause.gameMs == largest && pause.audioFrames == largest);
    pause.observe(true, 0, 0, 0);
    pause.observe(false, largestWall, 0, 0);
    CHECK(pause.invalidIntervals == 3 && pause.wallMs == largestWall);
    CHECK(testbed::intervalBucket(0) == 0);
    CHECK(testbed::intervalBucket(7.999) == 0);
    CHECK(testbed::intervalBucket(8) == 1);
    CHECK(testbed::intervalBucket(25) == 2);
    CHECK(testbed::intervalBucket(100) == 3);
    CHECK(testbed::intervalBucket(-1) == -1);
    CHECK(testbed::intervalBucket(std::numeric_limits<double>::infinity()) == -1);
}

void testLibraryLayout(const fs::path &) {
    const float black[] = {0, 0, 0};
    const float white[] = {1, 1, 1};
    CHECK(std::abs(layout::contrast(black, white) - 21.0f) < 0.001f);
    CHECK(layout::contrast(white, white) == 1.0f);
    CHECK(layout::dialogExtent(800, 600) == 584);
    CHECK(layout::dialogExtent(300, 600) == 300);
    CHECK(layout::dialogExtent(300, 0) == 1);
    // Large windows: three quarters of the launcher, at most 980 wide (scaled).
    CHECK(layout::largeWindowWidth(1280, 1) == 960);
    CHECK(layout::largeWindowWidth(1920, 1) == 980);
    CHECK(layout::largeWindowWidth(1920, 1.5f) == 1440);
    CHECK(layout::largeWindowWidth(400, 2) == 300);
    CHECK(std::abs(layout::largeWindowHeight(800) - 704) < .01f);
    CHECK(layout::largeWindowHeight(0) == 1);
    CHECK(layout::labelsBeside(960, 1));
    CHECK(!layout::labelsBeside(960, 2));
    CHECK(layout::stackedLibraryHeight(400, 1) == 180);
    CHECK(layout::stackedLibraryHeight(100, 2) <= 55.1f);
    CHECK(layout::stackedLibraryHeight(0, 1) == 1);
    CHECK(layout::stackedLibraryHeight(-100, 1) == 1);
    CHECK(layout::stackedLibraryHeight(0.5f, 2) == 1);
    CHECK(layout::stackedLibraryHeight(1, 1) == 1);
    CHECK(layout::stackedLibraryHeight(1, 0) == 1);
    CHECK(layout::stackedLibraryHeight(1, -1) == 1);
    CHECK(layout::narrow(579, 1));
    CHECK(!layout::narrow(580, 1));
    CHECK(layout::narrow(1000, 2));
    CHECK(layout::gridColumns(0, 1) == 1);
    CHECK(layout::gridColumns(432, 1) == 3);
    CHECK(layout::gridColumns(864, 2) == 3);
    CHECK(layout::gridColumns(100000, 1) == 32);
    CHECK(layout::gridColumns(std::numeric_limits<float>::quiet_NaN(), 1) == 1);
    CHECK(layout::gridColumns(432, std::numeric_limits<float>::infinity()) == 1);
    CHECK(layout::dialogExtent(300, std::numeric_limits<float>::quiet_NaN()) == 1);
    CHECK(layout::actionHeight(20, 20, 13) == 1);
    CHECK(layout::actionHeight(400, 20, 13) == 260);
    for (float invalid : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                          -std::numeric_limits<float>::infinity()}) {
        CHECK(layout::stackedLibraryHeight(invalid, 1) == 1);
        CHECK(layout::stackedLibraryHeight(400, invalid) == 1);
        CHECK(layout::narrow(invalid, 1));
        CHECK(layout::narrow(800, invalid));
        CHECK(layout::actionHeight(invalid, 20, 13) == 1);
        CHECK(layout::actionHeight(400, invalid, 13) == 1);
        CHECK(layout::actionHeight(400, 20, invalid) == 1);
        const float malformed[] = {invalid, invalid, invalid};
        CHECK(layout::contrast(malformed, white) == layout::contrast(black, white));
    }
    CHECK(layout::actionHeight(400, -20, 13) == 1);
    CHECK(layout::actionHeight(400, 20, -13) == 1);
}

void testMetadata(const fs::path &) {
    CHECK(metadata::invalidRecords().empty());
    CHECK(metadata::lookup("testbed", "testbed").at("compatibility") == "diagnostic");
    CHECK(metadata::lookup("testbed", "").at("title") == "Reluva Testbed");
    CHECK(metadata::lookup("newworlds", "newworlds").at("compatibility") == "partial");
    // Every game's known-issues page is in the repository.
    for (const auto &[engine, game] :
         std::vector<std::pair<const char *, const char *>>{{"age", "mm2"},
                                                            {"awe", "attwn"},
                                                            {"awe", "motoe"},
                                                            {"botf", "botf"},
                                                            {"clue", "clue"},
                                                            {"clue", "clue-uk"},
                                                            {"idtech3", "stvef"},
                                                            {"ishell", "crystalkey"},
                                                            {"legoisland", "legoisland"},
                                                            {"netimmerse", "legoalphateam"},
                                                            {"newworlds", "newworlds"},
                                                            {"nfs", "nfs2se"},
                                                            {"nfs", "nfs3"},
                                                            {"phoenixvr", "shmummy"},
                                                            {"scoobydoo", "jinx"},
                                                            {"simant", "simant"},
                                                            {"sith", "jk"},
                                                            {"sith", "mots"},
                                                            {"stgenerations", "stgenerations"},
                                                            {"stharbinger", "ds9harbinger"},
                                                            {"unreal", "ds9fallen"},
                                                            {"yahtzee", "yahtzee"}}) {
        const auto record = metadata::lookup(engine, game);
        const auto page = record.find("known_issues");
        CHECK(page != record.end() && fs::is_regular_file(fs::path(RELUVA_SOURCE_DIR) / page->second));
    }
    auto invalid = metadata::lookup("clue", "clue");
    invalid["known_issues"] = "docs/../secret.md";
    CHECK(!metadata::valid(invalid));
    invalid["known_issues"] = "https://example.com/a.md";
    CHECK(!metadata::valid(invalid));
    invalid["known_issues"] = "docs/a b.md";
    CHECK(!metadata::valid(invalid));
    invalid["known_issues"] = "docs/engines/clue/KNOWN_DIFFERENCES.md";
    CHECK(metadata::valid(invalid));
    invalid["max_players"] = "-1";
    CHECK(!metadata::valid(invalid));
    invalid["max_players"] = "0";
    CHECK(!metadata::valid(invalid));
    invalid["max_players"] = "6";
    CHECK(metadata::valid(invalid));
    CHECK(metadata::lookup("clue", "clue").at("title") == "Clue");
    CHECK(metadata::lookup("clue", "clue-uk").at("title") == "Cluedo");
    CHECK(metadata::lookup("age", "mm2").at("description").find("San Francisco") != std::string::npos);
    CHECK(metadata::lookup("unknown", "unknown").empty());
    CHECK(metadata::parse("[game]\r\ntitle=a=b\r\nlanguages=\r\n").at("title") == "a=b");
    CHECK(metadata::parse("[game]\ntitle=a\ntitle=b\n").empty());
    CHECK(metadata::parse("title=a\n").empty());
    CHECK(metadata::parse("[game]\ntitle=a\x7f\n").empty());
    CHECK(metadata::parse("[game]\ntitle=a\x01\n").empty());
    CHECK(metadata::parse("[game]\ninvalid line\n").empty());
    CHECK(metadata::parse("[game]\n[other]\ntitle=a\n").empty());
    CHECK(!metadata::valid(metadata::parse("[game]\ntitle=a\n")));
}

// The engine `id` if this build has it. A build can leave any engine out
// (engines.cfg), so its checks are skipped; a name that isn't an engine
// at all is a mistake in the test.
const MetaEngine *builtEngine(const char *id) {
    if (!fs::is_directory(fs::path(RELUVA_SOURCE_DIR) / "src" / "engines" / id))
        test::fail(std::string(id) + " isn't an engine");
    return findEngine(id);
}

// Every game Reluva has, with the name the library lists it by; the test
// bed needs no files of its own. "every game listed" keeps this complete.
struct KnownGame {
    const char *engine;
    const char *game;
    const char *name;
    bool installed = true;
};
const std::vector<KnownGame> &everyGame() {
    static const std::vector<KnownGame> kGames = {
        {"idtech3", "stvef", "Star Trek: Voyager - Elite Force"},
        {"age", "mm2", "Midtown Madness 2"},
        {"awe", "motoe", "Agatha Christie: Murder on the Orient Express"},
        {"awe", "attwn", "Agatha Christie: And Then There Were None"},
        {"unreal", "ds9fallen", "Star Trek: Deep Space Nine - The Fallen"},
        {"botf", "botf", "Star Trek: Birth of the Federation"},
        {"netimmerse", "legoalphateam", "LEGO Alpha Team"},
        {"stharbinger", "ds9harbinger", "Star Trek: Deep Space Nine - Harbinger"},
        {"stgenerations", "stgenerations", "Star Trek: Generations"},
        {"sith", "jk", "Jedi Knight: Dark Forces II"},
        {"sith", "mots", "Jedi Knight: Mysteries of the Sith"},
        {"clue", "clue", "Clue: Murder at Boddy Mansion"},
        {"clue", "clue-uk", "Cluedo: Murder at Blackwell Grange"},
        {"nfs", "nfs2se", "Need for Speed II SE"},
        {"nfs", "nfs3", "Need for Speed III: Hot Pursuit"},
        {"newworlds", "newworlds", "Star Trek: New Worlds"},
        {"legoisland", "legoisland", "LEGO Island"},
        {"yahtzee", "yahtzee", "Ultimate Yahtzee"},
        {"phoenixvr", "shmummy", "Sherlock Holmes: The Mystery of the Mummy"},
        {"ishell", "crystalkey", "The Crystal Key"},
        {"scoobydoo", "jinx", "Scooby-Doo! Jinx at the Sphinx"},
        {"simant", "simant", "SimAnt"},
        {"testbed", "testbed", "", false}};
    return kGames;
}

// Each game with details compiled in is one of everyGame's.
void testEveryGameListed(const fs::path &) {
    std::set<std::pair<std::string, std::string>> listed;
    for (const auto &known : everyGame())
        listed.emplace(known.engine, known.game);
    for (const auto &game : metadata::games())
        if (!listed.count(game))
            test::fail(game.first + "/" + game.second + " isn't in everyGame");
}

// The group each title's own key configuration is in, with the reasons in
// docs/gameplay-integration.md ("Stage 4 native controls: groups, rules and
// decisions").
void testNativeControlsGroups(const fs::path &) {
    using Group = NativeControls;
    const struct {
        const char *engine;
        const char *game;
        Group group;
    } titles[] = {
        {"idtech3", "stvef", Group::kSynced},
        {"age", "mm2", Group::kSynced},
        {"unreal", "ds9fallen", Group::kSynced},
        {"clue", "clue", Group::kLauncherOnly},
        {"clue", "clue-uk", Group::kLauncherOnly},
        {"awe", "motoe", Group::kLauncherOnly},
        {"awe", "attwn", Group::kLauncherOnly},
        {"botf", "botf", Group::kLauncherOnly},
        {"netimmerse", "legoalphateam", Group::kLauncherOnly},
        {"stharbinger", "ds9harbinger", Group::kLauncherOnly},
        {"phoenixvr", "shmummy", Group::kLauncherOnly},
        {"scoobydoo", "jinx", Group::kLauncherOnly},
        {"simant", "simant", Group::kLauncherOnly},
        {"stgenerations", "stgenerations", Group::kSynced},
        {"sith", "jk", Group::kSynced},
        {"sith", "mots", Group::kSynced},
        {"nfs", "nfs2se", Group::kLimited},
        {"nfs", "nfs3", Group::kSynced},
        // No key settings, and no Game Controls: the game's controls are fixed.
        {"legoisland", "legoisland", Group::kLauncherOnly},
        {"yahtzee", "yahtzee", Group::kLauncherOnly},
        // Game Options holds the volumes and the screen size, no keys.
        {"newworlds", "newworlds", Group::kLauncherOnly},
        {"ishell", "crystalkey", Group::kLauncherOnly},
        // A diagnostic: nothing to say of the game's own.
        {"testbed", "testbed", Group::kUnreviewed},
    };
    for (const auto &known : everyGame())
        CHECK(std::any_of(std::begin(titles), std::end(titles), [&](const auto &title) {
            return std::string(title.engine) == known.engine && std::string(title.game) == known.game;
        }));
    for (const auto &title : titles) {
        const auto *meta = builtEngine(title.engine);
        if (!meta)
            continue;
        const auto caps = meta->gameplayCapabilities(title.game);
        CHECK(caps.nativeControls == title.group);
        CHECK(caps.nativeControlsNotice.empty() == (title.group != Group::kLimited));
    }
}

// The Agatha Christie games' controls are their own shortcuts: And Then
// There Were None opens its menus with Escape alone, so it has no P, S and L.
void testAdventureActions(const fs::path &) {
    const auto *awe = builtEngine("awe");
    if (!awe)
        return;
    const auto ids = [&](const char *game) {
        std::vector<std::string> out;
        for (const auto &action : awe->inputActions(game))
            out.push_back(action.id);
        return out;
    };
    CHECK(ids("motoe") == std::vector<std::string>({"inventory", "menu", "save", "load", "quick_save", "quick_load"}));
    CHECK(ids("attwn") == std::vector<std::string>({"inventory", "quick_save", "quick_load"}));
    CHECK(awe->gameplayCapabilities("attwn").actionBindings);
}

// Every game offers Continue Game, manual pause and the frame cap, or says
// why not, so the player can tell an unfinished feature from a fault.
void testCapabilityReasons(const fs::path &) {
    for (const auto &known : everyGame()) {
        const auto *meta = builtEngine(known.engine);
        if (!meta)
            continue;
        const auto caps = meta->gameplayCapabilities(known.game);
        CHECK(caps.resume || !caps.resumeRestriction.empty());
        CHECK(caps.manualPause || !caps.pauseRestriction.empty());
        CHECK(caps.maximumSafeFps > 0 || !caps.fpsRestriction.empty());
    }
}

// The documents engines name are relative to the install, and only one
// Reluva shows itself has a reader; a file that isn't there won't open.
void testDocuments(const fs::path &tmp) {
    for (const auto &[engine, game] :
         std::vector<std::pair<const char *, const char *>>{{"age", "mm2"},
                                                            {"awe", "motoe"},
                                                            {"awe", "attwn"},
                                                            {"botf", "botf"},
                                                            {"clue", "clue"},
                                                            {"clue", "clue-uk"},
                                                            {"sith", "jk"},
                                                            {"sith", "mots"},
                                                            {"newworlds", "newworlds"},
                                                            {"idtech3", "stvef"},
                                                            {"legoisland", "legoisland"},
                                                            {"netimmerse", "legoalphateam"},
                                                            {"nfs", "nfs2se"},
                                                            {"nfs", "nfs3"},
                                                            {"phoenixvr", "shmummy"},
                                                            {"simant", "simant"},
                                                            {"ishell", "crystalkey"},
                                                            {"stgenerations", "stgenerations"},
                                                            {"stharbinger", "ds9harbinger"},
                                                            {"unreal", "ds9fallen"},
                                                            {"yahtzee", "yahtzee"}}) {
        const auto *meta = builtEngine(engine);
        if (!meta)
            continue;
        CHECK(!meta->documents(game).empty());
        for (const auto &document : meta->documents(game))
            CHECK(!document.file.empty() && fs::path(document.file).is_relative() && !document.label.empty());
    }
    if (const auto *age = builtEngine("age")) {
        const auto help = age->documents("mm2");
        // Only the help file is shown by the game itself.
        CHECK(help.size() == 4 &&
              std::count_if(help.begin(), help.end(), [](const GameDocument &d) { return !d.reader.empty(); }) == 1);
    }
    if (const auto *nfs = builtEngine("nfs")) {
        CHECK(nfs->documents("nfs3").size() == 2);
        CHECK(nfs->documents("nfs2se").size() == 2);
    }
    std::string url;
    CHECK(maintenance::fileUrl(tmp / "missing.pdf", url));
    fs::create_directories(tmp / "folder.pdf");
    CHECK(maintenance::fileUrl(tmp / "folder.pdf", url));
    CHECK(maintenance::folderUrl(tmp / "missing", url));
    // Escaped past ASCII's letters and marks, as a URL is.
    fs::create_directories(tmp / "a b");
    std::ofstream(tmp / "a b" / fs::path(u8"é#%.pdf")).put('x');
    CHECK(!maintenance::fileUrl(tmp / "a b" / fs::path(u8"é#%.pdf"), url));
    CHECK(url.starts_with("file://") && url.ends_with("/a%20b/%C3%A9%23%25.pdf"));
    CHECK(!maintenance::folderUrl(tmp / "a b", url) && url.ends_with("/a%20b"));
    // A Write document is opened as a page made of it, anything else as it is.
    std::string write(512, '\0');
    for (const auto &[at, byte] : std::map<size_t, int>{{0, 0x31},
                                                        {1, 0xbe},
                                                        {5, 0xab},
                                                        {14, 0x84},
                                                        {18, 3},
                                                        {20, 4},
                                                        {22, 4},
                                                        {24, 4},
                                                        {26, 4},
                                                        {28, 4},
                                                        {96, 4}})
        write[at] = char(byte);
    write.replace(128, 4, "Hi\r\n");
    for (const size_t page : {256, 384}) { // one stretch, of the usual look
        write[page] = char(128);
        write[page + 4] = char(132);
        write[page + 8] = write[page + 9] = char(0xff);
        write[page + 127] = 1;
    }
    const fs::path pages = tmp / "pages";
    const auto opened = [&](const char *name, const std::string &content) {
        std::ofstream(tmp / name, std::ios::binary) << content;
        fs::path file;
        return maintenance::documentToOpen(tmp / name, "Readme", pages, file) ? fs::path() : file;
    };
    CHECK(opened("READ.WRI", write) == pages / "READ.html" && fs::file_size(pages / "READ.html") > 100);
    CHECK(opened("read.txt", write) == tmp / "read.txt" && opened("TEXT.WRI", "text") == tmp / "TEXT.WRI");
    CHECK(opened("CUT.WRI", write.substr(0, 400)).empty() && !fs::exists(pages / "CUT.html"));
}

// Verify Game Files finds nothing of any game in an empty folder.
void testVerifyEmpty(const fs::path &tmp) {
    fs::create_directories(tmp / "empty");
    for (const auto &known : everyGame())
        if (const auto *meta = known.installed ? builtEngine(known.engine) : nullptr)
            CHECK(meta->verifyGameFiles(known.game, tmp / "empty"));
}

// Settings offers "All <engine> Games" only for an engine made for several
// games; one with more than one game's record must say it is.
void testSeveralGames(const fs::path &) {
    const std::set<std::string> several = {"age", "awe",       "idtech3", "ishell", "netimmerse",
                                           "nfs", "phoenixvr", "sith",    "unreal"};
    std::map<std::string, std::set<std::string>> records;
    for (const auto &[engine, game] : metadata::games())
        records[engine].insert(game);
    for (const MetaEngine *engine : allEngines()) {
        const std::string id = engine->id();
        if (engine->runsSeveralGames() != (several.count(id) != 0))
            test::fail(id + ": runsSeveralGames() isn't as expected");
        if (records[id].size() > 1 && !engine->runsSeveralGames())
            test::fail(id + ": has " + std::to_string(records[id].size()) + " games but says it runs one");
    }
}

// The list shows each game by its plain name: the version and language
// have their own columns. Without the game's files there's no version.
void testListTitles(const fs::path &tmp) {
    fs::create_directories(tmp / "empty");
    for (const auto &known : everyGame()) {
        if (const auto *meta = known.installed ? builtEngine(known.engine) : nullptr) {
            const GameTitleInfo title = meta->titleInfo(known.game, tmp / "empty");
            CHECK(title.name == known.name);
            CHECK(title.expansion.empty());
            if (std::string(known.engine) != "idtech3")
                CHECK(title.version.empty());
        }
    }
}

// Each game names the files its icon may be in; the launcher has no list of its own.
void testIconCandidates(const fs::path &) {
    for (const auto &known : everyGame())
        if (const auto *meta = known.installed ? builtEngine(known.engine) : nullptr) {
            const auto candidates = meta->iconCandidates(known.game);
            CHECK(!candidates.empty());
            for (const auto &file : candidates)
                CHECK(!file.empty() && !fs::path(file).is_absolute() && file.find('\\') == std::string::npos);
        }
}

void testLayoutSweep(const fs::path &) {
    for (float scale : {.5f, 1.0f, 1.5f, 2.0f, 3.0f}) {
        int previous = 1;
        for (int width = 64; width <= 4096; width += 16) {
            const int columns = layout::gridColumns(float(width), scale);
            CHECK(columns >= previous && columns <= 32);
            previous = columns;
            const float height = float(width);
            const float stacked = layout::stackedLibraryHeight(height, scale);
            CHECK(stacked > 0 && stacked <= height * .55f);
            const float dialog = layout::dialogExtent(720 * scale, height);
            CHECK(dialog >= 1 && dialog <= height - 16);
        }
    }
}

// System information gathers without a window, and a report written from
// it names no account: the home folder becomes ~, and only as a whole.
void testSystemInformation(const fs::path &tmp) {
    const auto sections = sysinfo::gather(nullptr, tmp / "data");
    CHECK(sections.size() == 4 && sections[0].title == "Reluva");
    const auto text = sysinfo::text(sections);
    CHECK(text.rfind("Reluva\n  Version: " + std::string(desktop::version()) + "\n", 0) == 0);
    CHECK(text.find("  Data Folder: " + (tmp / "data").string() + "\n") != std::string::npos);
    CHECK(text.find("\nControllers\n") != std::string::npos);

    // Developer mode: on in the tests, as the build has it; the launcher's
    // switch turns it off, and the information says which.
    CHECK(developerMode() == kDeveloperKeys);
    setDeveloperMode(false);
    CHECK(!developerMode());
    CHECK(sysinfo::text(sysinfo::gather(nullptr, tmp))
              .find(kDeveloperKeys ? "Developer Mode: off\n" : "Developer Mode: left out") != std::string::npos);
    setDeveloperMode(true);
    CHECK(developerMode() == kDeveloperKeys);
    CHECK(sysinfo::hideHome("/home/al/x and /home/alex/y and /home/al", "/home/al/") == "~/x and /home/alex/y and ~");
    CHECK(sysinfo::hideHome("C:\\Users\\Al\\AppData", "C:\\Users\\Al") == "~\\AppData");
    CHECK(sysinfo::hideHome("/", "/") == "/");
    CHECK(sysinfo::hideHome("c:/users/al/x", "C:\\Users\\Al\\") == "~/x");
    CHECK(sysinfo::hideHome("at C:\\Users\\Al: and (/home/al) or /home/al.", "/home/al") ==
          "at C:\\Users\\<user>: and (~) or ~.");
    CHECK(sysinfo::hideHome("/run/media/al/Games and /run/media/alex and al", "/home/al") ==
          "/run/media/<user>/Games and /run/media/alex and al");

    // A report: the information, then each part, the home folder hidden in
    // all of it; saved beside any earlier one, never over it.
    const std::string home = (tmp / "home").string();
    const auto report = sysinfo::report(
        {{"Reluva", {{"Data Folder", home + "/data"}}}},
        {{"Game settings (stvef)", "  path = " + home + "/games/stvef\n"}, {"Its latest run", ""}}, home);
    CHECK(report == "Reluva diagnostic report\n\nReluva\n  Data Folder: ~/data\n\nGame settings (stvef)\n"
                    "  path = ~/games/stvef\n\nIts latest run\n  (none)\n");
    fs::path first;
    fs::path second;
    CHECK(!sysinfo::saveReport(tmp / "reports", report, 0, &first));
    CHECK(!sysinfo::saveReport(tmp / "reports", "other", 0, &second));
    CHECK(first != second && first.parent_path() == tmp / "reports" && first.extension() == ".txt");
    CHECK(first.filename().string().rfind("reluva-report-", 0) == 0);
    std::ifstream saved(first, std::ios::binary);
    CHECK(std::string((std::istreambuf_iterator<char>(saved)), {}) == report);
}

// Resetting a game's settings removes its settings, never what isn't one.
void testResetSettings(const fs::path &) {
    Config config;
    const std::vector<std::pair<std::string, std::string>> kept = {
        {"engine", "test"},        {"gameid", "game"},          {"path", "/games/game"},
        {"description", "A game"}, {"play_seconds", "60"},      {"date_added", "100"},
        {"favourite", "1"},        {"collections", "Shooters"}, {"desktop_shortcut", "/d/Reluva - A game.lnk"}};
    for (const auto &[key, value] : kept)
        config.set("game", key, value);
    config.set("game", "fps_limit", "60");
    config.set("game", "game_window_w", "800");
    config.set("game", "bind_fire", "SPACE");
    CHECK(maintenance::resetGameSettings(config, "game") ==
          std::vector<std::string>({"bind_fire", "fps_limit", "game_window_w"}));
    CHECK(config.values("game").size() == kept.size());
    for (const auto &[key, value] : kept)
        CHECK(config.get("game", key) == value);
    CHECK(maintenance::resetGameSettings(config, "game").empty());
}

// A removed game's play statistics come back when it's added again, under
// any target name, added to whatever the new one has.
void testPlayHistory(const fs::path &) {
    Config config;
    const auto add = [&](const std::string &target, const std::string &engine) {
        config.set(target, "engine", engine);
        config.set(target, "gameid", "game");
    };
    add("first", "test");
    config.set("first", "last_played", "1000");
    config.set("first", "play_seconds", "600");
    config.set("first", "launch_count", "3");
    maintenance::keepPlayHistory(config, "first");
    config.removeSection("first");
    CHECK(config.targets().empty());

    add("second", "test");
    config.set("second", "last_played", "2000");
    config.set("second", "play_seconds", "60");
    maintenance::keepPlayHistory(config, "second");
    config.removeSection("second");

    // Another engine's game of the same id keeps its own.
    add("other", "elsewhere");
    maintenance::restorePlayHistory(config, "other");
    CHECK(!config.has("other", "play_seconds"));

    add("again", "test");
    config.set("again", "play_seconds", "bad");
    maintenance::restorePlayHistory(config, "again");
    CHECK(config.get("again", "last_played") == "2000");
    CHECK(config.get("again", "play_seconds") == "660");
    CHECK(config.get("again", "launch_count") == "3");
    CHECK(!config.hasSection(Config::engineSection("play-history")));
}

// A shortcut starts Reluva with the game's target, is named for the game,
// and never replaces a file.
void testShortcut(const fs::path &tmp) {
    const auto folder = tmp / "shortcuts";
    fs::create_directories(folder);
    const auto program = tmp / "bin" / "reluva";
    fs::create_directories(program.parent_path());
    std::ofstream(program) << "";
    fs::path written;
    const auto icon = fs::absolute(tmp / "icon.png");
    CHECK(!desktop::writeShortcut(folder, program, "stvef", "Elite Force: \"Holo\" 1/2", icon, &written));
#ifdef __APPLE__
    CHECK(written.parent_path() == folder && fs::is_directory(written));
#else
    CHECK(written.parent_path() == folder && fs::is_regular_file(written));
#endif
    const auto stem = written.stem().string();
    CHECK(stem == "Reluva - Elite Force_ _Holo_ 1_2");
#if !defined(_WIN32) && !defined(__APPLE__)
    std::ifstream in(written);
    const std::string text((std::istreambuf_iterator<char>(in)), {});
    CHECK(text.find(program.string()) != std::string::npos && text.find("stvef") != std::string::npos);
    CHECK(text.find("\nIcon=" + icon.string() + "\n") != std::string::npos);
#endif
    CHECK(desktop::writeShortcut(folder, program, "stvef", "Elite Force: \"Holo\" 1/2"));
    CHECK(desktop::writeShortcut(folder, program, "../escape", "Other"));

    // A long name is cut on a whole character: "é" is two bytes, and the
    // 100-byte limit falls in the middle of the 50th.
    std::string accents;
    for (int i = 0; i < 60; ++i)
        accents += "\xc3\xa9";
    fs::path cut;
    CHECK(!desktop::writeShortcut(folder, program, "cut", " " + accents, {}, &cut));
#ifndef __APPLE__
    const auto cutName = cut.stem().u8string();
    CHECK(cutName.size() == std::string("Reluva - ").size() + 99 && static_cast<unsigned char>(cutName.back()) == 0xa9);
#endif
    CHECK(desktop::writeShortcut(folder, tmp / "missing", "stvef", "Missing program"));

    // Removing deletes the file it made; one gone already is no error. A
    // recorded path can be edited, so anything that isn't a Reluva shortcut
    // in a shortcut folder is left alone: a folder, a file of the player's,
    // a file named like a shortcut but not one, a shortcut elsewhere.
    const std::vector<fs::path> folders{folder};
    const auto elsewhere = tmp / "elsewhere";
    fs::create_directories(elsewhere);
    fs::copy(written, elsewhere / written.filename(), fs::copy_options::recursive); // macOS's is a folder
    CHECK(desktop::removeShortcut(elsewhere / written.filename(), folders) &&
          fs::exists(elsewhere / written.filename()));
    CHECK(!desktop::removeShortcut(written, folders) && !fs::exists(written));
    CHECK(!desktop::removeShortcut(written, folders));
    fs::create_directories(folder / "Reluva - kept.desktop");
    CHECK(desktop::removeShortcut(folder / "Reluva - kept.desktop", folders) &&
          fs::is_directory(folder / "Reluva - kept.desktop"));
    std::ofstream(folder / "thesis.odt") << "work";
    CHECK(desktop::removeShortcut(folder / "thesis.odt", folders) && fs::exists(folder / "thesis.odt"));
    std::ofstream(folder / "Reluva - notes.desktop") << "not an entry";
    CHECK(desktop::removeShortcut(folder / "Reluva - notes.desktop", folders) &&
          fs::exists(folder / "Reluva - notes.desktop"));

    // Windows's shortcut icon: the PNG inside a one-image .ico, with 0 for 256.
    const auto png = [&](uint32_t size) {
        std::string bytes("\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR", 16);
        for (int i = 0; i < 2; ++i)
            for (int shift = 24; shift >= 0; shift -= 8)
                bytes += static_cast<char>(size >> shift & 0xff);
        bytes += "rest";
        std::ofstream(tmp / "icon.png", std::ios::binary) << bytes;
        return bytes;
    };
    const auto pngBytes = png(256);
    CHECK(!desktop::writeIconFile(tmp / "icon.png", tmp / "icon.ico"));
    std::ifstream icoFile(tmp / "icon.ico", std::ios::binary);
    const std::string ico((std::istreambuf_iterator<char>(icoFile)), {});
    CHECK(ico.size() == 22 + pngBytes.size() && ico.compare(22, std::string::npos, pngBytes) == 0);
    CHECK(ico.compare(0, 8, std::string("\0\0\1\0\1\0\0\0", 8)) == 0);
    CHECK(static_cast<unsigned char>(ico[14]) == pngBytes.size() && ico[18] == 22);
    png(257);
    CHECK(desktop::writeIconFile(tmp / "icon.png", tmp / "icon.ico"));
    std::ofstream(tmp / "icon.png") << "not a picture";
    CHECK(desktop::writeIconFile(tmp / "icon.png", tmp / "icon.ico"));

#ifndef _WIN32
    // macOS's shortcut is an app bundle whose script starts the target, and
    // the name is escaped in its Info.plist.
    fs::path bundle;
    CHECK(!desktop::writeAppBundle(folder, program, "ds9_fallen", "Fallen & <Co>", &bundle));
    CHECK(bundle == folder / "Reluva - Fallen & _Co_.app");
    const auto read = [](const fs::path &path) {
        std::ifstream file(path);
        return std::string((std::istreambuf_iterator<char>(file)), {});
    };
    const auto plist = read(bundle / "Contents" / "Info.plist");
    CHECK(plist.find("<string>Reluva - Fallen &amp; _Co_</string>") != std::string::npos);
    CHECK(plist.find("reluva.shortcut.ds9-fallen</string>") != std::string::npos);
    const auto launch = bundle / "Contents" / "MacOS" / "launch";
    CHECK(read(launch) == "#!/bin/sh\nexec '" + program.string() + "' 'ds9_fallen'\n");
    CHECK((fs::status(launch).permissions() & fs::perms::owner_exec) != fs::perms::none);
    CHECK(desktop::writeAppBundle(folder, program, "ds9_fallen", "Fallen & <Co>"));

    // Finder's .DS_Store doesn't stop the removal; anything else Reluva
    // didn't write does.
    std::ofstream(bundle / "Contents" / ".DS_Store") << "";
    CHECK(!desktop::removeShortcut(bundle, {folder}) && !fs::exists(bundle));
    CHECK(!desktop::writeAppBundle(folder, program, "ds9_fallen", "Fallen & <Co>", &bundle));
    std::ofstream(bundle / "Contents" / "notes.txt") << "";
    CHECK(desktop::removeShortcut(bundle, {folder}) && fs::exists(bundle / "Contents" / "notes.txt"));
#endif

#if !defined(_WIN32) && !defined(__APPLE__)
    // Linux's menu: XDG_DATA_HOME's applications, when it's an absolute path.
    const char *saved = std::getenv("XDG_DATA_HOME");
    const std::string previous = saved ? saved : "";
    setenv("XDG_DATA_HOME", (tmp / "data").c_str(), 1);
    CHECK(desktop::menuFolder() == tmp / "data" / "applications");
    setenv("XDG_DATA_HOME", "relative", 1);
    CHECK(desktop::menuFolder() != fs::path("relative") / "applications");
    if (saved)
        setenv("XDG_DATA_HOME", previous.c_str(), 1);
    else
        unsetenv("XDG_DATA_HOME");
#endif
}

void testPortablePaths(const fs::path &tmp) {
    const auto root = tmp / "portable";
    const auto inside = root / "games" / "game";
    const auto outside = tmp / "external";
    fs::create_directories(inside);
    fs::create_directories(outside);
    Config config;
    desktop::setInstallPath(config, "game", inside, root);
    CHECK(config.get("game", "portable_path") == "games/game");
    CHECK(fs::path(config.get("game", "path")) == fs::absolute(inside));
    desktop::setInstallPath(config, "game", outside, root);
    CHECK(!config.has("game", "portable_path"));
    desktop::setInstallPath(config, "game", inside, root);
    CHECK(config.has("game", "portable_path"));
    desktop::setInstallPath(config, "game", inside, {});
    CHECK(!config.has("game", "portable_path"));
    desktop::setInstallPath(config, "game", root, root);
    CHECK(!config.has("game", "portable_path"));
    desktop::setInstallPath(config, "game", {}, root);
    CHECK(!config.has("game", "portable_path"));
    std::error_code ec;
    fs::create_directory_symlink(outside, root / "alias", ec);
    if (!ec) {
        desktop::setInstallPath(config, "game", root / "alias", root);
        CHECK(!config.has("game", "portable_path"));
    }
}

void testFramePacer(const fs::path &) {
    FramePacer pacer;
    CHECK(pacer.wait(0, 60) == 0);
    pacer.submitted(0);
    CHECK(pacer.wait(0, 60) == 16666667);
    CHECK(pacer.wait(10000000, 60) == 6666667);
    CHECK(pacer.wait(20000000, 60) == 0);
    pacer.submitted(20000000);
    CHECK(pacer.wait(20000000, 60) == 16666667);
    CHECK(pacer.wait(20000000, 50) == 20000000);
    CHECK(pacer.wait(20000000, 75) == 13333334);
    CHECK(pacer.wait(20000000, 85) == 11764706);
    CHECK(pacer.wait(20000000, 100) == 10000000);
    CHECK(pacer.wait(20000000, 144) == 6944445);
    CHECK(pacer.wait(20000000, 360) == 2777778);
    // Overslept flip: the next interval starts at the real submission.
    pacer.submitted(40000000);
    CHECK(pacer.wait(41000000, 60) == 15666667);
    pacer.submitted(20000000);
    CHECK(pacer.wait(20000000, 0) == 0);
    CHECK(pacer.wait(20000000, 361) == 0);
    CHECK(pacer.wait(100, 60) == 0);
    pacer.reset();
    CHECK(pacer.wait(20000000, 60) == 0);
    CHECK(supportedFps(0, 30, 60) == 0);
    CHECK(supportedFps(15, 30, 60) == 0);
    CHECK(supportedFps(30, 30, 60) == 30);
    CHECK(supportedFps(120, 30, 60) == 60);
    CHECK(supportedFps(60, 30, 0) == 0);
    CHECK(supportedFps(361, 15, 360) == 0);
    for (int requested = -1; requested <= 361; ++requested) {
        CHECK(supportedFps(requested, 0, 0) == 0);
        CHECK(supportedFps(requested, 60, 30) == 0);
        CHECK(supportedFps(requested, 15, 361) == 0);
        CHECK(supportedFps(requested, 30, 60) == (requested < 30 || requested > 360 ? 0 : std::min(requested, 60)));
        CHECK(supportedFps(requested, 60, 120) == (requested < 60 || requested > 360 ? 0 : std::min(requested, 120)));
    }
}

void testPacingSweep(const fs::path &) {
    for (int fps = 15; fps <= 360; ++fps) {
        FramePacer pacer;
        uint64_t now = 1000000000ULL;
        const uint64_t interval = (1000000000ULL + uint64_t(fps) - 1) / uint64_t(fps);
        pacer.submitted(now);
        for (unsigned frame = 0; frame < 120; ++frame) {
            const uint64_t work = frame % 3 == 0 ? interval * 2 : interval / 2;
            const auto delay = pacer.wait(now + work, fps);
            CHECK(delay == (work < interval ? interval - work : 0));
            now += work + delay;
            pacer.submitted(now);
            CHECK(pacer.wait(now, fps) == interval);
        }
        pacer.reset();
        CHECK(pacer.wait(now, fps) == 0);
    }
}

void testPauseGate(const fs::path &) {
    using namespace std::chrono_literals;
    x86::PauseGate gate;
    CHECK(!gate.suspend(1ms)); // no worker; request must be withdrawn
    CHECK(!gate.requested());
    std::atomic<bool> stop{false};
    std::atomic<unsigned> freezes{0};
    std::atomic<unsigned> thaws{0};
    std::thread worker([&] {
        while (!stop) {
            gate.checkpoint([&] { ++freezes; }, [&] { ++thaws; });
            std::this_thread::yield();
        }
    });
    // Collect observations before assertions so a failed assertion cannot
    // destroy a joinable thread or leave a worker parked.
    bool allParked = true;
    bool balanced = true;
    for (unsigned i = 1; i <= 20; ++i) {
        const bool parked = gate.suspend(2s);
        allParked &= parked;
        balanced &= freezes == i && thaws == i - 1;
        if (!parked)
            break;
        gate.resume();
    }
    const bool finalParked = gate.suspend(2s);
    const bool duplicateParked = gate.suspend(2s);
    const auto frozen = freezes.load();
    stop = true;
    gate.close(); // shutdown while acknowledged, not after resume
    worker.join();
    CHECK(allParked);
    CHECK(balanced);
    CHECK(finalParked && duplicateParked);
    CHECK(frozen == 21);
    CHECK(freezes == thaws);
    CHECK(!gate.suspend(1ms));
}

void testPauseClock(const fs::path &) {
    PauseClock clock;
    CHECK(clock.time(0) == 0);
    clock.suspend(0);
    CHECK(clock.time(100) == 0 && clock.paused(100) == 100);
    clock.suspend(50);
    clock.resume(200);
    CHECK(clock.time(250) == 50 && clock.paused(250) == 200);
    clock.resume(300);
    CHECK(clock.time(300) == 100);
    clock.suspend(400);
    CHECK(clock.time(900) == 200 && clock.paused(900) == 700);
    clock.resume(900);
    CHECK(clock.time(1000) == 300 && clock.paused(1000) == 700);
}

void testResumeCache(const fs::path &tmp) {
    CHECK(maintenance::saveDateLabel(0) == "Unknown date");
    CHECK(maintenance::saveDateLabel(-1) == "Unknown date");
    CHECK(maintenance::saveDateLabel(1700000000).starts_with("2023-11-"));
    GameTarget a;
    a.target = "game";
    a.gameId = "id";
    a.engineId = "engine";
    a.path = tmp / "install";
    a.savePath = tmp / "saves";
    auto b = a;
    b.description = "New description";
    b.resumeSave = "slot1";
    CHECK(maintenance::sameSaveContext(a, b));
    b.settings["expansion"] = "0";
    CHECK(!maintenance::sameSaveContext(a, b));
    b = a;
    b.savePath = tmp / "other";
    CHECK(!maintenance::sameSaveContext(a, b));
    b = a;
    b.target = "other";
    CHECK(!maintenance::sameSaveContext(a, b));
    b = a;
    b.engineId = "other";
    CHECK(!maintenance::sameSaveContext(a, b));
    b = a;
    b.gameId = "other";
    CHECK(!maintenance::sameSaveContext(a, b));
    b = a;
    b.path = tmp / "other";
    CHECK(!maintenance::sameSaveContext(a, b));
    const auto saves = maintenance::normalizeSaves({{"older", "Older", 1},
                                                    {"b", "B", 2},
                                                    {"a", "A", 2},
                                                    {"", "Empty", 5},
                                                    {"duplicate", "First", 9},
                                                    {"duplicate", "Second", 10},
                                                    {"../slot", "Traversal", 11},
                                                    {"..", "Parent", 12},
                                                    {"a\\nb", "Control", 13}});
    CHECK(saves.size() == 3);
    if (saves.size() == 3)
        CHECK(saves[0].id == "a" && saves[1].id == "b" && saves[2].id == "older");
}

void testCopy(const fs::path &tmp) {
    const auto slot = tmp / "slot.sav";
    const std::vector<uint8_t> original{1, 2, 3};
    const std::vector<uint8_t> replacement{4, 5};
    CHECK(!replaceSaveFile({}, original));
    CHECK(replaceSaveFile(slot, original));
    fs::create_directory(tmp / "slot.sav.part-0");
    std::ofstream(tmp / "slot.sav.part-0" / "data") << "recovery";
    CHECK(replaceSaveFile(slot, replacement, original));
    CHECK(fs::file_size(slot) == 5);
    {
        std::ifstream in(slot, std::ios::binary);
        const std::vector<uint8_t> actual{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        const std::vector<uint8_t> expected{4, 5, 1, 2, 3};
        CHECK(actual == expected);
    }
    CHECK(fs::file_size(tmp / "slot.sav.part-0" / "data") == 8);
    CHECK(!fs::exists(tmp / "slot.sav.part-1"));
    fs::create_directory(tmp / "blocked.sav");
    CHECK(!replaceSaveFile(tmp / "blocked.sav", original));
    CHECK(fs::is_directory(tmp / "blocked.sav"));
    CHECK(!fs::exists(tmp / "blocked.sav.part-0"));
    const auto exhausted = tmp / "exhausted.sav";
    CHECK(replaceSaveFile(exhausted, original));
    for (unsigned i = 0; i < 100; ++i)
        fs::create_directory(tmp / ("exhausted.sav.part-" + std::to_string(i)));
    CHECK(!replaceSaveFile(exhausted, replacement));
    {
        std::ifstream in(exhausted, std::ios::binary);
        const std::vector<uint8_t> actual{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        CHECK(actual == original);
    }
    for (unsigned i = 0; i < 100; ++i)
        CHECK(fs::is_directory(tmp / ("exhausted.sav.part-" + std::to_string(i))));
    const auto empty = tmp / "empty.sav";
    CHECK(replaceSaveFile(empty, original));
    CHECK(replaceSaveFile(empty, {}));
    CHECK(fs::file_size(empty) == 0);
    const auto source = tmp / "source";
    const auto destination = tmp / "destination";
    fs::create_directories(source / "nested");
    std::ofstream(source / "nested" / "data", std::ios::binary) << "original";
    std::ofstream(source / "empty");
    std::atomic<bool> cancel{false};
    CHECK(!maintenance::copyVerifiedInstall(source, destination, cancel));
    CHECK(fs::file_size(destination / "nested" / "data") == 8);
    CHECK(fs::file_size(destination / "empty") == 0);
    CHECK(fs::is_directory(destination / "nested"));
    CHECK(maintenance::copyVerifiedInstall(source / "empty", tmp / "file-copy", cancel));
    CHECK(!fs::exists(tmp / "file-copy"));
    CHECK(maintenance::copyVerifiedInstall(tmp / "missing", tmp / "missing-copy", cancel));
    CHECK(!fs::exists(tmp / "missing-copy"));
    CHECK(maintenance::copyVerifiedInstall(source, {}, cancel));
    CHECK(maintenance::copyVerifiedInstall(source, destination, cancel));
    CHECK(fs::exists(destination / "nested" / "data"));
    CHECK(maintenance::copyVerifiedInstall(source, source / "child", cancel));
    CHECK(!fs::exists(source / "child"));
    cancel = true;
    CHECK(maintenance::copyVerifiedInstall(source, tmp / "cancelled", cancel));
    CHECK(!fs::exists(tmp / "cancelled"));
    CHECK(fs::exists(source / "nested" / "data"));
    cancel = false;
    std::error_code ec;
    fs::create_symlink(source / "empty", source / "link", ec);
    if (!ec) {
        CHECK(maintenance::copyVerifiedInstall(source, tmp / "linked-copy", cancel));
        CHECK(!fs::exists(tmp / "linked-copy"));
        CHECK(fs::is_symlink(source / "link"));
    }
    CHECK(!maintenance::safeTarget("RELUVA"));
    CHECK(!maintenance::safeTarget("Reluva"));
}

void testProfileCopy(const fs::path &tmp) {
    const auto source = tmp / "profile";
    const auto destination = tmp / "copy";
    fs::create_directories(source / "games");
    std::ofstream(source / "reluva.ini") << "[reluva]\n";
    std::ofstream(source / "reluva.log") << "active";
    std::ofstream(source / "reluva-viewer.log") << "active";
    std::ofstream(source / "games" / "reluva.log") << "game data";
    const std::atomic<bool> cancel{false};
    CHECK(!maintenance::copyVerifiedInstall(source, destination, cancel, true));
    CHECK(fs::exists(destination / "reluva.ini"));
    CHECK(!fs::exists(destination / "reluva.log"));
    CHECK(!fs::exists(destination / "reluva-viewer.log"));
    CHECK(fs::exists(destination / "games" / "reluva.log"));
    CHECK(fs::exists(source / "reluva.log"));
    CHECK(maintenance::copyVerifiedInstall({}, tmp / "invalid", cancel));
    CHECK(!fs::exists(tmp / "invalid"));
    const auto full = tmp / "full-copy";
    CHECK(!maintenance::copyVerifiedInstall(source, full, cancel));
    CHECK(fs::file_size(full / "reluva.log") == 6);
    CHECK(fs::file_size(full / "games" / "reluva.log") == 9);
    CHECK(maintenance::copyVerifiedInstall(source, full, cancel, true));
    CHECK(fs::file_size(full / "reluva.log") == 6);
    CHECK(maintenance::copyVerifiedInstall(source, source, cancel));
    CHECK(maintenance::copyVerifiedInstall(source, tmp, cancel));
    CHECK(fs::exists(source / "reluva.ini"));
}

void testVersions() {
    // The settings give a reason exactly when a feature is left out.
    CHECK(desktop::updateCheckAvailable() == (*desktop::updateCheckMissing() == '\0'));
    CHECK(discord::available() == (*discord::missing() == '\0'));
    bool available = false;
    CHECK(desktop::compareReleaseVersion("1.9.0", "v1.10.0", available) == "Reluva v1.10.0 is available.");
    CHECK(available);
    desktop::compareReleaseVersion("1.2", "1.2.0", available);
    CHECK(!available);
    CHECK(desktop::compareReleaseVersion("2.0.0", "1.9.9", available) ==
          "Installed build is newer than the stable release.");
    CHECK(!available);
    for (const auto *tag :
         {"", "v", "1", "1..2", "1.2.", "1.2.3.4", "1.2.3-rc1", "999999999999.2.3", "1.+2", "1.2 ", " 1.2", "1.2.-1"}) {
        available = true;
        CHECK(desktop::compareReleaseVersion("1.0.0", tag, available) ==
              "Release version could not be compared; see the releases page.");
        CHECK(!available);
    }
}

void testReleaseResponses() {
    bool available = true;
    CHECK(desktop::compareReleaseResponse("1.0", std::string(1024 * 1024 + 1, ' '), available) ==
          "Invalid release response; see the releases page.");
    CHECK(!available);
    CHECK(desktop::compareReleaseResponse("1.0", R"({"assets":[{"tag_name":"9.9"}],"tag_name":"v1.1.0"})", available) ==
          "Reluva v1.1.0 is available.");
    CHECK(available);
    for (const auto *body :
         {R"({"assets":[{"tag_name":"9.9"}]})", R"({"tag_name":"1.2","tag_name":"1.3"})", R"({"tag_name":3})",
          R"({"tag_name":"1.2",})", R"({"tag_name":"1.2"} trailing)", R"({"tag_name":"1.2","bad":[true,]})",
          R"({"tag_name":null})", R"({"tag_name":[]})", R"({"tag_name":{}})", R"({"tag_name":"1.2","bad":- 1})",
          R"({"tag_name":"1.2","bad":01})"}) {
        available = true;
        CHECK(desktop::compareReleaseResponse("1.0", body, available) ==
              "Invalid release response; see the releases page.");
        CHECK(!available);
    }
}

void testUpdateSchedule(const fs::path &tmp) {
    Config config;
    CHECK(!config.load(tmp / "updates.ini"));
    const int64_t now = 1700000000;
    CHECK(desktop::updateCheckDue(config, now));
    desktop::recordUpdateCheck(config, now, "OK", true);
    CHECK(!desktop::updateCheckDue(config, now + 86399));
    CHECK(desktop::updateCheckDue(config, now + 86400));
    std::atomic<bool> cancelled{true};
    bool success = true;
    bool available = true;
    CHECK(desktop::checkUpdates(available, success, &cancelled) == "Update check cancelled.");
    CHECK(!available && !success);
    desktop::recordUpdateCheck(config, now, "failure\nretry\t\x7f end", false);
    CHECK(!desktop::updateCheckDue(config, now + 3599));
    CHECK(desktop::updateCheckDue(config, now + 3600));
    CHECK(desktop::updateCheckDue(config, now - 1));
    CHECK(!config.save());
    Config reopened;
    CHECK(!reopened.load(tmp / "updates.ini"));
    CHECK(!desktop::updateCheckDue(reopened, now));
    CHECK(reopened.get(Config::kGlobalSection, "update_check_result") == "failure retry   end");
    reopened.set(Config::kGlobalSection, "update_checked_build", "different");
    CHECK(desktop::updateCheckDue(reopened, now));
    reopened.set(Config::kGlobalSection, "update_checked_build", desktop::version());
    reopened.set(Config::kGlobalSection, "update_checked_at", "invalid");
    CHECK(desktop::updateCheckDue(reopened, now));
    for (const auto *timestamp : {"0", "-1", "1700000001", "1700000000x", "9223372036854775808", ""}) {
        reopened.set(Config::kGlobalSection, "update_checked_at", timestamp);
        CHECK(desktop::updateCheckDue(reopened, now));
    }
    desktop::recordUpdateCheck(reopened, now, std::string(511, 'a') + "\xc3\xa9", true);
    CHECK(reopened.get(Config::kGlobalSection, "update_check_result") == std::string(511, 'a'));
    desktop::recordUpdateCheck(reopened, now, std::string(510, 'a') + "\xc3\xa9" + "x", true);
    CHECK(reopened.get(Config::kGlobalSection, "update_check_result").size() == 512);
    desktop::recordUpdateCheck(reopened, now, std::string(600, 'a'), true);
    CHECK(reopened.get(Config::kGlobalSection, "update_check_result").size() == 512);
}

class MockDiscord final : public discord::SessionTransport {
public:
    enum class Mode {
        kNormal,
        kReject,
        kDisconnect,
        kInvalidReady,
        kNoClear,
        kWriteFailure,
        kActiveDisconnect,
        kClearReject,
        kClearWriteFailure,
        kStopBeforeAck
    };
    MockDiscord(std::atomic<bool> &stop, std::atomic<discord::Status> &state, Mode mode)
        : _stop(stop), _state(state), _mode(mode) {}

    bool sendFrame(uint32_t opcode, const std::string &payload) override {
        if (opcode == 0) {
            ++handshakes;
            CHECK(payload.find("\"client_id\":\"123\"") != std::string::npos);
            _incoming.emplace_back(3, "ping");
            _incoming.emplace_back(4, "pong");
            _incoming.emplace_back(1, R"({"cmd":"DISPATCH","evt":"OTHER"})");
            _incoming.emplace_back(1, _mode == Mode::kInvalidReady ? "{}" : R"({"cmd":"DISPATCH","evt":"READY"})");
            if (_mode == Mode::kInvalidReady)
                _closed = true;
            return true;
        }
        if (opcode == 4) {
            CHECK(payload == "ping");
            ++pongs;
            return true;
        }
        CHECK(opcode == 1);
        const auto start = payload.find("\"nonce\":\"");
        if (start == std::string::npos)
            return false;
        const auto end = payload.find('"', start + 9);
        if (end == std::string::npos)
            return false;
        const auto nonce = payload.substr(start + 9, end - start - 9);
        const auto ack = "{\"cmd\":\"SET_ACTIVITY\",\"nonce\":\"" + nonce + "\"";
        if (payload.find("\"activity\":null") != std::string::npos) {
            ++clears;
            if (_mode == Mode::kClearWriteFailure)
                return false;
            if (_mode == Mode::kNoClear)
                _closed = true;
            else
                _incoming.emplace_back(1,
                                       ack + (_mode == Mode::kClearReject ? ",\"evt\":\"ERROR\"}" : ",\"evt\":null}"));
            return true;
        }
        ++activities;
        CHECK(payload.find("\"pid\":42") != std::string::npos);
        CHECK(payload.find("Fixture game") != std::string::npos);
        CHECK(payload.find("\"start\":123") != std::string::npos);
        if (_mode == Mode::kWriteFailure)
            return false;
        if (_mode == Mode::kDisconnect) {
            _closed = true;
            return true;
        }
        if (_mode == Mode::kStopBeforeAck)
            _stop = true;
        _incoming.emplace_back(1, R"({"cmd":"SET_ACTIVITY","nonce":"unrelated"})");
        _incoming.emplace_back(1, ack + (_mode == Mode::kReject ? ",\"evt\":\"ERROR\"}" : ",\"evt\":null}"));
        return true;
    }

    Readiness readable() override {
        if (!_incoming.empty())
            return Readiness::kReady;
        if (_closed)
            return Readiness::kClosed;
        if (_state == discord::Status::kActive) {
            if (_mode == Mode::kActiveDisconnect)
                return Readiness::kClosed;
            _stop = true;
        }
        return Readiness::kIdle;
    }

    bool receiveFrame(uint32_t &opcode, std::string &payload, std::chrono::milliseconds) override {
        if (_incoming.empty())
            return false;
        opcode = _incoming.front().first;
        payload = _incoming.front().second;
        _incoming.pop_front();
        return true;
    }

    int handshakes = 0;
    int pongs = 0;
    int activities = 0;
    int clears = 0;

private:
    std::atomic<bool> &_stop;
    std::atomic<discord::Status> &_state;
    Mode _mode;
    bool _closed = false;
    std::deque<std::pair<uint32_t, std::string>> _incoming;
};

void testDiscordSession() {
    using Mode = MockDiscord::Mode;
    using Status = discord::Status;
    for (const auto &[mode, expected] :
         {std::pair{Mode::kActiveDisconnect, Status::kUnavailable},
          std::pair{Mode::kClearReject, Status::kClearUnconfirmed},
          std::pair{Mode::kClearWriteFailure, Status::kClearUnconfirmed},
          std::pair{Mode::kStopBeforeAck, Status::kEnded}, std::pair{Mode::kNormal, Status::kEnded},
          std::pair{Mode::kReject, Status::kRejected}, std::pair{Mode::kDisconnect, Status::kUnavailable},
          std::pair{Mode::kInvalidReady, Status::kUnavailable}, std::pair{Mode::kNoClear, Status::kClearUnconfirmed},
          std::pair{Mode::kWriteFailure, Status::kUnavailable}}) {
        std::atomic<bool> stop{false};
        std::atomic<Status> state{Status::kIdle};
        MockDiscord mock(stop, state, mode);
        CHECK(discord::exchange(mock, "123", 42, "Fixture game", 123, stop, state) == expected);
        CHECK(mock.handshakes == 1 && mock.pongs == 1);
        CHECK(mock.activities == (mode == Mode::kInvalidReady ? 0 : 1));
        const bool clears = mode == Mode::kNormal || mode == Mode::kNoClear || mode == Mode::kClearReject ||
                            mode == Mode::kClearWriteFailure || mode == Mode::kStopBeforeAck;
        CHECK(mock.clears == (clears ? 1 : 0));
    }
    std::atomic<bool> stop{true};
    std::atomic<Status> state{Status::kIdle};
    MockDiscord mock(stop, state, Mode::kNormal);
    CHECK(discord::exchange(mock, "123", 42, "Fixture game", 123, stop, state) == Status::kUnavailable);
    CHECK(mock.handshakes == 0);
}

void testPresence() {
    const auto frame = discord::encodeFrame(1, "abc");
    CHECK(frame.size() == 11);
    CHECK(frame.substr(0, 8) == std::string("\1\0\0\0\3\0\0\0", 8));
    CHECK(frame.substr(8) == "abc");
    uint32_t opcode = 0;
    uint32_t length = 0;
    CHECK(discord::decodeHeader(frame.substr(0, 8), opcode, length));
    CHECK(opcode == 1 && length == 3);
    CHECK(!discord::decodeHeader(frame, opcode, length));
    CHECK(!discord::decodeHeader(std::string("\5\0\0\0\0\0\0\0", 8), opcode, length));
    CHECK(!discord::decodeHeader(std::string("\1\0\0\0\1\0\1\0", 8), opcode, length));
    CHECK(opcode == 1 && length == 3);
    CHECK(discord::encodeFrame(5, "").empty());
    for (uint32_t op = 0; op <= 4; ++op) {
        for (size_t size : {size_t(0), size_t(1), size_t(255), size_t(256), size_t(65536)}) {
            const auto encoded = discord::encodeFrame(op, std::string(size, 'x'));
            CHECK(encoded.size() == size + 8);
            CHECK(discord::decodeHeader(encoded.substr(0, 8), opcode, length));
            CHECK(opcode == op && length == size);
        }
    }
    CHECK(discord::eventField(R"({"cmd":"DISPATCH","data":{"evt":"ERROR"},"evt":"READY"})") == "READY");
    CHECK(discord::eventField(R"({"evt":"ERROR","data":{}})") == "ERROR");
    CHECK(discord::eventField(R"({"data":{"evt":"READY"}})").empty());
    CHECK(discord::eventField(R"({"evt":null})").empty());
    CHECK(discord::readyReply(R"({"cmd":"DISPATCH","evt":"READY","data":{}})"));
    CHECK(!discord::readyReply(R"({"cmd":"OTHER","evt":"READY"})"));
    CHECK(!discord::readyReply(R"({"cmd":"DISPATCH","evt":"READY","evt":"ERROR"})"));
    CHECK(!discord::readyReply(R"({"cmd":"DISPATCH","evt":"READY","data":[1,]})"));
    CHECK(!discord::readyReply(R"({"cmd":"DISPATCH","evt":"READY"} trailing)"));
    CHECK(!discord::readyReply(R"({"cmd":"DISPATCH","evt":"READY","data":- 1})"));
    CHECK(!discord::readyReply(R"({"cmd":"DISPATCH","evt":"READY","data":01})"));
    CHECK(discord::readyReply(R"({"cmd":"DISPATCH","evt":"READY","data":-1.2e+3})"));
    CHECK(discord::activityReply(R"({"cmd":"SET_ACTIVITY","nonce":"7","nonce":"8"})", "7") ==
          discord::Reply::kUnrelated);
    CHECK(discord::activityReply(R"({"cmd":"SET_ACTIVITY","nonce":"7",})", "7") == discord::Reply::kUnrelated);
    CHECK(discord::activityReply(R"({"cmd":"SET_ACTIVITY","nonce":"7","evt":null})", "7") == discord::Reply::kAccepted);
    CHECK(discord::activityReply(R"({"cmd":"SET_ACTIVITY","nonce":"8"})", "7") == discord::Reply::kUnrelated);
    CHECK(discord::activityReply(R"({"cmd":"SET_ACTIVITY","nonce":"7","evt":"READY"})", "7") ==
          discord::Reply::kUnrelated);
    CHECK(discord::activityReply(R"({"cmd":"SET_ACTIVITY","nonce":"7","evt":false})", "7") ==
          discord::Reply::kUnrelated);
    CHECK(discord::activityReply(R"({"cmd":"SET_ACTIVITY","nonce":"7","evt":null,"evt":null})", "7") ==
          discord::Reply::kUnrelated);
    CHECK(discord::activityReply(R"({"cmd":"OTHER","nonce":"7","evt":"ERROR"})", "7") == discord::Reply::kUnrelated);
    CHECK(discord::activityReply(R"({"cmd":"SET_ACTIVITY","evt":"ERROR","nonce":"7"})", "7") ==
          discord::Reply::kRejected);
    CHECK(discord::activityReply(R"({"data":{"nonce":"7"},"cmd":"SET_ACTIVITY"})", "7") == discord::Reply::kUnrelated);
    CHECK(discord::activityPayload(42, "Game", 0, false, "7").find("\"nonce\":\"7\"") != std::string::npos);
    discord::end();
    discord::end();
    CHECK(discord::status() == discord::Status::kIdle);
    CHECK(discord::encodeFrame(1, std::string(65537, 'x')).empty());
    const auto activity = discord::activityPayload(42, "Game \"A\"\n", 123, false);
    CHECK(activity.find("\"pid\":42") != std::string::npos);
    CHECK(activity.find("Game \\\"A\\\" ") != std::string::npos);
    CHECK(activity.find("\"start\":123") != std::string::npos);
    CHECK(discord::activityPayload(42, "Game", 0, false).find("timestamps") == std::string::npos);
    CHECK(discord::activityPayload(42, "Game", 123, true).find("\"activity\":null") != std::string::npos);
}

void testNames(const fs::path &tmp) {
    CHECK(maintenance::safeTarget("game-1_a"));
    CHECK(!maintenance::safeTarget(".."));
    CHECK(!maintenance::safeTarget("a/b"));
    CHECK(!maintenance::safeTarget("a\\b"));
    CHECK(!maintenance::safeTarget("CoN"));
    CHECK(!maintenance::safeTarget("lpt1"));
    CHECK(!maintenance::safeTarget("reluva"));
    CHECK(!maintenance::safeTarget(""));
    CHECK(!maintenance::safeTarget("."));
    CHECK(!maintenance::safeTarget("game name"));
    CHECK(!maintenance::safeTarget("game:slot"));
    CHECK(!maintenance::safeTarget("PRN"));
    CHECK(!maintenance::safeTarget("aux"));
    CHECK(!maintenance::safeTarget("NUL"));
    CHECK(!maintenance::safeTarget("COM9"));
    CHECK(!maintenance::safeTarget("LPT0"));
    CHECK(maintenance::safeTarget("COM10"));
    CHECK(maintenance::safeTarget("game_2"));
    Config config;
    config.set("Mixed", "engine", "test");
    config.set(Config::engineSection("removed-targets"), "Retired", "record");
    CHECK(maintenance::targetTaken(config, "mixed"));
    CHECK(maintenance::targetTaken(config, "RETIRED"));
    CHECK(!maintenance::targetTaken(config, "RETIRED", false));
    CHECK(!maintenance::targetTaken(config, "new-game"));
    CHECK(maintenance::overlaps(tmp, tmp / "child"));
    CHECK(!maintenance::overlaps(tmp / "one", tmp / "two"));
    CHECK(maintenance::overlaps({}, tmp));
    CHECK(maintenance::overlaps(tmp, {}));
    CHECK(maintenance::overlaps(tmp, tmp));
    CHECK(maintenance::overlaps(tmp / "child", tmp));
    CHECK(!maintenance::overlaps(tmp / "one", tmp / "one-more"));
    fs::create_directory(tmp / "MixedCase");
    std::error_code ec;
    if (fs::equivalent(tmp / "MixedCase", tmp / "mixedcase", ec) && !ec)
        CHECK(maintenance::overlaps(tmp / "MixedCase", tmp / "mixedcase" / "new-child"));
    CHECK(maintenance::overlaps(tmp / "MixedCase", tmp / "MixedCase" / "new-child"));
}

void testRestore(const fs::path &tmp) {
    const auto saves = tmp / "games";
    const auto exports = tmp / "exports";
    fs::create_directories(saves / "game");
    fs::create_directory(exports);
    std::ofstream(saves / "game" / "slot") << "old";
    Config config;
    CHECK(!config.load(tmp / "settings.ini"));
    config.set("game", "engine", "test");
    config.set("game", "gameid", "testgame");
    config.set("game", "path", "/original");
    config.set("game", "import_owned", "1");
    config.set("game", "volume", "40");
    config.set("game", "desktop_shortcut", "/elsewhere/Reluva - Game.desktop");
    CHECK(!config.save());
    CHECK(!maintenance::backupGame(config, "game", saves, exports));
    fs::path backup;
    for (const auto &entry : fs::directory_iterator(exports))
        backup = entry.path();
    CHECK(!backup.empty());
    if (backup.empty())
        return;
    std::ofstream(saves / "game" / "slot", std::ios::trunc) << "newer";
    config.set("game", "volume", "80");
    config.set("game", "desktop_shortcut", "/here/Reluva - Game.desktop");
    CHECK(!maintenance::restoreGame(config, "game", saves, backup));
    CHECK(config.get("game", "volume") == "40");
    // A backup's shortcut records were another computer's, or anything.
    CHECK(config.get("game", "desktop_shortcut") == "/here/Reluva - Game.desktop");
    CHECK(config.get("game", "path") == "/original");
    CHECK(config.get("game", "import_owned") == "1");
    CHECK(fs::file_size(saves / "game" / "slot") == 3);
    bool recovered = false;
    for (const auto &entry : fs::directory_iterator(saves)) {
        const auto slot = entry.path() / "saves" / "slot";
        if (fs::exists(slot))
            recovered =
                fs::file_size(slot) == 5 && entry.path().filename().string().rfind(".game-before-restore-", 0) == 0;
    }
    CHECK(recovered);
    fs::rename(backup / "saves", backup / "missing-saves");
    config.set("game", "volume", "90");
    CHECK(maintenance::restoreGame(config, "game", saves, backup));
    CHECK(config.get("game", "volume") == "90");
    CHECK(fs::file_size(saves / "game" / "slot") == 3);
    fs::rename(backup / "missing-saves", backup / "saves");
    config.set("game", "gameid", "different");
    CHECK(maintenance::restoreGame(config, "game", saves, backup));
    CHECK(fs::file_size(saves / "game" / "slot") == 3);
}

void testSettingsOnlyRestore(const fs::path &tmp) {
    const auto saves = tmp / "games";
    const auto backup = tmp / "backup";
    fs::create_directory(backup);
    const auto record = backup / "backup.ini";
    std::ofstream(record)
        << "[backup]\nformat=reluva-game-backup-2\nengine=test\ngameid=testgame\nhas_saves=0\n[settings]\nvolume=10\n";
    Config config;
    CHECK(!config.load(tmp / "settings.ini"));
    config.set("game", "engine", "test");
    config.set("game", "gameid", "testgame");
    config.set("game", "volume", "80");
    CHECK(!maintenance::restoreGame(config, "game", saves, backup));
    CHECK(config.get("game", "volume") == "10");
    CHECK(!fs::exists(saves));
    std::ofstream(saves) << "not a directory";
    config.set("game", "volume", "80");
    CHECK(!maintenance::restoreGame(config, "game", saves, backup));
    CHECK(config.get("game", "volume") == "10");
    CHECK(fs::file_size(saves) == 15);
    fs::remove(saves);
    fs::create_directories(saves / "game");
    std::ofstream(saves / "game" / "slot") << "keep";
    config.set("game", "volume", "80");
    CHECK(!maintenance::restoreGame(config, "game", saves, backup));
    CHECK(fs::file_size(saves / "game" / "slot") == 4);
    fs::create_directory(backup / "saves");
    config.set("game", "volume", "80");
    CHECK(maintenance::restoreGame(config, "game", saves, backup));
    CHECK(config.get("game", "volume") == "80");
    CHECK(fs::file_size(saves / "game" / "slot") == 4);
    config.unset("game", "engine");
    CHECK(maintenance::backupGame(config, "game", saves, tmp));
    CHECK(maintenance::restoreGame(config, "game", saves, backup));
}

// A game's mod profiles go with its backup and come back where the game
// has none (P9.3); the mods they choose don't.
void testProfilesBackup(const fs::path &tmp) {
    const auto saves = tmp / "games";
    const auto profiles = tmp / "profiles";
    const auto exports = tmp / "exports";
    fs::create_directories(profiles / "target-0123456789abcdef0123456789abcdef" / "nested");
    fs::create_directory(exports);
    std::ofstream(profiles / "target-0123456789abcdef0123456789abcdef" / "profile-one.ini") << "one";
    std::ofstream(profiles / "target-0123456789abcdef0123456789abcdef" / "nested" / "extra") << "x";
    Config config;
    CHECK(!config.load(tmp / "settings.ini"));
    config.set("game", "engine", "test");
    config.set("game", "gameid", "testgame");
    config.set("game", "content.target_id", "0123456789abcdef0123456789abcdef");
    CHECK(!config.save());
    CHECK(!maintenance::backupGame(config, "game", saves, exports, profiles));
    fs::path backup;
    for (const auto &entry : fs::directory_iterator(exports))
        backup = entry.path();
    CHECK(fs::exists(backup / "profiles" / "profile-one.ini") && fs::exists(backup / "profiles" / "nested" / "extra"));
    Config record;
    CHECK(!record.load(backup / "backup.ini") && record.get("backup", "has_profiles") == "1");

    // Profiles there are the game's own: kept as they are.
    std::ofstream(profiles / "target-0123456789abcdef0123456789abcdef" / "profile-one.ini", std::ios::trunc)
        << "edited";
    CHECK(!maintenance::restoreGame(config, "game", saves, backup, profiles));
    CHECK(fs::file_size(profiles / "target-0123456789abcdef0123456789abcdef" / "profile-one.ini") == 6);
    // Gone, they come back, under the ID the settings restore.
    fs::remove_all(profiles);
    config.set("game", "content.target_id", "fedcba9876543210fedcba9876543210");
    CHECK(!maintenance::restoreGame(config, "game", saves, backup, profiles));
    CHECK(config.get("game", "content.target_id") == "0123456789abcdef0123456789abcdef");
    CHECK(fs::file_size(profiles / "target-0123456789abcdef0123456789abcdef" / "profile-one.ini") == 3);
    // Not an ID another game has taken since.
    config.set("taker", "content.target_id", "0123456789abcdef0123456789abcdef");
    config.set("game", "content.target_id", "fedcba9876543210fedcba9876543210");
    CHECK(!maintenance::restoreGame(config, "game", saves, backup, profiles));
    CHECK(config.get("game", "content.target_id") == "fedcba9876543210fedcba9876543210" &&
          !fs::exists(profiles / "target-fedcba9876543210fedcba9876543210"));
    config.removeSection("taker");
    config.set("game", "content.target_id", "0123456789abcdef0123456789abcdef");

    // No content system, or no ID: none in the backup.
    CHECK(!maintenance::backupGame(config, "game", saves, exports));
    config.unset("game", "content.target_id");
    CHECK(!maintenance::backupGame(config, "game", saves, exports, profiles));
    size_t without = 0;
    for (const auto &entry : fs::directory_iterator(exports))
        without += fs::exists(entry.path() / "profiles") ? 0 : 1;
    CHECK(without == 2);

    // A removed game's ID comes back only while no game has it.
    CHECK(maintenance::freeContentId(config, "0123456789abcdef0123456789abcdef") == "0123456789abcdef0123456789abcdef");
    config.set("other", "content.target_id", "0123456789abcdef0123456789abcdef");
    CHECK(maintenance::freeContentId(config, "0123456789abcdef0123456789abcdef").empty());
    CHECK(maintenance::freeContentId(config, "../x").empty());
}

void testLinks(const fs::path &tmp) {
    const auto source = tmp / "source";
    fs::create_directory(source);
    std::ofstream(tmp / "outside") << "keep";
    std::error_code ec;
    fs::create_symlink(tmp / "outside", source / "link", ec);
    // Windows may require developer mode or elevated privileges for symlinks.
    if (ec)
        return;
    const std::atomic<bool> cancel{false};
    CHECK(maintenance::copyVerifiedInstall(source, tmp / "destination", cancel));
    CHECK(!fs::exists(tmp / "destination"));
    CHECK(fs::file_size(tmp / "outside") == 4);
    const std::vector<uint8_t> bytes{1, 2, 3};
    CHECK(!replaceSaveFile(source / "link", bytes));
    CHECK(fs::is_symlink(fs::symlink_status(source / "link")));
    CHECK(fs::file_size(tmp / "outside") == 4);
    fs::create_symlink(tmp / "absent", source / "dangling", ec);
    if (!ec) {
        CHECK(!replaceSaveFile(source / "dangling", bytes));
        CHECK(fs::is_symlink(fs::symlink_status(source / "dangling")));
        CHECK(!fs::exists(tmp / "absent"));
    }
}

void testRestoreWriteFailure(const fs::path &tmp) {
    const auto saves = tmp / "games";
    const auto backup = tmp / "backup";
    fs::create_directories(saves / "game");
    fs::create_directories(backup / "saves");
    std::ofstream(saves / "game" / "slot") << "original";
    std::ofstream(backup / "saves" / "slot") << "replacement";
    std::ofstream(backup / "backup.ini")
        << "[backup]\nformat=reluva-game-backup-1\nengine=test\ngameid=testgame\n[settings]\nvolume=10\n";
    Config config;
    CHECK(!config.load(tmp / "missing-parent" / "settings.ini"));
    config.set("game", "engine", "test");
    config.set("game", "gameid", "testgame");
    config.set("game", "volume", "80");
    CHECK(maintenance::restoreGame(config, "game", saves, backup));
    CHECK(config.get("game", "volume") == "80");
    CHECK(fs::file_size(saves / "game" / "slot") == 8);
    CHECK(fs::file_size(backup / "saves" / "slot") == 11);
    for (const auto &entry : fs::directory_iterator(saves))
        CHECK(!entry.path().filename().string().starts_with(".restore-"));
    fs::remove_all(saves / "game");
    CHECK(maintenance::restoreGame(config, "game", saves, backup));
    CHECK(!fs::exists(saves / "game"));
    CHECK(config.get("game", "volume") == "80");
    CHECK(fs::file_size(backup / "saves" / "slot") == 11);
    for (const auto &entry : fs::directory_iterator(saves))
        CHECK(!entry.path().filename().string().starts_with(".restore-"));
}

void testConfigSafety(const fs::path &tmp) {
    const auto path = tmp / "settings.ini";
    Config config;
    CHECK(!config.load(path));
    config.set("game", "volume", "40");
    CHECK(!config.save());
    config.set("game", "volume", "50\n[other]\npath=unexpected");
    CHECK(config.save());
    Config reopened;
    CHECK(!reopened.load(path));
    CHECK(reopened.get("game", "volume") == "40");
    CHECK(!reopened.hasSection("other"));
    CHECK(reopened.load(tmp));
    CHECK(reopened.get("game", "volume") == "40");
    reopened.set("game", "volume", "60");
    CHECK(!reopened.save());
    CHECK(!config.load(path));
    CHECK(config.get("game", "volume") == "60");
}

void testImport(const fs::path &tmp) {
    Config original;
    CHECK(!original.load(tmp / "source.ini"));
    original.set("game", "engine", "test");
    original.set("game", "gameid", "testgame");
    original.set("game", "path", (tmp / "install").string());
    original.set("game", "import_owned", "1");
    original.set("game", "portable_path", "other/install");
    original.set("game", "desktop_shortcut", "other/Desktop/Reluva - Game.desktop");
    original.set("game", "menu_entry", "other/applications/Reluva - Game.desktop");
    CHECK(!maintenance::exportLibrary(original, tmp));
    fs::path folder;
    for (const auto &entry : fs::directory_iterator(tmp))
        if (entry.is_directory())
            folder = entry.path();
    CHECK(!folder.empty());
    if (folder.empty())
        return;
    Config imported;
    CHECK(!imported.load(tmp / "import.ini"));
    size_t added = 99;
    size_t skipped = 99;
    CHECK(maintenance::importLibrary(imported, tmp / "missing", added, skipped));
    CHECK(added == 0 && skipped == 0);
    CHECK(!maintenance::importLibrary(imported, folder, added, skipped));
    CHECK(added == 1 && skipped == 0);
    CHECK(!imported.has("game", "import_owned"));
    CHECK(!imported.has("game", "portable_path"));
    CHECK(!imported.has("game", "desktop_shortcut") && !imported.has("game", "menu_entry"));
    CHECK(!maintenance::importLibrary(imported, folder, added, skipped));
    CHECK(added == 0 && skipped == 1);
    Config unwritable;
    CHECK(!unwritable.load(tmp / "missing-parent" / "import.ini"));
    unwritable.set("existing", "engine", "other");
    unwritable.set("existing", "gameid", "othergame");
    CHECK(maintenance::importLibrary(unwritable, folder, added, skipped));
    CHECK(added == 0 && skipped == 0 && !unwritable.hasSection("game"));
    CHECK(unwritable.get("existing", "gameid") == "othergame");
    unwritable.set("existing", "engine", "test");
    unwritable.set("existing", "gameid", "testgame");
    unwritable.set("existing", "path", (tmp / "install").string());
    CHECK(!maintenance::importLibrary(unwritable, folder, added, skipped));
    CHECK(added == 0 && skipped == 1);
}
} // namespace

static const reluva::test::Suite
    kSuite("gui.unit.library_maintenance",
           {
               {"verified copy", testCopy},
               {"pause clock intervals", testPauseClock},
               {"frame pacing and supported ranges", testFramePacer},
               {"frame pacing sweep", testPacingSweep},
               {"compiled game metadata", testMetadata},
               {"native controls groups", testNativeControlsGroups},
               {"adventure actions", testAdventureActions},
               {"capability reasons", testCapabilityReasons},
               {"verify an empty folder", testVerifyEmpty},
               {"list titles", testListTitles},
               {"every game listed", testEveryGameListed},
               {"icon candidates", testIconCandidates},
               {"engines with several games", testSeveralGames},
               {"game documents", testDocuments},
               {"shortcut files", testShortcut},
               {"play history outlives removal", testPlayHistory},
               {"system information", testSystemInformation},
               {"reset a game's settings", testResetSettings},
               {"responsive library geometry", testLibraryLayout},
               {"Testbed diagnostic histories", testDiagnosticHistory},
               {"Testbed frame interval history", testFrameHistory},
               {"Testbed held input history", testHeldHistory},
               {"Testbed diagnostic export", testDiagnosticExport},
               {"responsive layout sweep", testLayoutSweep},
               {"portable install paths", testPortablePaths},
               {"cooperative pause gate", testPauseGate},
               {"resume cache inputs and ordering", testResumeCache},
               {"profile copy", testProfileCopy},
               {"safe paths", testNames},
               {"stable release versions", [](const fs::path &) { testVersions(); }},
               {"release responses", [](const fs::path &) { testReleaseResponses(); }},
               {"update scheduling", testUpdateSchedule},
               {"Discord IPC payloads", [](const fs::path &) { testPresence(); }},
               {"Discord session exchange", [](const fs::path &) { testDiscordSession(); }},
               {"backup and restore", testRestore},
               {"profiles in backups", testProfilesBackup},
               {"settings-only restore", testSettingsOnlyRestore},
               {"library import", testImport},
               {"symbolic links", testLinks},
               {"restore write failure", testRestoreWriteFailure},
               {"configuration safety", testConfigSafety},
           });
