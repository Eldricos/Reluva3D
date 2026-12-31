// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace reluva::tgb {

/** A name in the scripts, where case makes no difference: the same name is the same pointer. */
using Name = const std::string *;

/** Every name met, each as it was first written, which is how the program says it from then on. */
class Names {
public:
    Name add(std::string_view text);
    /** Null for one never met. */
    Name find(std::string_view text) const;

private:
    std::unordered_map<std::string, std::unique_ptr<std::string>> _names; // by their lower case
};

} // namespace reluva::tgb
