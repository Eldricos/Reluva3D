// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's New Worlds commands for playing its missions without a screen: whole missions, briefings and the mission scripts.

#include "devtools/tool.h"

#include "audio/decode.h"
#include "audio/wav.h"
#include "common/maths.h"
#include "common/system.h"
#include "engines/newworlds/game/ai_data.h"
#include "engines/newworlds/game/ai_sides.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/formats/bytes.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/formats/exe_image.h"
#include "engines/newworlds/formats/exe_tables.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/render/ground_textures.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/ui/mission.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/game/savestate.h"
#include "engines/newworlds/game/start_data.h"
#include "engines/newworlds/game_files.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/formats/x86_calls.h"
#include "engines/newworlds/translation.h"
#include "engines/newworlds/ui/game_folder.h"
#include "graphics/font.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
namespace maths = reluva::maths;
using reluva::newworlds::bytes::asFloat;

// Plays missions without a screen (mission_sim.h) on their real maps for
// a while, the player's colony left to itself, and prints what looks
// stuck: units, AI groups, builds. "all" plays every map the archives
// hold, from each side it's played from.
// The play check's trainee, for a step the script waits on: a building
// ("built X") put on the first spot that fits round the hub, an upgrade
// fitted to its building, a vehicle ordered of the yards; an enemy kind
// to be done away with ("count <race>-<kind> == 0") attacked by our idle
// armed vehicles once one comes within 8 blocks of the hub. Each once the stock can pay, and only while none is
// standing, going up or ordered (decided from the sim alone, so a
// savestate's run does the same).
static void traineeStep(reluva::newworlds::MissionSim &s, const reluva::newworlds::ScriptEvent &e) {
    namespace nw = reluva::newworlds;
    nw::Economy &ec = s.economy();
    nw::World &w = s.world();
    if (e.kind == "built" && e.args.size() == 1) {
        const std::string &name = e.args[0];
        if (const nw::BuildingType *bt = nw::buildingType(name)) {
            for (const nw::ColonyStructure &st : ec.structures())
                if (st.type == name)
                    return;
            if (!ec.available(*bt) || !ec.affordable(*bt))
                return;
            if (!bt->upgradeOf.empty()) {
                const nw::ColonyStructure *host = ec.structure(ec.hostFor(*bt));
                const auto &ids = s.structureIds();
                for (size_t i = 0; host && i < ids.size() && i < s.colony().size(); ++i)
                    if (ids[i] == host->id) {
                        s.placeUpgrade(name, nw::buildingModel(name, s.side()), s.colony()[i].a, s.colony()[i].b,
                                       host->x, host->y);
                        return;
                    }
                return;
            }
            const nw::Unit *hub = s.colonyObjects().empty() ? nullptr : w.unit(s.colonyObjects()[0]);
            if (!hub)
                return;
            for (int r = 1; r <= 12; ++r)
                for (int k = 0; k < 8 * r; ++k) {
                    const float angle = float(k) * 6.2831853f / float(8 * r);
                    int a = 0;
                    int b = 0;
                    bool fits = false;
                    if (s.placementSpot(name, hub->x + maths::cos(angle) * 8192 * float(r),
                                        hub->y + maths::sin(angle) * 8192 * float(r), a, b, fits) &&
                        fits) {
                        s.placeBuilding(name, nw::buildingModel(name, s.side()), a, b);
                        return;
                    }
                }
            return;
        }
        for (const nw::VehicleType *v : ec.vehicleMenu()) {
            const nw::CombatType *ct = nw::combatType(v->type);
            if (!ct || name != ct->name)
                continue;
            for (const nw::Unit &u : w.units())
                if (u.slot == s.playerSlot() && u.name == name)
                    return;
            for (const nw::Economy::VehicleJob &j : ec.vehicleJobs())
                if (j.type == v->type)
                    return;
            ec.orderVehicle(*v);
            return;
        }
        return;
    }
    if (e.kind == "count" && e.args.size() == 3 && e.args[1] == "==" && e.args[2] == "0") {
        // (Only one come to the colony, within 8 blocks of the hub: the
        // script listens for it from the start, the lines ask later.)
        const nw::Unit *hub = s.colonyObjects().empty() ? nullptr : w.unit(s.colonyObjects()[0]);
        const nw::Unit *prey = nullptr;
        for (const nw::Unit &u : w.units())
            if (hub && u.slot != s.playerSlot() && u.hp > 0 && !u.building &&
                maths::hypot(u.x - hub->x, u.y - hub->y) <= 8 * 16384 &&
                std::string(nw::raceName(u.side)) + "-" + u.name == e.args[0]) {
                prey = &u;
                break;
            }
        if (!prey)
            return;
        std::vector<int> idle;
        for (const nw::Unit &u : w.units())
            if (u.slot == s.playerSlot() && u.hp > 0 && !u.building && u.weapon.kind != nw::WeaponKind::kNone &&
                !u.moving() && u.target == 0)
                idle.push_back(u.id);
        if (!idle.empty())
            w.attack(idle, prey->id);
    }
}

// A mission's briefing played headless, as a player who lets it run (each
// step for as long as it lasts, no NEXT pressed), and each step's screen
// written as a PPM, to set beside a recording's frames. index.txt lists
// the shots: step, time from the briefing's start, view, place, model,
// clip, page.
int cmdBriefingShots(int argc, char **argv) {
    namespace nw = reluva::newworlds;
    char side = 0;
    int width = 1024;
    int height = 768;
    int at = 1500;
    int every = 0;
    std::filesystem::path pack;
    int i = 2;
    for (; i + 1 < argc && argv[i][0] == '-'; i += 2) {
        const std::string o = argv[i];
        if (o == "-p")
            pack = reluva::newworlds::fs::fromUtf8(argv[i + 1]);
        else if (o == "-s")
            side = argv[i + 1][0];
        else if (o == "-w")
            width = std::atoi(argv[i + 1]);
        else if (o == "-h")
            height = std::atoi(argv[i + 1]);
        else if (o == "-t")
            at = std::atoi(argv[i + 1]);
        else if (o == "-e")
            every = std::atoi(argv[i + 1]);
        else
            break;
    }
    if (argc - i != 3 || width < 64 || height < 64) {
        std::fprintf(stderr, "usage: reluva-tool briefing-shots [-s F|K|R] [-w width] [-h height] [-t ms] [-e ms] "
                             "[-p translation pack] <mission> <out folder> <game folder>\n");
        return 2;
    }
    const std::string mission = argv[i];
    const std::filesystem::path out = reluva::newworlds::fs::fromUtf8(argv[i + 1]);
    const std::filesystem::path game = reluva::newworlds::fs::fromUtf8(argv[i + 2]);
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
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "reluva-newworlds-briefing-shots";
        if (reluva::Error err = nw::translateFiles(files, nullptr, pack, folder, translated, nullptr)) {
            std::fprintf(stderr, "%s: %s\n", argv[i + 2], err.message.c_str());
            return 1;
        }
        nw::setFontLettering([&translated](nw::GameFont &font) { nw::addPackLetters(font, translated); });
    }
    nw::Archives archives;
    if (reluva::Error err = nw::openArchives(files, archives)) {
        std::fprintf(stderr, "%s: %s\n", argv[i + 2], err.message.c_str());
        return 1;
    }
    const std::vector<nw::Level> levels = nw::readLevels(files);
    if (levels.empty()) {
        std::fprintf(stderr, "no level.dat in %s\n", argv[i + 2]);
        return 1;
    }
    // A system with no window, no sound and a clock the run moves on.
    struct Headless : reluva::System {
        uint64_t now = 1000;
        reluva::Error initGraphics(int, int, reluva::PixelFormat) override { return reluva::Error::success(); }
        void setPalette(const reluva::Color *, int, int) override {}
        void updateScreen(const reluva::Surface &) override {}
        void setWindowTitle(const std::string &) override {}
        bool pollEvent(reluva::Event &) override { return false; }
        uint64_t getMillis() const override { return now; }
        void delayMillis(uint32_t ms) override { now += ms; }
        reluva::Error startAudio(AudioCallback) override { return reluva::Error::fail("none"); }
        void stopAudio() override {}
        int audioRate() const override { return 22050; }
    } sys;
    reluva::Surface screen;
    screen.create(width, height, reluva::PixelFormat::kRGBA32);
    nw::Mission v(sys, screen, archives, levels, nullptr, files);
    v.seed(1);
    bool found = false;
    for (size_t n = 0; n < v.count() && !found; ++n)
        found = v.mission(n).shortName == mission;
    if (!found) {
        std::fprintf(stderr, "no mission %s\n", mission.c_str());
        return 1;
    }
    const std::vector<char> sides = nw::missionSides(mission);
    if (side && std::find(sides.begin(), sides.end(), side) == sides.end()) {
        std::fprintf(stderr, "%s has no side %c\n", mission.c_str(), side);
        return 1;
    }
    // The mission's run, as the front end's Play starts it.
    if (!v.startRun(mission, side ? side : sides.empty() ? 'F' : sides[0], nw::cadetMode())) {
        std::fprintf(stderr, "no mission %s\n", mission.c_str());
        return 1;
    }
    std::filesystem::create_directories(out);
    std::ofstream index(out / "index.txt");
    auto shot = [&](const std::string &name) {
        std::ofstream f(out / name, std::ios::binary);
        f << "P6\n" << screen.w << ' ' << screen.h << "\n255\n";
        for (int y = 0; y < screen.h; ++y)
            for (int x = 0; x < screen.w; ++x) {
                const uint8_t *p = screen.row(y) + x * 4;
                f.put(char(p[0])).put(char(p[1])).put(char(p[2]));
            }
    };
    static const char *const kViews[] = {"galaxy", "star-system", "ground", "relief", "model", "emblem"};
    constexpr uint64_t kTick = 50;
    auto tick = [&] {
        sys.now += kTick;
        v.update(sys.now);
    };
    // (Its loading screen first.)
    for (int k = 0; k < 2400 && !v.inBriefing() && !v.runOver(); ++k)
        tick();
    if (!v.inBriefing()) {
        std::fprintf(stderr, "%s's briefing didn't start\n", mission.c_str());
        return 1;
    }
    const uint64_t begun = sys.now;
    int step = -1;
    int shots = 0;
    uint64_t stepStart = 0;
    uint64_t lastEvery = 0;
    bool taken = false;
    std::string pending; // the step's shot not taken yet: taken as it ends
    // (At most half an hour of briefing.)
    for (int k = 0; k < 36000 && v.inBriefing(); ++k) {
        const int now = v.briefingStep();
        if (now != step) {
            step = now, stepStart = sys.now, lastEvery = sys.now, taken = false;
            const auto &script = v.briefingSteps();
            if (step >= 0 && size_t(step) < script.size()) {
                const nw::BriefingStep &st = script[size_t(step)];
                char line[256];
                std::snprintf(line, sizeof line, "step %d at %.2f s: %s%s%s%s%s clip %s page %u", step + 1,
                              double(sys.now - begun) / 1000, kViews[int(st.view)],
                              st.siteA >= 0 ? (" " + std::to_string(st.siteA) + ":" + std::to_string(st.siteB)).c_str()
                                            : "",
                              st.model.empty() ? "" : " ", st.model.c_str(), st.solid ? " solid" : "",
                              st.clip.empty() ? "-" : st.clip.c_str(), st.page);
                index << line << '\n';
            }
        }
        tick();
        char name[64];
        if (!taken && sys.now - stepStart >= uint64_t(at) && v.briefingStep() == step) {
            std::snprintf(name, sizeof name, "%s-%02d.ppm", mission.c_str(), step + 1);
            shot(name);
            index << "  " << name << '\n';
            taken = true, ++shots;
        }
        if (every > 0 && sys.now - lastEvery >= uint64_t(every) && v.briefingStep() == step) {
            lastEvery = sys.now;
            std::snprintf(name, sizeof name, "%s-%02d-%06llu.ppm", mission.c_str(), step + 1,
                          static_cast<unsigned long long>(sys.now - begun));
            shot(name);
            index << "  " << name << '\n';
            ++shots;
        }
    }
    std::printf("%s (%c): %zu steps, %d shots in %s\n", mission.c_str(), v.side(), v.briefingSteps().size(), shots,
                argv[i + 1]);
    return 0;
}

int cmdPlayCheck(int argc, char **argv) {
    namespace nw = reluva::newworlds;
    bool verbose = false;
    bool roundTrip = false;
    std::string onlySide;
    int first = 2;
    while (first < argc && argv[first][0] == '-') {
        if (std::strcmp(argv[first], "-v") == 0)
            verbose = true;
        else if (std::strcmp(argv[first], "-r") == 0)
            roundTrip = true;
        else if (std::strcmp(argv[first], "-s") == 0 && first + 1 < argc)
            onlySide = argv[++first];
        ++first;
    }
    if (argc - first < 3) {
        std::fprintf(stderr,
                     "usage: reluva-tool play-check [-v] [-r] [-s F|K|R] <mission|all> <seconds> <file.cat>...\n");
        return 2;
    }
    const std::string which = argv[first];
    const double seconds = std::strtod(argv[first + 1], nullptr);
    nw::Archives archives;
    for (int i = first + 2; i < argc; ++i) {
        auto cat = std::make_unique<nw::CatArchive>();
        if (reluva::Error err = cat->open(reluva::newworlds::fs::fromUtf8(argv[i]))) {
            std::fprintf(stderr, "%s: %s\n", argv[i], err.message.c_str());
            return 1;
        }
        archives.push_back(std::move(cat));
    }
    std::vector<std::string> missions;
    for (const auto &a : archives)
        for (const auto &e : a->entries()) {
            std::string folder;
            std::string stem;
            std::string ext;
            nw::splitName(e.name, folder, stem, ext);
            std::transform(stem.begin(), stem.end(), stem.begin(),
                           [](unsigned char c) { return char(std::toupper(c)); });
            if (e.tag == nw::cattag::kGmf && (which == "all" || stem == which) &&
                std::find(missions.begin(), missions.end(), stem) == missions.end())
                missions.push_back(stem);
        }
    // The missions that play on another's map (the tutorials, the bonus
    // missions), by their scripts.
    auto findMap = [&](const std::string &mission) -> std::string {
        for (const std::string &name : nw::missionMapNames(mission))
            for (const auto &a : archives)
                if (a->find(name))
                    return name;
        return {};
    };
    for (const nw::MissionScript &script : nw::missionScripts()) {
        std::string name = script.mission;
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return char(std::toupper(c)); });
        if (name != "GENERIC" && (which == "all" || name == which) && !findMap(name).empty() &&
            std::find(missions.begin(), missions.end(), name) == missions.end())
            missions.push_back(name);
    }
    std::sort(missions.begin(), missions.end());
    if (missions.empty()) {
        std::fprintf(stderr, "no map for %s in those archives\n", which.c_str());
        return 1;
    }
    int troubled = 0;
    for (const std::string &m : missions) {
        nw::Ground ground;
        std::string lower = m;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return char(std::tolower(c)); });
        const std::string map = findMap(m);
        if (reluva::Error err = ground.load(archives, map.empty() ? "map/" + lower + ".gmf" : map)) {
            std::printf("%s: %s\n", m.c_str(), err.message.c_str());
            continue;
        }
        for (char side : nw::missionSides(m)) {
            if (!onlySide.empty() && onlySide[0] != side)
                continue;
            nw::MissionSim sim(m, side, ground);
            sim.useModels(archives);
            // -r: halfway, a savestate loaded into a second run, which
            // must carry on exactly as the first (docs/engines/newworlds/systems/saves.md#savestates).
            std::unique_ptr<nw::MissionSim> copy;
            auto state = [](nw::MissionSim &s) {
                reluva::newworlds::save::Serializer out = reluva::newworlds::save::Serializer::saver();
                s.syncState(out);
                return out.take();
            };
            std::string roundTripResult;
            // The keys a tutorial asks for are pressed as it asks (a
            // trainee following it), a second at a time; a step waiting for
            // one of our vehicles in a zone sends the nearest such vehicle
            // there (C1's armed APC to the colony gate: it starts parked
            // like any other); the steps it waits on otherwise taken as
            // traineeStep says (in the tutorial only: elsewhere the check
            // watches the mission left to itself).
            const bool tutorial = m == "C1";
            auto second = [&](nw::MissionSim &s, double dt) {
                s.advance(dt);
                if (nw::MissionRun *run = s.run())
                    for (const nw::ScriptEvent &e : run->awaited()) {
                        if (run->finished())
                            break;
                        if (e.kind == "key")
                            s.fireScript(e);
                        else if (tutorial && (e.kind == "built" || e.kind == "count"))
                            traineeStep(s, e);
                        else if (e.kind == "inside" && e.args.size() == 2) {
                            const auto r = s.effects().zoneRect(e.args[1]);
                            const float cx = (r[0] + r[2]) / 2;
                            const float cy = (r[1] + r[3]) / 2;
                            const nw::Unit *best = nullptr;
                            float bestD = 0;
                            bool there = false;
                            for (const nw::Unit &u : s.world().units()) {
                                if (u.building || u.slot != s.playerSlot() || u.name != e.args[0])
                                    continue;
                                there |= u.x >= r[0] && u.x <= r[2] && u.y >= r[1] && u.y <= r[3];
                                const float d = maths::hypot(u.x - cx, u.y - cy);
                                if (!best || d < bestD)
                                    best = &u, bestD = d;
                            }
                            if (best && !there && !best->moving())
                                s.world().moveTo(best->id, cx, cy);
                        }
                    }
            };
            for (double t = 0; t < seconds; t += 1) {
                if (roundTrip && !copy && t >= seconds / 2) {
                    copy = std::make_unique<nw::MissionSim>(m, side, ground);
                    copy->useModels(archives);
                    reluva::newworlds::save::Serializer in = reluva::newworlds::save::Serializer::loader(state(sim));
                    copy->syncState(in);
                    if (!in.ok() || !in.atEnd())
                        roundTripResult =
                            "savestate: didn't load (" + (in.ok() ? std::string("bytes left") : in.error()) + ")";
                }
                second(sim, std::min(1.0, seconds - t));
                if (copy && roundTripResult.empty())
                    second(*copy, std::min(1.0, seconds - t));
            }
            if (copy && roundTripResult.empty()) {
                const std::vector<uint8_t> a = state(sim);
                const std::vector<uint8_t> b = state(*copy);
                size_t at = 0;
                while (at < a.size() && at < b.size() && a[at] == b[at])
                    ++at;
                roundTripResult =
                    a == b ? "savestate: loaded halfway, the same at the end"
                           : "savestate: loaded halfway, DIFFERS at the end (byte " + std::to_string(at) + ")";
            }
            troubled += roundTripResult.find("same") == std::string::npos && !roundTripResult.empty();
            const auto problems = sim.problems();
            const auto stuck = size_t(std::count_if(problems.begin(), problems.end(),
                                                    [](const std::string &p) { return p.rfind("stuck", 0) == 0; }));
            troubled += stuck > 0;
            std::printf("== %s (%c): %s; %zu stuck, %zu waiting\n", m.c_str(), side,
                        sim.won()    ? "won"
                        : sim.lost() ? "lost"
                                     : "running",
                        stuck, problems.size() - stuck);
            if (!roundTripResult.empty())
                std::printf("   %s\n", roundTripResult.c_str());
            if (verbose)
                for (const std::string &l : sim.log())
                    std::printf("   %s\n", l.c_str());
            for (const std::string &p : problems)
                std::printf("   %s\n", p.c_str());
            // What the script still waits for from the player.
            if (nw::MissionRun *run = sim.run(); run && !run->finished()) {
                std::string waits;
                for (const nw::ScriptEvent &e : run->awaited()) {
                    std::string what = e.kind;
                    for (const std::string &a : e.args)
                        what += " " + a;
                    if (waits.find(what) == std::string::npos)
                        waits += (waits.empty() ? "" : "; ") + what;
                }
                if (!waits.empty())
                    std::printf("   script waits for: %s\n", waits.c_str());
            }
        }
    }
    return troubled ? 3 : 0;
}

// Reads a mission script file (Reluva's format, mission_script.h), plays
// each mission in it through its walkthrough with the generic rules, and
// prints what it says and how it ends.
int cmdScriptCheck(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool script-check <script file>\n");
        return 2;
    }
    namespace nw = reluva::newworlds;
    std::ifstream in(reluva::newworlds::fs::fromUtf8(argv[2]), std::ios::binary);
    if (!in) {
        std::fprintf(stderr, "cannot open %s\n", argv[2]);
        return 1;
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<nw::MissionScript> scripts;
    if (reluva::Error err = nw::parseMissionScripts(text, scripts, argv[2])) {
        std::printf("doesn't read: %s\n", err.message.c_str());
        return 1;
    }
    const nw::MissionScript *generic = nw::findMissionScript("generic", 'F');
    int bad = 0;
    for (const nw::MissionScript &m : scripts) {
        nw::MissionRun run(m, generic);
        auto show = [](const std::vector<nw::MissionRun::Output> &out) {
            for (const auto &o : out) {
                switch (o.kind) {
                case nw::MissionRun::Output::kMessage:
                    std::printf("    %s: %s\n", o.sender.c_str(), o.text.c_str());
                    break;
                case nw::MissionRun::Output::kCompleted:
                    std::printf("    [objective %u complete]\n", o.objective);
                    break;
                case nw::MissionRun::Output::kRevealed:
                    std::printf("    [objective %u revealed]\n", o.objective);
                    break;
                case nw::MissionRun::Output::kWon:
                    std::printf("    [won]\n");
                    break;
                case nw::MissionRun::Output::kLost:
                    std::printf("    [lost: %u]\n", o.objective);
                    break;
                default:
                    std::printf("    [%s %s]\n", o.sender.c_str(), o.text.c_str());
                    break;
                }
            }
        };
        std::printf("mission %s (%c): %zu objectives, %zu handlers\n", m.mission.c_str(), m.side, m.objectives.size(),
                    m.handlers.size());
        for (const nw::ScriptEvent &e : run.walkthrough()) {
            std::string what = e.kind;
            for (const std::string &a : e.args)
                what += " " + a;
            double waited = 0;
            const auto out = run.walk(e, waited);
            if (waited > 0)
                std::printf("  (%.0f s of timers first)\n", waited);
            std::printf("  %s\n", what.c_str());
            show(out);
            if (run.finished())
                break;
        }
        double t = 0;
        while (!run.finished() && run.nextTimer() >= 0 && t < 7200) {
            t += run.nextTimer();
            std::printf("  (%.0f s later)\n", t);
            show(run.advance(run.nextTimer()));
        }
        std::printf("  => %s\n", run.won() ? "won" : run.finished() ? "LOST" : "not finished");
        bad += !run.won();
    }
    return bad ? 1 : 0;
}

const Commands kCommands(
    "newworlds",
    {
        {"briefing-shots", "[-s F|K|R] [-w W] [-h H] [-t ms] [-e ms] [-p pack] <mission> <out folder> <game folder>",
         "play a mission's briefing headless and write each step's screen as a PPM", cmdBriefingShots},
        {"play-check", "[-v] [-s F|K|R] <mission|all> <seconds> <file.cat>...",
         "play missions without a screen and report what gets stuck (TESTING.md#the-game-files-test)", cmdPlayCheck},
        {"script-check", "<script file>",
         "read a mission script file, play each mission in it through its walkthrough with the generic rules, and print what it says and how it ends",
         cmdScriptCheck},
    });

} // namespace
