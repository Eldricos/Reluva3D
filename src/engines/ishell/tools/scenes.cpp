// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's iShell command for QuickTime VR scenes.

#include "devtools/tool.h"
#include "engines/ishell/game/panorama.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace {

using namespace reluva;
using namespace reluva::ishell;
using namespace reluva::tool;

int list(const char *file) {
    Scene scene;
    if (Error err = scene.open(file)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("%dx%d, %zu nodes, begins at %d\n", scene.width(), scene.height(), scene.nodes().size(),
                scene.defaultNode());
    int failed = 0;
    for (const SceneNode &node : scene.nodes()) {
        Surface picture;
        Surface hotSpots;
        const Error err = scene.readPictures(node, picture, hotSpots);
        failed += err ? 1 : 0;
        std::printf("%4d %s %4dx%-4d", node.id, node.around ? "around" : "still ", picture.w, picture.h);
        if (node.around)
            std::printf(" tilt %.1f to %.1f, view %.1f to %.1f, at %.2f %.2f %.2f", double(node.minTilt),
                        double(node.maxTilt), double(node.minFov), double(node.maxFov), double(node.pan),
                        double(node.tilt), double(node.fov));
        std::printf(", hot spots");
        for (const SceneHotSpot &spot : node.hotSpots)
            if (spot.toNode)
                std::printf(" %d:%s (%d)", spot.id, spot.name.c_str(), spot.toNode);
            else
                std::printf(" %d:%s", spot.id, spot.name.c_str());
        std::printf("%s%s\n", err ? " ! " : "", err.message.c_str());
    }
    return failed ? 1 : 0;
}

int cmdScene(int argc, char **argv) {
    if (argc != 3 && argc != 8) {
        std::fprintf(stderr, "usage: reluva-tool ishell scene <file.scene> [<node> <pan> <tilt> <fov> <out.png>]\n");
        return 2;
    }
    if (argc == 3)
        return list(argv[2]);
    Panorama panorama;
    if (Error err = panorama.open(argv[2], std::atoi(argv[3]))) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    // The width of the view first, as it limits the tilt.
    for (const int which : {2, 1, 0})
        panorama.setAngle(which, std::atof(argv[4 + which]), false);
    panorama.idle(0);
    const Surface &view = *panorama.picture();
    const std::vector<uint8_t> data = image::encodePng({view.w, view.h, view.pixels});
    std::ofstream out(argv[7], std::ios::binary);
    out.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    return out ? 0 : 1;
}

const Commands kCommands("ishell", {{"scene", "<file.scene> [<node> <pan> <tilt> <fov> <out.png>]",
                                     "list a scene's nodes, reading every picture, or draw one's view", cmdScene}});

} // namespace
