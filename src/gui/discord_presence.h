// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <cstdint>

namespace reluva::discord {

/** Whether a registered and supported activity transport is available. */
bool available();
/** Build-time application ID, empty in unregistered builds. */
const char *applicationId();
/** Encode a bounded Discord IPC frame with a little-endian header. */
std::string encodeFrame(uint32_t opcode, const std::string &payload);
/** Construct a game activity or clear request; zero start time omits elapsed time. */
std::string activityPayload(uint32_t pid, const std::string &game, int64_t started, bool clear);
/** Start an opted-in game activity on a background worker. */
void begin(const std::string &game, bool elapsedTime);
/** Clear the current game activity. */
void end();

} // namespace reluva::discord
