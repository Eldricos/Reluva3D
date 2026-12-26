// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace reluva::keen {

/** A key as the harness in tools/keen-re names it, for lists of keys; kUnknown for none. */
inline uint32_t keyNamed(const std::string &name) {
    struct KeyName {
        std::string_view name;
        uint32_t key;
    };
    constexpr std::array<KeyName, 16> kKeys = {{{"up", key::kUp},
                                                {"down", key::kDown},
                                                {"left", key::kLeft},
                                                {"right", key::kRight},
                                                {"ctrl", key::kLCtrl},
                                                {"alt", key::kLAlt},
                                                {"shift", key::kLShift},
                                                {"tab", key::kTab},
                                                {"space", key::kSpace},
                                                {"enter", key::kReturn},
                                                {"esc", key::kEscape},
                                                {"home", key::kHome},
                                                {"end", key::kEnd},
                                                {"pageup", key::kPageUp},
                                                {"pagedown", key::kPageDown},
                                                {"f10", key::kF1 + 9}}};
    if (const auto it = std::ranges::find(kKeys, name, &KeyName::name); it != kKeys.end())
        return it->key;
    if (name.size() == 2 && name[0] == 'f' && name[1] >= '1' && name[1] <= '9')
        return key::kF1 + uint32_t(name[1] - '1');
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : key::kUnknown;
}

} // namespace reluva::keen
