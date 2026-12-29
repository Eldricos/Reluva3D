// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Jinx at the Sphinx for a translation pack (T49): its spoken lines as
// subtitles Reluva draws over the game, their words not on file, so a
// pack's are those of someone who listened. See
// docs/engines/scoobydoo/games/jinx/systems/translation.md.

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "common/translation_files.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::scoobydoo {

/** The sounds files the lines are said from, as the release spells them: C:'s, then D:'s. */
inline constexpr std::array<std::string_view, 2> kSpeechFiles = {"HD.MMA", "cd/Mummy.MMA"};

/** A sound with lips, which the game says a line with (formats/mma.md, The flags). */
struct SpokenSound {
    uint16_t file = 0;   ///< the file's number, as the program names it (0x18): 10000 HD.MMA, 0 Mummy.MMA
    uint16_t index = 0;  ///< its entry in the file
    std::string sound;   ///< its subtitle's key: the file's path and its name (subtitleSoundName)
    uint32_t length = 0; ///< in milliseconds, by its lips
};

/**
 * The files a translation reads: for each of kSpeechFiles, as the first
 * of `layers` (highest last) that has it or the release finds it, a list
 * of its sounds with lips. The sounds files are a hundred megabytes, so
 * only their tables are read.
 */
Error speechFiles(const std::filesystem::path &release, const std::vector<ContentFolderLayer> &layers,
                  std::unique_ptr<Archive> &out);
/** speechFiles with `over`'s folders, the last highest, as the translation tools give them. */
Error releaseFiles(const std::filesystem::path &release, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);
/** The sounds with lips the files of speechFiles list, in their order. */
Error spokenSounds(const Archive &files, std::vector<SpokenSound> &out);

/** What the Scooby-Doo engine knows of the game's words, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

} // namespace reluva::scoobydoo
