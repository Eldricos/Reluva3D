// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/clue/game/case_journal.h"

#include "common/save_replace.h"

#include <fstream>
#include <span>
#include <sstream>
#include <string>
#include <utility>

namespace reluva::clue {

CaseJournal::CaseJournal(std::filesystem::path file) : _file(std::move(file)) {
    std::ifstream in(_file, std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream fields(line);
        uint32_t seed = 0;
        int played = 0;
        if (fields >> seed >> played)
            _played[seed] = played;
    }
}

bool CaseJournal::isLatest(uint32_t seed, int played) const {
    const auto known = _played.find(seed);
    return known != _played.end() && known->second == played;
}

Error CaseJournal::note(uint32_t seed, int played) {
    const auto [known, added] = _played.try_emplace(seed, played);
    if (!added) {
        if (played <= known->second)
            return Error::success();
        known->second = played;
    }
    std::string text;
    for (const auto &[deal, far] : _played)
        text += std::to_string(deal) + " " + std::to_string(far) + "\n";
    if (!replaceSaveFile(_file, std::span(reinterpret_cast<const uint8_t *>(text.data()), text.size())))
        return Error::fail("couldn't write " + _file.string());
    return Error::success();
}

} // namespace reluva::clue
