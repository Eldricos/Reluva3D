// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command that draws the data viewer's pages without a
// window.

#include "common/events.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/noid/game_data.h"
#include "engines/noid/pages/pages.h"
#include "image/image.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::noid;

uint32_t keyNamed(const std::string &name) {
    const std::pair<const char *, uint32_t> names[] = {
        {"left", key::kLeft},   {"right", key::kRight},   {"up", key::kUp},     {"down", key::kDown},
        {"pgup", key::kPageUp}, {"pgdn", key::kPageDown}, {"home", key::kHome}, {"end", key::kEnd},
        {"space", key::kSpace}, {"enter", key::kReturn}};
    for (const auto &[n, k] : names)
        if (name == n)
            return k;
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : key::kUnknown;
}

int cmdPage(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool noid page <game folder> <page> <out.png> [key...]\n"
                             "  pages: pictures animations floors sounds\n"
                             "  keys: left right up down pgup pgdn home end space enter, or a letter;\n"
                             "  wait<ms> plays the page on for that long\n");
        return 2;
    }
    GameData data;
    if (const Error e = loadGameData(argv[2], data)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    const auto pages = makePages(screen, data, nullptr);
    Page *page = nullptr;
    for (const auto &p : pages)
        if (text::equalsIgnoreCase(argv[3], p->name()))
            page = p.get();
    if (!page) {
        std::fprintf(stderr, "no page %s\n", argv[3]);
        return 2;
    }
    uint64_t now = 0;
    page->activate(now);
    for (int i = 5; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.size() > 4 && arg.starts_with("wait")) {
            now += std::strtoull(arg.c_str() + 4, nullptr, 10);
        } else if (const uint32_t k = keyNamed(arg); k != key::kUnknown) {
            page->handleKey(k, now);
        } else {
            std::fprintf(stderr, "no key %s\n", arg.c_str());
            return 2;
        }
        page->update(now);
    }
    image::Image out;
    out.w = screen.w;
    out.h = screen.h;
    out.rgba = std::move(screen.pixels);
    const std::vector<uint8_t> png = image::encodePng(out);
    if (!writeFile(argv[4], png)) {
        std::fprintf(stderr, "can't write %s\n", argv[4]);
        return 1;
    }
    return 0;
}

const tool::Commands kCommands("noid", {{"page", "<game folder> <page> <out.png> [key...]",
                                         "draw a page of the data viewer, after the keys given", cmdPage}});

} // namespace
