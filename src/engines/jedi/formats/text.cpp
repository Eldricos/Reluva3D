// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/text.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdlib>

namespace reluva::jedi {

namespace {

Fixed cutToFixed(double value) {
    return Fixed(std::clamp(value * 65536.0, double(INT32_MIN), double(INT32_MAX)));
}

bool isBlank(char c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

void toCapitals(std::string &text) {
    for (char &c : text)
        c = char(std::toupper(uint8_t(c)));
}

bool allBlank(std::string_view text) {
    return std::all_of(text.begin(), text.end(), isBlank);
}

} // namespace

TextLines::TextLines(const std::vector<uint8_t> &data, Comments comments) {
    // A text ends at Ctrl+Z, as in DOS. The game takes it for a line, which
    // matches nothing it looks for.
    std::string_view all(reinterpret_cast<const char *>(data.data()), data.size());
    all = all.substr(0, all.find('\x1a'));
    int number = 0;
    bool inComment = false;
    for (size_t at = 0; at < all.size();) {
        const size_t end = std::min(all.find('\n', at), all.size());
        std::string line(all.substr(at, end - at));
        at = end + 1;
        ++number;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (comments == Comments::kC) {
            toCapitals(line);
            size_t from = 0;
            if (!inComment) {
                line.resize(std::min(line.find("//"), line.size()));
                from = line.find("/*");
                if (from == std::string::npos) {
                    if (!allBlank(line))
                        _lines.push_back({std::move(line), number});
                    continue;
                }
            }
            inComment = line.find("*/", from) == std::string::npos;
            continue;
        }
        const size_t first = line.find_first_not_of(" \t");
        if (first != std::string::npos && !(comments == Comments::kHash && line[first] == '#'))
            _lines.push_back({std::move(line), number});
    }
}

bool TextLines::next() {
    if (_at == size_t(-1) || _at < _lines.size())
        ++_at;
    return _at < _lines.size();
}

Error TextLines::fail(const std::string &why) const {
    if (_at < _lines.size())
        return Error::fail("line " + std::to_string(_lines[_at].number) + ": " + why);
    return Error::fail("at its end: " + why);
}

void LineScan::skipBlanks() {
    while (!_rest.empty() && isBlank(_rest.front()))
        _rest.remove_prefix(1);
}

LineScan &LineScan::is(std::string_view keyword) {
    if (!_ok)
        return *this;
    skipBlanks();
    _ok = _rest.starts_with(keyword);
    if (_ok)
        _rest.remove_prefix(keyword.size());
    return *this;
}

LineScan &LineScan::word(std::string &out) {
    if (!_ok)
        return *this;
    skipBlanks();
    const auto end = std::find_if(_rest.begin(), _rest.end(), isBlank);
    const size_t length = size_t(end - _rest.begin());
    _ok = length != 0;
    if (_ok) {
        out = _rest.substr(0, length);
        _rest.remove_prefix(length);
        ++_read;
    }
    return *this;
}

LineScan &LineScan::number(int &out) {
    if (!_ok)
        return *this;
    skipBlanks();
    std::string_view digits = _rest;
    if (digits.starts_with('+'))
        digits.remove_prefix(1);
    int value = 0;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    _ok = error == std::errc() && end != digits.data();
    if (_ok) {
        out = value;
        _rest.remove_prefix(size_t(end - _rest.data()));
        ++_read;
    }
    return *this;
}

bool LineScan::take(double &out) {
    if (!_ok)
        return false;
    skipBlanks();
    size_t length = 0;
    size_t digits = 0;
    auto run = [&] {
        while (length < _rest.size() && isDigit(_rest[length]))
            ++length, ++digits;
    };
    if (length < _rest.size() && (_rest[length] == '-' || _rest[length] == '+'))
        ++length;
    run();
    if (length < _rest.size() && _rest[length] == '.') {
        ++length;
        run();
    }
    _ok = digits != 0;
    if (_ok) {
        // An exponent isn't read: no file has one.
        out = std::strtod(std::string(_rest.substr(0, length)).c_str(), nullptr);
        _rest.remove_prefix(length);
        ++_read;
    }
    return _ok;
}

LineScan &LineScan::number(float &out) {
    double value = 0;
    if (take(value))
        out = float(value);
    return *this;
}

LineScan &LineScan::fixed(Fixed &out) {
    double value = 0;
    // Through a float, as the game has it, which drops the last bits of a
    // large number's fraction.
    if (take(value))
        out = cutToFixed(double(float(value)));
    return *this;
}

LineScan &LineScan::exact(Fixed &out) {
    double value = 0;
    if (take(value))
        out = cutToFixed(value);
    return *this;
}

LineScan &LineScan::character(char &out) {
    if (!_ok)
        return *this;
    _ok = !_rest.empty();
    if (_ok) {
        out = _rest.front();
        _rest.remove_prefix(1);
        ++_read;
    }
    return *this;
}

LineScan &LineScan::blanks() {
    skipBlanks();
    return *this;
}

std::vector<std::string> words(std::string_view line) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at < line.size()) {
        while (at < line.size() && isBlank(line[at]))
            ++at;
        const size_t start = at;
        while (at < line.size() && !isBlank(line[at]))
            ++at;
        if (at != start)
            out.emplace_back(line.substr(start, at - start));
    }
    return out;
}

} // namespace reluva::jedi
