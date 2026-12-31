// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simfarm/formats/archive.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::simfarm {

Error readArchive(std::span<const uint8_t> index, std::span<const uint8_t> archive, std::vector<ArchiveFile> &out) {
    constexpr size_t kEntry = 20;
    constexpr size_t kName = 16;
    out.clear();
    if (index.size() < 2 * kEntry || index.size() % kEntry)
        return Error::fail("isn't the archive's index");
    // The last entry only says where the archive ends.
    for (size_t at = 0; at + kEntry < index.size(); at += kEntry) {
        const auto name = index.subspan(at, kName);
        const uint32_t from = readLE32(&index[at + kName]);
        const uint32_t to = readLE32(&index[at + kEntry + kName]);
        if (from > to || to > archive.size())
            return Error::fail("the archive is cut short");
        out.push_back({std::string(name.begin(), std::ranges::find(name, uint8_t(0))),
                       {archive.begin() + from, archive.begin() + to}});
    }
    return Error::success();
}

const ArchiveFile *findIn(const std::vector<ArchiveFile> &files, std::string_view name) {
    const auto it = std::ranges::find(files, name, &ArchiveFile::name);
    return it == files.end() ? nullptr : &*it;
}

std::vector<std::string> readableLines(std::string_view text) {
    std::vector<std::string> lines(1);
    for (const char c : text) {
        if (c == '\n' || c == '~')
            lines.emplace_back();
        else if (c == '@')
            lines.back() += ' ';
        else if (uint8_t(c) >= ' ')
            lines.back() += c;
    }
    for (std::string &line : lines)
        line.erase(line.find_last_not_of(' ') + 1);
    const auto repeats =
        std::ranges::unique(lines, [](const std::string &a, const std::string &b) { return a.empty() && b.empty(); });
    lines.erase(repeats.begin(), repeats.end());
    while (!lines.empty() && lines.back().empty())
        lines.pop_back();
    return lines;
}

} // namespace reluva::simfarm
