// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/director/formats/score.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace reluva::director {

/** A name used as a value: `#mouseUp`. Two are the same in any case. */
struct Symbol {
    std::string name;
};

/** `point(x, y)`. */
struct StagePoint {
    int x = 0;
    int y = 0;
};

/** `sprite n`: a channel, whatever is in it. */
struct SpriteRef {
    int channel = 0;
};

/** What scripts hold and call by its name: a behaviour, or an Xtra's object. */
class Object {
public:
    virtual ~Object() = default;
};

class Value;

/** A list. Every variable that holds it holds the same one. */
struct List {
    std::vector<Value> items;
};

/** A list of properties, in the order they were given. */
struct PropertyList {
    std::vector<std::pair<Value, Value>> items;

    /** The value of a property given as a symbol, in any case; null if it isn't there. */
    const Value *find(const std::string &name) const;
};

/** A bitmap's picture, as `the picture of member`. */
using PictureValue = std::shared_ptr<const Surface>;

/**
 * A value of Lingo (docs/engines/director/systems/lingo.md#values). There are
 * no numbers with a fraction: no script read uses one.
 */
class Value {
public:
    using Data =
        std::variant<std::monostate, int32_t, std::string, Symbol, StagePoint, MemberRef, SpriteRef,
                     std::shared_ptr<List>, std::shared_ptr<PropertyList>, std::shared_ptr<Object>, PictureValue>;

    /** Void, or what is given. */
    ///@{
    Value() = default;
    Value(int32_t number) : _data(number) {}
    Value(std::string text) : _data(std::move(text)) {}
    Value(const char *text) : _data(std::string(text)) {}
    Value(Symbol symbol) : _data(std::move(symbol)) {}
    Value(StagePoint point) : _data(point) {}
    Value(MemberRef member) : _data(member) {}
    Value(SpriteRef sprite) : _data(sprite) {}
    Value(std::shared_ptr<List> list) : _data(std::move(list)) {}
    Value(std::shared_ptr<PropertyList> list) : _data(std::move(list)) {}
    Value(std::shared_ptr<Object> object) : _data(std::move(object)) {}
    Value(PictureValue picture) : _data(std::move(picture)) {}
    ///@}

    bool isVoid() const { return std::holds_alternative<std::monostate>(_data); }
    /** What it is if it is a `T`, one of Data's; else null. */
    template<typename T>
    const T *as() const {
        return std::get_if<T>(&_data);
    }
    /** The object it is, if it is a `T`; else null. */
    template<typename T>
    std::shared_ptr<T> object() const {
        const auto *found = as<std::shared_ptr<Object>>();
        return found ? std::dynamic_pointer_cast<T>(*found) : nullptr;
    }

    /** As a number: a text's if it is one, else 0. */
    int32_t number() const;
    /** As text, as `&` joins it. */
    std::string text() const;
    /** Whether `if` takes it as true: any number but 0. */
    bool isTrue() const { return number() != 0; }

private:
    Data _data;
};

/** Whether `=` holds: numbers with texts that are numbers, and texts in any case. */
bool equal(const Value &a, const Value &b);
/** Whether `a < b`: as numbers if both are, else as texts in any case. */
bool less(const Value &a, const Value &b);

/** What an operation does with each number, or with each part of a point. */
enum class Operation { kAdd, kSubtract, kMultiply };
Value calculate(Operation what, const Value &a, const Value &b);

/**
 * The value a text describes, as Lingo's `value()` and as a behaviour's
 * settings are written: a number, a text in quotes, a symbol, a list, or
 * "(member 66 of castLib 1)". Void if it's none of them.
 */
Value parseValue(const std::string &text);

} // namespace reluva::director
