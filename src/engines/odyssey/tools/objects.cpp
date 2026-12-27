// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that loads every module's objects
// (world/objects.h): each kind counted, and each script they name looked
// for in the search with the module loaded.

#include "devtools/tool.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/pages/area.h"
#include "engines/odyssey/world/objects.h"

#include "common/fs.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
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

int cmdObjects(int argc, char **argv) {
    const bool one = argc == 5 && std::strcmp(argv[3], "-module") == 0;
    if (argc != 3 && !one) {
        std::fprintf(stderr, "usage: reluva-tool odyssey objects <game folder> [-module <name>]\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    std::string ini;
    if (const std::optional<std::filesystem::path> p = fs::findFile(root, "swkotor.ini")) {
        std::ifstream in(*p, std::ios::binary);
        ini.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    odyssey::kotor::Resources resources;
    if (Error err = resources.open(root, ini)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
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
        odyssey::GFF are;
        odyssey::GFF git;
        odyssey::ModuleObjects objects;
        Error err;
        if (!readGFF(resources, "module", odyssey::resourceTypeOf("ifo"), ifo))
            err = Error::fail("module.ifo doesn't read");
        else if (const std::vector<odyssey::GFFStruct> &a = ifo.root().getList("Mod_Area_list"); a.empty())
            err = Error::fail("module.ifo names no area");
        else if (const std::string area = a[0].getString("Area_Name");
                 !readGFF(resources, area, odyssey::resourceTypeOf("are"), are) ||
                 !readGFF(resources, area, odyssey::resourceTypeOf("git"), git))
            err = Error::fail(area + "'s ARE or GIT doesn't read");
        else
            err = objects.load(ifo, are, git, [&](const std::string &resref, uint16_t type, odyssey::GFF &out) {
                return readGFF(resources, resref, type, out);
            });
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

const Commands kCommands("odyssey",
                         {
                             {"objects", "<game folder> [-module <name>]",
                              "load every module's objects as its IFO, its area's ARE and GIT and their blueprints "
                              "give them, and look for each script they name; -module lists one module's objects",
                              cmdObjects},
                         });

} // namespace
