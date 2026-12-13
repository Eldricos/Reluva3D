// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/awe/game/conditions.h"

#include <deque>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

// The game's script runner (motoe.exe 0x409ce0, "event done" 0x409a80):
// commands queued as events, run one at a time. An event either finishes
// at once or waits for what it started (a walk, a fade, a line of
// dialogue) to say it's over; then the next one runs, on the next update
// (a fade at once). A verb ending in "a" (walka, talka, fadea...) starts
// the same thing without waiting. See docs/engines/awe/games/motoe/systems/script.md.

namespace reluva::awe {

/** A command queued: its words. */
struct ScriptEvent {
    std::vector<std::string> words; // the verb, then its arguments
    /** The first word; there must be one. */
    const std::string &verb() const { return words.front(); }
    /** An argument from 1, "" if there isn't one. */
    const std::string &arg(size_t i) const;
};

class ScriptRunner;

/**
 * Gives Poirot another item in that state (2: in the bag, 1: just taken),
 * in `slot` or the lowest free one; passports and fingerprint cards take
 * their own (5, 6).
 */
void addItem(GameState &state, const std::string &item, int st, int slot = -1);

/**
 * The commands of a script a runner would queue now, each as its words:
 * those after a bracketed condition that doesn't hold left out, as
 * ScriptRunner::run leaves them.
 */
std::vector<std::vector<std::string>> liveCommands(std::string_view commands, GameState &state);

/** Adds `seconds` to every timer ("time `<n>`", and each second that passes). */
void addTime(GameState &state, int seconds);

/** What scripts do to the world, for the runner to call. */
class ScriptHost {
public:
    virtual ~ScriptHost() = default;
    /**
     * Starts what `e` asks (its verb without the "a" of the verbs that
     * have one).
     * @param runner The runner to tell when it's over.
     * @param wait False for the "a" verbs: their finishing isn't waited for.
     * @return True if it goes on, to tell `runner` with
     *         ScriptRunner::finished() when it's over; false if it's done
     *         already.
     */
    virtual bool start(ScriptRunner &runner, const ScriptEvent &e, bool wait) = 0;
    /** The text of `text\scripts\<name>.txt`, for "script `<name>`"; "" if there's none. */
    virtual std::string scriptText(const std::string &name) {
        (void)name;
        return {};
    }
};

/** A queue of script commands, run one at a time on the story's state. */
class ScriptRunner {
public:
    /** An empty runner; `state` and `host` must outlive it. */
    ScriptRunner(GameState &state, ScriptHost &host) : _state(state), _host(host) {}

    /**
     * Queues commands: a script cell's ("walk 31 0, scene salon_02 1") or
     * an event file's, one a line, the events then acting on the runner's
     * own character again. As the game adds them (0x409024), two are
     * macros, expanded here, and "script `<name>`" adds a script file's:
     *
     *     dooropen <point> <L|R> <n>: walk to the point, turn from it, the
     *       door knob's animation, fade out, the door's sound n...
     *     doorlocked <point> <L|R> <n>: the same, but the door stays shut.
     */
    void run(std::string_view commands);
    /** Queues commands right after the event under way (the dialogue's terminating Povent: 0x409440). */
    void runNext(std::string_view commands);
    /**
     * Runs what's queued through at once: each event started and ended,
     * until none is left (0x409810, a line's events when it ends).
     */
    void fastForward();
    /**
     * Whether the commands came from clicking a character (the game's
     * runner +0xf4, set by 0x408c80): "talk" offers its generic lines then.
     */
    ///@{
    void setFromCharacter(bool from) { _fromCharacter = from; }
    bool fromCharacter() const { return _fromCharacter; }
    ///@}
    /** Runs the next event if none is under way, and counts down a wait. */
    void update(float seconds);
    /**
     * What the event under way started is over (its verb, as start() had
     * it). Anything else is ignored, as the game ignores it.
     */
    void finished(std::string_view verb);
    /** Whether nothing is queued or under way. */
    bool idle() const { return _queue.empty() && !_running; }
    /** The event at the front, its words joined; "" if none. */
    std::string current() const;
    /** Whether the event under way is this verb (any case). */
    bool runs(std::string_view verb) const;
    /** Whether any event queued, the one under way too, is this verb (any case). */
    bool queues(std::string_view verb) const;
    /**
     * Whether clicks are refused (the runner's +8): from an event's start
     * (but a walk's, a run's or a turn's, or the one after an "unlock")
     * until the queue is empty or an "unlock". A click taken while
     * something runs replaces it (0x409760).
     */
    bool locked() const { return _locked; }
    /**
     * The event under way is dropped from being under way, kept at the
     * front: the next update starts it again ("pause" of a character's
     * routine: 0x4057f0).
     */
    void restart() {
        _running = false;
        _waitingFor.clear();
        _waitLeft = -1;
    }
    /** Drops everything queued, the event under way too, and unlocks clicks. */
    void clear();

    /** The character the events act on (setchar), "" for the player's. */
    const std::string &character() const { return _character; }
    /**
     * Whose runner this is (a routine's character, a line's speaker): the
     * character each script given to it starts with (0x40598f), "" for
     * the player's.
     */
    void setCharacter(const std::string &who) { _owner = _character = who; }
    // When an event ends and leaves nothing queued (the main runner's
    // acts check their completion then: 0x409a80).
    std::function<void()> onEmpty;
    // Each event as it starts, for a log.
    std::function<void(const ScriptEvent &e)> onEvent;

    /**
     * The verbs whose "a" form doesn't wait: walk and walka, talk and
     * talka... "" if `verb` isn't one of those forms.
     */
    static std::string_view baseOfAsync(std::string_view verb);

private:
    void start();
    void add(std::vector<std::string> words, int depth);
    // The verbs the runner does itself (the game's state); false if
    // `e` isn't one.
    bool runOwn(const ScriptEvent &e);

    GameState &_state;
    ScriptHost &_host;
    std::deque<ScriptEvent> _queue;
    bool _running = false;   // the front event is under way
    std::string _waitingFor; // the verb it waits on
    float _waitLeft = -1;    // a "wait"'s seconds left
    std::string _character;
    std::string _owner;
    bool _fromCharacter = false;
    bool _locked = false;
    std::string _lastDone; // the verb of the event done last
};

} // namespace reluva::awe
