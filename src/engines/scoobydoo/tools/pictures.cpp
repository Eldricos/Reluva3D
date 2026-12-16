// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo commands for the pictures, and for drawing a
// scene from the scripts (docs/engines/scoobydoo/games/jinx/formats/mmfw.md,
// systems/scripts.md).

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/detection.h"
#include "engines/scoobydoo/formats/pictures.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::scoobydoo;
using namespace reluva::tool;

bool fails(const Error &e) {
    if (e)
        std::fprintf(stderr, "%s\n", e.message.c_str());
    return bool(e);
}

bool savePng(const image::Image &img, const char *path) {
    if (!writeFile(path, image::encodePng(img))) {
        std::fprintf(stderr, "cannot write %s\n", path);
        return false;
    }
    return true;
}

// One picture, named or numbered, as a PNG.
int cmdPicture(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmp-picture <file> <entry> <file.png>\n");
        return 2;
    }
    PictureFile file;
    if (fails(file.open(argv[2])))
        return 1;
    const int byName = file.resources().find(argv[3]);
    const size_t index = byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[3], nullptr, 10));
    image::Image img;
    if (fails(file.read(index, img)))
        return 1;
    const PictureInfo &info = file.pictures()[index];
    std::printf("#%zu %s: %d by %d, kind %u, flags %u%s\n", index, file.resources().entries()[index].name.c_str(),
                img.w, img.h, info.kind, info.flags, info.unpackedSize ? ", packed" : "");
    return savePng(img, argv[4]) ? 0 : 1;
}

// Every picture in the files read and drawn: how many did, and any that didn't.
int cmdPictureCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmp-check <file>...\n");
        return 2;
    }
    int bad = 0;
    for (int a = 2; a < argc; a++) {
        PictureFile file;
        if (fails(file.open(argv[a])))
            return 1;
        size_t drawn = 0;
        for (size_t i = 0; i < file.pictures().size(); i++) {
            image::Image img;
            if (Error e = file.read(i, img)) {
                std::printf("%s: #%zu %s\n", argv[a], i, e.message.c_str());
                bad++;
            } else {
                drawn++;
            }
        }
        std::printf("%s: %zu of %zu pictures drawn\n", argv[a], drawn, file.pictures().size());
    }
    return bad ? 1 : 0;
}

// A scene, named or numbered, drawn from the scripts as it stands before
// anything moves, with what it drew.
int cmdScene(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mms-scene <game folder> <scene> <file.png>\n");
        return 2;
    }
    const std::filesystem::path folder = argv[2];
    const auto scriptsPath = fs::findFile(folder, "Mummy.mms");
    const auto hdPath = fs::findFile(folder, "HD.MMP");
    const auto cdPath = fs::findFile(folder, std::string(kCdFolder) + "Mummy.MMP");
    if (!scriptsPath || !hdPath || !cdPath) {
        std::fprintf(stderr, "%s needs Mummy.mms, HD.MMP and %sMummy.MMP\n", argv[2], kCdFolder);
        return 1;
    }
    ScriptFile scripts;
    PictureFile hd;
    PictureFile cd;
    if (fails(scripts.open(*scriptsPath)) || fails(hd.open(*hdPath)) || fails(cd.open(*cdPath)))
        return 1;
    const int byName = scripts.find(argv[3]);
    const size_t index = byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[3], nullptr, 10));
    SceneStill still;
    if (fails(readSceneStill(scripts, index, still)))
        return 1;

    const auto picture = [&](const ResourceRef &ref, image::Image &out) {
        const PictureFile *file = ref.file == hd.fileNumber() ? &hd : ref.file == cd.fileNumber() ? &cd : nullptr;
        if (!file)
            return Error::fail("No pictures file " + std::to_string(ref.file));
        return file->read(ref.index, out);
    };
    image::Image background;
    if (fails(picture(still.background, background)))
        return 1;
    Surface screen;
    screen.create(background.w, background.h, PixelFormat::kRGBA32);
    image::blit(screen, background, 0, 0);
    std::printf("%s: background %u in file %u\n", scripts.entries()[index].name.c_str(), still.background.index,
                still.background.file);
    for (const ScenePiece &p : still.pieces) {
        image::Image img;
        if (fails(picture(p.picture, img)))
            return 1;
        image::blit(screen, img, p.x, p.y);
        std::printf("  depth %u at %d,%d: picture %u in file %u (%s)\n", p.depth, p.x, p.y, p.picture.index,
                    p.picture.file, p.from.c_str());
    }
    image::Image out;
    out.w = screen.w;
    out.h = screen.h;
    out.rgba = screen.pixels;
    return savePng(out, argv[4]) ? 0 : 1;
}

const Commands
    kCommands("scoobydoo",
              {
                  {"mmp-picture", "<file> <entry> <file.png>",
                   "a picture from a pictures file, named or numbered, as a PNG", cmdPicture},
                  {"mmp-check", "<file>...", "whether every picture in the files can be drawn", cmdPictureCheck},
                  {"mms-scene", "<game folder> <scene> <file.png>",
                   "a scene, named or numbered, drawn from the scripts as it stands before anything moves", cmdScene},
              });

} // namespace
