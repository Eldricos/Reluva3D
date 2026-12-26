// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/cheats.h"

#include <cstdint>
#include <optional>
#include <string>

namespace reluva::jedi {

/** Hears the cheats among the keys pressed in a mission: "la", and then a word (0x120b2). */
class CheatCodes {
public:
    /** Whether the keys are for it only: after "la", for as long as a word can come of them. */
    bool isListening() const { return _heard == Heard::kBoth; }
    /** A key was pressed. @return The cheat whose word it ends. */
    std::optional<Cheat> hear(uint32_t key);

private:
    enum class Heard { kNothing, kFirst, kBoth };

    Heard _heard = Heard::kNothing;
    std::string _word; // so far
};

} // namespace reluva::jedi
