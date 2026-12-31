// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/text.h"
#include "engines/tgb/script/escapes.h"
#include "engines/tgb/script/machine.h"
#include "engines/tgb/script/values.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The program's functions for text. Their odd answers are its own
// (docs/engines/tgb/games/majestymanor/systems/scripts.md, Text functions).

namespace reluva::tgb {

namespace {

constexpr std::string_view kSpaces = " \t\r\n";
constexpr char kTag = '\x01';

// A text as parts with separators between them. Each separator counts, so
// that two together have an empty part between them.
class Parts {
public:
    Parts(std::string_view text, std::string_view separators) : _text(text) {
        for (size_t start = 0;;) {
            const size_t end = std::min(text.find_first_of(separators, start), text.size());
            _parts.push_back({start, end});
            if (end == text.size())
                break;
            start = end + 1;
        }
    }

    // Nothing after the last separator isn't a part when they're counted.
    int32_t count() const { return int32_t(_parts.size()) - (_parts.back().start == _text.size() ? 1 : 0); }

    std::string from(int32_t first, int32_t last) const {
        if (first < 0 || size_t(first) >= _parts.size() || last < first)
            return {};
        const size_t end = size_t(last) < _parts.size() ? _parts[size_t(last)].end : _text.size();
        return std::string(_text.substr(_parts[size_t(first)].start, end - _parts[size_t(first)].start));
    }

    std::string with(int32_t index, const std::string &value, char separator) const {
        if (index < 0)
            return std::string(_text);
        if (size_t(index) >= _parts.size())
            return std::string(_text) + std::string(size_t(index) + 1 - _parts.size(), separator) + value;
        const Part &part = _parts[size_t(index)];
        return std::string(_text.substr(0, part.start)) + value + std::string(_text.substr(part.end));
    }

    // Takes a separator with it: the one after, or before the last part.
    std::string without(int32_t index) const {
        if (index < 0 || size_t(index) >= _parts.size())
            return std::string(_text);
        const Part &part = _parts[size_t(index)];
        if (part.end < _text.size())
            return std::string(_text.substr(0, part.start)) + std::string(_text.substr(part.end + 1));
        return std::string(_text.substr(0, part.start ? part.start - 1 : 0));
    }

private:
    struct Part {
        size_t start;
        size_t end;
    };
    std::string_view _text;
    std::vector<Part> _parts;
};

// getWord, getWords and the rest, for words, fields or records.
void addPartFunctions(Machine &machine, const std::string &one, std::string_view separators) {
    const std::string all(separators);
    const auto get = [all](Machine &, const Arguments &a) -> Answer {
        const int32_t index = textInteger(a[1]);
        return Parts(a[0], all).from(index, index);
    };
    machine.addFunction("get" + one, 2, 2, get);
    machine.addFunction("get" + one + "s", 2, 3, [all](Machine &, const Arguments &a) -> Answer {
        return Parts(a[0], all).from(textInteger(a[1]), a.size() > 2 ? textInteger(a[2]) : INT32_MAX);
    });
    machine.addFunction("set" + one, 3, 3, [all](Machine &, const Arguments &a) -> Answer {
        return Parts(a[0], all).with(textInteger(a[1]), a[2], all[0]);
    });
    machine.addFunction("remove" + one, 2, 2, [all](Machine &, const Arguments &a) -> Answer {
        return Parts(a[0], all).without(textInteger(a[1]));
    });
    machine.addFunction("get" + one + "Count", 1, 1,
                        [all](Machine &, const Arguments &a) -> Answer { return Parts(a[0], all).count(); });
}

int32_t signOf(int value) {
    return value < 0 ? -1 : value > 0 ? 1 : 0;
}

// How far apart the first characters that differ are.
int32_t differenceIgnoringCase(const std::string &a, const std::string &b) {
    const std::string x = text::toLower(a);
    const std::string y = text::toLower(b);
    size_t at = 0;
    while (at < x.size() && at < y.size() && x[at] == y[at])
        at++;
    const auto code = [&](const std::string &s) { return at < s.size() ? int32_t(uint8_t(s[at])) : 0; };
    return code(x) - code(y);
}

Answer getSubText(Machine &machine, const Arguments &a) {
    const int32_t start = textInteger(a[1]);
    const int32_t count = textInteger(a[2]);
    if (start < 0 || count < 0) {
        machine.log(Machine::Tone::kError,
                    "getSubStr(...): error, starting position and desired length must be >= 0: (" +
                        std::to_string(start) + ", " + std::to_string(count) + ")");
        return {};
    }
    return size_t(start) < a[0].size() ? a[0].substr(size_t(start), size_t(count)) : std::string();
}

Answer replace(Machine & /*machine*/, const Arguments &a) {
    if (a[1].empty())
        return a[0];
    std::string out;
    size_t at = 0;
    for (size_t found = a[0].find(a[1]); found != std::string::npos; found = a[0].find(a[1], at)) {
        out += a[0].substr(at, found - at) + a[2];
        at = found + a[1].size();
    }
    return out + a[0].substr(at);
}

Answer trimmed(const std::string &text, bool left, bool right) {
    const size_t first = left ? text.find_first_not_of(kSpaces) : 0;
    if (first == std::string::npos)
        return {};
    const size_t last = right ? text.find_last_not_of(kSpaces) : text.size();
    return last == std::string::npos ? std::string() : text.substr(first, last - first + 1);
}

std::string withoutAny(std::string text, const std::function<bool(char)> &isUnwanted) {
    std::erase_if(text, isUnwanted);
    return text;
}

// The texts that a script writes in single quotes. Each has a number, and
// stands in the scripts as a byte of 1 and the number.
class Tags {
public:
    std::string add(const std::string &text) {
        const auto [found, isNew] = _numbers.try_emplace(text, _next);
        if (isNew)
            _texts[_next++] = text;
        return kTag + std::to_string(found->second);
    }
    std::string text(int32_t number) const {
        const auto found = _texts.find(number);
        return found == _texts.end() ? "" : found->second;
    }
    void remove(int32_t number) {
        _numbers.erase(text(number));
        _texts.erase(number);
    }

private:
    int32_t _next = 1;
    std::map<std::string, int32_t> _numbers;
    std::map<int32_t, std::string> _texts;
};

void addTagFunctions(Machine &machine) {
    const auto tags = std::make_shared<Tags>();
    machine.addFunction("addTaggedString", 1, 1,
                        [tags](Machine &, const Arguments &a) -> Answer { return tags->add(a[0]); });
    machine.addFunction("getTaggedString", 1, 1,
                        [tags](Machine &, const Arguments &a) -> Answer { return tags->text(textInteger(a[0])); });
    machine.addFunction("removeTaggedString", 1, 1, [tags](Machine &, const Arguments &a) -> Answer {
        tags->remove(textInteger(a[0]));
        return {};
    });
    machine.addFunction("getTag", 1, 1, [](Machine &, const Arguments &a) -> Answer {
        return a[0].starts_with(kTag) ? a[0].substr(1, a[0].find(' ') - 1) : a[0];
    });
    // A tag from another player has its text after it, and one of our own hasn't.
    machine.addFunction("detag", 1, 1, [](Machine &, const Arguments &a) -> Answer {
        if (!a[0].starts_with(kTag))
            return a[0];
        const size_t space = a[0].find(' ');
        return space == std::string::npos ? std::string() : a[0].substr(space + 1);
    });
}

} // namespace

void addTextFunctions(Machine &machine) {
    addPartFunctions(machine, "Word", " \t\n");
    addPartFunctions(machine, "Field", "\t\n");
    addPartFunctions(machine, "Record", "\n");
    addTagFunctions(machine);

    // Unlike getWord, these two know only the space.
    machine.addFunction("firstWord", 1, 1,
                        [](Machine &, const Arguments &a) -> Answer { return a[0].substr(0, a[0].find(' ')); });
    machine.addFunction("restWords", 1, 1, [](Machine &, const Arguments &a) -> Answer {
        const size_t space = a[0].find(' ');
        return space == std::string::npos ? std::string() : a[0].substr(space + 1);
    });

    machine.addFunction("strlen", 1, 1, [](Machine &, const Arguments &a) -> Answer { return int32_t(a[0].size()); });
    machine.addFunction("strcmp", 2, 2,
                        [](Machine &, const Arguments &a) -> Answer { return signOf(a[0].compare(a[1])); });
    machine.addFunction("stricmp", 2, 2,
                        [](Machine &, const Arguments &a) -> Answer { return differenceIgnoringCase(a[0], a[1]); });
    machine.addFunction("strstr", 2, 2, [](Machine &, const Arguments &a) -> Answer {
        return int32_t(a[0].find(a[1])); // -1 for none
    });
    machine.addFunction("strpos", 2, 3, [](Machine &, const Arguments &a) -> Answer {
        const int32_t start = a.size() > 2 ? textInteger(a[2]) : 0;
        return start < 0 ? -1 : int32_t(a[0].find(a[1], size_t(start)));
    });
    machine.addFunction("strchr", 2, 2, [](Machine &, const Arguments &a) -> Answer {
        const size_t found = a[1].empty() ? std::string::npos : a[0].find(a[1][0]);
        return found == std::string::npos ? std::string() : a[0].substr(found);
    });
    machine.addFunction("getSubStr", 3, 3, getSubText);
    machine.addFunction("strreplace", 3, 3, replace);
    machine.addFunction("strlwr", 1, 1, [](Machine &, const Arguments &a) -> Answer { return text::toLower(a[0]); });
    machine.addFunction("strupr", 1, 1, [](Machine &, const Arguments &a) -> Answer { return text::toUpper(a[0]); });
    machine.addFunction("trim", 1, 1, [](Machine &, const Arguments &a) { return trimmed(a[0], true, true); });
    machine.addFunction("ltrim", 1, 1, [](Machine &, const Arguments &a) { return trimmed(a[0], true, false); });
    machine.addFunction("rtrim", 1, 1, [](Machine &, const Arguments &a) { return trimmed(a[0], false, true); });
    machine.addFunction("stripChars", 2, 2, [](Machine &, const Arguments &a) -> Answer {
        return withoutAny(a[0], [&](char c) { return a[1].find(c) != std::string::npos; });
    });
    machine.addFunction("stripColorCodes", 1, 1,
                        [](Machine &, const Arguments &a) -> Answer { return withoutAny(a[0], isColorCode); });
    machine.addFunction("stripTrailingSpaces", 1, 1, [](Machine &, const Arguments &a) -> Answer {
        return a[0].substr(0, a[0].find_last_not_of(" _") + 1);
    });
    machine.addFunction("expandEscape", 1, 1,
                        [](Machine &, const Arguments &a) -> Answer { return escapedText(a[0]); });
    machine.addFunction("collapseEscape", 1, 1, [](Machine &, const Arguments &a) -> Answer {
        std::string out;
        for (size_t at = 0; at < a[0].size();) {
            const char c = a[0][at++];
            const std::optional<char> escaped = c == '\\' ? readEscape(a[0], at) : c;
            if (!escaped)
                break;
            out += *escaped;
        }
        return out;
    });
}

} // namespace reluva::tgb
