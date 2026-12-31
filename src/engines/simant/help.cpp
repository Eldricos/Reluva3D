// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simant/help.h"

namespace reluva::simant {

std::string titleWithoutNumber(const std::string &title) {
    return title.ends_with(')') ? title.substr(0, title.rfind(" (id=")) : title;
}

} // namespace reluva::simant
