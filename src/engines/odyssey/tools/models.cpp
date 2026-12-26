// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command for a model: its tree, each node's place
// and kind, and its animations with each node's keys, to read beside
// mdl.md.

#include "devtools/tool.h"
#include "engines/odyssey/formats/mdl.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::tool;

void printController(const odyssey::MDLController &c, int indent) {
    std::printf("%*scontroller %u: %zu keys of %zu values%s%s", indent, "", c.type, c.rows(), c.width,
                c.bezier ? ", bezier" : "", c.packed ? ", packed" : "");
    const size_t shown = c.rows() < 3 ? c.rows() : 3;
    for (size_t r = 0; r < shown; ++r) {
        std::printf("%s %.4g:", r ? ";" : "", double(c.times[r]));
        for (size_t i = 0; i < c.width && i < 4; ++i)
            std::printf(" %.4g", double(c.values[r * c.width + i]));
    }
    std::printf("%s\n", c.rows() > shown ? " ..." : "");
}

void printNode(const odyssey::Model &m, const odyssey::MDLNode &n, int indent) {
    std::printf("%*s%s (0x%x, number %u, supernode %u) at (%.4g, %.4g, %.4g) turned (%.4g, %.4g, %.4g, %.4g)", indent,
                "", n.name.c_str(), n.flags, n.number, n.supernode, double(n.position[0]), double(n.position[1]),
                double(n.position[2]), double(n.orientation[0]), double(n.orientation[1]), double(n.orientation[2]),
                double(n.orientation[3]));
    if (n.mesh)
        std::printf(", %zu faces, %zu vertices, texture %s, lightmap %s%s", n.mesh->faces.size(),
                    n.mesh->positions.size(), n.mesh->texture.c_str(), n.mesh->lightmap.c_str(),
                    n.mesh->render ? "" : ", not drawn");
    std::printf("\n");
    if (n.mesh && !n.mesh->slotNodes.empty()) {
        std::printf("%*s  %zu bones:", indent, "", n.mesh->slotNodes.size());
        for (size_t s = 0; s < n.mesh->slotNodes.size(); ++s) {
            const uint16_t node = n.mesh->slotNodes[s];
            const auto &t = n.mesh->slotTurns[s];
            const auto &v = n.mesh->slotMoves[s];
            std::printf(" [%s turned (%.4g, %.4g, %.4g, %.4g) moved (%.4g, %.4g, %.4g)]",
                        node < m.nodes().size() ? m.nodes()[node].name.c_str() : "none", double(t[0]), double(t[1]),
                        double(t[2]), double(t[3]), double(v[0]), double(v[1]), double(v[2]));
        }
        std::printf("\n");
    }
}

int cmdModel(int argc, char **argv) {
    if (argc < 3 || argc > 5) {
        std::fprintf(stderr, "usage: reluva-tool odyssey model <file.mdl> [<file.mdx>] [-keys]\n");
        return 2;
    }
    const bool keys = std::strcmp(argv[argc - 1], "-keys") == 0;
    Bytes mdl;
    Bytes mdx;
    if (!readFile(argv[2], mdl)) {
        std::fprintf(stderr, "%s can't be read\n", argv[2]);
        return 1;
    }
    if (argc - keys > 3 && !readFile(argv[3], mdx)) {
        std::fprintf(stderr, "%s can't be read\n", argv[3]);
        return 1;
    }
    odyssey::Model model;
    if (Error err = model.load(mdl, mdx)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    std::printf("%s, supermodel %s, classification %u, animation scale %g, %zu nodes, %zu animations\n",
                model.name().c_str(), model.supermodel().empty() ? "none" : model.supermodel().c_str(),
                model.classification(), double(model.animationScale()), model.nodes().size(),
                model.animations().size());
    const auto depth = [](const std::vector<odyssey::MDLNode> &nodes, size_t i) {
        int d = 0;
        for (int p = nodes[i].parent; p >= 0; p = nodes[size_t(p)].parent)
            ++d;
        return d;
    };
    for (size_t i = 0; i < model.nodes().size(); ++i) {
        printNode(model, model.nodes()[i], 2 + 2 * depth(model.nodes(), i));
        if (keys)
            for (const odyssey::MDLController &c : model.nodes()[i].controllers)
                printController(c, 4 + 2 * depth(model.nodes(), i));
    }
    for (const odyssey::MDLAnimation &a : model.animations()) {
        std::printf("animation %s: %.4g s, transition %.4g, root %s, %zu nodes, %zu events\n", a.name.c_str(),
                    double(a.length), double(a.transition), a.root.c_str(), a.nodes.size(), a.events.size());
        if (!keys)
            continue;
        for (size_t i = 0; i < a.nodes.size(); ++i) {
            if (a.nodes[i].controllers.empty())
                continue;
            std::printf("%*s%s\n", 2 + 2 * depth(a.nodes, i), "", a.nodes[i].name.c_str());
            for (const odyssey::MDLController &c : a.nodes[i].controllers)
                printController(c, 4 + 2 * depth(a.nodes, i));
        }
    }
    return 0;
}

const Commands kCommands("odyssey",
                         {
                             {"model", "<file.mdl> [<file.mdx>] [-keys]",
                              "print a model's tree, each node's place and kind, and its animations; -keys adds each "
                              "node's keys, the first three of each controller",
                              cmdModel},
                         });

} // namespace
