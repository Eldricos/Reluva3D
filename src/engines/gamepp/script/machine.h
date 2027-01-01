// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/script/members.h"
#include "engines/gamepp/script/templates.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <bit>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reluva::gamepp {

class ScriptMachine;

/** The project's events, by their numbers in project.gam, which are also the order a frame goes through them. */
enum ScriptEvent : int32_t {
    kEventPreCamera = 0, ///< Before each picture.
    kEventCamera = 1,
    kEventDraw = 2,
    kEventMouse = 3,
    kEventKey = 4,
    kEventUpdate = 5, ///< Once a frame.
    kEventPostCamera = 8,
    kEventMove = 9, ///< Once a frame, after the updates.
    kEventCollide = 10,
    kEventFire = 11, ///< Once a frame, after the moves.
    kEventLoad = 26,
    kEventKeyAscii = 28,
};

/** What an event is given, by the numbers scripts ask for it by. */
struct ScriptEventValue {
    uint32_t type = 0;
    ScriptValue value{};
};
using ScriptEventValues = std::map<uint32_t, ScriptEventValue>;

/** Where a run through a routine has got to. */
struct ScriptCursor {
    uint32_t line = 0;
    bool came = false; ///< By a jump, which some lines take otherwise than from the line above.
    bool waiting = false;
    bool finished = false;
    int32_t waited = 0;
    uint32_t switched = 0;            ///< What the last Switch is of.
    std::array<uint32_t, 16> loops{}; ///< How often each has gone round, by how deep it's nested.
    void keep(Snapshot &s) { s(line, came, waiting, finished, waited, switched, loops); }
};

/** A thread of an object's, in one of its states. */
struct ScriptThread {
    const ScriptRoutine *state = nullptr;
    ScriptCursor cursor;
    /** Whether its state can change, but it can't be run: so until it's stopped, its end reached or not (0x6bf8c3). */
    bool running = false;
    uint32_t starts = 0; ///< How often it's been started, or its state changed.
};

struct ScriptObject {
    /** Set in the numbers of those that every PC in a game between players has, which are counted apart. */
    static constexpr uint32_t kShared = 0x40000000;

    const ScriptTemplate *is = nullptr;
    uint32_t id = 0; ///< From 1; its place among all there have been.
    bool isShared() const { return (id & kShared) != 0; }
    std::vector<uint32_t> data;
    std::vector<ScriptThread> threads; ///< As its template lists them.
    uint32_t context = 0;              ///< The group it's in, which can be stopped as one.
    std::array<uint32_t, 2> flags{};   ///< What it's marked as; its template says where each flag is.
    bool whilePaused = false;          ///< It runs while the game is paused, and only then.
    bool asleep = false;               ///< Its threads wait; messages still reach it.
    bool unsaved = false;              ///< A saved game is made without it.
    bool stopped = false;
};

/** A message for an object that every PC has, which each gives it at the same step. */
struct ScriptOrder {
    struct Value {
        bool isText = false;
        std::string text;
        std::vector<uint32_t> words;
        void keep(Snapshot &s) { s(isText, text, words); }
    };
    uint32_t object = 0;
    std::string message;
    std::vector<Value> values;
    void keep(Snapshot &s) { s(object, message, values); }
};

/** What a routine runs with. */
struct ScriptFrame {
    ScriptObject *object = nullptr;
    const ScriptRoutine *routine = nullptr;
    std::vector<uint32_t *> arguments;        ///< A message's: where each value is, so it can be written.
    const ScriptEventValues *event = nullptr; ///< An event's, by number.
    ScriptThread *thread = nullptr;           ///< Whose run it is; null for a message's or an event's.
    bool drawing = false;                     ///< Between frames, when things are shown part of the way.
};

/** A command, or an operator, as a line gives it. */
class ScriptCall {
public:
    ScriptCall(ScriptMachine &machine, const ScriptFrame &frame, uint32_t library, std::span<const uint32_t> words)
        : ScriptCall(machine, frame, library, words[0], words.subspan(1)) {}
    ScriptCall(ScriptMachine &machine, const ScriptFrame &frame, uint32_t library, uint32_t command,
               std::span<const uint32_t> words)
        : machine(machine), frame(frame), library(library), command(command), words(words) {}

    /** The part at a word after the command; parts are 3 words each. */
    ///@{
    uint32_t *at(size_t word);
    uint32_t bits(size_t word) { return *at(word); }
    int32_t integer(size_t word) { return int32_t(*at(word)); }
    float number(size_t word) { return std::bit_cast<float>(*at(word)); }
    const std::string &string(size_t word);
    ///@}
    /** What all the words from there on work out as. */
    const uint32_t *worked(size_t word);
    /** The flag a part names, in objects of a template, and the option's bits; no mask for one they don't have. */
    struct Flag {
        uint32_t word = 0;
        uint32_t mask = 0;
        uint32_t bits = 0;
    };
    Flag flag(size_t word, const ScriptTemplate &of) const;

    ScriptMachine &machine;
    const ScriptFrame &frame;
    const uint32_t library;
    const uint32_t command;
    const std::span<const uint32_t> words; ///< What follows the command.
};
/** Puts an option in a TemplateFlag: two words of which flags count, then two of what they are. */
void addFlag(uint32_t *flags, const ScriptCall::Flag &option);
/** Whether an object has all the options of a TemplateFlag. */
bool isMarked(const ScriptObject &object, const uint32_t *flags);
using ScriptCommand = std::function<void(ScriptCall &)>;
/** An operator's, which gives the value. Its words are what's before it, a part, itself, and what's after. */
using ScriptOperator = std::function<const uint32_t *(ScriptCall &)>;

/**
 * Runs the game's scripts, as docs/engines/gamepp/systems/scripts.md
 * describes: its objects, their threads and messages, and the language.
 * What the commands of the game's other libraries do is given to it.
 */
class ScriptMachine {
public:
    static constexpr int kStepsAFrame = 4;
    static constexpr int kFramesASecond = 8;
    static constexpr uint32_t kNoObject = 0xffffffff;

    /** `templates` has to last as long as this. */
    explicit ScriptMachine(ScriptTemplates &templates, uint32_t seed = 1);

    ScriptTemplates &templates() { return _templates; }

    /** What a command does; `command` is as in a line, its group in the high half. */
    void setCommand(uint32_t library, uint32_t command, ScriptCommand does);
    /** What an operator of a type does, one that this doesn't work out itself. */
    void setOperator(uint32_t type, uint32_t which, ScriptOperator does);
    bool hasOperator(uint32_t type, uint32_t which) const { return _operators.contains({type, which}); }
    bool hasCommand(uint32_t library, uint32_t command) const { return _commands.contains({library, command}); }
    /** The program's own numbers that scripts read, by library and member. */
    void setSystemVariable(uint32_t library, uint32_t member, std::function<uint32_t()> value);

    /** Makes an object of a template, in a context, its first thread to run at the next step. @param shared Booted for the net. */
    ScriptObject &boot(const ScriptTemplate &is, uint32_t context = 0, bool shared = false);
    /** By its id; nullptr if it's gone, or never was. */
    ScriptObject *object(uint32_t id);
    /** Those there are, in the order they were made. */
    std::vector<ScriptObject *> objects();
    void stop(ScriptObject &object);
    /** Stops all the objects of a context and of those made within it. */
    void stopContext(uint32_t context);
    /** From the next step on. While paused, only objects made for it run, on a clock of their own. */
    void pause(bool paused) { _pausing = paused; }

    /** One step of the game's: messages and threads, and at a frame's first, its updates. */
    void step();

    /**
     * A game between players: what's booted for the net is then shared, and
     * messages sent over it to what's shared go to sendOrder. Those there
     * were end with the last game (0x49b390). @param seed Of the random
     * numbers of what's shared, which are drawn apart.
     */
    ///@{
    void startSharing(uint32_t seed);
    void stopSharing() { _sharing = false; }
    bool isSharing() const { return _sharing; }
    /** A number that hangs on what's shared, the same on every PC as long as they're in step. */
    uint32_t sharedSum() const;
    ///@}
    std::function<void(const ScriptOrder &)> sendOrder;
    /** An order for the next step. Anything can be in one. */
    void giveOrder(const ScriptOrder &order);
    /**
     * Asked before each frame: false holds up all that's shared for the
     * frame, and the game's clock, while the PC's own objects go on.
     */
    std::function<bool()> beforeFrame;
    /** The events of a picture, shown `part` (0 to 1) of the way from the last frame to the next. */
    void draw(float part);
    /** Gives an event to every object that answers it. */
    void event(int32_t which, const ScriptEventValues &arguments = {});
    /** Runs those of an object's events of a kind that have a name, as a picture is made. */
    void drawingEvent(ScriptObject &object, const std::string &name, int32_t which, const ScriptEventValues &arguments);
    /** Calls an object's message at once; false if it has none of that name. */
    bool call(ScriptObject &object, const std::string &message, const std::vector<uint32_t *> &arguments = {});

    /**
     * All but what the game runs in a pause: a game that's loaded isn't
     * paused. Loading is for a new machine, whose templates have been kept.
     */
    void keep(Snapshot &s);

    bool ended() const { return _ended; }
    /** Of the clock that's running: the game's, or the one for pauses. */
    uint64_t steps() const { return _steps[size_t(_paused)]; }
    /** Of both clocks together, which always goes on. */
    uint64_t allSteps() const { return _steps[0] + _steps[1] + _heldSteps; }
    /** How far a picture being drawn is from the last frame to the next. */
    float part() const { return _part; }
    /**
     * The one the line that's running is to draw from: that which is the
     * same on every PC needs its mark and a shared object's turn in a
     * frame (0x50eb20). Otherwise ownGenerator().
     */
    std::mt19937 &generator() { return _isLineInStep && _inFrame && _runs && _runs->isShared() ? _shared : _generator; }
    /** For what may differ between the PCs of a game: what's shown and heard. */
    std::mt19937 &ownGenerator() { return _generator; }

    /** Strings are kept apart from the data, which has a number for each in its first word. */
    ///@{
    const std::string &string(const uint32_t *value) const;
    void setString(uint32_t *value, std::string text);
    ///@}

    /** A part of a line: where its value is, or a copy where it has no place of its own. */
    uint32_t *part(const ScriptFrame &frame, std::span<const uint32_t> words);
    /** Its type; 0 if that can't be told. */
    uint32_t typeOf(const ScriptFrame &frame, std::span<const uint32_t> words) const;
    /** The template a part names, or says its object has; nullptr if it doesn't. */
    const ScriptTemplate *templateOf(const ScriptFrame &frame, std::span<const uint32_t> words);
    /** A whole expression's value. */
    const uint32_t *evaluate(const ScriptFrame &frame, std::span<const uint32_t> words);
    /** Somewhere for a value, good until many more are asked for. */
    uint32_t *scratch();

    /** Lines, commands and operators it couldn't do, and how often it came to each. */
    const std::map<std::string, uint64_t> &unsupported() const { return _unsupported; }
    void addUnsupported(const std::string &what) { ++_unsupported[what]; }
    /** Called before each line runs, for a log of it. */
    std::function<void(const ScriptFrame &, uint32_t line)> watch;

private:
    struct Waiting {
        uint32_t object = 0;
        std::string message;
        std::vector<ScriptValue> values;
        void keep(Snapshot &s) { s(object, message, values); }
    };
    /** Where a routine's names lead in an object of a template: worked out once for each two. */
    struct Links {
        std::vector<const ScriptSlot *> slots;
    };

    void run(ScriptFrame &frame, ScriptCursor &cursor);
    void runLine(ScriptFrame &frame, ScriptCursor &cursor, const ScriptLine &line);
    bool condition(ScriptFrame &frame, ScriptCursor &cursor, std::span<const uint32_t> words);
    void next(const ScriptFrame &frame, ScriptCursor &cursor) const;
    void jump(const ScriptFrame &frame, ScriptCursor &cursor, uint32_t line) const;
    void loop(ScriptFrame &frame, ScriptCursor &cursor, const ScriptLine &line);
    void choose(ScriptFrame &frame, ScriptCursor &cursor, const ScriptLine &line);
    void runMessage(ScriptFrame &frame, std::span<const uint32_t> words);
    void runThreads(ScriptFrame &frame, std::span<const uint32_t> words);
    void bootFrom(ScriptFrame &frame, std::span<const uint32_t> words);
    void findObject(ScriptCall &call, bool marked);
    void copyFrom(ScriptCall &call, ScriptObject &from);
    void addOwnCommands();
    void start(ScriptObject &object, const ScriptRoutine &state);
    /** By its name; nullptr for one its template hasn't. */
    static ScriptThread *threadOf(ScriptObject &object, const std::string &name);
    /** A message's arguments. Values with no place of their own go in `kept`, which has to outlast the call. */
    struct Arguments {
        std::vector<uint32_t *> values;
        std::deque<ScriptValue> kept;
    };
    Arguments argumentsOf(const ScriptFrame &frame, std::span<const uint32_t> words);
    std::string nameAt(const ScriptFrame &frame, uint32_t index) const;
    const ScriptSlot *slotOf(const ScriptFrame &frame, uint32_t name) const;
    const Links &linksOf(const ScriptTemplate &code, const ScriptTemplate &object) const;
    const uint32_t *operate(const ScriptFrame &frame, std::span<const uint32_t> words);
    void clearStopped();
    static void clearStopped(std::vector<std::unique_ptr<ScriptObject>> &objects);
    void keepObjects(Snapshot &s, std::vector<std::unique_ptr<ScriptObject>> &objects);
    void keepObject(Snapshot &s, std::unique_ptr<ScriptObject> &object);
    void addContextCommands();
    /** Whether the clock it goes by is running. */
    bool isRunning(const ScriptObject &object) const {
        return object.whilePaused == _paused && !(_held && _inFrame && object.isShared());
    }

    ScriptTemplates &_templates;
    std::map<std::pair<uint32_t, uint32_t>, ScriptCommand> _commands;
    std::map<std::pair<uint32_t, uint32_t>, ScriptOperator> _operators;
    std::map<std::pair<uint32_t, uint32_t>, std::function<uint32_t()>> _systemVariables;
    std::vector<std::unique_ptr<ScriptObject>> _objects; ///< By id - 1; null for one that's gone.
    std::vector<std::unique_ptr<ScriptObject>> _sharedObjects;
    std::vector<Waiting> _sent;
    mutable std::map<std::pair<const ScriptTemplate *, const ScriptTemplate *>, Links> _links;
    std::vector<std::string> _strings; ///< From 1.
    std::vector<ScriptValue> _scratch;
    size_t _nextScratch = 0;
    std::map<std::string, uint64_t> _unsupported;
    std::mt19937 _generator;
    std::mt19937 _shared; ///< Drawn from the same on every PC.
    std::array<uint64_t, 2> _steps{};
    uint64_t _heldSteps = 0;
    bool _sharing = false;
    bool _held = false;
    bool _inFrame = false; ///< A step, not a picture or what comes from the player.
    bool _isLineInStep = false;
    const ScriptObject *_runs = nullptr; ///< Whose lines are running.
    std::vector<uint32_t> _contexts{0};  ///< The one each was made within; the first is within itself.
    bool _paused = false;
    bool _pausing = false;
    float _part = 0;
    int _depth = 0;
    bool _ended = false;
};

} // namespace reluva::gamepp
