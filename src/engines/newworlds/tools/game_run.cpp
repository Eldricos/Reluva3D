// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's New Worlds command for the game's missions played headless
// with seeded input, as a regression check: game-run.

#include "devtools/tool.h"

#include "audio/mixer.h"
#include "common/events.h"
#include "common/headless_system.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game_files.h"
#include "engines/newworlds/translation.h"
#include "engines/newworlds/ui/game_folder.h"
#include "engines/newworlds/ui/mission.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;

constexpr int kRate = 22050;
constexpr int kWidth = 640;
constexpr int kHeight = 480;

uint64_t fnv(const void *data, size_t n, uint64_t h = 1469598103934665603ull) {
    const auto *p = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < n; ++i)
        h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

std::string hex(uint64_t v) {
    char buf[20];
    std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(v));
    return buf;
}

// The missions a run plays unless told others (-m), a few of each kind:
// each race's campaign, a joint mission and a bonus one.
const char *const kMissions[] = {"F1", "K2", "R8", "J1", "C4"};

// The game's missions (ui/mission.h, as the engine runs them from the front
// end's Play) driven headless, with a fixed clock and seeded input: each
// one's loading and briefing, play with its panels and Tricorder, then
// random keys, clicks, boxes and the quit box; then left. Every frame's
// screen, mixed sound and state (play, run, briefing, side, the cursor
// the system's pointer would show, which sounds play) is folded into one
// hash, printed at named points. The same build on the same game's files
// prints the same lines. No saves: the game has none.
int cmdGameRun(int argc, char **argv) {
    namespace nw = reluva::newworlds;
    int actions = 100;
    std::vector<std::string> only;
    std::filesystem::path shots;
    std::filesystem::path logFile;
    std::filesystem::path pack;
    int i = 2;
    for (; i + 1 < argc && argv[i][0] == '-'; i += 2) {
        const std::string o = argv[i];
        if (o == "-a")
            actions = std::max(0, std::atoi(argv[i + 1]));
        else if (o == "-m")
            only.push_back(argv[i + 1]);
        else if (o == "--shots")
            shots = nw::fs::fromUtf8(argv[i + 1]);
        else if (o == "--log")
            logFile = nw::fs::fromUtf8(argv[i + 1]);
        else if (o == "--translation")
            pack = nw::fs::fromUtf8(argv[i + 1]);
        else
            break;
    }
    if (argc - i != 1) {
        std::fprintf(stderr, "usage: reluva-tool newworlds game-run [-a actions] [-m mission]... [--shots folder] "
                             "[--log file] [--translation pack] <game folder>\n");
        return 2;
    }
    const std::filesystem::path game = nw::fs::fromUtf8(argv[i]);
    // A pack's tables written where the engine writes them without a
    // profile's folder, as the engine plays them.
    nw::GameFiles files(game);
    nw::TranslatedText translated;
    // (The hooks are the program's; they go before what they point at.)
    struct Unhook {
        ~Unhook() {
            nw::setFontLettering(nullptr);
            nw::setScriptWords({});
        }
    } unhook;
    if (!pack.empty()) {
        std::vector<std::string> told;
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "reluva-newworlds-game-run";
        if (reluva::Error err = nw::translateFiles(files, nullptr, pack, folder, translated, &told)) {
            std::fprintf(stderr, "%s: %s\n", argv[i], err.message.c_str());
            return 1;
        }
        for (const std::string &line : told)
            std::printf("%s\n", line.c_str());
        nw::setFontLettering([&translated](nw::GameFont &font) { nw::addPackLetters(font, translated); });
    }
    nw::Archives archives;
    if (reluva::Error err = nw::openArchives(files, archives)) {
        std::fprintf(stderr, "%s: %s\n", argv[i], err.message.c_str());
        return 1;
    }
    const std::vector<nw::Level> levels = nw::readLevels(files);
    if (levels.empty()) {
        std::fprintf(stderr, "no missions in %s's level.dat\n", argv[i]);
        return 1;
    }
    std::unique_ptr<std::ofstream> log;
    if (!logFile.empty())
        log = std::make_unique<std::ofstream>(logFile, std::ios::binary);
    if (!shots.empty())
        std::filesystem::create_directories(shots);

    reluva::HeadlessSystem sys;
    sys.delayMillis(1000);
    reluva::Surface screen;
    screen.create(kWidth, kHeight, reluva::PixelFormat::kRGBA32);
    reluva::audio::Mixer mixer(kRate);
    // As the engine makes it, without game.ini: every level counts as
    // reached, and nothing is written.
    nw::Mission mission(sys, screen, archives, levels, &mixer, files);
    mission.setFocusFreeze(false);
    mission.seed(7);

    uint64_t hash = fnv("game", 4);
    int frame = 0;
    int points = 0;
    std::vector<int16_t> sound;
    auto frameStep = [&](int ms) {
        sys.delayMillis(uint32_t(ms));
        const int n = kRate * ms / 1000;
        sound.assign(size_t(n) * 2, 0);
        mixer.mix(sound.data(), n);
        mission.update(sys.getMillis());
        using reluva::audio::SoundType;
        char line[128];
        std::snprintf(line, sizeof line, "%d %s %s p%d r%d b%d s%c c%d sp%d mu%d fx%d", frame++,
                      hex(fnv(screen.pixels.data(), screen.pixels.size())).c_str(),
                      hex(fnv(sound.data(), sound.size() * sizeof(int16_t))).c_str(), mission.inPlay(), mission.inRun(),
                      mission.inBriefing(), mission.side() ? mission.side() : '-', int(mission.cursorKind()),
                      mixer.isTypePlaying(SoundType::kSpeech), mixer.isTypePlaying(SoundType::kMusic),
                      mixer.isTypePlaying(SoundType::kEffects));
        hash = fnv(line, std::strlen(line), hash);
        if (log)
            *log << line << '\n';
    };
    auto frames = [&](int n, int ms = 33) {
        for (int k = 0; k < n; ++k)
            frameStep(ms);
    };
    auto point = [&](const std::string &name) {
        const std::string line = name + " " + std::to_string(frame) + " " + hex(hash);
        std::printf("%s\n", line.c_str());
        ++points;
        if (log)
            *log << "point " << line << '\n';
        if (shots.empty())
            return;
        std::string file = name;
        std::replace(file.begin(), file.end(), ' ', '-');
        std::ofstream out(shots / (file + ".ppm"), std::ios::binary);
        out << "P6\n" << screen.w << ' ' << screen.h << "\n255\n";
        for (size_t p = 0; p < screen.pixels.size(); p += 4)
            out.write(reinterpret_cast<const char *>(&screen.pixels[p]), 3);
    };
    // Events reach the missions only during a run: otherwise the engine
    // has the front end up.
    auto send = [&](reluva::Event ev) {
        if (!mission.inRun())
            return;
        nw::clampPointer(ev, screen);
        mission.handleEvent(ev);
    };
    auto keyEv = [&](uint32_t k, uint16_t mods = 0) {
        reluva::Event e;
        e.type = reluva::EventType::kKeyDown;
        e.key = k;
        e.mods = mods;
        send(e);
        e.type = reluva::EventType::kKeyUp;
        send(e);
    };
    auto mouse = [&](reluva::EventType t, int x, int y, reluva::MouseButton b = reluva::MouseButton::kNone,
                     int clicks = 0, uint16_t mods = 0) {
        reluva::Event e;
        e.type = t;
        e.mouseX = std::clamp(x, 0, kWidth - 1);
        e.mouseY = std::clamp(y, 0, kHeight - 1);
        e.button = b;
        e.clicks = clicks;
        e.mods = mods;
        send(e);
    };
    auto click = [&](int x, int y, reluva::MouseButton b = reluva::MouseButton::kLeft, int clicks = 1,
                     uint16_t mods = 0) {
        mouse(reluva::EventType::kMouseMove, x, y);
        mouse(reluva::EventType::kMouseDown, x, y, b, clicks, mods);
        mouse(reluva::EventType::kMouseUp, x, y, b, clicks, mods);
    };
    // Into play: the run started if there's none, its loading waited out
    // and its briefing's scenes passed with Return (Return on the last
    // starts play). False if play didn't come.
    auto toPlay = [&](const std::string &tag, char side) {
        if (!mission.inRun() && !mission.startRun(tag, side, false))
            return false;
        for (int k = 0; k < 4000 && mission.inRun() && !mission.inPlay(); ++k) {
            if (mission.inBriefing() && k % 5 == 0)
                keyEv(reluva::key::kReturn);
            frameStep(50);
        }
        return mission.inPlay();
    };

    std::mt19937 rng(12345);
    auto rnd = [&](int n) { return int(rng() % uint32_t(n)); };
    const std::vector<std::string> played =
        only.empty() ? std::vector<std::string>(std::begin(kMissions), std::end(kMissions)) : only;
    for (const std::string &name : played) {
        const bool listed = std::any_of(levels.begin(), levels.end(),
                                        [&](const nw::Level &l) { return l.shortName == name && !l.commentedOut; });
        const std::vector<char> sides = nw::missionSides(name);
        if (!listed || sides.empty()) {
            point(name + "-missing");
            continue;
        }
        // (A joint mission as its second side.)
        const char side = name[0] == 'J' && sides.size() > 1 ? sides[1] : sides[0];
        if (!mission.startRun(name, side, false)) {
            point(name + "-missing");
            continue;
        }
        // Its loading, then the briefing played a while, a few scenes
        // passed with Return.
        for (int k = 0; k < 2400 && mission.inRun() && !mission.inBriefing() && !mission.inPlay(); ++k)
            frameStep(50);
        for (int k = 0; k < 40; ++k)
            frameStep(100);
        point(name + "-briefing");
        for (int k = 0; k < 3; ++k) {
            keyEv(reluva::key::kReturn);
            frames(10, 50);
        }
        // Play, a while left to itself.
        toPlay(name, side);
        frames(30, 50);
        point(name + "-play");
        // The colony's details, its panels clicked about; the Tricorder.
        keyEv('c');
        frames(2);
        for (int k = 0; k < 30; ++k) {
            const int x = 470 + rnd(170);
            const int y = rnd(300);
            click(x, y);
            frames(1, 50);
        }
        point(name + "-panels");
        keyEv(reluva::key::kTab);
        frames(2);
        {
            const int x = 100 + rnd(440);
            const int y = 40 + rnd(400);
            click(x, y);
        }
        frames(2);
        point(name + "-tricorder");
        keyEv(reluva::key::kTab);
        frames(2);
        // The random part. A run left (the quit box answered YES, Escape
        // on its report) is started again.
        for (int a = 0; a < actions; ++a) {
            if (!mission.inPlay())
                toPlay(name, side);
            const int r = rnd(100);
            int x = 0;
            int y = 0;
            const int z = rnd(10);
            if (z < 4)
                x = 460 + rnd(180), y = rnd(480); // the panels
            else if (z < 6)
                x = 150 + rnd(300), y = 360 + rnd(120); // the bottom bar
            else if (z < 7)
                x = rnd(270), y = rnd(120); // the minimap
            else
                x = rnd(640), y = rnd(480);
            if (r < 25) {
                mouse(reluva::EventType::kMouseMove, x, y);
            } else if (r < 45) {
                const int ctrl = rnd(12);
                const int clicks = rnd(5);
                const int button = rnd(4);
                click(x, y, button ? reluva::MouseButton::kLeft : reluva::MouseButton::kRight, clicks ? 1 : 2,
                      ctrl ? 0 : reluva::keymod::kCtrl);
            } else if (r < 50) {
                // A box.
                const int x2 = x + rnd(200) - 100;
                const int y2 = y + rnd(200) - 100;
                mouse(reluva::EventType::kMouseMove, x, y);
                mouse(reluva::EventType::kMouseDown, x, y, reluva::MouseButton::kLeft, 1);
                frameStep(30);
                mouse(reluva::EventType::kMouseMove, x2, y2);
                frameStep(30);
                mouse(reluva::EventType::kMouseUp, x2, y2, reluva::MouseButton::kLeft, 1);
            } else if (r < 55) {
                // The playbook: the scouts, a double click, its column.
                keyEv(rnd(2) ? 'g' : 'a');
                const int gx = 100 + rnd(300);
                const int gy = 100 + rnd(250);
                click(gx, gy, reluva::MouseButton::kLeft, 1);
                mouse(reluva::EventType::kMouseDown, gx, gy, reluva::MouseButton::kLeft, 2);
                mouse(reluva::EventType::kMouseUp, gx, gy, reluva::MouseButton::kLeft, 2);
                frameStep(30);
                const int mx = 400 + rnd(140);
                const int my = 300 + rnd(180);
                mouse(reluva::EventType::kMouseMove, mx, my);
                frameStep(30);
                const int cx = 420 + rnd(110);
                const int cy = 320 + rnd(160);
                click(cx, cy);
            } else if (r < 96) {
                namespace key = reluva::key;
                static const uint32_t kKeys[] = {
                    'b',          'v',          'r',           'c',           'a',           'g',           's',
                    't',          'p',          '1',           '2',           '3',           '4',           '5',
                    '0',          '6',          '7',           '8',           '9',           key::kTab,     key::kSpace,
                    key::kHome,   'i',          'y',           'o',           key::kEscape,  'n',           key::kF1,
                    key::kF1 + 1, key::kF1 + 2, key::kKp0 + 4, key::kKp0 + 6, key::kKp0 + 8, key::kKp0 + 2, key::kUp,
                    key::kDown,   key::kLeft,   key::kRight,   'x',           'q',           'w',           'e',
                    'z',          '+',          '-',           key::kPageUp,  key::kPageDown};
                const uint32_t k = kKeys[rnd(int(std::size(kKeys)))];
                const int m = rnd(20);
                const uint16_t mods = m == 0   ? reluva::keymod::kShift
                                      : m == 1 ? reluva::keymod::kCtrl
                                      : m == 2 ? reluva::keymod::kAlt
                                               : 0;
                if (k == key::kEscape && rnd(3) == 0) {
                    // The quit box, answered: its YES or (mostly) NO
                    // clicked (324 x 100 in the screen's middle, YES's
                    // middle 112 across, NO's 212, both 73 down).
                    keyEv(k);
                    frameStep(30);
                    const int bx = (kWidth - 324) / 2 + (rnd(3) ? 212 : 112);
                    const int by = (kHeight - 100) / 2 + 73;
                    mouse(reluva::EventType::kMouseMove, bx, by);
                    mouse(reluva::EventType::kMouseDown, bx, by, reluva::MouseButton::kLeft, 1);
                    frameStep(30);
                    mouse(reluva::EventType::kMouseUp, bx, by, reluva::MouseButton::kLeft, 1);
                } else {
                    keyEv(k, mods);
                }
            } else {
                reluva::Event e;
                e.type = reluva::EventType::kMouseWheel;
                e.mouseX = x, e.mouseY = y;
                e.wheelY = rnd(2) ? 1 : -1;
                send(e);
            }
            const int stepMs = 20 + rnd(80);
            const int count = 1 + rnd(3);
            frames(count, stepMs);
            if (a == actions / 2)
                point(name + "-mid");
        }
        // Left: the quit box's YES, then Escape for its report.
        const int yesX = (kWidth - 324) / 2 + 112;
        const int yesY = (kHeight - 100) / 2 + 73;
        for (int tries = 0; mission.inRun() && tries < 20; ++tries) {
            if (mission.inPlay()) {
                if (!mission.quitAsked())
                    keyEv(reluva::key::kEscape);
                frames(1);
                mouse(reluva::EventType::kMouseMove, yesX, yesY);
                mouse(reluva::EventType::kMouseDown, yesX, yesY, reluva::MouseButton::kLeft, 1);
                mouse(reluva::EventType::kMouseUp, yesX, yesY, reluva::MouseButton::kLeft, 1);
            } else {
                keyEv(reluva::key::kEscape);
            }
            frames(2);
        }
        point(name + "-end " + std::to_string(mission.inPlay()) + std::to_string(mission.inRun()));
    }
    mission.deactivate();
    frames(1);
    point("done");
    std::printf("%d points, %d frames: %s\n", points, frame, hex(hash).c_str());
    return 0;
}

const Commands kCommands(
    "newworlds",
    {
        {"game-run", "[-a actions] [-m mission]... [--shots folder] [--log file] [--translation pack] <game folder>",
         "play missions headless with seeded input and print a hash of the frames, sound and "
         "state at named points",
         cmdGameRun},
    });

} // namespace
