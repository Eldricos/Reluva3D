// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/battlefield.h"
#include "engines/zero/battle/mission.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace reluva::zero {

/** A command post, which soldiers take by standing near. */
class CommandPost {
public:
    /** What came of a moment. */
    enum class Change : uint8_t { kNone, kCaptured, kLost, kUnderAttack, kSaved };

    /** The field must outlive it. */
    CommandPost(const PostSetup &setup, const Battlefield &field);

    /** One that isn't there yet: a vehicle will be it. */
    explicit CommandPost(std::shared_ptr<const PostSetup> nothing);
    /** Makes it a vehicle, a post for the soldiers of its side. */
    void become(const Vehicle &vehicle);
    /** Goes where that is; null once it's gone, and the post with it. */
    void follow(const Vehicle *vehicle);
    /** The vehicle it is; -1 for a post that stands still. */
    int vehicle() const { return _vehicle; }
    /** Whether it's a vehicle's that isn't there. */
    bool isGone() const { return _isGone; }

    /**
     * Goes on, with this many soldiers near it of each side
     * (docs/engines/zero/games/swbf/systems/battles.md).
     */
    Change update(float seconds, const std::array<int, kTeams> &near);

    const std::string &name() const { return _name; }
    /** The end of its text's key: "CP1". */
    const std::string &label() const { return _label; }
    const gfx::Mat4 &place() const { return _place; }
    int object() const { return _object; }
    int team() const { return _team; }
    /** Who is taking it, if it's nobody's, and how far they are, 0 to 1. */
    ///@{
    int taker() const { return _taker; }
    float taken() const;
    ///@}
    /** How far it's lost, if it's somebody's, 0 to 1. */
    float lost() const;
    /** Whether soldiers of more than one side are near. */
    bool isContested() const { return _contested; }
    /** What it's worth to who holds it, against bleeding. */
    int bleedValue() const { return _bleedValue; }
    /** How much a side wants to take it, and to hold it. */
    ///@{
    float attackValue(Side side) const { return _attackValues[size_t(side)]; }
    float defendValue(Side side) const { return _defendValues[size_t(side)]; }
    ///@}
    /** Whether a point is near enough to take it from. */
    bool isNear(const gfx::Vec3 &point) const { return _capture && _capture->contains(point); }
    /** Where soldiers come from: its holders, and their allies. */
    ///@{
    const std::vector<MapPath::Node> &spawns() const { return _spawns; }
    const std::vector<MapPath::Node> &allySpawns() const { return _allySpawns; }
    ///@}
    /** How many allies it may have on the map. */
    int allyCount() const { return _allyCount; }
    /** Its settings, for its sounds and voices. */
    const PostSetup &setup() const { return *_setup; }

private:
    const PostSetup *_setup;
    std::shared_ptr<const PostSetup> _own; // a vehicle's
    int _vehicle = -1;
    bool _isGone = false;
    std::string _name;
    std::string _label;
    gfx::Mat4 _place;
    int _object = -1;
    int _team = 0;
    int _taker = 0;
    float _taking = 0; // seconds
    float _losing = 0; // seconds
    bool _contested = false;
    float _captureTime = 10;
    float _neutralizeTime = 6;
    int _bleedValue = 100;
    std::array<float, kSides> _attackValues{};
    std::array<float, kSides> _defendValues{};
    const WorldRegion *_capture = nullptr;
    std::vector<MapPath::Node> _spawns;
    std::vector<MapPath::Node> _allySpawns;
    int _allyCount = 0;
};

/** One of a team's soldiers, over all their lives. */
struct Character {
    int team = 0;
    bool player = false; ///< Whether a person plays them.
    bool gone = false;   ///< A player who left.
    /** What their first and last names are made of: BattleNames::soldier. */
    std::array<uint32_t, 2> names{};
    int unit = -1;     ///< Their class, by its number in the team's.
    int post = -1;     ///< Where they come onto the map, or did.
    int fighter = -1;  ///< In the battle, while they're on the map.
    bool ready = true; ///< Whether they've chosen, for a player.
    float wait = 0;    ///< Before they can come back.
    int wave = -1;     ///< The one they come with; -1 before they have a place in it.
    int slot = 0;      ///< Their place in it.
    float outside = 0; ///< For how long they've been out of the map's bounds, in seconds.
    int kills = 0;     ///< Of enemies.
    int teamKills = 0; ///< Of friends, themselves among them.
    int deaths = 0;
    int captures = 0;

    /** The kills that are shown for them (0x4f7de0). */
    int points() const { return kills - teamKills; }

    /** What the lists of the best sort them by (0x4fe151). */
    int score() const { return (captures * 5 - deaths) * 2 + points(); }
};

/** A team in a battle. */
struct Team {
    const TeamSetup *setup = nullptr;
    int reinforcements = 0; ///< Left, those on the map among them.
    int initial = 0;
    int living = 0;       ///< On the map.
    int capturesFor = 0;  ///< The team posts they take go to; 0 if they take none.
    float bleedRate = 0;  ///< Reinforcements they lose now, a quarter of it a second.
    float bleedTotal = 0; ///< Towards the next.
    bool isOut = false;   ///< Whether all they have left are on the map.
    float outTime = 0;
    float countdown = 0; ///< Until they lose for want of a post; meaningful while `isCounting`.
    bool isCounting = false;
    bool isReinforced = false; ///< Whether each bonus that's given once has been.
    bool hasSneaked = false;
};

/** Something that happened in the battle's rules, to be told of. */
struct ConquestEvent {
    enum class Kind : uint8_t {
        kSpawned,
        kDied,    ///< `character` was killed `by` another, or by nobody.
        kPost,    ///< `change` happened to `post`, `team` the one it did or was done to.
        kNoPosts, ///< `team` has no post left, and is counted down.
        kOver,    ///< `team` won.
        kOutside, ///< `character` went out of the map's bounds.
    };
    Kind kind;
    int character = -1;
    int by = -1;
    int team = 0;
    int post = -1;
    CommandPost::Change change = CommandPost::Change::kNone;
};

/**
 * The rules of a battle for a map: command posts, reinforcements, who comes
 * when and where, and who wins
 * (docs/engines/zero/games/swbf/systems/battles.md).
 */
class Conquest {
public:
    /** Everything given must outlive it. Its teams come onto the map in its first updates. */
    Conquest(Battle &battle, const Battlefield &field, const MissionSetup &setup, size_t file, uint32_t seed);

    /** Makes one of a team's soldiers a person's; they choose before they come. @return Their number, or -1. */
    int addPlayer(int team);
    /** Adds a player to a team while it's fought; they choose before they come. @return Their number. */
    int join(int team);
    /** Takes a player out: their soldier falls, and their number can be another's. */
    void leave(int character);
    /** How many of each side's soldiers on the map may be the computer's; any for -1. */
    void setMostComputers(int most) { _mostComputers = most; }
    /** Whether a team has a class of this number that a player may choose. */
    bool isUnit(int team, int unit) const;
    /** Has a player who isn't on the map fight for another team, as one more there. */
    void changeSides(int character, int team);
    /** What a player has chosen, from their next life on. */
    void choose(int character, int unit, int post);
    /** Takes a player's choice back, until they choose again. */
    void withdraw(int character);
    /** Makes room for a post that's a vehicle, which isn't there yet. @return Its number. */
    int addMovingPost();
    /** Makes that post a vehicle, until it's broken. */
    void setMovingPost(int post, int vehicle);
    /** Goes on after the battle has, with what happened in it. */
    void update(float seconds, const std::vector<BattleEvent> &events);

    const std::vector<Character> &characters() const { return _characters; }
    const Character &character(int number) const { return _characters[size_t(number)]; }
    const std::vector<CommandPost> &posts() const { return _posts; }
    const std::array<Team, kTeams> &teams() const { return _teams; }
    /** What the mission's script said. */
    const MissionSetup &setup() const { return _setup; }
    const Team &team(int number) const { return _teams[size_t(number)]; }
    Side sideOf(int team) const { return _teams[size_t(team)].setup->side; }
    /** The fighter of a character on the map; null while they aren't. */
    const Fighter *fighterOf(int character) const;
    /** The character a fighter is; -1 for none. */
    int characterOf(int fighter) const;
    /** Whether a team's soldiers can come from a post now. */
    bool canSpawn(int team, int post) const;
    /** The nearest post a team can come from, or -1. */
    int nearestSpawn(int team, const gfx::Vec3 &place) const;
    /** How many of a team have a class now. */
    int unitCount(int team, int unit) const;
    /** Seconds until the next soldiers come. */
    float nextWave() const { return _toWave; }
    /** Who won: 0 while it goes on. */
    int winner() const { return _winner; }
    /** Which bleed threshold a count of posts comes to; 0 for none. */
    static float bleedRate(const TeamSetup &setup, int value);
    /** What happened since the last time this was asked. */
    std::vector<ConquestEvent> takeEvents();

private:
    void takeDeath(const BattleEvent &event);
    void updatePosts(float seconds);
    void updateBonuses(float seconds);
    void updateTeam(float seconds, int number);
    void updateWaves(float seconds);
    void updateCharacter(float seconds, int number);
    void takePlace(Character &character);
    void spawn(int number);
    void killInRegions();
    void killOutside(float seconds);
    void killWorst(int team);
    int pickUnit(const Character &who);
    int pickPost(int team);
    void checkOver();
    ConquestEvent &tell(ConquestEvent::Kind kind);

    Battle &_battle;
    const Battlefield &_field;
    const MissionSetup &_setup;
    size_t _file;
    std::mt19937 _random;
    std::array<Team, kTeams> _teams;
    std::vector<Character> _characters;
    std::vector<CommandPost> _posts;
    std::vector<const WorldRegion *> _deathRegions;
    struct Body {
        int fighter = -1;
        float left = 0;
    };
    std::vector<Body> _bodies; // the dead, still to be seen
    std::map<int, int> _whose; // every fighter's character
    float _toWave;
    float _toSlot = 0;
    int _wave = 0;
    int _slot = 0;
    int _winner = 0;
    int _mostComputers = -1;
    std::vector<ConquestEvent> _events;
};

} // namespace reluva::zero
