// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>

namespace reluva::carmen {

/** What the commands that take keys call them, for their usage. */
constexpr const char *kKeyNames = "left right up down pgup pgdn home end space tab return esc back del, or a letter";

/** A key by the name a command is given it by; key::kUnknown if there's none. */
uint32_t keyNamed(const std::string &name);

} // namespace reluva::carmen
