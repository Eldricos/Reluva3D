// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/patch.h"

#include "common/bytes.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/gamepp/detection.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <system_error>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr uint64_t kMostUpdate = 32u << 20; // the real one has 4.5 MB
constexpr size_t kMostUnpacked = 256u << 20;

// What follows the program's own sections: where the last ends.
size_t endOfSections(const std::vector<uint8_t> &program) {
    constexpr size_t kSection = 40;
    if (program.size() < 64 || readLE16(program.data()) != 0x5a4d)
        return 0;
    const size_t header = readLE32(&program[60]);
    if (header > program.size() || program.size() - header < 24)
        return 0;
    const size_t sections = readLE16(&program[header + 6]);
    const size_t first = header + 24 + readLE16(&program[header + 20]);
    if (first > program.size() || (program.size() - first) / kSection < sections)
        return 0;
    size_t end = 0;
    for (size_t i = 0; i < sections; ++i) {
        const uint8_t *s = &program[first + i * kSection];
        end = std::max(end, size_t(readLE32(s + 16)) + readLE32(s + 20));
    }
    return end;
}

// Each byte by the 256 numbers made from the key, in turn (0x401255, 0x40119a).
void unscramble(std::span<uint8_t> data, uint32_t key) {
    std::array<uint16_t, 256> numbers{};
    for (uint16_t &n : numbers) {
        key = key * 0x343fd + 0x269ec3;
        n = key >> 16 & 0x7fff;
    }
    for (size_t i = 0; i < data.size(); ++i) {
        const uint16_t n = numbers[i % numbers.size()];
        data[i] = uint8_t((data[i] ^ (n & 0xff)) - (n >> 8));
    }
}

const char *folderOfLanguage(const std::string &language) {
    constexpr std::array<std::pair<const char *, const char *>, 4> kFolders = {
        {{"de", "Deu/"}, {"es", "Esp/"}, {"fr", "Fra/"}, {"it", "Ita/"}}};
    for (const auto &[code, folder] : kFolders)
        if (language == code)
            return folder;
    return "Eng/";
}

} // namespace

Error readUpdate(const std::filesystem::path &file, const std::string &language, std::vector<CabinetFile> &out) {
    out.clear();
    const Error another = Error::fail("isn't Force Commander's 1.1 update");
    std::error_code ec;
    std::vector<uint8_t> data;
    if (std::filesystem::file_size(file, ec) > kMostUpdate || ec || !readFile(file, data))
        return another;
    const size_t start = endOfSections(data);
    constexpr size_t kHead = 8;
    if (!start || start > data.size() || data.size() - start < kHead || std::memcmp(&data[start], "1CNT", 4) != 0)
        return another;
    const std::span<uint8_t> cabinet = std::span(data).subspan(start + kHead);
    unscramble(cabinet, readLE32(&data[start + 4]));
    std::vector<CabinetFile> files;
    if (Error err = unpackCabinet(cabinet, files, kMostUnpacked))
        return err;

    for (CabinetFile &f : files)
        for (const std::string folder : {"Common/", folderOfLanguage(language)})
            if (f.name.starts_with(folder)) {
                f.name.erase(0, folder.size());
                out.push_back(std::move(f));
                break;
            }
    const auto has = [&](const char *name) {
        return std::any_of(out.begin(), out.end(),
                           [&](const CabinetFile &f) { return text::equalsIgnoreCase(f.name, name); });
    };
    if (has(kProgram) && has(kPatchArchive))
        return Error::success();
    out.clear();
    return another;
}

} // namespace reluva::gamepp
