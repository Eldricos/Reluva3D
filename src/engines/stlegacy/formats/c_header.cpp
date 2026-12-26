// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/c_header.h"

#include "engines/stlegacy/formats/c_tokens.h"

#include <charconv>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <system_error>

namespace reluva::stlegacy {

namespace {

constexpr int kMaxIncludeDepth = 16;

bool isBasicType(const std::string &t) {
    return t == "int" || t == "long" || t == "char" || t == "float" || t == "double";
}

bool isIntegerType(const std::string &t) {
    return t == "int" || t == "long" || t == "char";
}

// A real taken to an integer as x87's fistp in truncating mode does: out
// of range is the "integer indefinite", 0x80000000.
int32_t truncateToInt(double v) {
    if (!(v > -2147483649.0 && v < 2147483648.0))
        return INT32_MIN;
    return int32_t(v);
}

// A value made the declared type's, as an assignment in C makes it.
CValue convert(const CValue &v, const std::string &type) {
    CValue out;
    if (isIntegerType(type)) {
        out.type = CValue::Type::kInteger;
        out.integer = v.type == CValue::Type::kInteger ? v.integer : truncateToInt(v.real);
        if (type == "char")
            out.integer = int8_t(uint8_t(out.integer));
    } else {
        out.type = CValue::Type::kReal;
        out.real = v.number();
        if (type == "float")
            out.real = double(float(out.real));
    }
    return out;
}

class Parser {
public:
    Parser(const CIncludeReader &include, CDeclarations &out) : _include(include), _out(out) {}

    Error file(std::string_view data, int depth);

private:
    Error fail(const std::string &what) const {
        const int line = _pos < _t->size() ? (*_t)[_pos].line : _t->empty() ? 1 : _t->back().line;
        return Error::fail("line " + std::to_string(line) + ": " + what);
    }
    const CToken *peek() const { return _pos < _t->size() ? &(*_t)[_pos] : nullptr; }
    bool atPunct(char c) const { return peek() && peek()->punct(c); }
    Error expect(char c);
    Error directive(const CToken &tok, int depth);
    Error structDecl();
    Error declaration();
    Error initializer(const CField &field, int count, std::vector<CValue> &values);
    Error fieldValue(const CField &field, CValue &out);
    Error expression(CValue &out);
    Error term(CValue &out);
    Error unary(CValue &out);
    Error primary(CValue &out);
    const CStruct *findStruct(const std::string &name) const;
    bool skipping() const;

    const CIncludeReader &_include;
    CDeclarations &_out;
    const std::vector<CToken> *_t = nullptr;
    size_t _pos = 0;
    std::vector<bool> _conditions; // each open #if's: whether its lines count
};

bool Parser::skipping() const {
    for (const bool on : _conditions)
        if (!on)
            return true;
    return false;
}

Error Parser::expect(char c) {
    if (!atPunct(c))
        return fail(std::string("'") + c + "' expected");
    ++_pos;
    return Error::success();
}

const CStruct *Parser::findStruct(const std::string &name) const {
    for (const CStruct &s : _out.structs)
        if (s.name == name)
            return &s;
    return nullptr;
}

Error Parser::file(std::string_view data, int depth) {
    std::vector<CToken> tokens;
    if (Error err = tokenizeC(data, tokens))
        return err;
    const std::vector<CToken> *saved = _t;
    const size_t savedPos = _pos;
    _t = &tokens;
    _pos = 0;
    const size_t openConditions = _conditions.size();
    Error result = Error::success();
    while (const CToken *tok = peek()) {
        if (tok->kind == CToken::Kind::kDirective) {
            ++_pos;
            result = directive(*tok, depth);
        } else if (skipping()) {
            ++_pos;
        } else if (tok->is(CToken::Kind::kName, "struct")) {
            result = structDecl();
        } else if (tok->punct(';')) {
            ++_pos;
        } else {
            result = declaration();
        }
        if (result)
            break;
    }
    if (!result && _conditions.size() != openConditions)
        result = fail("an #if that doesn't end in its file");
    _t = saved;
    _pos = savedPos;
    return result;
}

Error Parser::directive(const CToken &tok, int depth) {
    std::vector<CToken> words;
    if (Error err = tokenizeC(tok.text, words))
        return err;
    if (words.empty() || words[0].kind != CToken::Kind::kName)
        return fail("an empty directive");
    const std::string &what = words[0].text;
    auto defined = [&](const std::string &name) {
        for (const auto &[n, v] : _out.defines)
            if (n == name)
                return true;
        return false;
    };
    if (what == "ifdef" || what == "ifndef") {
        if (words.size() < 2)
            return fail("#" + what + " without a name");
        _conditions.push_back(defined(words[1].text) == (what == "ifdef"));
        return Error::success();
    }
    if (what == "else" || what == "endif") {
        if (_conditions.empty())
            return fail("#" + what + " without an #if");
        if (what == "else")
            _conditions.back() = !_conditions.back();
        else
            _conditions.pop_back();
        return Error::success();
    }
    if (skipping() || what == "pragma")
        return Error::success();
    if (what == "include") {
        if (words.size() < 2 || words[1].kind != CToken::Kind::kString)
            return fail("#include without a name in quotes");
        const std::string &name = words[1].text;
        _out.includes.push_back(name);
        if (depth >= kMaxIncludeDepth)
            return fail("#include nested more than " + std::to_string(kMaxIncludeDepth) + " deep");
        const std::optional<std::string> text = _include(name);
        if (!text) {
            _out.missing.push_back(name);
            return Error::success();
        }
        if (Error err = file(*text, depth + 1))
            return Error::fail(name + ": " + err.message);
        return Error::success();
    }
    if (what == "define") {
        if (words.size() < 2 || words[1].kind != CToken::Kind::kName)
            return fail("#define without a name");
        CValue value;
        value.type = CValue::Type::kString;
        if (words.size() == 3 && words[2].kind == CToken::Kind::kString) {
            value.string = words[2].text;
        } else if (words.size() > 2) {
            const std::vector<CToken> *saved = _t;
            const size_t savedPos = _pos;
            const std::vector<CToken> rest(words.begin() + 2, words.end());
            _t = &rest;
            _pos = 0;
            Error err = expression(value);
            if (!err && _pos != rest.size())
                err = fail("more after a #define's value");
            _t = saved;
            _pos = savedPos;
            if (err)
                return err;
        }
        _out.defines.emplace_back(words[1].text, value);
        return Error::success();
    }
    if (what == "undef") {
        if (words.size() < 2)
            return fail("#undef without a name");
        for (size_t i = _out.defines.size(); i-- > 0;)
            if (_out.defines[i].first == words[1].text)
                _out.defines.erase(_out.defines.begin() + ptrdiff_t(i));
        return Error::success();
    }
    return fail("the directive #" + what + ", which isn't read");
}

Error Parser::structDecl() {
    ++_pos;
    const CToken *name = peek();
    if (!name || name->kind != CToken::Kind::kName)
        return fail("a struct without a name");
    CStruct s;
    s.name = name->text;
    ++_pos;
    if (Error err = expect('{'))
        return err;
    while (!atPunct('}')) {
        const CToken *type = peek();
        if (!type || type->kind != CToken::Kind::kName || (!isBasicType(type->text) && !findStruct(type->text)))
            return fail("a field of a type that isn't one");
        ++_pos;
        const CToken *field = peek();
        if (!field || field->kind != CToken::Kind::kName)
            return fail("a field without a name");
        CField f{type->text, field->text, 0};
        ++_pos;
        if (atPunct('[')) {
            ++_pos;
            CValue size;
            if (Error err = expression(size))
                return err;
            if (f.type != "char" || size.type != CValue::Type::kInteger || size.integer <= 0)
                return fail("a field's array that isn't a char array with a size");
            f.chars = size.integer;
            if (Error err = expect(']'))
                return err;
        }
        if (Error err = expect(';'))
            return err;
        s.fields.push_back(std::move(f));
    }
    ++_pos;
    if (Error err = expect(';'))
        return err;
    _out.structs.push_back(std::move(s));
    return Error::success();
}

Error Parser::declaration() {
    const CToken *type = peek();
    if (!type || type->kind != CToken::Kind::kName || (!isBasicType(type->text) && !findStruct(type->text)))
        return fail("a declaration of a type that isn't one");
    ++_pos;
    const CToken *name = peek();
    if (!name || name->kind != CToken::Kind::kName)
        return fail("a declaration without a name");
    ++_pos;
    CVariable var;
    var.declared = {type->text, name->text, 0};
    bool array = false;
    if (atPunct('[')) {
        ++_pos;
        array = true;
        if (!atPunct(']')) {
            CValue size;
            if (Error err = expression(size))
                return err;
            if (size.type != CValue::Type::kInteger || size.integer <= 0)
                return fail("an array whose size isn't a whole number above 0");
            if (var.declared.type == "char")
                var.declared.chars = size.integer;
            else
                var.count = size.integer;
        }
        if (Error err = expect(']'))
            return err;
        if (array && !findStruct(var.declared.type) && var.declared.type != "char")
            return fail("an array of numbers, which isn't read");
    }
    if (atPunct('=')) {
        ++_pos;
        if (Error err = initializer(var.declared, array ? std::max(var.count, 1) : 0, var.values))
            return err;
        if (array && var.count == 0 && findStruct(var.declared.type)) {
            const size_t fields = findStruct(var.declared.type)->fields.size();
            var.count = int(fields ? var.values.size() / fields : 0);
        }
    }
    if (Error err = expect(';'))
        return err;
    _out.variables.push_back(std::move(var));
    return Error::success();
}

Error Parser::fieldValue(const CField &field, CValue &out) {
    const CToken *tok = peek();
    if (!tok)
        return fail("a value expected");
    if (field.chars > 0) {
        if (tok->kind != CToken::Kind::kString)
            return fail("a string expected for '" + field.name + "'");
        out.type = CValue::Type::kString;
        // As strncpy into the array leaves it: at most its size less the NUL.
        out.string = tok->text.substr(0, size_t(field.chars - 1));
        ++_pos;
        return Error::success();
    }
    if (field.type == "char" && tok->kind == CToken::Kind::kChar) {
        if (tok->text.size() != 1)
            return fail("a character that isn't one");
        out.type = CValue::Type::kInteger;
        out.integer = int8_t(uint8_t(tok->text[0]));
        ++_pos;
        return Error::success();
    }
    CValue v;
    if (Error err = expression(v))
        return err;
    if (v.type == CValue::Type::kString)
        return fail("a string where '" + field.name + "' takes a number");
    out = convert(v, field.type);
    return Error::success();
}

// A plain variable's value, or a struct's (or array of them) in braces,
// filled field after field; braces inside are passed over.
Error Parser::initializer(const CField &field, int count, std::vector<CValue> &values) {
    const CStruct *s = findStruct(field.type);
    if (!s)
        return fieldValue(field, values.emplace_back());
    if (s->fields.empty())
        return fail("a struct with no fields given values");
    if (Error err = expect('{'))
        return err;
    const size_t room = size_t(count > 0 ? count : 1) * s->fields.size();
    int braces = 0;
    for (;;) {
        if (atPunct('{')) {
            ++_pos;
            ++braces;
            continue;
        }
        if (atPunct('}')) {
            ++_pos;
            if (braces-- == 0)
                return Error::success();
            if (atPunct(','))
                ++_pos;
            continue;
        }
        if (values.size() >= room)
            return fail("more values than '" + field.name + "' holds");
        const CField &next = s->fields[values.size() % s->fields.size()];
        if (Error err = fieldValue(next, values.emplace_back()))
            return err;
        if (atPunct(','))
            ++_pos;
        else if (!atPunct('}'))
            return fail("',' or '}' expected");
    }
}

Error Parser::expression(CValue &out) {
    if (Error err = term(out))
        return err;
    while (atPunct('+') || atPunct('-')) {
        const bool add = atPunct('+');
        ++_pos;
        CValue rhs;
        if (Error err = term(rhs))
            return err;
        if (out.type == CValue::Type::kString || rhs.type == CValue::Type::kString)
            return fail("arithmetic on a string");
        if (out.type == CValue::Type::kInteger && rhs.type == CValue::Type::kInteger) {
            out.integer = int32_t(add ? uint32_t(out.integer) + uint32_t(rhs.integer)
                                      : uint32_t(out.integer) - uint32_t(rhs.integer));
        } else {
            out.real = add ? out.number() + rhs.number() : out.number() - rhs.number();
            out.type = CValue::Type::kReal;
        }
    }
    return Error::success();
}

Error Parser::term(CValue &out) {
    if (Error err = unary(out))
        return err;
    while (atPunct('*') || atPunct('/')) {
        const bool multiply = atPunct('*');
        ++_pos;
        CValue rhs;
        if (Error err = unary(rhs))
            return err;
        if (out.type == CValue::Type::kString || rhs.type == CValue::Type::kString)
            return fail("arithmetic on a string");
        if (out.type == CValue::Type::kInteger && rhs.type == CValue::Type::kInteger) {
            if (multiply) {
                out.integer = int32_t(uint32_t(out.integer) * uint32_t(rhs.integer));
            } else if (rhs.integer == 0 || (out.integer == INT32_MIN && rhs.integer == -1)) {
                return fail("a whole number divided by 0");
            } else {
                out.integer /= rhs.integer;
            }
        } else {
            out.real = multiply ? out.number() * rhs.number() : out.number() / rhs.number();
            out.type = CValue::Type::kReal;
        }
    }
    return Error::success();
}

Error Parser::unary(CValue &out) {
    if (atPunct('-') || atPunct('+')) {
        const bool negate = atPunct('-');
        ++_pos;
        if (Error err = unary(out))
            return err;
        if (out.type == CValue::Type::kString)
            return fail("a sign on a string");
        if (negate) {
            out.integer = int32_t(0u - uint32_t(out.integer));
            out.real = -out.real;
        }
        return Error::success();
    }
    // A cast: a basic type in parentheses.
    if (atPunct('(') && _pos + 2 < _t->size() && (*_t)[_pos + 1].kind == CToken::Kind::kName &&
        isBasicType((*_t)[_pos + 1].text) && (*_t)[_pos + 2].punct(')')) {
        const std::string type = (*_t)[_pos + 1].text;
        _pos += 3;
        CValue v;
        if (Error err = unary(v))
            return err;
        if (v.type == CValue::Type::kString)
            return fail("a cast of a string");
        out = convert(v, type);
        return Error::success();
    }
    return primary(out);
}

Error Parser::primary(CValue &out) {
    const CToken *tok = peek();
    if (!tok)
        return fail("a value expected");
    if (tok->punct('(')) {
        ++_pos;
        if (Error err = expression(out))
            return err;
        return expect(')');
    }
    if (tok->kind == CToken::Kind::kNumber) {
        const std::string &t = tok->text;
        out = CValue();
        if (t.find('.') == std::string::npos) {
            uint32_t v = 0;
            const auto [end, error] = std::from_chars(t.data(), t.data() + t.size(), v);
            if (error != std::errc() || end != t.data() + t.size())
                return fail("a whole number that doesn't fit in 32 bits");
            out.integer = int32_t(v);
        } else {
            out.type = CValue::Type::kReal;
            const auto [end, error] = std::from_chars(t.data(), t.data() + t.size(), out.real);
            if (error != std::errc() || end != t.data() + t.size())
                return fail("a number that isn't one");
        }
        ++_pos;
        return Error::success();
    }
    if (tok->kind == CToken::Kind::kString) {
        out = CValue();
        out.type = CValue::Type::kString;
        out.string = tok->text;
        ++_pos;
        return Error::success();
    }
    if (tok->kind == CToken::Kind::kName) {
        // An earlier variable's value, else a #define's.
        for (size_t i = _out.variables.size(); i-- > 0;) {
            const CVariable &v = _out.variables[i];
            if (v.declared.name == tok->text && v.count == 0 && v.values.size() == 1) {
                out = v.values[0];
                ++_pos;
                return Error::success();
            }
        }
        for (size_t i = _out.defines.size(); i-- > 0;)
            if (_out.defines[i].first == tok->text) {
                out = _out.defines[i].second;
                ++_pos;
                return Error::success();
            }
        // IParser says so and goes on, the name worth -1 (0x625908).
        _out.warnings.push_back("line " + std::to_string(tok->line) + ": '" + tok->text +
                                "' isn't declared: taken as -1");
        out = CValue();
        out.type = CValue::Type::kReal;
        out.real = -1;
        ++_pos;
        return Error::success();
    }
    return fail("a value expected, not '" + tok->text + "'");
}

} // namespace

const CVariable *CDeclarations::find(std::string_view name) const {
    for (size_t i = variables.size(); i-- > 0;)
        if (variables[i].declared.name == name)
            return &variables[i];
    return nullptr;
}

Error parseCDeclarations(std::string_view data, const CIncludeReader &include, CDeclarations &out) {
    out = CDeclarations();
    Parser parser(include, out);
    return parser.file(data, 0);
}

} // namespace reluva::stlegacy
