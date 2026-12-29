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
    // Each line its English and, after a tab, what's shown in its place.
    if (!files.read(kOwnTextFile, data)) {
        std::string_view text(reinterpret_cast<const char *>(data.data()), data.size());
        while (!text.empty()) {
            const size_t end = std::min(text.find('\n'), text.size());
            std::string_view line = text.substr(0, end);
            text.remove_prefix(std::min(end + 1, text.size()));
            if (!line.empty() && line.back() == '\r')
                line.remove_suffix(1);
            if (const size_t tab = line.find('\t'); tab != std::string_view::npos)
                _own[std::string(line.substr(0, tab))] = std::string(line.substr(tab + 1));
        }
    }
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
    const auto it = _own.find(line.english());
    return text::withArgs(it == _own.end() ? line.english() : std::string_view(it->second), args);
}

} // namespace reluva::age
