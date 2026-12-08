// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A map as the original program's save holds it, for the program to load
// (docs/engines/stawayteam/systems/menus.md#writing-the-originals-saves).

#include "engines/stawayteam/ui/map_screen.h"

#include <algorithm>
#include <cstdio>
#include <memory>

namespace reluva::stawayteam {

namespace {

std::string number(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

std::string point(float x, float y) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%f,%f", double(x), double(y));
    return buf;
}

TextObject &array(TextObject &o, const std::string &key, size_t count) {
    TextObject &a = addObject(o, key, "Array");
    addValue(a, "Item Count", std::to_string(count));
    return a;
}

constexpr float kTurn = 6.28318531f;

} // namespace

std::unique_ptr<TextObject> MapScreen::originalLayer(ObjectIds &ids, double clock, const std::string &playersId,
                                                     const std::string &dataId,
                                                     std::map<std::string, std::string> &teamParts,
                                                     std::vector<OriginalRing> *rings) {
    if (!_map.object)
        return nullptr;
    std::map<const TextObject *, TextObject *> copies;
    std::unique_ptr<TextObject> layer = copyTextObject(*_map.object, &copies);
    const auto copyOf = [&](const TextObject *o) -> TextObject * {
        const auto it = o ? copies.find(o) : copies.end();
        return it == copies.end() ? nullptr : it->second;
    };
    ids.of(*layer);
    // Begun, or the program would begin it again as it's loaded.
    setValue(*layer, "Has Begin Been Called", "1");
    // A saved game's view is its corner (GameMap::viewCorner).
    const float cornerX = _cameraX - float(shownW()) / 2.0f;
    const float cornerY = _cameraY - float(shownH()) / 2.0f;
    setValue(*layer, "View Position", point(cornerX, cornerY));
    setValue(*layer, "Int View Position", std::to_string(int(cornerX)) + "," + std::to_string(int(cornerY)));

    // Each part as it stands: shown, active, in the way; those gone, gone.
    TextObject *tree = nullptr;
    for (TextField &f : layer->fields)
        if (f.key == "Tree List" && f.object)
            tree = f.object.get();
    std::vector<const TextObject *> gone;
    for (size_t i = 0; i < _map.parts.size(); ++i) {
        TextObject *part = copyOf(_map.parts[i].object);
        if (!part)
            continue;
        // The program's temporary parts (an officer's selection ring) go
        // too: each chosen officer's is written anew with them.
        const PartState &state = _partStates[i];
        if (state.deleted || _map.parts[i].name == "Temporary Entity") {
            gone.push_back(part);
            continue;
        }
        setValue(*part, "Visible", state.visible ? "1" : "0");
        setValue(*part, "Active", state.active ? "1" : "0");
        setValue(*part, "Collideable", state.collideable ? "1" : "0");
    }

    // The enemies where they stand, hurt, and in the state they're in; a
    // dead one lies as the maps' own dead bodies do, out of the way.
    for (const Enemy &e : _enemies) {
        TextObject *part = copyOf(_map.parts[e.part].object);
        if (!part || _partStates[e.part].deleted)
            continue;
        setValue(*part, "Position X", number(e.x));
        setValue(*part, "Position Y", number(e.y));
        setValue(*part, "Facing Angle", number(e.angle));
        // One alive with no health left began so, its hurt past its Hit
        // Points to keep it unhurtable (0x4952a2): kept as the map had it.
        const float damage = !e.alive()         ? e.maxHealth
                             : e.health <= 0.0f ? _map.parts[e.part].damage
                                                : e.maxHealth - e.health;
        setValue(*part, "Cur Damage", number(damage));
        setValue(*part, "Updates Since Relocate", std::to_string(e.settled));
        if (TextObject *ai = e.ai->className == "CBorgAI" ? copyOf(e.ai) : nullptr) {
            // Alerted, it's written patrolling: the program sets a state's
            // AI going only as it enters it (0x4348d9), and keeps no target
            // in its saves, so one read in Alert stood still; on patrol it
            // looks again, and alerts itself at whom it sees.
            const std::string state = e.state == "Alert" ? std::string("Patrol") : e.state;
            setValue(*ai, "Current State", e.alive() ? stateName(state) : "Dead");
            // Its home and its states' counts, which the program sets as
            // the map begins and won't again in a saved one.
            const auto [mx, my] = shapeMiddle(_map.parts[e.part].model);
            setValue(*ai, "Start Position", point(e.homeX + mx, e.homeY + my));
            if (TextObject *patrol = copyOf(e.ai->object("Patrol")))
                setValue(*patrol, "How long have Patrolled", number(e.patrolLeft));
            if (TextObject *recharge = copyOf(e.ai->object("Recharge")))
                setValue(*recharge, "Current Recharge Time",
                         number(std::max(0.0, recharge->number("Time To Recharge").value_or(-1.0) - e.recharge)));
        }
        if (!e.alive()) {
            setValue(*part, "Cur Sequence", "Dead");
            setValue(*part, "Collideable", "0");
        }
        for (const auto &[source, progress] : e.progress)
            if (TextObject *ai = copyOf(source)) {
                if (ai->className == "CSeriesAI")
                    setValue(*ai, "Current AI", std::to_string(progress.index));
                else if (ai->className == "CLimitedTimeAI")
                    setValue(*ai, "Time Left",
                             number(std::max(0.0, ai->number("Max Time").value_or(0.0) - progress.time)));
                else if ((ai->className == "CPatrolPathAI" || ai->className == "CFollowPathAI") && progress.begun) {
                    // The corner it's going to and its way along the path
                    // now; its walk there begun again where it stands, as
                    // when it's lost its way (0x532bb4, 0x532cf0), the walk
                    // the map had it on being from the path's start.
                    static constexpr const char *kOrders[] = {"Back and forth", "Forth and back", "Loop", "Random",
                                                              "Go To End"};
                    const bool ended = progress.index >= progress.points.size();
                    setValue(*ai, "Target Point", ended ? "-1" : std::to_string(progress.index));
                    if (progress.step >= 0 && progress.step < 5)
                        setValue(*ai, "Order", kOrders[progress.step]);
                    if (!ended) {
                        const auto [x, y] = progress.points[progress.index];
                        setValue(*ai, "Revise Point", point(x, y));
                        setValue(*ai, "Revising Data", "1");
                        setValue(*ai, "TimeBeforCanReviseData", "0");
                    }
                }
            }
    }

    // The team on this map, each a part of their own as the program
    // makes one: their body, head and items, where they stand, and the
    // objects that hear of them (the map's Monitor, the team's list, the
    // game's data).
    TextObject *monitor = nullptr;
    for (TextField &f : layer->fields)
        if (f.key == "Monitor" && f.object)
            monitor = f.object.get();
    std::map<size_t, TextObject *> officerParts;
    for (size_t i = 0; i < _officers.size() && tree; ++i) {
        const Officer &o = _officers[i];
        // One taken off the team is the same character still, where their
        // stand-in is, with the AIs given them (Mission 13's hostages),
        // but not on the team's lists (inferred).
        const bool off =
            o.standIn >= 0 && size_t(o.standIn) < _map.parts.size() && !_partStates[size_t(o.standIn)].deleted;
        if (!off && (!o.present || !o.alive()))
            continue;
        float x = o.x;
        float y = o.y;
        if (off)
            placeOf(size_t(o.standIn), x, y);
        const std::vector<const TextObject *> given =
            off ? _map.parts[size_t(o.standIn)].activities : std::vector<const TextObject *>{};
        const TeamMember &m = _team[o.member];
        TextObject &part = addObject(*tree, "Level Part", "CEntityStarTrekTeamMember");
        ids.of(part);
        addValue(part, "Name", m.name());
        addValue(part, "Child List", "");
        for (const char *key : {"Visible", "Collideable"})
            addValue(part, key, "1");
        addValue(part, "Half Height", "0");
        addValue(part, "Full Height", "1");
        addValue(part, "Tries To Collide", "1");
        addValue(part, "Has Hit Points", "1");
        addValue(part, "Stationary", "0");
        addValue(part, "Active", "1");
        addValue(part, "Is Temporarily Excluded", "0");
        addValue(part, "Is Marked For Deletion", "0");
        addValue(part, "Occludes Sound", "0");
        addValue(part, "AI", "");
        // A temporary task stands in the officer's AI's place, holding it
        // till it's done (0x5edfb0): a hostage's laid out by it, their own
        // AI's idle not standing them up.
        const auto task = std::find_if(given.begin(), given.end(),
                                       [](const TextObject *ai) { return ai->className == "CTemporaryTaskAI"; });
        const bool tasked = task != given.end();
        TextObject &activities = array(part, "Activity", tasked ? given.size() : 1 + given.size());
        TextObject *holder = &activities;
        std::string holderKey = "Activity";
        if (tasked) {
            TextField &f = activities.fields.emplace_back();
            f.key = "Activity";
            f.value = (*task)->className;
            f.object = copyTextObject(**task);
            std::erase_if(f.object->fields, [](const TextField &g) { return g.key == "Original AI"; });
            holder = f.object.get();
            holderKey = "Original AI";
        }
        TextObject &playerAI = addObject(*holder, holderKey, "CPlayerAI");
        ids.of(playerAI);
        // As every AI begins (CLayerPartAI's), the Idle AI too.
        const auto aiBase = [&](TextObject &ai) {
            addValue(ai, "SubAI", "");
            addValue(ai, "Marked For Deletion", "0");
            for (const char *key : {"Broadcaster", "AI Instigator", "AI Trigger"})
                addValue(ai, key, "");
        };
        aiBase(playerAI);
        array(playerAI, "AIs", 0);
        addValue(playerAI, "Current AI", "0");
        TextObject &idleAI = addObject(playerAI, "Idle AI", "CBehaviorAI");
        ids.of(idleAI);
        aiBase(idleAI);
        TextObject &idle = addObject(idleAI, "Behavior", "CEntityBehaviorIdle");
        ids.of(idle);
        addValue(idle, "Num Seconds", "1000");
        addValue(idle, "Seconds Have Transitioned", "0");
        addValue(idle, "Override Fidget Options", "");
        addValue(idle, "Time Until Next Fidget", "5");
        addValue(idle, "FPS Play Ratio", "1");
        addValue(idle, "Fidgeting", "0");
        addValue(playerAI, "Call Begin", "0");
        addValue(playerAI, "Enabled", "1");
        for (const TextObject *ai : given) {
            if (tasked && ai == *task)
                continue;
            TextField &f = activities.fields.emplace_back();
            f.key = "Activity";
            f.value = ai->className;
            f.object = copyTextObject(*ai);
        }
        // Off the team, not of the Player category its joining sets
        // (0x57a9f0; guessed).
        addValue(part, "Category",
                 off ? "Is Selectable As Team Member,Team Member" : "Is Selectable As Team Member,Player,Team Member");
        addValue(part, "Current Target", "");
        addValue(part, "Targeting Point", point(x, y));
        TextObject &broadcaster = addObject(part, "Broadcaster", "CBroadcaster");
        ids.of(broadcaster);
        std::vector<std::string> listeners;
        if (monitor)
            listeners.push_back(ids.ref(*monitor));
        if (!off) {
            listeners.push_back(playersId + " (CPlayerListHolder)");
            listeners.push_back(dataId + " (CStarTrekSaveData)");
        }
        TextObject &listening = array(broadcaster, "Listener", listeners.size());
        for (const std::string &ref : listeners)
            addValue(listening, "Listener", ref);
        addValue(part, "Model", m.bodyModel);
        addValue(part, "Position X", number(x));
        addValue(part, "Position Y", number(y));
        addValue(part, "Rendering Height", "0");
        addValue(part, "Rendering Height Float", "0");
        addValue(part, "Cur Sequence", off ? _map.parts[size_t(o.standIn)].sequence : std::string("Idle"));
        addValue(part, "Cur Damage", number(o.maxHealth - o.health));
        addValue(part, "Destroyed Action", "");
        addValue(part, "Default Death Type", "Main Players");
        addValue(part, "Show Health If Player", "1");
        addValue(part, "Play Ratio", "1");
        const int rotations = std::max(1, animation(m.bodyModel, "Idle").rotations);
        addValue(part, "Facing Angle", number(kTurn * float(o.direction) / float(rotations)));
        addValue(part, "Start FacingAngle", "0");
        addValue(part, "Updates Since Relocate", std::to_string(o.settled));
        addValue(part, "Current Frame", "0");
        addValue(part, "Created By", "");
        TextObject &behaviors = addObject(part, "BehaviorStack", "CEntityBehaviorStack");
        ids.of(behaviors);
        addValue(behaviors, "InProcess", "0");
        addValue(behaviors, "Blocking Priority", "Idle");
        array(behaviors, "BehaviorList", 0);
        addValue(part, "Has Seperate Upper Body", "0");
        array(part, "Render Effect List", 0);
        addValue(part, "Came From Map", "");
        for (const char *key : {"Came From Position X", "Came From Position Y", "Friction", "Velocity X", "Velocity Y",
                                "Acceleration X", "Acceleration Y"})
            addValue(part, key, "0");

        // Their items, each as its definition's Default Inventory Item
        // with its uses, charge and setting as they are; one without
        // (Computer Systems, Terminal Repair) a plain item, as the retail
        // save has Computer Systems.
        TextObject &inventory = addObject(part, "Inventory", "CInventory");
        ids.of(inventory);
        TextObject &held = array(inventory, "Inventory List", 0);
        size_t count = 0;
        int focus = -1; // the chosen one's place in the list as written
        for (size_t k = 0; k < o.items.size(); ++k) {
            const Officer::Held &h = o.items[k];
            const auto it = _items.find(h.name);
            if (it == _items.end())
                continue;
            if (int(k) == o.item)
                focus = int(count);
            TextField &f = held.fields.emplace_back();
            f.key = "Inventory Item";
            if (it->second.heldItem) {
                f.value = it->second.heldItem->className;
                f.object = copyTextObject(*it->second.heldItem);
            } else {
                f.value = "CStarTrekInventoryItem";
                f.object = std::make_unique<TextObject>();
                f.object->className = f.value;
                for (const char *key : {"Definition Index", "Current Delay", "Broadcaster", "Enhance Time"})
                    addValue(*f.object, key, "0");
                setValue(*f.object, "Broadcaster", "");
            }
            ids.of(*f.object);
            setValue(*f.object, "Definition Index", h.name);
            if (f.object->value("Rounds") && h.count >= 0)
                setValue(*f.object, "Rounds", std::to_string(h.count));
            if (f.object->value("Current Energy"))
                setValue(*f.object, "Current Energy", number(h.energy));
            if (f.object->value("Weapon Setting"))
                setValue(*f.object, "Weapon Setting", h.stun ? "Stun" : "Kill");
            ++count;
        }
        held.fields.front().value = std::to_string(count);
        array(inventory, "Discovered Items", 0);
        array(inventory, "Disposed Items", 0);
        // Counted in the list as written: a place past it crashed the
        // program as a saved game loaded (inferred). None chosen is -1,
        // with items or without.
        addValue(inventory, "Cur Focus Index", focus >= 0 ? std::to_string(focus) : "4294967295");
        addValue(part, "Home Pos X", "0");
        addValue(part, "Home Pos Y", "0");
        addValue(part, "Weapons Use Amo", "0");
        addValue(part, "LastDischargePosX", number(o.muzzleForward));
        addValue(part, "LastDischargePosY", number(o.muzzleLateral));
        addValue(part, "LastDischargeDefIndex", "-1");
        addValue(part, "LastDischargeSequenceName", "");
        addValue(part, "Waiting For Discharge", "0");
        addValue(part, "Still Shooting", "0");
        // Their move: Movement Speed's Walk, Run and Crouch (0x4aa000),
        // and Team Member Move State's 0 crouching, 1 walking, 2 running,
        // 3 run to with Ctrl.
        static const char *const kSpeeds[] = {"Walk", "Run", "Crouch"};
        addValue(part, "Movement Speed", kSpeeds[std::clamp(o.move, 0, 2)]);
        addValue(part, "Overlay Model", m.headModel);
        addValue(part, "Team Member Info", m.id);
        addValue(part, "Team Member Move State", o.sprintFrom >= 0 ? "3" : o.move == 2 ? "0" : o.move == 1 ? "2" : "1");
        addValue(part, "Replacement Model", "!Unknown Model");
        addValue(part, "Old Model", "!Unknown Model");
        addValue(part, "Group Name", o.group);
        // Their selection ring, if chosen, as the program makes one:
        // listening to them, and they to it. It can't load a chosen
        // officer without one.
        if (o.chosen && rings && !off) {
            TextObject &ring = addObject(*tree, "Level Part", "CEntityAnimatedClient");
            ids.of(ring);
            addValue(ring, "Name", "Temporary Entity");
            addValue(ring, "Child List", "");
            addValue(ring, "Visible", "1");
            addValue(ring, "Collideable", "0");
            addValue(ring, "Half Height", "0");
            addValue(ring, "Full Height", "1");
            for (const char *key : {"Tries To Collide", "Has Hit Points", "Stationary"})
                addValue(ring, key, "0");
            addValue(ring, "Active", "1");
            for (const char *key : {"Is Temporarily Excluded", "Is Marked For Deletion", "Occludes Sound"})
                addValue(ring, key, "0");
            addValue(ring, "AI", "");
            array(ring, "Activity", 0);
            addValue(ring, "Category", "");
            addValue(ring, "Current Target", "");
            addValue(ring, "Targeting Point", point(0.0f, 0.0f));
            TextObject &ringBroadcaster = addObject(ring, "Broadcaster", "CBroadcaster");
            ids.of(ringBroadcaster);
            const OriginalRing &kept = rings->emplace_back(OriginalRing{m.id, ids.next(), ids.ref(ring)});
            addValue(array(ringBroadcaster, "Listener", 1), "Listener", kept.id + " (CTemporaryEntity)");
            addValue(ring, "Model", "Interface/Selection");
            addValue(ring, "Position X", number(o.x));
            addValue(ring, "Position Y", number(o.y));
            addValue(ring, "Rendering Height", "0");
            addValue(ring, "Rendering Height Float", "0");
            addValue(ring, "Cur Sequence", "Walk");
            addValue(ring, "Cur Damage", "0");
            addValue(ring, "Destroyed Action", "");
            addValue(ring, "Default Death Type", "!None");
            addValue(ring, "Show Health If Player", "1");
            for (const char *key :
                 {"Play Ratio", "Facing Angle", "Start FacingAngle", "Updates Since Relocate", "Current Frame"})
                addValue(ring, key, "0");
            addValue(ring, "Created By", ids.ref(part));
            TextObject &ringBehaviors = addObject(ring, "BehaviorStack", "CEntityBehaviorStack");
            ids.of(ringBehaviors);
            addValue(ringBehaviors, "InProcess", "0");
            addValue(ringBehaviors, "Blocking Priority", "Idle");
            array(ringBehaviors, "BehaviorList", 0);
            addValue(ring, "Has Seperate Upper Body", "0");
            array(ring, "Render Effect List", 0);
            addValue(ring, "Remote Player Model", "Interface/Remote Player Selection");
            addValue(listening, "Listener", ids.ref(ring));
            listening.fields.front().value = std::to_string(listening.items().size());
        }

        if (!off) {
            teamParts[m.id] = ids.ref(part);
            officerParts[i] = &part;
        }
        if (monitor) {
            TextObject *list = nullptr;
            for (TextField &f : monitor->fields)
                if (f.key == "Monitor List" && f.object)
                    list = f.object.get();
            if (list) {
                TextObject &item = addObject(*list, "Update Monitor Item", "CUpdateMonitorInfo");
                ids.of(item);
                addValue(item, "Update Part", ids.ref(part));
                addValue(item, "Half Width", "100");
                addValue(item, "Half Height", "100");
                if (!list->fields.empty() && list->fields.front().key == "Item Count")
                    list->fields.front().value = std::to_string(list->items().size());
            }
        }
    }

    // An instigator's part: an officer's own, an enemy's in the map.
    const auto instigatorRef = [&](int who) -> std::string {
        if (who >= 0) {
            const auto it = officerParts.find(size_t(who));
            return it == officerParts.end() ? std::string() : ids.ref(*it->second);
        }
        const int enemy = kEnemyInstigator - who;
        if (who > kEnemyInstigator || enemy < 0 || size_t(enemy) >= _enemies.size())
            return {};
        const size_t at = _enemies[size_t(enemy)].part;
        TextObject *part = _partStates[at].deleted ? nullptr : copyOf(_map.parts[at].object);
        return part ? ids.ref(*part) : std::string();
    };
    const auto partRef = [&](int part) -> std::string {
        TextObject *o = part >= 0 && size_t(part) < _map.parts.size() && !_partStates[size_t(part)].deleted
                            ? copyOf(_map.parts[size_t(part)].object)
                            : nullptr;
        return o ? ids.ref(*o) : std::string();
    };

    // What's under way, against the game's clock: the actions waiting, a
    // series' next, a touching trigger's one in it and its next repeat.
    if (TextObject *queue = [&]() -> TextObject * {
            for (TextField &f : layer->fields)
                if (f.key == "Action Queue" && f.object)
                    return f.object.get();
            return nullptr;
        }()) {
        queue->fields.erase(std::remove_if(queue->fields.begin(), queue->fields.end(),
                                           [](const TextField &f) { return f.key == "Items"; }),
                            queue->fields.end());
        TextObject &items = array(*queue, "Items", _delayed.size());
        for (const Delayed &d : _delayed) {
            TextObject &item = addObject(items, "Item", "CActionQueueItem");
            ids.of(item);
            addValue(item, "Time To Execute", number(clock + double(d.left)));
            TextField &action = item.fields.emplace_back();
            action.key = "Action";
            if (d.action) {
                action.value = d.action->className;
                action.object = copyTextObject(*d.action);
            }
            addValue(item, "Instigator", instigatorRef(d.instigator));
            addValue(item, "TriggerPart", partRef(d.trigger));
            addValue(item, "TriggerAI", "");
            addValue(item, "TargetPart", "");
        }
    }
    for (const auto &[series, next] : _series)
        if (TextObject *copy = copyOf(series))
            setValue(*copy, "Next Action Index", std::to_string(next));
    for (const Trigger &t : _triggers) {
        TextObject *ai = copyOf(t.ai);
        if (!ai || !t.occupied || !ai->value("Touching LayerPart"))
            continue;
        setValue(*ai, "Touching LayerPart", instigatorRef(t.occupant));
        setValue(*ai, "Next Repeat Time", number(clock + double(t.repeatIn)));
    }
    // Taken out last: the copies of what's in them are written to above.
    if (tree)
        tree->fields.erase(std::remove_if(tree->fields.begin(), tree->fields.end(),
                                          [&](const TextField &f) {
                                              return std::find(gone.begin(), gone.end(), f.object.get()) != gone.end();
                                          }),
                           tree->fields.end());
    return layer;
}

} // namespace reluva::stawayteam
