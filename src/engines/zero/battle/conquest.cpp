// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/conquest.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <utility>

namespace reluva::zero {

namespace {

constexpr uint32_t kNameNumbers = 1 << 20; // well past any list of names
constexpr float kRespawnTime = 4;          // (0x4eeae0)
constexpr float kBodyTime = 10;            // the dead lie there for
constexpr float kLastStand = 20;           // without a post (0x4fdf90)
constexpr float kReserveGrace = 900;       // without reserves, before the worst begin to die
constexpr float kReserveStep = 15;         // and between one and the next
constexpr float kBleedPoint = 4;           // of the rate times seconds, for each reinforcement
constexpr float kFirstWave = 0.1f;         // (0x4fc7f6)
constexpr float kEarlyWave = 1;            // after each of the first (0x4fd030)
constexpr int kEarlyWaves = 3;
constexpr float kLethal = 1e6f;
constexpr std::array<float, kHealthTypes> kPlainScales{1, 1, 1, 1, 1};
constexpr int kNeverOut = std::numeric_limits<int>::max();

// As the settings of posts have them, by Side.
constexpr const char *kSideNames[kSides] = {"", "Alliance", "Empire", "Republic", "CIS", "Locals"};

float numberOf(const std::string &value, float otherwise) {
    return value.empty() ? otherwise : std::strtof(value.c_str(), nullptr);
}

// The second soldier near a post counts for half the first, and so on.
float speedOf(int count) {
    float speed = 0;
    for (float each = 1; count > 0; --count, each /= 2)
        speed += each;
    return speed;
}

} // namespace

CommandPost::CommandPost(const PostSetup &setup, const Battlefield &field)
    : _setup(&setup), _name(setup.name), _label(setup.value("Label")), _place(setup.place), _object(setup.object),
      _team(int(numberOf(setup.value("Team"), 0))), _captureTime(numberOf(setup.value("CaptureTime"), 10)),
      _neutralizeTime(numberOf(setup.value("NeutralizeTime"), 6)),
      _bleedValue(int(numberOf(setup.value("ValueBleed"), 100))), _capture(field.region(setup.value("CaptureRegion"))),
      _allyCount(int(numberOf(setup.value("AllyCount"), 0))) {
    if (_team < 0 || _team >= int(kTeams))
        _team = 0;
    for (size_t side = 1; side < kSides; ++side) {
        _attackValues[side] = numberOf(setup.value(std::string("Value_ATK_") + kSideNames[side]), 100);
        _defendValues[side] = numberOf(setup.value(std::string("Value_DEF_") + kSideNames[side]), 100);
    }
    if (const MapPath *path = field.path(setup.value("SpawnPath")))
        _spawns = path->nodes;
    if (const MapPath *path = field.path(setup.value("AllyPath")))
        _allySpawns = path->nodes;
}

CommandPost::CommandPost(std::shared_ptr<const PostSetup> nothing)
    : _setup(nothing.get()), _own(std::move(nothing)), _isGone(true) {
}

void CommandPost::become(const Vehicle &vehicle) {
    auto setup = std::make_shared<PostSetup>();
    setup->properties = vehicle.type().settings.properties;
    setup->file = vehicle.type().file;
    _setup = setup.get();
    _own = std::move(setup);
    _vehicle = vehicle.id();
    _isGone = false;
    _label = _setup->value("Label");
    _team = vehicle.team;
    _bleedValue = vehicle.type().bleedValue;
    for (size_t side = 1; side < kSides; ++side) {
        _attackValues[side] = numberOf(_setup->value(std::string("Value_ATK_") + kSideNames[side]), 10);
        _defendValues[side] = numberOf(_setup->value(std::string("Value_DEF_") + kSideNames[side]), 0);
    }
    follow(&vehicle);
}

void CommandPost::follow(const Vehicle *vehicle) {
    if (!vehicle || !vehicle->alive()) {
        _isGone = true;
        _vehicle = -1;
        _team = 0;
        _spawns.clear();
        return;
    }
    _place = vehicle->frame();
    _spawns.clear();
    const gfx::Mat4 frame = vehicle->frame();
    for (const auto &[at, yaw] : vehicle->type().spawns) {
        MapPath::Node node;
        node.place = gfx::transformPoint(frame, at);
        node.yaw = vehicle->yaw() + yaw;
        _spawns.push_back(node);
    }
}

float CommandPost::taken() const {
    return std::clamp(_taking / _captureTime, 0.0f, 1.0f);
}

float CommandPost::lost() const {
    return std::clamp(_losing / _neutralizeTime, 0.0f, 1.0f);
}

// (0x4f45c0)
CommandPost::Change CommandPost::update(float seconds, const std::array<int, kTeams> &near) {
    if (_own) // nobody takes a vehicle this way
        return Change::kNone;
    int sides = 0;
    int alone = 0;
    for (int team = 1; team < int(kTeams); ++team)
        if (near[size_t(team)] > 0) {
            ++sides;
            alone = team;
        }
    _contested = sides > 1;
    if (_team == 0) {
        if (sides != 1)
            return Change::kNone;
        const float by = speedOf(near[size_t(alone)]) * seconds;
        if (_taker == alone) {
            _taking += by;
        } else {
            _taking -= by;
            if (_taking <= 0) {
                _taker = alone;
                _taking = -_taking;
            }
        }
        if (_taking <= _captureTime)
            return Change::kNone;
        _team = alone;
        _taker = 0;
        _taking = 0;
        _losing = 0;
        return Change::kCaptured;
    }
    if (sides == 0 || (sides == 1 && alone == _team)) {
        const bool saved = _losing > 0 && sides > 0;
        _losing = 0;
        return saved ? Change::kSaved : Change::kNone;
    }
    const bool begins = _losing <= 0 && _contested;
    for (int team = 1; team < int(kTeams); ++team)
        if (team != _team)
            _losing += speedOf(near[size_t(team)]) * seconds;
    if (_losing < _neutralizeTime)
        return begins ? Change::kUnderAttack : Change::kNone;
    _team = 0;
    _losing = 0;
    _taking = 0;
    _taker = sides == 1 ? alone : 0;
    return Change::kLost;
}

std::optional<Bonus> bonusNamed(const std::string &name) {
    // The menus' names (0x42fea0), and the missions' where they differ (0x4f66bc).
    static const std::map<std::string, Bonus> kNames{{"regeneration", Bonus::kRegeneration},
                                                     {"sensorjam", Bonus::kSensorJam},
                                                     {"hero", Bonus::kHero},
                                                     {"reinforcements", Bonus::kReinforcements},
                                                     {"reserves", Bonus::kReinforcements},
                                                     {"sabotage", Bonus::kSabotage},
                                                     {"sneakattack", Bonus::kSneakAttack},
                                                     {"advancedtraining", Bonus::kTraining},
                                                     {"training", Bonus::kTraining}};
    const auto it = kNames.find(fs::toLower(name));
    return it == kNames.end() ? std::nullopt : std::optional(it->second);
}

void TeamSetup::bringHero() {
    if (hero.empty() || classes.empty() || classes.back().isHero)
        return;
    --classes.front().most;
    classes.push_back({.name = hero, .most = 1, .isHero = true});
}

Conquest::Conquest(Battle &battle, const Battlefield &field, const MissionSetup &setup, size_t file, uint32_t seed)
    : _battle(battle), _field(field), _setup(setup), _file(file), _random(seed), _toWave(kFirstWave) {
    for (const PostSetup &post : field.posts())
        _posts.emplace_back(post, field);
    for (const std::string &name : setup.deathRegions)
        if (const WorldRegion *region = field.region(name))
            _deathRegions.push_back(region);
    for (size_t i = 0; i < kTeams; ++i) {
        Team &team = _teams[i];
        team.setup = &setup.teams[i];
        team.reinforcements = team.setup->reinforcements;
        team.initial = team.setup->reinforcements;
        const auto &relations = team.setup->relations;
        for (size_t other = 0; other < kTeams; ++other)
            battle.setRelation(int(i), int(other), relations[other]);
        // Locals take posts for the one side they're for (0x4fd5c1).
        const bool likesFirst = relations[1] == Relation::kFriend;
        const bool likesSecond = relations[2] == Relation::kFriend;
        team.capturesFor = i <= 2 || likesFirst == likesSecond ? (i <= 2 ? int(i) : 0) : (likesFirst ? 1 : 2);
        for (int unit = 0; !team.setup->classes.empty() && unit < team.setup->units; ++unit) {
            Character character;
            character.team = int(i);
            character.names[0] = random::below(_random, kNameNumbers);
            character.names[1] = random::below(_random, kNameNumbers);
            _characters.push_back(character);
        }
    }
}

int Conquest::addMovingPost() {
    _posts.emplace_back(std::make_shared<const PostSetup>());
    return int(_posts.size()) - 1;
}

void Conquest::setMovingPost(int post, int vehicle) {
    if (const Vehicle *what = std::as_const(_battle).vehicle(vehicle))
        _posts[size_t(post)].become(*what);
}

int Conquest::addPlayer(int team) {
    for (size_t i = 0; i < _characters.size(); ++i) {
        Character &character = _characters[i];
        if (character.team == team && !character.player && character.fighter < 0) {
            character.player = true;
            character.ready = false;
            return int(i);
        }
    }
    return -1;
}

int Conquest::join(int team) {
    auto it = std::find_if(_characters.begin(), _characters.end(), [](const Character &each) { return each.gone; });
    if (it == _characters.end())
        it = _characters.emplace(_characters.end());
    *it = {};
    it->team = team;
    it->player = true;
    it->ready = false;
    return int(it - _characters.begin());
}

void Conquest::leave(int character) {
    Character &who = _characters[size_t(character)];
    if (Fighter *fighter = who.fighter < 0 ? nullptr : _battle.fighter(who.fighter)) {
        _battle.hurt(*fighter, kLethal, kPlainScales, 0, -1, {0, -1, 0});
        _whose.erase(who.fighter);
        _bodies.push_back({who.fighter, kBodyTime});
        --_teams[size_t(who.team)].living;
    }
    withdraw(character);
    who.fighter = -1;
    who.gone = true;
}

bool Conquest::isUnit(int team, int unit) const {
    const auto &classes = _teams[size_t(team)].setup->classes;
    return unit >= 0 && size_t(unit) < classes.size() && !classes[size_t(unit)].isHero;
}

// (0x4f6d50)
void Conquest::updateBonuses(float seconds) {
    constexpr float kHealed = 0.01f; // of all their health, a second
    for (const int number : {1, 2}) {
        Team &team = _teams[size_t(number)];
        if (team.setup->has(Bonus::kRegeneration))
            for (const auto &fighter : _battle.fighters())
                if (fighter->team == number && fighter->body.alive())
                    fighter->body.heal(fighter->body.type().maxHealth * kHealed * seconds);
        const bool low = team.reinforcements < team.initial / 5;
        if (team.setup->has(Bonus::kReinforcements) && !team.isReinforced && low) {
            team.reinforcements += team.initial / 10;
            team.isReinforced = true;
        }
        Team &other = _teams[size_t(3 - number)];
        if (team.setup->has(Bonus::kSneakAttack) && !std::exchange(team.hasSneaked, true))
            other.reinforcements -= other.initial / 5;
    }
}

void Conquest::changeSides(int character, int team) {
    _characters[size_t(character)].team = team;
    withdraw(character);
}

void Conquest::withdraw(int character) {
    Character &who = _characters[size_t(character)];
    who.ready = false;
    who.wave = -1;
}

void Conquest::choose(int character, int unit, int post) {
    Character &who = _characters[size_t(character)];
    who.unit = unit;
    who.post = post;
    who.wave = -1;
    who.ready = true;
}

ConquestEvent &Conquest::tell(ConquestEvent::Kind kind) {
    _events.push_back({.kind = kind});
    return _events.back();
}

std::vector<ConquestEvent> Conquest::takeEvents() {
    return std::exchange(_events, {});
}

const Fighter *Conquest::fighterOf(int character) const {
    const int fighter = _characters[size_t(character)].fighter;
    return fighter < 0 ? nullptr : std::as_const(_battle).fighter(fighter);
}

int Conquest::characterOf(int fighter) const {
    const auto it = _whose.find(fighter);
    return it == _whose.end() ? -1 : it->second;
}

// (0x4f3a50)
bool Conquest::canSpawn(int team, int post) const {
    if (post < 0 || post >= int(_posts.size()))
        return false;
    const CommandPost &where = _posts[size_t(post)];
    if (where.team() == team)
        return !where.spawns().empty();
    return where.team() != 0 && _battle.areFriends(where.team(), team) && !where.allySpawns().empty();
}

int Conquest::nearestSpawn(int team, const gfx::Vec3 &place) const {
    int best = -1;
    float nearest = 0;
    for (int post = 0; post < int(_posts.size()); ++post) {
        if (!canSpawn(team, post))
            continue;
        const float far = length(minus(originOf(_posts[size_t(post)].place()), place));
        if (best < 0 || far < nearest) {
            best = post;
            nearest = far;
        }
    }
    return best;
}

int Conquest::unitCount(int team, int unit) const {
    return int(std::count_if(_characters.begin(), _characters.end(), [&](const Character &each) {
        return each.team == team && each.unit == unit && (each.fighter >= 0 || each.wave >= 0);
    }));
}

float Conquest::bleedRate(const TeamSetup &setup, int value) {
    for (const TeamSetup::Bleed &bleed : setup.bleeds) // the lowest first
        if (value <= bleed.value)
            return bleed.rate;
    return 0;
}

void Conquest::update(float seconds, const std::vector<BattleEvent> &events) {
    for (const BattleEvent &event : events)
        if (event.kind == BattleEvent::Kind::kDeath)
            takeDeath(event);
    for (Body &body : _bodies)
        if (body.left -= seconds; body.left <= 0)
            _battle.remove(body.fighter);
    std::erase_if(_bodies, [](const Body &body) { return body.left <= 0; });
    if (_winner != 0)
        return;
    killInRegions();
    killOutside(seconds);
    updatePosts(seconds);
    updateBonuses(seconds);
    for (int team = 1; team < int(kTeams); ++team)
        if (!_teams[size_t(team)].setup->classes.empty())
            updateTeam(seconds, team);
    updateWaves(seconds);
    for (int i = 0; i < int(_characters.size()); ++i)
        updateCharacter(seconds, i);
    checkOver();
}

// (0x4eeae0)
void Conquest::takeDeath(const BattleEvent &event) {
    const int number = characterOf(event.fighter);
    if (number < 0 || _characters[size_t(number)].fighter != event.fighter)
        return;
    Character &who = _characters[size_t(number)];
    Team &team = _teams[size_t(who.team)];
    --team.living;
    if (team.reinforcements >= 1 && team.reinforcements != kNeverOut)
        --team.reinforcements;
    if (_winner == 0)
        ++who.deaths;
    who.fighter = -1;
    who.wait = kRespawnTime;
    who.wave = -1;
    who.ready = !who.player;
    _bodies.push_back({event.fighter, kBodyTime});
    const int by = characterOf(event.by);
    // One's own hand counts as a friend's (0x4eeb72).
    if (by >= 0 && _winner == 0) {
        Character &killer = _characters[size_t(by)];
        ++(_battle.areFriends(killer.team, who.team) ? killer.teamKills : killer.kills);
    }
    ConquestEvent &told = tell(ConquestEvent::Kind::kDied);
    told.character = number;
    told.by = by;
    told.team = who.team;
}

void Conquest::updatePosts(float seconds) {
    for (size_t i = 0; i < _posts.size(); ++i) {
        CommandPost &post = _posts[i];
        if (post.vehicle() >= 0)
            post.follow(std::as_const(_battle).vehicle(post.vehicle()));
        if (post.isGone())
            continue;
        std::array<int, kTeams> near{};
        std::vector<Character *> takers;
        for (Character &who : _characters) {
            const Fighter *fighter = who.fighter < 0 ? nullptr : _battle.fighter(who.fighter);
            const int side = _teams[size_t(who.team)].capturesFor;
            if (!fighter || side == 0 || !fighter->body.type().capturesPosts || !fighter->body.alive() ||
                !post.isNear(fighter->body.place()))
                continue;
            if (const Seat *seat = _battle.seatOf(*fighter); seat && !seat->type->capturesPosts)
                continue;
            ++near[size_t(side)];
            takers.push_back(&who);
        }
        const int before = post.team();
        const CommandPost::Change change = post.update(seconds, near);
        if (change == CommandPost::Change::kNone)
            continue;
        if (change == CommandPost::Change::kCaptured) // (0x4f7c80)
            for (Character *who : takers)
                ++who->captures;
        ConquestEvent &told = tell(ConquestEvent::Kind::kPost);
        told.post = int(i);
        told.change = change;
        told.team = change == CommandPost::Change::kCaptured ? post.team() : before;
    }
}

// (0x4fdf90)
void Conquest::updateTeam(float seconds, int number) {
    Team &team = _teams[size_t(number)];
    if (number > 2) {
        // Locals fight on while their friends have more to come.
        const int friends = team.capturesFor;
        if (friends != 0 && _teams[size_t(friends)].reinforcements <= _teams[size_t(friends)].living)
            team.reinforcements = 0;
        return;
    }
    int value = 0;
    int held = 0;
    for (const CommandPost &post : _posts) {
        // A post that's nobody's counts for one each way.
        value += post.team() == number ? post.bleedValue() : (post.team() == 0 && !post.isGone() ? 1 : 0);
        held += post.team() == number;
    }
    team.bleedRate = 0;
    if (team.reinforcements > team.living) {
        team.bleedRate = bleedRate(*team.setup, value);
    } else if (!team.isOut) {
        team.isOut = true;
        team.outTime = -kReserveGrace;
    } else {
        team.outTime += seconds;
        if (team.outTime >= 0) {
            killWorst(number);
            team.outTime -= kReserveStep;
        }
    }
    if (team.bleedRate > 0) {
        team.bleedTotal += seconds * team.bleedRate;
        if (team.bleedTotal >= kBleedPoint) {
            team.bleedTotal -= kBleedPoint;
            if (team.reinforcements >= 1)
                --team.reinforcements;
        }
    }
    if (value == 0) {
        if (!team.isCounting) {
            team.isCounting = true;
            team.countdown = kLastStand;
            tell(ConquestEvent::Kind::kNoPosts).team = number;
        }
        team.countdown -= seconds;
        if (team.countdown <= 0)
            team.reinforcements = 0;
    } else if (held > 0) {
        team.isCounting = false;
    }
}

void Conquest::killWorst(int team) {
    int worst = -1;
    for (int i = 0; i < int(_characters.size()); ++i) {
        const Character &who = _characters[size_t(i)];
        if (who.team == team && !who.player && who.fighter >= 0 &&
            (worst < 0 || who.score() < _characters[size_t(worst)].score()))
            worst = i;
    }
    if (worst < 0)
        return;
    static constexpr std::array<float, kHealthTypes> kScales{1, 1, 1, 1, 1};
    if (Fighter *fighter = _battle.fighter(_characters[size_t(worst)].fighter))
        _battle.hurt(*fighter, kLethal, kScales, 0, -1, {0, -1, 0});
}

void Conquest::killInRegions() {
    if (_deathRegions.empty())
        return;
    for (const auto &fighter : _battle.fighters())
        for (const WorldRegion *region : _deathRegions)
            if (fighter->body.alive() && region->contains(fighter->body.place()))
                _battle.hurt(*fighter, kLethal, kPlainScales, 0, -1, {0, -1, 0});
}

// With what they're in (0x4eed00).
void Conquest::killOutside(float seconds) {
    constexpr float kLongest = 10;
    for (int i = 0; i < int(_characters.size()); ++i) {
        Character &who = _characters[size_t(i)];
        Fighter *fighter = who.fighter < 0 ? nullptr : _battle.fighter(who.fighter);
        const Vehicle *in = fighter ? _battle.vehicleOf(*fighter) : nullptr;
        if (!fighter || !_field.isOutside(in ? in->place() : fighter->body.place())) {
            who.outside = 0;
            continue;
        }
        if (who.outside == 0)
            tell(ConquestEvent::Kind::kOutside).character = i;
        who.outside += seconds;
        if (who.outside < kLongest)
            continue;
        if (in)
            _battle.hurtVehicle(*_battle.vehicle(in->id()), kLethal, kPlainScales, -1);
        if (fighter->body.alive())
            _battle.hurt(*fighter, kLethal, kPlainScales, 0, -1, {0, -1, 0});
    }
}

// (0x4fcf40)
void Conquest::updateWaves(float seconds) {
    _toWave -= seconds;
    _toSlot -= seconds;
    if (_toWave <= 0) {
        _toWave += _wave < kEarlyWaves ? kEarlyWave : _setup.spawnPeriod;
        ++_wave;
        _slot = 0;
        _toSlot = 0;
    }
    while (_toSlot <= 0) {
        ++_slot;
        _toSlot += _setup.spawnStep;
    }
}

// By how many more of each the computer may have (0x4fd9f0).
int Conquest::pickUnit(const Character &who) {
    const int team = who.team;
    const std::vector<TeamSetup::UnitClass> &classes = _teams[size_t(team)].setup->classes;
    // Whoever was the hero is so again.
    if (size_t(who.unit) < classes.size() && classes[size_t(who.unit)].isHero)
        return who.unit;
    std::vector<int> room;
    int total = 0;
    for (int unit = 0; unit < int(classes.size()); ++unit) {
        room.push_back(std::max(0, classes[size_t(unit)].most - unitCount(team, unit)));
        total += room.back();
    }
    if (total == 0)
        return random::below(_random, int(classes.size()));
    int at = random::below(_random, total);
    int unit = 0;
    while (at >= room[size_t(unit)])
        at -= room[size_t(unit++)];
    return unit;
}

// (0x4c9250)
int Conquest::pickPost(int team) {
    std::vector<int> usable;
    for (int post = 0; post < int(_posts.size()); ++post)
        if (canSpawn(team, post))
            usable.push_back(post);
    return usable.empty() ? -1 : usable[size_t(random::below(_random, int(usable.size())))];
}

void Conquest::takePlace(Character &character) {
    character.wave = _wave + 1;
    character.slot = 0;
    // One after another from the same post.
    const auto taken = [&] {
        return std::any_of(_characters.begin(), _characters.end(), [&](const Character &other) {
            return &other != &character && other.fighter < 0 && other.wave >= 0 && other.post == character.post &&
                   other.slot == character.slot;
        });
    };
    while (taken())
        ++character.slot;
}

// (0x4efc20)
void Conquest::updateCharacter(float seconds, int number) {
    Character &who = _characters[size_t(number)];
    const Team &team = _teams[size_t(who.team)];
    if (who.fighter >= 0)
        return;
    who.wait -= seconds;
    if (who.wait > 0 || !who.ready)
        return;
    if (!who.player && team.reinforcements <= team.living) {
        who.wave = -1;
        return;
    }
    if (who.wave < 0) {
        if (!who.player)
            who.unit = pickUnit(who);
        if (!who.player || !canSpawn(who.team, who.post))
            who.post = pickPost(who.team);
        if (who.post < 0)
            return;
        takePlace(who);
        return;
    }
    // The post was lost while they waited.
    if (!canSpawn(who.team, who.post)) {
        who.wave = -1;
        return;
    }
    if (!who.player && _mostComputers >= 0) {
        const auto there = std::count_if(_characters.begin(), _characters.end(), [&](const Character &each) {
            return each.team == who.team && !each.player && each.fighter >= 0;
        });
        if (who.team <= 2 && there >= _mostComputers) {
            constexpr float kAgainIn = 1; // (0x4f01b5)
            who.wait = kAgainIn;
            who.wave = -1;
            return;
        }
    }
    if (_wave > who.wave || (_wave == who.wave && _slot > who.slot))
        spawn(number);
}

// (0x4eeee0)
void Conquest::spawn(int number) {
    constexpr float kSpread = 1.5f;
    Character &who = _characters[size_t(number)];
    Team &team = _teams[size_t(who.team)];
    const CommandPost &post = _posts[size_t(who.post)];
    if (who.team > 2) {
        // As many allies as the posts they may come from allow.
        int64_t room = 0;
        for (const CommandPost &each : _posts)
            if (_battle.areFriends(each.team(), who.team))
                room += each.allyCount();
        if (team.living >= room)
            return;
    }
    const auto &nodes = post.team() == who.team ? post.spawns() : post.allySpawns();
    const MapPath::Node &node = nodes[size_t(random::below(_random, int(nodes.size())))];
    const float aside = random::between(_random, -kSpread, kSpread);
    const float ahead = random::between(_random, -kSpread, kSpread);
    // Beside the node if that's open ground, or right on it.
    gfx::Vec3 at = node.place;
    const auto ground = [&](const gfx::Vec3 &from) {
        return _field.world().ray(plus(from, {0, 2, 0}), plus(from, {0, -10, 0}), Stops::kSoldiers);
    };
    const gfx::Vec3 beside = plus(at, {aside, 0, ahead});
    if (!_field.world().ray(plus(at, {0, 1, 0}), plus(beside, {0, 1, 0}), Stops::kSoldiers))
        at = beside;
    if (const auto below = ground(at))
        at = below->point;
    const std::string &type = team.setup->classes[size_t(who.unit)].name;
    who.fighter = _battle.spawn(type, _file, who.team, at, node.yaw);
    if (who.fighter < 0) {
        who.wait = kRespawnTime;
        return;
    }
    _battle.fighter(who.fighter)->player = who.player;
    _whose[who.fighter] = number;
    who.wave = -1;
    ++team.living;
    ConquestEvent &told = tell(ConquestEvent::Kind::kSpawned);
    told.character = number;
    told.team = who.team;
    told.post = who.post;
}

// (0x4fcc30)
void Conquest::checkOver() {
    const bool firstLost = _teams[1].reinforcements <= 0;
    const bool secondLost = _teams[2].reinforcements <= 0;
    if (!firstLost && !secondLost)
        return;
    _winner = secondLost ? 1 : 2;
    tell(ConquestEvent::Kind::kOver).team = _winner;
}

} // namespace reluva::zero
