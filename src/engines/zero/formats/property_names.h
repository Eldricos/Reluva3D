// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <vector>

namespace reluva::zero {

/** How a property's name is known (docs/engines/zero/games/swbf/formats/classes.md). */
enum class NameSource {
    kDocumented, ///< In the published documentation of the mod tools.
    kFitted,     ///< Put together from known words; its hash and its values agree.
    kMisspelt,   ///< A documented name misspelt in the game's files.
    kMarkedOut,  ///< A known name behind "\\" or "--", meant to be left out.
};

/** A class property's name, which the game's files hold only the hash of. */
struct PropertyName {
    uint32_t hash = 0;
    const char *name = nullptr;
    NameSource source = NameSource::kDocumented;
};

/** Every name known, by hash. */
const std::vector<PropertyName> &propertyNames();
/** The name with this hash; null if it isn't known. */
const PropertyName *findPropertyName(uint32_t hash);

} // namespace reluva::zero
