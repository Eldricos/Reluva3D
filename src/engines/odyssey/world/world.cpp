// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/world/world.h"

#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/world/animations.h"

#include "common/maths.h"
#include "common/text.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace reluva::odyssey {

namespace {

// Rounds of settling after which something is taken to loop: code that
// holds itself again at once, say.
constexpr int kSettleRounds = 10'000;

// The field of an object's user-defined script, by its kind (objects.md).
const char *userDefinedField(ObjectKind kind) {
    switch (kind) {
    case ObjectKind::kModule:
        return "Mod_OnUsrDefined";
    case ObjectKind::kCreature:
    case ObjectKind::kTrigger:
        return "ScriptUserDefine";
    default:
        return "OnUserDefined";
    }
}

} // namespace

std::string describe(const GameObject *o) {
    if (!o)
        return "nothing";
    char id[16];
    std::snprintf(id, sizeof id, "%u", unsigned(o->info.id));
    return std::string(objectKindName(o->info.kind)) + " " + (o->info.tag.empty() ? "\"\"" : o->info.tag) + " (" + id +
           ")";
}

bool Location::equals(const EngineValue &other) const {
    const auto *l = dynamic_cast<const Location *>(&other);
    return l && l->position == position && l->facing == facing && l->area == area;
}

bool ScriptEffect::equals(const EngineValue &other) const {
    const auto *e = dynamic_cast<const ScriptEffect *>(&other);
    return e && e->kind == kind && e->amount == amount;
}

bool ScriptEvent::equals(const EngineValue &other) const {
    const auto *e = dynamic_cast<const ScriptEvent *>(&other);
    return e && e->number == number;
}

int32_t World::global(const std::string &name) const {
    const auto it = _globals.find(text::toLower(name));
    return it == _globals.end() ? 0 : it->second;
}

void World::setGlobals(const TwoDA &catalogue) {
    _globals.clear();
    for (size_t r = 0; r < catalogue.rows(); ++r) {
        const std::string_view type = catalogue.cell(r, "type");
        if (type == "Boolean" || type == "Number")
            _globals[text::toLower(catalogue.cell(r, "name"))] = 0;
    }
}

void World::load(const ModuleObjects &objects) {
    _objects.clear();
    _held.clear();
    _sent.clear();
    _player = kInvalidObject;
    // The members are objects of the module's; restore() makes them again.
    // The player leads in the next (guessed: whether a member leading
    // stays so isn't traced).
    _party.clear();
    _leader = kInvalidObject;
    _partySelection.reset();
    _tutorials.clear();
    _doorChanges.clear();
    _nextItem.clear();
    _turned.clear();
    _fade = {};
    _films.clear();
    _returnOffer = {};
    _feedback.clear();
    for (const WorldObject &w : objects.objects()) {
        auto o = std::make_unique<GameObject>();
        o->info = w;
        o->open = w.openState;
        _objects.push_back(std::move(o));
    }
    _own = _objects.size();
    _module = objects.module().id;
    _area = objects.area().id;
}

ObjectId World::addPlayer(const std::array<float, 3> &position, const std::array<float, 3> &facing) {
    auto o = std::make_unique<GameObject>();
    o->info.kind = ObjectKind::kCreature;
    o->info.id = ObjectId(ModuleObjects::kFirstId + _objects.size());
    o->info.position = position;
    o->info.orientation = facing;
    _player = o->info.id;
    _objects.push_back(std::move(o));
    return _player;
}

// Level 1 as the game starts (inferred: the first level-up comes with
// the Endar Spire's first experience); human, RACIAL_TYPE_HUMAN, as every
// portrait character creation offers is; of repute.2da's first faction,
// labelled Player.
void World::describePlayer(int classRow, std::vector<int> skills, int gender) {
    if (GameObject *p = find(_player)) {
        p->info.classes = {{classRow, 1}};
        p->info.gender = gender;
        p->info.race = 6;
        p->info.faction = 0;
        p->info.skills = std::move(skills);
    }
}

// An item no longer where it was, taken or moved some other way, is gone.
GameObject *World::find(ObjectId id) {
    if (id < ModuleObjects::kFirstId || id - ModuleObjects::kFirstId >= _objects.size())
        return nullptr;
    GameObject *o = _objects[id - ModuleObjects::kFirstId].get();
    if (o->destroyed || (o->info.kind == ObjectKind::kItem && !held(*o)))
        return nullptr;
    return o;
}

// The party's items are the player's (inferred: the party shares one
// inventory, and the scripts ask the first PC's).
std::vector<std::string> *World::carried(ObjectId holder) {
    if (holder == _player && holder != kInvalidObject)
        return &_inventory;
    GameObject *o = find(holder);
    if (!o || (o->info.kind != ObjectKind::kCreature && o->info.kind != ObjectKind::kPlaceable &&
               o->info.kind != ObjectKind::kStore))
        return nullptr;
    return &o->info.items;
}

std::map<int, std::string> *World::worn(ObjectId holder) {
    if (holder == _player && holder != kInvalidObject)
        return &_equipped;
    GameObject *o = find(holder);
    return o && o->info.kind == ObjectKind::kCreature ? &o->info.equipped : nullptr;
}

bool World::held(const GameObject &item) {
    if (item.slot >= 0) {
        const std::map<int, std::string> *w = worn(item.holder);
        const auto it = w ? w->find(item.slot) : std::map<int, std::string>::const_iterator();
        return w && it != w->end() && it->second == item.info.blueprint;
    }
    const std::vector<std::string> *c = carried(item.holder);
    return c && std::find(c->begin(), c->end(), item.info.blueprint) != c->end();
}

// One object for each item where it's held: two alike carried by the same
// holder are one (guessed: the program's are each their own).
ObjectId World::item(ObjectId holder, int slot, const std::string &resref) {
    for (size_t i = _own; i < _objects.size(); ++i) {
        const GameObject &o = *_objects[i];
        if (o.info.kind == ObjectKind::kItem && !o.destroyed && o.holder == holder && o.slot == slot &&
            o.info.blueprint == resref)
            return o.info.id;
    }
    auto o = std::make_unique<GameObject>();
    o->info.kind = ObjectKind::kItem;
    o->info.id = ObjectId(ModuleObjects::kFirstId + _objects.size());
    o->info.blueprint = resref;
    o->info.tag = itemTag(resref);
    o->holder = holder;
    o->slot = slot;
    const ObjectId id = o->info.id;
    _objects.push_back(std::move(o));
    return id;
}

// An item whose UTI can't be read is tagged by its resref (guessed).
const std::string &World::itemTag(const std::string &resref) {
    const auto known = _itemTags.find(resref);
    if (known != _itemTags.end())
        return known->second;
    GFF uti;
    std::string tag = resref;
    if (_blueprints && _blueprints(resref, resourceTypeOf("uti"), uti))
        tag = uti.root().getString("Tag");
    return _itemTags.emplace(resref, std::move(tag)).first->second;
}

std::optional<World::PartySelection> World::takePartySelection() {
    std::optional<PartySelection> out = std::move(_partySelection);
    _partySelection.reset();
    return out;
}

std::vector<int> World::takeTutorials() {
    std::vector<int> out = std::move(_tutorials);
    _tutorials.clear();
    return out;
}

bool World::available(int npc) const {
    return npc >= 0 && npc < kNPCs && !_available[size_t(npc)].empty();
}

// A metre behind the player, the way they face (guessed: where the program
// puts a member it spawns isn't traced).
ObjectId World::addPartyMember(int npc) {
    for (const auto &[n, id] : _party)
        if (n == npc)
            return id;
    const GameObject *player = find(_player);
    GFF utc;
    if (!available(npc) || !player)
        return kInvalidObject;
    if (const GFF *kept = availableBlueprint(npc))
        utc = *kept;
    else if (!_blueprints || !_blueprints(_available[size_t(npc)], resourceTypeOf("utc"), utc))
        return kInvalidObject;
    auto o = std::make_unique<GameObject>();
    o->info = creatureOf(utc, _available[size_t(npc)]);
    o->info.id = ObjectId(ModuleObjects::kFirstId + _objects.size());
    const std::array<float, 3> &f = player->info.orientation;
    const float r = std::sqrt(f[0] * f[0] + f[1] * f[1]);
    const std::array<float, 3> &at = player->info.position;
    o->info.position = r > 0 ? std::array<float, 3>{at[0] - f[0] / r, at[1] - f[1] / r, at[2]} : at;
    o->info.orientation = player->info.orientation;
    const ObjectId id = o->info.id;
    _objects.push_back(std::move(o));
    _party.emplace_back(npc, id);
    _log.push_back("party: " + _available[size_t(npc)] + " joins (" + std::to_string(id) + ")");
    return id;
}

// Once for all those taken (guessed: the program's disturbing isn't traced).
size_t World::takeItems(ObjectId container) {
    GameObject *c = find(container);
    if (!c || c->info.items.empty())
        return 0;
    const size_t taken = c->info.items.size();
    _inventory.insert(_inventory.end(), c->info.items.begin(), c->info.items.end());
    for (const std::string &item : c->info.items)
        _feedback.push_back({50, item});
    c->info.items.clear();
    _log.push_back("items: " + std::to_string(taken) + " taken from " + c->info.tag);
    runScript(c->info.script("OnInvDisturbed"), container, _player);
    return taken;
}

bool World::equip(int slot, size_t index) {
    if (index >= _inventory.size())
        return false;
    const std::string item = _inventory[index];
    _inventory.erase(_inventory.begin() + std::ptrdiff_t(index));
    if (const auto worn = _equipped.find(slot); worn != _equipped.end())
        _inventory.push_back(worn->second);
    _equipped[slot] = item;
    _log.push_back("items: " + item + " equipped in slot " + std::to_string(slot));
    return true;
}

World::Kept World::kept() const {
    Kept k;
    k.globals = _globals;
    k.available = _available;
    k.templates = _templates;
    k.inventory = _inventory;
    k.equipped = _equipped;
    k.tutorialsEnabled = _tutorialsEnabled;
    for (const auto &[npc, id] : _party)
        k.party.push_back(npc);
    return k;
}

void World::restore(const Kept &kept) {
    for (const auto &[name, value] : kept.globals)
        _globals[name] = value;
    _available = kept.available;
    _templates = kept.templates;
    _inventory = kept.inventory;
    _equipped = kept.equipped;
    _tutorialsEnabled = kept.tutorialsEnabled;
    for (const int npc : kept.party)
        addPartyMember(npc);
}

World::ModuleState World::moduleState() const {
    ModuleState state;
    for (size_t i = 0; i < _own && i < _objects.size(); ++i) {
        const GameObject &o = *_objects[i];
        ObjectState &k = state.objects.emplace_back();
        k.booleans = o.booleans;
        k.numbers = o.numbers;
        k.items = o.info.items;
        k.destroyed = o.destroyed;
        k.open = o.open;
        k.locked = o.info.locked;
    }
    return state;
}

void World::restoreModule(const ModuleState &state) {
    for (size_t i = 0; i < _own && i < _objects.size() && i < state.objects.size(); ++i) {
        GameObject &o = *_objects[i];
        const ObjectState &k = state.objects[i];
        o.booleans = k.booleans;
        o.numbers = k.numbers;
        o.info.items = k.items;
        o.destroyed = k.destroyed;
        o.open = k.open;
        o.info.locked = k.locked;
    }
}

void World::setOpen(ObjectId door, ObjectId by) {
    if (GameObject *o = find(door)) {
        o->open = true;
        o->openedBy = by;
    }
}

ObjectId World::leader() const {
    for (const auto &[npc, id] : _party)
        if (id == _leader && _leader != kInvalidObject)
            return _leader;
    return _player;
}

bool World::setLeader(int npc) {
    if (npc == -1) {
        _leader = kInvalidObject;
        return true;
    }
    for (const auto &[n, id] : _party)
        if (n == npc) {
            _leader = id;
            return true;
        }
    return false;
}

bool World::removePartyMember(int npc) {
    const auto it = std::find_if(_party.begin(), _party.end(), [&](const auto &m) { return m.first == npc; });
    if (it == _party.end())
        return false;
    _log.push_back("party: " + _available[size_t(npc)] + " leaves (" + std::to_string(it->second) + ")");
    _party.erase(it);
    return true;
}

bool World::makeAvailable(int npc, const std::string &resref) {
    if (npc < 0 || npc >= kNPCs || resref.empty())
        return false;
    _available[size_t(npc)] = resref;
    auto utc = std::make_shared<GFF>();
    _templates[size_t(npc)] =
        _blueprints && _blueprints(resref, resourceTypeOf("utc"), *utc) ? std::move(utc) : nullptr;
    return true;
}

bool World::removeAvailable(int npc) {
    if (!available(npc))
        return false;
    _available[size_t(npc)].clear();
    _templates[size_t(npc)].reset();
    return true;
}

const GFF *World::availableBlueprint(int npc) const {
    return npc >= 0 && npc < kNPCs ? _templates[size_t(npc)].get() : nullptr;
}

const std::string &World::availableTemplate(int npc) const {
    static const std::string kNone;
    return npc >= 0 && npc < kNPCs ? _available[size_t(npc)] : kNone;
}

const World::Context &World::context() const {
    static const Context kNone;
    return _contexts.empty() ? kNone : _contexts.back();
}

// A module come back to has its objects already made, so nothing spawns
// again; that its load script doesn't run again is guessed.
void World::start(bool returning) {
    _time = 0;
    if (GameObject *m = find(_module); m && !returning)
        runScript(m->info.script("Mod_OnModLoad"), _module);
    for (const auto &o : _objects)
        if (!returning && o->info.kind == ObjectKind::kCreature && o->info.id != _player)
            runScript(o->info.script("ScriptSpawn"), o->info.id);
    if (GameObject *a = find(_area))
        runScript(a->info.script("OnEnter"), _area, _player);
    if (GameObject *m = find(_module))
        runScript(m->info.script("Mod_OnClientEntr"), _module, _player);
    settle();
}

void World::advance(float seconds) {
    const double until = _time + seconds;
    while (_time < until) {
        const double tick = std::min(until, _time + kTick);
        // Held code at its own time within the tick, soonest first.
        for (;;) {
            double next = tick;
            bool any = false;
            for (const Held &h : _held)
                if (h.at > _time && h.at < next) {
                    next = h.at;
                    any = true;
                }
            if (!any)
                break;
            _time = next;
            settle();
        }
        _time = tick;
        settle();
    }
}

namespace {

// Whether (x, y) lies in the outline, its points from `origin`.
bool within(const std::vector<std::array<float, 3>> &outline, const std::array<float, 3> &origin,
            const std::array<float, 3> &p) {
    bool in = false;
    for (size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
        const float xi = origin[0] + outline[i][0];
        const float yi = origin[1] + outline[i][1];
        const float xj = origin[0] + outline[j][0];
        const float yj = origin[1] + outline[j][1];
        if ((yi > p[1]) != (yj > p[1]) && p[0] < (xj - xi) * (p[1] - yi) / (yj - yi) + xi)
            in = !in;
    }
    return in;
}

} // namespace

// The outline taken flat, whatever its points' heights (guessed: they lie
// within a metre of the floor in the Endar Spire's).
void World::face(ObjectId id, const std::array<float, 3> &direction) {
    GameObject *o = find(id);
    const float length = std::sqrt(direction[0] * direction[0] + direction[1] * direction[1]);
    if (o && length > 0)
        o->info.orientation = {direction[0] / length, direction[1] / length, 0};
}

void World::moveTo(ObjectId creature, const std::array<float, 3> &to) {
    GameObject *c = find(creature);
    if (!c)
        return;
    c->info.position = to;
    bool ran = false;
    for (const auto &o : _objects) {
        if (o->info.kind != ObjectKind::kTrigger || o->info.geometry.size() < 3)
            continue;
        std::vector<ObjectId> &inside = o->inside;
        const bool was = std::find(inside.begin(), inside.end(), creature) != inside.end();
        const bool is = within(o->info.geometry, o->info.position, to);
        if (is == was)
            continue;
        if (is)
            inside.push_back(creature);
        else
            inside.erase(std::remove(inside.begin(), inside.end(), creature), inside.end());
        ran = runScript(o->info.script(is ? "ScriptOnEnter" : "ScriptOnExit"), o->info.id, creature) || ran;
    }
    if (ran)
        settle();
}

bool World::runScript(const std::string &resref, ObjectId self, ObjectId entering, int userEvent, int scriptVar) {
    if (resref.empty())
        return false;
    std::shared_ptr<const NCSScript> &script = _scripts[text::toLower(resref)];
    if (!script)
        script = _loadScript(resref);
    if (!script) {
        _log.push_back(resref + " isn't found, for " + describe(find(self)));
        return false;
    }
    _log.push_back(resref + " as " + describe(find(self)));
    _contexts.push_back({self, entering, userEvent, scriptVar});
    const ScriptMachine::Result r = _machine.run(script, resref, self);
    _contexts.pop_back();
    if (!r.finished)
        _log.push_back("  stopped: " + r.error);
    return r.finished;
}

void World::resume(const ScriptSituation &code) {
    _log.push_back(code.name + " held, as " + describe(find(code.self)));
    _contexts.push_back({code.self});
    const ScriptMachine::Result r = _machine.resume(code);
    _contexts.pop_back();
    if (!r.finished)
        _log.push_back("  stopped: " + r.error);
}

void World::hold(ScriptSituation code, ObjectId self, float seconds) {
    code.self = self;
    _held.push_back({_time + std::max(0.0f, seconds), _heldCount++, std::move(code)});
}

// Runs what's left to do now, in rounds: the events sent, in the order
// sent; the held code due, soonest first; then each object's first action
// (guessed: the program's order of these isn't traced).
void World::settle() {
    for (int round = 0; round < kSettleRounds; ++round) {
        bool did = false;
        std::vector<Sent> sent = std::move(_sent);
        _sent.clear();
        for (const Sent &s : sent)
            if (GameObject *o = find(s.to)) {
                did = true;
                runScript(o->info.script(userDefinedField(o->info.kind)), s.to, kInvalidObject, s.number);
            }
        std::vector<Hit> hits;
        for (auto h = _hits.begin(); h != _hits.end();)
            if (h->at <= _time) {
                hits.push_back(*h);
                h = _hits.erase(h);
            } else {
                ++h;
            }
        for (const Hit &h : hits) {
            did = true;
            // ATTACK_RESULT_ 1 to 3 hit; the rest miss, are resisted or turned aside.
            if (h.result >= 1 && h.result <= 3)
                damage(h.target, h.damage);
        }
        std::stable_sort(_held.begin(), _held.end(), [](const Held &a, const Held &b) {
            return a.at < b.at || (a.at == b.at && a.order < b.order);
        });
        std::vector<Held> due;
        while (!_held.empty() && _held.front().at <= _time) {
            due.push_back(std::move(_held.front()));
            _held.erase(_held.begin());
        }
        for (const Held &h : due) {
            did = true;
            resume(h.code);
        }
        for (size_t i = 0; i < _objects.size(); ++i)
            if (!_objects[i]->actions.empty() && _objects[i]->busyUntil <= _time) {
                did = true;
                runFirstAction(*_objects[i]);
            }
        if (!did)
            return;
    }
    _log.push_back("still busy after " + std::to_string(kSettleRounds) + " rounds");
}

// ActionDoCommand's code runs at once, and a door's opening and closing
// are given to the area at once (guessed: as the doer stands by it); any
// other action, not written yet, is counted and taken a tick: so a script
// that queues an animation and then itself again, as the welding droids'
// do, goes round once a tick rather than for ever.
void World::runFirstAction(GameObject &o) {
    QueuedAction a = std::move(o.actions.front());
    o.actions.pop_front();
    if (a.code) {
        a.code->self = o.info.id;
        resume(*a.code);
        return;
    }
    const NWScriptRoutine *r = _routines.routine(a.routine);
    if (r && (runDoorAction(r->name, o, a) || runItemAction(r->name, a) || runAnimation(r->name, o, a) ||
              runMove(r->name, o, a) || runAttack(r->name, o, a) || runJump(r->name, o, a) ||
              runConversationAction(r->name, o, a)))
        return;
    ++_notWritten[r ? r->name : std::to_string(a.routine)];
    o.busyUntil = _time + kTick;
}

bool World::runDoorAction(const std::string &name, const GameObject &doer, const QueuedAction &a) {
    const bool opens = name == "ActionOpenDoor";
    if (!opens && name != "ActionCloseDoor")
        return false;
    const ObjectId id = a.arguments.empty() ? kInvalidObject : ObjectId(a.arguments[0].value.integer);
    if (GameObject *door = find(id); door && door->info.kind == ObjectKind::kDoor && door->open != opens) {
        door->open = opens;
        if (opens)
            door->openedBy = doer.info.id;
        _doorChanges.push_back({id, opens ? DoorChange::Kind::kOpen : DoorChange::Kind::kClose});
        _log.push_back(std::string("door: ") + door->info.tag + (opens ? " opened" : " closed"));
    }
    return true;
}

// The object is busy as long as it plays: a fire-and-forget one, or a loop
// for no time, for its length at its speed (guessed: once round for the
// loop); a loop for -1 a tick, playing on until another comes, as the
// comment says. One the object has no such animation for takes a tick.
bool World::runAnimation(const std::string &name, GameObject &o, const QueuedAction &a) {
    if (name != "ActionPlayAnimation")
        return false;
    const int number = a.arguments.empty() ? -1 : a.arguments[0].value.integer;
    const float speed = a.arguments.size() > 1 && a.arguments[1].value.real > 0 ? a.arguments[1].value.real : 1;
    const float duration = a.arguments.size() > 2 ? a.arguments[2].value.real : 0;
    o.busyUntil = _time + kTick;
    if (placeableAnimation(number)) {
        _animations.push_back({o.info.id, number, speed, -1});
        return true;
    }
    const float length = _animationLength ? _animationLength(o.info.id, number) : 0;
    if (!scriptAnimation(number) || length < 0)
        return true;
    float seconds = length / speed;
    if (loopingAnimation(number) && duration != 0)
        seconds = duration;
    _animations.push_back({o.info.id, number, speed, seconds});
    if (seconds > 0)
        o.busyUntil = _time + seconds;
    return true;
}

// To an object, within the range asked of it, or to a location; a forced
// move with its timeout. One to nowhere does nothing, as the comment says.
// Without the area, the creature is put there at once, short of the range
// (guessed).
bool World::runMove(const std::string &name, GameObject &o, const QueuedAction &a) {
    const bool toObject = name == "ActionMoveToObject" || name == "ActionForceMoveToObject";
    const bool toLocation = name == "ActionMoveToLocation" || name == "ActionForceMoveToLocation";
    if (!toObject && !toLocation)
        return false;
    o.busyUntil = _time + kTick;
    const auto argument = [&a](size_t i) { return i < a.arguments.size() ? &a.arguments[i].value : nullptr; };
    MoveOrder order{o.info.id};
    if (toObject) {
        const GameObject *target = argument(0) ? find(ObjectId(argument(0)->integer)) : nullptr;
        if (!target || target == &o)
            return true;
        order.to = target->info.position;
        order.range = argument(2) ? argument(2)->real : 1;
        if (name == "ActionForceMoveToObject")
            order.timeout = argument(3) ? argument(3)->real : 30;
    } else {
        const auto *l = argument(0) ? dynamic_cast<const Location *>(argument(0)->engine.get()) : nullptr;
        if (!l)
            return true;
        order.to = l->position;
        if (name == "ActionForceMoveToLocation")
            order.timeout = argument(2) ? argument(2)->real : 30;
    }
    order.run = argument(1) && argument(1)->integer != 0;
    if (o.info.kind != ObjectKind::kCreature)
        return true;
    if (!_movesShown) {
        std::array<float, 3> to = order.to;
        const float dx = o.info.position[0] - to[0];
        const float dy = o.info.position[1] - to[1];
        const float away = std::sqrt(dx * dx + dy * dy);
        if (away > order.range && away > 0) {
            to[0] += dx * order.range / away;
            to[1] += dy * order.range / away;
            moveTo(o.info.id, to);
        }
        return true;
    }
    _moves.push_back(order);
    o.moving = true;
    o.busyUntil = std::numeric_limits<double>::infinity();
    return true;
}

World::Fade World::fade() const {
    if (_time < _fade.start)
        return {_fade.before, _fade.colour};
    const float through = _fade.length > 0 ? std::min(1.0f, float(_time - _fade.start) / _fade.length) : 1;
    return {_fade.out ? through : 1 - through, _fade.colour};
}

void World::arrived(ObjectId creature) {
    if (GameObject *o = find(creature); o && o->moving) {
        o->moving = false;
        o->busyUntil = _time;
    }
}

// On its holder, whoever's queue it was in, and in any slot asked
// (guessed: the program's checks of who and where aren't traced).
ObjectId World::createCreature(const std::string &resref, const Location &at) {
    GFF utc;
    if (!_blueprints || !_blueprints(resref, resourceTypeOf("utc"), utc))
        return kInvalidObject;
    auto o = std::make_unique<GameObject>();
    o->info = creatureOf(utc, resref);
    o->info.id = ObjectId(ModuleObjects::kFirstId + _objects.size());
    o->info.position = at.position;
    const float radians = at.facing * 3.14159265f / 180;
    o->info.orientation = {maths::cos(radians), maths::sin(radians), 0};
    const ObjectId id = o->info.id;
    _log.push_back("created: " + describe(o.get()));
    _objects.push_back(std::move(o));
    _created.push_back(id);
    runScript(find(id)->info.script("ScriptSpawn"), id);
    return id;
}

// The place's facing is in degrees, as Location() takes it. The triggers
// take the one jumped as they do one walked (guessed).
void World::jump(ObjectId creature, const Location &to) {
    GameObject *o = find(creature);
    if (!o || o->info.kind != ObjectKind::kCreature)
        return;
    o->actions.clear();
    o->moving = false;
    const float radians = to.facing * 3.14159265f / 180;
    o->info.orientation = {maths::cos(radians), maths::sin(radians), 0};
    moveTo(creature, to.position);
    if (std::find(_turned.begin(), _turned.end(), creature) == _turned.end())
        _turned.push_back(creature);
    _jumped.push_back(creature);
    _log.push_back("jump: " + describe(o));
}

// ActionJumpToLocation's and ActionJumpToObject's, as their turn comes;
// to an object, where it stands and facing as it does (guessed).
bool World::runJump(const std::string &name, GameObject &o, const QueuedAction &a) {
    if (name != "ActionJumpToLocation" && name != "ActionJumpToObject")
        return false;
    o.busyUntil = _time + kTick;
    if (a.arguments.empty())
        return true;
    if (name == "ActionJumpToLocation") {
        if (const auto *l = dynamic_cast<const Location *>(a.arguments[0].value.engine.get()))
            jump(o.info.id, *l);
        return true;
    }
    if (const GameObject *target = find(ObjectId(a.arguments[0].value.integer))) {
        Location there;
        there.position = target->info.position;
        const float bearing = target->info.kind == ObjectKind::kCreature
                                  ? maths::atan2(target->info.orientation[1], target->info.orientation[0])
                                  : target->info.bearing;
        there.facing = bearing * 180 / 3.14159265f;
        jump(o.info.id, there);
    }
    return true;
}

// CutsceneAttack's, queued by 0x4f9d80 as the attacker's combat action:
// 0x4d3230 keeps the target, the animation, the result and the damage as
// an attack of the round, its blow at (0x829534 + 3000) / 2 ms. That
// global isn't traced; the blow is taken at 1.5 seconds and the round at
// 3 (guessed). The attacker turns to the target first (guessed).
bool World::runAttack(const std::string &name, GameObject &o, const QueuedAction &a) {
    if (name != "CutsceneAttack")
        return false;
    const auto argument = [&a](size_t i) { return i < a.arguments.size() ? a.arguments[i].value.integer : 0; };
    o.busyUntil = _time + 3;
    const GameObject *target = find(ObjectId(argument(0)));
    if (!target || target == &o || o.info.kind != ObjectKind::kCreature)
        return true;
    if (!_lockedTurns.contains(o.info.id)) {
        face(o.info.id,
             {target->info.position[0] - o.info.position[0], target->info.position[1] - o.info.position[1], 0});
        if (std::find(_turned.begin(), _turned.end(), o.info.id) == _turned.end())
            _turned.push_back(o.info.id);
    }
    _hits.push_back({_time + 1.5, target->info.id, argument(2), argument(3)});
    return true;
}

// The dead lie where they fell, in ANIMATION_LOOPING_DEAD's pose, and
// their OnDeath runs; one kept at one hit point by SetMinOneHP stays at
// it; the living hurt run OnDamaged, and a blow of no damage does
// nothing (guessed: the program's order and what else it does isn't
// traced).
void World::damage(ObjectId creature, int damage) {
    GameObject *o = find(creature);
    if (!o || o->info.kind != ObjectKind::kCreature || o->dead || damage <= 0)
        return;
    o->info.hitPoints -= damage;
    if (o->info.hitPoints <= 0 && o->minOneHP)
        o->info.hitPoints = 1;
    _log.push_back("damage: " + describe(o) + " takes " + std::to_string(damage) + ", " +
                   std::to_string(o->info.hitPoints) + " left");
    if (o->info.hitPoints > 0) {
        runScript(o->info.script("ScriptDamaged"), creature);
        return;
    }
    o->dead = true;
    o->actions.clear();
    constexpr int kLoopingDead = 26; // ANIMATION_LOOPING_DEAD
    _animations.push_back({creature, kLoopingDead, 1, -1});
    runScript(o->info.script("ScriptDeath"), creature);
}

bool World::runItemAction(const std::string &name, const QueuedAction &a) {
    const bool equips = name == "ActionEquipItem";
    if (!equips && name != "ActionUnequipItem")
        return false;
    GameObject *it = find(a.arguments.empty() ? kInvalidObject : ObjectId(a.arguments[0].value.integer));
    const int slot = equips && a.arguments.size() > 1 ? a.arguments[1].value.integer : -1;
    std::vector<std::string> *c = it ? carried(it->holder) : nullptr;
    std::map<int, std::string> *w = it ? worn(it->holder) : nullptr;
    if (!c || !w || (equips ? it->slot >= 0 || slot < 0 : it->slot < 0))
        return true;
    if (equips) {
        c->erase(std::find(c->begin(), c->end(), it->info.blueprint));
        if (const auto was = w->find(slot); was != w->end())
            c->push_back(was->second);
        (*w)[slot] = it->info.blueprint;
    } else {
        w->erase(it->slot);
        c->push_back(it->info.blueprint);
    }
    _log.push_back("items: " + it->info.blueprint +
                   (equips ? " equipped in slot " + std::to_string(slot) : " unequipped"));
    it->slot = slot;
    _wornChanged = _wornChanged || it->holder == _player;
    return true;
}

void World::callRoutine(ScriptCall &call) {
    const std::string &name = call.declaration ? call.declaration->name : std::to_string(call.routine);
    ++_calls[name];
    if (call.routine < _written.size() && _written[call.routine]) {
        _written[call.routine](*this, call);
        return;
    }
    if (name.starts_with("Action")) {
        // An action, queued as any is: it's counted when its turn comes.
        if (GameObject *o = find(call.self))
            o->actions.push_back({call.routine, call.arguments, std::nullopt});
        return;
    }
    ++_notWritten[name];
}

} // namespace reluva::odyssey
