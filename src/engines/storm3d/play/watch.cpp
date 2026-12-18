// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A unit's state written each second, for the tools (engine-shot -watch):
// what the code makes of it, without a build of one's own to print it.

#include "common/text.h"
#include "engines/storm3d/play/mission_view.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace reluva::storm3d {

void MissionView::setWatch(const std::string &what) {
    _watch = text::split(what, ',');
}

void MissionView::logWatched() {
    if (_watch.empty() || _last / 1000 == _watchedAt / 1000)
        return;
    _watchedAt = _last;
    const std::vector<MapScene::Unit> &units = _scene.units();
    // By index, by definition ("ktoral"), or every unit of a player ("slot2").
    auto wanted = [&](size_t i) {
        for (const std::string &w : _watch) {
            if (w == std::to_string(i) || text::equalsIgnoreCase(w, units[i].odf) ||
                (w.starts_with("slot") && w.substr(4) == std::to_string(units[i].slot)))
                return true;
        }
        return false;
    };
    const double clock = _missionScripts ? double(_missionScripts->clock()) : 0;
    const gfx::Mat4 viewProj = pickingViewProj();
    // A place on the map ("p6950:250", x and z), on the grid: where a
    // script clicks to put a station there or send ships.
    for (const std::string &w : _watch) {
        const std::vector<std::string> xz = text::split(w.size() > 1 && w[0] == 'p' ? w.substr(1) : "", ':');
        if (xz.size() != 2)
            continue;
        const gfx::Vec3 at{std::strtof(xz[0].c_str(), nullptr), 0, std::strtof(xz[1].c_str(), nullptr)};
        if (auto p = MapScene::project(viewProj, at))
            std::fprintf(stderr, "watch %.2f point %s screen %.0f,%.0f\n", double(_last) / 1000, w.c_str(),
                         double((*p)[0]), double((*p)[1]));
    }
    // The player's stock ("resources"), what a plan's building waits on.
    if (_resources && std::find(_watch.begin(), _watch.end(), "resources") != _watch.end())
        std::fprintf(stderr, "watch %.2f resources dilithium %d crew %d officers %d/%d\n", double(_last) / 1000,
                     _resources->dilithium, _resources->crew, _resources->officers, _resources->maxOfficers);
    // A variable the mission's scripts export ("vFERENGI_OFFER"), when it
    // changes: what their rules wait on.
    for (const std::string &w : _watch) {
        if (w.size() < 2 || w[0] != 'v' || !_missionScripts)
            continue;
        const std::optional<int32_t> value = _missionScripts->variable(w.substr(1));
        if (!value || _watchedValues[w] == *value)
            continue;
        _watchedValues[w] = *value;
        std::fprintf(stderr, "watch %.2f (scripts %.2f) variable %s %d\n", double(_last) / 1000, clock,
                     w.substr(1).c_str(), *value);
    }
    for (size_t i = 0; i < units.size() && i < _ships.size() && i < _vitals.size(); ++i) {
        if (!wanted(i))
            continue;
        const Movement::Ship &ship = _ships[i];
        const Combat::Vitals &v = _vitals[i];
        std::string order = "-";
        if (auto o = _scriptOrders.find(i); o != _scriptOrders.end()) {
            static const char *const kKinds[] = {"path", "follow", "attack", "hunt"};
            order = std::string(kKinds[size_t(o->second.kind)]) + ":" + std::to_string(o->second.target);
            if (!o->second.path.empty())
                order += ":" + o->second.path;
        }
        if (_searching.count(i))
            order += "+search";
        // Where a click picks it, for a script's next orders.
        std::string screen;
        if (auto p = MapScene::project(viewProj, units[i].middle()))
            screen = text::format(" screen %.0f,%.0f", double((*p)[0]), double((*p)[1]));
        for (const Freighter &f : _freighters)
            if (f.unit == i)
                screen += text::format(" cargo %.0f state %d", double(f.cargo), int(f.state));
        // Its beams on, and on whom: a tow already on the Omega keeps
        // another's off it.
        for (const Hold &h : _holds)
            if (h.unit == i)
                screen += text::format(" %s %zu", h.kind.c_str(), h.target);
        std::string goal = "-";
        if (ship.goal)
            goal = text::format("%.0f,%.0f", (*ship.goal)[0], (*ship.goal)[2]);
        std::fprintf(stderr,
                     "watch %.2f (scripts %.2f) %zu %s slot %d%s at %.0f,%.0f,%.0f heading %.2f speed %.1f goal %s "
                     "route %zu target %d%s order %s alert %d shields %.0f/%.0f crew %.0f/%.0f energy %.0f%s%s%s%s%s\n",
                     double(_last) / 1000, clock, i, units[i].odf.c_str(), units[i].slot,
                     i < _dead.size() && _dead[i] ? " dead" : "", ship.at[0], ship.at[1], ship.at[2],
                     double(ship.heading), double(ship.speed), goal.c_str(), ship.route.size(),
                     i < _targets.size() ? _targets[i] : -1, i < _chasing.size() && _chasing[i] ? " chasing" : "",
                     order.c_str(), alertOf(i), double(v.shields), double(v.maxShields), double(v.crew),
                     double(v.maxCrew), double(v.energy), _boundFor.count(i) ? " bound-for-wormhole" : "",
                     inWormholeQueue(i) ? " in-wormhole" : "", i < _veiled.size() && _veiled[i] ? " hidden" : "",
                     i < _cloaked.size() && _cloaked[i] ? " cloaked" : "", screen.c_str());
    }
}

} // namespace reluva::storm3d
