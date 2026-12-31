// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/verify.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "engines/factor5/detection.h"

#include <array>
#include <cstdint>
#include <fstream>
#include <string>
#include <system_error>

namespace reluva::factor5 {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *kDamaged = "is cut short or damaged";
// A section in DATA.HDR, and where its place in DATA.DAT is in it.
constexpr uint64_t kSectionSize = 32;
constexpr uint64_t kSectionStart = 28;

uint64_t sizeOf(const stdfs::path &file) {
    std::error_code ec;
    const auto size = stdfs::file_size(file, ec);
    return ec ? 0 : uint64_t(size);
}

template<size_t N>
bool readAt(std::ifstream &in, uint64_t at, std::array<uint8_t, N> &out) {
    in.seekg(std::streamoff(at));
    return bool(in.read(reinterpret_cast<char *>(out.data()), std::streamsize(N)));
}

std::string testBundle(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    std::array<uint8_t, 8> head{};
    if (!readAt(in, 0, head) || readLE32(head.data()) != tagLE('B', 'U', 'N', 'D'))
        return "isn't a bundle";
    return uint64_t(readBE32(&head[4])) + head.size() == sizeOf(file) ? "" : kDamaged;
}

std::string testSections(const stdfs::path &file) {
    const uint64_t size = sizeOf(file);
    return size > 0 && size % kSectionSize == 0 ? "" : kDamaged;
}

// Each section of DATA.DAT ends with its directory, where the next starts.
std::string testData(const stdfs::path &file) {
    const auto list = fs::findFile(file.parent_path(), "DATA.HDR");
    if (!list || !testSections(*list).empty())
        return {}; // its own check says so
    std::ifstream sections(*list, std::ios::binary);
    std::ifstream in(file, std::ios::binary);
    const uint64_t listSize = sizeOf(*list);
    std::array<uint8_t, 4> start{};
    std::array<uint8_t, 8> directory{}; // where it is, and its size
    uint64_t end = 0;
    for (uint64_t at = 0; at < listSize; at += kSectionSize) {
        if (!readAt(sections, at + kSectionStart, start) || readLE32(start.data()) != end ||
            !readAt(in, end, directory))
            return kDamaged;
        end += uint64_t(readLE32(directory.data())) + readLE32(&directory[4]);
    }
    return end == sizeOf(file) ? "" : kDamaged;
}

} // namespace

std::vector<FileCheck> dataChecks(const stdfs::path &dir) {
    std::vector<FileCheck> checks = {
        {"DATA/OUT/DATA.HDR", testSections},
        {"DATA/OUT/DATA.DAT", testData},
        {"BUNDLE.000", testBundle},
        {"BUNDLE.001", testBundle},
        {"BUNDLE.002", testBundle},
        {"BUNDLE.003", {}}, // not a bundle
        {"IFORCE2.DLL", {}},
    };
    for (const char *folder : {kCdData, "DATA"})
        for (FileCheck &check : filesIn(dir, folder, {".000", ".001"}, testBundle))
            checks.push_back(std::move(check));
    return checks;
}

} // namespace reluva::factor5
