// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/standard_fonts.h"

#include "graphics/truetype.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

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

std::span<const uint8_t> standardFontFile(StandardFont which) {
    const auto file = [](const std::uint64_t *words, std::size_t size) {
        return std::span(reinterpret_cast<const uint8_t *>(words), size);
    };
    switch (which) {
    case StandardFont::kArial:
        return file(embedded::kSansRegular, embedded::kSansRegularSize);
    case StandardFont::kArialBold:
        return file(embedded::kSansBold, embedded::kSansBoldSize);
    case StandardFont::kMsGothic:
        return file(embedded::kGothicRegular, embedded::kGothicRegularSize);
    case StandardFont::kTimesNewRoman:
        break;
    }
    return file(embedded::kSerifRegular, embedded::kSerifRegularSize);
}

Error loadStandardFont(StandardFont which, Font &out) {
    const std::span<const uint8_t> file = standardFontFile(which);
    return out.load({file.begin(), file.end()});
}

} // namespace reluva::ttf
