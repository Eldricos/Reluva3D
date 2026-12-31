// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command for a page of the data viewer (pages/).

#include "common/events.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/ikusa/pages/pages.h"
#include "graphics/standard_fonts.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::ikusa::galaxyangel;
using namespace reluva::tool;

int cmdPage(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool ikusa page <game folder> <page> <out.png> [key | wait<ms>]...\n");
        return 2;
    }
    GameData data;
    ttf::Font font;
    Error e = data.open(argv[2]);
    if (!e)
        e = ttf::loadStandardFont(ttf::StandardFont::kMsGothic, font);
    if (e) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    Page *page = nullptr;
    const auto pages = makePages(screen, font, data, nullptr);
    for (const auto &one : pages)
        if (text::equalsIgnoreCase(one->name(), argv[3]))
            page = one.get();
    if (!page) {
        std::fprintf(stderr, "no page %s\n", argv[3]);
        return 2;
    }
    const std::pair<const char *, uint32_t> keys[] = {
        {"left", key::kLeft},   {"right", key::kRight},   {"up", key::kUp},     {"down", key::kDown},
        {"pgup", key::kPageUp}, {"pgdn", key::kPageDown}, {"home", key::kHome}, {"end", key::kEnd}};
    uint64_t now = 0;
    page->activate(now);
    for (int i = 5; i < argc; ++i) {
        const std::string arg = argv[i];
        bool known = arg.starts_with("wait");
        if (known) {
            now += std::strtoull(arg.c_str() + 4, nullptr, 10);
            page->update(now);
        }
        for (const auto &[name, key] : keys)
            if (arg == name) {
                page->handleKey(key, now);
                known = true;
            }
        if (!known) {
            std::fprintf(stderr, "no key %s\n", arg.c_str());
            return 2;
        }
    }
    std::printf("%s\n", page->title().c_str());
    image::Image out;
    out.w = screen.w;
    out.h = screen.h;
    out.rgba = std::move(screen.pixels);
    if (!writeFile(argv[4], image::encodePng(out))) {
        std::fprintf(stderr, "can't write %s\n", argv[4]);
        return 1;
    }
    return 0;
}

const Commands kCommands("ikusa",
                         {{"page", "<game folder> <page> <out.png> [key | wait<ms>]...",
                           "draw a page of the data viewer (scenes, movies, battles, pictures, animations, sounds, "
                           "scripts, tables or models) as it is after the keys: up, down, left, right, pgup, pgdn, "
                           "home, end",
                           cmdPage}});

} // namespace
