// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/standard_fonts.h"

#include "graphics/truetype.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace reluva::ttf {

static_assert(std::endian::native == std::endian::little); // the words' order in the arrays

// Written by the build from third_party/liberation and the downloaded BIZ
// UDGothic (cmake/EmbedFiles.cmake).
namespace embedded {
extern const std::uint64_t kSansRegular[];
extern const std::size_t kSansRegularSize;
extern const std::uint64_t kSansBold[];
extern const std::size_t kSansBoldSize;
extern const std::uint64_t kSerifRegular[];
extern const std::size_t kSerifRegularSize;
extern const std::uint64_t kGothicRegular[];
extern const std::size_t kGothicRegularSize;
} // namespace embedded

Error loadStandardFont(StandardFont which, Font &out) {
    const auto load = [&out](const std::uint64_t *words, std::size_t size) {
        std::vector<uint8_t> bytes(size);
        std::memcpy(bytes.data(), words, size);
        return out.load(std::move(bytes));
    };
    switch (which) {
    case StandardFont::kArial:
        return load(embedded::kSansRegular, embedded::kSansRegularSize);
    case StandardFont::kArialBold:
        return load(embedded::kSansBold, embedded::kSansBoldSize);
    case StandardFont::kMsGothic:
        return load(embedded::kGothicRegular, embedded::kGothicRegularSize);
    case StandardFont::kTimesNewRoman:
        break;
    }
    return load(embedded::kSerifRegular, embedded::kSerifRegularSize);
}

} // namespace reluva::ttf
