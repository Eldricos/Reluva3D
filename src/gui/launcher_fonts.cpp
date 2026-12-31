// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher_fonts.h"

#include "graphics/standard_fonts.h"

#include <cstdint>
#include <imgui.h>
#include <span>

namespace reluva {

void addLauncherFonts() {
    ImFontAtlas &fonts = *ImGui::GetIO().Fonts;
    fonts.AddFontDefault();
    const std::span<const uint8_t> file = ttf::standardFontFile(ttf::StandardFont::kMsGothic);
    ImFontConfig config;
    config.MergeMode = true;
    config.FontDataOwnedByAtlas = false; // the program's own data, only read
    fonts.AddFontFromMemoryTTF(const_cast<uint8_t *>(file.data()), int(file.size()), 0, &config);
}

} // namespace reluva
