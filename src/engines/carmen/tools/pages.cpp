// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Carmen Sandiego command for the data viewer's pages: one
// drawn after given keys, as the viewer would, without a window.

#include "common/events.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/carmen/pages/pages.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::carmen;
using namespace reluva::tool;

// A key by the name the command takes, or a letter.
uint32_t keyNamed(const std::string &name) {
    const std::pair<const char *, uint32_t> names[] = {
        {"left", key::kLeft}, {"right", key::kRight}, {"up", key::kUp},
        {"down", key::kDown}, {"pgup", key::kPageUp}, {"pgdn", key::kPageDown},
        {"home", key::kHome}, {"end", key::kEnd},     {"space", key::kSpace}};
    for (const auto &[known, key] : names)
        if (name == known)
            return key;
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : key::kUnknown;
}

int cmdPage(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool carmen page <game folder> <page> <out.png> [key...]\n"
                             "  pages: places pictures texts sounds\n"
                             "  keys: left right up down pgup pgdn home end space, or a letter\n");
        return 2;
    }
    GameData data;
    if (Error err = data.open(releases(), argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const auto pages = makePages(data, nullptr);
    const auto page =
        std::ranges::find_if(pages, [&](const auto &p) { return text::equalsIgnoreCase(argv[3], p->name()); });
    if (page == pages.end()) {
        std::fprintf(stderr, "no page %s\n", argv[3]);
        return 2;
    }
    for (int i = 5; i < argc; ++i) {
        const uint32_t key = keyNamed(argv[i]);
        if (key == key::kUnknown) {
            std::fprintf(stderr, "no key %s\n", argv[i]);
            return 2;
        }
        (*page)->handleKey(key);
    }
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    (*page)->draw(screen);
    image::Image image;
    image.w = screen.w;
    image.h = screen.h;
    image.rgba = std::move(screen.pixels);
    if (!writeFile(argv[4], image::encodePng(image))) {
        std::fprintf(stderr, "cannot write %s\n", argv[4]);
        return 1;
    }
    std::printf("%s\n", (*page)->name());
    return 0;
}

const Commands kCommands("carmen", {
                                       {"page", "<game folder> <page> <out.png> [key...]",
                                        "one of the data viewer's pages, after the keys given, as a PNG", cmdPage},
                                   });

} // namespace
