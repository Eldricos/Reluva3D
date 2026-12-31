// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/iso9660.h"
#include "common/types.h"

#include <filesystem>

namespace reluva {

/** A file in an early InstallShield .Z archive. See docs/common/installshield-z.md. */
struct InstallShieldZFile {
    std::string path; ///< relative path in UTF-8, with '/' between folders
    uint32_t offset = 0;
    uint32_t packedSize = 0;
    uint32_t size = 0;
};

/** Reads the catalog of a single .Z archive. On error, `out` is empty. */
Error readInstallShieldZ(const std::filesystem::path &archive, std::vector<InstallShieldZFile> &out);
/** The same, of an archive that is a file on a disc's image. */
Error readInstallShieldZ(const IsoTrack &disc, const IsoFile &archive, std::vector<InstallShieldZFile> &out);
/** Decodes one member and verifies its expanded size. On error, `out` is empty. */
Error extractInstallShieldZFile(const std::filesystem::path &archive, const InstallShieldZFile &file,
                                std::vector<uint8_t> &out);
/** The same, out of an archive on a disc's image whose first sector is `sector`. */
Error extractInstallShieldZFile(const IsoTrack &disc, uint32_t sector, const InstallShieldZFile &file,
                                std::vector<uint8_t> &out);

} // namespace reluva
