// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/odf.h"

#include "common/text.h"

#include <charconv>
#include <limits>
#include <system_error>

namespace reluva::stlegacy {

namespace {

bool isBlank(char c) {
    return c == ' ' || c == '\t';
}

// The C library's isspace in its "C" locale.
bool isCSpace(char c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

// A number as atof or sscanf's %g takes one from s[pos]: white space, a
// sign, digits with one point, an exponent if it has digits. False, pos
// left as it was, when there are no digits.
bool scanReal(std::string_view s, size_t &pos, double &out) {
    size_t i = pos;
    while (i < s.size() && isCSpace(s[i]))
        ++i;
    const size_t start = i;
    if (i < s.size() && (s[i] == '+' || s[i] == '-'))
        ++i;
    size_t digits = 0;
    while (i < s.size() && isDigit(s[i])) {
        ++i;
        ++digits;
    }
    if (i < s.size() && s[i] == '.') {
        ++i;
        while (i < s.size() && isDigit(s[i])) {
            ++i;
            ++digits;
        }
    }
    if (digits == 0)
        return false;
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        size_t e = i + 1;
        if (e < s.size() && (s[e] == '+' || s[e] == '-'))
            ++e;
        if (e < s.size() && isDigit(s[e])) {
            while (e < s.size() && isDigit(s[e]))
                ++e;
            i = e;
        }
    }
    // from_chars takes no '+', which the C library does.
    size_t from = start;
    if (s[from] == '+')
        ++from;
    out = 0;
    const auto [end, error] = std::from_chars(s.data() + from, s.data() + i, out, std::chars_format::general);
    (void)end;
    if (error == std::errc::result_out_of_range) {
        // Too small is 0 and too large infinite, as the C library has them.
        const std::string_view number = s.substr(from, i - from);
        const size_t e = number.find_first_of("eE");
        const bool tiny = e != std::string_view::npos && e + 1 < number.size() && number[e + 1] == '-';
        out = tiny ? 0.0 : std::numeric_limits<double>::infinity();
        if (s[start] == '-')
            out = -out;
    }
    pos = i;
    return true;
}

// An integer as atoi or %d takes one; past 32 bits it wraps, as Visual
// C++ 7.1's does.
bool scanInteger(std::string_view s, size_t &pos, int32_t &out) {
    size_t i = pos;
    while (i < s.size() && isCSpace(s[i]))
        ++i;
    bool negative = false;
    if (i < s.size() && (s[i] == '+' || s[i] == '-'))
        negative = s[i++] == '-';
    if (i >= s.size() || !isDigit(s[i]))
        return false;
    uint32_t v = 0;
    while (i < s.size() && isDigit(s[i]))
        v = v * 10 + uint32_t(s[i++] - '0');
    out = int32_t(negative ? 0u - v : v);
    pos = i;
    return true;
}

} // namespace

Error parseOdf(std::string_view data, OdfFile &out) {
    out = OdfFile();
    // The program's buffer is a C string.
    const size_t nul = data.find('\0');
    if (nul != std::string_view::npos)
        data = data.substr(0, nul);
    std::string &buf = out.text;
    buf.assign(data);
    buf += '\0';
    constexpr size_t kNone = std::string::npos;
    // An include's name is taken as the line is reached, from the quotes
    // after it wherever they are: the lines after aren't split yet.
    auto include = [&](size_t at) -> Error {
        const size_t open = buf.find('"', at);
        const size_t close = open == kNone ? kNone : buf.find('"', open + 1);
        if (close == kNone)
            return Error::fail("an #include with no name in quotes after it");
        out.includes.emplace_back(buf.substr(open + 1, close - open - 1));
        return Error::success();
    };
    auto startsInclude = [&](size_t at) {
        return text::equalsIgnoreCase(std::string_view(buf).substr(at, 8), "#include");
    };
    size_t lineStart = 0;
    if (buf[0] != '\0' && startsInclude(0)) {
        if (Error err = include(0))
            return err;
        lineStart = kNone;
    }
    for (size_t p = 0; buf[p] != '\0'; ++p) {
        const char c = buf[p];
        if (c == '=' && lineStart != kNone) {
            // The program walks back from the '=' with no stop; at the line's start is where it can't go past.
            size_t keyEnd = p;
            while (keyEnd > lineStart && isBlank(buf[keyEnd - 1]))
                --keyEnd;
            buf[keyEnd] = '\0';
            size_t value = p + 1;
            while (isBlank(buf[value]))
                ++value;
            for (size_t k = lineStart; k < keyEnd; ++k)
                if (buf[k] >= 'A' && buf[k] <= 'Z')
                    buf[k] = char(buf[k] - 'A' + 'a');
            out.offsets.emplace_back(uint32_t(lineStart), uint32_t(value));
            lineStart = kNone;
        } else if (c == '\n') {
            if (isBlank(buf[p + 1])) {
                buf[p] = ' ';
            } else {
                buf[p] = '\0';
                lineStart = p + 1;
                if (startsInclude(p + 1)) {
                    if (Error err = include(p + 1))
                        return err;
                    lineStart = kNone;
                }
            }
        }
    }
    for (const auto &[key, value] : out.offsets)
        out.records.push_back({std::string(buf.c_str() + key), std::string(buf.c_str() + value)});
    return Error::success();
}

bool OdfTable::add(std::string_view key, std::string_view value) {
    const std::string lower = text::toLower(key);
    if (_byKey.count(lower))
        return false;
    _byKey.emplace(lower, _records.size());
    _records.push_back({lower, std::string(value)});
    return true;
}

const std::string *OdfTable::find(std::string_view key) const {
    const auto it = _byKey.find(text::toLower(key));
    return it == _byKey.end() ? nullptr : &_records[it->second].value;
}

int32_t odfInteger(std::string_view value) {
    size_t pos = 0;
    int32_t v = 0;
    return scanInteger(value, pos, v) ? v : 0;
}

float odfReal(std::string_view value) {
    size_t pos = 0;
    double v = 0;
    return scanReal(value, pos, v) ? float(v) : 0.0f;
}

bool odfBool(std::string_view value) {
    if (text::equalsIgnoreCase(value, "true"))
        return true;
    if (text::equalsIgnoreCase(value, "false"))
        return false;
    return odfInteger(value) != 0;
}

std::optional<std::string> odfQuoted(std::string_view value) {
    const size_t open = value.find('"');
    const size_t close = open == std::string_view::npos ? open : value.find('"', open + 1);
    if (close == std::string_view::npos)
        return std::nullopt;
    return std::string(value.substr(open + 1, close - open - 1));
}

int odfReals(std::string_view value, float *out, int count, bool commas) {
    size_t pos = 0;
    for (int i = 0; i < count; ++i) {
        // A literal in sscanf's format matches only itself: no white space before the comma.
        if (i > 0 && commas) {
            if (pos >= value.size() || value[pos] != ',')
                return i;
            ++pos;
        }
        double v = 0;
        if (!scanReal(value, pos, v))
            return i;
        out[i] = float(v);
    }
    return count;
}

int odfIntegers(std::string_view value, int32_t *out, int count) {
    size_t pos = 0;
    for (int i = 0; i < count; ++i)
        if (!scanInteger(value, pos, out[i]))
            return i;
    return count;
}

} // namespace reluva::stlegacy
