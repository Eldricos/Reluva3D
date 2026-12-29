// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/formats/lang.h"

#include "common/pe.h"
#include "common/text.h"

namespace reluva::age {

Error GameStrings::load(const SearchSet &files) {
    _strings.clear();
    _own.clear();
    std::vector<uint8_t> data;
    if (!files.read(kOwnTextFile, data))
        _own = readOwnText(std::string_view(reinterpret_cast<const char *>(data.data()), data.size()));
    if (Error err = files.read("mmlang.dll", data))
        return err;
    PeImage image;
    if (Error err = parsePe(data, image))
        return Error::fail("mmlang.dll: " + err.message);
    return readPeStrings(data, image, _strings);
}

std::string GameStrings::get(uint32_t id, const std::string &fallback) const {
    auto it = _strings.find(id);
    return it == _strings.end() ? fallback : it->second;
}

std::string GameStrings::say(OwnLine line, const std::vector<std::string> &args) const {
    return text::withArgs(own(line.english()), args);
}

std::string GameStrings::own(std::string_view english) const {
    const auto it = _own.find(english);
    return it == _own.end() ? std::string(english) : it->second;
}

} // namespace reluva::age
