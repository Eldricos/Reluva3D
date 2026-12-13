// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** The capability an engine's ContentGame lists when it can apply reviewed patches to its program. */
inline constexpr std::string_view kContentPatchCapability = "guest-code-modify";

/** A patch's file is named after the program it changes: `nfs3.exe.rpatch` changes `nfs3.exe`. */
inline constexpr std::string_view kContentPatchSuffix = ".rpatch";

/** The largest a patch's file may be, and the most bytes one edit may change. */
///@{
inline constexpr size_t kContentPatchFileBytes = 64 * 1024;
inline constexpr size_t kContentPatchEditBytes = 4096;
///@}

/** The program a patch's file changes (its name without kContentPatchSuffix), or empty if it isn't one. */
std::string contentPatchTarget(std::string_view name);

/** Bytes a patch changes in the program's memory, once loaded. */
struct ContentPatchEdit {
    uint32_t address = 0;        ///< in the guest's memory, as a disassembler shows the loaded program
    std::vector<uint8_t> before; ///< what must be there
    std::vector<uint8_t> after;  ///< what goes there, as many bytes
    bool operator==(const ContentPatchEdit &) const = default;
};

/** A mod's patch to the guest program (G4). */
struct ContentCodePatch {
    std::string program; ///< SHA-256 of the program file it was made for
    std::vector<ContentPatchEdit> edits;
    bool operator==(const ContentCodePatch &) const = default;
};

/**
 * Read a patch's file: UTF-8 text, at most kContentPatchFileBytes, lines
 * ending in LF or CR LF; `#` starts a comment, blank lines are left out.
 * The first line is `reluva-patch 1`, then `program <SHA-256>` once, then
 * one edit a line: the address and the bytes before and after, in hex
 * ("0043f43f 15 35"). Each edit changes 1 to kContentPatchEditBytes bytes
 * below 4 GiB, and no two overlap. Out is unchanged on failure.
 */
Error parseContentCodePatch(std::span<const uint8_t> text, ContentCodePatch &out);

/** The guest's memory, as a patch reaches it. */
struct ContentPatchMemory {
    /** `size` bytes from an address into out; false where they aren't all memory. */
    std::function<bool(uint32_t, size_t, std::vector<uint8_t> &)> read;
    /** Writes bytes; the guest's cached and translated code must then see them. */
    std::function<void(uint32_t, std::span<const uint8_t>)> write;
};

/**
 * Apply `patch` to a program whose file has the SHA-256 `programDigest`:
 * only to the one it was made for, and only if every edit's bytes before
 * are there; then all of them are written, else none.
 */
Error applyContentCodePatch(const ContentCodePatch &patch, std::string_view programDigest,
                            const ContentPatchMemory &memory);

} // namespace reluva
