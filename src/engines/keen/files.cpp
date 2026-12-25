// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/files.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/keen/releases.h"

namespace reluva::keen {

EpisodeFiles::EpisodeFiles(const std::filesystem::path &dir, int episode)
    : _dir(dir), _ending(".CK" + std::to_string(episode)) {
    if (const Game *game = findGame("keen" + std::to_string(episode)))
        _program = game->program();
}

Error EpisodeFiles::read(const std::string &name, std::vector<uint8_t> &out) const {
    return readNamed(name + _ending, out);
}

Error EpisodeFiles::readProgram(std::vector<uint8_t> &out) const {
    return readNamed(_program, out);
}

Error EpisodeFiles::readNamed(const std::string &file, std::vector<uint8_t> &out) const {
    const auto path = fs::findFile(_dir, file);
    if (!path)
        return Error::fail(file + " is missing");
    return readFile(*path, out) ? Error::success() : Error::fail(file + " can't be read");
}

Error EpisodeFiles::fault(const std::string &name, const Error &err) const {
    return Error::fail(name + _ending + ": " + err.message);
}

Error EpisodeFiles::programFault(const Error &err) const {
    return Error::fail(_program + ": " + err.message);
}

} // namespace reluva::keen
