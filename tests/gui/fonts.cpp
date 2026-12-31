// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The launcher's fonts (gui/launcher_fonts.h).

#include "gui/launcher_fonts.h"
#include "tests/support/test.h"

#include <filesystem>
#include <imgui.h>

using namespace reluva;

namespace {

void testJapanese() {
    IMGUI_CHECKVERSION();
    ImGuiContext *const before = ImGui::GetCurrentContext();
    ImGuiContext *const context = ImGui::CreateContext();
    ImGui::SetCurrentContext(context);
    addLauncherFonts();
    const ImVector<ImFont *> &fonts = ImGui::GetIO().Fonts->Fonts;
    CHECK(fonts.Size == 1);
    for (const ImWchar character : {ImWchar('A'), ImWchar(0xe9), ImWchar(0x30bd), ImWchar(0x8868), ImWchar(0xff71)})
        CHECK(fonts[0]->IsGlyphInFont(character));
    ImGui::DestroyContext(context);
    ImGui::SetCurrentContext(before);
}

} // namespace

static const test::Suite kSuite("gui.unit.fonts",
                                {
                                    {"japanese", [](const std::filesystem::path &) { testJapanese(); }},
                                });
