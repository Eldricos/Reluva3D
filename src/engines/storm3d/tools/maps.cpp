// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's commands for Star Trek: Armada's maps
// (docs/engines/storm3d/games/armada/formats/bzn.md).
//
//   reluva-tool storm3d bzn <game folder> <name.bzn>
//   reluva-tool storm3d bzn-check <game folder>
//   reluva-tool storm3d program-save <game folder> <file.sav>
//   reluva-tool storm3d mission-rules <game folder> <name.bzn>

#include "common/text.h"
#include "devtools/tool.h"
#include "engines/storm3d/formats/bzn.h"
#include "engines/storm3d/formats/program_save.h"
#include "engines/storm3d/game_files.h"
#include "engines/storm3d/play/mission_scripts.h"

#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace {

using reluva::Error;
using reluva::storm3d::BznMap;
using reluva::storm3d::GameFiles;

// A map by name, with or without "bzn/" and ".bzn".
Error readMap(const GameFiles &files, std::string name, BznMap &map) {
    if (!reluva::text::hasSuffixIgnoreCase(name, ".bzn"))
        name += ".bzn";
    std::vector<uint8_t> data;
    if (files.read(name, data) && files.read("bzn/" + name, data))
        return Error::fail(name + " isn't in the install");
    return map.parse(data);
}

int cmdBzn(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool storm3d bzn <game folder> <name.bzn> [object name]\n");
        return 2;
    }
    GameFiles files;
    BznMap map;
    Error err = files.open(argv[2]);
    if (!err)
        err = readMap(files, argv[3], map);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    if (argc > 4) {
        // One object's fields, each by its type: what isn't worked out yet,
        // set beside another map's.
        for (const BznMap::Object &o : map.objects) {
            if (!reluva::text::equalsIgnoreCase(o.label, argv[4]))
                continue;
            std::printf("%s \"%s\":\n", o.odf.c_str(), o.label.c_str());
            for (size_t i = o.firstField; i < o.firstField + o.fieldCount && i < map.fields.size(); ++i) {
                const BznMap::Field &f = map.fields[i];
                std::string value;
                for (size_t k = 0; k + 4 <= f.data.size() && k < 48; k += 4) {
                    uint32_t w = 0;
                    std::memcpy(&w, f.data.data() + k, 4);
                    float r = 0;
                    std::memcpy(&r, &w, 4);
                    value += f.type == BznMap::kFloat || f.type == BznMap::kVector
                                 ? reluva::text::format(" %g", double(r))
                                 : reluva::text::format(" 0x%x", w);
                }
                if (f.type == 7 || f.type == 1)
                    value = " \"" + std::string(f.data.begin(), std::find(f.data.begin(), f.data.end(), 0)) + "\"";
                std::printf("  %3zu type %u, %zu bytes:%s\n", i - o.firstField, f.type, f.data.size(), value.c_str());
            }
        }
        return 0;
    }
    std::printf("version %d, \"%s\" (saved as %s), %zu fields\n", map.version, map.description.c_str(),
                map.name.c_str(), map.fields.size());
    std::printf("area: x %g to %g, y %g to %g, z %g to %g\n", map.area[0], map.area[1], map.area[2], map.area[3],
                map.area[4], map.area[5]);
    std::printf("light %g %g %g; background %s; tech tree %s; race %s\n", map.light[0], map.light[1], map.light[2],
                map.background.c_str(), map.techTree.c_str(), map.race.c_str());
    for (const std::string &s : map.scripts)
        std::printf("script %s\n", s.c_str());
    for (size_t p = 0; p < map.players.size(); ++p) {
        const BznMap::PlayerStart &s = map.players[p];
        std::printf("player %zu: dilithium %g of %g, crew %g of %g, officers' limit %d, colours %d and %d\n", p,
                    s.dilithium, s.maxDilithium, s.crew, s.maxCrew, s.officerLimit, s.teamColour, s.mapColour);
    }
    std::printf("%zu objects:\n", map.objects.size());
    for (const BznMap::Object &o : map.objects) {
        std::printf("  %-10s team %d at %9.1f %8.1f %9.1f  %s (%zu fields)", o.odf.c_str(), o.team, o.position[0],
                    o.position[1], o.position[2], o.label.c_str(), o.fieldCount);
        if (const auto crew = map.crewOf(o))
            std::printf(" crew %g", *crew);
        if (const auto health = map.healthOf(o))
            std::printf(" shields %g", *health);
        std::printf("\n");
    }
    std::printf("%zu paths:\n", map.paths.size());
    for (const BznMap::Path &p : map.paths)
        std::printf("  %-16s %zu points, from %.1f %.1f %.1f (kind %u)\n", p.name.c_str(), p.points.size(),
                    p.points.empty() ? 0.0f : p.points[0][0], p.points.empty() ? 0.0f : p.points[0][1],
                    p.points.empty() ? 0.0f : p.points[0][2], p.kind);
    return 0;
}

int cmdBznCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool storm3d bzn-check <game folder>\n");
        return 2;
    }
    GameFiles files;
    if (Error err = files.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    int read = 0;
    int failed = 0;
    size_t objects = 0;
    size_t paths = 0;
    int withPlayers = 0;
    std::map<std::string, int> definitions; // how many maps place each
    for (const std::string &name : files.list()) {
        if (!reluva::text::hasSuffixIgnoreCase(name, ".bzn"))
            continue;
        BznMap map;
        if (Error err = readMap(files, name, map)) {
            std::printf("%s: %s\n", name.c_str(), err.message.c_str());
            ++failed;
            continue;
        }
        ++read;
        objects += map.objects.size();
        paths += map.paths.size();
        withPlayers += map.players.empty() ? 0 : 1;
        std::map<std::string, bool> here;
        for (const BznMap::Object &o : map.objects)
            here[reluva::text::toLower(o.odf)] = true;
        for (const auto &[odf, yes] : here)
            ++definitions[odf];
    }
    std::printf("%d maps read, %d failed; %zu objects of %zu definitions, %zu paths; players' counters in %d\n", read,
                failed, objects, definitions.size(), paths, withPlayers);
    return failed ? 1 : 0;
}

int cmdProgramSave(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(
            stderr,
            "usage: reluva-tool storm3d program-save <game folder> <file.sav> [-fields | -rewrite <file.sav>]\n");
        return 2;
    }
    GameFiles files;
    if (Error err = files.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::ifstream in(argv[3], std::ios::binary);
    const std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const reluva::storm3d::Odf::Loader loader = [&files](std::string_view name, std::string &text) {
        std::vector<uint8_t> bytes;
        if (Error err = files.read(name, bytes))
            return err;
        text.assign(bytes.begin(), bytes.end());
        return Error::success();
    };
    reluva::storm3d::ProgramSave save;
    std::vector<std::string> trace;
    if (Error err = save.parse(data, loader, trace)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    // -fields: each field by name; -rewrite <file>: the save written again
    // from what was read.
    for (int a = 4; a < argc; ++a) {
        if (std::string(argv[a]) == "-fields") {
            for (const std::string &line : trace)
                std::printf("%s\n", line.c_str());
            return 0;
        }
        if (std::string(argv[a]) == "-rewrite" && a + 1 < argc) {
            const std::vector<uint8_t> out = save.write(loader);
            std::ofstream file(argv[a + 1], std::ios::binary);
            file.write(reinterpret_cast<const char *>(out.data()), std::streamsize(out.size()));
            return file ? 0 : 1;
        }
    }
    std::printf("\"%s\": %s, campaign %d mission %d, run %d, at %.2f s; %s, %s\n", save.description.c_str(),
                save.map.c_str(), save.campaign, save.mission, save.runType, double(save.clock), save.techTree.c_str(),
                save.race.c_str());
    std::map<std::string, int> classes;
    for (const reluva::storm3d::ProgramSave::Object &o : save.objects)
        ++classes[o.classLabel];
    std::printf("%zu objects:", save.objects.size());
    for (const auto &[c, n] : classes)
        std::printf(" %s %d", c.c_str(), n);
    std::printf("\n");
    for (const reluva::storm3d::ProgramSave::Object &o : save.objects)
        if (o.craft)
            std::printf("  %s \"%s\" %08x team %d: shields %g of %g, crew %g, energy %g, speed %.1f, pace %d%s%s\n",
                        o.head.odf.c_str(), o.head.label.c_str(), o.head.handle, o.head.team, double(o.health),
                        double(o.maxHealth), double(o.crew), double(o.energy),
                        std::hypot(double(o.velocity[0]), double(o.velocity[1]), double(o.velocity[2])), o.speedState,
                        o.enginesActive ? "" : ", engines off", o.specialForces ? ", special forces" : "");
    for (const reluva::storm3d::ProgramSave::Object &o : save.objects) {
        if (!o.building.empty() || !o.queued.empty()) {
            std::string list;
            for (const std::string &q : o.queued)
                list += " " + q;
            std::printf("  %s \"%s\" builds %s, done at %g; list:%s\n", o.head.odf.c_str(), o.head.label.c_str(),
                        o.building.c_str(), double(o.buildDone), list.c_str());
        }
        if (o.classLabel == "freighter")
            std::printf("  %s \"%s\" carries %g, moon %08x, station %08x\n", o.head.odf.c_str(), o.head.label.c_str(),
                        double(o.cargo), uint32_t(o.moon), uint32_t(o.station));
        if (o.classLabel == "constructionrig")
            std::printf("  %s \"%s\" site (%.1f, %.1f, %.1f)\n", o.head.odf.c_str(), o.head.label.c_str(),
                        double(o.site[0]), double(o.site[1]), double(o.site[2]));
    }
    for (size_t p = 0; p < save.players.size(); ++p) {
        std::string stances;
        for (int32_t r : save.players[p].relations)
            stances += std::to_string(r);
        std::printf("player %zu: dilithium %g, crew %g, officers %d, to each player %s\n", p,
                    double(save.players[p].dilithium), double(save.players[p].crew), save.players[p].officers,
                    stances.c_str());
    }
    std::printf("%s: %s, %s; %d processes%s%s\n", save.missionClass.c_str(), save.scripts.c_str(), save.rules.c_str(),
                save.processes, save.done ? ", done" : "", save.failed ? ", failed" : "");
    std::printf("%d areas, %zu paths, %d shots, %d explosions, %d effects, %zu computer players, %zu script values, "
                "%d ghosts; difficulty %d, objectives %s\n",
                save.areas, save.paths.size(), save.shots, save.explosions, save.effects, save.computers.size(),
                save.scriptValues.size(), save.ghosts, save.difficulty, save.objectives.c_str());
    // Each process by its unit: alert, command and what it's going for.
    for (const reluva::storm3d::ProgramSave::Process &p : save.processList) {
        std::string unit = "?";
        for (const reluva::storm3d::ProgramSave::Object &o : save.objects)
            if (o.address == p.owner)
                unit = o.head.odf + " \"" + o.head.label + "\"";
        std::printf(
            "  process of %s: alert %d, command %d (then %d), target %08x, firing at %08x, going to %08x, queued at %08x, "
            "building %d, destination (%.1f, %.1f, %.1f)\n",
            unit.c_str(), p.alert, p.command, p.returnTo, uint32_t(p.target), uint32_t(p.fireAt),
            uint32_t(p.gotoObject), uint32_t(p.queueDestination), p.buildingState, double(p.destination[0]),
            double(p.destination[1]), double(p.destination[2]));
    }
    size_t seen = 0;
    for (uint32_t w : save.shroud)
        seen += (w >> 1) & 1;
    std::printf("shroud: resolution %d, %zu cells, %zu seen by team 1\n", save.shroudResolution, save.shroud.size(),
                seen);
    return 0;
}

// A mission's rules, made by its scripts' start-up with no game behind
// them, each with what its condition and action call of the game.
int cmdMissionRules(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool storm3d mission-rules <game folder> <name.bzn>\n");
        return 2;
    }
    GameFiles files;
    BznMap map;
    Error err = files.open(argv[2]);
    if (!err)
        err = readMap(files, argv[3], map);
    if (!err && map.scripts.size() != 2)
        err = Error::fail("the map names no mission scripts");
    std::vector<uint8_t> script;
    std::vector<uint8_t> rules;
    if (!err)
        err = files.read("missions/" + map.scripts[0], script);
    if (!err)
        err = files.read("missions/" + map.scripts[1], rules);
    reluva::storm3d::MissionScripts scripts;
    scripts.readFile = [&files](const std::string &path, std::vector<uint8_t> &data) { return files.read(path, data); };
    // No game behind them: each call gets an address of scratch memory, so
    // one whose result is a reference (GetLocation) reads zeros, not faults.
    scripts.game = [](const std::string &, const reluva::storm3d::MissionScripts::Arguments &args) {
        return std::optional<uint32_t>(args.scratch);
    };
    if (!err)
        err = scripts.load(map.scripts[0].substr(0, map.scripts[0].size() - 5), script, rules);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    auto line = [](const std::vector<std::string> &calls) {
        std::string out;
        for (const std::string &c : calls)
            out += (out.empty() ? "" : ", ") + c;
        return out;
    };
    for (const auto &r : scripts.rules()) {
        std::printf("%s%s\n", r.name.c_str(), r.team ? (" (player " + std::to_string(*r.team) + ")").c_str() : "");
        std::printf("  when: %s\n", line(r.condition).c_str());
        std::printf("  then: %s\n", line(r.action).c_str());
    }
    return 0;
}

const reluva::tool::Commands kCommands(
    "storm3d",
    {
        {"bzn", "<game folder> <name.bzn> [object name]",
         "a map: its settings, its objects (definition, team, position, name), its scripts and paths; or, given "
         "an object's name, its fields",
         cmdBzn},
        {"bzn-check", "<game folder>", "read every map and report what fails", cmdBznCheck},
        {"program-save", "<game folder> <file.sav>",
         "a game the program saved, read whole: its settings, objects, players, mission and the rest", cmdProgramSave},
        {"mission-rules", "<game folder> <name.bzn>",
         "a mission's rules as its scripts make them, each with the game functions its condition and action call and the "
         "text they pass",
         cmdMissionRules},
    });

} // namespace
