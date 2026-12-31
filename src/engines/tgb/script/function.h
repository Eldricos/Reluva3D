// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/script/names.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// The functions that scripts call: what they're given and give back, and
// where they're found.

namespace reluva::tgb {

class Machine;
class Object;

using Arguments = std::vector<std::string>;

/** What a function of the program's gives a script: a number stays one until it's wanted as text. */
struct Answer {
    enum class Kind { kText, kInteger, kNumber };

    Answer() = default;
    Answer(std::string value) : text(std::move(value)) {}
    Answer(const char *value) : text(value) {}
    Answer(int32_t value) : kind(Kind::kInteger), integer(value) {}
    Answer(bool value) : kind(Kind::kInteger), integer(value ? 1 : 0) {}
    Answer(float value) : kind(Kind::kNumber), number(value) {}

    Kind kind = Kind::kText;
    std::string text;
    int32_t integer = 0;
    float number = 0;

    std::string toText() const;
    double toNumber() const;
    int64_t toInteger() const;
};

/** A script made ready to run (machine.cpp). */
struct LoadedScript;

/** A function that scripts can call: a script's own, or one of the program's. */
struct Function {
    using Native = std::function<Answer(Machine &, const Arguments &)>;
    using Method = std::function<Answer(Machine &, Object &, const Arguments &)>;

    /** A script's: its script, and where its declaration is in it. */
    ///@{
    std::shared_ptr<const LoadedScript> program;
    size_t start = 0;
    ///@}

    /** The program's: one of these, and how many arguments it takes, without the object. */
    ///@{
    Native native;
    Method method;
    size_t least = 0;
    size_t most = 0;
    ///@}
};

/**
 * Functions that are called on an object: those of a class of the program's,
 * or of a name that scripts give one. What it hasn't, its parent may have.
 */
struct Namespace {
    Name name = nullptr;
    Namespace *parent = nullptr;
    int links = 0; ///< How many objects have put it under its parent.
    std::map<Name, Function> functions;
};

} // namespace reluva::tgb
