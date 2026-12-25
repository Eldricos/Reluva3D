// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/part3/teller.h"

#include <initializer_list>
#include <string_view>

namespace reluva::paganitzu::part3 {

/**
 * Part 3's ending on CGA, which nothing moves in: still pictures with the
 * story told under them, and boxes
 * (docs/engines/paganitzu/systems/ending.md#on-cga). The scene
 * must outlive it.
 */
class CgaEnding : private Teller {
public:
    explicit CgaEnding(Scene &scene) : Teller(scene) {}

    void play();

private:
    void tellAll();
    /** What's told under a picture; false once the player goes back, which ends it all. */
    bool under(std::string_view picture, std::initializer_list<int> messages);
    /** What's told in a box on an empty screen, each text till a key. */
    void inBox(std::initializer_list<int> messages);
    void theEnd();
};

} // namespace reluva::paganitzu::part3
