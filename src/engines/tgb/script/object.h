// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/script/names.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The objects that scripts make and call
// (docs/engines/tgb/games/majestymanor/systems/scripts.md, Objects).

namespace reluva::tgb {

class Machine;
class SetObject;
struct Namespace;

/** An object, as the scripts know one: its number, its name and its fields. */
class Object {
public:
    explicit Object(Name className) : _className(className) {}
    virtual ~Object() = default;
    Object(const Object &) = delete;
    Object &operator=(const Object &) = delete;

    uint32_t id() const { return _id; } ///< 0 until it's registered.
    Name className() const { return _className; }
    Name name() const { return _name; } ///< Null for none.
    Namespace *space() const { return _space; }
    SetObject *group() const { return _group; } ///< Null for none.

    /** A field's value; empty if it hasn't got it. An array's elements are fields of their own. */
    virtual std::string field(Machine &machine, Name name, std::string_view index) const;
    virtual void setField(Machine &machine, Name name, std::string_view index, const std::string &value);
    /** The scripts' own fields, in the order they were made. */
    const std::vector<std::pair<Name, std::string>> &ownFields() const { return _fields; }
    /** Takes the values of another's fields. */
    virtual void copyFields(Machine &machine, const Object &from);

    /** Once it's in the machine, and before it is out of it. */
    ///@{
    virtual void onAdd(Machine &machine) { (void)machine; }
    virtual void onRemove(Machine &machine) { (void)machine; }
    ///@}

protected:
    void setSpace(Namespace *space) { _space = space; }
    /** Gives it the functions of its name, and of the classes that its fields say; and takes them back. */
    ///@{
    void linkNames(Machine &machine, Name theClass, Name superClass);
    void unlinkNames(Machine &machine, Name theClass, Name superClass) const;
    ///@}

private:
    friend class Objects;

    uint32_t _id = 0;
    Name _className;
    Name _name = nullptr;
    Namespace *_space = nullptr;
    SetObject *_group = nullptr;
    std::vector<SetObject *> _sets; // that it's in, its group among them
    std::vector<std::pair<Name, std::string>> _fields;
    bool _isLeaving = false;
};

/** SimSet, a list of objects; and SimGroup, whose objects are in no other group and go with it. */
class SetObject : public Object {
public:
    SetObject(Name className, bool isGroup) : Object(className), _isGroup(isGroup) {}

    bool isGroup() const { return _isGroup; }
    const std::vector<Object *> &members() const { return _members; }
    bool has(const Object &object) const;
    void bringToFront(Object &object);
    void pushToBack(Object &object);
    /** Puts one before another; both have to be in it. */
    void moveBefore(Object &object, Object &before);

protected:
    /** Whether it's told that it goes before its members are, and not after. */
    virtual bool leavesFirst() const { return false; }
    /** Once an object is in, and once it's out. */
    ///@{
    virtual void onMemberAdded(Object &object) { (void)object; }
    virtual void onMemberRemoved(Object &object) { (void)object; }
    ///@}

private:
    friend class Objects;

    std::vector<Object *> _members;
    bool _isGroup;
};

/** ScriptObject: one that is only what the scripts make of it. Its fields `class` and `superClass` give it functions. */
class ScriptObject : public Object {
public:
    using Object::Object;

    std::string field(Machine &machine, Name name, std::string_view index) const override;
    void setField(Machine &machine, Name name, std::string_view index, const std::string &value) override;
    void onAdd(Machine &machine) override;
    void onRemove(Machine &machine) override;

private:
    Name _class = nullptr;
    Name _superClass = nullptr;
};

/** FileObject: a file of text, a line at a time. */
class FileObject : public Object {
public:
    using Object::Object;

    bool openForRead(Machine &machine, const std::string &name);
    /** `append` keeps what the file has. */
    bool openForWrite(Machine &machine, const std::string &name, bool append);
    void close(Machine &machine);
    bool isAtEnd() const { return _isWriting || _at >= _contents.size(); }
    std::string readLine();
    void writeLine(const std::string &line);
    void onRemove(Machine &machine) override { close(machine); }

private:
    std::string _name; // of the file being written
    std::string _contents;
    size_t _at = 0;
    bool _isWriting = false;
};

} // namespace reluva::tgb
