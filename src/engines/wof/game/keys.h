// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The keys the game asks for.

#include "common/events.h"

#include <cstdint>

namespace reluva::wof {

/** Its function keys, the only ones it has. */
///@{
constexpr uint32_t kF1 = key::kF1;
constexpr uint32_t kF3 = key::kF1 + 2;
constexpr uint32_t kF5 = key::kF1 + 4;
///@}

/** The letter a key types, as a capital; 0 for any other key. */
constexpr char letterOf(uint32_t key) {
    return key >= 'a' && key <= 'z' ? char(key - 'a' + 'A') : '\0';
}

/** Whether it ends what's typed. */
constexpr bool isReturn(uint32_t key) {
    return key == key::kReturn || key == key::kKpEnter;
}

/** Whether it takes back the last letter typed. */
constexpr bool takesBack(uint32_t key) {
    return key == key::kBackspace || key == key::kLeft || key == key::kDelete;
}

} // namespace reluva::wof
