// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/game_folder.h"

#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/pages/viewers.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

namespace reluva::newworlds {

Error openArchives(const std::filesystem::path &dir, Archives &out) {
    std::vector<std::filesystem::path> paths;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (fs::toLower(fs::toUtf8(it->path().extension())) == ".cat")
            paths.push_back(it->path());
    if (paths.empty())
        return Error::fail("No .cat archives in " + fs::toUtf8(dir));
    std::sort(paths.begin(), paths.end());

    for (const auto &p : paths) {
        auto cat = std::make_unique<CatArchive>();
        if (Error err = cat->open(p)) {
            std::fprintf(stderr, "New Worlds: %s, skipped\n", err.message.c_str());
            continue;
        }
        out.push_back(std::move(cat));
    }
    if (out.empty())
        return Error::fail("No readable .cat archives in " + fs::toUtf8(dir));
    return Error::success();
}

std::vector<Level> readLevels(const std::filesystem::path &dir) {
    std::vector<Level> levels;
    const auto path = fs::findFile(dir, "level.dat");
    if (!path)
        return levels;
    std::ifstream in(*path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<std::string> skipped;
    if (parseLevelList(text, levels, &skipped))
        levels.clear();
    for (const std::string &why : skipped)
        std::fprintf(stderr, "New Worlds: %s, skipped\n", why.c_str());
    return levels;
}

void useGameIni(const std::filesystem::path &dir, MissionViewer &missions) {
    std::error_code ec;
    std::filesystem::path ini = dir / "game.ini";
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (fs::toLower(fs::toUtf8(it->path().filename())) == "game.ini")
            ini = it->path();
    missions.setProgressFile(ini);
    if (std::ifstream in(ini, std::ios::binary); in) {
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const GameResolution r = parseResolution(text);
        missions.setPlayResolution(r.width, r.height);
    }
}

bool clampPointer(Event &ev, const Surface &screen) {
    const bool outside = ev.mouseX < 0 || ev.mouseY < 0 || ev.mouseX >= screen.w || ev.mouseY >= screen.h;
    ev.mouseX = std::clamp(ev.mouseX, 0, std::max(screen.w - 1, 0));
    ev.mouseY = std::clamp(ev.mouseY, 0, std::max(screen.h - 1, 0));
    return outside;
}

} // namespace reluva::newworlds
