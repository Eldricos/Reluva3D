// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/app/content.h"

namespace reluva::strata {

void Content::load(const Project &p) {
    project = p;
    textures.loadFolder(p.folder(kTexturesFolder), warnings);
    textures.loadSettings(p.dir / kTexturesFile, warnings);
    sprites.loadFolder(p.folder(kSpritesFolder), warnings);
    sounds.loadFolder(p.folder(kSoundsFolder), warnings);
    const std::filesystem::path thingsFile = p.dir / kThingsFile;
    std::error_code ec;
    if (std::filesystem::is_regular_file(thingsFile, ec))
        for (std::string &w : things.applyOverrides(thingsFile, sounds.names()))
            warnings.push_back(std::move(w));
}

} // namespace reluva::strata
