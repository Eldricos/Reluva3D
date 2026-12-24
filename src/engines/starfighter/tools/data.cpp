// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Wars: Starfighter commands for what the game's files
// hold: every one read, and the data viewer's pages drawn without a window.

#include "audio/decode.h"
#include "common/events.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/starfighter/formats/block_text.h"
#include "engines/starfighter/formats/class_file.h"
#include "engines/starfighter/formats/tables.h"
#include "engines/starfighter/game/game_data.h"
#include "engines/starfighter/game/model_set.h"
#include "engines/starfighter/pages/pages.h"
#include "image/image.h"
#include "video/bink.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <set>

namespace {

using namespace reluva;
using namespace reluva::starfighter;
using namespace reluva::tool;

struct Kind {
    const char *name;
    std::vector<const char *> endings;
    /** Reads one, adding to the kind's numbers what it holds. */
    std::function<Error(const std::vector<uint8_t> &, std::vector<size_t> &)> read;
    std::vector<const char *> counts; ///< what the numbers are of
};

template<typename Read>
auto fromText(Read read) {
    return [read](const std::vector<uint8_t> &bytes, std::vector<size_t> &n) {
        return read(std::string(bytes.begin(), bytes.end()), n);
    };
}

std::vector<Kind> kinds() {
    return {
        {"pictures",
         {".tga", ".tga_"},
         [](const std::vector<uint8_t> &bytes, std::vector<size_t> &n) {
             image::Image img;
             Error err = image::decode(bytes, img);
             n[0] += size_t(img.w) * size_t(img.h);
             return err;
         },
         {"pixels"}},
        {"models",
         {".pmdl"},
         [](const std::vector<uint8_t> &bytes, std::vector<size_t> &n) {
             ModelSet set;
             if (Error err = set.open(bytes))
                 return err;
             n[0] += set.model().nodes.size();
             n[1] += set.meshCount();
             n[2] += set.materialCount();
             n[3] += set.animationCount();
             for (const Model::Node &node : set.model().nodes)
                 for (const Model::Detail &detail : node.details) {
                     const Mesh *mesh = set.mesh(detail.mesh);
                     if (!mesh && !detail.mesh.empty())
                         ++n[4];
                     if (mesh)
                         for (const Mesh::Part &part : mesh->parts)
                             n[5] += part.triangles.size();
                 }
             return Error::success();
         },
         {"parts", "meshes", "materials", "animations", "meshes missing", "triangles"}},
        {"model parts beside them",
         {".msh", ".mtl", ".mdl"},
         [](const std::vector<uint8_t> &bytes, std::vector<size_t> &) {
             const std::string text(bytes.begin(), bytes.end());
             Mesh mesh;
             Material material;
             Model model;
             return text.starts_with("MESH")       ? readMesh(bytes, mesh)
                    : text.starts_with("MATERIAL") ? readMaterial(text, material)
                                                   : readModel(text, model);
         },
         {}},
        {"sounds",
         {".wav", ".mp3"},
         [](const std::vector<uint8_t> &bytes, std::vector<size_t> &n) {
             audio::Sound sound;
             Error err = audio::decodeSound(bytes, sound);
             if (!err)
                 n[0] += sound.frames() * 1000 / size_t(sound.rate);
             return err;
         },
         {"milliseconds"}},
        {"movies",
         {".bik"},
         [](const std::vector<uint8_t> &bytes, std::vector<size_t> &n) {
             bink::Movie movie;
             if (Error err = movie.open(bytes))
                 return err;
             std::vector<int16_t> samples;
             if (Error err = movie.audioRate() > 0 ? movie.decodeAllAudio(samples) : Error::success())
                 return err;
             n[1] += samples.size();
             size_t frames = 0;
             for (bool more = true; more; frames += more ? 1 : 0)
                 if (Error err = movie.nextFrame(more))
                     return err;
             n[0] += frames;
             return frames == movie.frameCount() ? Error::success() : Error::fail("it has fewer frames than it says");
         },
         {"frames", "samples"}},
        {"missions",
         {".wrl"},
         fromText([](const std::string &text, std::vector<size_t> &n) {
             std::vector<Block> blocks;
             Error err = readBlocks(text, blocks);
             for (const Block &block : blocks)
                 ++n[block.type == "CreateInstance" ? 0 : 1];
             return err;
         }),
         {"objects", "others"}},
        {"pilots",
         {".ai"},
         fromText([](const std::string &text, std::vector<size_t> &n) {
             std::vector<Block> blocks;
             Error err = readBlocks(text, blocks);
             n[0] += blocks.size();
             return err;
         }),
         {"blocks"}},
        {"classes",
         {".c3po"},
         [](const std::vector<uint8_t> &bytes, std::vector<size_t> &n) {
             ClassFile file;
             Error err = readClassFile(bytes, file);
             n[0] += file.weapon ? 1 : 0;
             for (const ClassFile::Level &level : file.levels)
                 n[1] += level.settings.size();
             n[2] += file.weapons.size();
             return err;
         },
         {"weapons'", "settings", "weapons carried"}},
        {"settings",
         {".scene", ".flt", ".info"},
         fromText([](const std::string &text, std::vector<size_t> &n) {
             Settings settings;
             Error err = readSettings(text, settings);
             n[0] += settings.values.size();
             return err;
         }),
         {"values"}},
        {"catalogs",
         {".catalog"},
         fromText([](const std::string &text, std::vector<size_t> &n) {
             std::vector<CatalogItem> items;
             Error err = readCatalog(text, items);
             n[0] += items.size();
             return err;
         }),
         {"items"}},
        {"fonts",
         {".font"},
         fromText([](const std::string &text, std::vector<size_t> &n) {
             Font font;
             Error err = readFont(text, font);
             n[0] += font.letters.size();
             return err;
         }),
         {"letters"}},
        {"other text",
         {".con", ".page", ".ctrl", ".game", ".credits"},
         fromText([](const std::string &text, std::vector<size_t> &n) {
             n[0] += size_t(std::count(text.begin(), text.end(), '\n'));
             return text.find('\0') == text.npos ? Error::success() : Error::fail("isn't text");
         }),
         {"lines"}},
    };
}

// Every file, or those of one kind; what doesn't read, and what there's no reader for.
int cmdRead(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool starfighter read <game folder> [<kind>]\n");
        return 2;
    }
    GameData data;
    if (const Error err = data.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    size_t failed = 0;
    std::set<std::string> known;
    for (const Kind &kind : kinds()) {
        known.insert(kind.endings.begin(), kind.endings.end());
        if (argc > 3 && !text::equalsIgnoreCase(argv[3], kind.name))
            continue;
        std::vector<size_t> numbers(kind.counts.size());
        size_t files = 0;
        for (const char *ending : kind.endings)
            for (const GameData::File *file : data.filesEnding(ending)) {
                ++files;
                std::vector<uint8_t> bytes;
                Error err = data.read(*file, bytes);
                if (!err)
                    err = kind.read(bytes, numbers);
                if (err) {
                    ++failed;
                    std::printf("%s: %s\n", file->name.c_str(), err.message.c_str());
                }
            }
        std::printf("%s: %zu files", kind.name, files);
        for (size_t i = 0; i < numbers.size(); ++i)
            std::printf(", %zu %s", numbers[i], kind.counts[i]);
        std::printf("\n");
    }
    std::printf("%zu files didn't read\n", failed);
    std::string others;
    for (const GameData::File *file : data.filesEnding(""))
        if (const std::string name = text::toLower(file->name);
            !known.contains(name.substr(std::min(name.size(), name.rfind('.')))))
            others += " " + name;
    std::printf("without a reader:%s\n", others.c_str());
    return 0;
}

// A key by the name the command takes: a named one, or a letter or symbol.
uint32_t keyNamed(const std::string &name) {
    const std::pair<const char *, uint32_t> names[] = {
        {"left", key::kLeft},    {"right", key::kRight},   {"up", key::kUp},     {"down", key::kDown},
        {"pgup", key::kPageUp},  {"pgdn", key::kPageDown}, {"home", key::kHome}, {"end", key::kEnd},
        {"enter", key::kReturn}, {"space", key::kSpace}};
    for (const auto &[n, k] : names)
        if (name == n)
            return k;
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : key::kUnknown;
}

int cmdPage(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool starfighter page <game folder> <page> <out.png> "
                             "[-file <name>] [<milliseconds>ms | key]...\n"
                             "keys: left right up down pgup pgdn home end enter space, or one character\n");
        return 2;
    }
    GameData data;
    if (const Error err = data.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    const std::vector<std::unique_ptr<Page>> pages = makePages(screen, data, nullptr);
    Page *page = nullptr;
    for (const std::unique_ptr<Page> &p : pages)
        if (text::equalsIgnoreCase(p->name(), argv[3]))
            page = p.get();
    if (!page) {
        std::fprintf(stderr, "no page %s\n", argv[3]);
        return 2;
    }
    uint64_t now = 0;
    page->activate(now);
    for (int i = 5; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-file" && i + 1 < argc) {
            if (!page->choose(argv[++i], now)) {
                std::fprintf(stderr, "no %s on the page\n", argv[i]);
                return 2;
            }
        } else if (arg.size() > 2 && arg.ends_with("ms")) {
            now += uint64_t(std::max(0, std::atoi(arg.c_str())));
        } else if (const uint32_t key = keyNamed(arg); key != key::kUnknown) {
            page->handleKey(key, now);
        } else {
            std::fprintf(stderr, "no key %s\n", arg.c_str());
            return 2;
        }
        page->update(now);
    }
    std::printf("%s\n", page->title().c_str());
    image::Image out{screen.w, screen.h, std::move(screen.pixels)};
    if (!writeFile(argv[4], image::encodePng(out))) {
        std::fprintf(stderr, "cannot write %s\n", argv[4]);
        return 1;
    }
    return 0;
}

const Commands kCommands("starfighter", {
                                            {"read", "<game folder> [<kind>]",
                                             "read every file, or those of a kind, and count what's in them", cmdRead},
                                            {"page", "<game folder> <page> <out.png> [-file <name>] [<ms>ms | key]...",
                                             "one of the data viewer's pages, as a PNG", cmdPage},
                                        });

} // namespace
