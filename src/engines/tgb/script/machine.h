// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tgb/formats/script.h"
#include "engines/tgb/script/files.h"
#include "engines/tgb/script/function.h"
#include "engines/tgb/script/names.h"
#include "engines/tgb/script/object.h"
#include "engines/tgb/script/objects.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

// The machine that runs the scripts, with what they share: variables,
// functions, packages, objects and the calls they've asked for later
// (docs/engines/tgb/games/majestymanor/systems/scripts.md).

namespace reluva::tgb {

/** A script variable, which has a whole number, a number and a text whatever it was set from. */
class Variable {
public:
    void set(int64_t value);
    void set(double value);
    void set(const std::string &value);

    int64_t integer() const { return _integer; }
    double number() const { return double(_number); }
    std::string text() const;
    /** Whether it was set from a text. */
    bool isText() const { return _kind == Answer::Kind::kText; }

private:
    Answer::Kind _kind = Answer::Kind::kText;
    int32_t _integer = 0;
    float _number = 0;
    std::string _text;
};

class Machine {
public:
    enum class Tone { kPlain, kWarning, kError };
    /** What the machine asks of whoever runs it; any may be left out. */
    struct Host {
        std::function<void(Tone, const std::string &)> log;
        std::function<std::string()> localTime; ///< "12 31 2026 07 05 28": month, day, year, hour, minute, second.
        std::function<int32_t()> newSeed;       ///< For random numbers that a script wants different each time.
        /** Asked now and then while a script runs: whether to give up on it, as it may never end. */
        std::function<bool()> givesUp;
    };

    /** For a function with no limit to its arguments. */
    static constexpr size_t kAnyNumber = SIZE_MAX;

    Machine(ScriptFiles files, Host host);
    ~Machine();
    Machine(const Machine &) = delete;
    Machine &operator=(const Machine &) = delete;

    // Running.

    /** Runs a script file, as `exec` does: the text, or what was compiled from it. False, and logged, if it can't. */
    bool runFile(const std::string &name);
    /** Runs a text as `eval` does, and gives what it returned. */
    std::string evaluate(const std::string &text);
    /** Calls a function by its name; logged if there's none. */
    std::string call(const std::string &name, const Arguments &arguments);
    /** Calls a function on an object; nothing if it has no such function. */
    std::optional<std::string> callMethod(Object &object, std::string_view name, const Arguments &arguments);
    /** Lets time pass, and makes the calls that come due, each at its own time. */
    void advance(uint32_t milliseconds);
    uint32_t time() const { return _time; }
    /** Once a script has asked to quit, nothing more comes due. */
    ///@{
    void quit() { _hasQuit = true; }
    bool hasQuit() const { return _hasQuit; }
    ///@}

    // What scripts can use: an engine adds its own.

    void addFunction(std::string_view name, size_t least, size_t most, Function::Native run);
    /** `make` may be null, for a class whose objects scripts can't make. */
    void addClass(std::string_view name, std::string_view parent,
                  std::function<std::unique_ptr<Object>(Name className)> make);
    /** Makes an object with no name, of a class whose objects scripts can make. */
    Object &create(std::string_view className);
    void addMethod(std::string_view className, std::string_view name, size_t least, size_t most, Function::Method run);
    /** Whether a class is another, or comes from it. */
    bool isClass(std::string_view name, std::string_view base) const;

    // Variables, by their names with the "$".

    std::string variable(std::string_view name) const;
    void setVariable(std::string_view name, const std::string &value);
    std::vector<std::pair<Name, const Variable *>> variablesMatching(std::string_view pattern) const;
    void deleteVariables(std::string_view pattern);

    // Functions of a name, and packages of functions that go over others.

    Namespace &space(std::string_view name);
    const Function *findMethod(const Object &object, std::string_view name) const;
    /** One that is of no name; null for none. */
    const Function *findFunction(std::string_view name) const;
    /** Puts a name's functions over another's, for an object that has both. False, and logged, if they're over others. */
    bool link(const std::string &name, Namespace &parent);
    bool unlink(const std::string &name, const Namespace &parent);
    void activatePackage(std::string_view name);
    /** Takes off those put on after it too. */
    void deactivatePackage(std::string_view name);
    bool isPackage(std::string_view name) const;

    // Calls for later.

    /** A call of a function, or of a method of `object`; an event goes with its object. Gives its number. */
    int32_t schedule(int32_t milliseconds, const Object *object, bool isMethod, Arguments call);
    void cancel(int32_t event);
    bool isPending(int32_t event) const;

    // What the program's functions need.

    void log(Tone tone, const std::string &text) const;
    /** With the script and line that are running before it. */
    void logHere(Tone tone, const std::string &text) const;
    Objects &objects() { return *_objects; }
    Names &names() { return _names; }
    ScriptFiles &files() { return _files; }
    const Host &host() const { return _host; }
    /** A path in full: "~/" is the running script's first folder, "./" its own. */
    std::string expandPath(std::string_view path) const;
    /** The program's random numbers, made from the one before. */
    ///@{
    int32_t randomSeed() const { return _randomSeed; }
    void setRandomSeed(int32_t seed) { _randomSeed = seed; }
    int32_t nextRandom();
    ///@}

    /** The names that the machine itself looks for. */
    struct Words {
        Name className;
        Name superClassName;
        Name instantGroup;
    };
    const Words &words() const { return _words; }

private:
    struct Frame;
    struct Step;
    friend struct LoadedScript;

    struct ObjectClass {
        Name name;
        std::string parent;
        std::function<std::unique_ptr<Object>(Name)> make;
    };
    struct Package {
        Name name;
        std::map<std::pair<const Namespace *, Name>, Function> functions;
    };
    // A function found, and whose it is, which "Parent::" goes on from.
    struct Found {
        const Function *function = nullptr;
        const Namespace *space = nullptr;
        size_t layer = 0; // how many packages were on under it, and its own; 0 for in none
    };
    struct Event {
        uint32_t time;
        int32_t number;
        uint32_t object; // 0 for none
        bool isMethod;
        Arguments call;
    };
    // The object that a script is making. It has its number only once it's in.
    struct Making {
        std::unique_ptr<Object> object;
        uint32_t id = 0;
        Name name = nullptr;
        bool isDatablock = false;
    };

    std::shared_ptr<const LoadedScript> prepare(const CompiledScript &script, const std::string &file);
    std::shared_ptr<const LoadedScript> compile(std::string_view text, const std::string &file);
    std::string runWhole(const std::shared_ptr<const LoadedScript> &program);
    std::string run(Frame &frame, size_t start);
    void step(Frame &frame, size_t &at);
    std::string runFunction(const Found &found, const Arguments &arguments);
    Answer runNative(const Function &known, Object *object, const std::string &prefix, Name name,
                     const Arguments &arguments);

    Found findFunction(const Namespace *space, Name name, size_t layers) const;
    Found findNext(const Frame &frame, Name name) const;
    void callFromScript(Frame &frame, const Step &step, size_t &at);
    void declare(Frame &frame, const Step &step);
    void createObject(const Step &step, size_t &at);
    void registerObject(bool isOutermost);
    Object *madeObject();
    Object *fieldObject();
    void setField(const std::string &value);
    std::string getField();
    Variable *findVariable(Frame &frame, Name name, bool make);
    std::string describe(const Object &object) const;

    int64_t takeInteger();
    double takeNumber();
    std::string takeText();

    ScriptFiles _files;
    Host _host;
    Names _names;
    Words _words;
    std::unordered_map<Name, std::unique_ptr<Namespace>> _spaces;
    Namespace _plain; // functions that are of no name
    std::unordered_map<Name, ObjectClass> _classes;
    std::map<Name, Package> _packages;
    std::vector<Package *> _active;
    std::unordered_map<Name, Variable> _globals;
    std::unordered_map<Name, Variable> _outerLocals; // the "%" variables outside every function
    std::unique_ptr<Objects> _objects;
    std::vector<Event> _events;
    int32_t _nextEvent = 1;
    uint32_t _time = 0;
    bool _hasQuit = false;
    int32_t _randomSeed = 1;

    // What a running script works on. The texts are one text for the program,
    // which is why a function gives back the last one it had.
    std::vector<Frame *> _frames;
    uint32_t _steps = 0;
    bool _isGivenUp = false; // until everything that was running has returned
    std::vector<int64_t> _integers;
    std::vector<double> _numbers;
    std::vector<std::string> _texts;
    std::vector<Arguments> _calls;
    Variable *_variable = nullptr;
    Making _making;
    uint32_t _object = 0;
    bool _isMadeObject = false; // the object is the one being made
    Name _field = nullptr;
    std::string _fieldIndex;
};

/** The functions and classes that every script can count on (functions_*.cpp). */
///@{
void addTextFunctions(Machine &machine);
void addNumberFunctions(Machine &machine);
void addProgramFunctions(Machine &machine);
void addFileFunctions(Machine &machine);
void addObjectClasses(Machine &machine);
///@}

} // namespace reluva::tgb
