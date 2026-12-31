// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/script/object.h"

#include <cstdint>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reluva::tgb {

/** Every object there is, found by its number or its name. */
class Objects {
public:
    explicit Objects(Machine &machine);
    ~Objects();
    Objects(const Objects &) = delete;
    Objects &operator=(const Objects &) = delete;

    /** Takes an object in: gives it its number, puts it in the root group, and then tells it. */
    uint32_t add(std::unique_ptr<Object> object, Name name, Namespace *space);
    /** Tells it, then takes it out of everything it's in; a group's objects first. */
    void remove(Object &object);
    /** Frees what was removed, which waits for this as a script may remove the object that runs it. */
    void freeRemoved() { _gone.clear(); }

    /** By a text that starts with its number, or is its name: the newest, if several have it. Null for none. */
    Object *find(std::string_view text) const;
    Object *find(uint32_t id) const;
    void rename(Object &object, Name name);

    /** Puts one in a set; into a group, it leaves the group it was in. */
    void put(Object &object, SetObject &set);
    void takeOut(Object &object, SetObject &set);

    /** Where an object is that's in no other group. To the scripts it has no number, and so is no group. */
    SetObject &root() { return *_root; }

private:
    void forgetName(Object &object);

    Machine &_machine;
    std::unordered_map<uint32_t, std::unique_ptr<Object>> _objects;
    std::vector<std::unique_ptr<Object>> _gone; // until freeRemoved
    std::unordered_map<Name, std::vector<Object *>> _byName;
    std::unique_ptr<SetObject> _root;
    uint32_t _nextId;
};

} // namespace reluva::tgb
