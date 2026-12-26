// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/loners.h"

#include "engines/jedi/world/boba_fett.h"
#include "engines/jedi/world/dark_troopers.h"
#include "engines/jedi/world/emplacements.h"
#include "engines/jedi/world/generator.h"
#include "engines/jedi/world/kell_dragon.h"
#include "engines/jedi/world/mousebot.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::jedi {

std::unique_ptr<Loner> Loners::loner(int object) const {
    const std::string &logic = _stage.object(object).logic;
    if (logic == "MOUSEBOT")
        return std::make_unique<Mousebot>(_stage, _arms, object);
    if (logic == "TURRET")
        return std::make_unique<Turret>(_stage, _arms, object);
    if (logic == "WELDER")
        return std::make_unique<Welder>(_stage, _arms, object);
    if (logic == "GENERATOR")
        return std::make_unique<Generator>(_stage, _arms, _actors, object);
    if (logic == "KELL")
        return std::make_unique<KellDragon>(_stage, _arms, object);
    if (logic == "BOBA_FETT")
        return std::make_unique<BobaFett>(_stage, _arms, object);
    if (logic == "D_TROOP1")
        return std::make_unique<SwordTrooper>(_stage, _arms, object);
    if (logic == "D_TROOP2")
        return std::make_unique<FlyingTrooper>(_stage, _arms, object, FlyingTrooper::kSecondPhase);
    if (logic == "D_TROOP3")
        return std::make_unique<FlyingTrooper>(_stage, _arms, object, FlyingTrooper::kThirdPhase);
    return nullptr;
}

void Loners::make(int object) {
    std::unique_ptr<Loner> made = loner(object);
    if (!made)
        return;
    made->start();
    _loners.push_front(std::move(made));
}

bool Loners::think() {
    const auto isGone = [](const std::unique_ptr<Loner> &loner) { return loner->isGone(); };
    std::erase_if(_loners, isGone);
    const Scene &scene = _stage.scene;
    const auto isLast = [&](const std::unique_ptr<Loner> &loner) {
        const int number = loner->number();
        return loner == _loners.front() && _stage.machinery.ambience().empty() && scene.firstSound <= number &&
               std::ranges::none_of(scene.paths, [&](const ScenePath &path) { return path.object > number; });
    };
    for (const std::unique_ptr<Loner> &loner : _loners) {
        if (loner->isGone())
            continue;
        loner->think();
        if (loner->isGone() && isLast(loner))
            return false;
    }
    return true;
}

void Loners::move() {
    const bool isStill = _stage.state.cheats.isStill;
    if (!_moves.begin(_stage.clock, isStill))
        return;
    for (const std::unique_ptr<Loner> &loner : _loners)
        if (!loner->isGone())
            loner->move();
    _moves.end(_stage.clock, isStill);
}

std::optional<int> Loners::tell(int object, const Notice &notice) {
    for (const std::unique_ptr<Loner> &loner : _loners)
        if (loner->number() == object && !loner->isGone())
            return loner->heed(notice);
    return std::nullopt;
}

void Loners::turnOn(int sector, bool isOn) {
    for (const int object : _stage.scene.sectors[size_t(sector)].objects)
        if (_stage.object(object).type & SceneObject::kGenerator)
            for (const std::unique_ptr<Loner> &loner : _loners)
                if (loner->number() == object)
                    loner->tell(isOn ? Loner::kSwitchedOn : Loner::kSwitchedOff);
}

void Loners::forget(int object) {
    for (const std::unique_ptr<Loner> &loner : _loners) {
        if (loner->isGone())
            continue;
        if (loner->number() == object)
            loner->forget();
        else
            loner->miss(object);
    }
}

} // namespace reluva::jedi
