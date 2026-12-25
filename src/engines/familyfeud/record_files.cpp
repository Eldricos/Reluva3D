// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/record_files.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/stream.h"

#include <cstdint>
#include <system_error>
#include <vector>

namespace reluva::familyfeud {

namespace {

constexpr const char *kChampionsFile = "champs.lst";
constexpr const char *kAskedFile = "flags.ff";

} // namespace

Records RecordFiles::load() const {
    const auto read = [this](const char *name) {
        std::vector<uint8_t> bytes;
        for (const auto &folder : {_saveFolder, _gameFolder})
            if (const auto path = folder.empty() ? std::nullopt : fs::findFile(folder, name))
                if (readFile(*path, bytes))
                    break;
        return bytes;
    };
    return {readChampions(read(kChampionsFile)), readQuestionFlags(read(kAskedFile))};
}

void RecordFiles::saveAsked(const Records &records) const {
    if (_saveFolder.empty())
        return;
    std::error_code ec;
    std::filesystem::create_directories(_saveFolder, ec);
    if (!writeFile(_saveFolder / kAskedFile, writeQuestionFlags(records.asked)))
        log::warning("familyfeud: %s can't be written", kAskedFile);
}

} // namespace reluva::familyfeud
