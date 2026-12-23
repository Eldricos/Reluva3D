// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/** Reluva's own achievements: sets, play sessions and what was earned (docs/common/achievements.md). */
namespace reluva::achievements {

/** How a condition compares a fact with its number. */
enum class Test {
    kEqual,
    kNotEqual,
    kLess,
    kLessOrEqual,
    kGreater,
    kGreaterOrEqual,
    kBecomes, ///< Equal now, and known to be something else a tick ago.
    kReaches, ///< At least the number now, and known to be below it a tick ago.
};

/** One comparison of an achievement's `when`: a fact, a test and a number. */
struct Condition {
    size_t fact = 0; ///< Index in AchievementSet::facts.
    Test test = Test::kEqual;
    int64_t number = 0;
};

/** One achievement, as its set describes it. */
struct Achievement {
    std::string id; ///< Kept with what the player earned: never changed once players have the set.
    std::string title;
    std::string description;
    int points = 0;
    bool hidden = false;         ///< Its description isn't shown until it's earned.
    std::vector<Condition> when; ///< Earned on a tick where all of them hold.
};

/** A game's achievements, in the order their file lists them. */
struct AchievementSet {
    std::vector<std::string> facts; ///< The names of the facts the conditions use, each once.
    std::vector<Achievement> achievements;
};

/**
 * Reads a set from its text (docs/common/achievements.md has the format).
 * @return An error naming the line at fault, `out` then left as it was.
 */
Error parseSet(std::string_view text, AchievementSet &out);

/** Whether a session is played by the fair play rules. */
enum class Play { kFair, kCasual };

/**
 * What the player has earned, for every game, in a file of its own. Fair
 * and casual unlocks are kept apart: earning an achievement one way
 * doesn't take away the other.
 */
class UnlockStore {
public:
    /** Reads the file; one that isn't there yet is an empty store. */
    Error load(const std::filesystem::path &path);

    /** When the achievement was earned that way (Unix seconds; 0: not known), or nothing if it wasn't. */
    std::optional<int64_t> earned(const std::string &game, const std::string &id, Play play) const;

    /**
     * Adds an unlock, keeping the first one's time, and saves. One that
     * couldn't be saved still counts, and goes with the next save.
     * @param when Unix seconds.
     */
    Error add(const std::string &game, const std::string &id, Play play, int64_t when);

    /** Saves the unlocks not yet in the file, along with any another copy of Reluva has put there. */
    Error save();

private:
    // By game, then the key in the file ("<id>.fair", "<id>.casual").
    using Unlocks = std::map<std::string, std::map<std::string, std::string>>;

    std::filesystem::path _path;
    Unlocks _unlocks;
    Unlocks _unsaved;
};

/** Something a session tells the player. */
struct Event {
    /** An achievement earned, or fair play over. */
    enum class Kind { kUnlocked, kBecameCasual };
    Kind kind = Kind::kUnlocked;
    const Achievement *achievement = nullptr; ///< kUnlocked's; good for as long as the session.
    Play play = Play::kCasual;                ///< The session's, as it is now.
    std::string reason;                       ///< kBecameCasual: why, as a sentence.
    Error saved;                              ///< kUnlocked: whether it's in the file.
};

/**
 * One run of a game with achievements. The engine says what is true of
 * the game, and when a step of it has passed; the session finds what that
 * earns. Used from one thread, the one that owns the game's state, which
 * is also where the listener is called.
 */
class Session {
public:
    /**
     * A fact's value now, by name; nothing while it has none (a race's
     * place, in the menus). Asked once a tick for each fact the set uses.
     */
    using FactReader = std::function<std::optional<int64_t>(const std::string &name)>;
    /** Told of each event as it happens. */
    using Listener = std::function<void(const Event &event)>;
    /** The time, in Unix seconds. */
    using Clock = std::function<int64_t()>;

    /**
     * @param game What the unlocks are kept under, the same for each of
     *        the game's releases and installs: "<engine>/<game id>".
     * @param store Must outlive the session.
     */
    Session(std::string game, AchievementSet set, Play play, UnlockStore &store, Listener listener, Clock clock);

    Session(const Session &) = delete; // events point into the set
    Session &operator=(const Session &) = delete;

    /**
     * Judges the set, after each step of the game's simulation (not each
     * frame shown), by what `facts` says is true then.
     */
    void tick(const FactReader &facts);

    /**
     * Forgets the last tick, so that what changes by the next one doesn't
     * count as the player's doing: for a saved game loaded, or a level
     * started from a menu.
     */
    void interrupt();

    /**
     * Ends fair play for the rest of the session; only the first call
     * counts. Call it before the tick that could reward what broke it.
     * @param reason What the player is told, as a sentence.
     */
    void becomeCasual(const std::string &reason);

    /** How it is played now. */
    Play play() const { return _play; }
    /** The game's set, which events' achievements point into. */
    const AchievementSet &set() const { return _set; }

private:
    bool open(const Achievement &achievement) const;
    bool holds(const Condition &condition) const;

    std::string _game;
    AchievementSet _set;
    Play _play;
    UnlockStore &_store;
    Listener _listener;
    Clock _clock;
    // By fact, as AchievementSet::facts.
    std::vector<std::optional<int64_t>> _now;
    std::vector<std::optional<int64_t>> _before;
};

} // namespace reluva::achievements
