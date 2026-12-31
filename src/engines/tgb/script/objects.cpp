// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/objects.h"

#include "engines/tgb/script/machine.h"
#include "engines/tgb/script/values.h"

#include <algorithm>
#include <utility>

namespace reluva::tgb {

namespace {

// The program has as many objects of its own by the time that scripts run.
constexpr uint32_t kFirstId = 1027;
constexpr uint32_t kRootId = 0xffffffff;

template<typename T>
void eraseOne(std::vector<T *> &from, const Object &object) {
    from.erase(std::remove(from.begin(), from.end(), &object), from.end());
}

} // namespace

Objects::Objects(Machine &machine) : _machine(machine), _nextId(kFirstId) {
    _root = std::make_unique<SetObject>(machine.names().add("SimGroup"), true);
    _root->_id = kRootId;
    _root->_space = &machine.space("SimGroup");
    rename(*_root, machine.names().add("RootGroup"));
}

Objects::~Objects() = default;

uint32_t Objects::add(std::unique_ptr<Object> object, Name name, Namespace *space) {
    Object &added = *object;
    const uint32_t id = _nextId++;
    added._id = id;
    added._space = space;
    _objects.emplace(id, std::move(object));
    rename(added, name);
    put(added, *_root);
    added.onAdd(_machine);
    return id;
}

void Objects::remove(Object &object) {
    // One can be told to go again by what it does as it goes.
    if (object._isLeaving || &object == _root.get())
        return;
    object._isLeaving = true;
    auto *const set = dynamic_cast<SetObject *>(&object);
    if (set && set->leavesFirst())
        object.onRemove(_machine);
    if (set && set->_isGroup) {
        while (!set->_members.empty()) {
            Object &last = *set->_members.back();
            if (!set->leavesFirst() || last._isLeaving)
                takeOut(last, *set);
            remove(last);
        }
    }
    if (!set || !set->leavesFirst())
        object.onRemove(_machine);
    if (set)
        while (!set->_members.empty())
            takeOut(*set->_members.back(), *set);
    while (!object._sets.empty())
        takeOut(object, *object._sets.back());
    forgetName(object);
    const auto held = _objects.find(object._id);
    _gone.push_back(std::move(held->second));
    _objects.erase(held);
}

Object *Objects::find(std::string_view text) const {
    if (!text.empty() && text[0] >= '0' && text[0] <= '9')
        return find(uint32_t(textInteger(text)));
    const Name name = _machine.names().find(text);
    const auto found = name ? _byName.find(name) : _byName.end();
    return found == _byName.end() || found->second.empty() ? nullptr : found->second.back();
}

Object *Objects::find(uint32_t id) const {
    const auto found = _objects.find(id);
    return found == _objects.end() ? nullptr : found->second.get();
}

void Objects::forgetName(Object &object) {
    if (!object._name)
        return;
    eraseOne(_byName[object._name], object);
    object._name = nullptr;
}

void Objects::rename(Object &object, Name name) {
    forgetName(object);
    if (!name || name->empty())
        return;
    object._name = name;
    _byName[name].push_back(&object);
}

void Objects::put(Object &object, SetObject &set) {
    // One that's emptying itself would never be done.
    if (set._isLeaving)
        return;
    if (set.has(object) || &object == _root.get() || (set._isGroup && &object == &set))
        return;
    if (set._isGroup) {
        if (object._group)
            takeOut(object, *object._group);
        object._group = &set;
    }
    set._members.push_back(&object);
    object._sets.push_back(&set);
    set.onMemberAdded(object);
}

void Objects::takeOut(Object &object, SetObject &set) {
    if (!set.has(object))
        return;
    eraseOne(set._members, object);
    eraseOne(object._sets, set);
    if (object._group == &set)
        object._group = nullptr;
    set.onMemberRemoved(object);
}

bool SetObject::has(const Object &object) const {
    return std::find(_members.begin(), _members.end(), &object) != _members.end();
}

void SetObject::bringToFront(Object &object) {
    if (!has(object))
        return;
    eraseOne(_members, object);
    _members.insert(_members.begin(), &object);
}

void SetObject::pushToBack(Object &object) {
    if (!has(object))
        return;
    eraseOne(_members, object);
    _members.push_back(&object);
}

void SetObject::moveBefore(Object &object, Object &before) {
    if (&object == &before || !has(object) || !has(before))
        return;
    eraseOne(_members, object);
    _members.insert(std::find(_members.begin(), _members.end(), &before), &object);
}

std::string Object::field(Machine &machine, Name name, std::string_view index) const {
    const Name whole = index.empty() ? name : machine.names().find(*name + std::string(index));
    const auto found = std::find_if(_fields.begin(), _fields.end(), [&](const auto &f) { return f.first == whole; });
    return found == _fields.end() ? std::string() : found->second;
}

void Object::setField(Machine &machine, Name name, std::string_view index, const std::string &value) {
    const Name whole = index.empty() ? name : machine.names().add(*name + std::string(index));
    const auto found = std::find_if(_fields.begin(), _fields.end(), [&](const auto &f) { return f.first == whole; });
    if (found != _fields.end() && value.empty())
        _fields.erase(found);
    else if (found != _fields.end())
        found->second = value;
    else if (!value.empty())
        _fields.emplace_back(whole, value);
}

void Object::copyFields(Machine &machine, const Object &from) {
    for (const auto &[name, value] : from.ownFields())
        setField(machine, name, "", value);
}

void Object::linkNames(Machine &machine, Name theClass, Name superClass) {
    // Its name's functions come first, then its class's, then its super class's.
    for (const Name part : {superClass, theClass, name()})
        if (part && machine.link(*part, *space()))
            setSpace(&machine.space(*part));
}

void Object::unlinkNames(Machine &machine, Name theClass, Name superClass) const {
    // The fields say what was linked, though a link may have failed or they
    // may have changed since. One that isn't under what it should be is
    // complained of, and tried with the next, as the program does it.
    Name child = nullptr;
    for (const Name part : {name(), theClass, superClass, className()}) {
        if (!part)
            continue;
        if (!child || machine.unlink(*child, machine.space(*part)))
            child = part;
    }
}

std::string ScriptObject::field(Machine &machine, Name name, std::string_view index) const {
    if (name == machine.words().className)
        return _class ? *_class : "";
    if (name == machine.words().superClassName)
        return _superClass ? *_superClass : "";
    return Object::field(machine, name, index);
}

void ScriptObject::setField(Machine &machine, Name name, std::string_view index, const std::string &value) {
    if (name == machine.words().className)
        _class = value.empty() ? nullptr : machine.names().add(value);
    else if (name == machine.words().superClassName)
        _superClass = value.empty() ? nullptr : machine.names().add(value);
    else
        Object::setField(machine, name, index, value);
}

void ScriptObject::onAdd(Machine &machine) {
    linkNames(machine, _class, _superClass);
    machine.callMethod(*this, "onAdd", {});
}

void ScriptObject::onRemove(Machine &machine) {
    machine.callMethod(*this, "onRemove", {});
    unlinkNames(machine, _class, _superClass);
}

bool FileObject::openForRead(Machine &machine, const std::string &name) {
    close(machine);
    const auto contents = machine.files().read(machine.expandPath(name));
    if (!contents)
        return false;
    _contents.assign(contents->begin(), contents->end());
    return true;
}

bool FileObject::openForWrite(Machine &machine, const std::string &name, bool append) {
    close(machine);
    const std::string path = machine.expandPath(name);
    const auto contents = append ? machine.files().read(path) : std::nullopt;
    if (contents)
        _contents.assign(contents->begin(), contents->end());
    // It's there from now on, even if the script never closes it.
    if (!machine.files().write(path, _contents)) {
        _contents.clear();
        return false;
    }
    _name = path;
    _isWriting = true;
    return true;
}

void FileObject::close(Machine &machine) {
    if (_isWriting)
        machine.files().write(_name, _contents);
    _isWriting = false;
    _contents.clear();
    _at = 0;
}

std::string FileObject::readLine() {
    if (isAtEnd())
        return {};
    const size_t end = std::min(_contents.find('\n', _at), _contents.size());
    std::string line = _contents.substr(_at, end - _at);
    _at = end + 1;
    // A decrypted file ends in zeros, and a text at its first.
    line.resize(std::min(line.find('\0'), line.size()));
    if (!line.empty() && line.back() == '\r')
        line.pop_back();
    return line;
}

void FileObject::writeLine(const std::string &line) {
    if (_isWriting)
        _contents += line + "\r\n";
}

} // namespace reluva::tgb
