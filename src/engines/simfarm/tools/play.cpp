// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Plays the game from a script: what the engine test with the game's files
// runs (tests/engines/simfarm/gamedata.cmake).

#include "devtools/play_script.h"
#include "devtools/tool.h"

namespace {

using namespace reluva::tool;

int cmdPlay(int argc, char **argv) {
    return playScript("simfarm", argc, argv);
}

const Commands kCommands("simfarm", {{"play", kPlayArguments, kPlayDescription, cmdPlay}});

} // namespace
