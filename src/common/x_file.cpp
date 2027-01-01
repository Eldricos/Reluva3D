// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/x_file.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <string_view>

namespace reluva::xfile {

namespace {

constexpr size_t kHeaderSize = 16;
constexpr int kMostDeep = 64; // objects in objects

struct Token {
    enum Kind { kEnd, kBad, kWord, kString, kNumbers, kOpen, kClose, kOther };
    Kind kind = kEnd;
    std::string text;            // a word's, a string's, or kOther's: a mark, a member's type or a UUID in braces
    std::vector<double> numbers; // one, or a binary list's
};

// A file's tokens. Only braces shape its objects: commas, semicolons,
// brackets and UUIDs come as kOther.
class Tokens {
public:
    virtual ~Tokens() = default;
    virtual Token next() = 0;
};

class TextTokens : public Tokens {
public:
    TextTokens(const uint8_t *data, size_t size) : _text(reinterpret_cast<const char *>(data), size) {}

    Token next() override {
        skipSpace();
        if (_at >= _text.size())
            return {};
        const char c = _text[_at];
        if (c == '{' || c == '}') {
            ++_at;
            return {c == '{' ? Token::kOpen : Token::kClose, {}, {}};
        }
        if (c == '"') {
            const size_t end = _text.find('"', _at + 1);
            if (end == std::string_view::npos)
                return {Token::kBad, {}, {}};
            Token t{Token::kString, std::string(_text.substr(_at + 1, end - _at - 1)), {}};
            _at = end + 1;
            return t;
        }
        if (c == '<') { // a UUID
            const size_t end = std::min(_text.find('>', _at), _text.size());
            Token t{Token::kOther, "{", {}};
            for (const char digit : _text.substr(_at + 1, end - _at - 1))
                if (!std::isspace(uint8_t(digit)))
                    t.text += char(std::tolower(uint8_t(digit)));
            t.text += '}';
            _at = std::min(end + 1, _text.size());
            return t;
        }
        if (ends(c)) {
            ++_at;
            return {Token::kOther, std::string(1, c), {}};
        }
        const size_t from = _at;
        while (_at < _text.size() && !ends(_text[_at]))
            ++_at;
        Token t{Token::kWord, std::string(_text.substr(from, _at - from)), {}};
        if (std::isdigit(uint8_t(c)) || c == '-' || c == '+' || c == '.') {
            char *end = nullptr;
            const double value = std::strtod(t.text.c_str(), &end);
            if (!*end)
                t.kind = Token::kNumbers, t.numbers = {value};
        }
        return t;
    }

private:
    std::string_view _text;
    size_t _at = 0;

    // Whether a word stops at it.
    static bool ends(char c) { return std::isspace(uint8_t(c)) || std::strchr("{};,<>[]()\"", c); }

    void skipSpace() {
        while (_at < _text.size()) {
            const bool comment = _text[_at] == '#' || _text.substr(_at, 2) == "//";
            if (comment)
                while (_at < _text.size() && _text[_at] != '\n')
                    ++_at;
            else if (std::isspace(uint8_t(_text[_at])) || !_text[_at])
                ++_at;
            else
                return;
        }
    }
};

class BinaryTokens : public Tokens {
public:
    BinaryTokens(const uint8_t *data, size_t size, bool doubles) : _data(data), _size(size), _doubles(doubles) {
        // The first is TEMPLATE or NAME: in 32 bits, its upper half is 0;
        // in 16, the next token or a name's length is there.
        _tokenBytes = size >= 4 && !data[2] && !data[3] ? 4 : 2;
    }

    Token next() override {
        if (_size - _at < _tokenBytes)
            return {};
        const uint32_t token = take(_tokenBytes);
        switch (token) {
        case 1: // NAME
        case 2: // STRING
        {
            const uint32_t count = _size - _at >= 4 ? take(4) : ~0u;
            if (count > _size - _at)
                return {Token::kBad, {}, {}};
            Token t{token == 1 ? Token::kWord : Token::kString,
                    std::string(reinterpret_cast<const char *>(_data) + _at, count),
                    {}};
            _at += count;
            return t;
        }
        case 3: // INTEGER
            if (_size - _at < 4)
                return {Token::kBad, {}, {}};
            return {Token::kNumbers, {}, {double(take(4))}};
        case 5: // GUID
            if (_size - _at < 16)
                return {Token::kBad, {}, {}};
            return {Token::kOther, uuid(), {}};
        case 6: // INTEGER_LIST
        case 7: // REALNUM_LIST
        {
            const size_t each = token == 7 && _doubles ? 8 : 4;
            const uint32_t count = _size - _at >= 4 ? take(4) : ~0u;
            if (count > (_size - _at) / each)
                return {Token::kBad, {}, {}};
            Token t{Token::kNumbers, {}, {}};
            t.numbers.reserve(count);
            for (uint32_t i = 0; i < count; ++i) {
                if (token == 6)
                    t.numbers.push_back(take(4));
                else
                    t.numbers.push_back(real());
            }
            return t;
        }
        case 10:
            return {Token::kOpen, {}, {}};
        case 11:
            return {Token::kClose, {}, {}};
        case 31:
            return {Token::kWord, "template", {}};
        case 0: // the upper half of a string's end, which may be 4 bytes where tokens are 2
            return {Token::kOther, {}, {}};
        default: // the rest of the punctuation, and a template's types
            return {token >= 12 && token <= 52 ? Token::kOther : Token::kBad, nameOf(token), {}};
        }
    }

private:
    const uint8_t *_data;
    size_t _size;
    size_t _at = 0;
    size_t _tokenBytes = 2;
    bool _doubles;

    static std::string nameOf(uint32_t token) {
        constexpr const char *kMarks[] = {"(", ")", "[", "]", "<", ">", ".", ",", ";"};
        constexpr const char *kTypes[] = {"WORD",   "DWORD", "FLOAT",  "DOUBLE",  "CHAR",    "UCHAR", "SWORD",
                                          "SDWORD", "VOID",  "STRING", "UNICODE", "CSTRING", "array"};
        if (token >= 12 && token - 12 < std::size(kMarks))
            return kMarks[token - 12];
        return token >= 40 && token - 40 < std::size(kTypes) ? kTypes[token - 40] : "";
    }

    std::string uuid() {
        const uint32_t first = take(4);
        const uint32_t second = take(2);
        const uint32_t third = take(2);
        char text[40];
        std::snprintf(text, sizeof text, "{%08x-%04x-%04x-", first, second, third);
        std::string out = text;
        for (int i = 0; i < 8; ++i) {
            std::snprintf(text, sizeof text, i == 2 ? "-%02x" : "%02x", take(1));
            out += text;
        }
        return out + "}";
    }
    uint32_t take(size_t bytes) {
        uint32_t v = 0;
        for (size_t i = 0; i < bytes; ++i)
            v |= uint32_t(_data[_at++]) << (8 * i);
        return v;
    }
    double real() {
        if (!_doubles) {
            const uint32_t v = take(4);
            float f;
            std::memcpy(&f, &v, 4);
            return f;
        }
        const uint64_t low = take(4);
        const uint64_t v = low | uint64_t(take(4)) << 32;
        double d;
        std::memcpy(&d, &v, 8);
        return d;
    }
};

class Reader {
public:
    // Templates are kept in `templates`, if given.
    explicit Reader(Tokens &tokens, std::vector<Template> *templates = nullptr)
        : _tokens(tokens), _templates(templates) {}

    Error all(std::vector<std::shared_ptr<Object>> &objects) {
        for (;;) {
            Token t = _tokens.next();
            if (t.kind == Token::kEnd)
                return Error::success();
            if (t.kind == Token::kOther)
                continue;
            if (t.kind != Token::kWord)
                return Error::fail("not an object where a .x file has one");
            if (t.text == "template") {
                if (Error e = readTemplate())
                    return e;
                continue;
            }
            std::shared_ptr<Object> o;
            if (Error e = object(std::move(t.text), 0, o))
                return e;
            objects.push_back(std::move(o));
        }
    }

private:
    Tokens &_tokens;
    std::vector<Template> *_templates;
    std::map<std::string, std::shared_ptr<Object>> _named;

    static Error cut() { return Error::fail("the .x file ends inside an object"); }

    // name { <UUID> type name; array type name[size]...; [...] }
    Error readTemplate() {
        Template out;
        std::vector<std::string> words; // of a member, so far
        std::vector<std::string> sizes;
        bool isOpen = false;
        bool isSize = false; // or what may be in an object of it, in brackets of their own at the end
        for (;;) {           // no braces in one but its own
            const Token t = _tokens.next();
            if (t.kind == Token::kEnd || t.kind == Token::kBad)
                return cut();
            if (t.kind == Token::kClose) {
                if (_templates)
                    _templates->push_back(std::move(out));
                return Error::success();
            }
            if (t.kind == Token::kOpen) {
                isOpen = true;
                continue;
            }
            const std::string text =
                t.kind == Token::kNumbers && t.text.empty() ? std::to_string(int64_t(t.numbers.at(0))) : t.text;
            if (!isOpen) {
                if (t.kind == Token::kWord)
                    out.name = text;
            } else if (text == "[" || text == "]") {
                isSize = text == "[";
            } else if (text.starts_with('{')) {
                if (!isSize)
                    out.id = text;
            } else if (text == ";") {
                if (words.size() == 2)
                    out.members.push_back({words[0], words[1], sizes});
                words.clear();
                sizes.clear();
            } else if (isSize) {
                sizes.push_back(text);
            } else if (!text.empty() && text != "array" && text != ",") {
                words.push_back(text);
            }
        }
    }

    // One whose type has been read, to the end of its brace.
    Error object(std::string type, int deep, std::shared_ptr<Object> &out) {
        if (deep > kMostDeep)
            return Error::fail("the .x file's objects are too deep in one another");
        out = std::make_shared<Object>();
        out->type = std::move(type);
        Token t = _tokens.next();
        if (t.kind == Token::kWord || t.kind == Token::kNumbers) {
            out->name = t.text;
            t = _tokens.next();
        }
        if (t.kind != Token::kOpen)
            return Error::fail("no { after " + out->type + " in the .x file");
        for (;;) {
            t = _tokens.next();
            switch (t.kind) {
            case Token::kEnd:
            case Token::kBad:
                return cut();
            case Token::kClose:
                if (!out->name.empty())
                    _named[out->name] = out;
                return Error::success();
            case Token::kOther:
                if (out->id.empty() && t.text.starts_with('{'))
                    out->id = std::move(t.text);
                break;
            case Token::kString:
                out->strings.push_back(std::move(t.text));
                break;
            case Token::kNumbers:
                out->numbers.insert(out->numbers.end(), t.numbers.begin(), t.numbers.end());
                break;
            case Token::kOpen:
                if (Error e = reference(*out))
                    return e;
                break;
            case Token::kWord: {
                Object::Part part;
                if (Error e = object(std::move(t.text), deep + 1, part.object))
                    return e;
                part.name = part.object->name;
                out->parts.push_back(std::move(part));
                break;
            }
            }
        }
    }

    // A name in braces of its own, with or without its GUID.
    Error reference(Object &in) {
        Object::Part part;
        part.reference = true;
        for (;;) {
            const Token t = _tokens.next();
            if (t.kind == Token::kEnd || t.kind == Token::kBad)
                return cut();
            if (t.kind == Token::kClose)
                break;
            if (t.kind == Token::kWord || t.kind == Token::kNumbers)
                part.name = t.text;
        }
        const auto it = _named.find(part.name);
        if (it != _named.end())
            part.object = it->second;
        in.parts.push_back(std::move(part));
        return Error::success();
    }
};

// Lays out an object's numbers and strings, taken in order.
class LayingOut {
public:
    LayingOut(const Object &from, const std::vector<Template> &templates, Layout &out)
        : _from(from), _templates(templates), _out(out) {}

    Error structure(const Template &of, bool isOutermost, int deep = 0) {
        if (deep > kMostDeep)
            return Error::fail("the template " + of.name + " is in itself");
        std::map<std::string, size_t> counts; // whole members so far, which may be an array's size
        for (const Template::Member &member : of.members) {
            size_t count = 1;
            for (const std::string &size : member.sizes) {
                const auto named = counts.find(size);
                const size_t each =
                    named != counts.end() ? named->second : size_t(std::strtoul(size.c_str(), nullptr, 10));
                // Each of them takes a number or a string at least.
                if (each && count > (_from.numbers.size() + _from.strings.size()) / each)
                    return tooLittle(member);
                count *= each;
            }
            const size_t from = _out.bytes.size();
            for (size_t i = 0; i < count; ++i) {
                const size_t before = _out.bytes.size();
                if (Error e = value(member, deep))
                    return e;
                if (_out.bytes.size() == before)
                    break; // of a template with nothing in it
            }
            if (isOutermost)
                _out.members[member.name] = {from, _out.bytes.size() - from};
            if (member.sizes.empty() && _last >= 0 && _last < 4294967296.0)
                counts[member.name] = size_t(_last);
        }
        return Error::success();
    }

private:
    const Object &_from;
    const std::vector<Template> &_templates;
    Layout &_out;
    size_t _number = 0;
    size_t _string = 0;
    double _last = 0;

    Error tooLittle(const Template::Member &member) const {
        return Error::fail(_from.type + " " + _from.name + " ends before its " + member.name);
    }

    template<typename T>
    void put(T v) {
        const size_t at = _out.bytes.size();
        _out.bytes.resize(at + sizeof v);
        std::memcpy(_out.bytes.data() + at, &v, sizeof v);
    }

    Error value(const Template::Member &member, int deep) {
        const std::string &type = member.type;
        if (type == "STRING" || type == "LPSTR" || type == "CSTRING") {
            if (_string >= _from.strings.size())
                return tooLittle(member);
            _out.strings.emplace_back(_out.bytes.size(), _from.strings[_string++]);
            put<uint32_t>(0);
            return Error::success();
        }
        const auto part =
            std::find_if(_templates.begin(), _templates.end(), [&](const Template &each) { return each.name == type; });
        if (part != _templates.end())
            return structure(*part, false, deep + 1);
        if (_number >= _from.numbers.size())
            return tooLittle(member);
        _last = _from.numbers[_number++];
        const auto whole = std::isnan(_last) ? 0 : uint32_t(int64_t(std::clamp(_last, -2147483648.0, 4294967295.0)));
        if (type == "FLOAT")
            put(float(_last));
        else if (type == "DOUBLE")
            put(_last);
        else if (type == "DWORD" || type == "SDWORD")
            put(whole);
        else if (type == "WORD" || type == "SWORD")
            put(uint16_t(whole));
        else if (type == "CHAR" || type == "UCHAR" || type == "BYTE")
            put(uint8_t(whole));
        else
            return Error::fail("no template " + type + " for the .x file's " + _from.type);
        return Error::success();
    }
};

} // namespace

const Object *Object::find(const std::string &partType) const {
    for (const Part &p : parts)
        if (p.object && p.object->type == partType)
            return p.object.get();
    return nullptr;
}

Error read(const uint8_t *data, size_t size, std::vector<std::shared_ptr<Object>> &objects,
           std::vector<Template> *templates) {
    objects.clear();
    if (templates)
        templates->clear();
    if (size < kHeaderSize || std::memcmp(data, "xof ", 4) != 0)
        return Error::fail("not a .x file");
    const std::string format(reinterpret_cast<const char *>(data) + 8, 4);
    if (format == "txt ") {
        TextTokens tokens(data + kHeaderSize, size - kHeaderSize);
        return Reader(tokens, templates).all(objects);
    }
    if (format == "bin ") {
        BinaryTokens tokens(data + kHeaderSize, size - kHeaderSize, std::memcmp(data + 12, "0064", 4) == 0);
        return Reader(tokens, templates).all(objects);
    }
    return Error::fail("a .x file of a kind that isn't read: " + format);
}

Error layOut(const Object &object, const Template &of, const std::vector<Template> &templates, Layout &out) {
    out = {};
    return LayingOut(object, templates, out).structure(of, true);
}

Writer::Writer(bool binary) : _binary(binary), _out(binary ? "xof 0302bin 0032" : "xof 0302txt 0032\n") {
}

void Writer::token(uint16_t t) {
    _out += char(t & 255);
    _out += char(t >> 8);
}

void Writer::put32(uint32_t v) {
    for (int i = 0; i < 4; ++i)
        _out += char(v >> (8 * i) & 255);
}

void Writer::put(uint16_t t, const std::string &s) {
    token(t);
    put32(uint32_t(s.size()));
    _out += s;
}

void Writer::list(uint16_t t, std::vector<uint32_t> &values) {
    if (values.empty())
        return;
    token(t);
    put32(uint32_t(values.size()));
    for (const uint32_t v : values)
        put32(v);
    values.clear();
}

void Writer::lists() {
    list(6, _wholes);
    list(7, _reals);
}

void Writer::templates(const std::string &text) {
    if (!_binary) {
        _out += text;
        return;
    }
    const std::map<std::string, uint16_t> words = {{"template", 31}, {"WORD", 40},   {"DWORD", 41}, {"FLOAT", 42},
                                                   {"DOUBLE", 43},   {"STRING", 49}, {"array", 52}};
    const std::map<char, uint16_t> marks = {{'{', 10}, {'}', 11}, {'[', 14}, {']', 15},
                                            {'.', 18}, {',', 19}, {';', 20}};
    for (size_t at = 0; at < text.size();) {
        const char c = text[at];
        if (c == '<') { // a UUID: its fields' digits, each field least significant byte first but the last 8 bytes
            std::string digits = text.substr(at + 1, 36);
            digits.erase(std::remove(digits.begin(), digits.end(), '-'), digits.end());
            token(5);
            for (const int i : {3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15})
                _out += char(std::strtoul(digits.substr(size_t(i) * 2, 2).c_str(), nullptr, 16));
            at += 38;
        } else if (const auto mark = marks.find(c); mark != marks.end()) {
            token(mark->second);
            ++at;
        } else if (std::isdigit(uint8_t(c))) {
            token(3);
            size_t after = 0;
            put32(uint32_t(std::stoul(text.substr(at, 9), &after)));
            at += after;
        } else if (std::isalpha(uint8_t(c))) {
            const size_t from = at;
            while (at < text.size() && (std::isalnum(uint8_t(text[at])) || text[at] == '_'))
                ++at;
            const std::string word = text.substr(from, at - from);
            const auto known = words.find(word);
            if (known != words.end())
                token(known->second);
            else
                put(1, word);
        } else {
            ++at;
        }
    }
}

void Writer::begin(const std::string &type, const std::string &name) {
    std::string clean = name;
    for (char &c : clean)
        if (!std::isalnum(uint8_t(c)) && c != '_')
            c = '_';
    if (!clean.empty() && std::isdigit(uint8_t(clean[0])))
        clean.insert(clean.begin(), '_');
    if (!_binary) {
        _out += type + (clean.empty() ? "" : " " + clean) + " {\n";
        return;
    }
    lists();
    put(1, type);
    if (!clean.empty())
        put(1, clean);
    token(10);
}

void Writer::end() {
    if (!_binary) {
        _out += "}\n";
        return;
    }
    lists();
    token(11);
}

void Writer::whole(uint32_t v, const char *after) {
    if (!_binary) {
        _out += std::to_string(v) + after + "\n";
        return;
    }
    list(7, _reals);
    _wholes.push_back(v);
}

void Writer::real(float v, const char *after) {
    if (!_binary) {
        char text[64];
        std::snprintf(text, sizeof text, "%.6f%s\n", double(v), after);
        _out += text;
        return;
    }
    list(6, _wholes);
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    _reals.push_back(bits);
}

void Writer::string(const std::string &v) {
    if (!_binary) {
        _out += '"' + v + "\";\n";
        return;
    }
    lists();
    put(2, v);
    token(20);
}

std::vector<uint8_t> Writer::finish() {
    lists();
    return {_out.begin(), _out.end()};
}

} // namespace reluva::xfile
