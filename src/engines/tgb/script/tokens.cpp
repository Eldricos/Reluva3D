// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/tokens.h"

#include "engines/tgb/script/escapes.h"
#include "engines/tgb/script/values.h"

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <utility>

namespace reluva::tgb {

namespace {

constexpr std::array<std::string_view, 22> kKeywords = {
    "break", "case",      "continue", "datablock", "default", "do",     "else", "false", "for", "function", "if",
    "new",   "namespace", "or",       "package",   "return",  "switch", "true", "while", "SPC", "TAB",      "NL",
};

// Longer ones first, as the first that fits is taken.
constexpr std::array<std::string_view, 48> kSigns = {
    "<<=", ">>=", "!$=", "$=", "::", "==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "++", "--", "+=",
    "-=",  "*=",  "/=",  "%=", "&=", "|=", "^=", "+",  "-",  "*",  "/",  "%",  "&",  "|",  "^",  "~",
    "!",   "<",   ">",   "=",  "@",  "?",  ":",  ";",  ",",  ".",  "(",  ")",  "[",  "]",  "{",  "}",
};

bool isLetter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

int hexDigit(char c) {
    if (isDigit(c))
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

class Reader {
public:
    explicit Reader(std::string_view text) : _text(text) {}

    Token next() {
        Token token;
        token.kind = skipSpace() ? Token::Kind::kEnd : Token::Kind::kError;
        token.line = _line;
        if (token.kind == Token::Kind::kError || _at >= _text.size())
            return token;
        const char c = _text[_at];
        if (isLetter(c))
            readWord(token);
        else if ((c == '$' || c == '%') && isLetter(peek(1)))
            readVariable(token);
        else if (isDigit(c))
            readNumber(token);
        else if (c == '"' || c == '\'')
            readText(token);
        else
            readSign(token);
        return token;
    }

private:
    char peek(size_t ahead) const { return _at + ahead < _text.size() ? _text[_at + ahead] : '\0'; }

    // False for a comment that doesn't end.
    bool skipSpace() {
        while (_at < _text.size()) {
            const char c = _text[_at];
            if (c == '/' && peek(1) == '/') {
                while (_at < _text.size() && _text[_at] != '\n')
                    _at++;
            } else if (c == '/' && peek(1) == '*') {
                const size_t end = _text.find("*/", _at + 2);
                if (end == std::string_view::npos)
                    return false;
                _line += uint32_t(std::count(_text.begin() + ptrdiff_t(_at), _text.begin() + ptrdiff_t(end), '\n'));
                _at = end + 2;
            } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                _line += c == '\n';
                _at++;
            } else {
                break;
            }
        }
        return true;
    }

    void readWord(Token &token) {
        while (isLetter(peek(0)) || isDigit(peek(0)))
            token.text += _text[_at++];
        token.kind = std::find(kKeywords.begin(), kKeywords.end(), token.text) != kKeywords.end()
                         ? Token::Kind::kKeyword
                         : Token::Kind::kName;
        if (token.text == "switch" && peek(0) == '$')
            token.text += _text[_at++];
    }

    void readVariable(Token &token) {
        token.kind = Token::Kind::kVariable;
        size_t end = _at + 1;
        for (size_t at = end; at < _text.size(); at++) {
            // A colon belongs to a name only with more of it after: "%a?%b:%c".
            if (isLetter(_text[at]) || isDigit(_text[at]))
                end = at + 1;
            else if (_text[at] != ':')
                break;
        }
        token.text = _text.substr(_at, end - _at);
        _at = end;
    }

    void readNumber(Token &token) {
        token.kind = Token::Kind::kInteger;
        if (peek(0) == '0' && (peek(1) == 'x' || peek(1) == 'X') && hexDigit(peek(2)) >= 0) {
            for (_at += 2; hexDigit(peek(0)) >= 0; _at++)
                token.integer = token.integer << 4 | uint32_t(hexDigit(peek(0)));
            return;
        }
        const size_t start = _at;
        while (isDigit(peek(0)))
            _at++;
        if (peek(0) == '.' && isDigit(peek(1))) {
            token.kind = Token::Kind::kNumber;
            _at++;
            while (isDigit(peek(0)))
                _at++;
        }
        if (peek(0) == 'e' || peek(0) == 'E') {
            const size_t sign = peek(1) == '+' || peek(1) == '-' ? 1 : 0;
            if (isDigit(peek(1 + sign))) {
                token.kind = Token::Kind::kNumber;
                _at += 1 + sign;
                while (isDigit(peek(0)))
                    _at++;
            }
        }
        const std::string_view digits = _text.substr(start, _at - start);
        if (token.kind == Token::Kind::kNumber)
            token.number = textNumber(digits);
        else
            token.integer = uint32_t(textInteger(digits));
    }

    void readText(Token &token) {
        const char quote = _text[_at++];
        token.kind = Token::Kind::kError;
        while (_at < _text.size() && _text[_at] != quote) {
            const char c = _text[_at++];
            if (c == '\n')
                return;
            if (c != '\\') {
                token.text += c;
                continue;
            }
            if (_at >= _text.size() || _text[_at] == '\n')
                return;
            // A text that starts with colour 0 gets this before it, as a tag starts with the same byte.
            if (token.text.empty() && peek(0) == 'c' && peek(1) == '0')
                token.text += '\x02';
            const std::optional<char> escaped = readEscape(_text, _at);
            if (!escaped)
                return;
            token.text += *escaped;
        }
        if (_at >= _text.size())
            return;
        _at++;
        token.text.resize(std::min(token.text.size(), token.text.find('\0')));
        token.kind = quote == '"' ? Token::Kind::kText : Token::Kind::kTagged;
    }

    void readSign(Token &token) {
        token.kind = Token::Kind::kError;
        for (const std::string_view sign : kSigns)
            if (_text.substr(_at).starts_with(sign)) {
                token.kind = Token::Kind::kSign;
                token.text = sign;
                _at += sign.size();
                return;
            }
    }

    std::string_view _text;
    size_t _at = 0;
    uint32_t _line = 1;
};

} // namespace

std::vector<Token> scriptTokens(std::string_view text) {
    std::vector<Token> tokens;
    Reader reader(text);
    do
        tokens.push_back(reader.next());
    while (tokens.back().kind != Token::Kind::kEnd && tokens.back().kind != Token::Kind::kError);
    return tokens;
}

} // namespace reluva::tgb
