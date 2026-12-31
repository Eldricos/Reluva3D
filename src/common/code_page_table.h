// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>

// Code page 932's characters, by code: written by the build from
// third_party/unicode (cmake/EmbedCodePage.cmake), for code_page.cpp alone.
namespace reluva::text::embedded {

struct CodePageEntry {
    uint16_t code; // a two-byte character's first byte is the high one
    uint16_t codePoint;
};
extern const CodePageEntry kCodePage932[];
extern const std::size_t kCodePage932Count;

} // namespace reluva::text::embedded
