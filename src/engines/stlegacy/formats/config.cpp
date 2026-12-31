// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/config.h"

#include "common/text.h"

#include <cstdint>

namespace reluva::stlegacy {

namespace {

bool isNameChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

// A number at the start of `s`: a sign, digits, a point and digits.
// Its length, 0 when there's none; `integer` when it has no point.
size_t numberLength(std::string_view s, bool &integer) {
    size_t i = 0;
    if (i < s.size() && (s[i] == '-' || s[i] == '+'))
        ++i;
    size_t digits = 0;
    while (i < s.size() && isDigit(s[i])) {
        ++i;
        ++digits;
    }
    integer = true;
    if (i < s.size() && s[i] == '.') {
        integer = false;
        ++i;
        while (i < s.size() && isDigit(s[i])) {
            ++i;
            ++digits;
        }
    }
    return digits ? i : 0;
}

} // namespace

float configNumber(std::string_view value) {
    size_t i = 0;
    bool negative = false;
    if (i < value.size() && (value[i] == '-' || value[i] == '+'))
        negative = value[i++] == '-';
    const auto digitAt = [&](size_t k) { return k < value.size() && isDigit(value[k]); };
    // The registers' own arithmetic, 32 bits wrapping (0x671761, 0x6717b5).
    uint32_t whole = 0;
    uint32_t base = 10;
    if (i < value.size() && value[i] == '0') {
        ++i;
        if (i < value.size() && (value[i] == 'x' || value[i] == 'X')) {
            base = 16;
            ++i;
        } else if (i < value.size() && value[i] != '.') {
            base = 8;
        }
    }
    for (;; ++i) {
        if (digitAt(i))
            whole = whole * base + uint32_t(value[i] - '0');
        else if (base == 16 && i < value.size() && value[i] >= 'A' && value[i] <= 'F')
            whole = whole * 16 + uint32_t(value[i] - 'A' + 10);
        else
            break;
    }
    uint32_t fraction = 0;
    // Only a number in tens has a fraction (0x671744).
    if (base == 10 && i < value.size() && value[i] == '.') {
        ++i;
        uint32_t over = 10;
        for (; digitAt(i); ++i) {
            // A divisor wrapped to 0, past 31 digits, is where the program would fault.
            if (over != 0)
                fraction += uint32_t(int32_t(uint32_t(value[i] - '0') << 16) / int32_t(over));
            over *= 10;
        }
    }
    // The fraction's sum unsigned (0x6717ff), in 65536ths (0x6f08c4).
    const double v = double(fraction) / 65536 + double(int32_t(whole));
    return float(negative ? -v : v);
}

const ConfigStatement *ConfigFile::find(std::string_view name) const {
    for (size_t i = statements.size(); i-- > 0;) {
        const ConfigStatement &s = statements[i];
        if (s.kind == ConfigStatement::Kind::kSet && s.handler.empty() && text::equalsIgnoreCase(s.name, name))
            return &s;
    }
    return nullptr;
}

ConfigFile parseConfig(std::string_view data) {
    ConfigFile out;
    std::string handler;
    int line = 0;
    for (const std::string &raw : text::split(data, '\n')) {
        ++line;
        std::string_view l = raw;
        const size_t comment = l.find("//");
        if (comment != std::string_view::npos)
            l = l.substr(0, comment);
        const std::string body = text::trim(l);
        if (body.empty())
            continue;
        ConfigStatement s;
        s.line = line;
        s.handler = handler;
        size_t i = 0;
        while (i < body.size() && isNameChar(body[i]))
            ++i;
        s.name = body.substr(0, i);
        std::string_view rest = body;
        rest.remove_prefix(i);
        while (!rest.empty() && (rest[0] == ' ' || rest[0] == '\t'))
            rest.remove_prefix(1);
        if (s.name.empty()) {
            out.unread.push_back(line);
            continue;
        }
        if (rest == ":") {
            s.kind = ConfigStatement::Kind::kHandler;
            handler = s.name;
            s.handler.clear();
            out.statements.push_back(std::move(s));
            continue;
        }
        if (s.name == "INCLUDE" && !rest.empty()) {
            s.kind = ConfigStatement::Kind::kInclude;
            std::string file = text::trim(rest);
            if (file.size() >= 2 && file.front() == '"' && file.back() == '"')
                file = file.substr(1, file.size() - 2);
            s.name = file;
            out.statements.push_back(std::move(s));
            continue;
        }
        if (rest.rfind("+=", 0) == 0 || rest.rfind("*=", 0) == 0) {
            s.kind = rest[0] == '+' ? ConfigStatement::Kind::kAdd : ConfigStatement::Kind::kMultiply;
            rest.remove_prefix(2);
        } else if (!rest.empty() && rest[0] == '=') {
            rest.remove_prefix(1);
        } else {
            out.unread.push_back(line);
            continue;
        }
        while (!rest.empty() && (rest[0] == ' ' || rest[0] == '\t'))
            rest.remove_prefix(1);
        if (!rest.empty() && rest[0] == '"') {
            const size_t close = rest.find('"', 1);
            if (close == std::string_view::npos) {
                out.unread.push_back(line);
                continue;
            }
            s.value = rest.substr(1, close - 1);
        } else {
            // A sign may stand apart from its digits.
            std::string compact;
            size_t k = 0;
            if (k < rest.size() && (rest[k] == '-' || rest[k] == '+')) {
                compact += rest[k++];
                while (k < rest.size() && (rest[k] == ' ' || rest[k] == '\t'))
                    ++k;
            }
            compact += rest.substr(k);
            const size_t n = numberLength(compact, s.integer);
            if (n) {
                s.number = true;
                s.value = compact.substr(0, n);
            } else {
                size_t end = 0;
                while (end < rest.size() && rest[end] != ' ' && rest[end] != '\t' && rest[end] != ';')
                    ++end;
                s.value = rest.substr(0, end);
            }
        }
        out.statements.push_back(std::move(s));
    }
    return out;
}

} // namespace reluva::stlegacy
