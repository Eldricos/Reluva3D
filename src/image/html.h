// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the web pages made of old documents share.

#include "image/image.h"

#include <string>

namespace reluva::image {

/** Text as it goes in a page, or in an attribute's double quotes. */
std::string escapeHtml(const std::string &s);

/** A picture's `src`: the picture itself, so a page needs no other file. */
std::string pictureSource(const Image &image);

} // namespace reluva::image
