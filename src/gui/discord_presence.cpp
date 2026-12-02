// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/discord_presence.h"

namespace reluva::discord {

bool available() {
    // No transport is enabled until the application is registered and
    // the Discord SDK integration has been tested.
    return false;
}

const char *applicationId() {
#ifdef RELUVA_DISCORD_APP_ID
    return RELUVA_DISCORD_APP_ID;
#else
    return "";
#endif
}

void begin(const std::string &, bool) {
}
void end() {
}

} // namespace reluva::discord
