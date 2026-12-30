// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that loads every module's area as the
// data viewer's area page does (render/area.h), with a renderer that only
// counts, so that the gate needs no window: each room, walkmesh, object,
// model and texture it finds, and each object posed once.

#include "devtools/tool.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/game/reach.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/render/area.h"
#include "engines/odyssey/tools/checks.h"

#include "common/fs.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

bool openResources(const std::filesystem::path &root, odyssey::kotor::Resources &resources) {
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

// The rooms reached from the module's entry, by the player's steps, with
// its doors as the GIT has them, then with every one opened, locked or
// not, as a plot's conversation or fight would open them.
int cmdReach(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool odyssey reach <game folder> <module>\n");
        return 2;
    }
    odyssey::kotor::Resources resources;
    if (!openResources(argv[2], resources))
        return 1;
    odyssey::tools::CountingRenderer renderer;
    odyssey::TextureCache textures(resources, renderer);
    odyssey::Area area(resources, nullptr);
    area.load(argv[3], renderer, textures);
    if (!area.error().empty()) {
        std::fprintf(stderr, "%s: %s\n", argv[3], area.error().c_str());
        return 1;
    }
    size_t walkable = 0;
    for (const auto &r : area.rooms())
        walkable += r.walkable;
    size_t locked = 0;
    for (const auto &d : area.doors())
        locked += d.locked;
    std::printf("%s: area %s, %zu rooms to walk in, %zu doors (%zu locked)\n", argv[3], area.area().c_str(), walkable,
                area.doors().size(), locked);
    const gfx::Vec3 &e = area.entry();
    const std::array<float, 3> start{e[0], e[1], e[2]};
    size_t lastReached = 0;
    for (const bool allOpen : {false, true}) {
        if (allOpen) {
            for (size_t i = 0; i < area.doors().size(); ++i)
                area.openDoor(int(i), true);
            area.update(60);
        }
        const odyssey::Reach r = odyssey::reach(area, start);
        size_t reached = 0;
        std::string missed;
        for (size_t i = 0; i < area.rooms().size(); ++i) {
            if (!area.rooms()[i].walkable)
                continue;
            if (r.rooms[i])
                ++reached;
            else
                missed += " " + area.rooms()[i].name;
        }
        std::printf("doors %s: %zu of %zu rooms reached, %zu places%s%s\n", allOpen ? "all open" : "as placed", reached,
                    walkable, r.places, missed.empty() ? "" : "; not:", missed.c_str());
        lastReached = reached;
    }
    // Each door to another module, and where its link puts the player there.
    std::vector<odyssey::Area::Door> links;
    for (const auto &d : area.doors())
        if (!d.linkedModule.empty())
            links.push_back(d);
    area.release();
    resources.unloadModule();
    bool linksFound = true;
    for (const auto &d : links) {
        odyssey::Area there(resources, nullptr);
        there.load(d.linkedModule, renderer, textures);
        const std::optional<odyssey::Area::Waypoint> to =
            there.error().empty() ? there.linkTarget(d.linkedTo) : std::nullopt;
        const std::optional<float> ground =
            to ? there.groundAt(to->position[0], to->position[1], to->position[2] + 0.5f, 1.0f) : std::nullopt;
        if (to)
            std::printf("door %s: to %s, %s at %.2f %.2f %.2f, %s\n", d.tag.c_str(), d.linkedModule.c_str(),
                        d.linkedTo.c_str(), to->position[0], to->position[1], to->position[2],
                        ground ? "on the ground" : "off the ground");
        else
            std::printf("door %s: to %s, %s not found\n", d.tag.c_str(), d.linkedModule.c_str(), d.linkedTo.c_str());
        linksFound = linksFound && ground;
        there.release();
        resources.unloadModule();
    }
    return lastReached == walkable && linksFound ? 0 : 1;
}

int cmdAreas(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey areas <game folder> [-problems]\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    const bool showProblems = argc > 3 && std::strcmp(argv[3], "-problems") == 0;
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
    odyssey::TalkTable talk;
    const std::optional<std::filesystem::path> tlk = fs::findFile(root, "dialog.tlk");
    const bool haveTalk = tlk && !talk.open(*tlk);

    odyssey::tools::CountingRenderer renderer;
    odyssey::TextureCache textures(resources, renderer);
    const std::vector<std::string> modules = odyssey::modulesIn(root);
    size_t failures = 0;
    size_t rooms = 0;
    size_t placed = 0;
    size_t walkFaces = 0;
    size_t models = 0;
    size_t missingModels = 0;
    size_t problems = 0;
    for (const std::string &module : modules) {
        odyssey::Area area(resources, haveTalk ? &talk : nullptr);
        textures.release();
        area.load(module, renderer, textures);
        if (!area.error().empty()) {
            ++failures;
            std::printf("%s: %s\n", module.c_str(), area.error().c_str());
            resources.unloadModule();
            continue;
        }
        size_t faces = 0;
        for (const auto &w : area.walkmeshes())
            faces += w.faces;
        size_t roomless = 0;
        for (const auto &r : area.rooms())
            roomless += r.model == nullptr;
        // Posed as the page first shows them, to run each animation's keys
        // and each skin.
        for (const auto &p : area.placed()) {
            p.model->pose(p.animation, 0.5f);
            if (p.head)
                p.head->pose(p.head->findAnimation("pause1"), 0.5f);
        }
        std::printf("%s: area %s, %zu rooms (%zu with no model), %zu walkmeshes of %zu faces, %zu objects, "
                    "%zu models (%zu not read), %zu textures not found, %zu problems\n",
                    module.c_str(), area.area().c_str(), area.rooms().size(), roomless, area.walkmeshes().size(), faces,
                    area.placed().size(), area.models().size(), area.modelsMissing(), textures.missing(),
                    area.problems().size());
        if (showProblems) {
            for (const std::string &p : area.problems())
                std::printf("  %s\n", p.c_str());
            for (const std::string &t : textures.missingNames())
                std::printf("  texture %s isn't found\n", t.c_str());
        }
        rooms += area.rooms().size();
        placed += area.placed().size();
        walkFaces += faces;
        models += area.models().size();
        missingModels += area.modelsMissing();
        problems += area.problems().size();
        area.release();
        resources.unloadModule();
    }
    std::printf("areas: %zu modules, %zu rooms, %zu walkmesh faces, %zu objects, %zu models (%zu not read), %zu "
                "problems; %zu failures\n",
                modules.size(), rooms, walkFaces, placed, models, missingModels, problems, failures);
    return failures ? 1 : 0;
}

const Commands kCommands("odyssey",
                         {
                             {"areas", "<game folder> [-problems]",
                              "load every module's area as the data viewer's area page does, with its rooms, "
                              "walkmeshes and objects; -problems lists what each left out",
                              cmdAreas},
                             {"reach", "<game folder> <module>",
                              "the rooms of a module's area the player can run to from its entry, with its doors "
                              "as placed and then all open, and where each door to another module leads",
                              cmdReach},
                         });

} // namespace
