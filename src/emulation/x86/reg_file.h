// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Registry Editor's registration entries (.reg) files, in both of their
// forms (docs/common/x86/reg-file.md): REGEDIT4's, in the ANSI code page,
// and "Windows Registry Editor Version 5.00"'s, in UTF-16.

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::x86 {

/** The registry's value types a .reg file names (REG_SZ...). */
///@{
inline constexpr uint32_t kRegSz = 1;
inline constexpr uint32_t kRegExpandSz = 2;
inline constexpr uint32_t kRegBinary = 3;
inline constexpr uint32_t kRegDword = 4;
inline constexpr uint32_t kRegMultiSz = 7;
///@}

/** A value in a .reg file, or the deletion of one. */
struct RegFileValue {
    std::string name; // empty for the key's default value (`@`)
    uint32_t type = kRegSz;
    // As the registry holds it; text (REG_SZ, REG_EXPAND_SZ, REG_MULTI_SZ)
    // in Windows-1252 with its NULs, whichever form the file is.
    std::vector<uint8_t> data;
    bool remove = false; // `"name"=-`
};

/** A key in a .reg file: its values, or the deletion of it and all under it. */
struct RegFileKey {
    std::string path; // from its root, as written: "HKEY_CURRENT_USER\\Software\\Game"
    bool remove = false;
    std::vector<RegFileValue> values;
};

/** A .reg file's keys, in its order. */
struct RegFile {
    /** The file's two forms: REGEDIT4's ANSI, and version 5's UTF-16 with its byte order mark. */
    enum class Form { kRegedit4, kVersion5 };
    Form form = Form::kRegedit4;
    std::vector<RegFileKey> keys;

    /**
     * Reads a file in either form.
     * @return An error naming the first line that doesn't read, which leaves `out` as far as it got.
     */
    static Error read(std::span<const uint8_t> bytes, RegFile &out);
    /** The file, in its `form`, with Windows' line ends. */
    std::vector<uint8_t> write() const;
};

} // namespace reluva::x86
