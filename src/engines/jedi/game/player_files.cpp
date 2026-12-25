// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/player_files.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/save_replace.h"
#include "common/stream.h"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace reluva::jedi {

namespace {

constexpr const char *kAgents = "DARKPILO.CFG";
constexpr const char *kSettings = "JEDI.CFG";

// What the first of the folders to have a good one has.
template<typename Parse, typename Out>
void readFirst(const char *name, const std::filesystem::path (&folders)[2], Parse parse, Out &out) {
    out = {};
    for (const std::filesystem::path &folder : folders) {
        const std::optional<std::filesystem::path> file = folder.empty() ? std::nullopt : fs::findFile(folder, name);
        if (!file)
            continue;
        std::vector<uint8_t> data;
        Error err = readFile(*file, data) ? parse(data, out) : Error::fail("can't be read");
        if (!err)
            return;
        log::warning("%s: %s", file->string().c_str(), err.message.c_str());
        out = {};
    }
}

} // namespace

void PlayerFiles::read() {
    const std::filesystem::path folders[] = {_folder, _install};
    readFirst(kAgents, folders, parseAgents, agents);
    readFirst(kSettings, folders, parseSettings, settings);
}

Error PlayerFiles::writeAgents() const {
    return write(kAgents, encodeAgents(agents));
}

Error PlayerFiles::writeSettings() const {
    return write(kSettings, settings.encode());
}

Error PlayerFiles::write(const char *name, const std::vector<uint8_t> &data) const {
    if (_folder.empty() || replaceSaveFile(_folder / name, data))
        return Error::success();
    return Error::fail("Can't write " + (_folder / name).string() + ".");
}

} // namespace reluva::jedi
