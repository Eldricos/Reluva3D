// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Battleship: Surface Thunder command that reads every file
// of the kinds Reluva has readers for: a line for each, for checking the
// readers against the game's own files.

#include "common/bytes.h"
#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/surfacethunder/formats/map.h"
#include "engines/surfacethunder/formats/model.h"
#include "engines/surfacethunder/formats/picture.h"
#include "engines/surfacethunder/formats/script.h"
#include "engines/surfacethunder/formats/sound.h"
#include "engines/surfacethunder/formats/sprite.h"
#include "engines/surfacethunder/formats/text.h"
#include "engines/surfacethunder/pages/pages.h"

#include <cstdio>
#include <string>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace st = reluva::surfacethunder;

// FNV-1a: what was decoded, in a word for the line.
struct Hash {
    uint64_t h = 0xcbf29ce484222325ull;
    void add(const void *p, size_t n) {
        for (size_t i = 0; i < n; ++i)
            h = (h ^ static_cast<const uint8_t *>(p)[i]) * 0x100000001b3ull;
    }
    std::string hex() const {
        char buf[20];
        std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(h));
        return buf;
    }
};

std::string describePicture(const st::Picture &pic, Hash &hash) {
    hash.add(pic.pixels.data(), pic.pixels.size() * 2);
    hash.add(pic.alpha.data(), pic.alpha.size());
    if (pic.depth == 1)
        hash.add(pic.palette.data(), sizeof(pic.palette));
    return std::to_string(pic.w) + " x " + std::to_string(pic.h) + (pic.alpha.empty() ? "" : ", alpha");
}

std::string describeSprite(const st::Sprite &sprite, Hash &hash) {
    for (const auto &f : sprite.frames) {
        hash.add(f.index.data(), f.index.size());
        hash.add(f.alpha.data(), f.alpha.size());
    }
    hash.add(sprite.palette.data(), sizeof(sprite.palette));
    return std::to_string(sprite.w) + " x " + std::to_string(sprite.h) + ", " + std::to_string(sprite.frames.size()) +
           " frames";
}

// What one file decodes to, or why it doesn't; empty for a kind without a reader.
std::string decode(const std::string &name, const std::vector<uint8_t> &bytes, bool &failed) {
    const std::string lower = reluva::fs::toLower(name);
    Hash hash;
    std::string what;
    Error err;
    if (lower.ends_with(".mgtext")) {
        st::TextFile text;
        if (!(err = st::parseText(bytes, text))) {
            for (const auto &[id, line] : text.lines) {
                hash.add(&id, 4);
                hash.add(line.data(), line.size() + 1);
            }
            what = std::to_string(text.lines.size()) + " lines";
        }
    } else if (lower.ends_with(".mgsnd") || lower.ends_with(".mgmusic")) {
        reluva::audio::Sound sound;
        if (!(err = st::parseSound(bytes, sound))) {
            hash.add(sound.samples.data(), sound.samples.size() * 2);
            what = std::to_string(sound.rate) + " Hz, " + std::to_string(sound.channels) + " channels, " +
                   std::to_string(sound.frames()) + " frames";
        }
    } else if (lower.ends_with(".mgp")) {
        st::Picture pic;
        size_t at = 0;
        if (!(err = st::parsePicture(bytes, at, pic)))
            what = describePicture(pic, hash);
        if (!err && at != bytes.size())
            err = Error::fail(std::to_string(bytes.size() - at) + " bytes after its picture");
    } else if (lower.ends_with(".m2d")) {
        // A count, then that many pictures one after another.
        if (bytes.size() < 4)
            err = Error::fail("too short");
        const uint32_t count = bytes.size() < 4 ? 0 : reluva::readLE32(bytes.data());
        size_t at = 4;
        st::Picture pic;
        for (uint32_t i = 0; i < count && !err; ++i)
            if (!(err = st::parsePicture(bytes, at, pic)))
                what = describePicture(pic, hash);
        if (!err && at != bytes.size())
            err = Error::fail(std::to_string(bytes.size() - at) + " bytes after its pictures");
        what = std::to_string(count) + " pictures of " + what;
    } else if (lower.ends_with(".npf")) {
        // Not checked for an end: Tiki2's has 64 bytes the game never reads.
        st::Model model;
        if (!(err = st::parseModel(bytes, model))) {
            size_t faces = 0;
            for (const st::Model::Object &obj : model.objects) {
                faces += obj.faces.size();
                for (const st::Model::Vertex &v : obj.vertices)
                    hash.add(&v, sizeof(v));
                hash.add(obj.uvs.data(), obj.uvs.size() * sizeof(obj.uvs[0]));
                for (const st::Model::Face &f : obj.faces)
                    hash.add(&f, sizeof(f));
            }
            for (const st::Model::Material &m : model.materials)
                if (m.textured)
                    describePicture(m.texture, hash);
            what = std::to_string(model.objects.size()) + " objects, " + std::to_string(faces) + " faces, " +
                   std::to_string(model.materials.size()) + " materials";
        }
    } else if (lower.ends_with(".gmb")) {
        st::MapFile map;
        if (!(err = st::parseMap(bytes, map))) {
            for (const st::MapFile::Record &r : map.records) {
                hash.add(&r.kind, sizeof(r.kind));
                hash.add(r.data.data(), r.data.size());
            }
            what = std::to_string(map.records.size()) + " records, " +
                   (map.templates.empty() ? std::to_string(map.placements.size()) + " placed"
                                          : std::to_string(map.templates.size()) + " templates");
        }
    } else if (lower.ends_with(".geo")) {
        st::Grid grid;
        if (!(err = st::parseGrid(bytes, grid))) {
            for (const st::Grid::Tile &t : grid.tiles) {
                hash.add(&t.kind, 1);
                hash.add(&t.turn, 1);
                hash.add(&t.height, sizeof(t.height));
            }
            what = std::to_string(grid.w) + " x " + std::to_string(grid.h) + " tiles";
        }
    } else if (lower.ends_with(".gle") || lower.ends_with(".slg")) {
        st::Script script;
        if (!(err = lower.ends_with(".gle") ? st::parseScript(bytes, script) : st::parseScriptLayout(bytes, script))) {
            for (const st::Script::Node &n : script.nodes) {
                hash.add(n.command.data(), n.command.size());
                const int32_t v[] = {n.argument, n.second, n.next[0], n.next[1], n.back};
                hash.add(v, sizeof(v));
            }
            hash.add(script.labels.data(), script.labels.size() * sizeof(script.labels[0]));
            what = std::to_string(script.nodes.size()) + " nodes";
            if (!script.labels.empty())
                what += ", " + std::to_string(script.labels.size()) + " labels";
        }
    } else if (lower.ends_with(".mgs")) {
        st::Sprite sprite;
        if (!(err = st::parseSprite(bytes, sprite)))
            what = describeSprite(sprite, hash);
    } else if (lower.ends_with(".mgfont")) {
        st::Font font;
        if (!(err = st::parseFont(bytes, font))) {
            for (const auto &g : font.glyphs)
                hash.add(&g, sizeof(g));
            what = "characters " + std::to_string(font.first) + "-" + std::to_string(font.last) + ", " +
                   describeSprite(font.sprite, hash);
        }
    } else
        return "";
    if (err) {
        failed = true;
        return err.message;
    }
    return what + ", " + hash.hex();
}

int cmdDecode(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool surfacethunder decode <game folder>\n");
        return 2;
    }
    st::ViewerData data;
    if (Error err = data.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    int read = 0;
    int failed = 0;
    for (const auto &mgf : data.archives)
        for (const auto &entry : mgf->entries()) {
            std::vector<uint8_t> bytes;
            bool bad = false;
            std::string line;
            if (Error err = mgf->readEntry(entry, bytes)) {
                bad = true;
                line = err.message;
            } else
                line = decode(entry.name, bytes, bad);
            if (line.empty())
                continue;
            ++(bad ? failed : read);
            std::printf("%s: %s%s\n", entry.name.c_str(), bad ? "not read: " : "", line.c_str());
        }
    std::printf("%d files read, %d not\n", read, failed);
    return 0;
}

const Commands kCommands("surfacethunder", {
                                               {"decode", "<game folder>",
                                                "read every file Reluva has a reader for, a line for each", cmdDecode},
                                           });

} // namespace
