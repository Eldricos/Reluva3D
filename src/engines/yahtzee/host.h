// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_folder_layer.h"
#include "common/content_session.h"
#include "common/help_translation.h"
#include "common/text.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {
class System;
}

namespace reluva::audio {
class Mixer;
}

namespace reluva::yahtzee {

/** Folders, edition, and diagnostics for running the retail executable. */
struct HostOptions {
    std::filesystem::path game;
    std::filesystem::path disc;
    std::filesystem::path saves;
    /** A mod profile's folders over `game` (drive C) and `disc` (drive D), lowest first (driveLayers). */
    std::vector<ContentFolderLayer> gameLayers;
    std::vector<ContentFolderLayer> discLayers;
    /** The patches to the programs the player agreed to (P6.7), applied as each loads. */
    std::vector<ContentApprovedPatch> patches;
    uint64_t instructionLimit = 0;
    int displayBits = 8;
    std::function<void(const std::string &)> log;
    std::function<void(const Surface &)> present;
    bool traceCalls = false;
    std::function<void(std::string_view)> renderWareTrace;
    /** Each file the program opens: its Windows path, and the file read (empty if it wasn't found). */
    std::function<void(const std::string &, const std::filesystem::path &)> fileOpened;
    System *system = nullptr;
    audio::Mixer *mixer = nullptr;
    std::string executable = "YAHTZEE.EXE";
    std::string_view language = "en";
    const char *help = "YAHTZEE.HLP";
    const char *contents = "YAHTZEE.CNT";
    /**
     * Programs loaded in place of the release's, by their names from
     * `game` in lower case ("yahtzee.exe", "dlls/win95/mfc40.dll"): a
     * translation's, its resources written again (T30). Patches are still
     * agreed to against the release's bytes.
     */
    std::map<std::string, std::vector<uint8_t>, std::less<>> programs;
    /** The code page the program's text is in and drawn as (Win32Process::codePage). */
    text::CodePage codePage = text::CodePage::kWindows1252;
    /** A translation's words for Reluva's own lines and for the help, in UTF-8 (TranslatedPrograms). */
    std::map<std::string, std::string, std::less<>> ownText;
    HelpWords helpWords;
};

/** Selects the executable and Help files for a supported retail language code. */
bool selectRetailEdition(HostOptions &options, std::string_view language);

/**
 * The game's drives: C: `options.game` with its layers, its writes kept
 * in `options.saves`; D: `options.disc` with its layers, never written.
 * A program or DLL is read from the drives' own files alone, never a
 * layer's or a copy the game wrote, so no code runs but the release's;
 * one LoadLibrary maps (RenderWare's driver) gets `options.patches` first.
 */
void addRetailDrives(x86::Win32Process &process, const HostOptions &options);

/**
 * A file as the game finds it on its drives, by its name from a drive's
 * top: on the first of `drives` (letters) that has it; or empty.
 */
std::filesystem::path retailFile(const x86::Win32Process &process, const std::string &relative,
                                 std::string_view drives = "CD");

/**
 * Loads a program or DLL of the game (`relative` to `options.game`) from
 * the release, and applies the patches to it the player agreed to.
 * @return The first that can't be applied, or why it couldn't be loaded.
 */
Error loadRetailImage(x86::Cpu &cpu, x86::Win32Process &process, const HostOptions &options, const char *relative,
                      const x86::Win32Process::Module *&module);

/** Runs the retail executable using the original DLLs from the player's copy. */
Error runRetail(const HostOptions &options);

} // namespace reluva::yahtzee
