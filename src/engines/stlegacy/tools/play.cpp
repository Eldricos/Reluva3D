// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy command for the native game without a
// window: a mission's map made into the world, its DLLs started, then a
// number of game cycles run, the same way each time; what was made and
// what the mission asked, in counts, and a frame as a PNG if asked for.

#include "backends/platform/sdl3/sdl_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/stlegacy/game/game.h"
#include "engines/stlegacy/game/game_view.h"
#include "engines/stlegacy/tools/numbers.h"
#include "image/image.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::stlegacy;

constexpr uint64_t kCycles = 1500; // 30 seconds of the game

void usage() {
    std::fprintf(stderr, "usage: reluva-tool stlegacy play <game folder> [mission] [-cycles n] [-log] [-png out.png] "
                         "[-quiet]\n");
}

// FNV-1a over the world's objects: what's made of the map, and where.
uint64_t worldHash(const World &world) {
    uint64_t h = 14695981039346656037ull;
    const auto add = [&](const void *data, size_t size) {
        for (size_t i = 0; i < size; ++i) {
            h ^= static_cast<const uint8_t *>(data)[i];
            h *= 1099511628211ull;
        }
    };
    for (const GameObject &o : world.objects()) {
        add(&o.id, 4);
        add(&o.team, 4);
        const auto type = int32_t(o.type);
        add(&type, 4);
        add(o.label.data(), o.label.size() + 1);
        add(o.transform.data(), sizeof(float) * o.transform.size());
    }
    return h;
}

std::string slotList(const std::map<int, uint64_t> &slots) {
    std::string out;
    for (const auto &[offset, n] : slots) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%s+0x%03x %llu", out.empty() ? "" : ", ", unsigned(offset),
                      static_cast<unsigned long long>(n));
        out += buf;
    }
    return out.empty() ? "none" : out;
}

uint64_t total(const std::map<int, uint64_t> &slots) {
    uint64_t n = 0;
    for (const auto &[offset, count] : slots)
        n += count;
    return n;
}

// The frame, on SDL's offscreen driver unless one is asked for.
bool drawFrame(const GameFiles &files, const Game &game, const std::string &out) {
    if (!std::getenv("SDL_VIDEODRIVER"))
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    auto system = std::make_unique<SdlSystem>();
    gfx::Renderer3D *renderer = nullptr;
    if (Error e = system->init(); e || (e = system->init3D(kViewW, kViewH, renderer))) {
        std::fprintf(stderr, "-png: %s\n", e.message.c_str());
        return false;
    }
    GameView view(files);
    if (Error e = view.begin(*renderer, game, GraphicsDetail::kLow)) {
        std::fprintf(stderr, "-png: %s\n", e.message.c_str());
        return false;
    }
    renderer->captureNextFrame();
    view.draw(game, nullptr);
    image::Image img;
    img.w = kViewW;
    img.h = kViewH;
    if (!renderer->takeCapture(img.rgba) || img.rgba.size() != size_t(kViewW) * kViewH * 4) {
        std::fprintf(stderr, "-png: the frame couldn't be read back\n");
        return false;
    }
    if (!writeFile(out, image::encodePng(img))) {
        std::fprintf(stderr, "can't write %s\n", out.c_str());
        return false;
    }
    std::printf("frame: %zu objects drawn of %zu placed, %zu draws\n", view.stats().objects,
                view.scene().objects().size(), view.stats().draws);
    return true;
}

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        usage();
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    std::string mission;
    uint64_t cycles = kCycles;
    bool log = false;
    bool quiet = false;
    std::string png;
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        const bool value = a + 1 < argc;
        if (arg == "-cycles" && value && wholeNumber(argv[a + 1], cycles)) {
            ++a;
        } else if (arg == "-log") {
            log = true;
        } else if (arg == "-quiet") {
            quiet = true;
        } else if (arg == "-png" && value) {
            png = argv[++a];
        } else if (a == 3 && arg[0] != '-') {
            mission = arg;
        } else {
            usage();
            return 2;
        }
    }
    GameFiles files;
    if (Error e = files.open(argv[2])) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    if (mission.empty()) {
        const std::optional<std::string> first = firstCampaignMission(files);
        if (!first) {
            std::fprintf(stderr, "No campaign's first mission found: name one\n");
            return 1;
        }
        mission = *first;
    }
    Game game;
    if (log)
        game.setLog([](const std::string &line) { std::printf("  %s\n", line.c_str()); });
    const Error opened = game.open(files, mission);
    const World &world = game.world();
    const World::Skipped &skipped = world.skipped();
    std::string classes;
    for (const auto &[name, n] : world.classCounts())
        classes += (classes.empty() ? "" : ", ") + std::to_string(n) + " " + name;
    if (!quiet) {
        std::printf("map: %zu objects, %zu made (%s); %zu without a definition, %zu without a class, %zu ids "
                    "taken; world hash %016llx\n",
                    game.map().objects.size(), world.objects().size(), classes.c_str(), skipped.noDefinition,
                    skipped.noClass, skipped.idsTaken, static_cast<unsigned long long>(worldHash(world)));
        if (const GameObject *p = game.player())
            std::printf("player: object %zu of the map, id %#x\n", p->mapIndex, unsigned(p->id));
    }
    if (opened) {
        std::printf("%s\n", opened.message.c_str());
        return 1;
    }
    MissionHost *host = game.mission();
    if (host && !quiet) {
        const MissionHost::Counts &c = host->counts();
        std::printf("start: %llu calls (%llu to the interface), %d variables, %d rules, %d subscriptions, %d "
                    "scripts of %d steps; %llu faults\n",
                    static_cast<unsigned long long>(c.calls), static_cast<unsigned long long>(total(c.slots)),
                    c.variables, c.rules, c.subscriptions, c.scripts, c.steps,
                    static_cast<unsigned long long>(c.faults));
    }
    for (uint64_t i = 0; i < cycles; ++i)
        game.cycle();
    if (host) {
        const MissionHost::Counts &c = host->counts();
        if (!quiet) {
            std::printf("interface: %s\n", slotList(c.slots).c_str());
            std::printf("not answered: %s\n", slotList(c.unanswered).c_str());
        }
        std::printf("play: %s, %zu objects made of %zu; %llu cycles (%.2f s): %llu calls, %llu to the interface's "
                    "%zu slots, %llu not answered in %zu; %d variables, %d rules, %d scripts; %llu conditions, %llu "
                    "actions, %llu steps run, %llu scripts done, %llu timers run out; %zu changed, %zu timers "
                    "running, %zu rules true, %zu scripts left; %llu faults; hash %016llx\n",
                    mission.c_str(), world.objects().size(), game.map().objects.size(),
                    static_cast<unsigned long long>(game.cycles()), double(game.time()),
                    static_cast<unsigned long long>(c.calls), static_cast<unsigned long long>(total(c.slots)),
                    c.slots.size(), static_cast<unsigned long long>(total(c.unanswered)), c.unanswered.size(),
                    c.variables, c.rules, c.scripts, static_cast<unsigned long long>(c.conditions),
                    static_cast<unsigned long long>(c.actions), static_cast<unsigned long long>(c.stepsRun),
                    static_cast<unsigned long long>(c.scriptsDone), static_cast<unsigned long long>(c.timersExpired),
                    host->changedCount(), host->timersRunning(), host->rulesTrue(), host->scriptsRunning(),
                    static_cast<unsigned long long>(c.faults), static_cast<unsigned long long>(host->hash()));
    } else {
        std::printf("play: %s, %zu objects made of %zu; %llu cycles (%.2f s); no mission\n", mission.c_str(),
                    world.objects().size(), game.map().objects.size(), static_cast<unsigned long long>(game.cycles()),
                    double(game.time()));
    }
    if (!png.empty() && !drawFrame(files, game, png))
        return 1;
    return host && host->counts().faults ? 1 : 0;
}

const reluva::tool::Commands
    kCommands("stlegacy",
              {
                  {"play", "<game folder> [mission] [-cycles n] [-log] [-png out.png] [-quiet]",
                   "the native game without a window: a mission's map (the campaign's first unless one is named, "
                   "as sol/<mission>) made into the world, its DLLs loaded and started in the x86 interpreter "
                   "against the native interface, then -cycles game cycles of 20 ms (1500 unless given) run; what "
                   "was made, and what the mission asked by slot, in counts, and a hash of every call. -log shows "
                   "each call as it's made; -png draws the scene then, on the GPU; -quiet only the summary",
                   cmdPlay},
              });

} // namespace
