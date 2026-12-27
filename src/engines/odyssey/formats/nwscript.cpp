// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/nwscript.h"

#include <cctype>

namespace reluva::odyssey {

namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
        s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        s.remove_suffix(1);
    return s;
}

// The text with its comments and `#` lines blanked, strings kept whole.
std::string withoutComments(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    bool lineStart = true;
    for (size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (lineStart && c == '#') {
            while (i < text.size() && text[i] != '\n')
                ++i;
            continue;
        }
        if (c == '"') {
            const size_t end = text.find('"', i + 1);
            const size_t stop = end == std::string_view::npos ? text.size() : end + 1;
            out.append(text.substr(i, stop - i));
            i = stop;
            lineStart = false;
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '/') {
            while (i < text.size() && text[i] != '\n')
                ++i;
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            const size_t end = text.find("*/", i + 2);
            i = end == std::string_view::npos ? text.size() : end + 2;
            out += ' ';
            continue;
        }
        out += c;
        if (c == '\n')
            lineStart = true;
        else if (!std::isspace(static_cast<unsigned char>(c)))
            lineStart = false;
        ++i;
    }
    return out;
}

// `type name`, split at the last run of spaces.
bool typeAndName(std::string_view s, std::string &type, std::string &name) {
    s = trim(s);
    size_t space = s.size();
    while (space > 0 && !std::isspace(static_cast<unsigned char>(s[space - 1])))
        --space;
    if (space == 0 || space == s.size())
        return false;
    type = std::string(trim(s.substr(0, space)));
    name = std::string(s.substr(space));
    return !type.empty();
}

// Splits at the commas outside brackets and strings.
std::vector<std::string_view> splitParameters(std::string_view s) {
    std::vector<std::string_view> out;
    int depth = 0;
    bool quoted = false;
    size_t start = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '"')
            quoted = !quoted;
        else if (!quoted && c == '[')
            ++depth;
        else if (!quoted && c == ']')
            --depth;
        else if (!quoted && depth == 0 && c == ',') {
            out.push_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    if (!trim(s.substr(start)).empty() || !out.empty())
        out.push_back(s.substr(start));
    return out;
}

} // namespace

size_t NWScriptRoutine::required() const {
    size_t n = 0;
    while (n < parameters.size() && parameters[n].defaultValue.empty())
        ++n;
    return n;
}

Error NWScript::parse(std::string_view text) {
    _routines.clear();
    _constants.clear();
    const std::string plain = withoutComments(text);
    std::vector<NWScriptRoutine> routines;
    std::vector<NWScriptConstant> constants;
    size_t start = 0;
    bool quoted = false;
    for (size_t i = 0; i <= plain.size(); ++i) {
        if (i < plain.size() && plain[i] == '"')
            quoted = !quoted;
        if (i < plain.size() && (quoted || plain[i] != ';'))
            continue;
        const std::string_view statement = trim(std::string_view(plain).substr(start, i - start));
        start = i + 1;
        if (statement.empty())
            continue;
        const auto fail = [&] {
            return Error::fail("nwscript.nss: \"" + std::string(statement.substr(0, 80)) +
                               "\" is neither a routine nor a constant");
        };
        const size_t open = statement.find('(');
        const size_t equals = statement.find('=');
        if (open != std::string_view::npos && (equals == std::string_view::npos || open < equals)) {
            const size_t close = statement.rfind(')');
            NWScriptRoutine r;
            if (close == std::string_view::npos || close < open ||
                !typeAndName(statement.substr(0, open), r.returnType, r.name))
                return fail();
            for (const std::string_view p : splitParameters(statement.substr(open + 1, close - open - 1))) {
                NWScriptParameter param;
                const size_t eq = p.find('=');
                if (!typeAndName(p.substr(0, eq), param.type, param.name))
                    return fail();
                if (eq != std::string_view::npos)
                    param.defaultValue = std::string(trim(p.substr(eq + 1)));
                r.parameters.push_back(std::move(param));
            }
            routines.push_back(std::move(r));
        } else if (equals != std::string_view::npos) {
            NWScriptConstant c;
            if (!typeAndName(statement.substr(0, equals), c.type, c.name))
                return fail();
            c.value = std::string(trim(statement.substr(equals + 1)));
            constants.push_back(std::move(c));
        } else {
            return fail();
        }
    }
    _routines = std::move(routines);
    _constants = std::move(constants);
    return Error::success();
}

const NWScriptRoutine *NWScript::routine(size_t number) const {
    return number < _routines.size() ? &_routines[number] : nullptr;
}

} // namespace reluva::odyssey
