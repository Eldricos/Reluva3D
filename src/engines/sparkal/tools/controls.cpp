// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Sparkal command for the game's controls. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h).

#include "devtools/tool.h"
#include "engines/sparkal/controls.h"

#include <cstdio>
#include <filesystem>
#include <string>

namespace {

using namespace reluva::tool;

// The Controls page's keys as sync reads them from the game's input.cfg,
// after setting those given (action=token+token), as sync would.
int cmdKeys(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool sparkal keys <save folder> <game folder> [action=key:A+key:B]...\n");
        return 2;
    }
    reluva::sparkal::InputConfigBindingAdapter adapter(argv[2], argv[3]);
    const reluva::input::BindingSnapshot before = adapter.readBindings();
    if (before.empty()) {
        std::fprintf(stderr, "can't read the game's keys\n");
        return 1;
    }
    reluva::input::BindingSnapshot changes;
    for (int a = 4; a < argc; ++a) {
        const std::string arg = argv[a];
        const size_t eq = arg.find('=');
        if (eq == std::string::npos) {
            std::fprintf(stderr, "%s: not action=keys\n", arg.c_str());
            return 2;
        }
        auto &tokens = changes["binding.keyboard." + arg.substr(0, eq)];
        for (size_t at = eq + 1; at <= arg.size();) {
            const size_t end = std::min(arg.find('+', at), arg.size());
            if (end > at)
                tokens.push_back(arg.substr(at, end - at));
            at = end + 1;
        }
    }
    if (!changes.empty() && !adapter.applyBindings(before, changes)) {
        std::fprintf(stderr, "refused: the page wouldn't take those keys\n");
        return 1;
    }
    for (const auto &[key, tokens] : adapter.readBindings()) {
        std::printf("%s:", key.c_str());
        for (const std::string &token : tokens)
            std::printf(" %s", token.c_str());
        std::printf("\n");
    }
    return 0;
}

const Commands kCommands("sparkal",
                         {
                             {"keys", "<save folder> <game folder> [action=key:A+key:B]...",
                              "the Controls page's keys in input.cfg, and setting them as sync does", cmdKeys},
                         });

} // namespace
