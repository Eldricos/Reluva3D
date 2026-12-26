// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Dark Forces as a whole, without the game's files: a folder made up here,
// with an opening and menus of its own, and a player who makes an agent and
// goes through the first mission to the next. What happens goes in a record
// (tests/support/record.h), compared with
// tests/engines/jedi/data/engine-record.txt.
//
//   reluva-tests jedi.engine [--update]

#include "common/settings.h"
#include "engines/jedi/game/player_files.h"
#include "engines/registry.h"
#include "tests/engines/jedi/films.h"
#include "tests/engines/jedi/install.h"
#include "tests/engines/jedi/levels.h"
#include "tests/engines/jedi/menus.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

// A computer with sound, and a player who closes the window once done.
class Computer : public test::MenuPlayer {
public:
    void setPalette(const Color *colors, int, int count) override {
        for (int i = 0; i < count; ++i)
            screens.i32(colors[i].r << 16 | colors[i].g << 8 | colors[i].b);
    }
    void updateScreen(const Surface &screen) override {
        MenuPlayer::updateScreen(screen);
        screens.i32(int32_t(getMillis())).bytes(screen.pixels);
    }
    Error startAudio(AudioCallback) override { return Error::success(); }
    void showError(const std::string &, const std::string &text) override { told = text; }

    /** What was shown, and when. */
    test::Hash screens;
    std::string told;
};

// Two scenes, a picture that comes out of black, with music, and the text
// going away; and one between them that isn't there, as in a CUTSCENE.LST
// that players add without its archive.
void makeOpening(const std::filesystem::path &dir) {
    using namespace reluva::test;
    const Bytes ramp = [] {
        Bytes out;
        for (int i = 0; i < 32; ++i)
            out.insert(out.end(), 3, uint8_t(i * 8 + 4));
        return makeColors(0xe0, out);
    }();
    writeBytes(dir / "LFD" / "LOGO.LFD",
               makeLfd({{"logo.FILM", makeFilm(12, {{"v.VIEW", {{3, 0}, {18, 12, 4}}},
                                                    {"p.PLTT", {{3, 0}, {15}}},
                                                    {"p.DELT", {{3, 0}, {13, 1}, {5, 3, 1, 0, 0}}},
                                                    {"c.CUST", {{3, 1}, {9, 1}}},
                                                    {"a.VOIC", {{3, 2}, {25, 1, 100, 0, 0}}}})},
                        {"p.PLTT", ramp},
                        {"p.DELT", makeDelta(20, 20, 100, 60, 0xf0)},
                        {"a.VOIC", makeVoice(200)}}));
    writeBytes(dir / "LFD" / "FTEXTCRA.LFD",
               makeLfd({{"text.FILM",
                         makeFilm(20, {{"p.PLTT", {{3, 0}, {15}}},
                                       {"textcraw.DELT", {{3, 0}, {13, 1}, {4, 0, -900, 0, 0}, {5, 0, -9, 0, 0}}}})},
                        {"p.PLTT", ramp},
                        {"textcraw.DELT", makeDelta(0, 0, 298, 440, 0xff)}}));
    std::vector<Packed> files = {{"CUTSCENE.LST", bytesOf("CUT 1.0\r\nCUTS 4\r\n10: logo.lfd logo 10 20 30 1 100\r\n"
                                                          "20: gearup.lfd gearup 10 30 0 0 100\r\n"
                                                          "30: ftextcra.lfd text 10 0 0 0 100\r\n"
                                                          "100: logo.lfd logo 10 0 0 1 100\r\n")},
                                 {"CUTMUSE.TXT", bytesOf("SEQUENCE: 1\r\nCUE: one\r\nA 1 A 1\r\n")},
                                 {"ONE.GMD", makeMusic({{0, 0xc0, 0, 0, 0x90, 60, 100, 0x83, 0x60, 0x80, 60, 0}})}};
    // The first mission, which is over in its farther room.
    MadeUpLevel made;
    made.machines = "ITEM: SECTOR NAME: far\nSEQ\nCLASS: ELEVATOR MOVE_CEILING\nEVENT_MASK: 4\nSPEED: 0\nSTOP: 8 HOLD\n"
                    "STOP: 9 COMPLETE\nSEQEND\n";
    std::ranges::move(makeLevel(made), std::back_inserter(files));
    std::ranges::move(makeWords(), std::back_inserter(files));
    std::ranges::move(makeDisplay(), std::back_inserter(files));
    writeBytes(dir / "DARK.GOB", makeGob(files));
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("jedi");
    if (!engine)
        return test::fail("jedi isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeDarkForces(dir);
    makeOpening(dir);
    test::makeMenus(dir);
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (found.empty())
        return test::fail("the made-up folder isn't recognised");

    GameTarget target;
    target.gameId = found[0].gameId;
    target.path = dir;
    const auto run = [&](const std::string &name, Computer &system) {
        Error err = engine->create(system, target)->run();
        rec.add(name + ".size", std::to_string(system.width()) + " by " + std::to_string(system.height()));
        rec.add(name + ".frames", static_cast<int64_t>(system.frames()));
        rec.add(name + ".millis", static_cast<int64_t>(system.getMillis()));
        rec.add(name + ".screens", system.screens.hex());
        return err;
    };
    // Closing the window ends it with nothing to say.
    Computer closed;
    closed.wait(300);
    CHECK(!run("closed", closed));

    // The whole opening, a new agent, the first mission's scene and briefing,
    // the menu over it, the settings, and back to leave.
    target.savePath = tmp / "saves";
    Computer whole;
    whole.wait(3400)
        .type("Tester")
        .press({key::kReturn, 'b'})
        .wait(2000)
        .press({'h', 'o'})
        .look([&] { CHECK(whole.at(120, 160) == test::kFloorPaint); })
        .press({key::kEscape})
        .look([&] { CHECK(whole.at(120, 160) == 43); }) // the same in grey
        .press({'c', key::kLeft, 'o', 'a', 'y'})
        .look([&] { CHECK(whole.at(21, 34) == test::kBarColor); })
        .press({'d', 'y'});
    CHECK(!run("run", whole) && whole.idle() && whole.told.empty());
    CHECK(std::filesystem::file_size(target.savePath / "DARKPILO.CFG") == 14943);
    CHECK(std::filesystem::file_size(target.savePath / "JEDI.CFG") == 258);
    CHECK(!std::filesystem::exists(dir / "DARKPILO.CFG") && !std::filesystem::exists(dir / "JEDI.CFG"));

    // The next time the agent is there, and so is what was chosen for the mission.
    Computer again;
    again.press({key::kEscape})
        .wait(300)
        .press({key::kEscape})
        .wait(300)
        .press({'b'})
        .wait(300)
        .press({key::kEscape})
        .wait(300)
        .look([&] { CHECK(again.at(255, 185) == 66); })
        .press({'c', 'r', 'y'})
        .look([&] { CHECK(again.at(21, 34) == test::kBarColor && again.at(24, 38) == test::kBarColor); })
        .press({key::kEscape, 'y'});
    CHECK(!run("again", again) && again.idle());

    // Through the mission to the next one's briefing, by another agent: that one is gone.
    Computer winner;
    winner.press({key::kEscape})
        .wait(300)
        .press({key::kEscape})
        .wait(300)
        .type("Winner")
        .press({key::kReturn, 'b'})
        .wait(300)
        .press({key::kEscape, 'o'})
        .wait(300)
        .press({key::kUp})
        .wait(1000)
        .release({key::kUp})
        .press({key::kEscape, 'n', 'y'})
        .wait(300)
        .look([&] { CHECK(winner.at(0, 0) == 32 && winner.at(200, 21) == 44); })
        .press({'c'});
    CHECK(!run("winner", winner) && winner.idle());
    jedi::PlayerFiles kept(dir, target.savePath);
    kept.read();
    CHECK(kept.agents[0].name() == "Winner" && kept.agents[0].mission() == 2 && kept.agents[0].reached() == 2);

    // Continue Game: both agents are listed, and it goes straight to the first's next mission, whose menu then leads
    // to the agents. An agent who isn't there any more is an error, not another game.
    const std::vector<SavedGameInfo> saves = engine->savedGames(target);
    CHECK(saves.size() == 1 && saves[0].id == "agent-01" && saves[0].label == "Winner, mission 2" &&
          saves[0].modified > 0);
    target.resumeSave = "agent-01";
    Computer resumer;
    resumer.look([&] { CHECK(resumer.at(0, 0) == 32 && resumer.at(200, 21) == 44); }).press({'c'}).wait(300).look([&] {
        CHECK(resumer.at(21, 34) == test::kBarColor);
    });
    CHECK(!engine->create(resumer, target)->run() && resumer.idle());
    target.resumeSave = "agent-05";
    Computer lost;
    CHECK(engine->create(lost, target)->run() && lost.frames() == 0);
    target.resumeSave.clear();
    GameTarget fresh = target;
    fresh.savePath = tmp / "none";
    CHECK(engine->savedGames(fresh).empty());

    // Instruments that can't be used are said to be, and it still plays.
    for (const std::string file : {"", "none.sf2"}) {
        target.settings[settings::kMidiInstruments] = file;
        Computer system;
        CHECK(!engine->create(system, target)->run());
        CHECK(file.empty() ? system.told.empty() : system.told.find(file) != std::string::npos);
    }

    // The list the players add, which starts elsewhere here, comes before the game's.
    test::writeBytes(dir / "CUTSCENE.LST",
                     test::bytesOf("CUT 1.0\r\nCUTS 1\r\n10: ftextcra.lfd text 10 0 0 0 100\r\n"));
    target.settings.clear();
    Computer added;
    added.wait(2000);
    CHECK(!run("added", added));

    // What can't be kept is told.
    test::writeBytes(tmp / "file", test::bytesOf("not a folder"));
    target.savePath = tmp / "file";
    Computer unkept;
    unkept.press({key::kEscape}).type("Tester").press({key::kReturn, key::kEscape, 'y'});
    CHECK(!engine->create(unkept, target)->run() && unkept.told.find("DARKPILO.CFG") != std::string::npos);

    // The player's own levels: their list is instead of the game's, and after its only mission come the agents.
    std::filesystem::remove(dir / "JEDI.LVL");
    std::vector<test::Packed> levels = test::makeLevel({});
    levels.push_back({"JEDI.LVL", test::bytesOf("LEVELS 1\r\nOwn Place, one, l:\\one\r\n")});
    test::writeBytes(tmp / "OWN.GOB", test::makeGob(levels));
    target.savePath = tmp / "own";
    target.settings["own_levels"] = (tmp / "OWN.GOB").string();
    Computer owner;
    owner.press({key::kEscape})
        .type("Owner")
        .press({key::kReturn, 'b'})
        .wait(300)
        .press({key::kEscape, 'o'})
        .wait(300)
        .press({'l', 'a', 's', 'k', 'i', 'p'})
        .wait(300)
        .look([&] { CHECK(owner.at(200, 21) != 44 && owner.at(15, 185) == 40); }) // no briefing
        .press({key::kEscape, 'y'});
    CHECK(!run("own", owner) && owner.idle() && owner.told.empty());
    test::makeMenus(dir);
    target.settings["own_levels"] = (tmp / "NONE.GOB").string();
    Computer without;
    CHECK(!engine->create(without, target)->run() && without.told.find("NONE.GOB") != std::string::npos);
    target.settings.clear();

    // Without the menus' files it isn't started.
    std::filesystem::remove(dir / "HOTKEYS.MSG");
    Computer poor;
    const Error err = engine->create(poor, target)->run();
    CHECK(err && err.message.find("HOTKEYS.MSG") != std::string::npos && poor.frames() == 0);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/jedi/data/engine-record.txt", "jedi.engine",
              "tests/engines/jedi/engine.cpp");
}

} // namespace

static const test::Suite kSuite("jedi.engine", {{"play through", engineTest}});
