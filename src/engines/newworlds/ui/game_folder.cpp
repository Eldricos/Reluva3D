// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/game_folder.h"

#include "common/save_replace.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/ui/mission.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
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

const std::filesystem::path &GameIni::current() const {
    std::error_code ec;
    return !saved.empty() && std::filesystem::is_regular_file(saved, ec) ? saved : install;
}

std::string GameIni::read() const {
    std::ifstream in(current(), std::ios::binary);
    return in ? std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()) : std::string();
}

bool GameIni::write(const std::string &text) const {
    return !saved.empty() &&
           replaceSaveFile(saved, std::span(reinterpret_cast<const uint8_t *>(text.data()), text.size()));
}

GameIni findGameIni(const std::filesystem::path &dir, const std::filesystem::path &savePath) {
    GameIni ini;
    ini.install = dir / "game.ini";
    if (const auto found = fs::findFile(dir, "game.ini"))
        ini.install = *found;
    if (!savePath.empty())
        ini.saved = savePath / "game.ini";
    return ini;
}

void useGameIni(const GameIni &ini, Mission &missions) {
    missions.setProgressFile(ini);
    const std::string text = ini.read();
    if (!text.empty()) {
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
