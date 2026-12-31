// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::legochess {

/**
 * Keeps a printed certificate as a PNG in `folder`, made if it isn't there,
 * under the first of certificate-1.png, certificate-2.png and so on that's
 * free.
 * @param pixels 0x00rrggbb, a row after another, top first.
 * @param file Set to the picture's path.
 */
Error keepCertificate(const std::filesystem::path &folder, const std::vector<uint32_t> &pixels, int width, int height,
                      std::filesystem::path &file);

} // namespace reluva::legochess
