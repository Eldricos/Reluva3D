// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <string>

namespace reluva::x86 {

/** Reading and writing what COM methods' arguments point at: each writes only where there's memory for it. */
///@{
void put32(Cpu &c, uint32_t at, uint32_t value);
void put64(Cpu &c, uint32_t at, int64_t value);
void putDouble(Cpu &c, uint32_t at, double value);
int64_t get64(Cpu &c, uint32_t at);
double getDouble(Cpu &c, uint32_t at);
/** 16-bit text, characters past 0x7f as '?'. */
std::string readWide(Cpu &c, uint32_t at, uint32_t longest);
/** Writes at most `room` characters with the final zero; whether it all went in. */
bool writeWide(Cpu &c, uint32_t at, const std::string &text, uint32_t room);
///@}

/** The number and the double that two of a method's argument words, from `index` on, make. */
///@{
int64_t arg64(Cpu &c, int index);
double argDouble(Cpu &c, int index);
///@}

} // namespace reluva::x86
