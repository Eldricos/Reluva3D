// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/lingo/built_in.h"

#include "common/text.h"
#include "engines/director/lingo/interpreter.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace reluva::director {

namespace {

const Value &argument(const std::vector<Value> &arguments, size_t at) {
    static const Value kNone;
    return at < arguments.size() ? arguments[at] : kNone;
}

/** The list that is the first argument; null, and a failure, if it is none. */
const List *listIn(Interpreter &interpreter, const std::string &name, const std::vector<Value> &arguments) {
    const auto *list = argument(arguments, 0).as<std::shared_ptr<List>>();
    if (!list)
        interpreter.fail(name + " is asked of what is no list");
    return list ? list->get() : nullptr;
}

/** The place of `needle` in `text` in any case, from 1; 0 if it isn't there. */
int offsetOf(const std::string &needle, const std::string &text) {
    const size_t at = text::toLower(text).find(text::toLower(needle));
    return needle.empty() || at == std::string::npos ? 0 : int(at) + 1;
}

} // namespace

ChunkExpression popChunk(std::vector<Value> &stack) {
    const auto pop = [&stack] {
        const int number = stack.back().number();
        stack.pop_back();
        return number;
    };
    ChunkExpression what;
    for (ChunkRange *range : {&what.lines, &what.items, &what.words, &what.chars}) {
        range->last = pop();
        range->first = pop();
    }
    return what;
}

bool callBuiltIn(Interpreter &interpreter, const std::string &name, const std::vector<Value> &arguments,
                 Value &result) {
    const Value &first = argument(arguments, 0);
    const Value &second = argument(arguments, 1);
    if (name == "value") {
        result = first.as<std::string>() ? parseValue(*first.as<std::string>()) : first;
    } else if (name == "abs") {
        const int32_t number = first.number();
        result = number < 0 ? calculate(Operation::kSubtract, 0, number) : Value(number);
    } else if (name == "point") {
        result = StagePoint{first.number(), second.number()};
    } else if (name == "list") {
        auto list = std::make_shared<List>();
        list->items = arguments;
        result = list;
    } else if (name == "getpos") {
        if (const List *list = listIn(interpreter, name, arguments)) {
            const auto found = std::find_if(list->items.begin(), list->items.end(),
                                            [&](const Value &each) { return equal(each, second); });
            result = found == list->items.end() ? 0 : int32_t(found - list->items.begin()) + 1;
        }
    } else if (name == "getat") {
        if (const List *list = listIn(interpreter, name, arguments)) {
            const int32_t at = second.number();
            if (at < 1 || size_t(at) > list->items.size())
                interpreter.fail("getAt is asked for item " + std::to_string(at) + " of " +
                                 std::to_string(list->items.size()));
            else
                result = list->items[size_t(at) - 1];
        }
    } else if (name == "chars") {
        ChunkExpression what;
        what.chars = {std::max(second.number(), 1), argument(arguments, 2).number()};
        result = what.chars.last < what.chars.first ? std::string() : takeChunk(first.text(), what);
    } else if (name == "offset") {
        result = offsetOf(first.text(), second.text());
    } else if (name == "voidp") {
        result = first.isVoid();
    } else if (name == "objectp") {
        result = first.as<std::shared_ptr<Object>>() || first.as<std::shared_ptr<List>>() ||
                 first.as<std::shared_ptr<PropertyList>>();
    } else {
        return false;
    }
    return true;
}

} // namespace reluva::director
