// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/standard_fonts.h"

#include "graphics/truetype.h"

#include <cstddef>

namespace reluva::ttf {

// Written by the build from third_party/liberation (cmake/EmbedFiles.cmake).
namespace embedded {
extern const unsigned char kSansRegular[];
extern const std::size_t kSansRegularSize;
extern const unsigned char kSansBold[];
extern const std::size_t kSansBoldSize;
extern const unsigned char kSerifRegular[];
extern const std::size_t kSerifRegularSize;
} // namespace embedded

Error loadStandardFont(StandardFont which, Font &out) {
    switch (which) {
    case StandardFont::kArial:
        return out.load({embedded::kSansRegular, embedded::kSansRegular + embedded::kSansRegularSize});
    case StandardFont::kArialBold:
        return out.load({embedded::kSansBold, embedded::kSansBold + embedded::kSansBoldSize});
    case StandardFont::kTimesNewRoman:
        break;
    }
    return out.load({embedded::kSerifRegular, embedded::kSerifRegular + embedded::kSerifRegularSize});
}

} // namespace reluva::ttf
