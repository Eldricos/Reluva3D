// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Dark Forces as a whole, without the game's files: a folder made up here,
// with an opening of its own. What happens goes in a record
// (tests/support/record.h), compared with
// tests/engines/jedi/data/engine-record.txt.
//
//   reluva-tests jedi.engine [--update]
//
// Only the opening plays yet, so once it's over the game says so.

#include "common/events.h"
#include "common/headless_system.h"
#include "common/settings.h"
#include "engines/registry.h"
#include "tests/engines/jedi/films.h"
#include "tests/engines/jedi/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <string>
#include <utility>

using namespace reluva;

namespace {

// A computer with sound, and a player who may close the window after a while.
class Computer : public HeadlessSystem {
public:
    explicit Computer(uint64_t closes = 0) : _closes(closes) {}

    void setPalette(const Color *colors, int, int count) override {
        for (int i = 0; i < count; ++i)
            screens.i32(colors[i].r << 16 | colors[i].g << 8 | colors[i].b);
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        screens.i32(int32_t(getMillis())).bytes(screen.pixels);
    }
    bool pollEvent(Event &event) override {
        if (!_closes || getMillis() < _closes)
            return false;
        event = {};
        event.type = EventType::kQuit;
        return true;
    }
    Error startAudio(AudioCallback) override { return Error::success(); }
    void showError(const std::string &, const std::string &text) override { told = text; }

    /** What was shown, and when. */
    test::Hash screens;
    std::string told;

private:
    uint64_t _closes;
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
    writeBytes(dir / "DARK.GOB",
               makeGob({{"CUTSCENE.LST", bytesOf("CUT 1.0\r\nCUTS 3\r\n10: logo.lfd logo 10 20 30 1 100\r\n"
                                                 "20: gearup.lfd gearup 10 30 0 0 100\r\n"
                                                 "30: ftextcra.lfd text 10 0 0 0 100\r\n")},
                        {"CUTMUSE.TXT", bytesOf("SEQUENCE: 1\r\nCUE: one\r\nA 1 A 1\r\n")},
                        {"ONE.GMD", makeMusic({{0, 0xc0, 0, 0, 0x90, 60, 100, 0x83, 0x60, 0x80, 60, 0}})}}));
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
    Computer whole;
    const Error err = run("run", whole);
    CHECK(err && err.message.find("Only the opening plays") != std::string::npos);
    // Closing the window ends it with nothing to say.
    Computer closed(500);
    CHECK(!run("closed", closed));

    // Instruments that can't be used are said to be, and it still plays.
    for (const std::string file : {"", "none.sf2"}) {
        target.settings[settings::kMidiInstruments] = file;
        Computer system(500);
        CHECK(!engine->create(system, target)->run());
        CHECK(file.empty() ? system.told.empty() : system.told.find(file) != std::string::npos);
    }

    // The list the players add, which starts elsewhere here, comes before the game's.
    test::writeBytes(dir / "CUTSCENE.LST",
                     test::bytesOf("CUT 1.0\r\nCUTS 1\r\n10: ftextcra.lfd text 10 0 0 0 100\r\n"));
    target.settings.clear();
    Computer added;
    CHECK(run("added", added));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/jedi/data/engine-record.txt", "jedi.engine",
              "tests/engines/jedi/engine.cpp");
}

} // namespace

static const test::Suite kSuite("jedi.engine", {{"play through", engineTest}});
