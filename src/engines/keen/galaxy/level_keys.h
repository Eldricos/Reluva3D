// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::keen::galaxy {

struct World;

/** Does what the keys ask for that don't move Keen: menus, the status, a pause and cheats. */
void hearKeys(World &world);

} // namespace reluva::keen::galaxy
