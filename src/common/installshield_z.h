// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/code_page.h"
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

/**
 * Reads the catalog of a single .Z archive. On error, `out` is empty.
 * @param codePage What its names are written in: that of the Windows it was made on.
 */
Error readInstallShieldZ(const std::filesystem::path &archive, std::vector<InstallShieldZFile> &out,
                         text::CodePage codePage = text::CodePage::kWestern);
/** Decodes one member and verifies its expanded size. On error, `out` is empty. */
Error extractInstallShieldZFile(const std::filesystem::path &archive, const InstallShieldZFile &file,
                                std::vector<uint8_t> &out);

} // namespace reluva
