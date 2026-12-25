// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva {

/**
 * VS_FIXEDFILEINFO: a file's version numbers and what kind of file it is,
 * the root value of its version resource, 13 DWORDs in this order
 * (docs/common/x86/windows.md#files-versions-versiondll).
 */
struct FixedFileInfo {
    static constexpr uint32_t kSignature = 0xfeef04bd;
    static constexpr uint32_t kSize = 52;
    uint32_t signature = kSignature;
    uint32_t structureVersion = 0x00010000; // the high word the major number
    uint32_t fileVersionMs = 0;             // the 64-bit file version's most significant half
    uint32_t fileVersionLs = 0;
    uint32_t productVersionMs = 0;
    uint32_t productVersionLs = 0;
    uint32_t fileFlagsMask = 0x3f; // VS_FF_DEBUG (1) to VS_FF_SPECIALBUILD (0x20)
    uint32_t fileFlags = 0;
    uint32_t fileOs = 0x40004; // VOS_NT_WINDOWS32; 0x10004 VOS_DOS_WINDOWS32
    uint32_t fileType = 1;     // VFT_APP; 2 VFT_DLL
    uint32_t fileSubtype = 0;
    uint32_t fileDateMs = 0;
    uint32_t fileDateLs = 0;
    bool operator==(const FixedFileInfo &) const = default;
};

/** Where a value a VerQueryValue sub-block names is, by its offsets in the version resource. */
struct VersionValue {
    uint32_t node = 0;   // the structure holding it (VS_VERSIONINFO, String, Var...)
    uint32_t offset = 0; // the value
    uint32_t bytes = 0;  // the value's size, cut to its structure
    bool text = false;   // wType 1: UTF-16, its wValueLength counted in words
};

/**
 * Finds the structure a VerQueryValue sub-block names: `\` the root,
 * `\VarFileInfo\Translation`, `\StringFileInfo\040904b0\FileVersion`. Names
 * are matched ignoring ASCII case, and empty ones between backslashes are
 * skipped; `subBlock` is in code page 1252. Each length is checked against
 * the block and the structure holding it: a structure running past its
 * parent is cut to it, and one shorter than its 6-byte header ends its
 * parent's list.
 * @return Nothing if a name isn't there, or a structure's header or key
 * isn't all in the block; a value running past the block is cut to it
 * (VersionValue::bytes).
 */
std::optional<VersionValue> findVersionValue(std::span<const uint8_t> block, std::string_view subBlock);

/** The root's VS_FIXEDFILEINFO; nothing if its value is under 52 bytes or hasn't the signature. */
std::optional<FixedFileInfo> readFixedFileInfo(std::span<const uint8_t> block);

/**
 * A version resource (VS_VERSIONINFO) laid out as Microsoft's pages for it
 * and its children give it: `fixed`; one StringFileInfo with one
 * StringTable, keyed by `language` and `codePage` in lower-case hex,
 * holding `strings` (names and values in UTF-8, each value with its NUL);
 * and a VarFileInfo whose Translation is that pair.
 * @return Empty if it doesn't fit in the 64 KB a WORD length allows.
 */
std::vector<uint8_t> makeVersionResource(const FixedFileInfo &fixed, uint16_t language, uint16_t codePage,
                                         const std::vector<std::pair<std::string, std::string>> &strings);

} // namespace reluva
