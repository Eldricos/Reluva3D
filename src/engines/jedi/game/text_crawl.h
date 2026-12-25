// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/delta.h"

#include <cstdint>
#include <vector>

namespace reluva::jedi {

/**
 * The opening's text, lying on a plane that goes away into the distance
 * (docs/engines/jedi/games/darkforces/systems/cut-scenes.md).
 */
class TextCrawl {
public:
    /** Of a picture as wide as the text and as tall as all of it. */
    explicit TextCrawl(const Delta &text);

    /** Draws it over a screen, as far along as the film has moved it: the row it's at, going down to below 0. */
    void draw(std::vector<uint8_t> &screen, int y) const;

private:
    int _width = 0;
    int _height = 0;
    std::vector<uint8_t> _text;
};

} // namespace reluva::jedi
