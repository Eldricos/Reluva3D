// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The map's triggers: its parts' AIs that act when the team comes near,
// on a timer or when another action relays to them, and the actions they
// run (docs/engines/stawayteam/systems/maps.md). The rules are the
// program's where an address is given, else read from the maps' fields.

#include "engines/stawayteam/formats/binary_object.h"
#include "engines/stawayteam/formats/rds_script.h"
#include "engines/stawayteam/ui/button.h"
#include "engines/stawayteam/ui/layout.h"
#include "engines/stawayteam/ui/map_screen.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>

namespace reluva::stawayteam {

namespace {

// Updates a character's had where it was put before it sets off a
// touching trigger (0x417753).
constexpr int kSettled = 4;

// Near enough a part with no footprint to collide with it (inferred).
constexpr float kCollideReach = 20.0f;

std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string &s) {
    const size_t from = s.find_first_not_of(' ');
    if (from == std::string::npos)
        return {};
    return s.substr(from, s.find_last_not_of(' ') - from + 1);
}

bool flag(const TextObject *o, const char *key) {
    return o && o->integer(key).value_or(0) != 0;
}

float number(const TextObject *o, const char *key, float fallback = 0.0f) {
    return o ? float(o->number(key).value_or(fallback)) : fallback;
}

} // namespace

void MapScreen::setupTriggers() {
    _partStates.resize(_map.parts.size());
    for (size_t i = 0; i < _map.parts.size(); ++i) {
        const MapPart &p = _map.parts[i];
        _partStates[i] = {p.active, p.visible, false, p.collideable};
        if (!p.name.empty())
            _byName[lower(p.name)].push_back(i);
        for (const TextObject *ai : p.activities) {
            addTrigger(i, ai);
            addEmitter(i, ai);
        }
    }
    setupDoors();
}

void MapScreen::addTrigger(size_t part, const TextObject *ai) {
    const std::string &kind = ai->className;
    // A stasis field's CEveryTouchingOvalTriggerAI too; the doors'
    // anything-touching ones, the team's, and those set off by colliding
    // or passing through.
    static const char *const kKinds[] = {"CTouchingOvalTriggerAI",
                                         "CTouchingPolygonTriggerAI",
                                         "CRepeatTimerTriggerAI",
                                         "CRelayAI",
                                         "CEveryTouchingOvalTriggerAI",
                                         "CAnyTouchingOvalTriggerAI",
                                         "CAnyTouchingPolygonTriggerAI",
                                         "CTeamTouchingPolygonTriggerAI",
                                         "CollideTriggerAI",
                                         "CPassThroughTriggerAI"};
    if (std::none_of(std::begin(kKinds), std::end(kKinds), [&](const char *k) { return kind == k; }))
        return;
    Trigger t;
    t.part = part;
    t.ai = ai;
    t.done = flag(ai, "Was Triggered");
    t.timer = number(ai, "Seconds Till Next Execute", number(ai, "Delay Between Actions"));
    _triggers.push_back(std::move(t));
}

bool MapScreen::shown(size_t part) const {
    const PartState &s = _partStates[part];
    return s.visible && s.active && !s.deleted;
}

std::vector<size_t> MapScreen::partsNamed(const std::string &names, int trigger) const {
    std::vector<size_t> out;
    size_t at = 0;
    while (at <= names.size()) {
        const size_t comma = std::min(names.find(',', at), names.size());
        const std::string name = lower(trim(names.substr(at, comma - at)));
        at = comma + 1;
        if (name.empty())
            continue;
        if (name == "$trigger") {
            if (trigger >= 0)
                out.push_back(size_t(trigger));
            continue;
        }
        const auto it = _byName.find(name);
        if (it != _byName.end())
            out.insert(out.end(), it->second.begin(), it->second.end());
    }
    return out;
}

void MapScreen::relay(const std::string &names, int instigator) {
    // A relay that's active runs its action; once, if it says so
    // (CRelayAI's Trigger Only Once).
    for (size_t part : partsNamed(names)) {
        if (!_partStates[part].active || _partStates[part].deleted)
            continue;
        for (Trigger &t : _triggers)
            if (t.part == part && t.ai->className == "CRelayAI" && !t.done) {
                if (flag(t.ai, "Trigger Only Once"))
                    t.done = true;
                runAction(t.ai->object("Action"), instigator, int(part));
            }
    }
}

std::array<int, 4> MapScreen::gridCells(const std::string &model, float x, float y, int lift) {
    auto known = _modelBoxes.find(model);
    if (known == _modelBoxes.end()) {
        std::array<std::array<int, 4>, 3> boxes;
        boxes.fill({INT_MAX, INT_MAX, INT_MIN, INT_MIN});
        std::vector<uint8_t> bytes;
        BinaryObject object;
        if (!_data.read("Cache/Models/" + model + ".mdl16", bytes) &&
            !readBinaryObject(bytes.data(), bytes.size(), "", object))
            for (const NamedSequence &s : object.sequences) {
                if (!s.sequence || !s.sequence->sequence)
                    continue;
                const TextObject &o = s.sequence->object;
                const size_t kind = o.integer("Is Shadow").value_or(0) != 0          ? 2
                                    : o.integer("Render On Ground").value_or(0) != 0 ? 1
                                                                                     : 0;
                const std::array<int32_t, 4> &b = s.sequence->sequence->box;
                std::array<int, 4> &into = boxes[kind];
                into = {std::min(into[0], b[0]), std::min(into[1], b[1]), std::max(into[2], b[2]),
                        std::max(into[3], b[3])};
            }
        known = _modelBoxes.emplace(model, boxes).first;
    }
    // Every sequence's bounds joined, where it's drawn: lifted by its
    // Rendering Height but for those on the ground, a shadow's cast down
    // and left (0x4928bc); about where it stands, its cells, the map's
    // edges holding them (0x569c00).
    const int px = int(std::lround(x));
    const int py = int(std::lround(y));
    const std::array<std::array<int, 2>, 3> offsets = {
        std::array<int, 2>{0, -lift},
        {0, 0},
        {-int(std::lround(float(lift) * kShadowSlantX)), -int(std::lround(float(lift) * 0.5f))}};
    std::array<int, 4> box = {INT_MAX, INT_MAX, INT_MIN, INT_MIN};
    for (size_t k = 0; k < 3; ++k) {
        const std::array<int, 4> &b = known->second[k];
        if (b[0] > b[2])
            continue;
        box = {std::min(box[0], b[0] + px + offsets[k][0]), std::min(box[1], b[1] + py + offsets[k][1]),
               std::max(box[2], b[2] + px + offsets[k][0]), std::max(box[3], b[3] + py + offsets[k][1])};
    }
    if (box[0] > box[2])
        box = {px, py, px, py};
    const auto cell = [](int v, int edge) { return std::clamp(v, 0, std::max(0, edge)) >> 6; };
    return {cell(box[0], _map.width), cell(box[1], _map.height), cell(box[2], _map.width), cell(box[3], _map.height)};
}

void MapScreen::placeInGrid() {
    // Into its cells as it comes onto the map, the map's parts first, the
    // team after them; taken out and put at the end of each cell's list
    // whenever its cells change (0x569a20, 0x5698b0).
    const auto place = [&](int who, const std::array<int, 4> &cells) {
        auto it = _gridPlaces.find(who);
        if (it == _gridPlaces.end() || it->second.cells != cells)
            _gridPlaces[who] = {cells, ++_gridCount};
    };
    for (const Camera &c : _cameras) {
        const MapPart &p = _map.parts[c.part];
        place(kPartTarget - int(c.part), gridCells(p.model, p.x, p.y, p.renderingHeight));
    }
    for (size_t i = 0; i < _enemies.size(); ++i) {
        const Enemy &e = _enemies[i];
        const MapPart &p = _map.parts[e.part];
        place(kEnemyInstigator - int(i), gridCells(p.model, e.x, e.y, p.renderingHeight));
    }
    for (size_t o = 0; o < _officers.size(); ++o)
        place(int(o), gridCells(_team[_officers[o].member].bodyModel, _officers[o].x, _officers[o].y, 0));
    // A thrown thing's a part made as it's thrown, so into its cells
    // after those already there, as it flies (0x569a20).
    for (const Thrown &th : _thrown)
        place(kThrownInstigator - th.id, gridCells(th.model, th.x, th.y, int(th.z)));
}

std::array<int, 4> MapScreen::triggerCells(const Trigger &t) const {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    const MapPart &p = _map.parts[t.part];
    if (t.ai->className.find("Oval") != std::string::npos) {
        const float rx = number(t.ai, "X Radius");
        const float ry = rx * number(t.ai, "YX Ratio", 1.0f);
        float px = 0.0f;
        float py = 0.0f;
        placeOf(t.part, px, py);
        x0 = px - rx;
        x1 = px + rx;
        y0 = py - ry;
        y1 = py + ry;
    } else if (!p.polygon.empty()) {
        x0 = x1 = p.polygon[0].first;
        y0 = y1 = p.polygon[0].second;
        for (const auto &[x, y] : p.polygon) {
            x0 = std::min(x0, x);
            x1 = std::max(x1, x);
            y0 = std::min(y0, y);
            y1 = std::max(y1, y);
        }
    }
    return areaCells(x0, y0, x1, y1);
}

std::array<int, 4> MapScreen::areaCells(float x0, float y0, float x1, float y1) const {
    const auto cell = [](float v, int edge) { return std::clamp(int(v), 0, std::max(0, edge)) >> 6; };
    return {cell(x0, _map.width), cell(y0, _map.height), cell(x1, _map.width), cell(y1, _map.height)};
}

std::array<uint64_t, 3> MapScreen::foundAt(int who, const std::array<int, 4> &area) const {
    // The search goes down the area's rows, along each, and through each
    // cell's list in order, each part found once (0x569f00).
    const auto it = _gridPlaces.find(who);
    if (it == _gridPlaces.end())
        return {uint64_t(area[1]), uint64_t(area[0]), UINT64_MAX};
    const std::array<int, 4> &c = it->second.cells;
    return {uint64_t(std::max(area[1], c[1])), uint64_t(std::max(area[0], c[0])), it->second.since};
}

void MapScreen::updateTriggers(float seconds) {
    placeInGrid();
    // Each update an active character's had where it is (0x4965a4).
    for (Officer &o : _officers)
        if (o.present)
            o.settled = std::min(o.settled + 1, kSettled);
    for (Enemy &e : _enemies)
        if (_partStates[e.part].active)
            e.settled = std::min(e.settled + 1, kSettled);
    for (size_t k = 0; k < _triggers.size(); ++k) {
        Trigger &t = _triggers[k];
        const PartState &state = _partStates[t.part];
        if (t.done || !state.active || state.deleted)
            continue;
        const TextObject *ai = t.ai;
        if (ai->className == "CRepeatTimerTriggerAI") {
            // Every Delay Between Actions, give or take Plus or Minus.
            t.timer -= seconds;
            if (t.timer <= 0.0f) {
                _random = _random * 1103515245u + 12345u;
                const float spread = number(ai, "Plus or Minus");
                const float r = float((_random >> 16) & 0x7fff) / 32767.0f * 2.0f - 1.0f;
                t.timer = std::max(0.05f, number(ai, "Delay Between Actions") + spread * r);
                runAction(ai->object("Action"), -1, int(t.part));
            }
            continue;
        }
        // Before the team beams in, the map's own characters still set
        // them off: Mission 15's dying Borg walks into its pain.
        if (ai->className == "CRelayAI")
            continue;
        if (updateOtherTrigger(t, seconds))
            continue;
        // A touching trigger (0x417670) has one in it at a time: of those it
        // answers to in its oval or polygon, the last the grid's search
        // finds (0x4162f0, 0x417840, 0x41770b), a thrown thing among them.
        // Its Enter Action as it goes from
        // empty to someone, them its instigator, unless they were put
        // there fewer than 4 updates ago (a character's Updates Since
        // Relocate, 0x417753): then it holds them without one, as at a
        // map's start. Its Exit Action as it empties, the one it held its
        // instigator; its Repeat Action as someone's first in and every
        // Repeat Every after while anyone is, the one it now holds its
        // instigator.
        // Whom it answers to (0x417f10): one named its Triggered By Name in
        // full, any case; else, with Trigge Must Have HP, none with no
        // health left; then Anything, the Players and the Enemies by their
        // categories. A Triggered by list (a stasis field's "Enemy,Player,
        // Team Member") names its kinds.
        const std::string byName = lower(readText(ai, "Triggered By Name"));
        const std::string byList = readText(ai, "Triggered by");
        const bool mustLive = flag(ai, "Trigge Must Have HP");
        const bool byPlayers = flag(ai, "Triggered By Players") || flag(ai, "Triggered By Anything") ||
                               inCategory(byList, "Player,Team Member");
        const bool byEnemies = flag(ai, "Triggered By Enemies") || inCategory(byList, "Enemy");
        bool found = false;
        int who = -1;
        bool settled = true;
        const std::array<int, 4> area = triggerCells(t);
        std::array<uint64_t, 3> last{};
        const auto take = [&](int each, bool isSettled) {
            const std::array<uint64_t, 3> at = foundAt(each, area);
            if (found && at < last)
                return;
            found = true;
            who = each;
            settled = isSettled;
            last = at;
        };
        for (size_t o = 0; o < _officers.size(); ++o) {
            const Officer &each = _officers[o];
            const bool named = !byName.empty() && lower(_team[each.member].name()) == byName;
            if (_teamShown && each.present && (named || ((!mustLive || each.alive()) && byPlayers)) &&
                touches(t, each.x, each.y))
                take(int(o), each.settled >= kSettled);
        }
        for (size_t i = 0; i < _enemies.size(); ++i) {
            const Enemy &e = _enemies[i];
            const MapPart &part = _map.parts[e.part];
            const bool named = !byName.empty() && lower(part.name) == byName;
            const bool kind = flag(ai, "Triggered By Anything") ||
                              (byEnemies && inCategory(part.category.empty() ? "Enemy" : part.category, "Enemy"));
            if (shown(e.part) && (named || ((!mustLive || e.alive()) && kind)) && touches(t, e.x, e.y))
                take(kEnemyInstigator - int(i), e.settled >= kSettled);
        }
        // A thrown thing too, flying or lying, for one Triggered By
        // Anything: the trigger asks for every Active entity in its shape.
        // Triggered By Projectiles isn't it: that's anything with a CShotAI
        // (0x417fb3), which the energy weapons' shots have (0x5c95d0) and a
        // thrown thing hasn't.
        if (flag(ai, "Triggered By Anything"))
            for (const Thrown &th : _thrown)
                if (touches(t, th.x, th.y))
                    take(kThrownInstigator - th.id, true);
        const bool was = t.occupied;
        const int left = t.occupant;
        t.occupied = found;
        t.occupant = found ? who : -1;
        const auto fire = [&](const char *key, int instigator) {
            const TextObject *action = ai->object(key);
            if (!action || t.done)
                return;
            if (flag(ai, "Trigger Only Once"))
                t.done = true;
            runAction(action, instigator, int(t.part));
        };
        if (was && !found) {
            fire("Exit Action", left);
        } else if (!was && found) {
            t.repeatIn = 0.0f;
            if (settled)
                fire("Enter Action", who);
        }
        if (found && number(ai, "Repeat Every") != 0.0f) {
            t.repeatIn -= seconds;
            if (t.repeatIn <= 0.0f) {
                t.repeatIn += number(ai, "Repeat Every");
                fire("Repeat Action", t.occupant);
            }
        }
        // Once done, a trigger that flips its switch turns its part off
        // (Auto-Flip Switch).
        if (t.done && flag(ai, "Auto-Flip Switch"))
            _partStates[t.part].active = false;
    }
}

bool MapScreen::touches(const Trigger &t, float x, float y) const {
    // In its oval (X Radius across, YX Ratio of that up and down) or its
    // part's polygon.
    // About where its part is now: a character's, as it walks (a
    // scientist's to be reached).
    const MapPart &p = _map.parts[t.part];
    if (t.ai->className.find("Oval") != std::string::npos) {
        const float rx = number(t.ai, "X Radius");
        const float ry = rx * number(t.ai, "YX Ratio", 1.0f);
        if (rx <= 0.0f || ry <= 0.0f)
            return false;
        float px = 0.0f;
        float py = 0.0f;
        placeOf(t.part, px, py);
        const float dx = (x - px) / rx;
        const float dy = (y - py) / ry;
        return dx * dx + dy * dy <= 1.0f;
    }
    return p.polygon.size() >= 3 && inside(p.polygon, x, y);
}

bool MapScreen::updateOtherTrigger(Trigger &t, float seconds) {
    const TextObject *ai = t.ai;
    const std::string &kind = ai->className;
    const MapPart &p = _map.parts[t.part];
    // Who's about, as instigators: the officers here, then the enemies
    // standing.
    struct Who {
        int instigator;
        float x;
        float y;
        bool enemy;
    };
    std::vector<Who> about;
    for (size_t o = 0; o < _officers.size(); ++o)
        if (_teamShown && _officers[o].present && _officers[o].alive())
            about.push_back({int(o), _officers[o].x, _officers[o].y, false});
    for (size_t i = 0; i < _enemies.size(); ++i)
        if (_enemies[i].alive() && shown(_enemies[i].part))
            about.push_back({kEnemyInstigator - int(i), _enemies[i].x, _enemies[i].y, true});
    if (kind == "CAnyTouchingOvalTriggerAI" || kind == "CAnyTouchingPolygonTriggerAI") {
        // Anything of its Triggered by list in it (0x443140): its Enter
        // Action as one comes in, after its Enter Action Delay, the first
        // the grid's search finds its instigator (0x443b60, 0x4431fb); its
        // Exit Action as the last leaves, after its Exit Action Delay, with
        // none; either replacing the one still waiting (0x443226,
        // 0x44324c). The doors': open, close.
        const std::string by = readText(ai, "Triggered by");
        const std::array<int, 4> area = triggerCells(t);
        int first = kNobody;
        std::array<uint64_t, 3> firstAt{};
        bool any = false;
        for (const Who &w : about)
            if (inCategory(by, w.enemy ? "Enemy" : "Player,Team Member") && touches(t, w.x, w.y)) {
                const std::array<uint64_t, 3> at = foundAt(w.instigator, area);
                if (!any || at < firstAt) {
                    first = w.instigator;
                    firstAt = at;
                }
                any = true;
            }
        if (any && !t.anything) {
            t.anything = true;
            t.pending = ai->object("Enter Action");
            t.countdown = number(ai, "Enter Action Delay");
            t.instigator = first;
        } else if (!any && t.anything) {
            t.anything = false;
            t.pending = ai->object("Exit Action");
            t.countdown = number(ai, "Exit Action Delay");
            t.instigator = kNobody;
        }
        if (t.pending) {
            t.countdown -= seconds;
            if (t.countdown <= 0.0f) {
                const TextObject *action = t.pending;
                t.pending = nullptr;
                runAction(action, t.instigator, int(t.part));
            }
        }
        return true;
    }
    if (kind == "CEveryTouchingOvalTriggerAI") {
        // Every Check Time (0x444578), each of its Triggered by list in its
        // oval: the Exit Action for each gone since, then the Enter Action
        // for each come in, each its instigator (0x444665, 0x44474c).
        t.timer -= seconds;
        if (t.timer > 0.0f)
            return true;
        t.timer = number(ai, "Check Time");
        const std::string by = readText(ai, "Triggered by");
        std::vector<int> now;
        for (const Who &w : about)
            if (inCategory(by, w.enemy ? "Enemy" : "Player,Team Member") && touches(t, w.x, w.y))
                now.push_back(w.instigator);
        // In the order the grid's search finds them (0x4445f7).
        const std::array<int, 4> area = triggerCells(t);
        std::stable_sort(now.begin(), now.end(), [&](int a, int b) { return foundAt(a, area) < foundAt(b, area); });
        const std::vector<int> before = t.inside;
        t.inside = now;
        for (const int who : before)
            if (std::find(now.begin(), now.end(), who) == now.end())
                runAction(ai->object("Exit Action"), who, int(t.part));
        for (const int who : now)
            if (std::find(before.begin(), before.end(), who) == before.end())
                runAction(ai->object("Enter Action"), who, int(t.part));
        return true;
    }
    if (kind == "CTeamTouchingPolygonTriggerAI") {
        // As many Active parts of the Player category touching its polygon
        // as the team has, those on the mission's other maps among them:
        // its Action, the part as its trigger, and with Trigger Only Once
        // no more (0x5ec930, the category 0x4f5ca9, the team's count
        // 0x516b10). A fallen officer stays Active (Main Players' death
        // behaviours clear only Collideable and Tries To Collide), so it
        // counts where it lies; so does a hologram of the Player category.
        size_t in = 0;
        for (const Officer &o : _officers)
            if (_teamShown && o.present && touches(t, o.x, o.y))
                ++in;
        for (size_t i = 0; i < _map.parts.size(); ++i) {
            const PartState &state = _partStates[i];
            if (!state.active || state.deleted || !inCategory(_map.parts[i].category, "Player"))
                continue;
            float x = 0.0f;
            float y = 0.0f;
            placeOf(i, x, y);
            if (touches(t, x, y))
                ++in;
        }
        if (!_officers.empty() && in == _officers.size()) {
            if (flag(ai, "Trigger Only Once"))
                t.done = true;
            runAction(ai->object("Action"), -1, int(t.part));
        }
        return true;
    }
    if (kind == "CollideTriggerAI") {
        // It acts only as a move's stopped by its part (collided).
        t.countdown = std::max(0.0f, t.countdown - seconds);
        return true;
    }
    if (kind == "CPassThroughTriggerAI") {
        // One it answers to crossing the part (its footprint, or its
        // polygon): its Action, once per coming in, not again within
        // Disallow Retrigger seconds (inferred). With Triggered By Anything,
        // a thrown thing too, the instigator (Mission 01's and 08's grenade
        // bouncers); not by Triggered By Projectiles, which asks for a
        // CShotAI (0x562f1e), as a touching trigger's does.
        t.countdown = std::max(0.0f, t.countdown - seconds);
        const bool players = flag(ai, "Triggered By Players") || flag(ai, "Triggered By Anything");
        const bool enemies = flag(ai, "Triggered By Enemies") || flag(ai, "Triggered By Anything");
        const std::vector<std::pair<float, float>> &foot = modelInfo(p.model).footprint;
        t.touchingEnemies.resize(about.size(), false);
        for (size_t k = 0; k < about.size() && !t.done; ++k) {
            const Who &w = about[k];
            if (w.enemy ? !enemies : !players)
                continue;
            bool in = false;
            if (p.polygon.size() >= 3) {
                in = inside(p.polygon, w.x, w.y);
            } else if (foot.size() >= 3) {
                std::vector<std::pair<float, float>> placed = foot;
                for (auto &[fx, fy] : placed) {
                    fx += p.x;
                    fy += p.y;
                }
                in = inside(placed, w.x, w.y);
            } else {
                in = std::hypot(w.x - p.x, w.y - p.y) <= kCollideReach;
            }
            const bool was = t.touchingEnemies[k];
            t.touchingEnemies[k] = in;
            if (!in || was || t.countdown > 0.0f)
                continue;
            t.countdown = number(ai, "Disallow Retrigger");
            if (flag(ai, "Trigger Only Once"))
                t.done = true;
            runAction(ai->object("Action"), w.instigator, int(t.part));
        }
        if (flag(ai, "Triggered By Anything") && p.polygon.size() >= 3) {
            std::vector<int> in;
            std::vector<int> entering;
            for (const Thrown &th : _thrown)
                if (inside(p.polygon, th.x, th.y)) {
                    in.push_back(th.id);
                    if (std::find(t.thrownIn.begin(), t.thrownIn.end(), th.id) == t.thrownIn.end())
                        entering.push_back(th.id);
                }
            t.thrownIn = std::move(in);
            for (const int id : entering) {
                if (t.done || t.countdown > 0.0f)
                    break;
                t.countdown = number(ai, "Disallow Retrigger");
                if (flag(ai, "Trigger Only Once"))
                    t.done = true;
                runAction(ai->object("Action"), kThrownInstigator - id, int(t.part));
            }
        }
        return true;
    }
    return false;
}

void MapScreen::collided(size_t part, int instigator, bool particle) {
    // A mover that Tries To Collide stopped by the part, or a thrown thing
    // or particle turned by it, is told to the part's AIs, its move's
    // query made to tell both (0x4effe8, 0x4efac9, 0x494a60). A
    // collide trigger answering to it (0x417f10) acts on every such stop:
    // its Action, unless it did within Disallow Retrigger seconds, for
    // anyone, when it's its Action for Failed Retrigger instead (0x412c40).
    // The team never Tries To Collide, so never sets one off.
    const bool thrown = instigator <= kThrownInstigator;
    const bool enemy = !thrown && instigator <= kEnemyInstigator;
    if (!thrown && !enemy && !particle)
        return;
    // By index: an action may give the map more triggers.
    for (size_t i = 0; i < _triggers.size(); ++i) {
        Trigger &t = _triggers[i];
        if (t.part != part || t.done || t.ai->className != "CollideTriggerAI")
            continue;
        const TextObject *ai = t.ai;
        if (!flag(ai, "Triggered By Anything") && !(enemy && flag(ai, "Triggered By Enemies")))
            continue;
        if (t.countdown > 0.0f) {
            runAction(ai->object("Action for Failed Retrigger"), instigator, int(part));
            continue;
        }
        t.countdown = number(ai, "Disallow Retrigger");
        if (flag(ai, "Trigger Only Once"))
            t.done = true;
        runAction(ai->object("Action"), instigator, int(part));
    }
}

void MapScreen::giveAI(size_t part, const TextObject *ai) {
    _map.parts[part].activities.push_back(ai);
    addTrigger(part, ai);
    // A character given an enemy's AI is one from then: Mission 02's
    // Jurai, set on the brig's scientist (inferred: as the program has
    // every character's AIs run alike).
    if (ai->className == "CBorgAI" && !_map.parts[part].model.empty() && !_enemyOfPart.contains(part)) {
        addEnemy(part, ai);
        armEnemy(_enemies.back());
        _enemies.back().unheld = !_scripts.empty() && _scripts.front().holdsActors;
    }
    // A temporary task playing a sequence once plays it, held at its end
    // (a hostage laid out, "dead"; inferred).
    if (ai->className != "CTemporaryTaskAI")
        return;
    const TextObject *activity = ai->object("Temporary AI");
    const TextObject *queue = activity ? activity->object("Behavior Queue") : nullptr;
    const TextObject *list = queue ? queue->object("Behavior") : nullptr;
    for (const TextField *b : list ? list->items() : std::vector<const TextField *>{})
        if (b->object && b->object->className == "CEntityBehaviorPlaySequenceOnce")
            playSequence(part, readText(b->object.get(), "Sequence"), readText(b->object.get(), "Done Sequence"),
                         nullptr, -1);
}

void MapScreen::runAction(const TextObject *action, int instigator, int trigger) {
    if (!action || runMissionAction(action, instigator) || runEnemyAction(action, instigator, trigger) ||
        runGadgetAction(action, instigator, trigger) || runTeamAction(action, instigator, trigger))
        return;
    const std::string &kind = action->className;
    const auto targets = [&](const char *key) {
        const std::string names = readText(action, key);
        // An officer taken off the team is their stand-in.
        if (lower(trim(names)) == "$instigator") {
            const int who = _hasTouched ? _touched : instigator;
            if (who >= 0 && size_t(who) < _officers.size() && _officers[size_t(who)].standIn >= 0)
                return std::vector<size_t>{size_t(_officers[size_t(who)].standIn)};
            // A part a radius's action reaches is its own instigator.
            if (_hasTouched && _touched == kNobody && trigger >= 0)
                return std::vector<size_t>{size_t(trigger)};
        }
        std::vector<size_t> parts = partsNamed(names, trigger);
        return parts;
    };
    if (kind == "CMultipleActionsAction") {
        if (const TextObject *actions = action->object("Action"))
            for (const TextField *item : actions->items())
                runAction(item->object.get(), instigator, trigger);
    } else if (kind == "CRandomAction") {
        // One of its actions, by chance.
        if (const TextObject *actions = action->object("Action")) {
            const auto items = actions->items();
            if (!items.empty()) {
                _random = _random * 1103515245u + 12345u;
                runAction(items[(_random >> 16) % items.size()]->object.get(), instigator, trigger);
            }
        }
    } else if (kind == "CSeriesAction" || kind == "CShuffledSeriesAction") {
        // The next of its actions each time, from the first again after the
        // last (When Done's Loop; others stop).
        if (const TextObject *actions = action->object("Action")) {
            const auto items = actions->items();
            size_t &next = _series[action];
            if (next >= items.size() && lower(readText(action, "When Done")) == "loop")
                next = 0;
            if (next < items.size())
                runAction(items[next++]->object.get(), instigator, trigger);
        }
    } else if (kind == "CDelayAction") {
        _delayed.push_back(
            {float(action->number("Delay").value_or(0.0)), action->object("Next Action"), instigator, trigger});
    } else if (kind == "CInfoDialogAction") {
        showDialog(readText(action, "Script"), readText(action, "Line"), readText(action, "Who is speaking"));
    } else if (kind == "CPlayItemInfoSoundAction" || kind == "CPlayClassFailSoundAction" ||
               kind == "CPlayGenericFailSoundAction") {
        // What an officer says of an item, `Info/<Item>` (0x481460); or as
        // they can't do what's asked, one of their lines for the `Class`
        // it needs, else one of their Generic ones (0x481370, 0x481300).
        // The way the program shows "You need a%s %s Officer to do use
        // that." (0x481227) is never taken: it needs no lines at all.
        const int who = whoNamed(trim(readText(action, "Who to Play")), instigator, trigger);
        if (who >= 0 && size_t(who) < _officers.size()) {
            const size_t officer = size_t(who);
            if (kind == "CPlayItemInfoSoundAction") {
                const std::string item = readText(action, "Item");
                const std::string want = normalizeArchiveName(item + ".ogg");
                for (const std::string &file : ownLines(officer, "Info"))
                    if (normalizeArchiveName(file).ends_with("/" + want)) {
                        tellChooser(officer, file, item);
                        break;
                    }
            } else {
                std::string set = kind == "CPlayClassFailSoundAction" ? trim(readText(action, "Class")) : "";
                std::string file = set.empty() ? "" : pickOwnLine(officer, "Fail/" + set);
                if (file.empty()) {
                    set = "Generic";
                    file = pickOwnLine(officer, "Fail/Generic");
                }
                // Written, the line's "<set> <its file's name>" (0x48111d).
                std::string stem = file.substr(file.rfind('/') + 1);
                stem.resize(std::min(stem.size(), stem.find('.')));
                tellChooser(officer, file, set + " " + stem);
            }
        }
    } else if (kind == "CCharacterDialogAction") {
        // Said by its Target, an officer: their own wording of the line,
        // from the script named after them, and their own recording of it;
        // else the action's own line, with their head (0x4df8e0); for
        // anyone else, the action's line with no head.
        const int who = whoNamed(trim(readText(action, "Target")), instigator, trigger);
        const std::string line = readText(action, "Line");
        if (who >= 0 && size_t(who) < _officers.size()) {
            const TeamMember &officer = _team[_officers[size_t(who)].member];
            std::vector<uint8_t> bytes;
            if (!_data.read("Levels/" + officer.name() + ".RDS", bytes) &&
                readRdsScript(std::string(bytes.begin(), bytes.end())).find(line))
                showDialog(officer.name(), line, officer.headIcon, officer.name());
            else
                showDialog(readText(action, "Script"), line, officer.headIcon);
        } else {
            showDialog(readText(action, "Script"), line, {});
        }
    } else if (kind == "CTricorderDialogAction") {
        // On the instigator's tricorder panel, typed out, or every
        // officer's for another instigator (0x5f13e0).
        const std::string text = describe(readText(action, "Script"), readText(action, "Line"));
        for (size_t i = 0; i < _officers.size(); ++i)
            if (instigator < 0 || size_t(instigator) >= _officers.size() || size_t(instigator) == i) {
                _officers[i].scanText = text;
                _officers[i].scanTyped = 0.0f;
            }
    } else if (kind == "CTriggerRelayAction") {
        relay(readText(action, "Relay Name"), instigator);
    } else if (kind == "CActivateAction") {
        for (size_t part : targets("Target Name"))
            _partStates[part].active = true;
    } else if (kind == "CDeactivateAction") {
        for (size_t part : targets("Target Name"))
            _partStates[part].active = false;
    } else if (kind == "CMakeVisibleAction") {
        const bool visible = flag(action, "Make Visible");
        const std::string who = lower(readText(action, "Who to modify"));
        if (who == "$instigator") {
            if (instigator < 0)
                _teamShown = visible;
        } else {
            for (size_t part : targets("Who to modify"))
                _partStates[part].visible = visible;
        }
    } else if (kind == "CAddAIAction") {
        // Its AI given to its Target Name: a process to go through, a
        // trigger, a point of interest on the minimap. One given an officer
        // on the team is kept for their stand-in, should they leave it.
        if (const TextObject *ai = action->object("AI")) {
            if (lower(trim(readText(action, "Target Name"))) == "$instigator") {
                const int who = _hasTouched ? _touched : instigator;
                if (who >= 0 && size_t(who) < _officers.size() && _officers[size_t(who)].standIn < 0) {
                    _officers[size_t(who)].addedAIs.push_back(ai);
                    return;
                }
            }
            for (size_t part : targets("Target Name"))
                giveAI(part, ai);
        }
    } else if (kind == "CPlayAnimationAction") {
        // Its Animation once, then its End Sequence Name (a hostage's
        // getup; inferred).
        const std::string then =
            readText(action, "When Done") == "Set Sequence" ? readText(action, "End Sequence Name") : std::string();
        for (size_t part : targets("Target Name"))
            playSequence(part, readText(action, "Animation"), then.empty() ? _map.parts[part].sequence : then, nullptr,
                         -1);
    } else if (kind == "CUseInventoryItemAction") {
        // One of its item used up by whoever's doing it (a hypospray).
        if (instigator >= 0 && size_t(instigator) < _officers.size())
            for (Officer::Held &h : _officers[size_t(instigator)].items)
                if (h.name == readText(action, "Inventory Item Definition") && h.count > 0) {
                    h.count = std::max(0, h.count - int(action->integer("Count").value_or(1)));
                    break;
                }
    } else if (kind == "CPainAction") {
        // Its Sound, and its Target hurt by its Hit Points of its Damage
        // Type, for the instigator, by the character's own hurt (0x4cc4d0,
        // its vtable's +0x174): an officer as by a weapon (inferred).
        if (_mixer)
            if (auto sound = gameSound(_data, readText(action, "Sound")))
                _mixer->play(sound, audio::SoundType::kEffects);
        ItemDefinition pain;
        pain.weaponDamage = number(action, "Hit Points");
        pain.damageType = readText(action, "Damage Type");
        const std::string names = readText(action, "Target");
        const int who = whoNamed(names, instigator, trigger);
        if (who >= 0 && size_t(who) < _officers.size()) {
            hurtOfficer(size_t(who), pain, false);
        } else if (lower(trim(names)) == "$instigator") {
            if (who <= kEnemyInstigator && size_t(kEnemyInstigator - who) < _enemies.size())
                hurtEnemy(size_t(kEnemyInstigator - who), pain, instigator, false);
        } else {
            for (size_t part : targets("Target")) {
                if (const auto e = _enemyOfPart.find(part); e != _enemyOfPart.end())
                    hurtEnemy(e->second, pain, instigator, false);
                else
                    hurtCharacter(part, pain.weaponDamage, instigator);
            }
        }
    } else if (kind == "CRemoveAIAction") {
        // Its AI, a class's name, taken from its Target Name: a trigger
        // stops (inferred: all of that class).
        const std::string ai = readText(action, "AI");
        for (size_t part : targets("Target Name")) {
            std::erase_if(_map.parts[part].activities, [&](const TextObject *a) { return a->className == ai; });
            // Without its CBorgAI a character stands, doing nothing of
            // itself (Ivan Verov's, Mission 18's wardens' before they
            // join).
            if (const auto e = _enemyOfPart.find(part); e != _enemyOfPart.end() && ai == "CBorgAI") {
                Enemy &gone = _enemies[e->second];
                gone.aiRemoved = true;
                gone.target = -1;
                gone.walking = false;
                gone.running = false;
            }
            for (Trigger &tr : _triggers)
                if (tr.part == part && tr.ai->className == ai)
                    tr.done = true;
        }
    } else if (kind == "CSetCollidableAction") {
        for (size_t part : targets("Target Name"))
            _partStates[part].collideable = flag(action, "Collidable");
    } else if (kind == "CSendMessageAction") {
        // To a particle system, Particle System On or Off, in any case
        // (0x5244b0). To a part's sequence, Start Animation plays it again
        // and Stop Animation lets it run to the end of the time through
        // and stop there (0x4a5570, 0x4a5534).
        const std::string message = lower(trim(readText(action, "Message")));
        if (message == "particle system on" || message == "particle system off")
            for (size_t part : targets("Target"))
                turnEmitters(part, message == "particle system on");
        for (size_t part :
             message == "stop animation" || message == "start animation" ? targets("Target") : std::vector<size_t>{}) {
            if (message == "start animation") {
                _stoppedAt.erase(part);
                continue;
            }
            const MapPart &p = _map.parts[part];
            const Animation &a = animation(p.model, p.sequence.empty() ? "Idle" : p.sequence);
            const int per = a.perDirection();
            if (per <= 0 || _stoppedAt.count(part))
                continue;
            const int frame = int(double(_last) * double(a.fps) / 1000.0) % 100000;
            _stoppedAt[part] = (frame / per + 1) * per - 1;
        }
    } else if (kind == "CCreateCustomEntityAction") {
        float x = 0.0f;
        float y = 0.0f;
        const TextField *entity = action->field("Entity");
        if (entity && placeNamed(readText(action, "New Location"), instigator, trigger, x, y))
            spawnEntity(*entity, x, y, instigator);
    } else if (kind == "CDeleteAction") {
        for (size_t part : targets("Target Name"))
            _partStates[part].deleted = true;
    } else if (kind == "CDestroyAction") {
        for (size_t part : targets("Target"))
            _partStates[part].deleted = true;
    } else if (kind == "CPlaySoundAction") {
        // The enemies' speech and the voice-overs only while the options
        // play voice-overs (0x4c9140).
        const std::string name = readText(action, "Sound");
        const auto under = [&](std::string_view folder) {
            return name.size() >= folder.size() &&
                   std::equal(folder.begin(), folder.end(), name.begin(),
                              [](char a, char b) { return std::tolower(a) == std::tolower(b); });
        };
        const bool voice = under("ENEMIES/") || under("Voice Overs/");
        if (_mixer && (!voice || (_options.playVoiceovers && !_following)))
            if (auto sound = gameSound(_data, name))
                _mixer->play(sound, audio::SoundType::kEffects);
        if (voice)
            spoke(name, false);
    } else if (kind == "COrAction") {
        if (const TextObject *actions = action->object("Action"))
            for (const TextField *item : actions->items())
                runAction(item->object.get(), instigator, trigger);
    } else if (kind == "CSucceedAction") {
        runAction(action->object("Action"), instigator, trigger);
    } else if (kind == "CExecuteActionOnTeamAction") {
        // Its Action once for each on the team, each its $Instigator
        // (0x57b150).
        const bool touched = _hasTouched;
        _hasTouched = false;
        for (size_t i = 0; i < _officers.size(); ++i)
            if (_officers[i].present)
                runAction(action->object("Action"), int(i), trigger);
        _hasTouched = touched;
    } else if (kind == "CExecuteActionOnTarget") {
        // Its Action for its Target, as its $Instigator (0x43f450, 0x410ee0).
        const int who = whoNamed(readText(action, "Target"), instigator, trigger);
        const bool touched = _hasTouched;
        _hasTouched = false;
        if (who != kNobody)
            runAction(action->object("Action"), who, trigger);
        else
            for (size_t part : targets("Target"))
                runAction(action->object("Action"), kNobody, int(part));
        _hasTouched = touched;
    } else if (kind == "CCloneAction") {
        // A copy of its Source Name, named New Name, at each place its New
        // Location names (0x4c5050, 0x410ee0).
        const std::vector<size_t> sources = partsNamed(readText(action, "Source Name"), trigger);
        const std::string where = readText(action, "New Location");
        std::vector<std::pair<float, float>> places;
        const std::string whereKey = lower(trim(where));
        float x = 0.0f;
        float y = 0.0f;
        if (whereKey == "$instigator" || whereKey == "$trigger") {
            if (placeNamed(where, instigator, trigger, x, y))
                places.emplace_back(x, y);
        } else {
            for (size_t part : partsNamed(where, trigger)) {
                placeOf(part, x, y);
                places.emplace_back(x, y);
            }
        }
        if (!sources.empty())
            for (const auto &[px, py] : places)
                clonePart(sources.front(), readText(action, "New Name"), px, py, instigator);
    } else if (kind == "CConditionalAction") {
        const bool succeeded = checkAction(action->object("Try Action"), instigator, trigger);
        runAction(action->object(succeeded ? "Succeed Action" : "Fail Action"), instigator, trigger);
    } else if (kind == "CAddEffectToTeam") {
        // The team's warp: its sound, and the transporter's sparkle over
        // them through its Warp Time; with Warp In they beam in, without it
        // out, fading only with Fade In (0x583a00).
        const TextObject *behavior = action->object("Warp Behavior");
        _warpTime = behavior ? float(behavior->number("Warp Time").value_or(1.75)) : 1.75f;
        _warpLeft = _warpTime;
        _warpEffect = behavior ? readText(behavior->object("Warp Effect"), "Warp Effect") : std::string();
        _warpFadeIn = behavior && behavior->number("Fade In").value_or(0.0) != 0.0;
        _warpIn = behavior && behavior->number("Warp In").value_or(0.0) != 0.0;
        _teamShown = true;
        if (_mixer)
            if (auto sound = gameSound(_data, readText(action, "Warp Sound")))
                _mixer->play(sound, audio::SoundType::kEffects);
    } else if (kind == "CAddBanterAction") {
        // Its Screen Play, if every Required Actor has one of their names on
        // the team; else nothing (0x4474c0). It needs no instigator.
        const TextObject *play = action->object("Screen Play");
        if (play && playable(*play))
            queueScreenPlay(play, nullptr);
    } else if (kind == "CDoRandomBanter") {
        // By its Percent Chance, the next of Rules.txt's banters
        // (0x581e20).
        _random = _random * 1103515245u + 12345u;
        if (float((_random >> 16) % 100) < float(action->number("Percent Chance").value_or(0.0)))
            if (const TextObject *play = nextBanter())
                queueScreenPlay(play, nullptr);
    } else if (kind == "CAddCameraScriptAction") {
        // In the slot a screenplay plays in: one playing ends (0x5c3830).
        if (_screenPlay.play)
            endScreenPlay();
        if (const TextObject *manager = action->object("Script")) {
            // Its steps' actions are run as its own was: Mission 02's brig
            // scene has the officer who hacked the console speak.
            auto more = readCameraScripts(*manager);
            for (CameraScript &step : more) {
                step.instigator = instigator;
                step.trigger = trigger;
            }
            _scripts.insert(_scripts.end(), more.begin(), more.end());
        }
    }
    // The rest (the AIs' messages and tasks, objectives, items) aren't there
    // yet.
}

} // namespace reluva::stawayteam
