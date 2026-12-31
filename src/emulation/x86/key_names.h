// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>

namespace reluva::x86 {

/**
 * A key's name on the US layout, as `GetKeyNameText` gives it ("V", "Esc");
 * empty if no key has the code.
 * @param scan Set 1's scan code, 0x100 added for an extended key.
 */
std::string keyName(uint32_t scan);

} // namespace reluva::x86
