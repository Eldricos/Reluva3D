// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy command for the native game without a
// window: a mission's map made into the world, its DLLs started, then a
// number of game cycles run, the same way each time; what was made and
// what the mission asked, in counts, and a frame as a PNG if asked for.

#include "backends/platform/sdl3/sdl_system.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/stlegacy/formats/key_map.h"
#include "engines/stlegacy/game/game.h"
#include "engines/stlegacy/game/game_view.h"
#include "engines/stlegacy/missions/interface_trace.h"
#include "engines/stlegacy/tools/numbers.h"
#include "image/image.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stlegacy;

constexpr uint64_t kCycles = 1500; // 30 seconds of the game

void usage() {
    std::fprintf(
        stderr,
        "usage: reluva-tool stlegacy play <game folder> [mission] [-cycles n] [-log] [-png out.png] "
        "[-quiet] [-objects] [-interface file] [-compare file] [-hosted-speech] [-hosted-hits] [-hosted-draws] [-keys file] "
        "[-tutorial on|off] [-flight pass]\n");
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

// The native game's trace against the hosted program's: in counts, and
// unless `quiet` the first calls that differ, which hold the mission's
// own text (its labels and names).
// `onHosted`: the game camera's rule on the hosted run's inputs (Game::chaseOnHosted) against its cameras.
void printComparison(const TraceComparison &c, const TraceComparison::Camera &onHosted, bool quiet) {
    std::string slots;
    for (const auto &[offset, n] : c.bySlot) {
        char buf[48];
        std::snprintf(buf, sizeof buf, "%s+0x%03x %zu/%zu", slots.empty() ? "" : ", ", unsigned(offset), n.second,
                      n.first);
        slots += buf;
    }
    if (!quiet)
        std::printf("compared by slot (matching/compared): %s\n", slots.empty() ? "none" : slots.c_str());
    std::string first = "none";
    if (c.first.found) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "pass %llu, call %zu, slot +0x%03x",
                      static_cast<unsigned long long>(c.first.pass), c.first.index, unsigned(c.first.offset));
        first = buf;
    }
    std::printf(
        "compare objects: %zu hosted, %zu native, %zu in both, %zu of the same state, %zu at the same "
        "place, %zu within %g, the furthest %.3f apart; %zu craft moved by the program, %zu of them within %g, the "
        "furthest %.3f apart\n",
        c.hostedObjects, c.nativeObjects, c.bothObjects, c.sameState, c.samePlace, c.nearPlace, kTraceTolerance,
        c.furthest, c.movedObjects, c.movedNear, kTraceTolerance, c.movedFurthest);
    std::printf("compare the game's variables: %zu values hosted, %zu native, %zu the same at the same pass\n",
                c.hostedVariables, c.nativeVariables, c.sameVariables);
    char spawns[160];
    std::snprintf(spawns, sizeof spawns, "definitions %016llx hosted, %016llx native",
                  static_cast<unsigned long long>(c.hostedSpawnHash),
                  static_cast<unsigned long long>(c.nativeSpawnHash));
    std::printf("compare spawns: %zu hosted, %zu native, %zu at the same pass with the same id, %zu of the same "
                "definition and state, %zu within %g, the furthest %.3f apart; %s\n",
                c.hostedSpawns, c.nativeSpawns, c.sameSpawns, c.sameSpawnDefinitions, c.nearSpawns, kTraceTolerance,
                c.spawnFurthest, spawns);
    std::printf("compare damage: %zu hits hosted, %zu native, %zu at the same pass on the same craft by the same "
                "attacker; %zu deaths hosted, %zu native, %zu at the same pass; %zu hulls hosted, %zu native, %zu in "
                "both, %zu within %g, the furthest %.3f apart (pass %llu)\n",
                c.hostedHits, c.nativeHits, c.sameHits, c.hostedDeaths, c.nativeDeaths, c.sameDeaths, c.hostedHulls,
                c.nativeHulls, c.bothHulls, c.nearHulls, kTraceTolerance, c.hullFurthest,
                static_cast<unsigned long long>(c.hullFurthestPass));
    if (!c.flights.empty()) {
        size_t both = 0;
        size_t near = 0;
        std::string crafts;
        for (const auto &[id, f] : c.flights) {
            both += f.both;
            near += f.near;
            char buf[160];
            std::snprintf(buf, sizeof buf, "%s%#x from %llu, %zu of %zu within %g, apart from %llu, the furthest %.3f",
                          crafts.empty() ? "" : "; ", unsigned(id), static_cast<unsigned long long>(f.first), f.near,
                          f.both, kTraceTolerance, static_cast<unsigned long long>(f.apart), f.furthest);
            crafts += buf;
        }
        std::printf("compare flight: %zu crafts moved by the program, %zu places in both, %zu within %g; %s\n",
                    c.flights.size(), both, near, kTraceTolerance, crafts.c_str());
    }
    {
        const TraceComparison::Camera &m = c.camera;
        std::string events;
        const char *kNames[] = {"cinematics started", "ended", "shots started", "ended"};
        for (size_t k = 0; k < 4; ++k) {
            char buf[96];
            std::snprintf(buf, sizeof buf, "%s%s %zu hosted, %zu native, %zu at the same pass", k ? "; " : "",
                          kNames[k], m.hostedEvents[k], m.nativeEvents[k], m.sameEvents[k]);
            events += buf;
        }
        std::printf("compare camera: %s; first apart %llu; %zu passes, %zu held by the director in both, %zu within "
                    "%g and %g, the furthest %.3f apart (pass %llu), aim %.4f; %zu chasing in both, %zu within, the "
                    "furthest %.3f apart, aim %.4f, first apart %llu; on the program's own inputs %zu within, the "
                    "furthest %.3f apart, aim %.4f, first apart %llu; %zu of the same field of view\n",
                    events.c_str(), static_cast<unsigned long long>(m.firstApart), m.passes, m.held, m.heldNear,
                    kTraceTolerance, kAimTolerance, m.heldFurthest, static_cast<unsigned long long>(m.heldFurthestPass),
                    m.heldAim, m.chase, m.chaseNear, m.chaseFurthest, m.chaseAim,
                    static_cast<unsigned long long>(m.chaseApart), onHosted.chaseNear, onHosted.chaseFurthest,
                    onHosted.chaseAim, static_cast<unsigned long long>(onHosted.chaseApart), m.sameFov);
    }
    std::printf("compare: %zu passes, %zu the same; %zu calls hosted, %zu native, %zu compared, %zu matching, %zu "
                "within %g (%zu another slot, %zu other arguments, %zu another answer); first divergence: %s\n",
                c.passes, c.passesMatching, c.hosted, c.native, c.compared, c.matching, c.near, kTraceTolerance,
                c.otherSlot, c.otherArguments, c.otherAnswer, first.c_str());
    if (!quiet && c.first.found)
        std::printf("  hosted: %s\n  native: %s\n", c.first.hosted.c_str(), c.first.native.c_str());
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

// A key the -keys script presses or lets go before a cycle, from 1.
struct ScriptedKey {
    uint64_t cycle = 0;
    uint32_t key = 0;
    bool down = true;
};

// The script's lines: `cycle key down` or `cycle key up`, the key by its
// name in input.map; `#` starts a comment. False, saying where, on a
// line that is none of these.
bool readKeyScript(const std::string &path, std::vector<ScriptedKey> &out) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes)) {
        std::fprintf(stderr, "Cannot read %s\n", path.c_str());
        return false;
    }
    int number = 0;
    for (const std::string &raw : text::split(std::string(bytes.begin(), bytes.end()), '\n')) {
        ++number;
        const std::string line = text::trim(raw.substr(0, raw.find('#')));
        if (line.empty())
            continue;
        std::vector<std::string> w;
        for (const std::string &word : text::split(line, ' '))
            if (!word.empty())
                w.push_back(text::trim(word));
        ScriptedKey k;
        if (w.size() == 3 && wholeNumber(w[0], k.cycle) && k.cycle > 0 && (k.key = keyMapKey(w[1])) &&
            (w[2] == "down" || w[2] == "up")) {
            k.down = w[2] == "down";
            out.push_back(k);
            continue;
        }
        std::fprintf(stderr, "%s:%d: not `cycle key down|up`\n", path.c_str(), number);
        return false;
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const ScriptedKey &a, const ScriptedKey &b) { return a.cycle < b.cycle; });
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
    bool objects = false;
    std::string png;
    std::string tracePath;
    std::string comparePath;
    std::string keysPath;
    bool hostedSpeech = false;
    bool hostedHits = false;
    bool hostedDraws = false;
    bool tutorial = true;
    uint64_t flightFrom = 0;
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        const bool value = a + 1 < argc;
        if (arg == "-cycles" && value && wholeNumber(argv[a + 1], cycles)) {
            ++a;
        } else if (arg == "-log") {
            log = true;
        } else if (arg == "-objects") {
            objects = true;
        } else if (arg == "-quiet") {
            quiet = true;
        } else if (arg == "-png" && value) {
            png = argv[++a];
        } else if (arg == "-interface" && value) {
            tracePath = argv[++a];
        } else if (arg == "-compare" && value) {
            comparePath = argv[++a];
        } else if (arg == "-hosted-speech") {
            hostedSpeech = true;
        } else if (arg == "-hosted-hits") {
            hostedHits = true;
        } else if (arg == "-flight" && value && wholeNumber(argv[a + 1], flightFrom)) {
            ++a;
        } else if (arg == "-hosted-draws") {
            hostedDraws = true;
        } else if (arg == "-keys" && value) {
            keysPath = argv[++a];
        } else if (arg == "-tutorial" && value &&
                   (std::string(argv[a + 1]) == "on" || std::string(argv[a + 1]) == "off")) {
            tutorial = std::string(argv[++a]) == "on";
        } else if (a == 3 && arg[0] != '-') {
            mission = arg;
        } else {
            usage();
            return 2;
        }
    }
    std::vector<ScriptedKey> keys;
    if (!keysPath.empty() && !readKeyScript(keysPath, keys))
        return 1;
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
    // The hosted program's trace to follow: its passes' lengths are the cycles'.
    InterfaceTrace hosted;
    if (!comparePath.empty()) {
        std::vector<uint8_t> bytes;
        if (!readFile(comparePath, bytes)) {
            std::fprintf(stderr, "Cannot read %s\n", comparePath.c_str());
            return 1;
        }
        hosted = readTrace(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
        cycles = hosted.passes.size();
        // The crafts' flight told from where the hosted run's is, to compare.
        if (!flightFrom && !hosted.flights.empty())
            flightFrom = hosted.flights.begin()->first.first;
    }
    std::string traced;
    Game game;
    game.tutorial = tutorial;
    game.traceFlightFrom = flightFrom;
    if (log)
        game.setLog([](const std::string &line) { std::printf("  %s\n", line.c_str()); });
    if (!tracePath.empty() || !comparePath.empty())
        game.setTrace([&traced](const std::string &line) { traced += line + "\n"; });
    // The speech's slots answered as the hosted program did: its handles
    // (+0x4a8) and whether each is still playing (+0x4d4).
    if (hostedSpeech)
        game.replayAnswers(traceAnswers(hosted, {0x4a8, 0x4d4}));
    const Error opened = game.open(files, mission);
    // The planets turn as the hosted program drew them, the native game's draws being its own.
    if (!comparePath.empty()) {
        game.setSpins(hosted.spins);
        game.giveCameraFrames(hosted.cameras);
    }
    // The hits the hosted program's crafts dealt, by its own AI and weapons.
    if (hostedHits)
        game.giveHits(hosted.hits);
    if (hostedDraws)
        game.giveDraws(hosted.draws);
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
        if (objects)
            for (const GameObject &o : world.objects())
                std::printf("object %zu: id %#x, %s, team %d, at %.9g %.9g %.9g, %s, %s\n", o.mapIndex, unsigned(o.id),
                            o.classLabel.c_str(), o.team, double(o.position()[0]), double(o.position()[1]),
                            double(o.position()[2]), o.odf.c_str(), o.label.c_str());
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
    size_t nextKey = 0;
    // The hosted run's input, each given before the cycle after the pass
    // it came after, as the program takes it at its next frame. What came
    // before the first pass was the shell's, which isn't played: its
    // effect that the missions see is the Tutorial (-tutorial).
    size_t nextInput = 0;
    size_t inputsGiven = 0;
    size_t inputsSkipped = 0;
    for (; nextInput < hosted.inputs.size() && hosted.inputs[nextInput].pass == 0; ++nextInput)
        ++inputsSkipped;
    for (uint64_t i = 0; i < cycles; ++i) {
        for (; nextKey < keys.size() && keys[nextKey].cycle <= i + 1; ++nextKey)
            game.setKey(keys[nextKey].key, keys[nextKey].down);
        for (; nextInput < hosted.inputs.size() && hosted.inputs[nextInput].pass <= i; ++nextInput) {
            if (giveTracedInput(game, hosted.inputs[nextInput].what))
                ++inputsGiven;
            else if (log)
                std::printf("  input not known: %s\n", hosted.inputs[nextInput].what.c_str());
        }
        if (comparePath.empty())
            game.cycle();
        else
            game.cycle(hosted.passes[size_t(i)]);
    }
    if (!tracePath.empty() && !writeFile(tracePath, std::vector<uint8_t>(traced.begin(), traced.end()))) {
        std::fprintf(stderr, "Cannot write %s\n", tracePath.c_str());
        return 1;
    }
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
    if (!hosted.inputs.empty()) {
        const GameObject *p = game.player();
        std::printf("inputs: %zu of the hosted run's, %zu the shell's before its first pass, %zu given; the "
                    "player's ship's order %#x to %#x\n",
                    hosted.inputs.size(), inputsSkipped, inputsGiven, p ? unsigned(p->order.type) : 0u,
                    p ? unsigned(p->order.target) : 0u);
    }
    if (!comparePath.empty())
        printComparison(compareTraces(hosted, readTrace(traced)),
                        compareCameraTraces(hosted.cameras, game.chaseOnHosted(hosted.cameras), hosted.passes.size()),
                        quiet);
    if (!keysPath.empty()) {
        const GameObject *p = game.player();
        const std::array<float, 3> at = p ? p->position() : std::array<float, 3>{0, 0, 0};
        const std::array<float, 3> &v = p ? p->flight.velocity : at;
        std::printf("keys: %zu of %zu pressed or let go, %llu presses of the flight's keys; the player's ship %#x "
                    "%s, at %.3f %.3f %.3f, %.3f a second; world hash %016llx\n",
                    nextKey, keys.size(), static_cast<unsigned long long>(game.keyPresses()), p ? unsigned(p->id) : 0u,
                    p && p->direct ? "flown by them" : "not flown by them", double(at[0]), double(at[1]), double(at[2]),
                    std::sqrt(double(v[0]) * v[0] + double(v[1]) * v[1] + double(v[2]) * v[2]),
                    static_cast<unsigned long long>(worldHash(world)));
    }
    if (!png.empty() && !drawFrame(files, game, png))
        return 1;
    return host && host->counts().faults ? 1 : 0;
}

// Two crafts of the game's, Reluva's made-up duel: the second 300 ahead
// of the first, each facing the other, each firing at the other as the AI
// chooses its weapons until one is dead and removed, or the cycles run out.
int cmdDuel(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy duel <game folder> <craft> <craft> [-cycles n]\n");
        return 2;
    }
    uint64_t cycles = 6000;
    for (int a = 5; a < argc; ++a) {
        if (std::string(argv[a]) == "-cycles" && a + 1 < argc && wholeNumber(argv[a + 1], cycles)) {
            ++a;
        } else {
            std::fprintf(stderr, "usage: reluva-tool stlegacy duel <game folder> <craft> <craft> [-cycles n]\n");
            return 2;
        }
    }
    GameFiles files;
    if (Error e = files.open(argv[2])) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    World world;
    world.spawn(files, SolMap{});
    // Each spawn may move the other in the world's list: their ids are kept.
    const GameObject *made = world.spawnObject(files, argv[3], 1, {0, 0, 0});
    const int32_t first = made ? made->id : 0;
    made = world.spawnObject(files, argv[4], 2, {0, 0, 300});
    const int32_t second = made ? made->id : 0;
    if (!first || !second) {
        std::fprintf(stderr, "No craft %s\n", first ? argv[4] : argv[3]);
        return 1;
    }
    for (const int32_t id : {first, second}) {
        GameObject *o = world.find(id);
        faceAlong(o->transform, {0, 0, id == first ? 1.0f : -1.0f});
        o->combat.target = id == first ? second : first;
        o->combat.firingPhotons = true;
    }
    const float dt = float(Game::kCycleMs) * Game::kGameSpeed * 0.001f;
    uint64_t h = 14695981039346656037ull;
    size_t hits = 0;
    uint64_t died = 0;
    int32_t loser = 0;
    uint64_t cycle = 0;
    for (; cycle < cycles && world.find(first) && world.find(second); ++cycle) {
        // Each attacks the other, so chooses its weapons as the AI does (World::fire).
        for (const int32_t id : {first, second})
            world.find(id)->combat.attacking = true;
        world.step(dt, {});
        for (const World::HitTaken &t : world.hitsTaken()) {
            TracedHit traced;
            traced.target = t.hit.target;
            traced.amount = t.hit.amount;
            traced.attacker = t.hit.attacker;
            traced.weapon = t.hit.weapon;
            traced.state = t.state;
            const std::string line = traceHitLine(traced) + " " + std::to_string(t.result.hullTook) + " " +
                                     std::to_string(t.result.shieldsTook);
            for (const char c : line)
                h = (h ^ uint8_t(c)) * 1099511628211ull;
            ++hits;
            if (t.result.killed) {
                died = cycle + 1;
                loser = t.hit.target;
            }
        }
    }
    const auto state = [&](int32_t id) {
        const GameObject *o = world.find(id);
        char buf[96];
        if (!o)
            std::snprintf(buf, sizeof buf, "gone");
        else
            std::snprintf(buf, sizeof buf, "hull %.3f of %.3f, shields %.3f", double(o->combat.hull.current),
                          double(o->combat.hull.max), double(o->combat.shields.hitPoints));
        return std::string(buf);
    };
    std::printf("duel: %s %s, %s %s; %llu cycles, %zu hits; %s%s; hits hash %016llx\n", argv[3], state(first).c_str(),
                argv[4], state(second).c_str(), static_cast<unsigned long long>(cycle), hits,
                loser ? (loser == first ? "the first died at cycle " : "the second died at cycle ") : "neither died",
                loser ? std::to_string(died).c_str() : "", static_cast<unsigned long long>(h));
    return 0;
}

const reluva::tool::Commands kCommands(
    "stlegacy",
    {
        {"play",
         "<game folder> [mission] [-cycles n] [-log] [-png out.png] [-quiet] [-objects] "
         "[-interface file] [-compare file] [-hosted-speech] [-hosted-hits] [-hosted-draws] [-keys file] [-tutorial on|off] "
         "[-flight pass]",
         "the native game without a window: a mission's map (the campaign's first unless one is named, "
         "as sol/<mission>) made into the world, its DLLs loaded and started in the x86 interpreter "
         "against the native interface, then -cycles game cycles of 20 ms (1500 unless given) run; what "
         "was made, and what the mission asked by slot, in counts, and a hash of every call. -log shows "
         "each call as it's made; -png draws the scene then, on the GPU; -quiet only the summary; -objects "
         "lists the world's objects. -interface writes the objects, the game's variables, each call into "
         "the interface and each pass to that file, as stlegacy run -interface does; -compare reads such "
         "a trace of the hosted program's, runs a cycle for each of its passes, as long as it was, and "
         "compares the native game's with it: the objects, the variables, and the calls pass by pass and "
         "call by call, and the objects spawned, the hosted run's input given at the passes the program took it and its planets turning as it drew them; -hosted-speech gives the speech's slots (+0x4a8, +0x4d4) the "
         "answers the hosted program's trace has, there being no sound yet; -hosted-hits gives the crafts the hits "
         "it has, each at its pass and drawing from the program's random numbers as they were, in place of "
         "their own weapons'; -hosted-draws gives the AI's draws the states the program's had for its own. -keys presses and lets go keys by a script's lines, `cycle key down|up`, each "
         "key by its name in input.map, and says where the player's ship is at the end; -tutorial sets the options' "
         "Tutorial, on unless told, as in a fresh copy (a trace's run may have turned it off); -flight writes each "
         "craft's flight, its node's place, axes and velocity, each cycle from that one, as stlegacy run -flight "
         "does, and a comparison does from the first pass the hosted trace has them",
         cmdPlay},
        {"duel", "<game folder> <craft> <craft> [-cycles n]",
         "two of the game's crafts, by their definitions, in a duel of Reluva's: the second 300 ahead of the "
         "first, facing each other, each firing at the other as the AI chooses its weapons (the hits by "
         "the program's), until one is dead and gone or -cycles cycles (6000 unless given) have run; how "
         "each is left, and a hash of the hits",
         cmdDuel},
    });

} // namespace
