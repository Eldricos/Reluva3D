// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/names.h"

#include "common/text.h"

namespace reluva::tgb {

Name Names::add(std::string_view text) {
    std::unique_ptr<std::string> &name = _names[text::toLower(text)];
    if (!name)
        name = std::make_unique<std::string>(text);
    return name.get();
}

Name Names::find(std::string_view text) const {
    const auto found = _names.find(text::toLower(text));
    return found == _names.end() ? nullptr : found->second.get();
}

} // namespace reluva::tgb
