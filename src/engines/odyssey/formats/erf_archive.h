// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/odyssey/formats/resource_archive.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::odyssey {

/**
 * An ERF archive: the texture packs (`ERF `), the lip-sync MODs (`MOD `),
 * and `HAK `, which the program accepts too. See
 * docs/engines/odyssey/games/kotor/formats/erf.md.
 */
class ERFArchive : public ResourceArchive {
public:
    /** A description in one language, from the header's list. */
    struct LocalizedString {
        uint32_t language = 0;
        std::string text; // its bytes as stored, with no NUL
    };

    /**
     * Reads the header, the descriptions and the two lists. Fails if the
     * file is shorter than its header, its signature isn't `ERF `, `MOD ` or
     * `HAK `, its version isn't `V1.0`, a list or a resource runs past the
     * end, or a resource's id is past the resource list; it then holds
     * nothing.
     */
    Error open(const std::filesystem::path &path);

    /** The signature, "ERF ", "MOD " or "HAK ". */
    const std::string &signature() const { return _signature; }
    /** When it was built: years since 1900, and days since 1 January. */
    ///@{
    uint32_t buildYear() const { return _buildYear; }
    uint32_t buildDay() const { return _buildDay; }
    ///@}
    /**
     * The description's string reference, as stored. In the lip-sync MODs
     * it's whatever the tool that made them left there.
     */
    uint32_t descriptionStrRef() const { return _descriptionStrRef; }
    /** The descriptions, in the header's order; none in the game's files. */
    const std::vector<LocalizedString> &strings() const { return _strings; }

private:
    Error load(const std::filesystem::path &path);

    std::string _signature;
    uint32_t _buildYear = 0;
    uint32_t _buildDay = 0;
    uint32_t _descriptionStrRef = 0;
    std::vector<LocalizedString> _strings;
};

/** The archive's layout, for the tests that build one. */
///@{
constexpr size_t kERFHeaderSize = 160;
constexpr size_t kERFKeySize = 24;
constexpr size_t kERFResourceSize = 8;
///@}

} // namespace reluva::odyssey
