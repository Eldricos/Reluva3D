// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/painter.h"
#include "engines/tgb/script/machine.h"
#include "engines/tgb/script/objects.h"
#include "engines/tgb/script/values.h"
#include "graphics/draw.h"

#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reluva::tgb {

/** Two numbers of a control's: where it is, or its size. */
Point textPoint(std::string_view text, Point otherwise);
std::string pointText(Point point);
/** "red green blue" and perhaps a fourth, how much it covers. What the text hasn't got stays as it is in `otherwise`. */
Colour textColour(std::string_view text, Colour otherwise);
std::string colourText(Colour colour);
/** Whether a field's text is true: "true", or a number that isn't 0. */
bool textTruth(std::string_view text);

/** A path that a script wrote, kept in full: "./" is the script's own folder. */
struct PathName {
    std::string path;
};

/** The fields that the program itself gives the objects of a class. Any other is a script's own. */
class Fields {
public:
    struct Field {
        std::function<std::string(const Object &object, std::string_view index)> read;
        std::function<void(Object &object, std::string_view index, const std::string &value)> write;
        int count = 1; ///< Of an array's elements.
    };

    explicit Fields(Machine &machine) : _machine(machine) {}

    const Field *find(Name name) const;
    const std::unordered_map<Name, Field> &all() const { return _fields; }
    void add(std::string_view name, Field field);
    /** One that is kept in a member, as text in the way of the member's type. */
    ///@{
    template<typename T>
    void add(std::string_view name, int T::*member);
    template<typename T>
    void add(std::string_view name, float T::*member);
    template<typename T>
    void add(std::string_view name, bool T::*member);
    template<typename T>
    void add(std::string_view name, Name T::*member);
    template<typename T>
    void add(std::string_view name, std::string T::*member);
    template<typename T>
    void add(std::string_view name, PathName T::*member);
    template<typename T>
    void add(std::string_view name, Point T::*member);
    template<typename T>
    void add(std::string_view name, Colour T::*member);
    ///@}
    /** One that is one of some words, kept as its place among them; any other word is the first. */
    template<typename T>
    void add(std::string_view name, int T::*member, const std::vector<std::string> &words);

    Machine &machine() const { return _machine; }

private:
    template<typename T, typename V, typename Read, typename Write>
    void addMember(std::string_view name, V T::*member, Read read, Write write) {
        add(name, Field{[member, read](const Object &object, std::string_view) {
                            return read(static_cast<const T &>(object).*member);
                        },
                        [member, write](Object &object, std::string_view, const std::string &value) {
                            write(static_cast<T &>(object).*member, value);
                        }});
    }
    static std::string wordAt(const std::vector<std::string> &words, int place);
    static int placeOf(const std::vector<std::string> &words, std::string_view word);

    Machine &_machine;
    std::unordered_map<Name, Field> _fields;
};

/** An object, or a list of them, with fields of the program's own. */
template<typename Kind>
class FieldObject : public Kind {
public:
    template<typename... Rest>
    FieldObject(Name className, const Fields &fields, Rest... rest) : Kind(className, rest...), _known(fields) {}

    std::string field(Machine &machine, Name name, std::string_view index) const override {
        const Fields::Field *const known = _known.find(name);
        return known ? known->read(*this, index) : Kind::field(machine, name, index);
    }
    void setField(Machine &machine, Name name, std::string_view index, const std::string &value) override {
        if (const Fields::Field *const known = _known.find(name))
            known->write(*this, index, value);
        else
            Kind::setField(machine, name, index, value);
    }
    void copyFields(Machine &machine, const Object &from) override {
        for (const auto &[name, known] : _known.all())
            for (int n = 0; n < known.count; n++) {
                const std::string index = known.count > 1 ? integerText(n) : "";
                known.write(*this, index, from.field(machine, name, index));
            }
        Kind::copyFields(machine, from);
    }

protected:
    Machine &machine() const { return _known.machine(); }

private:
    const Fields &_known;
};

template<typename T>
void Fields::add(std::string_view name, int T::*member) {
    addMember(
        name, member, [](int value) { return integerText(value); },
        [](int &value, const std::string &text) { value = textInteger(text); });
}

template<typename T>
void Fields::add(std::string_view name, float T::*member) {
    addMember(
        name, member, [](float value) { return numberText(value); },
        [](float &value, const std::string &text) { value = textNumber(text); });
}

template<typename T>
void Fields::add(std::string_view name, bool T::*member) {
    addMember(
        name, member, [](bool value) { return std::string(value ? "1" : "0"); },
        [](bool &value, const std::string &text) { value = textTruth(text); });
}

template<typename T>
void Fields::add(std::string_view name, Name T::*member) {
    addMember(
        name, member, [](Name value) { return value ? *value : std::string(); },
        [&names = _machine.names()](Name &value, const std::string &text) {
            value = text.empty() ? nullptr : names.add(text);
        });
}

template<typename T>
void Fields::add(std::string_view name, std::string T::*member) {
    addMember(
        name, member, [](const std::string &value) { return value; },
        [](std::string &value, const std::string &text) { value = text; });
}

template<typename T>
void Fields::add(std::string_view name, PathName T::*member) {
    addMember(
        name, member, [](const PathName &value) { return value.path; },
        [&machine = _machine](PathName &value, const std::string &text) { value.path = machine.expandPath(text); });
}

template<typename T>
void Fields::add(std::string_view name, Point T::*member) {
    addMember(
        name, member, [](Point value) { return pointText(value); },
        [](Point &value, const std::string &text) { value = textPoint(text, value); });
}

template<typename T>
void Fields::add(std::string_view name, Colour T::*member) {
    addMember(
        name, member, [](Colour value) { return colourText(value); },
        [](Colour &value, const std::string &text) { value = textColour(text, value); });
}

template<typename T>
void Fields::add(std::string_view name, int T::*member, const std::vector<std::string> &words) {
    addMember(
        name, member, [words](int value) { return wordAt(words, value); },
        [words](int &value, const std::string &text) { value = placeOf(words, text); });
}

} // namespace reluva::tgb
