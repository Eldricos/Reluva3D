// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimAnt as a whole, without the game's files: an install made up here, its
// program one that starts and ends. What happens goes in a record
// (tests/support/record.h), compared with
// tests/engines/simant/data/engine-record.txt.
//
//   reluva-tests simant.engine [--update]

#include "common/headless_system.h"
#include "common/settings.h"
#include "engines/registry.h"
#include "tests/engines/simant/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

// A computer with sound, for what a player is told of the music's instruments.
class SoundingSystem : public HeadlessSystem {
public:
    Error startAudio(AudioCallback) override { return Error::success(); }
    void showError(const std::string &, const std::string &text) override { told = text; }
    std::string told;
};

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("simant");
    if (!engine)
        return test::fail("simant isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeSimant(dir);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));

    GameTarget target;
    target.gameId = "simant";
    target.path = dir;
    target.savePath = tmp / "saves";
    for (const char *size : {"640x480", "800x600", "1024x768"}) {
        target.settings["screen_size"] = size;
        HeadlessSystem system;
        const Error e = engine->create(system, target)->run();
        const std::string name = std::string("run.") + size;
        rec.add(name + ".ended", static_cast<int64_t>(!e));
        rec.add(name + ".width", static_cast<int64_t>(system.width()));
        rec.add(name + ".height", static_cast<int64_t>(system.height()));
    }
    // Instruments that can't be used are said to be, and the game still runs.
    for (const std::string file : {"", "none.sf2"}) {
        target.settings[settings::kMidiInstruments] = file;
        SoundingSystem system;
        CHECK(!engine->create(system, target)->run());
        CHECK(file.empty() ? system.told.empty() : system.told.find(file) != std::string::npos);
    }
    // Without its program, it says so.
    std::filesystem::remove(dir / "SIMANTW.EXE");
    HeadlessSystem system;
    const Error e = engine->create(system, target)->run();
    CHECK(e && e.message.find("SIMANTW.EXE") != std::string::npos);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/simant/data/engine-record.txt", "simant.engine",
              "tests/engines/simant/engine.cpp");
}

} // namespace

static const test::Suite kSuite("simant.engine", {{"play through", engineTest}});
