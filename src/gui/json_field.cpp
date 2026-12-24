// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/json_field.h"

namespace reluva::json {

namespace {

class Reader {
public:
    explicit Reader(std::string_view body) : _body(body) {}

    bool read(std::string_view field, std::string &value, FieldKind &kind) {
        value.clear();
        kind = FieldKind::kOther;
        if (!take('{'))
            return false;
        bool found = false;
        if (take('}'))
            return false;
        do {
            std::string key;
            if (!string(key) || !take(':'))
                return false;
            if (key == field) {
                if (found)
                    return false;
                found = true;
                if (peek() == '"') {
                    if (!string(value))
                        return false;
                    kind = FieldKind::kString;
                } else {
                    const bool null = peek() == 'n' && _body.substr(_pos).starts_with("null");
                    if (!skip(0))
                        return false;
                    if (null)
                        kind = FieldKind::kNull;
                }
            } else if (!skip(0)) {
                return false;
            }
        } while (take(','));
        return take('}') && found && peek() == '\0' && _pos == _body.size();
    }

private:
    char peek() {
        while (_pos < _body.size() && std::string_view(" \t\r\n").find(_body[_pos]) != std::string_view::npos)
            ++_pos;
        return _pos < _body.size() ? _body[_pos] : '\0';
    }

    bool take(char c) {
        if (peek() != c || _pos == _body.size())
            return false;
        ++_pos;
        return true;
    }

    bool string(std::string &value) {
        if (!take('"'))
            return false;
        value.clear();
        while (_pos < _body.size()) {
            const char c = _body[_pos++];
            if (c == '"')
                return true;
            if (static_cast<unsigned char>(c) < 32)
                return false;
            if (c != '\\') {
                value += c;
                continue;
            }
            if (_pos == _body.size())
                return false;
            const char escape = _body[_pos++];
            if (escape == 'u') {
                unsigned code = 0;
                if (_body.size() - _pos < 4)
                    return false;
                for (int i = 0; i < 4; ++i) {
                    const char digit = _body[_pos++];
                    const auto index =
                        std::string_view("0123456789abcdef")
                            .find(digit >= 'A' && digit <= 'F' ? static_cast<char>(digit + 'a' - 'A') : digit);
                    if (index == std::string_view::npos)
                        return false;
                    code = code * 16 + static_cast<unsigned>(index);
                }
                // Only ASCII names and values are ever looked for.
                value += code < 128 ? static_cast<char>(code) : '?';
            } else if (std::string_view("\"\\/bfnrt").find(escape) != std::string_view::npos) {
                value += escape == '"' || escape == '\\' || escape == '/' ? escape : '?';
            } else {
                return false;
            }
        }
        return false;
    }

    bool skip(unsigned depth) {
        if (depth >= 32)
            return false;
        std::string ignored;
        const char c = peek();
        if (c == '"')
            return string(ignored);
        if (c == '{' || c == '[') {
            ++_pos;
            const char end = c == '{' ? '}' : ']';
            if (take(end))
                return true;
            do {
                if (c == '{' && (!string(ignored) || !take(':')))
                    return false;
                if (!skip(depth + 1))
                    return false;
            } while (take(','));
            return take(end);
        }
        for (const auto literal : {std::string_view("true"), std::string_view("false"), std::string_view("null")}) {
            if (_body.substr(_pos).starts_with(literal)) {
                _pos += literal.size();
                return true;
            }
        }
        // JSON numbers have an optional sign, fraction and exponent.
        if (_pos < _body.size() && _body[_pos] == '-')
            ++_pos;
        auto digits = [&] {
            const auto start = _pos;
            while (_pos < _body.size() && _body[_pos] >= '0' && _body[_pos] <= '9')
                ++_pos;
            return _pos != start;
        };
        if (_pos < _body.size() && _body[_pos] == '0')
            ++_pos;
        else if (!digits())
            return false;
        if (_pos < _body.size() && _body[_pos] == '.') {
            ++_pos;
            if (!digits())
                return false;
        }
        if (_pos < _body.size() && (_body[_pos] == 'e' || _body[_pos] == 'E')) {
            ++_pos;
            if (_pos < _body.size() && (_body[_pos] == '+' || _body[_pos] == '-'))
                ++_pos;
            if (!digits())
                return false;
        }
        return true;
    }

    std::string_view _body;
    size_t _pos = 0;
};

} // namespace

bool topLevelField(std::string_view body, std::string_view field, std::string &value, FieldKind *kind) {
    FieldKind found = FieldKind::kOther;
    const bool ok = Reader(body).read(field, value, found);
    if (kind)
        *kind = found;
    return ok;
}

} // namespace reluva::json
