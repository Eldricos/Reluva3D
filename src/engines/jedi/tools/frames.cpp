// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Jedi engine command for the levels as they're drawn: puts
// the camera where it's told, and takes pictures.

#include "devtools/tool.h"
#include "engines/jedi/formats/settings.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/pages/describe.h"
#include "engines/jedi/tools/shots.h"
#include "engines/jedi/world/renderer.h"
#include "engines/jedi/world/scene.h"
#include "engines/jedi/world/view.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace jedi = reluva::jedi;

constexpr const char *kUsage =
    "usage: reluva-tool jedi frames <install> <level> [--difficulty <1 to 3>] [--empty]\n"
    "                               [--size <0 to 9>] [--detail <0 to 2>]\n"
    "                               [--ships <0 to 3>] [--scale <1 to 16>]\n"
    "                               [--wide <columns>] [--shots <folder>]\n"
    "                               [<x>,<y>,<z>,<yaw>,<pitch>]...\n"
    "  level: its name, such as SECBASE\n"
    "  --empty: with nothing standing in it\n"
    "  --size, --detail, --ships: as the game's settings, 0 the largest or the most\n"
    "  --scale: how many times as large as 320 by 200, in finer numbers\n"
    "  --wide: how many columns the screen has, 320 as the original's; more show more at the sides\n"
    "  --shots: where the pictures go, named by their number; without it only their\n"
    "           checksums are told\n"
    "  places of the camera: distances as the level's, y growing downwards, and angles in\n"
    "  16384ths of a turn; without any, where the player starts\n";

bool parseCamera(const char *text, jedi::Camera &out) {
    double x = 0;
    double y = 0;
    double z = 0;
    if (std::sscanf(text, "%lf,%lf,%lf,%d,%d", &x, &y, &z, &out.yaw, &out.pitch) != 5)
        return false;
    const auto toFixed = [](double value) { return jedi::Fixed(value * jedi::kOne); };
    out.place = {toFixed(x), toFixed(y), toFixed(z)};
    return true;
}

int cmdFrames(int argc, char **argv) {
    int difficulty = 1;
    bool isEmpty = false;
    int size = 0;
    int detail = 0;
    int plainness = 0;
    jedi::ScreenSize on;
    std::filesystem::path shots;
    std::vector<jedi::Camera> cameras;
    for (int i = 4; i < argc; ++i) {
        jedi::Camera camera;
        if (!std::strcmp(argv[i], "--difficulty") && i + 1 < argc) {
            difficulty = std::atoi(argv[++i]);
        } else if (!std::strcmp(argv[i], "--size") && i + 1 < argc) {
            size = std::atoi(argv[++i]);
        } else if (!std::strcmp(argv[i], "--detail") && i + 1 < argc) {
            detail = std::clamp(std::atoi(argv[++i]), 0, jedi::GameSettings::kMaxGraphicDetail);
        } else if (!std::strcmp(argv[i], "--ships") && i + 1 < argc) {
            plainness = std::atoi(argv[++i]);
        } else if (!std::strcmp(argv[i], "--scale") && i + 1 < argc) {
            on.scale = std::clamp(std::atoi(argv[++i]), 1, 16);
        } else if (!std::strcmp(argv[i], "--wide") && i + 1 < argc) {
            on.width = std::clamp(std::atoi(argv[++i]), jedi::kScreenWidth, 4 * jedi::kScreenWidth) & ~1;
        } else if (!std::strcmp(argv[i], "--shots") && i + 1 < argc) {
            shots = argv[++i];
        } else if (!std::strcmp(argv[i], "--empty")) {
            isEmpty = true;
        } else if (parseCamera(argv[i], camera)) {
            cameras.push_back(camera);
        } else {
            std::fprintf(stderr, "no such option or place: %s\n", argv[i]);
            argc = 0;
        }
    }
    if (argc < 4) {
        std::fprintf(stderr, "%s", kUsage);
        return 2;
    }
    jedi::GameFiles files;
    Error err = files.open(argv[2]);
    jedi::Scene scene;
    if (!err)
        err = jedi::loadScene(files, argv[3], difficulty, scene);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    if (isEmpty)
        for (size_t i = 0; i < scene.objects.size(); ++i)
            scene.moveObject(int(i), -1);
    if (cameras.empty())
        cameras.push_back(jedi::cameraAtStart(scene));
    jedi::ShotSystem system;
    system.setPalette(scene.palette.colors().data(), 0, 256);
    jedi::SceneRenderer renderer(scene);
    renderer.set({jedi::frameOfSize(size, on), 1 << detail, plainness});
    reluva::Surface screen;
    screen.create(on.w(), on.h(), reluva::PixelFormat::kCLUT8);
    for (size_t i = 0; i < cameras.size(); ++i) {
        jedi::Camera &camera = cameras[i];
        if (camera.sector < 0)
            camera.sector = scene.sectorAt(camera.place);
        std::fill(screen.pixels.begin(), screen.pixels.end(), uint8_t(0));
        renderer.draw(camera, screen);
        renderer.widenColumns();
        jedi::Checksum sum;
        sum.add(screen.pixels);
        std::printf("%-3zu sector %-4d %016" PRIx64 "\n", i, camera.sector, sum.value());
        if (shots.empty())
            continue;
        system.updateScreen(screen);
        jedi::ShotSystem::write(shots / (std::to_string(i) + ".png"), system.picture());
    }
    return 0;
}

const Commands kCommands("jedi", {{"frames",
                                   "<install> <level> [--difficulty <1 to 3>] [--empty] [--shots <folder>] "
                                   "[<x>,<y>,<z>,<yaw>,<pitch>]...",
                                   "draw a level from places in it", cmdFrames}});

} // namespace
