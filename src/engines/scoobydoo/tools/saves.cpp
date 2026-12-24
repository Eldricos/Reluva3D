// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo command for a player's saved game.

#include "devtools/tool.h"
#include "engines/scoobydoo/formats/saves.h"

#include "common/stream.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::scoobydoo;
using namespace reluva::tool;

template<typename T>
std::string listed(const std::vector<T> &values) {
    std::string out;
    for (const T &v : values)
        out += (out.empty() ? "" : " ") + std::to_string(v);
    return out.empty() ? "none" : out;
}

// The numbers of those set, for a list of 0s and 1s.
std::string setOnes(const std::vector<uint8_t> &values) {
    std::vector<int> set;
    for (size_t i = 0; i < values.size(); ++i)
        if (values[i])
            set.push_back(int(i));
    return listed(set);
}

int cmdSaveDump(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo save-dump <file.sav>\n");
        return 2;
    }
    std::vector<uint8_t> file;
    if (!readFile(argv[2], file)) {
        std::fprintf(stderr, "%s: cannot read it\n", argv[2]);
        return 1;
    }
    SavedGame save;
    if (Error e = readSavedGame(file, save)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    auto variable = [&](int i) { return size_t(i) < save.variables.size() ? save.variables[size_t(i)] : -1; };
    std::printf("name: %s\n", save.name.c_str());
    std::printf("scene: %d %s\n", variable(kScene), sceneName(variable(kScene)));
    std::printf("level: %d %s\n", variable(kLevel), levelName(variable(kLevel)));
    std::printf("culprit: %d %s\n", variable(kCulprit), suspectName(variable(kCulprit)));
    std::string clues;
    for (int i = kFirstClue; i < kFirstClue + 5; ++i)
        clues += std::to_string(variable(i)) + " ";
    std::printf("clues: %sand %d for the treasure\n", clues.c_str(), variable(kFinalClue));
    std::printf("Scooby Snacks: %d, %d needed for the pyramid and %d for the Sphinx\n", variable(kSnacks),
                variable(kPyramidSnacksNeeded), variable(kSnacksNeeded));
    auto flag = [&](int i) { return size_t(i) < save.flags.size() && save.flags[size_t(i)]; };
    int found = 0;
    while (found < 6 && flag(kFirstClueFound + found))
        ++found;
    std::string met;
    for (int i = 0; i < 5; ++i)
        if (flag(kFirstSuspectMet + i))
            met += std::string(met.empty() ? "" : " ") + suspectName(i);
    std::printf("clues found: %d%s; suspects met: %s\n", found, flag(kNewClue) ? ", one not looked at" : "",
                met.empty() ? "none" : met.c_str());
    std::printf("Sphinx's door %s; marked flagstone %d\n", flag(kDoorOpen) ? "open" : "closed",
                variable(kMarkedFlagstone));
    std::printf("volumes of 1024: music %d, sound effects %d, dialog %d\n", variable(kMusicVolume),
                variable(kEffectsVolume), variable(kDialogVolume));
    std::printf("variables: %s\n", listed(save.variables).c_str());
    std::printf("flags set: %s\n", setOnes(save.flags).c_str());
    std::printf("items: %s\n", listed(save.items).c_str());
    std::printf("scenes seen: %s\n", setOnes(save.scenesSeen).c_str());
    std::printf("others: %s\n", listed(save.others).c_str());
    std::printf("hieroglyphs: %s\n", listed(save.hieroglyphs).c_str());
    return 0;
}

const Commands kCommands("scoobydoo",
                         {
                             {"save-dump", "<file.sav>",
                              "a player's saved game: where, the mystery, the volumes, and its lists", cmdSaveDump},
                         });

} // namespace
