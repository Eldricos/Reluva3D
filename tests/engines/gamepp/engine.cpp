// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Game++ as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/gamepp/data/engine-record.txt.
//
//   reluva-tests gamepp.engine [--update]
//
// The engine can't play a game yet, so what's recorded is that it finds
// one and says so, and its data viewer, a page after another.

#include "audio/mixer.h"
#include "common/headless_system.h"
#include "common/md5.h"
#include "engines/registry.h"
#include "engines/viewer.h"
#include "engines/viewer_registry.h"

#include "tests/engines/gamepp/install.h"
#include "tests/engines/gamepp/made_up_data.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

// Types keys into the viewer, one a frame of an animation, and keeps what's shown.
class KeysSystem : public HeadlessSystem {
public:
    explicit KeysSystem(std::vector<uint32_t> keys) : _keys(std::move(keys)) {}

    /** The window's title and what's on the screen before each key. */
    std::vector<std::pair<std::string, std::string>> seen;
    int64_t loudest = 0;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        Md5 md5;
        md5.update(s.pixels.data(), s.pixels.size());
        _shown = md5.hexDigest();
    }
    bool pollEvent(Event &ev) override {
        if (_next >= _keys.size() || getMillis() < (_next + 1) * 35)
            return false;
        seen.emplace_back(title(), _shown);
        ev = Event();
        ev.type = EventType::kKeyDown;
        ev.key = _keys[_next++];
        return true;
    }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        std::vector<int16_t> out(size_t(ms) * size_t(audioRate()) / 1000 * 2);
        if (_audio)
            _audio(out.data(), int(out.size() / 2));
        for (const int16_t v : out)
            loudest = std::max<int64_t>(loudest, std::abs(int(v)));
    }
    Error startAudio(AudioCallback callback) override {
        _audio = std::move(callback);
        return Error::success();
    }
    void stopAudio() override { _audio = nullptr; }

private:
    std::vector<uint32_t> _keys;
    size_t _next = 0;
    std::string _shown;
    AudioCallback _audio;
};

std::string text(const test::Bytes &data) {
    return {data.begin(), data.end()};
}

// A file of every kind the viewer shows, in place of the install's archives.
void makeContents(const std::filesystem::path &dir) {
    const std::string models = "Subsystems/RE3D/Models/";
    const std::vector<uint8_t> main = test::makeRpk({
        {models + "77_Trooper.rto", text(test::makeModel({7, false, 1, 1}))},
        {models + "78_Captain.rto", text(test::makeModel({7, true}))},
        {models + "79_Broken.rto", "not a model"},
        {"Subsystems/RE3D/Animations/78_Walk.rta", text(test::makeAnimation())},
        {"Subsystems/RE3D/Textures/skin.bmp", text(test::makePicture())},
        {"Subsystems/RE3D/Textures/_0_plain.bmp", text(test::makePicture())},
        {"Terrain/M01/land.hmp", text(test::makeHeightMap())},
        {"Terrain/M01/land.gmp", text(test::makeGradeMap())},
        {"Terrain/M01/land.vmp", text(test::makeVisibleMap())},
        {"Terrain/M01/ways.foc", text(test::makePassabilityMap())},
        {"Fonts/plain.fnt", text(test::makeFont())},
        {"Texts/hello.gtx", text(test::makeText())},
        {"Sounds/tone.wav", text(test::makeSound())},
        {"Sides/enumset.pro", "Empire\r\n1\r\nRebels\r\n2\r\n"},
        {"Sides/info.pro", "enumID 1 1\r\n6\r\n"},
        {"Units/code.bin", text(test::makeScript(test::madeUpLines()))},
    });
    const std::vector<uint8_t> speech = test::makeRpk({{"Voice Lines/a.wav", text(test::makeSound())}});
    test::writeMadeUp(dir, {{gamepp::kMainArchive, text(main)}, {gamepp::kSpeechArchive, text(speech)}});
}

void viewerTest(const GameTarget &target, test::Record &rec) {
    const MetaViewer *viewer = findViewer("gamepp");
    if (!viewer)
        return test::fail("gamepp's viewer isn't registered");
    KeysSystem system({key::kRight, key::kTab, // the archives
                       'v',         'b',         ' ',       key::kRight, 'v',          key::kRight,
                       '/',         't',         'r',       'o',         key::kReturn, key::kTab, // models
                       'm',         'm',         'm',       'a',         key::kTab,               // the landscape
                       key::kTab,   key::kTab,   key::kTab,                 // textures, fonts, texts
                       ' ',         key::kRight, key::kTab,                 // sounds
                       'n',         key::kDown,  key::kTab, key::kEscape}); // the script
    CHECK(!viewer->create(system, target)->run());
    for (size_t i = 0; i < system.seen.size(); ++i)
        rec.add("viewer." + std::string(i < 10 ? "0" : "") + std::to_string(i),
                system.seen[i].second.substr(0, 16) + " " + system.seen[i].first);
    rec.add("viewer.loudest", system.loudest);
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("gamepp");
    if (!engine)
        return test::fail("gamepp isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeForceCommander(dir);
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (found.empty())
        return test::fail("the made-up install isn't recognised");

    GameTarget target;
    target.engineId = "gamepp";
    target.gameId = found[0].gameId;
    target.description = found[0].description;
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    const Error e = engine->create(system, target)->run();
    rec.add("run.ended", static_cast<int64_t>(!e));
    CHECK(e.message.find(target.description + " can't be played yet") != std::string::npos);
    makeContents(dir);
    viewerTest(target, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/gamepp/data/engine-record.txt", "gamepp.engine",
              "tests/engines/gamepp/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
