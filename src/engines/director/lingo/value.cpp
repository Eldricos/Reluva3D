// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/lingo/value.h"

#include "common/text.h"

#include <cctype>
#include <charconv>
#include <cstddef>
#include <optional>
#include <string_view>

namespace reluva::director {

namespace {

bool isSpace(char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

/** The number a text is, with nothing but spaces around it. */
std::optional<int32_t> numberIn(std::string_view text) {
    while (!text.empty() && isSpace(text.front()))
        text.remove_prefix(1);
    while (!text.empty() && isSpace(text.back()))
        text.remove_suffix(1);
    int32_t number = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (text.empty() || error != std::errc() || end != text.data() + text.size())
        return std::nullopt;
    return number;
}

/** What a value is where numbers are compared; nothing for a text that isn't one. */
std::optional<int32_t> asNumber(const Value &value) {
    if (const auto *number = value.as<int32_t>())
        return *number;
    if (const auto *text = value.as<std::string>())
        return numberIn(*text);
    return std::nullopt;
}

int32_t calculateNumbers(Operation what, int32_t a, int32_t b) {
    // Past 32 bits it wraps round, as the processor does.
    const auto x = uint32_t(a);
    const auto y = uint32_t(b);
    switch (what) {
    case Operation::kAdd:
        return int32_t(x + y);
    case Operation::kSubtract:
        return int32_t(x - y);
    case Operation::kMultiply:
        return int32_t(x * y);
    }
    return 0;
}

/** Reads a value written as text. */
class Parser {
public:
    explicit Parser(const std::string &text) : _text(text) {}

    /** The whole text as a value; nothing if it isn't one. */
    std::optional<Value> all() {
        std::optional<Value> found = value(0);
        skipSpaces();
        return _at == _text.size() ? found : std::nullopt;
    }

private:
    static constexpr int kDeepest = 32; // lists in lists: against a file made to run out of stack

    void skipSpaces() {
        while (_at < _text.size() && isSpace(_text[_at]))
            ++_at;
    }
    bool take(char c) {
        skipSpaces();
        if (_at >= _text.size() || _text[_at] != c)
            return false;
        ++_at;
        return true;
    }
    bool isAt(char c) {
        skipSpaces();
        return _at < _text.size() && _text[_at] == c;
    }
    std::string word() {
        skipSpaces();
        const size_t from = _at;
        while (_at < _text.size() && (std::isalnum(static_cast<unsigned char>(_text[_at])) || _text[_at] == '_'))
            ++_at;
        return _text.substr(from, _at - from);
    }
    bool takeWord(const char *wanted) { return text::equalsIgnoreCase(word(), wanted); }

    std::optional<int32_t> number() {
        skipSpaces();
        const size_t from = _at;
        if (_at < _text.size() && _text[_at] == '-')
            ++_at;
        while (_at < _text.size() && std::isdigit(static_cast<unsigned char>(_text[_at])))
            ++_at;
        return numberIn(std::string_view(_text).substr(from, _at - from));
    }

    std::optional<Value> value(int depth) {
        if (depth > kDeepest)
            return std::nullopt;
        if (take('"'))
            return quoted();
        if (take('#')) {
            const std::string name = word();
            return name.empty() ? std::nullopt : std::optional<Value>(Symbol{name});
        }
        if (take('['))
            return list(depth);
        if (take('('))
            return member();
        if (const std::optional<int32_t> found = number())
            return Value(*found);
        return std::nullopt;
    }

    std::optional<Value> quoted() {
        const size_t end = _text.find('"', _at);
        if (end == std::string::npos)
            return std::nullopt;
        Value found(_text.substr(_at, end - _at));
        _at = end + 1;
        return found;
    }

    std::optional<Value> member() {
        if (!takeWord("member"))
            return std::nullopt;
        const std::optional<int32_t> number = this->number();
        if (!number || !takeWord("of") || !takeWord("castLib"))
            return std::nullopt;
        const std::optional<int32_t> cast = this->number();
        if (!cast || !take(')'))
            return std::nullopt;
        return Value(MemberRef{*cast, *number});
    }

    std::optional<Value> list(int depth) {
        auto properties = std::make_shared<PropertyList>();
        if (take(':'))
            return take(']') ? std::optional<Value>(properties) : std::nullopt;
        auto items = std::make_shared<List>();
        if (take(']'))
            return Value(items);
        do {
            std::optional<Value> first = value(depth + 1);
            if (!first)
                return std::nullopt;
            if (!take(':')) {
                items->items.push_back(std::move(*first));
                continue;
            }
            std::optional<Value> second = value(depth + 1);
            if (!second)
                return std::nullopt;
            properties->items.emplace_back(std::move(*first), std::move(*second));
        } while (take(','));
        if (!take(']') || (!items->items.empty() && !properties->items.empty()))
            return std::nullopt;
        return items->items.empty() ? Value(properties) : Value(items);
    }

    const std::string &_text;
    size_t _at = 0;
};

} // namespace

const Value *PropertyList::find(const std::string &name) const {
    for (const auto &[property, value] : items) {
        const auto *symbol = property.as<Symbol>();
        if (symbol && text::equalsIgnoreCase(symbol->name, name))
            return &value;
    }
    return nullptr;
}

int32_t Value::number() const {
    return asNumber(*this).value_or(0);
}

std::string Value::text() const {
    if (const auto *number = as<int32_t>())
        return std::to_string(*number);
    if (const auto *text = as<std::string>())
        return *text;
    if (const auto *symbol = as<Symbol>())
        return symbol->name;
    if (const auto *point = as<StagePoint>())
        return "point(" + std::to_string(point->x) + ", " + std::to_string(point->y) + ")";
    if (const auto *member = as<MemberRef>())
        return "(member " + std::to_string(member->member) + " of castLib " + std::to_string(member->cast) + ")";
    if (const auto *sprite = as<SpriteRef>())
        return "(sprite " + std::to_string(sprite->channel) + ")";
    return {};
}

bool equal(const Value &a, const Value &b) {
    const std::optional<int32_t> x = asNumber(a);
    const std::optional<int32_t> y = asNumber(b);
    if (x && y)
        return *x == *y;
    if (const auto *text = a.as<std::string>())
        return b.as<std::string>() && text::equalsIgnoreCase(*text, *b.as<std::string>());
    if (const auto *symbol = a.as<Symbol>())
        return b.as<Symbol>() && text::equalsIgnoreCase(symbol->name, b.as<Symbol>()->name);
    if (const auto *point = a.as<StagePoint>())
        return b.as<StagePoint>() && point->x == b.as<StagePoint>()->x && point->y == b.as<StagePoint>()->y;
    if (const auto *member = a.as<MemberRef>())
        return b.as<MemberRef>() && member->cast == b.as<MemberRef>()->cast &&
               member->member == b.as<MemberRef>()->member;
    if (const auto *sprite = a.as<SpriteRef>())
        return b.as<SpriteRef>() && sprite->channel == b.as<SpriteRef>()->channel;
    if (const auto *list = a.as<std::shared_ptr<List>>())
        return b.as<std::shared_ptr<List>>() && *list == *b.as<std::shared_ptr<List>>();
    if (const auto *list = a.as<std::shared_ptr<PropertyList>>())
        return b.as<std::shared_ptr<PropertyList>>() && *list == *b.as<std::shared_ptr<PropertyList>>();
    if (const auto *object = a.as<std::shared_ptr<Object>>())
        return b.as<std::shared_ptr<Object>>() && *object == *b.as<std::shared_ptr<Object>>();
    return a.isVoid() && b.isVoid();
}

bool less(const Value &a, const Value &b) {
    const std::optional<int32_t> x = asNumber(a);
    const std::optional<int32_t> y = asNumber(b);
    if (x && y)
        return *x < *y;
    // Void counts as 0 beside a number.
    if ((x || a.isVoid()) && (y || b.isVoid()))
        return x.value_or(0) < y.value_or(0);
    return text::toLower(a.text()) < text::toLower(b.text());
}

Value calculate(Operation what, const Value &a, const Value &b) {
    const auto *first = a.as<StagePoint>();
    const auto *second = b.as<StagePoint>();
    if (!first && !second)
        return calculateNumbers(what, a.number(), b.number());
    // A number beside a point goes with both its parts.
    const StagePoint x = first ? *first : StagePoint{a.number(), a.number()};
    const StagePoint y = second ? *second : StagePoint{b.number(), b.number()};
    return StagePoint{calculateNumbers(what, x.x, y.x), calculateNumbers(what, x.y, y.y)};
}

Value parseValue(const std::string &text) {
    return Parser(text).all().value_or(Value());
}

} // namespace reluva::director
