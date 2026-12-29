// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/formats/document.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::ishell {

namespace {

// Deeper than any real document: a guard for the parser's own calls.
constexpr int kMaxDepth = 64;

bool isWordChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

int hexDigit(char c) {
    if (isDigit(c))
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

class Parser {
public:
    explicit Parser(std::string_view text) : _text(text) { next(); }

    Error parse(Document &out) {
        while (_token.kind != Token::Kind::kEnd) {
            const bool module = _token.is("module");
            if (!module && !_token.is("object"))
                return fail("an object expected");
            next();
            if (_token.kind != Token::Kind::kWord)
                return fail("an object's name expected");
            const std::string name = _token.text;
            next();
            if (Error err = expect("is"))
                return err;
            Value value;
            if (Error err = parseValue(value, 0))
                return err;
            if (value.kind != Value::Kind::kObject)
                return fail(name + " isn't an object");
            value.object->name = name;
            if (module)
                out.root = value.object;
            out.objects.push_back(value.object);
            skip(";");
        }
        return out.root ? Error::success() : fail("no module");
    }

private:
    struct Token {
        enum class Kind { kEnd, kWord, kNumber, kReal, kString, kSign, kBad };
        Kind kind = Kind::kEnd;
        std::string text;
        double number = 0;
        int line = 1;
        size_t at = 0; ///< where it starts in the text
        size_t end = 0;

        bool is(std::string_view s) const { return (kind == Kind::kWord || kind == Kind::kSign) && text == s; }
    };

    Error fail(const std::string &what) const {
        return Error::fail("line " + std::to_string(_token.line) + ": " +
                           (_token.kind == Token::Kind::kBad ? "an unreadable character" : what));
    }

    Error expect(std::string_view s) {
        if (!_token.is(s))
            return fail("\"" + std::string(s) + "\" expected");
        next();
        return Error::success();
    }

    bool skip(std::string_view s) {
        if (!_token.is(s))
            return false;
        next();
        return true;
    }

    char at(size_t n) const { return n < _text.size() ? _text[n] : '\0'; }

    void skipBlanks() {
        while (_at < _text.size()) {
            const char c = _text[_at];
            if (c == '\n' || c == '\r') {
                _line += c == '\r' || !_at || _text[_at - 1] != '\r';
                _at++;
            } else if (c == ' ' || c == '\t') {
                _at++;
            } else if (c == '-' && at(_at + 1) == '-') {
                while (_at < _text.size() && _text[_at] != '\n' && _text[_at] != '\r')
                    _at++;
            } else {
                break;
            }
        }
    }

    void next() {
        skipBlanks();
        _token = {};
        _token.line = _line;
        _token.at = _at;
        if (_at >= _text.size())
            return;
        const char c = _text[_at];
        if (c == '"')
            readString();
        else if (c == '$')
            readHex();
        else if (isDigit(c) || (c == '-' && isDigit(at(_at + 1))))
            readNumber();
        else if (isWordChar(c)) {
            _token.kind = Token::Kind::kWord;
            while (isWordChar(at(_at)))
                _token.text += _text[_at++];
        } else {
            _token.kind =
                std::string_view("[]{},;:").find(c) != std::string_view::npos ? Token::Kind::kSign : Token::Kind::kBad;
            _token.text = c;
            _at++;
        }
    }

    void readString() {
        _token.kind = Token::Kind::kBad;
        for (_at++; _at < _text.size(); _at++) {
            char c = _text[_at];
            if (c == '"') {
                _at++;
                _token.kind = Token::Kind::kString;
                _token.end = _at;
                return;
            }
            if (c == '\\') {
                c = at(++_at);
                const int high = c == '$' ? hexDigit(at(_at + 1)) : -1;
                const int low = high >= 0 ? hexDigit(at(_at + 2)) : -1;
                if (low >= 0) {
                    c = char(high << 4 | low);
                    _at += 2;
                }
            } else if (c == '\n' || c == '\r') {
                _line++;
            }
            _token.text += c;
        }
    }

    void readHex() {
        uint32_t value = 0;
        for (_at++; hexDigit(at(_at)) >= 0; _at++)
            value = value << 4 | uint32_t(hexDigit(at(_at)));
        _token.kind = Token::Kind::kNumber;
        _token.number = value;
    }

    void readNumber() {
        const size_t start = _at++;
        while (isDigit(at(_at)))
            _at++;
        _token.kind = Token::Kind::kNumber;
        if (at(_at) == '.' && isDigit(at(_at + 1))) {
            _token.kind = Token::Kind::kReal;
            for (_at++; isDigit(at(_at));)
                _at++;
        }
        _token.number = std::strtod(std::string(_text.substr(start, _at - start)).c_str(), nullptr);
    }

    Error parseProperties(Object &out, int depth, bool kept) {
        while (!skip("end")) {
            if (_token.kind != Token::Kind::kWord)
                return fail("a property expected");
            const std::string name = _token.text;
            next();
            // What the editor kept for itself, not the game's: its windows' places.
            if (name == "release" && _token.kind == Token::Kind::kWord) {
                next();
                if (Error err = expect(":"))
                    return err;
                if (depth >= kMaxDepth)
                    return fail("a document nested too deeply");
                if (Error err = parseProperties(out, depth + 1, false))
                    return err;
                skip(";");
                continue;
            }
            if (Error err = expect("is"))
                return err;
            Value value;
            if (Error err = parseValue(value, depth + 1))
                return err;
            if (kept)
                out.properties.emplace_back(name, std::move(value));
            skip(";");
        }
        return Error::success();
    }

    Error parseValue(Value &out, int depth) {
        if (depth > kMaxDepth)
            return fail("nested too deeply");
        const Token token = _token;
        next();
        switch (token.kind) {
        case Token::Kind::kNumber:
        case Token::Kind::kReal:
            out.kind = token.kind == Token::Kind::kReal ? Value::Kind::kReal : Value::Kind::kInteger;
            out.number = token.number;
            return Error::success();
        case Token::Kind::kString:
            out.kind = Value::Kind::kString;
            out.text = token.text;
            out.at = token.at;
            out.size = token.end - token.at;
            return Error::success();
        case Token::Kind::kWord:
            out.kind = Value::Kind::kWord;
            out.text = token.text;
            // The runtime's own scripts give an object methods, in a language no title's document uses.
            if (_token.is("has"))
                while (_token.kind != Token::Kind::kEnd && !_token.is("with"))
                    next();
            if (!skip("with"))
                return Error::success();
            out.kind = Value::Kind::kObject;
            out.object = std::make_shared<Object>();
            out.object->type = token.text;
            out.object->line = token.line;
            return parseProperties(*out.object, depth, true);
        case Token::Kind::kSign:
            if (token.text == "[")
                return parseList(out, depth);
            if (token.text == "{")
                return parseData(out);
            break;
        default:
            break;
        }
        _token = token;
        return fail("a value expected");
    }

    Error parseList(Value &out, int depth) {
        out.kind = Value::Kind::kList;
        while (!skip("]")) {
            Value item;
            if (Error err = parseValue(item, depth + 1))
                return err;
            out.list.push_back(std::move(item));
            skip(",");
        }
        return Error::success();
    }

    Error parseData(Value &out) {
        out.kind = Value::Kind::kData;
        while (!skip("}")) {
            if (_token.kind != Token::Kind::kNumber)
                return fail("a number expected");
            out.data.push_back(uint32_t(int64_t(_token.number)));
            next();
            skip(",");
        }
        return Error::success();
    }

    std::string_view _text;
    size_t _at = 0;
    int _line = 1;
    Token _token;
};

} // namespace

const Value &Object::get(std::string_view property) const {
    static const Value kUnset;
    const auto found = std::find_if(properties.rbegin(), properties.rend(),
                                    [&](const auto &entry) { return entry.first == property; });
    return found == properties.rend() ? kUnset : found->second;
}

std::string Object::text(std::string_view property, const std::string &otherwise) const {
    const Value &value = get(property);
    return value.kind == Value::Kind::kString || value.kind == Value::Kind::kWord ? value.text : otherwise;
}

std::string Object::written(std::string_view property) const {
    const Value &value = get(property);
    return value.kind == Value::Kind::kInteger ? std::to_string(int(value.number)) : value.text;
}

int Object::number(std::string_view property, int otherwise) const {
    return int(real(property, otherwise));
}

double Object::real(std::string_view property, double otherwise) const {
    const Value &value = get(property);
    return value.kind == Value::Kind::kInteger || value.kind == Value::Kind::kReal ? value.number : otherwise;
}

bool Object::flag(std::string_view property, bool otherwise) const {
    const Value &value = get(property);
    return value.is("true") || (!value.is("false") && otherwise);
}

std::shared_ptr<Object> Document::find(std::string_view name) const {
    for (const auto &object : objects)
        if (object->name == name)
            return object;
    return nullptr;
}

Error parseDocument(std::string_view text, Document &out) {
    out = {};
    return Parser(text).parse(out);
}

} // namespace reluva::ishell
