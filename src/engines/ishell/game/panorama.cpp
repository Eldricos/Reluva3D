// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/game/panorama.h"

namespace reluva::ishell {

Error Panorama::open(const std::filesystem::path &file, const Object &) {
    return Error::fail(file.string() + " isn't read yet");
}

} // namespace reluva::ishell
