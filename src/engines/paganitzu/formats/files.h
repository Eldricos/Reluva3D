// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace reluva::paganitzu {

/** What one of the game's files holds. */
enum class Content { kProgram, kFont, kMessages, kRooms, kEgaPictures, kCgaPictures, kPictureLibrary };

/**
 * What Part `part`'s (1-3) file with that extension (".007") holds; none
 * for one that isn't among its numbered files.
 */
std::optional<Content> contentOf(int part, std::string_view extension);

/** Reads the file whole to see that it's what it should be; a program's start only. */
Error checkFile(Content content, std::span<const uint8_t> file);

} // namespace reluva::paganitzu
