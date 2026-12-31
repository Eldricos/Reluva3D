// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's LithTech commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "devtools/tool.h"
#include "engines/lithtech/formats/font.h"
#include "engines/lithtech/formats/model.h"
#include "engines/lithtech/formats/rez_archive.h"
#include "engines/lithtech/formats/texture.h"
#include "engines/lithtech/formats/world.h"
#include "image/image.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool lithtech files <game folder>\n");
        return 2;
    }
    std::error_code ec;
    const std::filesystem::path root = argv[2];
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec))
        if (entry.is_regular_file())
            std::printf("%12llu  %s\n", static_cast<unsigned long long>(entry.file_size()),
                        entry.path().lexically_relative(root).generic_string().c_str());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    return 0;
}

// An archive's files, each read whole.
int cmdRez(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool lithtech rez <archive>\n");
        return 2;
    }
    reluva::lithtech::RezArchive rez;
    if (reluva::Error err = rez.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::vector<uint8_t> data;
    const std::vector<std::string> names = rez.list();
    for (const std::string &name : names) {
        if (reluva::Error err = rez.read(name, data)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        std::printf("%12zu  %s\n", data.size(), name.c_str());
    }
    std::printf("%zu files\n", names.size());
    return 0;
}

// Says of each file of a kind in an archive what `say` makes of it, and
// how many it couldn't read.
template<typename Say>
int eachFile(int argc, char **argv, const char *extension, const Say &say) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool lithtech %s <archive>\n", argv[1]);
        return 2;
    }
    reluva::lithtech::RezArchive rez;
    if (reluva::Error err = rez.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    int files = 0;
    int failed = 0;
    std::vector<uint8_t> data;
    for (const std::string &name : rez.list()) {
        if (!name.ends_with(extension))
            continue;
        ++files;
        std::string line;
        reluva::Error err = rez.read(name, data);
        if (!err)
            err = say(data, line);
        failed += err ? 1 : 0;
        std::printf("%s: %s\n", name.c_str(), err ? err.message.c_str() : line.c_str());
    }
    std::printf("%d files, %d not read\n", files, failed);
    return failed || !files ? 1 : 0;
}

int cmdTextures(int argc, char **argv) {
    return eachFile(argc, argv, ".DTX", [](const std::vector<uint8_t> &data, std::string &line) {
        reluva::lithtech::Texture texture;
        reluva::Error err = readTexture(data, texture);
        char text[100];
        std::snprintf(text, sizeof text, "%dx%d, kind %#x, flags %#x%s", texture.sizes[0].w, texture.sizes[0].h,
                      unsigned(texture.kind), texture.flags, texture.alpha ? ", see-through" : "");
        line = text;
        return err;
    });
}

int cmdPictures(int argc, char **argv) {
    return eachFile(argc, argv, ".PCX", [](const std::vector<uint8_t> &data, std::string &line) {
        reluva::image::Image picture;
        reluva::Error err = reluva::image::decode(data, picture);
        line = std::to_string(picture.w) + "x" + std::to_string(picture.h);
        return err;
    });
}

int cmdSprites(int argc, char **argv) {
    return eachFile(argc, argv, ".SPR", [](const std::vector<uint8_t> &data, std::string &line) {
        reluva::lithtech::Sprite sprite;
        reluva::Error err = readSprite(data, sprite);
        line = std::to_string(sprite.textures.size()) + " textures, " + std::to_string(sprite.rate) + " a second";
        return err;
    });
}

int cmdFonts(int argc, char **argv) {
    return eachFile(argc, argv, ".PCF", [](const std::vector<uint8_t> &data, std::string &line) {
        reluva::lithtech::Font font;
        reluva::Error err = readFont(data, font);
        int letters = 0;
        for (const auto &letter : font.letters)
            letters += letter.width ? 1 : 0;
        line = font.picture + ", " + std::to_string(letters) + " letters, " + std::to_string(font.height) + " high";
        return err;
    });
}

int cmdCourses(int argc, char **argv) {
    return eachFile(argc, argv, ".DEF", [](const std::vector<uint8_t> &data, std::string &line) {
        std::vector<reluva::lithtech::CourseValue> values;
        reluva::Error err = readCourse(data, values);
        for (const auto &[name, value] : values)
            line += (line.empty() ? "" : ", ") + name + " " + value;
        return err;
    });
}

int cmdModels(int argc, char **argv) {
    return eachFile(argc, argv, ".ABC", [](const std::vector<uint8_t> &data, std::string &line) {
        reluva::lithtech::Model model;
        reluva::Error err = readModel(data, model);
        line = std::to_string(model.triangles.size()) + " triangles, " + std::to_string(model.wholeVertices) +
               " vertices, " + std::to_string(model.nodes.size()) + " nodes, " + std::to_string(model.simpler.size()) +
               " simpler shapes";
        for (const auto &animation : model.animations)
            line += "; " + animation.name + ", " + std::to_string(animation.keys.size()) + " keys, " +
                    std::to_string(animation.length) + " ms";
        return err;
    });
}

int cmdWorlds(int argc, char **argv) {
    return eachFile(argc, argv, ".DAT", [](const std::vector<uint8_t> &data, std::string &line) {
        reluva::lithtech::World world;
        reluva::Error err = readWorld(data, world);
        size_t polygons = 0;
        size_t lit = 0;
        for (const auto &part : world.parts) {
            polygons += part.polygons.size();
            for (const auto &polygon : part.polygons)
                lit += polygon.light.empty() ? 0 : 1;
        }
        line = std::to_string(world.objects.size()) + " objects, " + std::to_string(world.parts.size()) + " parts, " +
               std::to_string(polygons) + " polygons, " + std::to_string(lit) + " with a lightmap";
        return err;
    });
}

const Commands kCommands("lithtech",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"rez", "<archive>", "list and read every file in a .REZ archive", cmdRez},
                             {"textures", "<archive>", "read every texture (.DTX) in an archive", cmdTextures},
                             {"pictures", "<archive>", "read every picture (.PCX) in an archive", cmdPictures},
                             {"sprites", "<archive>", "read every sprite (.SPR) in an archive", cmdSprites},
                             {"fonts", "<archive>", "read every font (.PCF) in an archive", cmdFonts},
                             {"courses", "<archive>", "read every course (.DEF) in an archive", cmdCourses},
                             {"models", "<archive>", "read every model (.ABC) in an archive", cmdModels},
                             {"worlds", "<archive>", "read every world (.DAT) in an archive", cmdWorlds},
                         });

} // namespace
