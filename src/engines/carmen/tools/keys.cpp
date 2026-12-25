// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/tools/keys.h"

#include "common/events.h"

#include <utility>

namespace reluva::carmen {

uint32_t keyNamed(const std::string &name) {
    const std::pair<const char *, uint32_t> names[] = {
        {"left", key::kLeft},      {"right", key::kRight},   {"up", key::kUp},      {"down", key::kDown},
        {"pgup", key::kPageUp},    {"pgdn", key::kPageDown}, {"home", key::kHome},  {"end", key::kEnd},
        {"space", key::kSpace},    {"tab", key::kTab},       {"esc", key::kEscape}, {"return", key::kReturn},
        {"back", key::kBackspace}, {"del", key::kDelete}};
    for (const auto &[known, key] : names)
        if (name == known)
            return key;
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : key::kUnknown;
}

} // namespace reluva::carmen
