// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What each game says of its progress, Orient Express's achievements earned
// by it, and the files fair play checks.
//
//   reluva-tests awe.unit.progress

#include "common/achievements.h"
#include "common/headless_system.h"
#include "engines/achievement_sets.h"
#include "engines/awe/attwn/progress.h"
#include "engines/awe/game/play_files.h"
#include "engines/awe/game/scene_page.h"
#include "engines/awe/games.h"
#include "engines/awe/motoe/progress.h"
#include "engines/registry.h"
#include "tests/engines/awe/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::awe;
using namespace reluva::awe::testing;

namespace {

void testFacts() {
    GameState state;
    auto fact = [&](const std::string &name) { return factValue(motoe::progressFacts(), state, name); };
    for (const std::string &name : factNames(motoe::progressFacts()))
        CHECK(fact(name) == 0);
    CHECK(!fact("no.such-fact"));

    state.act = "05b";
    CHECK(fact("story.act") == 52);

    // The wrong cleaver first, then the right one.
    state.tags["wrongcleaver"] = 1;
    CHECK(fact("market.cleaver") == 0);
    state.talks[talkKey("dia_cleaver", "01a", 0, 1)] = {1, -1};
    CHECK(fact("market.cleaver") == 2);
    state.tags.erase("wrongcleaver");
    CHECK(fact("market.cleaver") == 1);

    // The ice tongs tried before the paper was done.
    state.tags["ashes_hatframedone"] = 1;
    CHECK(fact("puzzle.ashes") == 1);
    state.tags["triedicetongs"] = 1;
    CHECK(fact("puzzle.ashes") == 2);

    // Only a match's tag has the cards' names; the magnifier gives it 0.
    state.tags["printmatteo=printpadlock"] = 0;
    state.tags["printbooks"] = 1;
    state.tags["shoecompare"] = 13;
    state.tags["letterfriend"] = 1;
    CHECK(fact("evidence.matches") == 1 && fact("evidence.shoes") == 13 && fact("evidence.documents") == 1);

    // Antoinette's own passport and Ratchett's aren't among the 19.
    state.items = {{"passantoinette", 5, 0}, {"passklaus", 5, 0}, {"passratchett", 5, 0}, {"printklaus", 6, 0}};
    CHECK(fact("evidence.passports") == 1 && fact("evidence.fingerprints") == 1);

    state.tags["firstsolutiondone"] = 1;
    state.tags["failkiller"] = 1;
    state.tags["failheat"] = 1; // help taken, not an answer
    CHECK(fact("solution.reached") == 1 && fact("solution.mistakes") == 1);
}

void testAttwnFacts() {
    GameState state;
    const std::vector<ProgressFact> facts = attwn::progressFacts();
    auto fact = [&](const std::string &name) { return factValue(facts, state, name); };
    for (const std::string &name : factNames(facts))
        CHECK(fact(name) == 0);

    // The last film only plays in the last act, on the screen pulled down,
    // by a bulb, with the home movie taken out.
    state.act = "09a";
    state.tags["projector_bulb"] = 0;
    state.tags["projector_moviehello"] = 0;
    CHECK(fact("story.act") == 91 && fact("machine.projector") == 1 && fact("story.finished") == 0);
    state.act = "10b";
    CHECK(fact("story.finished") == 1);
    for (const char *stops : {"screenup", "projector_moviehome"}) {
        state.tags[stops] = 0;
        CHECK(fact("story.finished") == 0);
        state.tags.erase(stops);
    }

    // Trust lost is no gift, nor is that of those who want nothing.
    state.tags["suspicion_brent"] = 1;
    state.tags["suspicion_wargrave"] = 0;
    state.tags["suspicion_lombard"] = 1;
    CHECK(fact("guests.gifts") == 1);

    // Of two letters to Rogers, one is no invitation; nor is a book the
    // notebook has no page for one of the seven.
    state.tags["read_rogersletter"] = 0;
    state.tags["read_rogersdelay"] = 0;
    state.tags["read_bookbeekeep"] = 0;
    state.tags["read_bookwarjust"] = 0;
    CHECK(fact("evidence.invitations") == 1 && fact("evidence.books") == 1);

    // Items count once used up too.
    state.items = {{"cardoldbones", 2, 0}, {"cardtakeair", 4, 0}, {"medalertcard", 2, 0}, {"juiceglass", 4, 0}};
    CHECK(fact("evidence.cards") == 2 && fact("machine.apple-press") == 1);

    // Every tube in, but no wire yet.
    for (const char *part : {"parlorradio_tube1", "parlorradio_tube2", "parlorradio_tube3", "parlorradio_power"})
        state.tags[part] = 0;
    CHECK(fact("machine.parlor-radio") == 0);
    state.tags["parlorradio_wire"] = 0;
    CHECK(fact("machine.parlor-radio") == 1);
}

void putFile(const std::filesystem::path &p, const std::vector<uint8_t> &data) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
}

// A scene with nothing in it.
std::vector<uint8_t> emptyScene(const std::string &path) {
    Bytes b;
    b.tag("SCEN");
    b.text(path, 256);
    b.tag("DONE");
    return b.d;
}

void makeInstall(const std::filesystem::path &dir) {
    putFile(dir / "motoe.exe", {'M', 'Z', 0, 0});
    putFile(dir / "granny2.dll", {'M', 'Z', 0, 0});
    putFile(dir / "Text" / "itemlist.txt", utf16File("Item Name\tIn-game Item Description\n"));
    putFile(dir / "Text" / "acts.txt", utf16File("Act\tPreLoad\tLocation to Load\tPost Load\tTime of Day\tWeather\t"
                                                 "Train Moving\tCompletion Conditions\tEvent\tMusic\tWhat to do\n"
                                                 "01A\t0\ttest\t\"scene test_01 1 0\"\tday\tnone\tNo\t0\t0\t0\t0\n"
                                                 "02A\t0\ttest\t\"scene test_01 1 0\"\tday\tnone\tNo\t0\t0\t0\t0\n"));
    putFile(dir / "Text" / "fonts.txt", utf16File("Font\n"));
    putFile(dir / "Text" / "Movies" / "intro.txt", utf16File("a subtitle\n"));
    putFile(dir / "Text" / "Scripts" / "walk.txt", utf16File("walk 1 1"));
    putFile(dir / "Locations" / "Menu.Main" / "menu.main_01.ac2", emptyScene("Locations\\Menu.Main\\menu.main_01.ac2"));
    putFile(dir / "Locations" / "Test" / "test_01.ac2", emptyScene("Locations\\Test\\test_01.ac2"));
    putFile(dir / "Locations" / "Test" / "one.tga", {0, 0, 0, 0});
}

// The game's own set, judged as it's played: the ids earned, in order.
class Player {
public:
    Player(const std::filesystem::path &game, const std::filesystem::path &folder) {
        std::filesystem::create_directories(folder);
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("awe", "motoe", set))
            test::fail(err.message);
        CHECK(!_store.load(folder / "achievements.ini"));
        _session = std::make_unique<achievements::Session>(
            "awe/motoe", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) { earned.push_back(event.achievement->id); }, [] { return 1; });
        const GameInfo *info = findGame("motoe");
        CHECK(!openGameFiles(info, game, _files));
        _screen.create(info->width, info->height, PixelFormat::kRGBA32);
        _ctx = std::make_unique<ViewerContext>(
            ViewerContext{_system, *_files, nullptr, _screen, folder, nullptr, {}, -1, info, _session.get()});
        _page = std::make_unique<ScenePage>(*_ctx);
        _page->setDrawing(false);
        _page->activate();
        run("reset");
    }

    /** Runs a script, and the game on until nothing goes on. */
    void run(const std::string &script) {
        _page->runCommands(script);
        for (int frame = 0, quiet = 0; frame < 2000 && quiet < 5; ++frame) {
            _page->update(_now += 40);
            const ScenePage::GameStatus st = _page->status();
            quiet = st.idle && !st.loading && !st.fading ? quiet + 1 : 0;
        }
    }
    ScenePage &page() { return *_page; }

    std::vector<std::string> earned;

private:
    uint64_t _now = 0;
    HeadlessSystem _system;
    Surface _screen;
    std::unique_ptr<Archive> _files;
    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
    std::unique_ptr<ViewerContext> _ctx;
    std::unique_ptr<ScenePage> _page;
};

void testEarning(const std::filesystem::path &tmp) {
    using Ids = std::vector<std::string>;
    makeInstall(tmp / "game");
    Player player(tmp / "game", tmp / "saves");
    player.run("act 01a");
    CHECK(player.page().status().act == "01a" && player.earned.empty());
    player.run("tag finishparasol");
    CHECK(player.earned == Ids{"made-in-the-shade"});
    player.run("act 02a");
    CHECK((player.earned == Ids{"made-in-the-shade", "all-aboard"}));

    // What a saved game holds earns nothing, on being loaded or after.
    Event save{EventType::kKeyDown};
    save.key = key::kF1 + 1;
    player.page().handleEvent(save);
    CHECK(std::filesystem::exists(tmp / "saves" / "Saved.Games" / "quick.ac2"));
    std::filesystem::create_directories(tmp / "again");
    std::filesystem::copy(tmp / "saves" / "Saved.Games", tmp / "again" / "Saved.Games",
                          std::filesystem::copy_options::recursive);
    Player another(tmp / "game", tmp / "again");
    another.run("act 01a");
    another.run("preload quick, load");
    CHECK(another.page().status().act == "02a" && another.page().gameState().tags.count("finishparasol") == 1);
    another.run("tag heatfixed");
    CHECK(another.earned == Ids{"warm-welcome"});
    // Played again from the start, it does.
    another.run("reset");
    another.run("act 01a");
    CHECK(another.earned.size() == 1);
    another.run("tag finishparasol");
    CHECK((another.earned == Ids{"warm-welcome", "made-in-the-shade"}));
}

std::string sentence(const std::string &what) {
    return "The files of its " + what + " aren't a known release's.";
}

void testPlayFiles(const std::filesystem::path &tmp) {
    using Reasons = std::vector<std::string>;
    auto filesOf = [](const std::filesystem::path &game) {
        std::unique_ptr<Archive> archive;
        CHECK(!openGameFiles(findGame("motoe"), game, archive));
        return playFiles(*archive);
    };
    makeInstall(tmp / "known");
    const auto known = filesOf(tmp / "known");
    CHECK(known.size() == 2 && known[0].count == 2 && known[1].count == 3);
    const std::vector<PlayRelease> releases = {{"known", {known[0].digest, known[1].digest}}};
    CHECK(alteredPlayFiles(known, releases).empty());

    int game = 0;
    auto altered = [&](auto change) {
        const auto copy = tmp / std::to_string(++game);
        makeInstall(copy);
        change(copy);
        return alteredPlayFiles(filesOf(copy), releases);
    };
    // Subtitles, fonts and pictures decide nothing.
    CHECK(altered([](const auto &copy) {
              putFile(copy / "Text/Movies/intro.txt", utf16File("another\n"));
              putFile(copy / "Text/fonts.txt", utf16File("Other\n"));
              putFile(copy / "Locations/Test/one.tga", {1, 0, 0, 0});
          }).empty());
    CHECK(altered([](const auto &copy) { putFile(copy / "Text/Scripts/walk.txt", utf16File("tag hardon")); }) ==
          Reasons{sentence("story text")});
    CHECK(altered([](const auto &copy) { std::filesystem::remove(copy / "Text/acts.txt"); }) ==
          Reasons{sentence("story text")});
    CHECK(altered([](const auto &copy) { putFile(copy / "Cutscenes/more.ac1", {1}); }) == Reasons{sentence("scenes")});

    // The engine's own reasons: the stand-in is no release's.
    GameTarget target;
    target.engineId = "awe";
    target.gameId = "motoe";
    target.path = tmp / "known";
    const MetaEngine &engine = *findEngine("awe");
    CHECK((engine.fairPlayProblems(target) == Reasons{sentence("scenes"), sentence("story text")}));
    CHECK(engine.gameplayCapabilities("motoe").achievementFacts == factNames(motoe::progressFacts()));
    target.gameId = "attwn";
    CHECK((engine.fairPlayProblems(target) == Reasons{sentence("scenes"), sentence("story text")}));
    CHECK(engine.gameplayCapabilities("attwn").achievementFacts == factNames(attwn::progressFacts()));
    CHECK(findGame("motoe")->playReleases.size() == 1 && findGame("motoe")->playReleases[0].digests.size() == 2);
}

const test::Suite kSuite("awe.unit.progress", {{"facts", [](const std::filesystem::path &) { testFacts(); }},
                                               {"attwn facts", [](const std::filesystem::path &) { testAttwnFacts(); }},
                                               {"earning", testEarning},
                                               {"play files", testPlayFiles}});

} // namespace
