// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/c_tokens.h"

namespace reluva::stlegacy {

namespace {

bool isNameStart(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

} // namespace

Error tokenizeC(std::string_view data, std::vector<CToken> &out) {
    out.clear();
    int line = 1;
    bool lineStart = true; // nothing but white space and comments yet on this line
    size_t i = 0;
    auto fail = [&](const char *what) { return Error::fail("line " + std::to_string(line) + ": " + what); };
    while (i < data.size()) {
        const char c = data[i];
        if (c == '\n') {
            ++line;
            lineStart = true;
            ++i;
        } else if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') {
            ++i;
        } else if (data.substr(i, 2) == "//") {
            while (i < data.size() && data[i] != '\n')
                ++i;
        } else if (data.substr(i, 2) == "/*") {
            const size_t end = data.find("*/", i + 2);
            if (end == std::string_view::npos)
                return fail("a comment that doesn't end");
            for (size_t k = i; k < end; ++k)
                line += data[k] == '\n';
            i = end + 2;
        } else if (c == '#' && lineStart) {
            CToken t{CToken::Kind::kDirective, {}, line};
            ++i;
            while (i < data.size() && data[i] != '\n') {
                if (data.substr(i, 2) == "//")
                    break;
                if (data[i] == '"') {
                    const size_t close = data.find('"', i + 1);
                    if (close == std::string_view::npos ||
                        data.substr(i, close - i).find('\n') != std::string_view::npos)
                        return fail("a string that doesn't end");
                    t.text.append(data.substr(i, close + 1 - i));
                    i = close + 1;
                    continue;
                }
                t.text += data[i] == '\r' || data[i] == '\t' ? ' ' : data[i];
                ++i;
            }
            while (!t.text.empty() && t.text.back() == ' ')
                t.text.pop_back();
            out.push_back(std::move(t));
        } else if (c == '"' || c == '\'') {
            const size_t close = data.find(c, i + 1);
            if (close == std::string_view::npos || data.substr(i, close - i).find('\n') != std::string_view::npos)
                return fail(c == '"' ? "a string that doesn't end" : "a character that doesn't end");
            out.push_back({c == '"' ? CToken::Kind::kString : CToken::Kind::kChar,
                           std::string(data.substr(i + 1, close - i - 1)), line});
            i = close + 1;
            lineStart = false;
        } else if (isNameStart(c)) {
            const size_t start = i;
            while (i < data.size() && (isNameStart(data[i]) || isDigit(data[i])))
                ++i;
            out.push_back({CToken::Kind::kName, std::string(data.substr(start, i - start)), line});
            lineStart = false;
        } else if (isDigit(c) || (c == '.' && i + 1 < data.size() && isDigit(data[i + 1]))) {
            const size_t start = i;
            while (i < data.size() && (isDigit(data[i]) || data[i] == '.'))
                ++i;
            CToken t{CToken::Kind::kNumber, std::string(data.substr(start, i - start)), line};
            if (i < data.size() && (data[i] == 'f' || data[i] == 'F'))
                ++i;
            out.push_back(std::move(t));
            lineStart = false;
        } else {
            out.push_back({CToken::Kind::kPunct, std::string(1, c), line});
            ++i;
            lineStart = false;
        }
    }
    return Error::success();
}

} // namespace reluva::stlegacy
