// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that reads every menu's layout of an
// install, looks for each picture and font it names, and draws it in the
// window it's made for, as the data viewer's menus page does.

#include "common/fs.h"
#include "common/md5.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/pages/viewers.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// The pictures a control names, and its parts', with what names them.
void picturesOf(const odyssey::GUIControl &c, std::map<std::string, std::string> &pictures,
                std::set<std::string> &fonts, const std::string &where) {
    auto add = [&](const std::string &name) {
        if (!name.empty())
            pictures.emplace(fs::toLower(name), where + " " + c.tag);
    };
    for (const std::optional<odyssey::GUIBorder> *b :
         {&c.border, &c.highlight, &c.selected, &c.highlightSelected, &c.progress})
        if (*b) {
            add((*b)->corner);
            add((*b)->edge);
            add((*b)->fill);
        }
    if (c.thumb)
        add(c.thumb->image);
    if (c.dir)
        add(c.dir->image);
    if (c.text && !c.text->font.empty())
        fonts.insert(fs::toLower(c.text->font));
    for (const odyssey::GUIControl &p : c.protoItem)
        picturesOf(p, pictures, fonts, where);
    for (const odyssey::GUIControl &s : c.scrollBar)
        picturesOf(s, pictures, fonts, where);
}

int cmdMenus(int argc, char **argv) {
    const bool hash = argc == 4 && std::strcmp(argv[3], "-hash") == 0;
    if (argc != 3 && !hash) {
        std::fprintf(stderr, "usage: reluva-tool odyssey menus <game folder> [-hash]\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    std::string ini;
    if (const std::optional<std::filesystem::path> p = fs::findFile(root, "swkotor.ini")) {
        std::ifstream in(*p, std::ios::binary);
        ini.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    odyssey::kotor::Resources resources;
    if (Error err = resources.open(root, ini)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    odyssey::TalkTable talk;
    const std::optional<std::filesystem::path> tlk = fs::findFile(root, "dialog.tlk");
    const bool talking = tlk && !talk.open(*tlk);

    odyssey::GUIPictures pictures(resources);
    odyssey::GUIPainter painter(pictures, talking ? &talk : nullptr);
    std::map<int32_t, size_t> kinds;
    std::map<std::string, std::string> named;
    std::set<std::string> fonts;
    std::vector<std::string> failures;
    size_t layouts = 0;
    Md5 drawn;
    for (const odyssey::ResourceName &r : odyssey::resourcesOf(resources, {odyssey::resourceTypeOf("gui")})) {
        std::vector<uint8_t> bytes;
        odyssey::GFF gff;
        odyssey::GUILayout layout;
        if (Error err = resources.read(r.resref, r.type, bytes);
            err || (err = gff.read(bytes)) || (err = layout.read(gff))) {
            failures.push_back(r.resref + ": " + err.message);
            continue;
        }
        ++layouts;
        picturesOf(layout.panel(), named, fonts, r.resref);
        for (const odyssey::GUIControl &c : layout.controls()) {
            ++kinds[c.type];
            picturesOf(c, named, fonts, r.resref);
        }
        const odyssey::GUIExtent &p = layout.panel().extent;
        Surface screen;
        screen.create(std::max(640, p.left + p.width), std::max(480, p.top + p.height), PixelFormat::kRGBA32);
        const bool small = screen.w == 640 && screen.h == 480;
        painter.draw(screen, layout, small ? odyssey::GUIPlacement::kCentred640 : odyssey::GUIPlacement::kAsGiven);
        if (hash) {
            drawn.update(r.resref.data(), r.resref.size());
            drawn.update(screen.pixels.data(), screen.pixels.size());
        }
    }
    size_t missing = 0;
    for (const auto &[name, where] : named)
        if (!pictures.get(name).read) {
            ++missing;
            std::printf("missing picture: %s (%s)\n", name.c_str(), where.c_str());
        }
    size_t noGlyphs = 0;
    for (const std::string &f : fonts)
        if (pictures.get(f).glyphs.empty()) {
            ++noGlyphs;
            std::printf("missing font: %s\n", f.c_str());
        }
    std::string counts;
    for (const auto &[type, n] : kinds)
        counts += (counts.empty() ? "" : ", ") + std::to_string(n) + " of type " + std::to_string(type);
    std::printf("controls: %s\n", counts.c_str());
    for (const std::string &f : failures)
        std::printf("failure: %s\n", f.c_str());
    std::printf("menus: %zu layouts, %zu pictures named (%zu missing), %zu fonts (%zu without glyphs), %zu failures\n",
                layouts, named.size(), missing, fonts.size(), noGlyphs, failures.size());
    if (hash)
        std::printf("drawn: %s\n", drawn.hexDigest().c_str());
    return failures.empty() ? 0 : 1;
}

const Commands kCommands("odyssey", {
                                        {"menus", "<game folder> [-hash]",
                                         "read every menu's layout, look for each picture and font it names, and "
                                         "draw it in the window it's made for; -hash gives the pictures drawn as a "
                                         "checksum",
                                         cmdMenus},
                                    });

} // namespace
