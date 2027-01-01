// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/script.h"
#include "engines/gamepp/formats/text.h"
#include "engines/gamepp/snapshot.h"

#include "common/types.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::gamepp {

class RpkArchive;
class ScriptTemplate;

/** Code an object can run: a message's, an event's or a thread's state's. */
struct ScriptRoutine {
    std::string name;
    std::string thread;                    ///< A state's; else empty.
    const ScriptTemplate *owner = nullptr; ///< Whose code it is, not whose object runs it.
    std::vector<ScriptLine> lines;
    std::vector<uint32_t> argumentTypes;         ///< A message's, in the order it's given them.
    std::map<uint32_t, uint32_t> argumentPlaces; ///< Where each is in that order, by the number lines call it by.
    int32_t event = -1;                          ///< Which event it answers; an event's only.
    bool asleep = false;                         ///< It answers while its object sleeps, and only then.
    const ScriptRoutine *inherited = nullptr;    ///< What it replaces of its owner's parent, which Call Parent runs.
};

/** Where a flag's option is among the 64 bits an object is marked with. */
struct ScriptFlag {
    uint32_t word = 0;
    uint32_t shift = 0;
    uint32_t mask = 0;
};

/** Where an item of an object's data is in it. */
struct ScriptSlot {
    uint32_t kind = 0; ///< Its library: kVariable, kArray...
    uint32_t type = 0;
    uint32_t offset = 0; ///< In words; a resource's number. An array has its size here, and its items after it.
};

/**
 * One of the game's objects as its scripts describe it, joined with those
 * it inherits from: docs/engines/gamepp/systems/scripts.md.
 */
class ScriptTemplate {
public:
    uint32_t id() const { return _id; }
    /** Its folder's, such as "FrontEnd". */
    const std::string &name() const { return _name; }
    const ScriptTemplate *parent() const { return _parent; }
    const Script &script() const { return _script; }
    /** Whether it's `other`, or inherits from it. */
    bool isA(const ScriptTemplate &other) const;

    /** What an object's data starts as. */
    const std::vector<uint32_t> &data() const { return _data; }
    /** Its own or inherited; nullptr for one it doesn't have. */
    ///@{
    const ScriptSlot *slot(uint32_t kind, uint32_t type, const std::string &name) const;
    const ScriptFlag *flag(const std::string &name) const;
    /** All of a type's. */
    std::vector<ScriptSlot> slotsOf(uint32_t type) const;
    const ScriptRoutine *message(const std::string &name) const;
    const ScriptRoutine *state(const std::string &thread, const std::string &name) const;
    ///@}
    /** What it does at events, the first inherited first. */
    std::vector<const ScriptRoutine *> events() const;
    /** Its threads' names, in the order they take their turns. */
    const std::vector<std::string> &threads() const { return _threads; }
    /** The state its objects start in; nullptr for none. */
    const ScriptRoutine *firstState() const { return _first; }
    /** The state a thread's name in this script's list starts it in, or that a state's name is. */
    const ScriptRoutine *stateOfName(const ScriptTemplate &object, uint32_t name) const;

private:
    friend class ScriptTemplates;

    void inherit(const ScriptTemplate &parent);
    void placeArray(uint32_t kind, const Script::Data &data, uint32_t sizeName, uint32_t words, uint32_t value);
    void addData(const std::vector<int32_t> &references);
    void addRoutines();
    void addFlags();
    uint32_t place(uint32_t kind, const Script::Data &data, uint32_t words);
    ScriptRoutine routine(const Script::Section &section) const;

    using Key = std::pair<uint32_t, std::string>;

    uint32_t _id = 0;
    std::string _name;
    const ScriptTemplate *_parent = nullptr;
    Script _script;
    std::vector<uint32_t> _data;
    std::map<Key, ScriptSlot> _slots;
    std::map<std::string, ScriptFlag> _flags;
    uint32_t _flagBits = 0; ///< Taken so far.
    std::map<std::string, std::shared_ptr<const ScriptRoutine>> _messages;
    std::map<Key, std::shared_ptr<const ScriptRoutine>> _states; ///< By a thread's name, in its key, and theirs.
    std::vector<std::string> _threads;
    std::vector<std::shared_ptr<const ScriptRoutine>> _events;
    const ScriptRoutine *_first = nullptr;
};

/** One of the game's files that scripts give by a number. */
struct ScriptResource {
    std::string folder; ///< The template's.
    std::string file;
    uint32_t type = 0;
    uint32_t drawn = 0; ///< The number of the one that particles show when they're given this.

    std::string path() const { return folder + "/" + file; }
};

/** All of a game's templates, read from its archive the first time each is asked for. */
class ScriptTemplates {
public:
    /** Lists them. The archive has to last as long as this. */
    Error open(const RpkArchive &archive);

    size_t size() const { return _files.size(); }
    /** By its id; nullptr if there's none, or it can't be read, which goes to the log. */
    const ScriptTemplate *find(uint32_t id);
    /** By its folder, such as "Force Commander/Game/FrontEnd". */
    const ScriptTemplate *find(const std::string &folder);
    /** The file a Resource in an object's data is: a number counted from 1, 0 being none. */
    const ScriptResource *resource(uint32_t number) const;
    /** The picture that particles show when they're given a resource, which can be another of its template's. */
    const ScriptResource *drawnBy(uint32_t number) const;
    /** That number, for a file. */
    uint32_t numberOf(const ScriptResource &resource);
    /** Which have been read, in order: the numbers of their files go by it. Loading is for none read yet. */
    void keep(Snapshot &s);

private:
    struct Files {
        std::string folder;
        Properties properties;
        std::unique_ptr<ScriptTemplate> loaded;
        bool tried = false;
    };

    const RpkArchive *_archive = nullptr;
    std::map<uint32_t, Files> _files;
    std::vector<ScriptResource> _resources;
    std::map<std::string, uint32_t> _resourceNumbers;
    std::vector<uint32_t> _order; ///< Of those read.
};

/** An object's id as its three numbers in an info.pro: a project, a folder, and it. 0 for none. */
uint32_t templateId(const Properties &properties, const std::string &name);
/** The whole of an id given in the template `from`, whose own numbers one leaves out by starting with 0s. */
uint32_t templateIdFrom(uint32_t id, uint32_t from);

} // namespace reluva::gamepp
