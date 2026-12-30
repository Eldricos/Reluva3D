// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::surfacethunder {

/**
 * A mission script: a `.gle` the game runs (docs/engines/surfacethunder/
 * formats/gle.md), or a `.slg`, the same graph as its script editor saved
 * it, with each node's place (formats/slg.md).
 */
struct Script {
    /** A node: a command, leading on to another node by what it answers. */
    struct Node {
        std::string command; ///< `START`, `GATE OPEN`, `END`
        int32_t argument = 0;
        int32_t second = 0;                  ///< the second parameter, 0 for most commands
        std::array<int32_t, 2> next{-1, -1}; ///< the node to go to on 1 and on 2, -1 for none
        /** In a `.slg` only. */
        ///@{
        std::optional<std::array<uint32_t, 2>> place; ///< where the editor drew it, x then y down
        int32_t back = -1;                            ///< an `END`'s: the node leading to it
        ///@}
    };
    std::vector<Node> nodes;
    std::vector<int32_t> labels; ///< `LABEL n`'s node, by n; a `.gle`'s only
    std::string note;            ///< a `.slg`'s: the text in its tail, `SetOnce` in both
};

/** Reads a `.gle` file. */
Error parseScript(const std::vector<uint8_t> &bytes, Script &out);

/** Reads a `.slg` file. */
Error parseScriptLayout(const std::vector<uint8_t> &bytes, Script &out);

} // namespace reluva::surfacethunder
