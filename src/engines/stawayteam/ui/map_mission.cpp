// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A mission's objectives, as the triggers change them, and its end
// (docs/engines/stawayteam/systems/objectives.md).

#include "common/text.h"
#include "engines/stawayteam/formats/rds_script.h"
#include "engines/stawayteam/ui/layout.h"
#include "engines/stawayteam/ui/map_screen.h"

#include <algorithm>
#include <cstdio>
#include <functional>

namespace reluva::stawayteam {

namespace {

// The screen the windows are centred on.
constexpr int kScreenW = 640;
constexpr int kScreenH = 480;

std::string lower(std::string s) {
    for (char &c : s)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    return s;
}

// Where an officer was ordered to: their CPlayerAI's CPlayerMoveToPos,
// its Final Pos the place clicked (0x53b1d0, 0x5b7e50).
bool savedOrder(const MapPart &p, float &x, float &y) {
    for (const TextObject *activity : p.activities) {
        const TextObject *ais = activity->object("AIs");
        for (const TextField *ai : ais ? ais->items() : std::vector<const TextField *>{}) {
            const std::string *to =
                ai->object && ai->value == "CPlayerMoveToPos" ? ai->object->value("Final Pos") : nullptr;
            const size_t comma = to ? to->find(',') : std::string::npos;
            if (comma == std::string::npos)
                continue;
            x = std::strtof(to->c_str(), nullptr);
            y = std::strtof(to->c_str() + comma + 1, nullptr);
            return true;
        }
    }
    return false;
}

} // namespace

void MapScreen::arrive(size_t officer, const Officer &state, float x, float y) {
    // As they left, but here, with nothing under way; their weapon this
    // map's own copy of it.
    Officer &o = _officers[officer];
    const ItemDefinition *weapon = state.weapon;
    o = state;
    o.present = true;
    o.x = x;
    o.y = y;
    o.settled = 0;
    o.path.clear();
    o.attacking = -1;
    o.task = Officer::Task::kNone;
    o.shooting = 0.0f;
    o.chosen = false;
    o.weapon = nullptr;
    if (weapon) {
        const auto it = _items.find(weapon->name);
        o.weapon = it != _items.end() ? &it->second : nullptr;
    }
}

void MapScreen::restoreOfficer(Officer &o, const MapPart &p) {
    // As the saved game had them: their hurt (Cur Damage), their
    // facing, how long they've stood there (Updates Since Relocate), their
    // last shot's muzzle, and their items with their counts, charge and
    // setting; their move by Team Member Move State, 0 crouching, 1
    // walking, 2 running and 3 run to with Ctrl (0x4aa000), the state
    // before it unsaved, so they run on.
    o.settled = p.settled;
    o.muzzleForward = p.muzzleForward;
    o.muzzleLateral = p.muzzleLateral;
    o.health = std::max(0.0f, o.maxHealth - p.damage);
    o.direction = animation(p.model, "Idle").direction(p.angle);
    if (p.moveState >= 0 && p.moveState <= 3)
        o.move = p.moveState == 0 ? 2 : p.moveState == 1 ? 0 : 1;
    if (!p.inventoryList)
        return;
    std::vector<Officer::Held> items;
    std::vector<std::string> names;
    for (const TextField *field : p.inventoryList->items()) {
        if (!field->object)
            continue;
        const TextObject &saved = *field->object;
        Officer::Held held;
        held.name = readText(&saved, "Definition Index");
        if (held.name.empty())
            continue;
        held.count = int(saved.integer("Rounds").value_or(-1));
        held.energy = float(saved.number("Current Energy").value_or(100.0));
        held.stun = setToStun(saved);
        names.push_back(held.name);
        items.push_back(std::move(held));
    }
    o.items = std::move(items);
    o.weapon = weaponOf(names);
    o.item = -1;
    for (size_t k = 0; k < o.items.size(); ++k)
        if (o.weapon && o.items[k].name == o.weapon->name && o.item < 0)
            o.item = int(k);
}

int MapScreen::officerOfPart(size_t part) const {
    const MapPart &p = _map.parts[part];
    if (p.className != "CEntityStarTrekTeamMember")
        return -1;
    for (size_t i = 0; i < _officers.size(); ++i)
        if (lower(p.teamMemberInfo) == lower(_team[_officers[i].member].id))
            return int(i);
    return -1;
}

void MapScreen::restoreTeam() {
    _scripts.clear();
    _teamShown = true;
    // The program's temporary parts (an officer's selection ring) are its
    // drawing of who's chosen, which Reluva does its own way.
    for (size_t part = 0; part < _map.parts.size(); ++part)
        if (_map.parts[part].name == "Temporary Entity")
            _partStates[part].deleted = true;
    std::vector<int> partOf(_officers.size(), -1);
    for (size_t i = 0; i < _officers.size(); ++i) {
        Officer &o = _officers[i];
        for (size_t part = 0; part < _map.parts.size(); ++part) {
            if (_partStates[part].deleted || officerOfPart(part) != int(i))
                continue;
            placeOf(part, o.x, o.y);
            o.present = true;
            _partStates[part].deleted = true;
            restoreOfficer(o, _map.parts[part]);
            partOf[i] = int(part);
            break;
        }
    }
    // Their orders once all are in place, so each route goes round the rest.
    for (size_t i = 0; i < _officers.size(); ++i) {
        float x = 0.0f;
        float y = 0.0f;
        if (partOf[i] >= 0 && savedOrder(_map.parts[size_t(partOf[i])], x, y))
            _officers[i].path = route(_officers[i], x, y);
    }
    // The view stays where the map saved it.
    for (size_t i = 0; i < _officers.size(); ++i)
        if (_officers[i].present) {
            choose(i);
            break;
        }
}

namespace {

// A reference's Object ID: "0x0CAC0DA0 (CEntityStarTrekTeamMember)" names
// 0x0CAC0DA0; empty for none.
std::string referenceId(const std::string *value) {
    if (!value)
        return {};
    return lower(value->substr(0, value->find(' ')));
}

// The object in `o`, or within it, whose Object ID is `id`.
const TextObject *objectWithId(const TextObject &o, const std::string &id) {
    if (const std::string *own = o.value("Object ID"); own && lower(*own) == id)
        return &o;
    for (const TextField &f : o.fields)
        if (f.object)
            if (const TextObject *found = objectWithId(*f.object, id))
                return found;
    return nullptr;
}

// Each object in `o`, it too, by `each`.
void eachObject(const TextObject &o, const std::function<void(const TextObject &)> &each) {
    each(o);
    for (const TextField &f : o.fields)
        if (f.object)
            eachObject(*f.object, each);
}

} // namespace

void MapScreen::restoreUnderway(double clock, const std::vector<std::string> &chosen) {
    if (!_map.object)
        return;
    std::map<std::string, size_t> byId;
    for (size_t i = 0; i < _map.parts.size(); ++i)
        if (!_map.parts[i].objectId.empty())
            byId.emplace(lower(_map.parts[i].objectId), i);
    const auto partOf = [&](const std::string *ref) {
        const auto it = byId.find(referenceId(ref));
        return it == byId.end() ? -1 : int(it->second);
    };
    // As an instigator: an officer by their place, an enemy as
    // kEnemyInstigator less its own.
    const auto instigatorOf = [&](int part) {
        if (part < 0)
            return -1;
        if (const int officer = officerOfPart(size_t(part)); officer >= 0)
            return officer;
        const auto enemy = _enemyOfPart.find(size_t(part));
        return enemy == _enemyOfPart.end() ? -1 : kEnemyInstigator - int(enemy->second);
    };

    // The actions waiting: each CActionQueueItem's Action at its Time To
    // Execute, on the game's clock (0x4123e0), which the save keeps as
    // Simulation Time (0x5b484d), with its instigator and trigger (the
    // item's fields, 0x411b60).
    const TextObject *queue = _map.object->object("Action Queue");
    const TextObject *items = queue ? queue->object("Items") : nullptr;
    for (const TextField *item : items ? items->items() : std::vector<const TextField *>{}) {
        const TextObject *queued = item->object.get();
        if (!queued)
            continue;
        const TextObject *action = queued->object("Action");
        if (!action)
            if (const std::string id = referenceId(queued->value("Action")); !id.empty())
                action = objectWithId(*_map.object, id);
        if (!action)
            continue;
        const float left = float(queued->number("Time To Execute").value_or(clock) - clock);
        _delayed.push_back({std::max(0.0f, left), action, instigatorOf(partOf(queued->value("Instigator"))),
                            partOf(queued->value("TriggerPart"))});
    }

    // Each series' next action, its Next Action Index.
    eachObject(*_map.object, [&](const TextObject &o) {
        if (o.className == "CSeriesAction" || o.className == "CShuffledSeriesAction")
            if (const auto next = o.integer("Next Action Index"); next && *next > 0)
                _series[&o] = size_t(*next);
    });

    // A touching trigger's one in it (Touching LayerPart, 0x417460), and
    // its Next Repeat Time, on the game's clock (0x4174d9, held against
    // Simulation Time at 0x417797).
    for (Trigger &t : _triggers) {
        const int part = partOf(t.ai->value("Touching LayerPart"));
        if (part < 0)
            continue;
        const int who = instigatorOf(part);
        if (who == -1)
            continue;
        t.occupied = true;
        t.occupant = who;
        if (const auto next = t.ai->number("Next Repeat Time"))
            t.repeatIn = std::max(0.0f, float(*next - clock));
    }

    // The enemies' AIs part done: the AI a series is at (Current AI), and
    // a limited-time one's seconds gone, its Max Time less its Time Left.
    for (Enemy &e : _enemies)
        for (const TextObject *activity : _map.parts[e.part].activities)
            eachObject(*activity, [&](const TextObject &o) {
                if (o.className == "CSeriesAI") {
                    if (const auto at = o.integer("Current AI"); at && *at > 0)
                        e.progress[&o].index = size_t(*at);
                } else if (o.className == "CLimitedTimeAI") {
                    const double left = o.number("Time Left").value_or(0.0);
                    if (left > 0.0)
                        e.progress[&o].time = std::max(0.0f, float(o.number("Max Time").value_or(left) - left));
                }
            });

    // Those chosen, the first of them the one shown (inferred).
    int first = -1;
    for (const std::string &id : chosen) {
        const auto it = byId.find(lower(id));
        const int officer = it == byId.end() ? -1 : officerOfPart(it->second);
        if (officer < 0 || !_officers[size_t(officer)].present || _officers[size_t(officer)].chosen)
            continue;
        choose(officer, first >= 0);
        if (first < 0)
            first = officer;
    }
    if (first >= 0 && _officers[size_t(first)].chosen)
        _selected = first;
}

void MapScreen::depart(size_t officer) {
    Officer &o = _officers[officer];
    o.present = false;
    o.chosen = false;
    o.path.clear();
    o.attacking = -1;
    o.task = Officer::Task::kNone;
    if (_selected == int(officer)) {
        _selected = -1;
        for (size_t i = 0; i < _officers.size() && _selected < 0; ++i)
            if (_officers[i].chosen)
                _selected = int(i);
    }
}

bool MapScreen::partPosition(const std::string &name, float &x, float &y) const {
    const std::vector<size_t> parts = partsNamed(name);
    if (parts.empty())
        return false;
    placeOf(parts.front(), x, y);
    return true;
}

std::string MapScreen::objectiveText(const Objective &o) const {
    // Its line of its script, a count's "%d" its count so far ("(%d of 2)"),
    // a rescue's "%s" whom it's of (inferred).
    std::vector<uint8_t> bytes;
    std::string text;
    if (!_data.read("Levels/" + o.script + ".RDS", bytes)) {
        const RdsScript rds = readRdsScript(std::string(bytes.begin(), bytes.end()));
        if (const std::string *line = rds.find(o.line))
            text = *line;
    }
    const size_t at = text.find("%d");
    if (at != std::string::npos)
        text.replace(at, 2, std::to_string(o.count));
    const size_t named = text.find("%s");
    if (named != std::string::npos)
        text.replace(named, 2,
                     o.officer >= 0 && size_t(o.officer) < _officers.size()
                         ? _team[_officers[size_t(o.officer)].member].name()
                         : o.who);
    return text;
}

void MapScreen::setObjectives(MissionObjectives objectives) {
    // The mission's own first, then those the map has added already (its
    // spawn points').
    _progress->mission = std::move(objectives);
    // Whom they protect or rescue, an officer by name; one not on the team
    // yet is a part of the map (Mission 08's Worf).
    for (Objective &o : _progress->mission.objectives)
        for (size_t i = 0; i < _officers.size(); ++i)
            if (!o.who.empty() && (lower(_team[_officers[i].member].name()) == lower(o.who) ||
                                   lower(_team[_officers[i].member].id) == lower(o.who)))
                o.officer = int(i);
    _progress->objectives.insert(_progress->objectives.begin(), _progress->mission.objectives.begin(),
                                 _progress->mission.objectives.end());
}

std::vector<ObjectiveLine> MapScreen::objectiveLines() const {
    std::vector<ObjectiveLine> out;
    for (const Objective &o : _progress->objectives)
        if (o.visible && o.line != "!None")
            out.push_back({o.status, objectiveText(o), o.required});
    return out;
}

void MapScreen::addObjective(Objective o, int instigator) {
    // A protect or rescue objective's "$instigator" is the officer who set
    // it off, and becomes their name, as the original's saves have it
    // (0x50c270); else an officer by name (inferred).
    if (lower(o.who) == "$instigator") {
        o.officer = instigator;
        if (instigator >= 0 && size_t(instigator) < _officers.size())
            o.who = _team[_officers[size_t(instigator)].member].name();
    } else
        for (const Officer &officer : _officers)
            if (_team[officer.member].name() == o.who || _team[officer.member].id == o.who)
                o.officer = int(&officer - _officers.data());
    _progress->objectives.push_back(std::move(o));
}

void MapScreen::setObjectiveStatus(size_t objective, ObjectiveStatus status) {
    Objective &o = _progress->objectives[objective];
    if (o.status == status)
        return;
    o.status = status;
    const TextObject *then = status == ObjectiveStatus::kComplete ? o.successAction
                             : status == ObjectiveStatus::kFailed ? o.failAction
                                                                  : nullptr;
    runAction(then, -1);
    // With every objective required to end the mission complete, its Win
    // Action, once (0x50c9df).
    if (_progress->won || !_progress->mission.winAction)
        return;
    bool required = false;
    for (const Objective &each : _progress->objectives)
        if (each.required && each.status != ObjectiveStatus::kDisabled) {
            if (each.status != ObjectiveStatus::kComplete)
                return;
            required = true;
        }
    if (required) {
        // The rest still to do have failed, without their Fail Actions
        // (0x50ca2c, inferred for the actions), then the Win Action once
        // (0x50ca56).
        _progress->won = true;
        for (Objective &each : _progress->objectives)
            if (each.status == ObjectiveStatus::kIncomplete)
                each.status = ObjectiveStatus::kFailed;
        runAction(_progress->mission.winAction, -1);
    }
}

// The objectives are told of each death (0x5b7880, after its "Died"
// sequence, 0x494eae) and each joining the team (0x5be8e0), those still
// to do each judging it (0x50c870); "$instigator" or "$trigger" in a
// protect's or rescue's whom is made the name of who that is as it's
// added (0x50c270).

void MapScreen::officerFell(size_t officer) {
    // Who's protected or to be rescued, dead, has failed to be (0x50b610,
    // 0x50c0d0).
    for (size_t i = 0; i < _progress->objectives.size(); ++i) {
        const Objective &o = _progress->objectives[i];
        if (o.officer == int(officer) &&
            (o.className == "CProtectMissionObjective" || o.className == "CRescueMissionObjective") &&
            o.status == ObjectiveStatus::kIncomplete)
            setObjectiveStatus(i, ObjectiveStatus::kFailed);
    }
    checkNeedItems();
}

void MapScreen::partFell(size_t part) {
    // A character killed who was to be rescued or protected, by name, or
    // an officer off the team in their stand-in: that objective fails
    // (Mission 08's Worf: the mission's lost).
    const std::string name = lower(_map.parts[part].name);
    for (size_t i = 0; i < _progress->objectives.size(); ++i) {
        const Objective &o = _progress->objectives[i];
        const bool them =
            o.officer >= 0 ? size_t(o.officer) < _officers.size() && _officers[size_t(o.officer)].standIn == int(part)
                           : !name.empty() && lower(o.who) == name;
        if (them && (o.className == "CProtectMissionObjective" || o.className == "CRescueMissionObjective") &&
            o.status == ObjectiveStatus::kIncomplete)
            setObjectiveStatus(i, ObjectiveStatus::kFailed);
    }
    checkNeedItems();
}

void MapScreen::joinedTeam(size_t officer) {
    onTeamAgain(officer);
    // Who was to be rescued is (0x50c103).
    for (size_t i = 0; i < _progress->objectives.size(); ++i) {
        const Objective &o = _progress->objectives[i];
        if (o.officer == int(officer) && o.className == "CRescueMissionObjective" &&
            o.status == ObjectiveStatus::kIncomplete)
            setObjectiveStatus(i, ObjectiveStatus::kComplete);
    }
}

void MapScreen::checkNeedItems() {
    // Failed once no one on the team still living has the item among
    // theirs, used up or not (0x50bb20). None of the missions has one.
    for (size_t i = 0; i < _progress->objectives.size(); ++i) {
        const Objective &o = _progress->objectives[i];
        if (o.className != "CNeedItemMissionObjective" || o.item.empty() || o.status != ObjectiveStatus::kIncomplete)
            continue;
        bool held = false;
        for (const Officer &officer : _officers)
            if (officer.alive() && officer.standIn < 0)
                for (const Officer::Held &h : officer.items)
                    held = held || h.name == o.item;
        if (!held)
            setObjectiveStatus(i, ObjectiveStatus::kFailed);
    }
}

size_t MapScreen::addMember(const TeamMember &member, bool present, float x, float y) {
    // As the team's set up: their model's Hit Points, their items as the
    // roster gives them, the weapon they shoot with chosen.
    _team.push_back(member);
    Officer o;
    o.member = _team.size() - 1;
    o.x = x;
    o.y = y;
    o.present = present;
    const ModelInfo &info = modelInfo(member.bodyModel);
    o.maxHealth = info.hitPoints > 0 ? float(info.hitPoints) : kDefaultHealth;
    o.health = o.maxHealth;
    std::vector<std::string> names;
    for (const TeamMember::Item &held : member.inventory) {
        names.push_back(held.name);
        const auto def = _items.find(held.name);
        const int rounds = def != _items.end() ? def->second.rounds : 0;
        o.items.push_back({held.name,
                           held.count > 0 ? held.count
                           : rounds > 0   ? rounds
                                          : -1,
                           def != _items.end() && def->second.stuns});
    }
    o.weapon = weaponOf(names);
    for (size_t k = 0; k < o.items.size(); ++k)
        if (o.weapon && o.items[k].name == o.weapon->name && o.item < 0)
            o.item = int(k);
    _officers.push_back(o);
    _hud->addMember(member);
    return _officers.size() - 1;
}

void MapScreen::takeOffTeam(size_t officer, bool gone) {
    Officer &o = _officers[officer];
    std::vector<int> &off = _progress->offTeam;
    if (std::find(off.begin(), off.end(), int(officer)) == off.end())
        off.push_back(int(officer));
    std::vector<int> &joined = _progress->joined;
    joined.erase(std::remove(joined.begin(), joined.end(), int(officer)), joined.end());
    if (gone) {
        depart(officer);
        return;
    }
    const TeamMember &m = _team[o.member];
    MapPart p;
    p.name = m.name();
    p.model = m.bodyModel;
    p.overlay = m.headModel;
    p.x = o.x;
    p.y = o.y;
    p.angle = float(o.direction) * 2.0f * 3.14159265f / 12.0f; // of the 12 directions
    p.sequence = "Idle";
    p.collideable = false;
    const size_t part = _map.parts.size();
    _map.parts.push_back(p);
    _partStates.push_back({true, true, false, false});
    _byName[lower(p.name)].push_back(part);
    _standing.push_back(part);
    depart(officer);
    o.standIn = int(part);
    for (const TextObject *ai : o.addedAIs)
        giveAI(part, ai);
    o.addedAIs.clear();
}

bool MapScreen::bringBack(size_t officer) {
    Officer &o = _officers[officer];
    if (o.standIn < 0 || size_t(o.standIn) >= _map.parts.size() || _partStates[size_t(o.standIn)].deleted)
        return false;
    const auto part = size_t(o.standIn);
    placeOf(part, o.x, o.y);
    o.present = true;
    o.standIn = -1;
    _partStates[part].deleted = true;
    onTeamAgain(officer);
    return true;
}

void MapScreen::onTeamAgain(size_t officer) {
    // Added at the bar's end, if not on it (0x5b6ff0).
    std::vector<int> &off = _progress->offTeam;
    off.erase(std::remove(off.begin(), off.end(), int(officer)), off.end());
    std::vector<int> &joined = _progress->joined;
    if (std::find(joined.begin(), joined.end(), int(officer)) == joined.end())
        joined.push_back(int(officer));
}

std::vector<int> MapScreen::barOrder() const {
    // Those the mission began with, then those put on it since, in the
    // order they were.
    const auto has = [](const std::vector<int> &list, int i) {
        return std::find(list.begin(), list.end(), i) != list.end();
    };
    std::vector<int> bar;
    for (size_t i = 0; i < _officers.size(); ++i)
        if (!has(_progress->offTeam, int(i)) && !has(_progress->joined, int(i)))
            bar.push_back(int(i));
    for (const int i : _progress->joined)
        if (size_t(i) < _officers.size() && !has(_progress->offTeam, i))
            bar.push_back(i);
    return bar;
}

int MapScreen::officerNamed(const std::string &name) const {
    for (size_t i = 0; i < _officers.size(); ++i) {
        const TeamMember &m = _team[_officers[i].member];
        if (text::equalsIgnoreCase(m.name(), name) || text::equalsIgnoreCase(m.id, name))
            return int(i);
    }
    return -1;
}

bool MapScreen::actorOnTeam(const std::string &id) const {
    // By the roster's file, as the team's Team Member Info is: "Boa Rand"
    // is Sheila Thatcher (0x5b4a10), on any of the mission's maps.
    for (const int officer : barOrder())
        if (text::equalsIgnoreCase(_team[_officers[size_t(officer)].member].id, id))
            return true;
    return false;
}

bool MapScreen::playable(const TextObject &play) const {
    // Every Required Actor met, each by one of its names; one with none
    // isn't (0x4474d9).
    if (const TextObject *required = play.object("Required Actor"))
        for (const TextField *field : required->items()) {
            const TextObject *names = field->object ? field->object->object("Actor") : nullptr;
            bool met = false;
            if (names)
                for (const TextField *name : names->items())
                    met = met || actorOnTeam(text::trim(name->value));
            if (!met)
                return false;
        }
    return true;
}

const TextObject *MapScreen::nextBanter() {
    const TextObject *manager = _rules.object("Banter");
    const TextObject *plays = manager ? manager->object("Screen Play") : nullptr;
    if (!plays)
        return nullptr;
    const auto items = plays->items();
    std::vector<int> &used = _progress->banterUsed;
    for (size_t i = 0; i < items.size(); ++i) {
        const TextObject *play = items[i]->object.get();
        if (!play || std::find(used.begin(), used.end(), int(i)) != used.end() || !playable(*play))
            continue;
        used.push_back(int(i));
        return play;
    }
    return nullptr;
}

void MapScreen::playScreenPlay(float seconds) {
    if (_screenPlayNext) {
        // What's in the slot is skipped and ended first: a camera script
        // as by the skip key, a screenplay with its Finished Action
        // (0x5c3830).
        const TextObject *play = std::exchange(_screenPlayNext, nullptr);
        auto finish = std::exchange(_screenPlayNextFinish, nullptr);
        if (_screenPlay.play)
            endScreenPlay();
        if (!_scripts.empty())
            skipScript();
        _screenPlay = ScreenPlay{};
        _screenPlay.play = play;
        _screenPlay.finish = std::move(finish);
        _screenPlay.holds = play->integer("Pause Game When Run").value_or(0) != 0;
        if (!nextScreenPlayLine()) {
            endScreenPlay();
            return;
        }
    }
    if (!_screenPlay.play)
        return;
    // Each line said for half a second at least, and till its dialog's
    // gone, its voice and a quarter second after it (0x4468e0, 0x4468af).
    _screenPlay.lineTime -= seconds;
    if (_screenPlay.lineTime <= 0.0f && _dialogText.empty() && !nextScreenPlayLine())
        endScreenPlay();
}

bool MapScreen::nextScreenPlayLine() {
    const TextObject *lines = _screenPlay.play->object("Actor Lines");
    if (!lines)
        return false;
    const auto items = lines->items();
    // Each line said by the first who can: one who needn't be on the team,
    // or is; a line none can is passed over (0x4467cd).
    while (size_t(++_screenPlay.line) < items.size()) {
        const TextObject *holders =
            items[size_t(_screenPlay.line)]->object ? items[size_t(_screenPlay.line)]->object->object("Line") : nullptr;
        if (!holders)
            continue;
        for (const TextField *field : holders->items()) {
            const TextObject *holder = field->object.get();
            if (!holder)
                continue;
            const std::string actor = text::trim(readText(holder, "Actor"));
            if (holder->integer("Must Be On Team").value_or(0) != 0 && !actorOnTeam(actor))
                continue;
            // With the roster's head, and their own recording (0x5e5070,
            // 0x5c9f3b).
            if (_roster.empty())
                (void)loadRoster(_data, _roster);
            std::string head;
            std::string voicer;
            for (const TeamMember &m : _roster)
                if (text::equalsIgnoreCase(m.id, actor)) {
                    head = m.headIcon;
                    voicer = m.name();
                }
            showDialog(readText(holder, "Script"), readText(holder, "Line"), head, voicer);
            _screenPlay.lineTime = 0.5f;
            return true;
        }
    }
    return false;
}

void MapScreen::endScreenPlay() {
    // Its Finished Action run with no instigator (0x446a60), and the game
    // let go (0x446150).
    const TextObject *finished = _screenPlay.play ? _screenPlay.play->object("Finished Action") : nullptr;
    auto finish = std::move(_screenPlay.finish);
    _screenPlay = ScreenPlay{};
    if (finish)
        finish(finished);
    else
        runAction(finished);
}

void MapScreen::queueScreenPlay(const TextObject *play, std::function<void(const TextObject *)> finish) {
    _screenPlayNext = play;
    _screenPlayNextFinish = std::move(finish);
}

bool MapScreen::runTeamAction(const TextObject *action, int instigator, int trigger) {
    const std::string &kind = action->className;
    if (kind == "CAddToTeamAction") {
        // A character joins the team where they stand (Data, Worf, a
        // rescued warrior): the program takes the same character, which
        // must be a CEntityStarTrekTeamMember, gives it a CPlayerAI if it
        // has none, makes it of the Player category and puts it on the
        // team (0x57a9f0, 0x5be8e0). Here, an officer in its place who is
        // it: the roster's entry its Team Member Info names, with its own
        // model, items and hurts, facing its way.
        const std::string name = readText(action, "Who To Add");
        std::vector<size_t> parts;
        const int who = whoNamed(name, instigator, trigger);
        // One of the team's named, back if they're off it (Mission 06's
        // Ivan Verov, after the team's made anew).
        if (who >= 0 && (size_t(who) >= _officers.size() || _officers[size_t(who)].standIn < 0))
            return true;
        if (who >= 0)
            parts.push_back(size_t(_officers[size_t(who)].standIn));
        else if (who <= kEnemyInstigator && size_t(kEnemyInstigator - who) < _enemies.size())
            parts.push_back(_enemies[size_t(kEnemyInstigator - who)].part);
        else
            parts = partsNamed(name, trigger);
        if (_roster.empty())
            (void)loadRoster(_data, _roster);
        for (size_t part : parts) {
            const MapPart &p = _map.parts[part];
            if (_partStates[part].deleted)
                continue;
            // One of the team's, back where their stand-in is.
            bool back = false;
            for (size_t i = 0; i < _officers.size(); ++i)
                if (_officers[i].standIn == int(part) && bringBack(i)) {
                    back = true;
                    joinedTeam(i);
                }
            if (back || p.className != "CEntityStarTrekTeamMember")
                continue;
            TeamMember member;
            member.firstName = p.name;
            for (const TeamMember &m : _roster)
                if (lower(m.id) == lower(p.teamMemberInfo))
                    member = m;
            member.bodyModel = p.model;
            // Its own items: the map's for it, else its model's (as the
            // enemies are given theirs).
            const std::vector<std::string> &own = p.inventory.empty() ? modelInfo(p.model).inventory : p.inventory;
            member.inventory.clear();
            for (const std::string &item : own)
                member.inventory.push_back({item, 0});
            float x = 0.0f;
            float y = 0.0f;
            placeOf(part, x, y);
            // Its enemy AI goes with the part, where the program's keeps
            // running (0x4347d0); every map's joiner has had its CBorgAI
            // taken off first, or had none.
            _partStates[part].deleted = true;
            const size_t officer = addMember(member, true, x, y);
            // Its hurt kept (its +0x88), and its facing.
            Officer &joined = _officers[officer];
            float angle = p.angle;
            if (const auto e = _enemyOfPart.find(part); e != _enemyOfPart.end()) {
                const Enemy &was = _enemies[e->second];
                angle = was.angle;
                joined.health = was.health;
                joined.maxHealth = std::max(joined.maxHealth, was.health);
            } else {
                joined.health = std::max(0.0f, joined.maxHealth - p.damage);
            }
            joined.direction = animation(p.model, "Idle").direction(angle);
            // Whose rescue or protection names them is theirs now.
            for (Objective &o : _progress->objectives)
                if (o.officer < 0 && lower(o.who) == lower(p.name))
                    o.officer = int(officer);
            joinedTeam(officer);
        }
    } else if (kind == "CRemoveFromTeamAction") {
        // They leave the team but stay where they are, a part of the map in
        // their place for what's done to them: Mission 13's hostages, laid
        // out by a task and given a process to revive them by, which adds
        // them back (inferred: the program keeps the same character).
        const int who = whoNamed(readText(action, "Who To Remove"), instigator, trigger);
        if (who >= 0 && size_t(who) < _officers.size() && _officers[size_t(who)].present)
            takeOffTeam(size_t(who), false);
    } else if (kind == "CReplaceTeamAction") {
        // The team made anew, on every map, once the actions running now
        // have moved whom they move (0x57a620, 0x5c74f0).
        TeamReplacement r;
        if (const TextObject *list = action->object("Team List"))
            for (const TextField *f : list->items())
                r.names.push_back(f->value);
        r.spawnPoint = readText(action, "New Spawn Point Name");
        r.deleteOld = action->integer("Delete Old Team").value_or(0) != 0;
        _replacements.push_back(std::move(r));
    } else if (kind == "CPauseActorAction") {
        // An actor held still (a scientist till they're reached; inferred).
        hold(whoNamed(readText(action, "Target"), instigator, trigger), kHeldForever);
    } else if (kind == "CUnpauseActorAction") {
        // Each named let go, of a script's Pause Actors too: Mission 17's
        // Vulcans walk in while the script holding the team plays.
        const std::string names = readText(action, "Target");
        std::vector<int> whom;
        for (size_t at = 0; at <= names.size();) {
            const size_t comma = std::min(names.find(',', at), names.size());
            const int who = whoNamed(text::trim(names.substr(at, comma - at)), instigator, trigger);
            if (who != kNobody)
                whom.push_back(who);
            at = comma + 1;
        }
        for (const int who : whom)
            if (who >= 0 && size_t(who) < _officers.size()) {
                _officers[size_t(who)].held = 0.0f;
            } else if (who <= kEnemyInstigator && size_t(kEnemyInstigator - who) < _enemies.size()) {
                _enemies[size_t(kEnemyInstigator - who)].held = 0.0f;
                _enemies[size_t(kEnemyInstigator - who)].unheld = true;
            }
    } else {
        return false;
    }
    return true;
}

void MapScreen::runSpawnActions() {
    // Each officer's spawn point's Spawn Action as they're put there, the
    // officer the instigator and the point the trigger (0x415ca9): Mission
    // 01's add an objective to protect them.
    for (size_t i = 0; i < _officers.size(); ++i) {
        if (_officers[i].spawn < 0)
            continue;
        for (const TextObject *ai : _map.parts[size_t(_officers[i].spawn)].activities)
            if (ai->className == "CSpawnPointAI")
                runAction(ai->object("Spawn Action"), int(i), _officers[i].spawn);
    }
}

void MapScreen::endMission(bool completed, const std::string &script, const std::string &line) {
    if (_endGame || _progress->over || _following)
        return;
    _progress->over = true;
    _progress->completed = completed;
    _progress->overText.clear();
    std::vector<uint8_t> bytes;
    if (!_data.read("Levels/" + script + ".RDS", bytes)) {
        const RdsScript rds = readRdsScript(std::string(bytes.begin(), bytes.end()));
        if (const std::string *text = rds.find(line))
            _progress->overText = *text;
    }
    _objectivesWindow.reset();
    _endGame = std::make_unique<EndGameWindow>(_data, _rules, completed, _progress->overText, kScreenW, kScreenH,
                                               _views.size() > 1, _following);
}

bool MapScreen::runMissionAction(const TextObject *action, int instigator) {
    const std::string &kind = action->className;
    const auto named = [&](const std::function<void(size_t)> &each) {
        // In any case: Mission 02's maps name its "Stun" "stun" (0x50c960).
        const std::string name = readText(action, "Objective Name");
        for (size_t i = 0; i < _progress->objectives.size(); ++i)
            if (text::equalsIgnoreCase(_progress->objectives[i].name, name))
                each(i);
    };
    if (kind == "CAddMissionObjectiveAction") {
        if (const TextObject *o = action->object("Objective"))
            addObjective(readObjective(*o), instigator);
    } else if (kind == "CSetMissionObjectiveStatusAction") {
        const ObjectiveStatus status = objectiveStatus(readText(action, "Status"));
        named([&](size_t i) { setObjectiveStatus(i, status); });
    } else if (kind == "CSetMissionObjectiveCountAction") {
        // Its Count added (always 1 in the missions); at Count Before
        // Success the count's held there and the objective's made
        // complete, whatever it was (0x50b100).
        const int count = int(action->integer("Count").value_or(1));
        named([&](size_t i) {
            Objective &o = _progress->objectives[i];
            if (o.className != "CCountMissionObjective")
                return;
            o.count += count;
            if (o.count >= o.needed) {
                o.count = o.needed;
                setObjectiveStatus(i, ObjectiveStatus::kComplete);
            }
        });
    } else if (kind == "CSetMissionObjectiveDisplayStatusAction") {
        const bool visible = readText(action, "Display Status") != "Hidden";
        named([&](size_t i) { _progress->objectives[i].visible = visible; });
    } else if (kind == "CStarTrekRelocateTeamAction" || kind == "CStarTrekRelocateAction" ||
               kind == "CStarTrekRelocateGroupAction") {
        // Each goes to New Location on New Map Name, which is then shown
        // with Make this map active.
        Relocation r;
        r.map = readText(action, "New Map Name");
        r.location = readText(action, "New Location");
        r.show = action->integer("Make this map active").value_or(1) != 0;
        if (kind == "CStarTrekRelocateTeamAction") {
            // The officers on this map in its Touching Poly; none if it
            // names one that isn't here. Without one, the team on every
            // map, only this one's with Only on this map, only those chosen
            // with Only Relocated Selected Members; its Who To Switch
            // isn't read (0x574a50).
            const std::string poly = readText(action, "Touching Poly");
            std::vector<std::pair<float, float>> area;
            for (size_t part : partsNamed(poly))
                if (_map.parts[part].polygon.size() >= 3)
                    area = _map.parts[part].polygon;
            if (!poly.empty() && area.empty())
                return true;
            r.chosenOnly = area.empty() && action->integer("Only Relocated Selected Members").value_or(1) != 0;
            r.everyMap = area.empty() && action->integer("Only on this map").value_or(0) == 0;
            for (size_t i = 0; i < _officers.size(); ++i) {
                const Officer &o = _officers[i];
                if (o.present && (area.empty() ? !r.chosenOnly || o.chosen : inside(area, o.x, o.y)))
                    r.officers.push_back(int(i));
            }
        } else if (kind == "CStarTrekRelocateGroupAction") {
            // The team's officers, on any map, in its Group Name: the
            // movement group of a CGotoTargetsAI they're going through
            // (0x575010, 0x437790).
            r.group = readText(action, "Group Name");
            r.everyMap = true;
            for (size_t i = 0; i < _officers.size(); ++i)
                if (_officers[i].present && !r.group.empty() && _officers[i].group == r.group)
                    r.officers.push_back(int(i));
        } else {
            // Who To Switch: the instigator, or an officer by name.
            const std::string who = lower(readText(action, "Who To Switch"));
            for (size_t i = 0; i < _officers.size(); ++i) {
                const Officer &o = _officers[i];
                if (o.present &&
                    (who == "$instigator" ? int(i) == instigator
                                          : lower(_team[o.member].name()) == who || lower(_team[o.member].id) == who))
                    r.officers.push_back(int(i));
            }
        }
        if (!r.officers.empty() || r.everyMap)
            _relocations.push_back(std::move(r));
    } else if (kind == "COtherMapAction") {
        // Its Action run on the map it names, by the same instigator, if
        // that map's open; nothing if not (0x579f10, looked for among
        // those open at 0x4f83f0). Mission 02's Vent Movie sends the
        // cooling terminal its repair this way.
        if (const TextObject *other = action->object("Action"))
            _otherMapActions.push_back({readText(action, "Other Map Name"), other, instigator});
    } else if (kind == "CDiscoverInventoryNextBriefingAction") {
        // Found: described in the next briefing (5 in the maps).
        const std::string item = readText(action, "Item to Discover");
        if (std::find(_progress->discover.begin(), _progress->discover.end(), item) == _progress->discover.end())
            _progress->discover.push_back(item);
    } else if (kind == "CSetNextMissionAction") {
        _progress->nextMission = readText(action, "Next Mission");
    } else if (kind == "CDisplayMissionCompletedScreenAction" || kind == "CDisplayMissionFailedScreenAction") {
        endMission(kind == "CDisplayMissionCompletedScreenAction", readText(action, "Script"),
                   readText(action, "Mission Over Text"));
    } else {
        return false;
    }
    return true;
}

} // namespace reluva::stawayteam
