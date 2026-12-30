// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command for running the game's own program in the x86
// interpreter (docs/engines/surfacethunder/systems/running.md).

#include "backends/networking/sockets/socket_net.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/com.h"
#include "engines/surfacethunder/host/game_process.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <deque>
#include <filesystem>
#include <set>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::surfacethunder;

// An address as module+offset, or a stand-in's name.
std::string where(GameProcess &game, uint32_t a) {
    if (const std::string *n = game.cpu().nativeName(a))
        return "[" + *n + "]";
    char buf[96];
    for (const auto *m : game.process().modules())
        if (a >= m->base && a < m->base + m->size) {
            std::snprintf(buf, sizeof buf, "%s+0x%x", m->name.c_str(), a - m->base);
            return buf;
        }
    std::snprintf(buf, sizeof buf, "0x%08x", a);
    return buf;
}

void saveFrame(const x86::DirectX::Frame &f, const std::filesystem::path &file) {
    image::Image picture;
    picture.w = f.width;
    picture.h = f.height;
    picture.rgba.resize(size_t(f.width) * size_t(f.height) * 4);
    for (size_t i = 0; i < f.pixels.size() && i * 4 + 3 < picture.rgba.size(); ++i) {
        const uint32_t argb = f.pixels[i];
        picture.rgba[i * 4] = uint8_t(argb >> 16);
        picture.rgba[i * 4 + 1] = uint8_t(argb >> 8);
        picture.rgba[i * 4 + 2] = uint8_t(argb);
        picture.rgba[i * 4 + 3] = 255;
    }
    writeFile(file, image::encodeTga(picture));
}

// Loads binkw32.dll and Battleship2.exe, runs the DLL's start-up and the
// program, and says how far they got: what nothing stands in for, the
// stand-ins called, the frames shown, and where a failure happened.
int cmdRun(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool surfacethunder run <game folder> [-log] [-log-from frame] [-files] [-lookups] [-limit instructions] "
            "[-calls count] [-memory MB] [-save folder] [-shots folder] [-every frames] [-shots-from frame] "
            "[-click|-press|-release|-move frame@x,y]... [-key frame@key,frames]... [-pad frame@x,y,buttons,frames]... [-dump frame@address,size,file]... [-watch frame@address,size[,frames]]... [-sail|-sail-back frame@x,z[,wait|,hwait|,t]/x,z...] [-aim|-aim-ships|-aim-docks from,to]... [-fire-fleet from,to,slot[,turned]]... [-fixed-clock instructions-per-ms] "
            "[-until frame] [-limit-from frame@instructions] [-one-draw-thread] [-net] [-join host[:port]] [-fleets] [-output file] [-hold frame@file:text]... [-until-sunk] [-args \"...\"]\n");
        return 2;
    }
    // -output: what's printed goes to a file, for two copies run at once,
    // each with its own (the game-files test's network step).
    for (int a = 3; a + 1 < argc; ++a)
        if (std::string(argv[a]) == "-output" && !std::freopen(argv[a + 1], "w", stdout)) {
            std::fprintf(stderr, "can't write %s\n", argv[a + 1]);
            return 1;
        }
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    bool log = false;
    uint64_t logFrom = 0; // -log-from: the stand-ins called, from a frame
    bool files = false;
    bool lookups = false;
    uint64_t limit = 4000000000ull;
    // -limit-from: from a frame, so many instructions more, to see where
    // a program that has stopped showing frames is.
    uint64_t limitFrame = 0;
    uint64_t limitMore = 0;
    size_t callCount = 40;
    uint32_t memoryMb = 256;
    std::string saveDir;
    std::string shotsDir;
    std::string arguments;
    uint64_t every = 25;
    uint64_t shotsFrom = 0; // -shots-from: no frames saved before this one
    uint64_t untilFrame = 0;
    // -fixed-clock: the program's milliseconds are the instructions run over
    // this many, and each wait with every thread idle one more, and its
    // date follows them, so the random numbers it seeds from either, and
    // so a run, repeat.
    uint64_t instructionsPerMs = 0;
    // -one-draw-thread: the 3D drawn on the program's own thread
    // (DirectX::DrawThreads::kOne), for runs to compare.
    bool oneDrawThread = false;
    // -net: DirectPlay's TCP/IP over this machine's network; -join: and
    // sessions looked for at that host too.
    bool network = false;
    std::string join;
    bool fleets = false; // -fleets: each Classic fleet's ships, and their cells hit, at the end
    // -hold: at a frame, the program held until a file holds a text: for two
    // copies run at once, one waiting on what the other has printed (-output).
    struct Hold {
        uint64_t frame;
        std::filesystem::path file;
        std::string text;
    };
    std::vector<Hold> holds;
    bool holdFailed = false;
    // -until-sunk: the run ends a little after a player's fleet is all hit,
    // the results shown; -until still ends it at the latest.
    bool untilSunk = false;
    // What the mouse does at a frame: a click (pressed, let go at the
    // next), the left button pressed or let go, or only a move there.
    enum class MouseAct { kClick, kPress, kRelease, kMove };
    struct Click {
        uint64_t frame;
        int x;
        int y;
        MouseAct act;
    };
    std::vector<Click> clicks;
    struct KeyPress {
        uint64_t frame;
        uint64_t frames;
        uint32_t vk;
        uint32_t scan;
        std::string name;
        // Let go when its frames have been shown or, as some of the game's
        // loops wait for keys to be let go drawing nothing, when as long as
        // they'd take at 30 a second has passed.
        bool held = false;
        uint64_t letGoAt = 0; // in nowMs()
    };
    std::vector<KeyPress> keys;
    struct PadPress {
        uint64_t frame;
        uint64_t frames;
        float x;
        float y;
        unsigned buttons;
    };
    std::vector<PadPress> pads;
    // -dump: the process's memory from an address, written to a file when a
    // frame is shown, to find what the game keeps where.
    struct Dump {
        uint64_t frame;
        uint32_t address;
        uint32_t size;
        std::string file;
    };
    std::vector<Dump> dumps;
    // -watch: each store into a range, the value and the instruction that
    // made it, for some frames from one (instructions run one at a time
    // while it's on, so slowly).
    struct Watch {
        uint64_t frame;
        uint64_t frames;
        uint32_t address;
        uint32_t size;
    };
    std::vector<Watch> watches;
    // -sail: from a frame, steers the player's ship (Arcade) through points
    // on the water by holding Left or Right, reading where it is each frame.
    struct Point {
        float x;
        float z;
        int wait;  // x,z,frames: stopped there so many frames, then on at full speed
        bool hold; // x,z,hframes: as wait, but stopped dead and holding its heading
        bool pad;  // x,z,t: a teleporter, reached too when the ship jumps away
    };
    // Each -sail is a leg; a leg takes over at its frame, the one before done or not.
    // A -sail-back leg backs the ship through its points, steering the
    // stern: the camera, behind the bow, then faces away from them.
    struct Leg {
        uint64_t frame;
        std::vector<Point> points;
        bool back = false;
    };
    std::vector<Leg> legs;
    size_t legAt = 0;
    size_t sailNext = 0;
    float sailLastX = 0;
    float sailLastZ = 0;
    // A point's wait: Down held 6 frames (each takes 2000 off the throttle,
    // 12500 full), then after the wait Up 7 frames.
    uint64_t waitDownAt = 0;
    uint64_t waitEnd = 0;
    uint64_t waitUpAt = 0;
    // A hold's Down is let go once the throttle (+0x19c of the ship) is 500
    // or less, whatever full is: 6 frames of Down from 10000 run it astern,
    // and from 12500 the frame after 500 reads -1500.
    bool waitHold = false;
    // And Up held while it is under -1500: a turbo crate pins the throttle
    // at 23000 to 25000 whatever Down does, then drops it to -8571 when it
    // runs out. Each frame moves it 2000, so it settles between the two.
    bool waitHoldUp = false;
    // A hold that ends its leg, before a -sail-back leg, goes on astern.
    bool waitAstern = false;
    int sailTurn = 0; // -1 Left held, 1 Right, 0 neither
    // -aim: between two frames, fires whichever of the ship's sides would
    // reach a live target (Arcade): A to port and D to starboard, where the
    // shells fall 8 off, W ahead and S astern, 6 off (ShipData.ini's
    // SideFireRadius and FrontBackFireRadius).
    struct AimSpan {
        uint64_t from;
        uint64_t to;
        bool ships;     // -aim-ships: at ships and submarines as well
        bool buildings; // -aim-docks: and at docks, shipyards and other buildings
    };
    std::vector<AimSpan> aims;
    // -fire-fleet: between two frames, Classic's upper grid clicked at a
    // player slot's ships, read from its fleet's records (running.md), for
    // a network game whose fleets are placed by each copy's own clock.
    struct FireSpan {
        uint64_t from;
        uint64_t to;
        uint32_t slot; // 0 to 3
        bool turned;   // this copy draws the grid turned half round, as a joiner's does
    };
    std::vector<FireSpan> fires;
    std::vector<int> fireCells; // as last read, printed when they change
    // The button goes up by the clock, as -key's keys do: the winning shot
    // waits for every input to be up (0x411954) and draws no frame till then.
    uint64_t firePressAt = 0;   // a frame
    uint64_t fireWaitUntil = 0; // a frame: none pressed before it, the last one's shot under way
    int fireSteady = 0;         // frames the cell meant has been under the cursor, on this copy's turn
    uint64_t fireLetGoAt = 0;   // in nowMs()
    int fireX = 0;
    int fireY = 0;
    uint64_t aimPressed[4] = {}; // the frame each of A, D, W and S went down, 0 while up
    // -aim-docks lets its keys go by the clock too, as -key does: a hit can
    // win the mission, and the game then draws no frame until every key is up.
    uint64_t aimLetGoAt[4] = {}; // in nowMs()
    auto keyNamed = [](const std::string &n) -> uint32_t {
        static const std::map<std::string, uint32_t> kNames = {
            {"up", key::kUp},        {"down", key::kDown},     {"left", key::kLeft},     {"right", key::kRight},
            {"space", key::kSpace},  {"return", key::kReturn}, {"escape", key::kEscape}, {"alt", key::kLAlt},
            {"shift", key::kLShift}, {"ctrl", key::kLCtrl}};
        if (const auto it = kNames.find(n); it != kNames.end())
            return it->second;
        if (n.size() >= 2 && n[0] == 'f') {
            const int f = std::atoi(n.c_str() + 1);
            if (f >= 1 && f <= 12)
                return key::kF1 + uint32_t(f - 1);
        }
        return n.size() == 1 ? uint32_t(uint8_t(n[0])) : 0;
    };
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-log") {
            log = true;
        } else if (arg == "-log-from" && a + 1 < argc) {
            logFrom = std::strtoull(argv[++a], nullptr, 0);
        } else if (arg == "-files") {
            files = true;
        } else if (arg == "-lookups") {
            lookups = true;
        } else if (arg == "-limit-from" && a + 1 < argc) {
            unsigned long long frame = 0;
            unsigned long long more = 0;
            if (std::sscanf(argv[++a], "%llu@%llu", &frame, &more) == 2) {
                limitFrame = frame;
                limitMore = more;
            }
        } else if (arg == "-limit" && a + 1 < argc) {
            limit = std::strtoull(argv[++a], nullptr, 0);
        } else if (arg == "-calls" && a + 1 < argc) {
            callCount = size_t(std::max(1, std::atoi(argv[++a])));
        } else if (arg == "-memory" && a + 1 < argc) {
            memoryMb = uint32_t(std::atoi(argv[++a]));
        } else if (arg == "-save" && a + 1 < argc) {
            saveDir = argv[++a];
        } else if (arg == "-shots" && a + 1 < argc) {
            shotsDir = argv[++a];
        } else if (arg == "-shots-from" && a + 1 < argc) {
            shotsFrom = std::strtoull(argv[++a], nullptr, 0);
        } else if (arg == "-every" && a + 1 < argc) {
            every = std::max<uint64_t>(1, std::strtoull(argv[++a], nullptr, 0));
        } else if (arg == "-fixed-clock" && a + 1 < argc) {
            instructionsPerMs = std::max<uint64_t>(1, std::strtoull(argv[++a], nullptr, 0));
        } else if (arg == "-one-draw-thread") {
            oneDrawThread = true;
        } else if (arg == "-output" && a + 1 < argc) {
            ++a; // taken above
        } else if (arg == "-hold" && a + 1 < argc) {
            const std::string spec = argv[++a];
            const size_t at = spec.find('@');
            const size_t colon = spec.find(':', at == std::string::npos ? 0 : at + 2); // past a drive's colon
            if (at == std::string::npos || colon == std::string::npos) {
                std::fprintf(stderr, "-hold wants frame@file:text, not %s\n", spec.c_str());
                return 2;
            }
            holds.push_back(
                {std::strtoull(spec.c_str(), nullptr, 0), spec.substr(at + 1, colon - at - 1), spec.substr(colon + 1)});
        } else if (arg == "-until-sunk") {
            untilSunk = true;
        } else if (arg == "-fleets") {
            fleets = true;
        } else if (arg == "-net") {
            network = true;
        } else if (arg == "-join" && a + 1 < argc) {
            join = argv[++a];
            network = true;
        } else if (arg == "-until" && a + 1 < argc) {
            untilFrame = std::strtoull(argv[++a], nullptr, 0);
        } else if (arg == "-args" && a + 1 < argc) {
            arguments = argv[++a];
        } else if ((arg == "-click" || arg == "-press" || arg == "-release" || arg == "-move") && a + 1 < argc) {
            Click k{};
            k.act = arg == "-click"   ? MouseAct::kClick
                    : arg == "-press" ? MouseAct::kPress
                    : arg == "-move"  ? MouseAct::kMove
                                      : MouseAct::kRelease;
            unsigned long long frame = 0;
            if (std::sscanf(argv[++a], "%llu@%d,%d", &frame, &k.x, &k.y) == 3) {
                k.frame = frame;
                clicks.push_back(k);
            }
        } else if (arg == "-dump" && a + 1 < argc) {
            unsigned long long frame = 0;
            unsigned address = 0;
            unsigned size = 0;
            char file[512] = {};
            if (std::sscanf(argv[++a], "%llu@%x,%x,%511s", &frame, &address, &size, file) == 4)
                dumps.push_back({frame, address, size, file});
        } else if ((arg == "-sail" || arg == "-sail-back") && a + 1 < argc) {
            // frame@x,z[,wait]/x,z/...
            const char *p = argv[++a];
            unsigned long long frame = 0;
            int used = 0;
            if (std::sscanf(p, "%llu@%n", &frame, &used) == 1) {
                Leg &leg = legs.emplace_back(Leg{frame, {}, arg == "-sail-back"});
                p += used;
                Point pt{};
                while (std::sscanf(p, "%f,%f%n", &pt.x, &pt.z, &used) == 2) {
                    p += used;
                    pt.wait = 0;
                    pt.hold = false;
                    pt.pad = false;
                    if (p[0] == ',' && p[1] == 't') {
                        p += 2;
                        pt.pad = true;
                    } else if (*p == ',' && std::sscanf(p, ",h%d%n", &pt.wait, &used) == 1) {
                        p += used;
                        pt.hold = true;
                    } else if (*p == ',' && std::sscanf(p, ",%d%n", &pt.wait, &used) == 1) {
                        p += used;
                    }
                    leg.points.push_back(pt);
                    if (*p != '/')
                        break;
                    ++p;
                }
            }
        } else if ((arg == "-aim" || arg == "-aim-ships" || arg == "-aim-docks") && a + 1 < argc) {
            unsigned long long from = 0;
            unsigned long long to = 0;
            if (std::sscanf(argv[++a], "%llu,%llu", &from, &to) == 2)
                aims.push_back({from, to, arg != "-aim", arg == "-aim-docks"});
        } else if (arg == "-fire-fleet" && a + 1 < argc) {
            unsigned long long from = 0;
            unsigned long long to = 0;
            unsigned slot = 0;
            unsigned turned = 0;
            if (std::sscanf(argv[++a], "%llu,%llu,%u,%u", &from, &to, &slot, &turned) >= 3 && slot < 4)
                fires.push_back({from, to, slot, turned != 0});
        } else if (arg == "-watch" && a + 1 < argc) {
            unsigned long long frame = 0;
            unsigned address = 0;
            unsigned size = 0;
            unsigned long long count = 1;
            if (std::sscanf(argv[++a], "%llu@%x,%x,%llu", &frame, &address, &size, &count) >= 3)
                watches.push_back({frame, std::max<uint64_t>(1, count), address, size});
        } else if (arg == "-pad" && a + 1 < argc) {
            // A gamepad's left stick (-1 to 1, +y down) and buttons
            // (GamepadButton's bits) from a frame, for some frames.
            PadPress k{};
            unsigned long long frame = 0;
            unsigned long long count = 1;
            if (std::sscanf(argv[++a], "%llu@%f,%f,%x,%llu", &frame, &k.x, &k.y, &k.buttons, &count) >= 4) {
                k.frame = frame;
                k.frames = std::max<uint64_t>(1, count);
                pads.push_back(k);
            }
        } else if (arg == "-key" && a + 1 < argc) {
            unsigned long long frame = 0;
            unsigned long long count = 1;
            char name[16] = {};
            if (std::sscanf(argv[++a], "%llu@%15[^,],%llu", &frame, name, &count) >= 2) {
                KeyPress k{frame, std::max<uint64_t>(1, count), 0, 0, name};
                if (x86::windowsKey(keyNamed(name), k.vk, k.scan))
                    keys.push_back(k);
                else
                    std::fprintf(stderr, "-key: no key %s\n", name);
            }
        }
    }

    GameProcess game(argv[2], saveDir, memoryMb);
    if (!arguments.empty())
        game.setArguments(arguments);
    // With -pad, a gamepad is plugged in from the start, as the game looks
    // for joysticks only as it starts.
    GamepadState pad;
    pad.name = "Gamepad";
    if (!pads.empty()) {
        const x86::Joysticks::Device device = x86::Joysticks::fromGamepad(pad);
        game.directInput().connectJoystick(0, &device);
    }
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    cpu.setInstructionLimit(limit);
    process.output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };
    if (files)
        process.fileOpened = [](const std::string &path, bool found) {
            std::printf("[file] %s%s\n", path.c_str(), found ? "" : "  (not found)");
        };
    // Each name the program first looks for in its archives, as it enters
    // the lookup by ending (0x451b40): what -files can't show, the archives
    // being opened once, whole. Watching every jump turns the Jit off.
    std::set<std::string> lookedUp;
    if (lookups)
        cpu.transferTrace = [&lookedUp](x86::Cpu &c, uint32_t) {
            if (c.eip != 0x451b40)
                return;
            std::string name;
            for (uint32_t at = c.arg(0); name.size() < 260; ++at) {
                const uint8_t ch = c.read8(at);
                if (!ch)
                    break;
                name += char(ch);
            }
            if (lookedUp.insert(name).second)
                std::printf("[lookup] %s\n", name.c_str());
        };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("[message box] %s: %s\n", caption.c_str(), text.c_str());
    };
    if (!shotsDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(shotsDir, ec);
    }
    std::atomic<uint64_t> idleMs{0};
    if (instructionsPerMs) {
        process.milliseconds = [&cpu, &idleMs, instructionsPerMs] {
            return uint32_t(cpu.executed() / instructionsPerMs + idleMs);
        };
        process.idleTick = [&idleMs] { ++idleMs; };
        // The date too, as the game seeds its random numbers from it
        // (0x435e60): noon on 1 June 2000, UTC, on by the same clock.
        process.wallClock = [&process] { return int64_t(959860800) + process.milliseconds() / 1000; };
    }
    const auto started = std::chrono::steady_clock::now();
    auto nowMs = [&]() -> uint64_t {
        if (process.milliseconds)
            return process.milliseconds();
        return uint64_t(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    };
    uint64_t frames = 0;
    auto letGo = [&](KeyPress &k) {
        process.key(k.vk, k.scan, false);
        k.held = false;
        std::printf("[key] %s up, frame %llu\n", k.name.c_str(), static_cast<unsigned long long>(frames));
    };
    // The player's object in the game's table (0xc104e8): x at +0x1c, z at
    // +0x20, heading in degrees at +0x34, 0 along +x and growing to the left.
    // Which entry it is the game keeps at 0xbb41e8: the first in the first
    // two missions, not in the third.
    auto playerObject = [&] {
        constexpr uint32_t kTable = 0xc104e8;
        constexpr uint32_t kEntry = 0x2f0;
        uint32_t player = cpu.read32(0xbb41e8);
        if (player < kTable || (player - kTable) % kEntry != 0 || player - kTable >= 256 * kEntry)
            player = kTable;
        return player;
    };
    auto sail = [&] {
        const uint32_t player = playerObject();
        const float x = std::bit_cast<float>(cpu.read32(player + 0x1c));
        const float z = std::bit_cast<float>(cpu.read32(player + 0x20));
        const float heading = std::bit_cast<float>(cpu.read32(player + 0x34));
        const std::vector<Point> &course = legs[legAt].points;
        // A teleporter moves the ship on before it is within reach of the pad.
        const bool jumped = std::hypot(x - sailLastX, z - sailLastZ) > 10;
        sailLastX = x;
        sailLastZ = z;
        while (sailNext < course.size() && (std::hypot(course[sailNext].x - x, course[sailNext].z - z) < 2.5f ||
                                            (course[sailNext].pad && jumped))) {
            std::printf("[sail] at %.1f,%.1f, frame %llu\n", course[sailNext].x, course[sailNext].z,
                        static_cast<unsigned long long>(frames));
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (course[sailNext].wait > 0 && !waitEnd && x86::windowsKey(key::kDown, vk, scan)) {
                process.key(vk, scan, true);
                waitDownAt = frames;
                waitEnd = frames + static_cast<uint64_t>(course[sailNext].wait);
                waitHold = course[sailNext].hold;
                waitAstern =
                    waitHold && sailNext + 1 == course.size() && legAt + 1 < legs.size() && legs[legAt + 1].back;
            }
            ++sailNext;
        }
        int turn = 0;
        if (sailNext < course.size() && !(waitHold && waitEnd)) {
            const float want = std::atan2(course[sailNext].z - z, course[sailNext].x - x) * 57.29578f;
            // Under way astern the game turns the bow the other way.
            const bool back = legs[legAt].back;
            const float off = std::remainder(want - heading + (back ? 180.0f : 0.0f), 360.0f);
            turn = off > 4 ? -1 : off < -4 ? 1 : 0;
            if (back)
                turn = -turn;
        }
        if (turn != sailTurn) {
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (sailTurn && x86::windowsKey(sailTurn < 0 ? key::kLeft : key::kRight, vk, scan))
                process.key(vk, scan, false);
            if (turn && x86::windowsKey(turn < 0 ? key::kLeft : key::kRight, vk, scan))
                process.key(vk, scan, true);
            sailTurn = turn;
        }
        if (sailNext == course.size()) {
            ++legAt;
            sailNext = 0;
        }
    };
    // Targets are the second table's entries (0xc3f4e8, 0x100 each: flags at
    // +0, x and z at +0x1c, health at +0x4c): those flagged 0x1000, turrets,
    // towers and radars, less those also flagged 0x4000, crates, mines and
    // flags. And the first table's ships and submarines: flagged 1 but not
    // 0x800000, which every iceberg, gate, building and aircraft has, nor 2,
    // which triggers have. With -aim-docks, buildings too. A shell hits the
    // first thing along its flight, so a target is in reach within 2 of the
    // line out to where the shells fall.
    static constexpr const char *kAimKeys[4] = {"a", "d", "w", "s"};
    auto waitKeys = [&] {
        uint32_t vk = 0;
        uint32_t scan = 0;
        const float throttle = std::bit_cast<float>(cpu.read32(playerObject() + 0x19c));
        const bool stopped = waitHold ? throttle <= 500 : frames >= waitDownAt + 6;
        if (waitDownAt && stopped && x86::windowsKey(key::kDown, vk, scan)) {
            process.key(vk, scan, false);
            waitDownAt = 0;
        }
        const bool astern = waitHold && waitEnd && frames < waitEnd && !waitDownAt && throttle < -1500;
        if (astern != waitHoldUp && x86::windowsKey(key::kUp, vk, scan)) {
            process.key(vk, scan, astern);
            waitHoldUp = astern;
        }
        if (waitHold && waitEnd && frames >= waitEnd && waitDownAt && x86::windowsKey(key::kDown, vk, scan)) {
            process.key(vk, scan, false);
            waitDownAt = 0;
        }
        const uint32_t on = waitAstern ? key::kDown : key::kUp;
        if (waitEnd && frames >= waitEnd && x86::windowsKey(on, vk, scan)) {
            process.key(vk, scan, true);
            waitUpAt = frames;
            waitEnd = 0;
        }
        if (waitUpAt && frames >= waitUpAt + 7 && x86::windowsKey(on, vk, scan)) {
            process.key(vk, scan, false);
            waitUpAt = 0;
        }
    };
    auto aimLetGo = [&] {
        for (int k = 0; k < 4; ++k) {
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (aimPressed[k] && frames >= aimPressed[k] + 2 && x86::windowsKey(keyNamed(kAimKeys[k]), vk, scan)) {
                process.key(vk, scan, false);
                aimPressed[k] = 0;
                aimLetGoAt[k] = 0;
            }
        }
    };
    // The cells of a slot's ships, numbered from the grid's top left as the
    // host draws it, row by row. A slot is 0xdc4 bytes from 0xc70060; its
    // ten records start 0xf4 bytes before its name, at +0x860.
    // A slot's ships' cells, and which of them are hit (each ship's first
    // record's +8, a bit for each cell from its first).
    auto fleetCells = [&](uint32_t slot, std::vector<bool> *hit = nullptr) {
        static constexpr int kLength[5] = {5, 4, 3, 3, 2}; // as listed at 0x475850
        static constexpr int kColumn[4] = {0, 1, 0, -1};
        static constexpr int kRow[4] = {1, 0, -1, 0}; // rows counted up from the bottom
        const uint32_t records = 0xc70060 + slot * 0xdc4 + 0x860 - 0xf4;
        std::vector<int> cells;
        for (uint32_t ship = 0; ship < 5; ++ship) {
            const uint32_t first = records + ship * 48;
            const int column = int(cpu.read32(first + 16));
            const int row = int(cpu.read32(first + 20));
            const uint32_t heading = cpu.read32(first + 24 + 16) & 3;
            const uint32_t hits = cpu.read32(first + 8);
            for (int i = 0; i < kLength[ship]; ++i) {
                const int c = column + kColumn[heading] * i;
                const int r = row + kRow[heading] * i;
                if (c >= 0 && c < 10 && r >= 0 && r < 10) {
                    cells.push_back((9 - r) * 10 + c);
                    if (hit)
                        hit->push_back(hits >> i & 1);
                }
            }
        }
        return cells;
    };
    // Where a cell of the upper grid is drawn: rows measured on the board,
    // its edges between them, as the game-files test's shots() places them.
    auto upperCell = [](int cell) {
        static constexpr double kRows[11] = {44.0, 56.0, 68.0, 81.2, 95.2, 108.0, 122.8, 137.2, 152.0, 168.0, 186.0};
        const int r = cell / 10;
        const int c = cell % 10;
        const double y = (kRows[r] + kRows[r + 1]) / 2;
        const double t = (y - 44.0) / (184.0 - 44.0);
        const double left = 230 + (210 - 230) * t;
        const double right = 410 + (430 - 410) * t;
        return std::pair<int, int>{int(std::lround(left + (right - left) * (c + 0.5) / 10)), int(std::lround(y))};
    };
    auto fire = [&](const FireSpan &span) {
        std::vector<bool> hit;
        const std::vector<int> cells = fleetCells(span.slot, &hit);
        if (cells != fireCells) {
            fireCells = cells;
            std::printf("[fire] slot %u's cells:", span.slot);
            for (int cell : cells)
                std::printf(" %d", cell);
            std::printf(", frame %llu\n", static_cast<unsigned long long>(frames));
        }
        if (frames < fireWaitUntil)
            return;
        // The first not hit yet, so a run hits the same cells whenever the
        // turns come.
        const auto next = std::find(hit.begin(), hit.end(), false);
        if (next == hit.end())
            return;
        const int cell = cells[size_t(next - hit.begin())];
        const auto [x, y] = upperCell(span.turned ? 99 - cell : cell);
        if (x != fireX || y != fireY) {
            clicks.push_back({frames + 1, x, y, MouseAct::kMove});
            fireX = x;
            fireY = y;
            fireSteady = 0;
            return;
        }
        // Pressed on this copy's turn (0xc70024 its slot), waiting for a shot
        // (0xc70048 1), once the cell under the cursor (0xc70000 its column,
        // 0xc70004 its row from the bottom) has been the one meant for five
        // frames: the view swings onto the grid as each turn starts, and a
        // press while it moves fires at another cell.
        const uint32_t mine = 0xc70060 + cpu.read32(0xc6fd4c) * 0xdc4;
        const bool ready = cpu.read32(0xc70024) == mine && cpu.read32(0xc70048) == 1 &&
                           int(cpu.read32(0xc70000)) == cell % 10 && int(cpu.read32(0xc70004)) == 9 - cell / 10;
        fireSteady = ready ? fireSteady + 1 : 0;
        if (fireSteady < 5)
            return;
        clicks.push_back({frames + 1, x, y, MouseAct::kPress});
        firePressAt = frames + 1;
        fireWaitUntil = frames + 30;
        fireSteady = 0;
    };
    auto aim = [&](bool ships, bool buildings) {
        static constexpr float kTurn[4] = {90, -90, 0, 180};
        static constexpr float kReach[4] = {8.5f, 8.5f, 6.5f, 6.5f};
        const uint32_t player = playerObject();
        const float x = std::bit_cast<float>(cpu.read32(player + 0x1c));
        const float z = std::bit_cast<float>(cpu.read32(player + 0x20));
        const float heading = std::bit_cast<float>(cpu.read32(player + 0x34));
        // Pressed in one frame, the four keys fire only ahead and astern, so
        // -aim-docks presses one at a time, the sides first.
        bool held = buildings && (aimPressed[0] || aimPressed[1] || aimPressed[2] || aimPressed[3]);
        for (int k = 0; k < 4 && !held; ++k) {
            if (aimPressed[k] || frames % 3 != 0)
                continue;
            // Broadsides leave about 20 degrees ahead of square (velocity
            // read from the shells at 0xbf2ce8 +0xc4), which -aim-docks aims by.
            const float turn = buildings && k < 2 ? kTurn[k] * 70 / 90 : kTurn[k];
            const float angle = (heading + turn) / 57.29578f;
            const float ax = std::cos(angle);
            const float az = std::sin(angle);
            bool reach = false;
            auto inReach = [&](uint32_t e) {
                if (std::bit_cast<float>(cpu.read32(e + 0x4c)) <= 0)
                    return false;
                const float dx = std::bit_cast<float>(cpu.read32(e + 0x1c)) - x;
                const float dz = std::bit_cast<float>(cpu.read32(e + 0x20)) - z;
                const float along = dx * ax + dz * az;
                return along > 1 && along < kReach[k] && std::fabs(dz * ax - dx * az) < 2;
            };
            for (uint32_t e = 0xc3f4e8; e < 0xc3f4e8 + 210 * 0x100 && !reach; e += 0x100) {
                const uint32_t flags = cpu.read32(e);
                reach = (flags & 0x1000) && !(flags & 0x4000) && inReach(e);
            }
            for (uint32_t e = 0xc104e8; ships && e < 0xc104e8 + 256 * 0x2f0 && !reach; e += 0x2f0) {
                const uint32_t flags = cpu.read32(e);
                reach = e != player && (flags & 1) && !(flags & 0x800002) && inReach(e);
            }
            // A building's 0x4000000 is a gate's too; a gate, its walls and
            // a friendly port add 0x4000.
            for (uint32_t e = 0xc104e8; buildings && e < 0xc104e8 + 256 * 0x2f0 && !reach; e += 0x2f0) {
                const uint32_t flags = cpu.read32(e);
                reach = (flags & 0x4000001) == 0x4000001 && !(flags & 0x4000) && inReach(e);
            }
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (reach && x86::windowsKey(keyNamed(kAimKeys[k]), vk, scan)) {
                process.key(vk, scan, true);
                aimPressed[k] = frames;
                aimLetGoAt[k] = buildings ? nowMs() + 2 * 1000 / 30 : 0;
                held = buildings;
            }
        }
    };
    if (network) {
        // Sessions looked for on the local networks, on this machine, at
        // -join's address and at the host typed in the game's TCP/IP screen.
        x86::DirectPlay &play = game.useDirectPlay();
        x86::DirectPlay::Network &n = play.network;
        play.log = [&frames](const std::string &line) {
            std::printf("[network] %s, frame %llu\n", line.c_str(), static_cast<unsigned long long>(frames));
        };
        n.open = [](uint16_t port) {
            std::string error;
            auto socket = reluva::net::openSystemUdp(port, error);
            if (!socket)
                std::printf("[network] %s\n", error.c_str());
            return socket;
        };
        n.search.push_back(reluva::net::Address::broadcast(x86::kDirectPlayPort));
        for (uint32_t ip : reluva::net::systemBroadcastAddresses())
            n.search.push_back({ip, x86::kDirectPlayPort});
        n.search.push_back({0x7f000001, x86::kDirectPlayPort});
        n.resolve = [](const std::string &host, uint32_t &ip) { return reluva::net::resolveSystemHost(host, ip); };
        if (!join.empty()) {
            const auto [host, port] = reluva::net::splitHostPort(join, x86::kDirectPlayPort);
            uint32_t ip = 0;
            if (reluva::net::resolveSystemHost(host, ip))
                n.search.push_back({ip, port});
            else
                std::printf("[network] can't find %s\n", host.c_str());
        }
    }
    process.onSlice = [&](x86::Cpu &) {
        game.updateNetwork();
        for (KeyPress &k : keys)
            if (k.held && nowMs() >= k.letGoAt)
                letGo(k);
        for (int k = 0; k < 4; ++k) {
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (aimLetGoAt[k] && nowMs() >= aimLetGoAt[k] && x86::windowsKey(keyNamed(kAimKeys[k]), vk, scan)) {
                process.key(vk, scan, false);
                aimPressed[k] = 0;
                aimLetGoAt[k] = 0;
            }
        }
        if (fireLetGoAt && nowMs() >= fireLetGoAt) {
            process.mouseButton(0, false);
            fireLetGoAt = 0;
            std::printf("[mouse] up at %d,%d, frame %llu\n", fireX, fireY, static_cast<unsigned long long>(frames));
        }
    };
    if (oneDrawThread)
        game.directX().drawThreads = x86::DirectX::DrawThreads::kOne;
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        frames++;
        if (logFrom && frames == logFrom)
            log = true;
        if (limitFrame && frames == limitFrame)
            cpu.setInstructionLimit(limitMore);
        if (untilFrame && frames == untilFrame)
            cpu.requestStop();
        for (const Hold &h : holds) {
            if (frames != h.frame)
                continue;
            std::printf("[hold] until %s holds \"%s\", frame %llu\n", h.file.filename().string().c_str(),
                        h.text.c_str(), static_cast<unsigned long long>(frames));
            // The network answered meanwhile, as the program can't; ten
            // minutes, then the run ends, failed.
            const auto until = std::chrono::steady_clock::now() + std::chrono::minutes(10);
            bool seen = false;
            while (!seen && std::chrono::steady_clock::now() < until) {
                std::ifstream in(h.file, std::ios::binary);
                const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                seen = text.find(h.text) != std::string::npos;
                if (!seen) {
                    game.updateNetwork();
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
            }
            if (!seen) {
                std::printf("[hold] not seen\n");
                holdFailed = true;
                cpu.requestStop();
            }
        }
        for (uint32_t slot = 0; untilSunk && frames % 30 == 0 && slot < 4; ++slot) {
            if (!cpu.read8(0xc708c0 + slot * 0xdc4))
                continue;
            std::vector<bool> hit;
            fleetCells(slot, &hit);
            // All 17 on the grid: while it's placed, some aren't.
            if (hit.size() == 17 && std::find(hit.begin(), hit.end(), false) == hit.end()) {
                std::printf("[fleet] slot %u sunk, frame %llu\n", slot, static_cast<unsigned long long>(frames));
                if (!untilFrame || untilFrame > frames + 300)
                    untilFrame = frames + 300;
                untilSunk = false;
            }
        }
        int left = 0;
        int top = 0;
        if (const auto area = process.clientArea(process.mainWindow())) {
            left = (*area)[0];
            top = (*area)[1];
        }
        for (const Click &k : clicks) {
            const bool now = frames == k.frame;
            if (!now && !(k.act == MouseAct::kClick && frames == k.frame + 1))
                continue;
            process.mouseMoveTo(left + k.x, top + k.y);
            const bool down = k.act == MouseAct::kPress || (k.act == MouseAct::kClick && now);
            if (k.act != MouseAct::kMove)
                process.mouseButton(0, down);
            std::printf("[mouse] %s at %d,%d, frame %llu\n",
                        k.act == MouseAct::kMove ? "move"
                        : down                   ? "down"
                                                 : "up",
                        k.x, k.y, static_cast<unsigned long long>(frames));
        }
        for (const Dump &d : dumps)
            if (frames == d.frame) {
                std::vector<uint8_t> bytes(d.size);
                for (uint32_t i = 0; i < d.size; ++i)
                    bytes[i] = cpu.read8(d.address + i);
                if (FILE *out = std::fopen(d.file.c_str(), "wb")) {
                    std::fwrite(bytes.data(), 1, bytes.size(), out);
                    std::fclose(out);
                }
                std::printf("[dump] %x, %x bytes, frame %llu\n", d.address, d.size,
                            static_cast<unsigned long long>(frames));
            }
        for (const Watch &w : watches) {
            if (frames == w.frame) {
                cpu.watchStart = w.address;
                cpu.watchEnd = w.address + w.size;
            } else if (frames == w.frame + w.frames) {
                cpu.watchStart = cpu.watchEnd = 0;
            }
        }
        for (const PadPress &k : pads)
            if (frames == k.frame || frames == k.frame + k.frames) {
                const bool on = frames == k.frame;
                pad.axes[0] = on ? k.x : 0;
                pad.axes[1] = on ? k.y : 0;
                pad.buttons = on ? k.buttons : 0;
                game.directInput().setJoystick(0, x86::Joysticks::stateOf(pad));
                std::printf("[pad] %.2f,%.2f buttons %x, frame %llu\n", pad.axes[0], pad.axes[1], pad.buttons,
                            static_cast<unsigned long long>(frames));
            }
        // A later leg takes over from one not yet sailed to its end; one
        // with no places lets the turning key go.
        while (legAt + 1 < legs.size() && frames >= legs[legAt + 1].frame) {
            ++legAt;
            sailNext = 0;
        }
        if (legAt < legs.size() && frames >= legs[legAt].frame)
            sail();
        waitKeys();
        aimLetGo();
        for (const AimSpan &span : aims)
            if (frames >= span.from && frames <= span.to) {
                aim(span.ships, span.buildings);
                break;
            }
        if (frames == firePressAt)
            fireLetGoAt = nowMs() + 6 * 1000 / 30;
        for (const FireSpan &span : fires)
            if (frames >= span.from && frames <= span.to) {
                fire(span);
                break;
            }
        for (KeyPress &k : keys)
            if (frames == k.frame) {
                process.key(k.vk, k.scan, true);
                k.held = true;
                k.letGoAt = nowMs() + k.frames * 1000 / 30;
                std::printf("[key] %s down, frame %llu\n", k.name.c_str(), static_cast<unsigned long long>(frames));
            } else if (k.held && frames >= k.frame + k.frames) {
                letGo(k);
            }
        if (shotsDir.empty() || frames < shotsFrom || (frames - 1) % every != 0 || f.width <= 0 || f.height <= 0)
            return;
        char name[32];
        std::snprintf(name, sizeof name, "frame_%05llu.tga", static_cast<unsigned long long>(frames));
        saveFrame(f, std::filesystem::path(shotsDir) / name);
    };

    cpu.onWatchedStore = [&frames](x86::Cpu &c, uint32_t address, uint32_t value, int size) {
        // eip is past the storing instruction by then.
        std::printf("[store] %08x <- %08x (%d bytes) before %08x, frame %llu; eax %08x ecx %08x edx %08x ebx %08x "
                    "esp %08x ebp %08x esi %08x edi %08x\n",
                    address, value, size, c.eip, static_cast<unsigned long long>(frames), c.reg[0], c.reg[1], c.reg[2],
                    c.reg[3], c.reg[4], c.reg[5], c.reg[6], c.reg[7]);
    };

    std::deque<std::string> calls;
    std::string last;
    unsigned repeats = 0;
    cpu.nativeTrace = [&](x86::Cpu &c, const std::string &name) {
        calls.push_back(name);
        if (calls.size() > callCount)
            calls.pop_front();
        if (!log)
            return;
        if (name == last) {
            repeats++;
            return;
        }
        if (repeats > 1)
            std::printf("  (x%u)\n", repeats);
        std::printf("[call] %s from %08x", name.c_str(), c.read32(c.reg[x86::Cpu::ESP])); // its return address
        if (name == "ADVAPI32.dll!RegQueryValueExA" && c.valid(c.arg(1), 1))
            std::printf(" \"%s\"", c.string(c.arg(1), 64).c_str());
        if (name.size() > 16 && name.compare(name.size() - 16, 16, "::QueryInterface") == 0)
            std::printf(" %s", x86::ComHost::guid(c, c.arg(1)).c_str());
        if (name == "ole32.dll!CoCreateInstance")
            std::printf(" %s %s", x86::ComHost::guid(c, c.arg(0)).c_str(), x86::ComHost::guid(c, c.arg(3)).c_str());
        std::printf("\n");
        last = name;
        repeats = 1;
    };
    auto report = [&](const char *stage, const Error &e) {
        std::printf("%s failed after %llu instructions: %s\nlast stand-ins called:", stage,
                    static_cast<unsigned long long>(cpu.executed()), e.message.c_str());
        for (const std::string &c : calls)
            std::printf(" %s", c.c_str());
        std::printf("\nwhere: %s\nframes shown: %llu\n", where(game, cpu.faultEip ? cpu.faultEip : cpu.eip).c_str(),
                    static_cast<unsigned long long>(frames));
        // The failing thread may be only the one that ran last: where the
        // others are, for a program stuck between them.
        std::printf("%s", process.describeThreads().c_str());
        return 1;
    };

    // On the fixed clock, a minute of the program's time with every thread
    // waiting and none run would last forever: what each thread waits in,
    // and the run ended.
    if (instructionsPerMs) {
        uint64_t idleSince = 0;
        uint64_t idleAt = ~uint64_t(0);
        process.idleTick = [&, idleSince, idleAt]() mutable {
            ++idleMs;
            if (cpu.executed() != idleAt) {
                idleAt = cpu.executed();
                idleSince = idleMs;
            }
            if (idleMs - idleSince != 60000)
                return;
            std::printf("every thread waiting, none run for a minute, from frame %llu:\n%s"
                        "last stand-ins called:",
                        static_cast<unsigned long long>(frames), process.describeThreads().c_str());
            for (const std::string &c : calls)
                std::printf(" %s", c.c_str());
            std::printf("\n");
            process.requestExit();
        };
    }

    if (Error e = game.load()) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    for (const auto *m : process.modules())
        if (m->size)
            std::printf("%-16s at 0x%08x, %u bytes\n", m->name.c_str(), m->base, m->size);
    std::map<std::string, std::vector<std::string>> missing;
    for (const std::string &m : process.missingImports()) {
        const size_t bang = m.find('!');
        missing[m.substr(0, bang)].push_back(m.substr(bang + 1));
    }
    std::printf("not stood in for: %zu functions\n", process.missingImports().size());
    for (const auto &[dll, names] : missing) {
        std::printf("  %s (%zu):", dll.c_str(), names.size());
        for (const std::string &n : names)
            std::printf(" %s", n.c_str());
        std::printf("\n");
    }

    const auto start = std::chrono::steady_clock::now();
    if (Error e = game.attach())
        return report("binkw32.dll's start-up", e);
    uint32_t exitCode = 0;
    const Error e = game.run(exitCode);
    const bool reached = untilFrame && frames >= untilFrame;
    // Each slot with a player's name, and each ship's cells hit: a bit for
    // each cell, from its first, at +8 of its first record (running.md).
    for (uint32_t slot = 0; fleets && slot < 4; ++slot) {
        const uint32_t name = 0xc708c0 + slot * 0xdc4;
        if (!cpu.read8(name))
            continue;
        std::printf("[fleet] slot %u \"%s\", cells hit:", slot, cpu.string(name, 32).c_str());
        int count = 0;
        for (uint32_t ship = 0; ship < 5; ++ship) {
            const uint32_t hits = cpu.read32(name - 0xf4 + ship * 48 + 8);
            std::printf(" %x", hits);
            count += std::popcount(hits);
        }
        std::printf(" (%d)\n", count);
    }
    if (e && !reached)
        return report("The program", e);
    if (reached)
        std::printf("stopped at frame %llu", static_cast<unsigned long long>(frames));
    else
        std::printf("the program exited with %u, %llu frames", exitCode, static_cast<unsigned long long>(frames));
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf(" after %llu instructions in %.1f s\n", static_cast<unsigned long long>(cpu.executed()), seconds);
    return holdFailed ? 1 : 0;
}

const reluva::tool::Commands kCommands(
    "surfacethunder",
    {
        {"run",
         "<game folder> [-log] [-files] [-lookups] [-limit instructions] [-calls count] [-memory MB] [-save folder] "
         "[-shots folder] [-every frames] [-shots-from frame] [-click|-press|-release|-move frame@x,y]... [-key frame@key,frames]... "
         "[-pad frame@x,y,buttons,frames]... [-until frame] "
         "[-args \"...\"]",
         "run Battleship2.exe in the x86 interpreter, and say how far it gets: what nothing stands in for, "
         "the stand-ins called, the frames shown, where a failure was",
         cmdRun},
    });

} // namespace
