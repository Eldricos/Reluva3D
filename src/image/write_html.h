// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/winwrite.h"

#include <string>

namespace reluva::image {

/**
 * A Windows Write document as a web page on its own, pictures and all, for
 * the player's browser to show and print (docs/common/winwrite.md).
 * @param title UTF-8.
 */
std::string writeDocumentHtml(const winwrite::Document &document, const std::string &title);

} // namespace reluva::image
