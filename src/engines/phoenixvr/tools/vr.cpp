// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Phoenix VR commands for the pictures (.vr).

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/phoenixvr/formats/vr.h"

#include <cstdio>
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
        std::fprintf(stderr, "%s: can't be read\n", file.string().c_str());
        return false;
    }
    if (Error err = parseVr(data, out)) {
        std::fprintf(stderr, "%s: %s\n", file.string().c_str(), err.message.c_str());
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
    std::fprintf(stderr, "%s: can't be written\n", file.string().c_str());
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

// Every .vr under a folder decoded, with every frame of its animations.
int cmdVrCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr vr-check <game folder>\n");
        return 2;
    }
    std::error_code ec;
    int files = 0;
    int failed = 0;
    int frames = 0;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(argv[2], ec)) {
        if (!entry.is_regular_file() || fs::toLower(entry.path().extension().string()) != ".vr")
            continue;
        files++;
        VrFile vr;
        image::Image picture;
        Error err;
        if (!readVr(entry.path(), vr)) {
            failed++;
            continue;
        }
        err = decodeVrPicture(vr, picture);
        for (const VrAnimation &a : vr.animations) {
            for (const VrFrame &f : a.frames) {
                if (!err)
                    err = applyVrFrame(f, picture);
                frames++;
            }
        }
        if (err) {
            std::printf("%s: %s\n", entry.path().string().c_str(), err.message.c_str());
            failed++;
        }
    }
    std::printf("%d pictures, %d frames; %d failed\n", files, frames, failed);
    return failed ? 1 : 0;
}

const Commands
    kCommands("phoenixvr",
              {
                  {"vr-info", "<file.vr>", "say what a picture holds: still or panorama, its animations", cmdVrInfo},
                  {"vr-decode", "<file.vr> <output dir> [animation]",
                   "write a picture as PNG (a panorama's six faces), and an animation's frames", cmdVrDecode},
                  {"vr-check", "<game folder>", "decode every picture and animation frame in a folder", cmdVrCheck},
              });

} // namespace
