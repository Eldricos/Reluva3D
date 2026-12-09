// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::idtech3::jk2 {

/**
 * The generic command a multiplayer console command stands for: what the
 * player's next command carries (its byte 0x17) to the server game, as
 * use_sentry's 19. 0 for a command that isn't one.
 */
uint8_t genericCommand(std::string_view name);

/** The commands jk2mp.exe 1.02a's engine adds itself, as its console completes them. */
const std::vector<std::string_view> &engineCommands();

/** A console line as multiplayer's console completes it before it runs. */
struct Completion {
    std::string line;                 ///< with \ before it when a name matched
    std::vector<std::string> matches; ///< listed when more than one matched
};

/**
 * Completes a line's first word as jk2mp.exe's console does on Enter:
 * one name it starts (ignoring case) takes its place; more give their
 * shared start; none leave the line as it is.
 * @param names every command and setting the console knows
 */
Completion completeCommand(const std::string &line, const std::vector<std::string> &names);

} // namespace reluva::idtech3::jk2
