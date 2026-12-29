// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/own_text.h"

#include "graphics/help_viewer.h"


namespace reluva::age {

std::vector<std::string_view> ownLines() {
    std::vector<std::string_view> out(kOwnText.begin(), kOwnText.end());
    const std::vector<std::string_view> viewer = HelpViewer::ownText();
    out.insert(out.end(), viewer.begin(), viewer.end());
    return out;
}

} // namespace reluva::age
