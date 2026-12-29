// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::ishell {

struct Object;

/** What a property is set to. */
struct Value {
    /** Which of the fields below holds it. */
    enum class Kind {
        kNone,
        kInteger,
        kReal,
        kString,
        kWord,   ///< A bare name: true, a mode, another object of the document.
        kData,   ///< { }: 32-bit numbers.
        kList,   ///< [ ]
        kObject, ///< One written in place.
    };
    Kind kind = Kind::kNone;
    double number = 0;
    std::string text; ///< A string's or a word's; any byte may be in a string.
    /** A string's place in the document's text, its quotes included, for writing another in its place. */
    size_t at = 0;
    size_t size = 0;
    std::vector<uint32_t> data;
    std::vector<Value> list;
    std::shared_ptr<Object> object;

    /** Whether it's the bare name. */
    bool is(std::string_view word) const { return kind == Kind::kWord && text == word; }
};

/** An object of a document: an element, an event, a command. */
struct Object {
    std::string type; ///< Its class: cBox, cMouseDownEvent...
    std::string name; ///< Its name in the document (oRoot1); empty for one written in place.
    int line = 0;
    std::vector<std::pair<std::string, Value>> properties;

    /** A property's value, the last if it's set twice; of kind kNone if it isn't set. */
    const Value &get(std::string_view property) const;
    /** One as text, a number (cut to a whole one) or a yes or no; `otherwise` if it isn't set as such. */
    ///@{
    std::string text(std::string_view property, const std::string &otherwise = {}) const;
    int number(std::string_view property, int otherwise = 0) const;
    double real(std::string_view property, double otherwise = 0) const;
    bool flag(std::string_view property, bool otherwise = false) const;
    ///@}
    /** One as a script sees it, as text: a number's digits too. */
    std::string written(std::string_view property) const;
};

/** A document (docs/engines/ishell/games/crystalkey/formats/documents.md): its objects, by name. */
struct Document {
    std::vector<std::shared_ptr<Object>> objects;

    /** The object it's for: the one marked as its module. */
    std::shared_ptr<Object> root;
    /** One by its name; null without one. */
    std::shared_ptr<Object> find(std::string_view name) const;
};

/** Reads a document's text; the error says on which line. */
Error parseDocument(std::string_view text, Document &out);

} // namespace reluva::ishell
