// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Artech as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, laid out as Wheel of
// Fortune 2003's, takes the data viewer through its pages, starts the game
// on it (its program a stand-in that can't run), and writes what
// happens into a record (counts, checksums: tests/support/record.h),
// compared with tests/engines/artech/data/engine-record.txt.
//
//   reluva-tests artech.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/artech/fixtures.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"
#include "tests/support/zip_writer.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::test::artech;

namespace {

// The headless System with a player: keys pressed at given times, and the
// sound pulled as the clock moves. It keeps a checksum of every screen shown
// and of the sound.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    test::Hash screens;
    int shown = 0;
    int64_t soundFrames = 0;
    int64_t soundPeak = 0;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        screens.bytes(s.pixels);
        shown++;
    }
    bool pollEvent(Event &ev) override {
        if (_next < inputs.size() && inputs[_next].at <= getMillis()) {
            ev = inputs[_next++].event;
            return true;
        }
        return false;
    }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        if (!_audio)
            return;
        _pending += int64_t(ms) * audioRate();
        const int frames = int(_pending / 1000);
        _pending %= 1000;
        std::vector<int16_t> buf(size_t(frames) * 2);
        _audio(buf.data(), frames);
        soundFrames += frames;
        for (int16_t v : buf)
            soundPeak = std::max<int64_t>(soundPeak, v < 0 ? -int64_t(v) : v);
    }
    Error startAudio(AudioCallback cb) override {
        _audio = std::move(cb);
        return Error::success();
    }
    void stopAudio() override { _audio = nullptr; }

private:
    size_t _next = 0;
    AudioCallback _audio;
    int64_t _pending = 0;
};

Event keyDown(int key) {
    Event e;
    e.type = EventType::kKeyDown;
    e.key = key;
    return e;
}

// A tenth of a second of a square wave, at 22,050 Hz.
std::vector<int16_t> tone() {
    std::vector<int16_t> out(2205);
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = int16_t((i / 25) % 2 ? 8000 : -8000);
    return out;
}

// The files the viewer reads: archives with a background, a sprite and a
// sound, and a few puzzles.
void makeInstall(const std::filesystem::path &dir) {
    test::writeFile(dir / "Wheel3.exe", test::toBytes("MZ"));
    test::writeFile(
        dir / "Data" / "wheel.dat",
        buildDat({{1, buildBmp(80, 60, 30, 60, 160)},
                  {3, buildUap(6, 4, 2, 100, 200, {{255, 220, 0, 255}, {96, 96, 96, 96}}, {1, 1, 2, 0, 0, 2, 1, 1})},
                  {8, buildWav(tone())},
                  {12, std::vector<uint8_t>(12)}}));
    test::writeFile(dir / "Data" / "menus.dat", buildDat({{3, buildUap(5, 2, 2, 0, 0, {{9, 9, 9, 0}}, {0, 0, 0, 0})}}));
    test::writeFile(dir / "Regular.bin",
                    buildPuzzles({{{"", "   ALUMINUM", "FOIL", ""}, 43, ""},
                                  {{"A WRAP FOR", "LEFTOVERS OR A", "FENCING SWORD", ""}, 19, "ALUMINUM/EPEE/*FOIL"}}));
}

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("artech");
    const MetaViewer *viewer = findViewer("artech");
    if (!engine || !viewer)
        return test::fail("artech or its viewer isn't registered");
    const std::filesystem::path empty = tmp / "empty";
    std::filesystem::create_directories(empty);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(empty).size()));

    // Recognised by its files' names, as a release not in the table.
    const std::filesystem::path install = tmp / "Wheel of Fortune 2003";
    makeInstall(install);
    const auto found = engine->detect(install);
    rec.add("detect.install", found.empty() ? "(none)" : found[0].gameId + " " + found[0].description);

    // The data viewer, page by page: pictures (a BMP, then the sprites),
    // sounds (one played), movies (none here) and puzzles.
    PlayingSystem sys;
    sys.inputs = {
        {100, keyDown(key::kDown)},   // wheel.dat's sprite
        {150, keyDown(key::kDown)},   // menus.dat's
        {200, keyDown(key::kTab)},    // sounds
        {250, keyDown(key::kSpace)},  // played
        {500, keyDown(key::kTab)},    // movies
        {550, keyDown(key::kTab)},    // puzzles
        {600, keyDown(key::kDown)},   // the one with a Bonus Question
        {650, keyDown(key::kEscape)}, // to reluva-viewer's list
    };
    const GameTarget target{"wof2003", "artech", "wof2003", "Wheel of Fortune 2003", install, tmp / "saves", {}, {}};
    const Error err = viewer->create(sys, target)->run();
    rec.add("run.result", err ? "error: " + err.message : std::string("ok"));
    rec.add("run.size", std::to_string(sys.width()) + "x" + std::to_string(sys.height()));
    rec.add("run.title", sys.title());
    rec.add("run.screens", std::to_string(sys.shown) + " " + sys.screens.hex());
    rec.add("run.sound", std::to_string(sys.soundFrames) + " frames, peak " + std::to_string(sys.soundPeak));

    // The game played: its program here is two bytes, so it stops at once,
    // and says why.
    PlayingSystem playing;
    const Error played = engine->create(playing, target)->run();
    rec.add("play.result", played ? "error: " + played.message : std::string("ok"));
    rec.add("play.size", std::to_string(playing.width()) + "x" + std::to_string(playing.height()));

    // Verify Game Files, on copies with the rest of what the game reads:
    // the Bonus Round's puzzles, Vanna's archive and a movie.
    const auto whole = [&](const std::string &name) {
        const std::filesystem::path copy = tmp / name;
        std::filesystem::copy(install, copy, std::filesystem::copy_options::recursive);
        test::writeFile(copy / "Bonus.bin", buildPuzzles({{{"", "ISLAND", "", ""}, 2, ""}}));
        test::writeFile(copy / "Data" / "Vanna.dat", buildDat({{8, buildWav(tone())}}));
        std::vector<uint8_t> movie = test::toBytes("RIFF");
        put32(movie, 4);
        for (const char c : std::string("AVI "))
            movie.push_back(uint8_t(c));
        test::writeFile(copy / "Video" / "artech.avi", movie);
        return copy;
    };
    // Discs Needed: an install has no movies; one movie isn't all.
    rec.add("discs.install", engine->missingParts("wof2003", install, {}));
    rec.add("discs.one-movie", engine->missingParts("wof2003", whole("movies"), {}));
    test::checkVerifyGameFiles("artech", "wof2003", whole("verify1"), "Data/Vanna.dat", "Data/menus.dat",
                               "Regular.bin");
    test::checkVerifyGameFiles("artech", "wof2003", whole("verify2"), "Bonus.bin", "Video/artech.avi",
                               "Data/wheel.dat");

    rec.check(RELUVA_SOURCE_DIR "/tests/engines/artech/data/engine-record.txt", "artech.engine",
              "tests/engines/artech/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("artech.engine",
                                        {
                                            {"the data viewer and the game on an install of its own",
                                             [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
