// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/game.h"

#include "common/xml.h"

#include <utility>

namespace reluva::stlegacy {

std::optional<std::string> firstCampaignMission(const GameFiles &files) {
    const std::optional<std::string> path = files.find("campaign/Legacy/Legacy.xml");
    std::vector<uint8_t> bytes;
    if (!path || files.read(*path, bytes))
        return std::nullopt;
    xml::Document doc;
    xml::ReadOptions options;
    options.defaultEncoding = "windows-1252";
    if (xml::read(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), doc, options))
        return std::nullopt;
    for (const xml::Element &e : doc.root.children)
        if (const std::string *file = e.attribute("file"))
            return *file;
    return std::nullopt;
}

Game::Game() = default;

Game::~Game() = default;

void Game::setLog(std::function<void(const std::string &)> log) {
    _log = std::move(log);
    if (_mission)
        _mission->log = _log;
}

Error Game::open(const GameFiles &files, const std::string &mission) {
    std::optional<std::string> path = files.find("sol/" + mission);
    if (!path)
        path = files.findByName(mission);
    if (!path)
        return Error::fail("No map " + mission + " in " + files.install().string());
    if (Error e = files.read(*path, _mapBytes))
        return e;
    if (Error e = readSol(_mapBytes, _map))
        return Error::fail(mission + ": " + e.message);
    _world.spawn(files, _map);
    _cycles = 0;
    _time = 0;
    _mission.reset();
    if (!_map.missionClass || _map.missionScript.empty() || _map.missionRules.empty())
        return Error::success();
    _mission = std::make_unique<MissionHost>(*this);
    _mission->log = _log;
    if (Error e = _mission->load(files, _map.missionScript, _map.missionRules))
        return e;
    return _mission->start();
}

void Game::cycle() {
    const float dt = float(kCycleMs) * kGameSpeed * 0.001f;
    // The mission's pass comes before the world's (0x474af5, 0x474b47); the game time after both (0x474b7f).
    if (_mission)
        _mission->pass(dt);
    ++_cycles;
    _time += dt;
}

const GameObject *Game::player() const {
    for (const GameObject &o : _world.objects())
        if (o.type == ObjectClass::kCraft && o.team == 1)
            return &o;
    return nullptr;
}

bool Game::answer(MissionHost &host, MissionCall &call) {
    switch (call.offset) {
    case 0x344: {
        // An object by its label (0x48bb10): its id, or 0.
        const GameObject *o = _world.findLabel(host.text(call.args[0]));
        call.result = o ? uint32_t(o->id) : 0;
        return true;
    }
    case 0x4bc:
        // Ends the mission's start (0x409ea0): the cinematic and camera
        // state it clears isn't made yet, so there's nothing to clear.
        call.result = 0;
        return true;
    default:
        return false;
    }
}

} // namespace reluva::stlegacy
