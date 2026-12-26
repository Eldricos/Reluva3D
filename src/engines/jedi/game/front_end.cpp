// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/front_end.h"

#include "engines/jedi/game/extras.h"

#include "common/log.h"
#include "engines/jedi/menus/agent_menu.h"
#include "engines/jedi/menus/briefing_menu.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr const char *kMissionList = "JEDI.LVL";
constexpr const char *kBriefingList = "BRIEFING.LST";
// The scenes before a mission have its number and two noughts.
constexpr int kScenesToMission = 100;
// The one after it.
constexpr int kSceneAfterMission = 50;
constexpr int kEnding = 1500;

} // namespace

FrontEnd::FrontEnd(System &system, const GameFiles &files, CutScenes &scenes, PlayerFiles &player, audio::Mixer *mixer,
                   std::map<std::string, std::string> bindings)
    : _system(system), _files(files), _scenes(scenes), _player(player), _mixer(mixer), _bindings(std::move(bindings)),
      _screen(system, files, _bindings, screenSizeOf(_bindings)) {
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
void FrontEnd::run(std::optional<size_t> resumed) {
    // Their mission may be past the end of a player's own list.
    if (resumed && size_t(_player.agents[*resumed].mission() - 1) >= _missions.size())
        resumed.reset();
    if (resumed ? playMissions(_player.agents[*resumed]) == Outcome::kLeft : !playScene(CutScenes::kOpening))
        return;
    AgentMenu agents(_screen, _player.agents, _missions);
    for (size_t chosen = resumed.value_or(0);;) {
        _screen.useColors();
        _screen.showPointer(true);
        const std::optional<size_t> agent = agents.choose(chosen);
        keep(_player.writeAgents());
        if (!agent)
            return;
        chosen = *agent;
        if (playMissions(_player.agents[chosen]) == Outcome::kLeft)
            return;
    }
}

// 0xe499b lists what a mission is made of.
FrontEnd::Outcome FrontEnd::playMissions(Agent &agent) {
    while (true) {
        if (!playScene(agent.mission() * kScenesToMission))
            return Outcome::kLeft;
        MissionPlay::Outcome outcome;
        Belongings carried;
        do {
            const bool accepted = brief(agent);
            keep(_player.writeAgents());
            if (_screen.left())
                return Outcome::kLeft;
            if (!accepted)
                return Outcome::kBackToAgents;
            carried = agent.carried();
            carried.highestWeapon = _highestWeapon;
            outcome = playMission(agent, carried);
            _highestWeapon = carried.highestWeapon;
        } while (outcome == MissionPlay::Outcome::kDied || outcome == MissionPlay::Outcome::kOther);
        if (outcome == MissionPlay::Outcome::kLeft)
            return Outcome::kLeft;
        if (outcome == MissionPlay::Outcome::kGivenUp)
            return Outcome::kBackToAgents;

        const int mission = agent.mission();
        const bool isLast = size_t(mission) >= _missions.size();
        agent.finishMission(carried);
        keep(_player.writeAgents());
        if (!playScene(mission * kScenesToMission + kSceneAfterMission))
            return Outcome::kLeft;
        // The game's ending isn't that of a player's own, shorter list.
        if (isLast && mission < Agent::kMissions)
            return Outcome::kBackToAgents;
        if (isLast)
            return playScene(kEnding) ? Outcome::kBackToAgents : Outcome::kLeft;
    }
}

MissionPlay::Outcome FrontEnd::playMission(Agent &agent, Belongings &carried) {
    const LevelEntry &mission = _missions[size_t(agent.mission()) - 1];
    MissionPlay play(_system, _files, _screen, _mixer, _scenes.musicPlayer(), _player, _cheats, _bindings);
    auto outcome = MissionPlay::Outcome::kGivenUp;
    if (const Error err = play.run(mission.file, agent.mission(), agent.difficulty(), carried, outcome))
        _system.showError("Star Wars: Dark Forces", mission.title + " can't be played.\n\n" + err.message);
    if (outcome == MissionPlay::Outcome::kOther)
        agent.setMission(std::min(play.other(), int(_missions.size())));
    return outcome;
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
