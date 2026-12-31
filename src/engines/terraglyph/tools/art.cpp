// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's TerraGlyph commands for the art file
// (docs/engines/terraglyph/formats/art.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/terraglyph/formats/art.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::terraglyph;
using namespace reluva::tool;

bool fails(const Error &e) {
    if (e)
        std::fprintf(stderr, "%s\n", e.message.c_str());
    return bool(e);
}

bool savePng(const image::Image &img, const std::filesystem::path &path) {
    if (!writeFile(path, image::encodePng(img))) {
        std::fprintf(stderr, "can't write %s\n", path.string().c_str());
        return false;
    }
    return true;
}

// A room or an object by its name, or its number.
size_t pick(const ArtFile &file, ArtKind kind, const char *arg) {
    if (const ArtName *n = file.find(arg); n && n->kind() == kind)
        return n->index();
    return size_t(std::strtoul(arg, nullptr, 10));
}

// The rooms and objects, with their blocks and names.
int cmdList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph art-list <file>\n");
        return 2;
    }
    ArtFile file;
    if (fails(file.open(argv[2])))
        return 1;
    size_t animations = 0;
    for (const ArtName &n : file.names())
        animations += n.kind() == ArtKind::kAnimation;
    std::printf("%zu rooms, %zu objects, %zu animations named\n", file.rooms().size(), file.objects().size(),
                animations);
    for (ArtKind kind : {ArtKind::kRoom, ArtKind::kObject}) {
        const auto &blocks = kind == ArtKind::kRoom ? file.rooms() : file.objects();
        for (size_t i = 0; i < blocks.size(); i++)
            std::printf("%-6s %3zu  block %5u, %4u long  %s\n", kind == ArtKind::kRoom ? "room" : "object", i,
                        blocks[i].start, blocks[i].length, file.nameOf(kind, uint32_t(i)).c_str());
    }
    return 0;
}

// A room's background as a PNG, and the objects it places.
int cmdRoom(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph art-room <file> <room> <file.png>\n");
        return 2;
    }
    ArtFile file;
    if (fails(file.open(argv[2])))
        return 1;
    const size_t index = pick(file, ArtKind::kRoom, argv[3]);
    ArtRoom room;
    ArtFrame frame;
    if (fails(file.readRoom(index, room)) || fails(room.backgroundFrame(frame)))
        return 1;
    std::printf("%s: %u by %u, its background %u by %u\n", file.nameOf(ArtKind::kRoom, uint32_t(index)).c_str(),
                room.width, room.height, frame.width, frame.height);
    for (const ArtPlacement &p : room.placements)
        std::printf("  %5d %5d  layer %3u  %s, %s\n", p.x, p.y, p.layer, p.object.c_str(), p.animation.c_str());
    return savePng(frame.toImage(false), argv[4]) ? 0 : 1;
}

// An object's frames as PNGs, and its animations listed: each step's
// frame and place, with a * where it has a hit area.
int cmdObject(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph art-object <file> <object> <folder>\n");
        return 2;
    }
    ArtFile file;
    if (fails(file.open(argv[2])))
        return 1;
    const uint32_t index = uint32_t(pick(file, ArtKind::kObject, argv[3]));
    ArtObject object;
    if (fails(file.readObject(index, object)))
        return 1;
    const std::filesystem::path folder = argv[4];
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    std::printf("%s: %zu frames, %zu pictures, %zu hit areas\n", file.nameOf(ArtKind::kObject, index).c_str(),
                object.frames.size(), object.cels.size(), object.areas.size());
    for (size_t f = 0; f < object.frames.size(); f++) {
        ArtFrame frame;
        if (fails(object.frame(object.frames[f], frame)))
            return 1;
        char name[32];
        std::snprintf(name, sizeof name, "frame%03zu.png", f);
        if (!savePng(frame.toImage(), folder / name))
            return 1;
    }
    for (size_t a = 0; a < object.animations.size(); a++) {
        std::printf("  animation %zu %s:", a, file.animationName(index, uint32_t(a)).c_str());
        for (const ArtStep &s : object.animations[a].steps) {
            if (s.cel >= object.cels.size() || object.cels[s.cel].blank) {
                std::printf(" -");
                continue;
            }
            const ArtCel &c = object.cels[s.cel];
            size_t f = 0;
            while (f < object.frames.size() && object.frames[f] != c.frame)
                f++;
            std::printf(" %zu@%d,%d%s", f, c.x, c.y, s.area ? "*" : "");
        }
        std::printf("\n");
    }
    return 0;
}

// Whether every room's background and every object's frame decodes.
int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph art-check <file>\n");
        return 2;
    }
    ArtFile file;
    if (fails(file.open(argv[2])))
        return 1;
    size_t frames = 0;
    size_t bad = 0;
    for (size_t i = 0; i < file.rooms().size(); i++) {
        ArtRoom room;
        ArtFrame frame;
        frames++;
        if (Error err = file.readRoom(i, room); err || (err = room.backgroundFrame(frame))) {
            std::printf("room %zu: %s\n", i, err.message.c_str());
            bad++;
        }
    }
    for (size_t i = 0; i < file.objects().size(); i++) {
        ArtObject object;
        if (Error err = file.readObject(i, object)) {
            std::printf("object %zu: %s\n", i, err.message.c_str());
            bad++;
            continue;
        }
        for (uint32_t offset : object.frames) {
            ArtFrame frame;
            frames++;
            if (Error err = object.frame(offset, frame)) {
                std::printf("object %zu, frame at %u: %s\n", i, offset, err.message.c_str());
                bad++;
            }
        }
    }
    std::printf("%zu rooms, %zu objects, %zu frames, %zu not read\n", file.rooms().size(), file.objects().size(),
                frames, bad);
    return bad ? 1 : 0;
}

const Commands
    kCommands("terraglyph",
              {
                  {"art-list", "<file>", "the art file's rooms and objects, with their blocks", cmdList},
                  {"art-room", "<file> <room> <file.png>",
                   "a room, named or numbered: its background as a PNG, and the objects it places", cmdRoom},
                  {"art-object", "<file> <object> <folder>",
                   "an object, named or numbered: its frames as PNGs, and its animations", cmdObject},
                  {"art-check", "<file>", "whether every background and frame in the art file can be drawn", cmdCheck},
              });

} // namespace
