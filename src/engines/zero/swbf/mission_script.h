// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/mission.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/script/host.h"

#include <string>

namespace reluva::zero::swbf {

/** Gives the scripts the functions a mission is set up by, writing to `setup`, which must outlive the host. */
void addSetupFunctions(ScriptHost &host, MissionSetup &setup);

/** Runs a mission's own script, "nab1c", in place of what `out` had. */
Error readMission(const Catalog &catalog, const std::string &name, MissionSetup &out);

} // namespace reluva::zero::swbf
