// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/stamp.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/platformer/formats/text_file.h"

#include <algorithm>
#include <optional>
#include <set>
#include <string>

namespace reluva::platformer {

namespace {

constexpr const char *kExtension = ".txt";

std::filesystem::path stampsDir(const std::filesystem::path &gameDir) {
    const auto found = fs::findDirectory(gameDir, kStampsFolder);
    return found ? *found : gameDir / kStampsFolder;
}

// The file of a stamp there is, in whatever case its extension is.
std::optional<std::filesystem::path> stampFile(const std::filesystem::path &gameDir, const std::string &name) {
    return fs::findFile(stampsDir(gameDir), name + kExtension);
}

} // namespace

Error parseStamp(std::string_view text, Stamp &out, int tiles) {
    out = Stamp();
    std::vector<TextSection> sections;
    if (Error err = splitSections(text, sections))
        return err;
    const TextSection *props = nullptr;
    std::set<std::string> named;
    for (const TextSection &s : sections) {
        // Read whole or not at all: a second of one would be left out.
        if (!named.insert(s.name).second)
            return Error::fail(text::format("line %d: a stamp has [%s] once", s.line, s.name.c_str()));
        if (s.name == "stamp")
            props = &s;
        else if (s.name != "background" && s.name != "foreground" && s.name != "objects")
            return Error::fail(text::format("line %d: a stamp has no [%s] section", s.line, s.name.c_str()));
    }
    if (!props)
        return Error::fail("it has no [stamp] section");
    Stamp stamp;
    int width = 0;
    int height = 0;
    for (size_t i = 0; i < props->lines.size(); ++i) {
        std::string key;
        std::string value;
        bool good = keyValue(props->lines[i], key, value);
        if (good && key == "width") {
            good = parseNumber(value, width, 1, kMaxLevelSize);
        } else if (good && key == "height") {
            good = parseNumber(value, height, 1, kMaxLevelSize);
        } else if (good && key == "tiles") {
            stamp.tiles = value == "1";
            good = value == "0" || value == "1";
        } else {
            good = false;
        }
        if (!good)
            return Error::fail(text::format("line %d: \"%s\" isn't a stamp's width, height or tiles",
                                            props->lineNumbers[i], props->lines[i].c_str()));
    }
    if (width == 0 || height == 0)
        return Error::fail("[stamp] doesn't give its width and height");
    // Objects alone have no planes to give.
    if (!stamp.tiles)
        for (const TextSection &s : sections)
            if (s.name == "background" || s.name == "foreground")
                return Error::fail(text::format("line %d: a stamp of objects alone has no tiles", s.line));
    stamp.piece.create(width, height);
    if (Error err = parseLevelParts(sections, stamp.piece, tiles, stamp.tiles))
        return err;
    out = std::move(stamp);
    return Error::success();
}

std::string writeStamp(const Stamp &stamp) {
    std::string out = "# A stamp of a Reluva platformer game (docs/engines/platformer/formats/stamp.md).\n[stamp]\n";
    out += "width=" + std::to_string(stamp.piece.width) + "\nheight=" + std::to_string(stamp.piece.height) + "\n";
    out += std::string("tiles=") + (stamp.tiles ? "1" : "0") + "\n";
    return out + writeLevelParts(stamp.piece, stamp.tiles);
}

bool stampName(std::string_view name) {
    return !name.empty() && name.size() <= size_t(kMaxStampName) && std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    });
}

std::filesystem::path stampPath(const std::filesystem::path &gameDir, const std::string &name) {
    const auto found = stampFile(gameDir, name);
    return found ? *found : stampsDir(gameDir) / (name + kExtension);
}

namespace {

// The stems of the .txt files in stamps/ whose names a stamp can or can't have, in order.
std::vector<std::string> stampFiles(const std::filesystem::path &gameDir, bool good) {
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(stampsDir(gameDir), ec)) {
        const std::string name = entry.path().stem().string();
        if (entry.is_regular_file(ec) && text::toLower(entry.path().extension().string()) == kExtension &&
            stampName(name) == good)
            names.push_back(good ? name : entry.path().filename().string());
    }
    std::stable_sort(names.begin(), names.end());
    return names;
}

} // namespace

std::vector<std::string> stampNames(const std::filesystem::path &gameDir) {
    return stampFiles(gameDir, true);
}

std::vector<std::string> badlyNamedStamps(const std::filesystem::path &gameDir) {
    return stampFiles(gameDir, false);
}

Error loadStamp(const std::filesystem::path &gameDir, const std::string &name, Stamp &out, int tiles) {
    out = Stamp();
    std::string text;
    const auto file = stampFile(gameDir, name);
    if (!stampName(name) || !file || !readText(*file, text))
        return Error::fail("the stamp " + name + " can't be read");
    if (Error err = parseStamp(text, out, tiles))
        return Error::fail("the stamp " + name + ": " + err.message);
    return Error::success();
}

Error saveStamp(const std::filesystem::path &gameDir, const std::string &name, const Stamp &stamp) {
    if (!stampName(name))
        return Error::fail("a stamp's name is letters, numbers, - and _");
    std::error_code ec;
    std::filesystem::create_directories(stampsDir(gameDir), ec);
    return writeText(stampPath(gameDir, name), writeStamp(stamp));
}

Error renameStamp(const std::filesystem::path &gameDir, const std::string &from, const std::string &to) {
    if (!stampName(to))
        return Error::fail("a stamp's name is letters, numbers, - and _");
    const auto file = stampFile(gameDir, from);
    if (!file)
        return Error::fail("there's no stamp " + from);
    // Another stamp's name is taken; this one's in another case isn't.
    if (const auto there = stampFile(gameDir, to); there && text::toLower(from) != text::toLower(to))
        return Error::fail("there's a stamp " + to + " already");
    std::error_code ec;
    std::filesystem::rename(*file, stampsDir(gameDir) / (to + kExtension), ec);
    if (ec)
        return Error::fail("the stamp " + from + " can't be renamed");
    return Error::success();
}

Error deleteStamp(const std::filesystem::path &gameDir, const std::string &name) {
    const auto file = stampFile(gameDir, name);
    std::error_code ec;
    if (!file || !std::filesystem::remove(*file, ec))
        return Error::fail("the stamp " + name + " can't be deleted");
    return Error::success();
}

} // namespace reluva::platformer
