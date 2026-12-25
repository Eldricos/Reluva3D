// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Test Drive command that runs the data viewer, as
// reluva-viewer does, on a System with no window whose clock moves only as
// it waits, so a run is the same on every machine. Used by the game-files
// test (tests/engines/testdrive/gamedata.cmake).

#include "common/headless_system.h"
#include "devtools/tool.h"
#include "engines/viewer_registry.h"
#include "image/image.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// Presses a key every quarter of a second, and keeps a checksum of the
// screens shown just before each; with a folder, writes those as PNGs.
class PressingSystem : public HeadlessSystem {
public:
    PressingSystem(std::vector<uint32_t> keys, std::filesystem::path shots)
        : _keys(std::move(keys)), _shots(std::move(shots)) {}

    bool pollEvent(Event &ev) override {
        constexpr uint64_t kEach = 250;
        if (getMillis() < (_next + 1) * kEach)
            return false;
        // Esc is the last key, and leaves: this is for a viewer that doesn't.
        if (_next == _keys.size()) {
            ev = Event{EventType::kReturnToLauncher};
            _stopped = true;
            return true;
        }
        keep();
        ev = Event{EventType::kKeyDown};
        ev.key = _keys[_next++];
        return true;
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _screen = screen;
    }

    unsigned long long checksum() const { return _hash; }
    size_t kept() const { return _next; }
    bool stopped() const { return _stopped; }

private:
    void keep() {
        for (const uint8_t byte : _screen.pixels)
            _hash = (_hash ^ byte) * 0x100000001b3ull; // FNV-1a
        if (_shots.empty())
            return;
        const std::vector<uint8_t> png = image::encodePng({_screen.w, _screen.h, _screen.pixels});
        char name[32];
        std::snprintf(name, sizeof name, "%03zu.png", _next);
        std::ofstream(_shots / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    }

    std::vector<uint32_t> _keys;
    std::filesystem::path _shots;
    size_t _next = 0;
    bool _stopped = false;
    Surface _screen;
    uint64_t _hash = 0xcbf29ce484222325ull;
};

int cmdViewerRun(int argc, char **argv) {
    const bool shots = argc == 5 && std::strcmp(argv[3], "-shots") == 0;
    if (argc != 3 && !shots) {
        std::fprintf(stderr, "usage: reluva-tool testdrive viewer-run <game folder> [-shots <folder>]\n");
        return 2;
    }
    const std::filesystem::path folder = shots ? argv[4] : "";
    if (shots) {
        std::error_code ec;
        std::filesystem::create_directories(folder, ec);
    }

    std::vector<uint32_t> keys;
    const auto press = [&keys](std::initializer_list<uint32_t> more) { keys.insert(keys.end(), more); };
    // Each file's first three pictures, then on to the cars.
    for (int file = 0; file < 18; ++file)
        press({key::kRight, key::kRight, key::kDown});
    press({key::kTab});
    // Each from inside, in gear with its needles up, and its page moving.
    press({key::kUp, key::kUp, key::kUp, key::kUp, key::kUp, key::kUp, 'g', 'g'});
    for (int car = 0; car < 5; ++car)
        press({'p', 'x', 'x', 'p', key::kRight});
    // The roads, some way along each; the tunes; the letters and colours, but
    // not the scores, which are the player's own; round, and out.
    press({key::kTab});
    for (int stage = 0; stage < 5; ++stage)
        press({key::kUp, key::kUp, key::kRight});
    press({key::kTab, key::kRight, key::kRight, key::kRight, key::kTab, key::kTab, key::kEscape});

    const MetaViewer *viewer = findViewer("testdrive");
    if (!viewer)
        return 1;
    PressingSystem system(keys, folder);
    const std::unique_ptr<Engine> run =
        viewer->create(system, GameTarget{"testdrive", "testdrive", "testdrive", "", argv[2], {}, {}, {}});
    if (const Error err = run->run()) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("%s: %dx%d, %zu screens kept, %016llx, left by %s\n", system.title().c_str(), system.width(),
                system.height(), system.kept(), system.checksum(), system.stopped() ? "nothing" : "Esc");
    return system.stopped() ? 1 : 0;
}

const Commands kCommands("testdrive",
                         {
                             {"viewer-run", "<game folder> [-shots <folder>]",
                              "run the data viewer headless: every page, then Esc; a checksum of the screens "
                              "shown at each key (-shots writes them as PNGs)",
                              cmdViewerRun},
                         });

} // namespace
