// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Starfleet Academy command for the data viewer's pages: one
// drawn as a picture, after the keys given.

#include "common/events.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/stacademy/pages/pages.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::stacademy;
using namespace reluva::tool;

int cmdPage(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool stacademy page <game folder> <page> <file.png> [key]...\n"
                             "  pages: objects films pictures sounds text\n"
                             "  keys: a character, or up down left right pageup pagedown home end space;\n"
                             "  wait<ms> plays the page on for that long, and =<part> goes to the first\n"
                             "  file with `part` in its name\n");
        return 2;
    }
    GameFiles files;
    if (Error e = files.open(argv[2])) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    const std::vector<std::unique_ptr<Page>> pages = makePages(screen, files, nullptr);
    const auto found = std::find_if(pages.begin(), pages.end(),
                                    [&](const auto &p) { return text::equalsIgnoreCase(argv[3], p->name()); });
    if (found == pages.end() || !(*found)->count()) {
        std::fprintf(stderr, "no page %s\n", argv[3]);
        return 2;
    }
    Page &page = **found;
    const std::map<std::string, uint32_t> named{
        {"up", key::kUp},       {"down", key::kDown},     {"left", key::kLeft},
        {"right", key::kRight}, {"pageup", key::kPageUp}, {"pagedown", key::kPageDown},
        {"home", key::kHome},   {"end", key::kEnd},       {"space", key::kSpace}};
    constexpr uint64_t kTick = 10; // the viewer's
    uint64_t now = 0;
    page.activate(now);
    for (int i = 5; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.rfind("wait", 0) == 0) {
            for (const uint64_t until = now + std::strtoull(arg.c_str() + 4, nullptr, 10); now < until;)
                page.update(now = std::min(until, now + kTick));
        } else if (arg.size() > 1 && arg[0] == '=') {
            if (!page.choose(arg.substr(1), now)) {
                std::fprintf(stderr, "no file %s\n", arg.c_str() + 1);
                return 2;
            }
        } else if (const auto key = named.find(arg); key != named.end() || arg.size() == 1) {
            page.handleKey(key != named.end() ? key->second : uint32_t(uint8_t(arg[0])), now);
        } else {
            std::fprintf(stderr, "no key %s\n", arg.c_str());
            return 2;
        }
    }
    std::printf("%s\n", page.title().c_str());
    image::Image out;
    out.w = screen.w;
    out.h = screen.h;
    out.rgba = std::move(screen.pixels);
    const Bytes png = image::encodePng(out);
    std::ofstream file(argv[4], std::ios::binary);
    file.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    file.close();
    if (!file) {
        std::fprintf(stderr, "can't write %s\n", argv[4]);
        return 1;
    }
    return 0;
}

const Commands kCommands("stacademy", {{"page", "<game folder> <page> <file.png> [key]...",
                                        "draw a page of the data viewer after the keys given", cmdPage}});

} // namespace
