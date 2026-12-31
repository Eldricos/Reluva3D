// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::simfarm {

/** A file of the archive, MEGADATA.EEA (docs/engines/simfarm/formats/megadata.md). */
struct ArchiveFile {
    std::string name;
    std::vector<uint8_t> data;
};

/** Every file of the archive, by its index's bytes and its own. */
Error readArchive(std::span<const uint8_t> index, std::span<const uint8_t> archive, std::vector<ArchiveFile> &out);

/** The file with a name in the archive's case; null if there's none. */
const ArchiveFile *findIn(const std::vector<ArchiveFile> &files, std::string_view name);

/**
 * The game's text as lines to read: `@` fills a line out, and `~` starts a
 * new one. Of empty lines together one is kept, and none at the end.
 */
std::vector<std::string> readableLines(std::string_view text);

} // namespace reluva::simfarm
