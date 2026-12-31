// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::image {

/**
 * A Windows Help file or Viewer book as one web page that stands by itself,
 * for the player's browser: its contents, then the topics they list, then
 * those they don't (docs/common/winhelp.md).
 */
Error writeHelpHtml(const std::vector<uint8_t> &file, const std::string &title, std::string &out);

} // namespace reluva::image
