// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/font.h"

#include <cstdint>
#include <functional>
#include <memory>

namespace reluva {

namespace ttf {
class Font;
} // namespace ttf

namespace font {

/**
 * The letters a translation's text needs that the built-in font hasn't got
 * (T28), for setExtraLetters: those built of its own letters and accents
 * (BitmapLetters: `ł`, `ő`, `Ť`), else made of `made`, the pack's
 * font.ttf, to the font's measure (MadeLetters), where not null. A made
 * letter wider than the cell is drawn narrower, its columns merged, so
 * that every glyph keeps the font's advance. What it gives may be asked
 * for from any thread: what's built or made is kept behind a lock.
 */
ExtraLetters translationLetters(std::shared_ptr<ttf::Font> made);

/** Whether the font draws `letter` with `extra` (translationLetters): its own glyph or one of those; for a check. */
bool drawsLetter(uint32_t letter, const ExtraLetters &extra);

} // namespace font

} // namespace reluva
