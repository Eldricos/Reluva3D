// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo command for the data viewer's pages: one drawn
// after given keys and times, as the viewer would, without a window.

#include "common/events.h"
#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/game/progress.h"
#include "engines/scoobydoo/pages/pages.h"
#include "graphics/cursor.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::scoobydoo;
using namespace reluva::tool;

constexpr uint64_t kTick = 10; // milliseconds between updates, as the viewer has them

// A key by the name the command takes: a named one, or a letter or symbol.
uint32_t keyNamed(const std::string &name) {
    const std::pair<const char *, uint32_t> names[] = {
        {"left", key::kLeft},    {"right", key::kRight},   {"up", key::kUp},         {"down", key::kDown},
        {"pgup", key::kPageUp},  {"pgdn", key::kPageDown}, {"home", key::kHome},     {"end", key::kEnd},
        {"enter", key::kReturn}, {"space", key::kSpace},   {"back", key::kBackspace}};
    for (const auto &[n, k] : names)
        if (name == n)
            return k;
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : key::kUnknown;
}

int cmdPage(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo page <game folder> <page> <out.png> [-saves <folder>] "
                             "[key...]\n"
                             "  pages: scenes films pictures sounds scripts\n"
                             "  -saves: the folder that is the game's drive C, whose save folder the menus use\n"
                             "  keys: left right up down pgup pgdn home end enter space back, or a letter;\n"
                             "  wait<ms> plays the page on for that long, at<x>,<y> clicks there,\n"
                             "  down<x>,<y> and up<x>,<y> press and let go the button there,\n"
                             "  move<x>,<y> puts the pointer there, drawn as the page shows it\n");
        return 2;
    }
    GameData data;
    if (Error e = data.open(argv[2])) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    int first = 5;
    std::filesystem::path saves;
    if (argc > 6 && std::string(argv[5]) == "-saves") {
        saves = saveFolder(argv[6]);
        first = 7;
    }
    std::vector<std::unique_ptr<Page>> pages = makePages(screen, data, nullptr, saves);
    Page *page = nullptr;
    for (const auto &p : pages)
        if (text::equalsIgnoreCase(argv[3], p->name()))
            page = p.get();
    if (!page) {
        std::fprintf(stderr, "no page %s\n", argv[3]);
        return 2;
    }
    uint64_t now = 0;
    std::optional<std::pair<int, int>> pointer; // where the last move put it
    page->activate(now);
    for (int i = first; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.rfind("wait", 0) == 0 && arg.size() > 4) {
            const uint64_t until = now + std::strtoull(arg.c_str() + 4, nullptr, 10);
            while (now < until) {
                now = std::min(until, now + kTick);
                page->update(now);
            }
            continue;
        }
        int x = 0;
        int y = 0;
        char end = 0;
        if (std::sscanf(arg.c_str(), "at%d,%d%c", &x, &y, &end) == 2) {
            page->handleClick(x, y, now);
            page->handleRelease(x, y, now);
            page->update(now);
            continue;
        }
        if (std::sscanf(arg.c_str(), "down%d,%d%c", &x, &y, &end) == 2) {
            page->handleClick(x, y, now);
            page->update(now);
            continue;
        }
        if (std::sscanf(arg.c_str(), "up%d,%d%c", &x, &y, &end) == 2) {
            page->handleRelease(x, y, now);
            page->update(now);
            continue;
        }
        if (std::sscanf(arg.c_str(), "move%d,%d%c", &x, &y, &end) == 2) {
            page->handleMove(x, y);
            pointer = {x, y};
            page->update(now);
            continue;
        }
        const uint32_t k = keyNamed(arg);
        if (k == key::kUnknown) {
            std::fprintf(stderr, "no key %s\n", arg.c_str());
            return 2;
        }
        page->handleKey(k, now);
        page->update(now);
    }
    page->update(now);
    if (const Cursor *c = pointer ? page->cursor(now) : nullptr)
        cursor::draw(screen, *c, pointer->first, pointer->second);
    std::printf("%s\n", page->title().c_str());
    image::Image out;
    out.w = screen.w;
    out.h = screen.h;
    out.rgba = std::move(screen.pixels);
    if (!writeFile(argv[4], image::encodePng(out))) {
        std::fprintf(stderr, "cannot write %s\n", argv[4]);
        return 1;
    }
    return 0;
}

const Commands kCommands("scoobydoo",
                         {
                             {"page", "<game folder> <page> <out.png> [-saves <folder>] [key...]",
                              "one of the data viewer's pages drawn after the keys given, as a PNG", cmdPage},
                         });

} // namespace
