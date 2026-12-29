// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Jinx at the Sphinx's spoken lines shown over it as subtitles (T49),
// each started as its program starts the line's sound. See
// docs/engines/scoobydoo/games/jinx/systems/translation.md.

#include "common/content_folder_layer.h"
#include "common/subtitles.h"
#include "engines/engine.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva {
class System;
}

namespace reluva::scoobydoo {

class Player;

/**
 * The subtitles of `target`'s run: its profile's translation, or the
 * pack its settings name for the tools ("translation-pack", shown as
 * "subtitles" says), over the sounds files as `layers` have them. Set
 * on `sys` as its screen's overlay, and told by `player` (before it
 * starts) as each sound starts, on the program's clock. Null where none
 * are shown; what is and isn't, and why, is told in `log`.
 */
std::shared_ptr<SubtitleTrack> startSpeech(System &sys, const GameTarget &target,
                                           const std::vector<ContentFolderLayer> &layers, Player &player,
                                           std::vector<std::string> *log);

} // namespace reluva::scoobydoo
