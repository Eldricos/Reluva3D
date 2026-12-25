// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What both parts of reluva-tool's `keen record` share: the list of keys,
// the computer they're pressed on, and how a record is written. The
// commands are in record.cpp.

#include "common/headless_system.h"

#include <cstdint>
#include <deque>
#include <iosfwd>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::keen::tools {

/** A line of a list of keys. */
struct Command {
    std::string name;
    std::vector<std::string> arguments;
    /** One of its arguments, 0 if it isn't there. */
    int number(size_t i = 0) const;
};

/** What a record is made from. */
struct RecordOrder {
    std::string folder;
    int episode = 0;
    std::vector<Command> commands;
    int seed = 0;
};

/** The computer that Reluva's game is played on, its keys pressed by the list. */
class PlayedSystem : public HeadlessSystem {
public:
    /** Presses a key, or lets it go. */
    void key(uint32_t key, bool down);
    bool pollEvent(Event &event) override;

    /**
     * Keys for a window that the game opens, one every so often: time only
     * passes while it waits for something other than a step.
     */
    void answer(std::vector<uint32_t> keys);
    /** Lets time pass. Throws GameLeft once the game has waited too long for a key that the list hasn't got. */
    void delayMillis(uint32_t ms) override;
    /** Another step has come: what's left of the keys isn't needed. */
    void stepped() {
        _stepped = getMillis();
        _answers.clear();
    }

private:
    static constexpr uint64_t kAnswerMillis = 1000;
    static constexpr uint64_t kPatienceMillis = 120000;
    uint64_t _stepped = 0;
    std::deque<Event> _events;
    std::deque<uint32_t> _answers;
    uint64_t _nextAnswer = 0;
};

/** Goes through a list of keys, a step at a time, and writes down what changes. */
class Recorder {
public:
    /** Records to a stream. @p ticks is how long steps take until the list says otherwise. */
    Recorder(const RecordOrder &order, PlayedSystem &system, std::ostream &out, int ticks);
    virtual ~Recorder() = default;
    Recorder(const Recorder &) = delete;
    Recorder &operator=(const Recorder &) = delete;

    /** How many it has written. */
    int steps() const { return _steps; }

protected:
    /** Writes the step that ends, and presses the keys for the next. Throws GameLeft after the last. */
    int next();
    /** Writes the state after a step of so many ticks. */
    virtual void write(int ticks) = 0;
    /** Obeys `place`: Keen's tile. */
    virtual void place(int /*x*/, int /*y*/) {}

    /** A line, if it isn't what it was. */
    void put(const std::string &name, const std::string &text);
    /** Forgets what was written: another level begins. */
    void forget() { _last.clear(); }
    /** Has it that something isn't there any more; whether it was. */
    bool gone(const std::string &name);
    /** A layer's changes since the last step, or nothing at the first of a level. */
    void putPlane(int number, std::vector<uint16_t> &last, const std::vector<uint16_t> &now, int width);
    /** The names of what's written that begin with this. */
    std::vector<std::string> named(const std::string &start) const;
    /** The step's own line. */
    void putStep(int ticks, const std::string &clock, int random);

    /** A number in so many digits. */
    static std::string hex(int value, int digits);

private:
    void obey(const Command &command);

    const std::vector<Command> &_commands;
    PlayedSystem &_sys;
    std::ostream &_out;
    size_t _next = 0;
    int _waits = 0;
    int _ticks;
    int _steps = 0;
    std::set<std::string> _held;
    std::vector<uint32_t> _toRelease;
    std::vector<std::string> _tapped;
    std::map<std::string, std::string> _last;
};

/** Plays episodes 1 to 3, or 4, and writes a record; an exit code. */
///@{
int recordVorticons(RecordOrder &order, std::ostream &out);
int recordGalaxy(RecordOrder &order, std::ostream &out);
///@}

} // namespace reluva::keen::tools
