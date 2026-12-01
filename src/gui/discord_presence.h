// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>

namespace reluva::discord {

/** Whether a registered and supported activity transport is available. */
bool available();
/** Build-time application ID, empty in unregistered builds. */
const char *applicationId();
/** Start an opted-in game activity; no-op until transport is available. */
void begin(const std::string &game, bool elapsedTime);
/** Clear the current game activity. */
void end();

} // namespace reluva::discord
