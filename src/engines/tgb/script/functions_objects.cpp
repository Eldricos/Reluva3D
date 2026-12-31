// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/machine.h"
#include "engines/tgb/script/values.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>

// The program's classes that aren't of the screen, and what's called on them.

namespace reluva::tgb {

namespace {

constexpr size_t kAny = Machine::kAnyNumber;

// A method of a class of objects that is a class of ours.
template<typename T>
Function::Method on(std::function<Answer(Machine &, T &, const Arguments &)> run) {
    return [run](Machine &machine, Object &object, const Arguments &a) -> Answer {
        T *const as = dynamic_cast<T *>(&object);
        return as ? run(machine, *as, a) : Answer();
    };
}

template<typename T>
std::unique_ptr<Object> make(Name className) {
    return std::make_unique<T>(className);
}

void addCommonMethods(Machine &machine) {
    const auto add = [&](std::string_view name, size_t least, size_t most, const Function::Method &run) {
        machine.addMethod("SimObject", name, least, most, run);
    };
    add("delete", 0, 0, [](Machine &m, Object &object, const Arguments &) -> Answer {
        m.objects().remove(object);
        return {};
    });
    add("getId", 0, 0, [](Machine &, Object &object, const Arguments &) -> Answer { return int32_t(object.id()); });
    add("getName", 0, 0,
        [](Machine &, Object &object, const Arguments &) -> Answer { return object.name() ? *object.name() : ""; });
    add("setName", 1, 1, [](Machine &m, Object &object, const Arguments &a) -> Answer {
        m.objects().rename(object, m.names().add(a[0]));
        return {};
    });
    add("getClassName", 0, 0,
        [](Machine &, Object &object, const Arguments &) -> Answer { return *object.className(); });
    add("isMemberOfClass", 1, 1,
        [](Machine &m, Object &object, const Arguments &a) -> Answer { return m.isClass(*object.className(), a[0]); });
    add("isMethod", 1, 1,
        [](Machine &m, Object &object, const Arguments &a) -> Answer { return m.findMethod(object, a[0]) != nullptr; });
    add("getGroup", 0, 0, [](Machine &, Object &object, const Arguments &) -> Answer {
        return object.group() ? int32_t(object.group()->id()) : -1;
    });
    add("schedule", 2, kAny, [](Machine &m, Object &object, const Arguments &a) -> Answer {
        return m.schedule(textInteger(a[0]), &object, true, Arguments(a.begin() + 1, a.end()));
    });

    add("getFieldValue", 1, 1, [](Machine &m, Object &object, const Arguments &a) -> Answer {
        return object.field(m, m.names().add(a[0]), "");
    });
    add("setFieldValue", 2, 2, [](Machine &m, Object &object, const Arguments &a) -> Answer {
        object.setField(m, m.names().add(a[0]), "", a[1]);
        return true;
    });
    add("getDynamicFieldCount", 0, 0,
        [](Machine &, Object &object, const Arguments &) -> Answer { return int32_t(object.ownFields().size()); });
    add("getDynamicField", 1, 1, [](Machine &m, Object &object, const Arguments &a) -> Answer {
        const auto index = size_t(uint32_t(textInteger(a[0])));
        if (index >= object.ownFields().size()) {
            m.log(Machine::Tone::kWarning, "Invalid dynamic field index passed to SimObject::getDynamicField!");
            return {};
        }
        const auto &[name, value] = object.ownFields()[index];
        return *name + "\t" + value;
    });
    add("getInternalName", 0, 0, [](Machine &m, Object &object, const Arguments &) -> Answer {
        return object.field(m, m.names().add("internalName"), "");
    });
    add("setInternalName", 1, 1, [](Machine &m, Object &object, const Arguments &a) -> Answer {
        object.setField(m, m.names().add("internalName"), "", a[0]);
        return {};
    });
}

void addSetMethods(Machine &machine) {
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         std::function<Answer(Machine &, SetObject &, const Arguments &)> run) {
        machine.addMethod("SimSet", name, least, most, on<SetObject>(std::move(run)));
    };
    add("getCount", 0, 0,
        [](Machine &, SetObject &set, const Arguments &) -> Answer { return int32_t(set.members().size()); });
    add("getObject", 1, 1, [](Machine &m, SetObject &set, const Arguments &a) -> Answer {
        const auto index = size_t(uint32_t(textInteger(a[0])));
        if (index < set.members().size())
            return int32_t(set.members()[index]->id());
        m.log(Machine::Tone::kError, "Set::getObject index out of range.");
        return -1;
    });
    add("isMember", 1, 1, [](Machine &m, SetObject &set, const Arguments &a) -> Answer {
        const Object *const object = m.objects().find(a[0]);
        return object && set.has(*object);
    });
    add("add", 1, kAny, [](Machine &m, SetObject &set, const Arguments &a) -> Answer {
        for (const std::string &which : a) {
            if (Object *const object = m.objects().find(which))
                m.objects().put(*object, set);
            else
                m.log(Machine::Tone::kPlain, "Set::add: Object \"" + which + "\" doesn't exist");
        }
        return {};
    });
    add("remove", 1, kAny, [](Machine &m, SetObject &set, const Arguments &a) -> Answer {
        for (const std::string &which : a) {
            Object *const object = m.objects().find(which);
            if (object && set.has(*object))
                m.objects().takeOut(*object, set);
            else
                m.log(Machine::Tone::kPlain, "Set::remove: Object \"" + which + "\" does not exist in set");
        }
        return {};
    });
    add("clear", 0, 0, [](Machine &m, SetObject &set, const Arguments &) -> Answer {
        while (!set.members().empty())
            m.objects().takeOut(*set.members().back(), set);
        return {};
    });
    const auto addMove = [&](std::string_view name, void (SetObject::*move)(Object &)) {
        add(name, 1, 1, [move](Machine &m, SetObject &set, const Arguments &a) -> Answer {
            if (Object *const object = m.objects().find(a[0]))
                (set.*move)(*object);
            return {};
        });
    };
    addMove("bringToFront", &SetObject::bringToFront);
    addMove("pushToBack", &SetObject::pushToBack);
    add("reorderChild", 2, 2, [](Machine &m, SetObject &set, const Arguments &a) -> Answer {
        Object *const object = m.objects().find(a[0]);
        Object *const before = m.objects().find(a[1]);
        if (object && before)
            set.moveBefore(*object, *before);
        return {};
    });
}

void addFileMethods(Machine &machine) {
    const auto add = [&](std::string_view name, size_t count,
                         std::function<Answer(Machine &, FileObject &, const Arguments &)> run) {
        machine.addMethod("FileObject", name, count, count, on<FileObject>(std::move(run)));
    };
    add("openForRead", 1,
        [](Machine &m, FileObject &file, const Arguments &a) -> Answer { return file.openForRead(m, a[0]); });
    add("openForWrite", 1,
        [](Machine &m, FileObject &file, const Arguments &a) -> Answer { return file.openForWrite(m, a[0], false); });
    add("openForAppend", 1,
        [](Machine &m, FileObject &file, const Arguments &a) -> Answer { return file.openForWrite(m, a[0], true); });
    add("close", 0, [](Machine &m, FileObject &file, const Arguments &) -> Answer {
        file.close(m);
        return {};
    });
    add("isEOF", 0, [](Machine &, FileObject &file, const Arguments &) -> Answer { return file.isAtEnd(); });
    add("readLine", 0, [](Machine &, FileObject &file, const Arguments &) -> Answer { return file.readLine(); });
    add("writeLine", 1, [](Machine &, FileObject &file, const Arguments &a) -> Answer {
        file.writeLine(a[0]);
        return {};
    });
}

} // namespace

void addObjectClasses(Machine &machine) {
    machine.addClass("SimObject", "", make<Object>);
    machine.addClass("SimSet", "SimObject",
                     [](Name className) { return std::make_unique<SetObject>(className, false); });
    machine.addClass("SimGroup", "SimSet", [](Name className) { return std::make_unique<SetObject>(className, true); });
    machine.addClass("SimDataBlock", "SimObject", make<Object>);
    machine.addClass("ScriptObject", "SimObject", make<ScriptObject>);
    machine.addClass("FileObject", "SimObject", make<FileObject>);
    machine.addFunction("isObject", 1, 1,
                        [](Machine &m, const Arguments &a) -> Answer { return m.objects().find(a[0]) != nullptr; });
    addCommonMethods(machine);
    addSetMethods(machine);
    addFileMethods(machine);
}

} // namespace reluva::tgb
