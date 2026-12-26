// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/player_files.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/save_replace.h"
#include "common/stream.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <system_error>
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

int64_t PlayerFiles::agentsWritten() const {
    for (const std::filesystem::path &folder : {_folder, _install}) {
        const std::optional<std::filesystem::path> file = folder.empty() ? std::nullopt : fs::findFile(folder, kAgents);
        if (!file)
            continue;
        std::error_code ec;
        const auto written = std::filesystem::last_write_time(*file, ec);
        // Not every library can turn a file's clock into the system's itself.
        const auto ago = std::filesystem::file_time_type::clock::now() - written;
        return ec ? 0
                  : std::chrono::duration_cast<std::chrono::seconds>(
                        std::chrono::system_clock::now().time_since_epoch() - ago)
                        .count();
    }
    return 0;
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
