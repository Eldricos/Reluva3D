// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/script/templates.h"

#include "engines/gamepp/formats/rpk.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/script/members.h"

#include "common/log.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::gamepp {

namespace {

constexpr int kDeepest = 16;           // templates inheriting from one another (0x6c5e90)
constexpr int32_t kWhileAsleep = 0x10; // of an event's flags
constexpr uint32_t kNoTemplate = UINT32_MAX;
constexpr uint32_t kMostDataWords = 1u << 20; // far past any object's

std::string folderName(const std::string &folder) {
    return folder.substr(folder.rfind('/') + 1);
}

} // namespace

uint32_t templateId(const Properties &properties, const std::string &name) {
    const auto it = properties.values.find(name);
    if (it == properties.values.end() || it->second.empty())
        return 0;
    // Three numbers of 12, 10 and 10 bits.
    const char *at = it->second.front().c_str();
    uint32_t id = 0;
    for (int i = 0; i < 3; ++i) {
        char *end = nullptr;
        id = id << 10 | (uint32_t(std::strtoul(at, &end, 10)) & (i ? 0x3ff : 0xfff));
        at = end;
    }
    return id == kNoTemplate ? 0 : id;
}

uint32_t templateIdFrom(uint32_t id, uint32_t from) {
    constexpr uint32_t kFirst = 0xfff00000;
    constexpr uint32_t kSecond = 0xffc00;
    if (!id || id == kNoTemplate || (id & kFirst))
        return id;
    return id | (from & (id & kSecond ? kFirst : kFirst | kSecond));
}

bool ScriptTemplate::isA(const ScriptTemplate &other) const {
    const ScriptTemplate *t = this;
    while (t && t != &other)
        t = t->_parent;
    return t;
}

const ScriptSlot *ScriptTemplate::slot(uint32_t kind, uint32_t type, const std::string &name) const {
    const auto it = _slots.find({kind << 16 | type, name});
    return it != _slots.end() ? &it->second : nullptr;
}

std::vector<ScriptSlot> ScriptTemplate::slotsOf(uint32_t type) const {
    std::vector<ScriptSlot> out;
    for (const auto &[key, slot] : _slots)
        if (slot.type == type)
            out.push_back(slot);
    return out;
}

const ScriptFlag *ScriptTemplate::flag(const std::string &name) const {
    const auto it = _flags.find(name);
    return it != _flags.end() ? &it->second : nullptr;
}

const ScriptRoutine *ScriptTemplate::message(const std::string &name) const {
    const auto it = _messages.find(name);
    return it != _messages.end() ? it->second.get() : nullptr;
}

const ScriptRoutine *ScriptTemplate::state(const std::string &thread, const std::string &name) const {
    const auto it = _states.find({uint32_t(thread.size()), thread + name});
    return it != _states.end() ? it->second.get() : nullptr;
}

std::vector<const ScriptRoutine *> ScriptTemplate::events() const {
    std::vector<const ScriptRoutine *> out;
    out.reserve(_events.size());
    for (const auto &e : _events)
        out.push_back(e.get());
    return out;
}

const ScriptRoutine *ScriptTemplate::stateOfName(const ScriptTemplate &object, uint32_t name) const {
    const std::vector<Script::Name> &names = _script.names;
    if (name >= names.size())
        return nullptr;
    // A thread's name gives its first state's in its number, and a state's its thread's.
    const Script::Name &n = names[name];
    if (n.number >= names.size())
        return nullptr;
    const std::string &other = names[n.number].name;
    if (n.library == kState)
        return object.state(other, n.name);
    return n.library == kRun ? object.state(n.name, other) : nullptr;
}

void ScriptTemplate::inherit(const ScriptTemplate &parent) {
    _parent = &parent;
    _data = parent._data;
    _slots = parent._slots;
    _messages = parent._messages;
    _states = parent._states;
    _events = parent._events;
    _threads = parent._threads;
    _flags = parent._flags;
    _flagBits = parent._flagBits;
}

// One after another, after the parent's, none across two words (0x6ce800).
void ScriptTemplate::addFlags() {
    constexpr uint32_t kWord = 32;
    constexpr uint32_t kWidest = 5;
    for (const Script::Flag &f : _script.flags) {
        const uint32_t width = std::min(f.bits, kWidest);
        if (_flagBits % kWord + width >= kWord)
            _flagBits += kWord - _flagBits % kWord;
        if (_flagBits / kWord < 2)
            _flags[f.name] = {_flagBits / kWord, _flagBits % kWord, ((1u << width) - 1) << _flagBits % kWord};
        _flagBits += width;
    }
}

uint32_t ScriptTemplate::place(uint32_t kind, const Script::Data &data, uint32_t words) {
    const uint32_t offset = uint32_t(_data.size());
    _data.resize(_data.size() + words);
    _slots[{kind << 16 | data.type, data.name}] = {kind, data.type, offset};
    return offset;
}

void ScriptTemplate::placeArray(uint32_t kind, const Script::Data &data, uint32_t sizeName, uint32_t words,
                                uint32_t value) {
    // As many as the variable of that name starts with.
    const std::vector<Script::Name> &names = _script.names;
    const ScriptSlot *size = sizeName < names.size() ? slot(kVariable, kInt, names[sizeName].name) : nullptr;
    const uint32_t count = size ? std::min(_data[size->offset], kMostDataWords / words) : 0;
    const uint32_t at = place(kind, data, count * words + 1);
    _data[at] = count;
    std::fill_n(_data.begin() + ptrdiff_t(at) + 1, count * words, value);
}

void ScriptTemplate::addData(const std::vector<int32_t> &references) {
    // An ObjectID's says which template it's for, and it starts as no object.
    const auto starts = [&](uint32_t type, uint32_t value) {
        if (type == kTemplateID)
            return value < references.size() ? templateIdFrom(uint32_t(references[value]), _id) : 0;
        return type == kObjectID ? 0 : value;
    };
    for (const auto &v : _script.variables)
        if (v) {
            // One declared again by a child has a value of its own, in the same place.
            const ScriptSlot *inherited = slot(kVariable, v->data.type, v->data.name);
            const uint32_t at = inherited ? inherited->offset : place(kVariable, v->data, 1);
            _data[at] = starts(v->data.type, v->value);
        }
    for (const auto &s : _script.structures)
        if (s && !slot(kStructure, s->data.type, s->data.name))
            place(kStructure, s->data, std::max(s->words, wordsOf(s->data.type)));
    for (const auto &a : _script.arrays)
        if (a)
            placeArray(kArray, a->data, a->sizeName, 1, starts(a->data.type, a->value));
    for (const auto &s : _script.structureArrays)
        if (s)
            placeArray(kStructureArray, s->data, s->words, wordsOf(s->data.type), 0);
}

ScriptRoutine ScriptTemplate::routine(const Script::Section &section) const {
    ScriptRoutine out;
    out.name = section.name;
    out.owner = this;
    if (section.code)
        for (uint32_t i = 0; i < section.code->lines; ++i)
            out.lines.push_back(lineOf(*section.code, i));
    return out;
}

void ScriptTemplate::addRoutines() {
    const auto keep = [](std::shared_ptr<const ScriptRoutine> &at, ScriptRoutine routine) {
        routine.inherited = at.get();
        at = std::make_shared<const ScriptRoutine>(std::move(routine));
    };
    for (const auto &m : _script.messages)
        if (m) {
            ScriptRoutine r = routine(m->section);
            for (const Script::Argument &a : m->arguments) {
                r.argumentPlaces[a.number] = uint32_t(r.argumentTypes.size());
                r.argumentTypes.push_back(a.type);
            }
            auto &at = _messages[r.name];
            keep(at, std::move(r));
        }
    for (const auto &e : _script.events)
        if (e) {
            ScriptRoutine r = routine(e->section);
            r.event = e->kind[0];
            r.asleep = e->section.unknown[2] & kWhileAsleep;
            const auto same = std::find_if(_events.begin(), _events.end(), [&](const auto &other) {
                return other->owner != this && other->name == r.name && other->event == r.event;
            });
            keep(same != _events.end() ? *same : _events.emplace_back(), std::move(r));
        }
    for (const auto &t : _script.threads)
        if (t) {
            if (std::find(_threads.begin(), _threads.end(), t->name) == _threads.end())
                _threads.push_back(t->name);
            for (const auto &s : t->states)
                if (s) {
                    ScriptRoutine r = routine(s->section);
                    r.thread = t->name;
                    auto &at = _states[{uint32_t(t->name.size()), t->name + r.name}];
                    keep(at, std::move(r));
                }
        }
}

Error ScriptTemplates::open(const RpkArchive &archive) {
    _archive = &archive;
    _files.clear();
    _resources.clear();
    _resourceNumbers.clear();
    const std::string suffix = "/code.bin";
    std::vector<uint8_t> data;
    for (const RpkArchive::Entry &e : archive.entries()) {
        if (!e.name.ends_with(suffix))
            continue;
        Files files;
        files.folder = e.name.substr(0, e.name.size() - suffix.size());
        if (Error err = archive.read(files.folder + "/info.pro", data))
            return Error::fail(files.folder + ": info.pro " + err.message);
        if (Error err = readProperties(data, files.properties))
            return Error::fail(files.folder + ": info.pro " + err.message);
        _files[templateId(files.properties, "id")] = std::move(files);
    }
    return Error::success();
}

const ScriptTemplate *ScriptTemplates::find(const std::string &folder) {
    for (const auto &[id, files] : _files)
        if (files.folder == folder)
            return find(id);
    return nullptr;
}

const ScriptTemplate *ScriptTemplates::find(uint32_t id) {
    const auto it = _files.find(id);
    if (it == _files.end())
        return nullptr;
    Files &files = it->second;
    if (files.tried)
        return files.loaded.get();
    files.tried = true;
    std::vector<uint8_t> data;
    auto t = std::make_unique<ScriptTemplate>();
    Error err = _archive->read(files.folder + "/code.bin", data);
    if (!err)
        err = readScript(data, t->_script);
    if (err) {
        log::warning("%s: its script %s", files.folder.c_str(), err.message.c_str());
        return nullptr;
    }
    t->_id = id;
    t->_name = folderName(files.folder);
    if (const uint32_t parentId = templateIdFrom(templateId(files.properties, "inheritID"), id)) {
        const ScriptTemplate *parent = find(parentId);
        int depth = 1;
        for (const ScriptTemplate *p = parent; p; p = p->_parent)
            ++depth;
        if (depth > kDeepest) {
            log::warning("%s inherits from too many", files.folder.c_str());
            return nullptr;
        }
        // Some name one that the game doesn't have.
        if (parent)
            t->inherit(*parent);
    }
    t->addData(t->_script.references);
    for (const auto &r : t->_script.resources)
        if (r) {
            // They're no part of an object's data.
            const uint32_t number = numberOf({files.folder, r->file, r->data.type});
            t->_slots[{kResource << 16 | r->data.type, r->data.name}] = {kResource, r->data.type, number};
        }
    // Particles keep a picture's offset, and look it up by its place in the list (0x581252, 0x6cb520).
    const auto &listed = t->_script.resources;
    for (const auto &r : listed) {
        if (!r || r->file.empty() || r->data.offset >= listed.size())
            continue;
        const auto &other = listed[r->data.offset];
        if (other && other->data.type == r->data.type)
            _resources[numberOf({files.folder, r->file, r->data.type}) - 1].drawn =
                numberOf({files.folder, other->file, other->data.type});
    }
    if (t->_data.size() > kMostDataWords) {
        log::warning("%s: its data is too large to be right", files.folder.c_str());
        return nullptr;
    }
    t->addFlags();
    t->addRoutines();
    const int32_t first = files.properties.number("bootThread", -1);
    if (first >= 0)
        t->_first = t->stateOfName(*t, uint32_t(first));
    _order.push_back(id);
    files.loaded = std::move(t);
    return files.loaded.get();
}

void ScriptTemplates::keep(Snapshot &s) {
    std::vector<uint32_t> order = _order;
    uint32_t files = uint32_t(_resources.size());
    s(order, files);
    if (!s.isLoading())
        return;
    for (const uint32_t id : order)
        if (!find(id))
            s.fail();
    if (_resources.size() != files)
        s.fail();
}

const ScriptResource *ScriptTemplates::resource(uint32_t number) const {
    return number && number <= _resources.size() ? &_resources[number - 1] : nullptr;
}

const ScriptResource *ScriptTemplates::drawnBy(uint32_t number) const {
    const ScriptResource *given = resource(number);
    return given ? resource(given->drawn) : nullptr;
}

uint32_t ScriptTemplates::numberOf(const ScriptResource &resource) {
    if (resource.file.empty())
        return 0;
    uint32_t &number = _resourceNumbers[resource.path()];
    if (!number) {
        _resources.push_back(resource);
        number = uint32_t(_resources.size());
    }
    return number;
}

} // namespace reluva::gamepp
