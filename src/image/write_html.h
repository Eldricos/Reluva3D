// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "common/winwrite.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::image {

/**
 * A Windows Write document as a web page on its own, pictures and all, for
 * the player's browser to show and print (docs/common/winwrite.md).
 * @param title UTF-8.
 */
std::string writeDocumentHtml(const winwrite::Document &document, const std::string &title);

/**
 * A Windows Help file as one web page: its contents, then each topic with
 * its pictures, their links leading from one to another
 * (docs/common/winhelp.md).
 * @param file The .hlp file's bytes.
 * @param contents The text of the .cnt file beside it; empty for none.
 * @param title UTF-8.
 */
Error writeHelpHtml(const std::vector<uint8_t> &file, std::string_view contents, const std::string &title,
                    std::string &out);

} // namespace reluva::image
