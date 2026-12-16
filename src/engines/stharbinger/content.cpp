// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stharbinger/content.h"

#include "engines/stharbinger/harbinger.h"

namespace reluva::stharbinger {

ContentLayout contentLayoutFor() {
    ContentLayout layout;
    layout.game = "Star Trek: Deep Space Nine - Harbinger";
    // DS9's folders (formats/discs.md).
    layout.folders = {"ANIMS",    "ART",   "DIALOGUE", "EXPLODE", "INTRO",   "MAPS",     "MOVIES",
                      "PALETTES", "PANEL", "PHONEMES", "SOUND",   "SPRITES", "TORPEDOS", "TRANS"};
    // The scripts and name lists (CC.ALL, CC.LST...), read by bare name,
    // and the linker's tables.
    layout.files = {"*.ALL", "*.LST", "*.CAT", "DS9.LCC", "DS9.LVM", "DS9.LDM"};
    return layout;
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    limits.readBytes = 128 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 64 * 1024 * 1024;
    limits.writeFiles = 1024;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    // No program of the game's runs: a script is the only code a mod has.
    limits.writable = [](std::string_view name) { return portableContentScriptName(name) && !name.ends_with(".lua"); };
    return limits;
}

void startSettingsFrom(const std::filesystem::path &own, const std::filesystem::path &shared) {
    // Empty, either would be the working folder.
    if (own.empty() || shared.empty())
        return;
    // copy_file won't overwrite the profile's own, nor the file itself;
    // failing leaves the profile without settings, as a first run.
    std::error_code ec;
    std::filesystem::create_directories(own, ec);
    std::filesystem::copy_file(shared / kSettingsFile, own / kSettingsFile, ec);
}

} // namespace reluva::stharbinger
