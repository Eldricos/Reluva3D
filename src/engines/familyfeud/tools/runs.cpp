// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Family Feud commands that run the whole of it with nobody at
// it, the same every time: the game, and its data viewer. They are the steps
// of the test with the game's own files (docs/engines/familyfeud/TESTING.md).

#include "common/headless_system.h"
#include "common/stream.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/familyfeud/game_data.h"
#include "engines/familyfeud/record_files.h"
#include "engines/familyfeud/tools/script.h"
#include "engines/familyfeud/tools/self_player.h"
#include "engines/familyfeud/ui/show.h"
#include "engines/viewer_registry.h"

#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using namespace reluva::familyfeud;

int failed(const reluva::Error &err) {
    std::fprintf(stderr, "%s\n", err.message.c_str());
    return 1;
}

int cmdGameRun(int argc, char **argv) {
    if (argc < 3 || argc > 5) {
        std::fprintf(stderr, "usage: reluva-tool familyfeud game-run <game folder> [<games> [<seed>]]\n");
        return 2;
    }
    const int games = argc > 3 ? std::atoi(argv[3]) : kRoundFiles * kSetsPerFile;
    const uint32_t seed = argc > 4 ? uint32_t(std::strtoul(argv[4], nullptr, 10)) : 1;
    GameData data;
    if (const reluva::Error err = data.open(argv[2]))
        return failed(err);
    // Not the folder's own champions and questions asked, which play changes.
    Records records;
    SelfPlayer player(data, records.asked, seed);
    for (uint32_t sitting = 0; player.games() < games; ++sitting) {
        const ShowOptions options{sitting % 4 != 3, sitting % 5 == 4};
        std::printf("sitting %u%s%s\n", sitting + 1, options.sound ? "" : ", without sound",
                    options.mono ? ", for a monochrome screen" : "");
        if (const reluva::Error err = Show(player, data, options, records, RecordFiles(argv[2], {})).run())
            return failed(err);
    }
    player.finish();
    printRecords(records);
    std::printf("%d games, %d with Fast Money: %d pictures\n", player.games(), player.fastMoneys(), player.pictures());
    return 0;
}

/** A System with nobody at it but for one key every frame, which prints each new screen's checksum. */
class PressingSystem : public reluva::HeadlessSystem {
public:
    explicit PressingSystem(std::vector<uint32_t> keys) : _keys(std::move(keys)) {}

    void updateScreen(const reluva::Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        const uint32_t sum = reluva::crc32(screen.pixels.data(), screen.pixels.size());
        std::printf("%s: %08x\n", title().c_str(), sum);
        screens.insert(sum);
    }
    bool pollEvent(reluva::Event &event) override {
        if (_next == size_t(frames()))
            return false;
        event = {};
        event.type = _next < _keys.size() ? reluva::EventType::kKeyDown : reluva::EventType::kQuit;
        event.key = _next < _keys.size() ? _keys[_next] : 0;
        ++_next;
        return true;
    }

    std::set<uint32_t> screens;

private:
    const std::vector<uint32_t> _keys;
    size_t _next = 0;
};

int cmdViewerRun(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool familyfeud viewer-run <game folder>\n");
        return 2;
    }
    GameData data;
    if (const reluva::Error err = data.open(argv[2]))
        return failed(err);
    const reluva::MetaViewer *viewer = reluva::findViewer("familyfeud");
    if (!viewer)
        return failed(reluva::Error::fail("this reluva-tool has no viewers"));

    // Each page's list gone through once, a page after another.
    std::vector<uint32_t> keys;
    const auto press = [&keys](size_t times, uint32_t key) { keys.insert(keys.end(), times, key); };
    press(data.allPictures().size() - 1, reluva::key::kRight);
    press(1, reluva::key::kTab);
    for (int file = 0; file < kRoundFiles + kFastMoneyFiles; ++file) {
        press(size_t(kSetsPerFile) * kQuestionsPerSet - 1, reluva::key::kDown);
        press(1, reluva::key::kRight);
    }
    press(1, reluva::key::kTab);
    press(1, reluva::key::kRight);
    press(1, reluva::key::kTab);
    press(size_t(TuneId::kCount) - 1, reluva::key::kDown);
    press(1, reluva::key::kTab);
    press(size_t(Message::kCount), reluva::key::kDown);
    press(1, reluva::key::kTab);
    press(1, reluva::key::kEscape);
    PressingSystem system(std::move(keys));
    reluva::GameTarget target;
    target.path = argv[2];
    if (const reluva::Error err = viewer->create(system, target)->run())
        return failed(err);
    std::printf("%d screens, %zu of them different\n", system.frames(), system.screens.size());
    return 0;
}

const Commands
    kCommands("familyfeud",
              {
                  {"game-run", "<game folder> [<games> [<seed>]]",
                   "play whole games with nobody at them, well and badly by turns, the same every time: each "
                   "picture's checksum, wait and tune; without a number, till every question has been asked",
                   cmdGameRun},
                  {"viewer-run", "<game folder>",
                   "go through every page of the data viewer without a window: each screen's checksum", cmdViewerRun},
              });

} // namespace
