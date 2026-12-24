// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/progress.h"

#include "engines/nfs/nfs2se/progress.h"
#include "engines/nfs/nfs3/progress.h"

namespace reluva::nfs {

std::unique_ptr<Progress> makeProgress(const x86::Cpu &cpu, const std::string &program) {
    if (nfs2se::isProgram(program))
        return std::make_unique<nfs2se::Progress>(cpu, program);
    return std::make_unique<nfs3::Progress>(cpu);
}

} // namespace reluva::nfs
