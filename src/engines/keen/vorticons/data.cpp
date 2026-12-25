// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/data.h"

#include "engines/keen/files.h"
#include "engines/keen/vorticons/screen.h"
#include "engines/keen/vorticons/text.h"

#include <array>
#include <cstddef>
#include <span>
#include <utility>

namespace reluva::keen::vorticons {

namespace {

using Bytes = std::vector<uint8_t>;

constexpr std::array<int, 19> kLevels = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 80, 81, 90};
constexpr std::array<const char *, 4> kTexts = {"HELPTEXT", "STORYTXT", "ENDTEXT", "PREVIEWS"};

Error loadGraphics(const EpisodeFiles &files, Graphics &out) {
    Bytes head;
    Bytes latch;
    Bytes sprit;
    if (Error err = files.read("EGAHEAD", head))
        return err;
    if (Error err = files.read("EGALATCH", latch))
        return err;
    if (Error err = files.read("EGASPRIT", sprit))
        return err;
    return readGraphics(head, latch, sprit, out);
}

Error loadLevels(const EpisodeFiles &files, size_t tiles, std::vector<Data::NamedLevel> &out) {
    for (const int number : kLevels) {
        const std::string name = std::string("LEVEL") + (number < 10 ? "0" : "") + std::to_string(number);
        Bytes file;
        if (Error err = files.read(name, file))
            return err;
        Level level;
        if (Error err = readLevel(file, level))
            return files.fault(name, err);
        for (const uint16_t tile : level.tiles)
            if (tile >= tiles)
                return files.fault(name, Error::fail("it has a tile that isn't there"));
        out.push_back({name, std::move(level)});
    }
    return Error::success();
}

Error loadScreens(const EpisodeFiles &files, int episode, std::vector<NamedPicture> &out) {
    const std::vector<std::string> names =
        episode == 1 ? std::vector<std::string>{"FINALE", "PREVIEW2", "PREVIEW3"} : std::vector<std::string>{"FINALE"};
    for (const std::string &name : names) {
        Bytes file;
        if (Error err = files.read(name, file))
            return err;
        Picture picture;
        if (Error err = readScreen(file, picture))
            return files.fault(name, err);
        out.push_back({name, std::move(picture)});
    }
    return Error::success();
}

Error loadSounds(const EpisodeFiles &files, const Program &program, std::vector<SoundEffect> &out) {
    if (!program.sounds().empty())
        return readSounds(program.sounds(), out);
    Bytes file;
    if (Error err = files.read("SOUNDS", file))
        return err;
    if (Error err = readSounds(file, out))
        return files.fault("SOUNDS", err);
    return Error::success();
}

Error loadTexts(const EpisodeFiles &files, const Program &program, std::vector<Data::Text> &out) {
    for (const std::string name : kTexts) {
        Bytes bytes;
        const auto inside = program.text(name);
        if (!inside.empty())
            bytes.assign(inside.begin(), inside.end());
        else if (Error err = files.read(name, bytes))
            return err;
        const size_t size = textSize(bytes);
        if (size == 0)
            return files.fault(name, Error::fail("it has no end"));
        bytes.resize(size);
        out.push_back({name, std::move(bytes)});
    }
    return Error::success();
}

} // namespace

Error load(const std::filesystem::path &dir, int episode, Data &out) {
    out = {};
    out.episode = episode;
    const EpisodeFiles files(dir, episode);
    Bytes program;
    if (Error err = files.readProgram(program))
        return err;
    if (Error err = out.program.load(program, episode))
        return files.programFault(err);
    if (Error err = loadGraphics(files, out.graphics))
        return err;
    if (out.graphics.tiles.size() > out.program.tiles().size())
        return files.fault("EGAHEAD", Error::fail("it has more tiles than the program knows"));
    if (Error err = loadLevels(files, out.graphics.tiles.size(), out.levels))
        return err;
    if (Error err = loadScreens(files, episode, out.screens))
        return err;
    if (Error err = loadSounds(files, out.program, out.sounds))
        return err;
    return loadTexts(files, out.program, out.texts);
}

} // namespace reluva::keen::vorticons
