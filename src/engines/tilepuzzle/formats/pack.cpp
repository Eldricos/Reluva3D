// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/pack.h"

#include "engines/tilepuzzle/formats/text_file.h"

#include <algorithm>
#include <cstdio>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kFirstLine = "tilepuzzle pack 1";

// A pack may come from anyone, and the editor writes to the files it
// names: they have to stay in its folder.
bool staysInFolder(std::string_view file) {
    if (file.empty() || file.find_first_of("\\:") != std::string_view::npos)
        return false;
    const std::filesystem::path path(file);
    return path.is_relative() && !path.has_root_path() &&
           std::none_of(path.begin(), path.end(), [](const auto &part) { return part == ".." || part.empty(); });
}

// The list alone, its levels not read yet.
Error parseList(std::string_view text, Pack &out) {
    LineReader in(text);
    if (!in.next() || in.line() != kFirstLine)
        return in.fail("a game's list starts with \"" + std::string(kFirstLine) + "\"");
    while (in.next()) {
        std::string_view key;
        std::string_view value;
        if (!splitKey(in.line(), key, value))
            return in.fail("expected \"<name>: <value>\"");
        if (key == "title") {
            out.title = value;
        } else if (key == "author") {
            out.author = value;
        } else if (key == "level") {
            if (!staysInFolder(value))
                return in.fail("a level's file has to be in the game's folder");
            for (const Pack::Entry &e : out.levels)
                if (e.file == value)
                    return in.fail(e.file + " is listed twice");
            out.levels.push_back({std::string(value), Level()});
        } else {
            return in.fail("unknown name \"" + std::string(key) + "\"");
        }
    }
    if (out.levels.empty())
        return in.fail("the game has no levels");
    if (out.title.empty())
        out.title = "Untitled";
    return Error::success();
}

Error withFile(const std::string &file, const Error &err) {
    return Error::fail(file + ": " + err.message);
}

} // namespace

Error Pack::load(const std::filesystem::path &folder, Pack &out) {
    Pack pack;
    pack.folder = folder;
    std::string text;
    if (Error err = readTextFile(folder / kPackFile, text))
        return withFile(kPackFile, err);
    if (Error err = parseList(text, pack))
        return withFile(kPackFile, err);
    for (Entry &e : pack.levels) {
        if (Error err = readTextFile(folder / e.file, text))
            return withFile(e.file, err);
        if (Error err = parseLevel(text, e.level))
            return withFile(e.file, err);
    }
    out = std::move(pack);
    return Error::success();
}

std::string Pack::readTitle(const std::filesystem::path &folder) {
    Pack pack;
    std::string text;
    if (readTextFile(folder / kPackFile, text) || parseList(text, pack))
        return {};
    return pack.title;
}

Error Pack::saveList() const {
    std::string text(kFirstLine);
    text += "\ntitle: " + title + "\nauthor: " + author + "\n";
    for (const Entry &e : levels)
        text += "level: " + e.file + "\n";
    return writeTextFile(folder / kPackFile, text);
}

Error Pack::saveLevel(size_t index) const {
    return writeTextFile(folder / levels[index].file, writeLevel(levels[index].level));
}

std::string Pack::freeFileName() const {
    for (int n = int(levels.size()) + 1;; ++n) {
        char name[40];
        std::snprintf(name, sizeof name, "levels/level-%02d.txt", n);
        std::error_code ec;
        const bool listed =
            std::any_of(levels.begin(), levels.end(), [&name](const Entry &e) { return e.file == name; });
        if (!listed && !std::filesystem::exists(folder / name, ec))
            return name;
    }
}

Level startingLevel() {
    Level level;
    level.setThing(2, 2, defaultThing(ThingKind::kPlayer));
    level.setGround(level.width() - 3, level.height() - 3, Ground::kExit);
    return level;
}

Error createPack(const std::filesystem::path &folder, const std::string &title) {
    std::error_code ec;
    if (std::filesystem::exists(folder / kPackFile, ec))
        return Error::fail("the folder holds a game already");
    Pack pack;
    pack.folder = folder;
    pack.title = title;
    pack.levels.push_back({pack.freeFileName(), startingLevel()});
    if (Error err = pack.saveLevel(0))
        return err;
    return pack.saveList();
}

} // namespace reluva::tilepuzzle
