// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/formats/script.h"

#include "common/code_page.h"
#include "common/text.h"

#include <algorithm>
#include <optional>

namespace reluva::ikusa::galaxyangel {

namespace {

using Kind = Statement::Kind;

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

bool isWord(std::string_view s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) {
        return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    });
}

// w001, flg0001: what a line that sets or tests one starts with.
bool isVariable(std::string_view s) {
    const size_t letters = s.starts_with("flg") ? 3 : s.starts_with("w") ? 1 : 0;
    return letters && s.size() > letters && std::all_of(s.begin() + std::ptrdiff_t(letters), s.end(), isDigit);
}

// "w001 = w002 + 3" into its words and signs. A minus against a number is the number's.
std::vector<std::string> terms(std::string_view s) {
    constexpr std::string_view kSigns = "=+-*/<>!";
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == ' ' || s[i] == '\t') {
            ++i;
            continue;
        }
        const size_t from = i;
        const bool afterSign = out.empty() || kSigns.find(out.back().back()) != std::string_view::npos;
        const bool negative = s[i] == '-' && afterSign && i + 1 < s.size() && isDigit(s[i + 1]);
        if (kSigns.find(s[i]) != std::string_view::npos && !negative) {
            while (i < s.size() && kSigns.find(s[i]) != std::string_view::npos && (i == from || s[i] == '='))
                ++i;
        } else {
            ++i;
            while (i < s.size() && s[i] != ' ' && s[i] != '\t' && kSigns.find(s[i]) == std::string_view::npos)
                ++i;
        }
        out.emplace_back(s.substr(from, i - from));
    }
    return out;
}

// "0101->IDS0102", or "L1010001", after a jump's sign.
bool readJump(std::string_view s, Statement &out) {
    const size_t arrow = s.find("->");
    if (arrow != std::string_view::npos) {
        out.script = s.substr(0, arrow);
        s.remove_prefix(arrow + 2);
        if (!isWord(out.script))
            return false;
    }
    out.name = s;
    return isWord(s);
}

// "\Face(001,0,0,0)": a name, which can be Japanese, and values if it has any.
bool readCommand(std::string_view line, Statement &out) {
    const size_t open = line.find('(');
    std::string_view name = line.substr(1, open == std::string_view::npos ? open : open - 1);
    if (name.empty())
        return false;
    out.name = text::toLower(name);
    if (open == std::string_view::npos)
        return true;
    const size_t close = line.rfind(')');
    if (close == std::string_view::npos || close < open)
        return false;
    const std::string_view values = line.substr(open + 1, close - open - 1);
    if (!values.empty())
        for (const std::string &value : text::split(values, ','))
            out.values.push_back(text::trim(value));
    return true;
}

Statement readLine(std::string_view line) {
    Statement out;
    const auto is = [&](Kind kind) {
        out.kind = kind;
        return out;
    };
    if (line == "}/")
        return is(Kind::kBlockEnd);
    if (line == "/")
        return is(Kind::kReturn);
    if (line == "]{")
        return is(Kind::kThen);
    if (line == "}")
        return is(Kind::kEnd);
    if (line.ends_with(":{") && isWord(line.substr(0, line.size() - 2))) {
        out.name = line.substr(0, line.size() - 2);
        return is(Kind::kBlock);
    }
    if (line.starts_with(':') && isWord(line.substr(1))) {
        out.name = line.substr(1);
        return is(Kind::kLabel);
    }
    if ((line.starts_with('>') || line.starts_with('<')) && readJump(line.substr(1), out))
        return is(line.front() == '>' ? Kind::kGoTo : Kind::kRun);
    if (line.starts_with('\\') && readCommand(line, out))
        return is(Kind::kCommand);
    std::vector<std::string> parts = terms(line);
    if (parts.size() >= 3 && isVariable(parts[0])) {
        const std::string &sign = parts[1];
        const bool sets = sign == "=" || sign == "+=" || sign == "-=" || sign == "*=" || sign == "/=";
        const bool tests = sign == "==" || sign == ">=" || sign == "<=" || sign == "<" || sign == ">" || sign == "!=";
        if (sets || (tests && parts.size() == 3)) {
            out.name = parts[0];
            out.values.assign(parts.begin() + 1, parts.end());
            return is(sets ? Kind::kSet : Kind::kTest);
        }
    }
    out = {};
    out.name = line;
    return out;
}

} // namespace

std::vector<Statement> readScript(std::string_view shiftJis) {
    // As UTF-8 no part of a character looks like a sign.
    const std::string script = text::toUtf8(text::CodePage::kJapanese, shiftJis);
    std::vector<Statement> out;
    std::optional<Statement> shown; // the text or choice being read
    int number = 0;
    for (std::string line : text::split(script, '\n')) {
        ++number;
        if (line.ends_with('\r'))
            line.pop_back();
        if (shown) {
            const bool choice = shown->kind == Kind::kChoice;
            if (line == (choice ? "@)ss" : "@@)")) {
                out.push_back(std::move(*shown));
                shown.reset();
            } else if (!choice || !text::toLower(line).starts_with("\\selstart(")) {
                shown->values.push_back(std::move(line));
            }
            continue;
        }
        // The tests that follow a bracket say all it does.
        if (line.empty() || line == "[")
            continue;
        if (line == "@(ss" || (line.size() == 3 && line[0] == '@' && isDigit(line[1]) && line[2] == '(')) {
            shown.emplace();
            shown->kind = line[1] == '(' ? Kind::kChoice : Kind::kText;
            shown->line = number;
            if (shown->kind == Kind::kText)
                shown->name = line.substr(1, 1);
            continue;
        }
        out.push_back(readLine(line));
        out.back().line = number;
    }
    if (shown)
        out.push_back(std::move(*shown));
    return out;
}

} // namespace reluva::ikusa::galaxyangel
