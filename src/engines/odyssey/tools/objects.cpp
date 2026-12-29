// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey commands for a module's objects: every module's
// loaded (world/objects.h), each kind counted and each script they name
// looked for; and one module started (world/world.h), its start-up
// scripts run with a made-up player.

#include "devtools/tool.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/ncs.h"
#include "engines/odyssey/formats/nwscript.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/render/area.h"
#include "engines/odyssey/world/objects.h"
#include "engines/odyssey/world/world.h"

#include "common/fs.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
namespace odyssey = reluva::odyssey;

constexpr uint16_t kNCSType = 2010;

bool readGFF(const odyssey::kotor::Resources &resources, const std::string &resref, uint16_t type, odyssey::GFF &out) {
    std::vector<uint8_t> bytes;
    return !resources.read(resref, type, bytes) && !out.read(bytes);
}

void printObject(const odyssey::WorldObject &o) {
    std::printf("  %4u %-9s %-24s %-16s (%.2f, %.2f, %.2f)", unsigned(o.id), odyssey::objectKindName(o.kind),
                o.tag.c_str(), o.blueprint.c_str(), double(o.position[0]), double(o.position[1]),
                double(o.position[2]));
    for (const auto &[field, name] : o.scripts)
        std::printf(" %s=%s", field.c_str(), name.c_str());
    if (!o.conversation.empty())
        std::printf(" dialog=%s", o.conversation.c_str());
    std::printf("\n");
}

// The module's files read, and its objects built; an error if not.
Error loadObjects(const odyssey::kotor::Resources &resources, odyssey::GFF &ifo, odyssey::ModuleObjects &objects) {
    odyssey::GFF are;
    odyssey::GFF git;
    if (!readGFF(resources, "module", odyssey::resourceTypeOf("ifo"), ifo))
        return Error::fail("module.ifo doesn't read");
    const std::vector<odyssey::GFFStruct> &a = ifo.root().getList("Mod_Area_list");
    if (a.empty())
        return Error::fail("module.ifo names no area");
    const std::string area = a[0].getString("Area_Name");
    if (!readGFF(resources, area, odyssey::resourceTypeOf("are"), are) ||
        !readGFF(resources, area, odyssey::resourceTypeOf("git"), git))
        return Error::fail(area + "'s ARE or GIT doesn't read");
    return objects.load(ifo, are, git, [&](const std::string &resref, uint16_t type, odyssey::GFF &out) {
        return readGFF(resources, resref, type, out);
    });
}

bool openInstall(const std::filesystem::path &root, odyssey::kotor::Resources &resources) {
    std::string ini;
    if (const std::optional<std::filesystem::path> p = fs::findFile(root, "swkotor.ini")) {
        std::ifstream in(*p, std::ios::binary);
        ini.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    if (Error err = resources.open(root, ini)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    return true;
}

int cmdObjects(int argc, char **argv) {
    const bool one = argc == 5 && std::strcmp(argv[3], "-module") == 0;
    if (argc != 3 && !one) {
        std::fprintf(stderr, "usage: reluva-tool odyssey objects <game folder> [-module <name>]\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    odyssey::kotor::Resources resources;
    if (!openInstall(root, resources))
        return 1;
    const std::vector<std::string> modules = one ? std::vector<std::string>{argv[4]} : odyssey::modulesIn(root);
    size_t failures = 0;
    size_t problems = 0;
    std::map<odyssey::ObjectKind, size_t> kinds;
    size_t named = 0;
    std::set<std::string> scripts;
    std::set<std::string> missing;
    for (const std::string &module : modules) {
        if (Error err = resources.loadModule(module)) {
            ++failures;
            std::printf("%s: %s\n", module.c_str(), err.message.c_str());
            continue;
        }
        odyssey::GFF ifo;
        odyssey::ModuleObjects objects;
        const Error err = loadObjects(resources, ifo, objects);
        if (err) {
            ++failures;
            std::printf("%s: %s\n", module.c_str(), err.message.c_str());
            resources.unloadModule();
            continue;
        }
        size_t moduleMissing = 0;
        for (const odyssey::WorldObject &o : objects.objects()) {
            ++kinds[o.kind];
            for (const auto &[field, name] : o.scripts) {
                ++named;
                scripts.insert(fs::toLower(name));
                if (!resources.has(name, kNCSType)) {
                    ++moduleMissing;
                    missing.insert(module + ": " + name);
                }
            }
        }
        problems += objects.problems().size();
        std::printf("%s: area %s, %zu objects, %zu problems, %zu scripts not found\n", module.c_str(),
                    objects.areaName().c_str(), objects.objects().size(), objects.problems().size(), moduleMissing);
        for (const std::string &p : objects.problems())
            std::printf("  %s\n", p.c_str());
        if (one)
            for (const odyssey::WorldObject &o : objects.objects())
                printObject(o);
        resources.unloadModule();
    }
    for (const std::string &m : missing)
        std::printf("not found: %s\n", m.c_str());
    size_t total = 0;
    std::string byKind;
    for (const auto &[kind, n] : kinds) {
        total += n;
        byKind += std::string(byKind.empty() ? "" : ", ") + std::to_string(n) + " " + odyssey::objectKindName(kind);
    }
    std::printf("objects: %zu modules, %zu failed; %zu objects (%s); %zu scripts named, %zu different, %zu not "
                "found; %zu problems\n",
                modules.size(), failures, total, byKind.c_str(), named, scripts.size(), missing.size(), problems);
    return failures ? 1 : 0;
}

// A module started with a made-up player where its IFO puts them, then
// `seconds` let pass: each script run, each fault, and each routine called
// that isn't written, with how often.
int cmdStartup(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool odyssey startup <game folder> <module> [seconds]\n");
        return 2;
    }
    const float seconds = argc == 5 ? std::strtof(argv[4], nullptr) : 0;
    odyssey::kotor::Resources resources;
    if (!openInstall(argv[2], resources))
        return 1;
    std::vector<uint8_t> bytes;
    odyssey::NWScript routines;
    if (resources.read("nwscript", odyssey::resourceTypeOf("nss"), bytes) ||
        routines.parse(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()))) {
        std::fprintf(stderr, "nwscript.nss doesn't read\n");
        return 1;
    }
    odyssey::TwoDA globals;
    if (resources.read("globalcat", odyssey::resourceTypeOf("2da"), bytes) || globals.parse(bytes)) {
        std::fprintf(stderr, "globalcat.2da doesn't read\n");
        return 1;
    }
    if (Error err = resources.loadModule(argv[3])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    odyssey::GFF ifo;
    odyssey::ModuleObjects objects;
    if (Error err = loadObjects(resources, ifo, objects)) {
        std::fprintf(stderr, "%s: %s\n", argv[3], err.message.c_str());
        return 1;
    }
    odyssey::World world(routines, [&](const std::string &resref) -> std::shared_ptr<const odyssey::NCSScript> {
        std::vector<uint8_t> code;
        auto script = std::make_shared<odyssey::NCSScript>();
        if (resources.read(resref, kNCSType, code) || script->parse(code))
            return nullptr;
        return script;
    });
    world.setGlobals(globals);
    world.load(objects);
    const odyssey::GFFStruct &top = ifo.root();
    world.addPlayer({top.getFloat("Mod_Entry_X"), top.getFloat("Mod_Entry_Y"), top.getFloat("Mod_Entry_Z")},
                    {top.getFloat("Mod_Entry_Dir_X"), top.getFloat("Mod_Entry_Dir_Y"), 0});
    world.start();
    if (seconds > 0)
        world.advance(seconds);
    for (const std::string &line : world.log())
        std::printf("%s\n", line.c_str());
    size_t calls = 0;
    for (const auto &[name, n] : world.calls())
        calls += n;
    size_t missed = 0;
    for (const auto &[name, n] : world.notWritten()) {
        missed += n;
        std::printf("not written: %s, %zu\n", name.c_str(), n);
    }
    size_t stopped = 0;
    size_t runs = 0;
    for (const std::string &line : world.log()) {
        stopped += line.starts_with("  stopped:");
        runs += !line.starts_with(" ");
    }
    std::printf("startup: %s, %zu objects, %zu runs, %zu stopped, %zu calls to %zu routines, %zu to %zu not "
                "written\n",
                argv[3], world.objects().size(), runs, stopped, calls, world.calls().size(), missed,
                world.notWritten().size());
    return 0;
}

const Commands kCommands("odyssey",
                         {
                             {"startup", "<game folder> <module> [seconds]",
                              "start a module as the game does, with a made-up player: its start-up scripts run on "
                              "its objects, then `seconds` let pass; list each script run and each routine called "
                              "that isn't written",
                              cmdStartup},
                             {"objects", "<game folder> [-module <name>]",
                              "load every module's objects as its IFO, its area's ARE and GIT and their blueprints "
                              "give them, and look for each script they name; -module lists one module's objects",
                              cmdObjects},
                         });

} // namespace
