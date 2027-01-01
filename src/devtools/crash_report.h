// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::tool {

/**
 * On Windows, has a program that crashes say on stderr what stopped it and
 * where; Windows itself ends a console program without a word. Call it once,
 * first in main. Elsewhere it does nothing, as the system reports a crash.
 */
void reportCrashes();

} // namespace reluva::tool
