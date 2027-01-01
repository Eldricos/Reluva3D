// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/lingo/movie_scripts.h"
#include "engines/director/lingo/value.h"

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::director {

/** A script made an object: a behaviour of a sprite or a frame, with its own properties. */
struct Instance : Object {
    LoadedScript script;
    std::map<std::string, Value> properties; ///< by their names in lower case
};

/** What a script asks of the player. Names come in lower case. */
class ScriptHost {
public:
    virtual ~ScriptHost() = default;

    /** Does a command or a function that isn't a script's. False if there's none of the name. */
    virtual bool call(const std::string &name, std::vector<Value> &arguments, Value &result) = 0;
    /** A property of a value, or, of Void, the movie's or the player's own. False if there's none of the name. */
    ///@{
    virtual bool get(const Value &of, const std::string &property, Value &out) = 0;
    virtual bool set(const Value &of, const std::string &property, const Value &value) = 0;
    ///@}
    /** Comes at each turn of a loop, to keep up with the player. False once it is over: every script ends. */
    virtual bool goOn() = 0;
};

/**
 * Runs Lingo's bytecode (docs/engines/director/systems/lingo.md). A script
 * that asks for what isn't there, or isn't done yet, ends with whatever
 * called it, and why is reported.
 */
class Interpreter {
public:
    explicit Interpreter(ScriptHost &host) : _host(host) {}

    /** The scripts whose movie handlers can be called. Those that are running go on. */
    void setScripts(std::shared_ptr<const MovieScripts> scripts) { _scripts = std::move(scripts); }

    /**
     * Runs a handler from outside of any, or from the host in the middle of
     * one, which a failure in this one doesn't end.
     * @param instance What its properties are; null for a script that isn't a behaviour.
     */
    Value run(const LoadedScript &script, const Handler &handler, const std::shared_ptr<Instance> &instance,
              std::vector<Value> arguments);
    /** Runs a movie script's handler. False if there's none of the name. */
    bool runMovies(const std::string &name);

    /** For the host: ends the script that is asking. The first reason is the one kept. */
    void fail(const std::string &why);
    /** For the host: ends every script running. */
    void endAll() { _ended = true; }
    /** Whether the script running is to end: the host has nothing more to do for it. */
    bool ending() const { return _ended || _failed; }

    std::map<std::string, Value> &globals() { return _globals; }
    /** Why scripts ended, each reason once. */
    std::vector<std::string> takeReports();

private:
    struct Call; // a handler as it runs

    Value execute(const LoadedScript &script, const Handler &handler, const std::shared_ptr<Instance> &instance,
                  std::vector<Value> arguments);
    void step(Call &call, const Instruction &i);
    void stepNamed(Call &call, const Instruction &i, const std::string &name);
    void callByName(Call &call, const std::string &name);
    void getNumbered(Call &call, int kind);
    void setNumbered(Call &call, int kind);
    void deleteFrom(Call &call, int kind);

    ScriptHost &_host;
    std::shared_ptr<const MovieScripts> _scripts;
    std::map<std::string, Value> _globals; // by their names in lower case
    int _depth = 0;
    bool _failed = false;
    bool _ended = false;
    std::vector<std::string> _reports;
};

} // namespace reluva::director
