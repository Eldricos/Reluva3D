// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva {

/**
 * Gives the current ImGui context its fonts: ImGui's own, and the built-in
 * Japanese one for the characters that one lacks. To be called once its
 * style has the text's scale, which ImGui picks its font by.
 */
void addLauncherFonts();

} // namespace reluva
