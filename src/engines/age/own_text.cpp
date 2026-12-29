// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/own_text.h"

namespace reluva::age {

std::string ownTextFile() {
    std::string out;
    for (const std::string_view line : kOwnText)
        out += std::string(line) + "\r\n";
    return out;
}

} // namespace reluva::age
