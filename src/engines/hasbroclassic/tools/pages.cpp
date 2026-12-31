// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Hasbro Classic Games command for the data viewer's pages:
// one drawn after given keys and times, as the viewer would, without a window.

#include "common/events.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/hasbroclassic/pages/pages.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::hasbroclassic;
using namespace reluva::tool;

constexpr uint64_t kTick = 10; // milliseconds between updates, as the viewer has them

// A key by the name the command takes: a named one, or a letter.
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
        std::fprintf(stderr, "usage: reluva-tool hasbroclassic page <game folder> <page> <out.png> [-no-cd] [key...]\n"
                             "  pages: menus pictures fonts sounds movies texts\n"
                             "  -no-cd: without the CD's movies and music\n"
                             "  keys: left right up down pgup pgdn home end enter space, or a letter;\n"
                             "  wait<ms> plays the page on for that long\n");
        return 2;
    }
    const bool noCd = argc > 5 && std::string(argv[5]) == "-no-cd";
    GameFiles files;
    if (Error e = files.open(argv[2], !noCd)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    const std::vector<std::unique_ptr<Page>> pages = makePages(screen, files, nullptr);
    const auto page = std::find_if(pages.begin(), pages.end(),
                                   [&](const auto &p) { return text::equalsIgnoreCase(argv[3], p->name()); });
    if (page == pages.end() || (*page)->count() == 0) {
        std::fprintf(stderr, "%s %s\n", page == pages.end() ? "no page" : "nothing to show for", argv[3]);
        return 1;
    }
    uint64_t now = 0;
    (*page)->activate(now);
    for (int i = noCd ? 6 : 5; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.starts_with("wait") && arg.size() > 4) {
            const uint64_t until = now + std::strtoull(arg.c_str() + 4, nullptr, 10);
            while (now < until) {
                now = std::min(until, now + kTick);
                (*page)->update(now);
            }
            continue;
        }
        const uint32_t k = keyNamed(arg);
        if (k == key::kUnknown) {
            std::fprintf(stderr, "no key %s\n", arg.c_str());
            return 2;
        }
        (*page)->handleKey(k, now);
        (*page)->update(now);
    }
    std::printf("%s\n", (*page)->title().c_str());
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

const Commands kCommands("hasbroclassic",
                         {
                             {"page", "<game folder> <page> <out.png> [-no-cd] [key...]",
                              "one of the data viewer's pages drawn after the keys given, as a PNG", cmdPage},
                         });

} // namespace
