// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/front_end.h"

#include "common/log.h"
#include "engines/jedi/menus/agent_menu.h"
#include "engines/jedi/menus/briefing_menu.h"
#include "engines/jedi/menus/mission_menu.h"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace reluva::jedi {

namespace {

constexpr const char *kMissionList = "JEDI.LVL";
constexpr const char *kBriefingList = "BRIEFING.LST";
// The scenes before a mission have its number and two noughts.
constexpr int kScenesToMission = 100;

constexpr const char *kNoMissions = "Missions can't be played in Reluva yet.";

} // namespace

FrontEnd::FrontEnd(System &system, const GameFiles &files, CutScenes &scenes, PlayerFiles &player)
    : _system(system), _files(files), _scenes(scenes), _player(player), _screen(system, files) {
}

Error FrontEnd::open() {
    const auto read = [this](const char *name, auto parse, auto &out) {
        std::vector<uint8_t> data;
        Error err = _files.read(name, data);
        if (!err)
            err = parse(data, out);
        return err ? Error::fail(std::string(name) + ": " + err.message) : err;
    };
    if (Error err = read(kMissionList, parseLevelList, _missions))
        return err;
    if (_missions.empty())
        return Error::fail(std::string(kMissionList) + ": no missions");
    _missions.resize(std::min(_missions.size(), size_t(Agent::kMissions)));
    if (Error err = read(kBriefingList, parseBriefings, _briefings))
        return err;
    return _screen.open();
}

// 0x105c5
void FrontEnd::run() {
    if (!playScene(CutScenes::kOpening))
        return;
    AgentMenu agents(_screen, _player.agents, _missions);
    for (size_t chosen = 0;;) {
        _screen.useColors();
        _screen.showPointer(true);
        const std::optional<size_t> agent = agents.choose(chosen);
        keep(_player.writeAgents());
        if (!agent)
            return;
        chosen = *agent;
        if (playMission(_player.agents[chosen]) == Outcome::kLeft)
            return;
    }
}

// 0xe499b lists what a mission is made of.
FrontEnd::Outcome FrontEnd::playMission(Agent &agent) {
    if (!playScene(agent.mission() * kScenesToMission))
        return Outcome::kLeft;
    const bool accepted = brief(agent);
    keep(_player.writeAgents());
    if (_screen.left())
        return Outcome::kLeft;
    return accepted ? inMission() : Outcome::kBackToAgents;
}

// 0x1a32c. Whether the player goes on it: also without a briefing to show.
bool FrontEnd::brief(Agent &agent) {
    const LevelEntry &mission = _missions[size_t(agent.mission()) - 1];
    // One that isn't listed has the first's.
    auto briefing = std::ranges::find(_briefings, mission.file, &Briefing::level);
    if (briefing == _briefings.end())
        briefing = _briefings.begin();
    BriefingPictures pictures;
    const Error err =
        briefing == _briefings.end() ? Error::fail("none is listed") : pictures.open(_files, *briefing, mission.file);
    if (err) {
        log::warning("Briefing of %s: %s", mission.file.c_str(), err.message.c_str());
        return true;
    }

    _screen.useColors(pictures.colors);
    _screen.showPointer(true);
    BriefingMenu menu(_screen, pictures, agent.difficulty());
    const bool accepted = menu.accept();
    agent.setDifficulty(menu.difficulty());
    return accepted;
}

// In place of the mission, what can be done in one that works already.
FrontEnd::Outcome FrontEnd::inMission() {
    _screen.useColors();
    while (!_screen.left()) {
        MessageBox(_screen, kNoMissions, nullptr).run();
        bool changed = false;
        const MissionWish wish = MissionMenu(_screen, false).ask(_player.settings, changed);
        if (changed)
            keep(_player.writeSettings());
        if (wish == MissionWish::kAbort)
            return Outcome::kBackToAgents;
        if (wish == MissionWish::kQuit)
            break;
    }
    return Outcome::kLeft;
}

bool FrontEnd::playScene(int number) {
    _screen.showPointer(false);
    _scenes.setVolumes(_player.settings.cutSceneSoundVolume, _player.settings.cutSceneMusicVolume);
    return _scenes.play(number);
}

void FrontEnd::keep(const Error &err) {
    if (err)
        _system.showError("Star Wars: Dark Forces", err.message + "\n\nWhat you've done may be lost.");
}

} // namespace reluva::jedi
