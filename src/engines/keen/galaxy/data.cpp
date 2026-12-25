// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/data.h"

#include "engines/keen/files.h"

#include <cstdint>
#include <string>

namespace reluva::keen::galaxy {

Error load(const std::filesystem::path &dir, int episode, Data &out) {
    out = {};
    out.episode = episode;
    const EpisodeFiles files(dir, episode);
    std::vector<uint8_t> file;
    if (Error err = files.readProgram(file))
        return err;
    if (Error err = out.program.load(file, episode))
        return files.programFault(err);
    if (Error err = files.read("EGAGRAPH", file))
        return err;
    if (Error err = readGraphics(file, out.program, out.graphics))
        return files.fault("EGAGRAPH", err);
    if (Error err = files.read("GAMEMAPS", file))
        return err;
    if (Error err = readMaps(file, out.program, out.maps))
        return files.fault("GAMEMAPS", err);
    if (Error err = files.read("AUDIO", file))
        return err;
    if (Error err = readAudio(file, out.program, out.audio))
        return files.fault("AUDIO", err);
    return Error::success();
}

} // namespace reluva::keen::galaxy
