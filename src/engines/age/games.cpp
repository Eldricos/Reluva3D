// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/games.h"

namespace reluva::age {

const std::vector<GameInfo> &games() {
    static const std::vector<GameInfo> kList = {
        {"mm2", "Midtown Madness 2"},
    };
    return kList;
}

const GameInfo *findGame(std::string_view gameId) {
    for (const GameInfo &g : games())
        if (gameId == g.gameId)
            return &g;
    return nullptr;
}

// Built with `reluva --hash`: each entry needs the size and the MD5 of the
// first kDetectionHashBytes bytes.
//
// Detection keys on mm2core.ar, which holds the game's models, tuning and
// cities; the executable is only required to exist. The CD's GAME folder
// holds the same files with upper-case names, which detection ignores.
//
// TODO: add the other releases (other languages, the demo) from owned
// copies. Until then they're found by fallbackTable().
const std::vector<GameVariant> &detectionTable() {
    static const std::vector<GameVariant> kTable = {
        // English Windows release, Midtown2.exe 1.00.3200.
        {"mm2",
         "Midtown Madness 2",
         "en",
         "windows",
         {{"mm2core.ar", "8ba3c06f784f6f7abff1d4b902ef3440", 21430272}, {"Midtown2.exe", "", -1}}},
    };
    return kTable;
}

const std::vector<GameVariant> &fallbackTable() {
    static const std::vector<GameVariant> kTable = {
        {"mm2",
         "Midtown Madness 2 (unknown release)",
         "",
         "windows",
         {{"mm2core.ar", "", -1}, {"Midtown2.exe", "", -1}}},
    };
    return kTable;
}

std::vector<FileSignature> officialFiles(std::string_view gameId) {
    if (gameId != "mm2")
        return {};
    // The English Windows release's, built with `reluva --hash`.
    return {{"mm2core.ar", "8ba3c06f784f6f7abff1d4b902ef3440", 21430272},
            {"mm2tex.ar", "27dd94a1e010c39bd7ad77ad82f4cb2b", 113573888},
            {"mm2aud.ar", "887a50a3eaab9a2a0abc95ba52e19303", 119619584},
            {"mm2audex.ar", "7a9747583573b41882867ae1cd13edaf", 144146432},
            {"Midtown2.exe", "fbcb14ab668d8fbe4dac1dec8ae2d4ae", 348576}};
}

// From a retail install (English): every file the game reads from its
// folder. mm2audex.ar isn't among them: the setup's minimum install
// leaves it on the CD (docs/engines/age/games/mm2/README.md).
const std::vector<GameVariant> &requiredFiles() {
    static const std::vector<GameVariant> kTable = {
        {"mm2",
         "Midtown Madness 2",
         "en",
         "windows",
         {{"mm2core.ar", "8ba3c06f784f6f7abff1d4b902ef3440", 21430272},
          {"mm2tex.ar", "27dd94a1e010c39bd7ad77ad82f4cb2b", 113573888},
          {"mm2aud.ar", "887a50a3eaab9a2a0abc95ba52e19303", 119619584},
          {"mmlang.dll", "bc4d46c0c7d1f444d14851798f7fff63", 53248},
          {"Midtown2.exe", "", -1}}},
    };
    return kTable;
}

const std::vector<GameVariant> &requiredFilesFallback() {
    static const std::vector<GameVariant> kTable = {
        {"mm2",
         "Midtown Madness 2 (unknown release)",
         "",
         "windows",
         {{"mm2core.ar", "", -1},
          {"mm2tex.ar", "", -1},
          {"mm2aud.ar", "", -1},
          {"mmlang.dll", "", -1},
          {"Midtown2.exe", "", -1}}},
    };
    return kTable;
}

const std::vector<GameVariant> &cdOnlyFiles() {
    static const std::vector<GameVariant> kTable = {
        {"mm2", "Midtown Madness 2", "en", "windows", {{"mm2audex.ar", "7a9747583573b41882867ae1cd13edaf", 144146432}}},
    };
    return kTable;
}

} // namespace reluva::age
