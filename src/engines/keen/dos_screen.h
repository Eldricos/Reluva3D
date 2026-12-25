// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The text screens the games leave behind when they end. See
// docs/engines/keen/formats/text-screens.md.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace reluva::keen {

/** A text screen's rows and columns. */
///@{
constexpr int kDosColumns = 80;
constexpr int kDosRows = 25;
///@}
/** The bytes it takes as stored, its header and end with it. */
constexpr size_t kDosScreenBytes = 4008;

/**
 * The characters and colours of a screen as Basic's BSAVE writes them; none if
 * `data` doesn't start with one.
 */
std::span<const uint8_t> readDosScreen(std::span<const uint8_t> data);

/** A row of one as text, a byte to a character in the PC's own set (code page 437). */
std::string dosRow(std::span<const uint8_t> screen, int row);

} // namespace reluva::keen
