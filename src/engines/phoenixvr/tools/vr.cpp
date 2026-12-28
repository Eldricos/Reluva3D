// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Phoenix VR commands for the pictures (.vr).

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/phoenixvr/formats/hotspots.h"
#include "engines/phoenixvr/formats/vr.h"
#include "engines/phoenixvr/render/panorama.h"
#include "engines/phoenixvr/tools/checklist.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace {

using namespace reluva;
using namespace reluva::phoenixvr;
using namespace reluva::tool;

bool readVr(const std::filesystem::path &file, VrFile &out) {
    std::vector<uint8_t> data;
    if (!readFile(file, data)) {
        std::fprintf(stderr, "%s: can't be read\n", file.generic_string().c_str());
        return false;
    }
    if (Error err = parseVr(data, out)) {
        std::fprintf(stderr, "%s: %s\n", file.generic_string().c_str(), err.message.c_str());
        return false;
    }
    return true;
}

// What a .vr holds: its picture's kind and its animations.
int cmdVrInfo(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr vr-info <file.vr>\n");
        return 2;
    }
    VrFile vr;
    if (!readVr(argv[2], vr))
        return 1;
    std::printf("%s, %zu bytes coded\n", vr.panorama ? "panorama" : "still", vr.coded.size());
    for (const VrAnimation &a : vr.animations) {
        size_t blocks = 0;
        for (const VrFrame &f : a.frames)
            blocks += f.blocks.size();
        std::printf("  animation %-24s %3zu frames, %6zu blocks\n", a.name.c_str(), a.frames.size(), blocks);
    }
    return 0;
}

bool writePng(const std::filesystem::path &file, const image::Image &img) {
    if (writeFile(file, image::encodePng(img)))
        return true;
    std::fprintf(stderr, "%s: can't be written\n", file.generic_string().c_str());
    return false;
}

// A .vr's picture as PNG files: a still whole, a panorama's six faces;
// with an animation's name, each of its frames too.
int cmdVrDecode(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr vr-decode <file.vr> <output dir> [animation]\n");
        return 2;
    }
    VrFile vr;
    if (!readVr(argv[2], vr))
        return 1;
    image::Image picture;
    if (Error err = decodeVrPicture(vr, picture)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    const std::filesystem::path dir = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const std::string stem = std::filesystem::path(argv[2]).stem().string();
    auto save = [&](const std::string &suffix) {
        if (!vr.panorama)
            return writePng(dir / (stem + suffix + ".png"), picture);
        for (int face = 0; face < 6; face++)
            if (!writePng(dir / (stem + suffix + "_face" + std::to_string(face) + ".png"), panoramaFace(picture, face)))
                return false;
        return true;
    };
    if (!save(""))
        return 1;
    if (argc < 5)
        return 0;
    const VrAnimation *anim = vr.animation(argv[4]);
    if (!anim) {
        std::fprintf(stderr, "%s: no animation %s\n", argv[2], argv[4]);
        return 1;
    }
    for (size_t i = 0; i < anim->frames.size(); i++) {
        if (Error err = applyVrFrame(anim->frames[i], picture)) {
            std::fprintf(stderr, "%s: %s frame %zu: %s\n", argv[2], argv[4], i, err.message.c_str());
            return 1;
        }
        if (!save("_" + anim->name + std::to_string(i)))
            return 1;
    }
    return 0;
}

// Every .vr under a folder decoded, with every frame of its animations; with -v, each one's path and a
// checksum of its picture and of it after each frame.
int cmdVrCheck(int argc, char **argv) {
    const bool listed = argc > 3 && std::string(argv[3]) == "-v";
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr vr-check <game folder> [-v]\n");
        return 2;
    }
    std::error_code ec;
    int files = 0;
    int failed = 0;
    int frames = 0;
    for (const auto &[name, path] : checks::gameFiles(argv[2], {".vr"}, ec)) {
        files++;
        VrFile vr;
        image::Image picture;
        if (!readVr(path, vr)) {
            failed++;
            continue;
        }
        Error err = decodeVrPicture(vr, picture);
        checks::Checksum sum;
        sum.values(picture.rgba);
        int own = 0;
        for (const VrAnimation &a : vr.animations) {
            for (const VrFrame &f : a.frames) {
                if (!err)
                    err = applyVrFrame(f, picture);
                sum.values(picture.rgba);
                frames++;
                own++;
            }
        }
        if (err) {
            std::printf("%s: %s\n", name.c_str(), err.message.c_str());
            failed++;
        } else if (listed) {
            std::printf("%s: %s, %d frames\n", name.c_str(), sum.hex().c_str(), own);
        }
    }
    std::printf("%d pictures, %d frames; %d failed\n", files, frames, failed);
    return failed ? 1 : 0;
}

// A panorama seen as the game draws it, from a yaw, pitch and zoom in
// degrees, as a 640x480 PNG; with --spots, the hot spots of the .tst
// beside it tinted; with --filter, through the options' filter.
int cmdVrView(int argc, char **argv) {
    bool spots = false;
    bool filter = false;
    for (; argc > 2; argc--) {
        const std::string flag = argv[argc - 1];
        if (flag == "--spots")
            spots = true;
        else if (flag == "--filter")
            filter = true;
        else
            break;
    }
    if (argc < 4) {
        std::fprintf(stderr,
                     "usage: reluva-tool phoenixvr vr-view <file.vr> <out.png> [yaw pitch fov] [--spots] [--filter]\n");
        return 2;
    }
    VrFile vr;
    if (!readVr(argv[2], vr))
        return 1;
    if (!vr.panorama) {
        std::fprintf(stderr, "%s: not a panorama\n", argv[2]);
        return 1;
    }
    image::Image strip;
    if (Error err = decodeVrPicture(vr, strip)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    constexpr float kDegree = 3.14159265f / 180;
    ViewAngles view;
    if (argc >= 5)
        view.yaw = std::strtof(argv[4], nullptr) * kDegree;
    if (argc >= 6)
        view.pitch = std::strtof(argv[5], nullptr) * kDegree;
    if (argc >= 7)
        view.fov = std::strtof(argv[6], nullptr) * kDegree;
    Surface screen;
    screen.create(kStillWidth, kStillHeight, PixelFormat::kRGBA32);
    drawPanorama(strip, view, screen, filter);
    if (spots) {
        std::filesystem::path tst = argv[2];
        tst.replace_extension(".tst");
        const auto found = fs::findFile(tst.parent_path(), tst.filename().string());
        std::vector<uint8_t> data;
        std::vector<HotSpot> list;
        if (!found || !readFile(*found, data) || parseHotSpots(data, list)) {
            std::fprintf(stderr, "%s: can't be read\n", tst.generic_string().c_str());
            return 1;
        }
        // Each spot a colour of its own, half over the picture.
        for (int y = 0; y < screen.h; ++y)
            for (int x = 0; x < screen.w; ++x) {
                float yaw = 0;
                float pitch = 0;
                viewDirection(view, screen.w, screen.h, float(x) + 0.5f, float(y) + 0.5f, yaw, pitch);
                for (size_t i = 0; i < list.size(); ++i)
                    if (list[i].contains(yaw, pitch)) {
                        uint8_t *p = screen.row(y) + x * 4;
                        const uint8_t tint[3] = {uint8_t(i * 97 % 256), uint8_t(255 - i * 53 % 256),
                                                 uint8_t(i * 151 % 256)};
                        for (int c = 0; c < 3; ++c)
                            p[c] = uint8_t((p[c] + tint[c]) / 2);
                        break;
                    }
            }
    }
    const image::Image out{screen.w, screen.h, screen.pixels};
    return writePng(argv[3], out) ? 0 : 1;
}

const Commands kCommands(
    "phoenixvr",
    {
        {"vr-info", "<file.vr>", "say what a picture holds: still or panorama, its animations", cmdVrInfo},
        {"vr-decode", "<file.vr> <output dir> [animation]",
         "write a picture as PNG (a panorama's six faces), and an animation's frames", cmdVrDecode},
        {"vr-view", "<file.vr> <out.png> [yaw pitch fov] [--spots] [--filter]",
         "draw a panorama as the game shows it, angles in degrees (pitch 90 level), its hot spots, its filter",
         cmdVrView},
        {"vr-check", "<game folder> [-v]",
         "decode every picture and animation frame in a folder; -v lists each with a checksum", cmdVrCheck},
    });

} // namespace
