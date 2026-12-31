// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/data_archive.h"

#include "common/bytes.h"
#include "common/stream.h"
#include "engines/factor5/formats/read.h"

#include <span>
#include <system_error>
#include <utility>

namespace reluva::factor5 {

namespace {

// Where the fields are in a section of DATA.HDR and in a directory entry.
constexpr size_t kSectionStart = 28;
constexpr size_t kEntryFlags = 12;
constexpr size_t kEntryCount = 14;
constexpr size_t kEntryName = 16;

} // namespace

Error DataArchive::open(const std::filesystem::path &list, const std::filesystem::path &data) {
    _path = data;
    _entries.clear();
    _byName.clear();
    std::vector<uint8_t> sections;
    if (!readFile(list, sections) || sections.empty() || sections.size() % kDataSectionSize != 0)
        return Error::fail(list.filename().string() + " can't be read");
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(data, ec);
    if (ec)
        return Error::fail(data.filename().string() + " can't be read");
    const Error damaged = Error::fail(data.filename().string() + " is damaged");

    for (size_t at = 0; at < sections.size(); at += kDataSectionSize) {
        const std::string section = readName(sections, at, kDataNameSize);
        const uint64_t start = readLE32(&sections[at + kSectionStart]);
        std::vector<uint8_t> head;
        if (!readPart(data, start, 8, head))
            return damaged;
        const uint64_t directory = readLE32(head.data());
        const uint64_t directorySize = readLE32(&head[4]);
        std::vector<uint8_t> entries;
        if (start + directory + directorySize > size || directorySize % kDataEntrySize != 0 ||
            !readPart(data, start + directory, size_t(directorySize), entries))
            return damaged;
        // The folders open at an entry, outermost first: each one's path,
        // and the entry it ends before.
        std::vector<std::pair<std::string, size_t>> folders = {{section + "/", entries.size()}};
        for (size_t e = 0; e < entries.size(); e += kDataEntrySize) {
            while (e >= folders.back().second)
                folders.pop_back();
            const std::string path = folders.back().first + readName(entries, e + kEntryName, kDataNameSize);
            if (entries[e + kEntryFlags] & kDataFolder) {
                const size_t end = e + readLE16(&entries[e + kEntryCount]);
                if (end <= e || end > folders.back().second)
                    return damaged;
                folders.emplace_back(path + "/", end);
                continue;
            }
            ArchiveEntry file{path, start + readLE32(&entries[e]), readLE32(&entries[e + 4])};
            if (file.offset + file.size > size)
                return damaged;
            _byName.emplace(normalizeArchiveName(path), _entries.size());
            _entries.push_back(std::move(file));
        }
    }
    return Error::success();
}

std::vector<std::string> DataArchive::list() const {
    return entryNames(_entries);
}

bool DataArchive::has(std::string_view name) const {
    return _byName.contains(normalizeArchiveName(name));
}

Error DataArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    return readEntry(*this, _path, _entries, _byName, name, out);
}

} // namespace reluva::factor5
