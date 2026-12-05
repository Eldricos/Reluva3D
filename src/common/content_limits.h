// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva {

/** Metadata byte limits, unrelated to engine resource read budgets. */
inline constexpr uint64_t kManifestIniLimit = 64 * 1024;
inline constexpr uint64_t kProfileIniLimit = 4 * 1024 * 1024;
inline constexpr uint64_t kPortableIniLimit = 4 * 1024 * 1024;
inline constexpr uint64_t kRegistryIniLimit = 32 * 1024 * 1024;
// Save completion receipts have a separate bounded exact-evidence budget.
inline constexpr uint64_t kSaveReceiptIniLimit = 32 * 1024 * 1024;
inline constexpr uint64_t kSaveReceiptEvidenceLimit = 12 * 1024 * 1024;
inline constexpr uint64_t kMainIniLimit = 4 * 1024 * 1024;

} // namespace reluva
