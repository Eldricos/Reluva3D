// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The preprocessor is C's, as the HLSL documentation says its own is; the
// declarations are HLSL's and the effect format's, from Microsoft's
// documentation of each (Variable Syntax, Annotation Syntax, Technique and
// Pass Syntax, Sampler State).

#include "emulation/x86/directx/effect_text.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>
#include <string_view>

namespace reluva::x86::fx {

namespace {

constexpr int kMostIncludes = 32; // deep: more is taken as an include of itself

bool identStart(char ch) {
    return std::isalpha(uint8_t(ch)) || ch == '_';
}

bool identChar(char ch) {
    return std::isalnum(uint8_t(ch)) || ch == '_';
}

std::string lower(std::string s) {
    for (char &ch : s)
        ch = char(std::tolower(uint8_t(ch)));
    return s;
}

std::string trim(std::string_view s) {
    size_t a = 0;
    size_t b = s.size();
    while (a < b && std::isspace(uint8_t(s[a])))
        ++a;
    while (b > a && std::isspace(uint8_t(s[b - 1])))
        --b;
    return std::string(s.substr(a, b - a));
}

// Lines joined where they end in a backslash, and comments made spaces,
// each line's end kept so that lines count as written.
std::string clean(const std::string &text) {
    std::string joined;
    joined.reserve(text.size());
    int held = 0; // line ends joined away, put back after the line
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && (i + 1 < text.size() && (text[i + 1] == '\n' || text[i + 1] == '\r'))) {
            i += text[i + 1] == '\r' && i + 2 < text.size() && text[i + 2] == '\n' ? 2 : 1;
            ++held;
            continue;
        }
        if (text[i] == '\r')
            continue;
        joined += text[i];
        if (text[i] == '\n') {
            joined.append(size_t(held), '\n');
            held = 0;
        }
    }
    std::string out;
    out.reserve(joined.size());
    for (size_t i = 0; i < joined.size(); ++i) {
        const char ch = joined[i];
        if (ch == '"') { // a string, to its end on the line
            size_t end = i + 1;
            while (end < joined.size() && joined[end] != '"' && joined[end] != '\n')
                end += joined[end] == '\\' ? 2 : 1;
            end = std::min(end + 1, joined.size());
            out.append(joined, i, end - i);
            i = end - 1;
        } else if (ch == '/' && i + 1 < joined.size() && joined[i + 1] == '/') {
            while (i < joined.size() && joined[i] != '\n')
                ++i;
            if (i < joined.size())
                out += '\n';
        } else if (ch == '/' && i + 1 < joined.size() && joined[i + 1] == '*') {
            out += ' ';
            i += 2;
            while (i < joined.size() && !(joined[i] == '*' && i + 1 < joined.size() && joined[i + 1] == '/')) {
                if (joined[i] == '\n')
                    out += '\n';
                ++i;
            }
            ++i;
        } else {
            out += ch;
        }
    }
    return out;
}

struct Macro {
    bool function = false;
    std::vector<std::string> params;
    std::string body;
};

// The arithmetic of #if, on what's left once macros are expanded:
// integers, every C operator but assignment and the comma, and `defined`
// done before.
class Condition {
public:
    explicit Condition(std::string_view text) : _t(text) {}
    std::optional<long long> value() {
        const long long v = ternary();
        skip();
        if (!_ok || _at != _t.size())
            return std::nullopt;
        return v;
    }

private:
    std::string_view _t;
    size_t _at = 0;
    bool _ok = true;

    void skip() {
        while (_at < _t.size() && std::isspace(uint8_t(_t[_at])))
            ++_at;
    }
    bool take(std::string_view op) {
        skip();
        if (_t.substr(_at, op.size()) != op)
            return false;
        // Not the first half of a longer operator.
        if (op.size() == 1 && _at + 1 < _t.size()) {
            const char next = _t[_at + 1];
            if ((op == "&" && next == '&') || (op == "|" && next == '|') ||
                (op == "<" && (next == '<' || next == '=')) || (op == ">" && (next == '>' || next == '=')) ||
                (op == "!" && next == '='))
                return false;
        }
        _at += op.size();
        return true;
    }
    long long ternary() {
        const long long c = logicalOr();
        if (!take("?"))
            return c;
        const long long a = ternary();
        if (!take(":"))
            _ok = false;
        const long long b = ternary();
        return c ? a : b;
    }
    long long logicalOr() {
        long long v = logicalAnd();
        while (take("||")) {
            const long long r = logicalAnd();
            v = v || r;
        }
        return v;
    }
    long long logicalAnd() {
        long long v = bitOr();
        while (take("&&")) {
            const long long r = bitOr();
            v = v && r;
        }
        return v;
    }
    long long bitOr() {
        long long v = bitXor();
        while (take("|"))
            v |= bitXor();
        return v;
    }
    long long bitXor() {
        long long v = bitAnd();
        while (take("^"))
            v ^= bitAnd();
        return v;
    }
    long long bitAnd() {
        long long v = equality();
        while (take("&"))
            v &= equality();
        return v;
    }
    long long equality() {
        long long v = relation();
        for (;;) {
            if (take("=="))
                v = v == relation();
            else if (take("!="))
                v = v != relation();
            else
                return v;
        }
    }
    long long relation() {
        long long v = shift();
        for (;;) {
            if (take("<="))
                v = v <= shift();
            else if (take(">="))
                v = v >= shift();
            else if (take("<"))
                v = v < shift();
            else if (take(">"))
                v = v > shift();
            else
                return v;
        }
    }
    long long shift() {
        long long v = sum();
        for (;;) {
            if (take("<<"))
                v <<= (sum() & 63);
            else if (take(">>"))
                v >>= (sum() & 63);
            else
                return v;
        }
    }
    long long sum() {
        long long v = product();
        for (;;) {
            if (take("+"))
                v += product();
            else if (take("-"))
                v -= product();
            else
                return v;
        }
    }
    long long product() {
        long long v = unary();
        for (;;) {
            if (take("*")) {
                v *= unary();
            } else if (take("/") || take("%")) {
                const bool divide = _t[_at - 1] == '/';
                const long long r = unary();
                if (r == 0) {
                    _ok = false;
                    return 0;
                }
                v = divide ? v / r : v % r;
            } else {
                return v;
            }
        }
    }
    long long unary() {
        if (take("!"))
            return !unary();
        if (take("-"))
            return -unary();
        if (take("+"))
            return unary();
        if (take("~"))
            return ~unary();
        if (take("(")) {
            const long long v = ternary();
            if (!take(")"))
                _ok = false;
            return v;
        }
        skip();
        if (_at < _t.size() && std::isdigit(uint8_t(_t[_at]))) {
            const std::string digits(_t.substr(_at));
            char *end = nullptr;
            const long long v = std::strtoll(digits.c_str(), &end, 0);
            _at += size_t(end - digits.c_str());
            while (_at < _t.size() && (_t[_at] == 'u' || _t[_at] == 'U' || _t[_at] == 'l' || _t[_at] == 'L'))
                ++_at;
            return v;
        }
        // A name no macro defines is 0.
        if (_at < _t.size() && identStart(_t[_at])) {
            while (_at < _t.size() && identChar(_t[_at]))
                ++_at;
            return 0;
        }
        _ok = false;
        return 0;
    }
};

class Preprocessor {
public:
    Preprocessor(const std::vector<Define> &defines, const Include &include) : _include(include) {
        for (const auto &[name, value] : defines)
            _macros[name] = {false, {}, value};
    }

    Error run(const std::string &text, int depth, std::string &out) {
        if (depth > kMostIncludes)
            return Error::fail("includes nested more than " + std::to_string(kMostIncludes) + " deep");
        const std::string cleaned = clean(text);
        struct Branch {
            bool active;  // lines here are kept
            bool taken;   // one of its branches has been kept
            bool outside; // the block it's in is kept
        };
        std::vector<Branch> branches;
        const auto active = [&] { return branches.empty() || branches.back().active; };
        std::string chunk; // lines kept since the last directive, expanded together
        const auto flush = [&] {
            std::set<std::string> busy;
            out += expand(chunk, busy);
            chunk.clear();
        };
        size_t at = 0;
        int line = 0;
        while (at < cleaned.size()) {
            size_t end = cleaned.find('\n', at);
            if (end == std::string::npos)
                end = cleaned.size();
            const std::string_view whole(cleaned.data() + at, end - at);
            at = end + 1;
            ++line;
            const std::string body = trim(whole);
            if (body.empty() || body[0] != '#') {
                if (active())
                    chunk.append(whole).append("\n");
                else
                    chunk += '\n';
                continue;
            }
            flush();
            out += '\n';
            size_t i = 1;
            while (i < body.size() && std::isspace(uint8_t(body[i])))
                ++i;
            size_t j = i;
            while (j < body.size() && identChar(body[j]))
                ++j;
            const std::string directive = body.substr(i, j - i);
            const std::string rest = trim(std::string_view(body).substr(j));
            const auto where = [&] { return " on line " + std::to_string(line); };
            if (directive == "if" || directive == "ifdef" || directive == "ifndef") {
                bool yes = false;
                if (active()) {
                    if (directive == "if") {
                        const std::optional<bool> v = condition(rest);
                        if (!v)
                            return Error::fail("#if " + rest + " isn't a condition" + where());
                        yes = *v;
                    } else {
                        yes = _macros.count(firstName(rest)) == (directive == "ifdef" ? 1u : 0u);
                    }
                }
                branches.push_back({active() && yes, yes, active()});
            } else if (directive == "elif" || directive == "else") {
                if (branches.empty())
                    return Error::fail("#" + directive + " outside an #if" + where());
                Branch &b = branches.back();
                bool yes = !b.taken && b.outside;
                if (yes && directive == "elif") {
                    const std::optional<bool> v = condition(rest);
                    if (!v)
                        return Error::fail("#elif " + rest + " isn't a condition" + where());
                    yes = *v;
                }
                b.active = yes;
                b.taken = b.taken || yes;
            } else if (directive == "endif") {
                if (branches.empty())
                    return Error::fail("#endif outside an #if" + where());
                branches.pop_back();
            } else if (!active()) {
                continue;
            } else if (directive == "define") {
                if (Error e = define(rest))
                    return Error::fail(e.message + where());
            } else if (directive == "undef") {
                _macros.erase(firstName(rest));
            } else if (directive == "include") {
                const bool system = !rest.empty() && rest[0] == '<';
                const size_t close = rest.find(system ? '>' : '"', 1);
                if (rest.empty() || (rest[0] != '"' && !system) || close == std::string::npos)
                    return Error::fail("#include " + rest + " names no file" + where());
                const std::string name = rest.substr(1, close - 1);
                const std::optional<std::string> included = _include ? _include(name, system) : std::nullopt;
                if (!included)
                    return Error::fail("#include \"" + name + "\" isn't there" + where());
                if (Error e = run(*included, depth + 1, out))
                    return Error::fail(name + ": " + e.message);
            } else if (directive == "error") {
                return Error::fail("#error " + rest + where());
            } else if (directive != "pragma" && directive != "line" && !directive.empty()) {
                return Error::fail("#" + directive + " isn't a directive" + where());
            }
        }
        flush();
        if (!branches.empty())
            return Error::fail("an #if isn't closed by its #endif");
        return Error::success();
    }

private:
    std::map<std::string, Macro> _macros;
    const Include &_include;

    static std::string firstName(const std::string &s) {
        size_t j = 0;
        while (j < s.size() && identChar(s[j]))
            ++j;
        return s.substr(0, j);
    }

    Error define(const std::string &rest) {
        const std::string name = firstName(rest);
        if (name.empty() || !identStart(name[0]))
            return Error::fail("#define " + rest + " names nothing");
        Macro m;
        size_t at = name.size();
        if (at < rest.size() && rest[at] == '(') {
            m.function = true;
            const size_t close = rest.find(')', at);
            if (close == std::string::npos)
                return Error::fail("#define " + name + "'s arguments aren't closed");
            std::string list = rest.substr(at + 1, close - at - 1);
            for (size_t from = 0; from <= list.size();) {
                size_t comma = list.find(',', from);
                if (comma == std::string::npos)
                    comma = list.size();
                const std::string param = trim(std::string_view(list).substr(from, comma - from));
                if (!param.empty())
                    m.params.push_back(param);
                from = comma + 1;
            }
            at = close + 1;
        }
        m.body = trim(std::string_view(rest).substr(at));
        _macros[name] = std::move(m);
        return Error::success();
    }

    std::optional<bool> condition(const std::string &text) {
        // `defined NAME` and `defined(NAME)` first, as their names aren't expanded.
        std::string done;
        for (size_t i = 0; i < text.size();) {
            if (identStart(text[i]) && (i == 0 || !identChar(text[i - 1]))) {
                size_t j = i;
                while (j < text.size() && identChar(text[j]))
                    ++j;
                if (text.compare(i, j - i, "defined") == 0) {
                    size_t k = j;
                    while (k < text.size() && std::isspace(uint8_t(text[k])))
                        ++k;
                    const bool paren = k < text.size() && text[k] == '(';
                    if (paren)
                        ++k;
                    while (k < text.size() && std::isspace(uint8_t(text[k])))
                        ++k;
                    const std::string name = firstName(text.substr(k));
                    k += name.size();
                    while (paren && k < text.size() && text[k] != ')')
                        ++k;
                    done += _macros.count(name) ? " 1 " : " 0 ";
                    i = paren ? k + 1 : k;
                    continue;
                }
                done.append(text, i, j - i);
                i = j;
                continue;
            }
            done += text[i++];
        }
        std::set<std::string> busy;
        const std::optional<long long> v = Condition(expand(done, busy)).value();
        if (!v)
            return std::nullopt;
        return *v != 0;
    }

    // `text` with its macros expanded, but for those in `busy`, which are
    // being expanded already.
    std::string expand(const std::string &text, std::set<std::string> &busy) {
        std::string out;
        for (size_t i = 0; i < text.size();) {
            const char ch = text[i];
            if (ch == '"') {
                size_t end = i + 1;
                while (end < text.size() && text[end] != '"' && text[end] != '\n')
                    end += text[end] == '\\' ? 2 : 1;
                end = std::min(end + 1, text.size());
                out.append(text, i, end - i);
                i = end;
                continue;
            }
            if (std::isdigit(uint8_t(ch)) || (ch == '.' && i + 1 < text.size() && std::isdigit(uint8_t(text[i + 1])))) {
                size_t end = i;
                while (end < text.size() &&
                       (identChar(text[end]) || text[end] == '.' ||
                        ((text[end] == '+' || text[end] == '-') && (text[end - 1] == 'e' || text[end - 1] == 'E'))))
                    ++end;
                out.append(text, i, end - i);
                i = end;
                continue;
            }
            if (!identStart(ch)) {
                out += ch;
                ++i;
                continue;
            }
            size_t end = i;
            while (end < text.size() && identChar(text[end]))
                ++end;
            const std::string name = text.substr(i, end - i);
            const auto it = _macros.find(name);
            if (it == _macros.end() || busy.count(name)) {
                out += name;
                i = end;
                continue;
            }
            const Macro &m = it->second;
            std::string body = m.body;
            if (m.function) {
                size_t open = end;
                while (open < text.size() && std::isspace(uint8_t(text[open])))
                    ++open;
                if (open >= text.size() || text[open] != '(') {
                    out += name;
                    i = end;
                    continue;
                }
                std::vector<std::string> args;
                std::string arg;
                int depth = 0;
                size_t k = open + 1;
                for (; k < text.size(); ++k) {
                    const char a = text[k];
                    if (depth == 0 && (a == ',' || a == ')')) {
                        args.push_back(trim(arg));
                        arg.clear();
                        if (a == ')')
                            break;
                        continue;
                    }
                    depth += a == '(' ? 1 : a == ')' ? -1 : 0;
                    arg += a;
                }
                if (k >= text.size()) { // not closed: left as it is
                    out += name;
                    i = end;
                    continue;
                }
                if (args.size() == 1 && args[0].empty() && m.params.empty())
                    args.clear();
                for (std::string &a : args)
                    a = expand(a, busy);
                body = substitute(m, args);
                i = k + 1;
            } else {
                i = end;
            }
            busy.insert(name);
            out += expand(body, busy);
            busy.erase(name);
        }
        return out;
    }

    // A function-like macro's body with its arguments put in: # makes one a
    // string, ## joins what's either side.
    static std::string substitute(const Macro &m, const std::vector<std::string> &args) {
        const auto argOf = [&](const std::string &name) -> const std::string * {
            for (size_t p = 0; p < m.params.size(); ++p)
                if (m.params[p] == name)
                    return p < args.size() ? &args[p] : nullptr;
            return nullptr;
        };
        std::string out;
        const std::string &b = m.body;
        for (size_t i = 0; i < b.size();) {
            if (b[i] == '#' && i + 1 < b.size() && b[i + 1] == '#') {
                while (!out.empty() && std::isspace(uint8_t(out.back())))
                    out.pop_back();
                i += 2;
                while (i < b.size() && std::isspace(uint8_t(b[i])))
                    ++i;
                continue;
            }
            if (b[i] == '#') {
                size_t j = i + 1;
                while (j < b.size() && std::isspace(uint8_t(b[j])))
                    ++j;
                const std::string name = firstName(b.substr(j));
                if (const std::string *a = argOf(name)) {
                    out += '"' + *a + '"';
                    i = j + name.size();
                    continue;
                }
            }
            if (identStart(b[i])) {
                size_t j = i;
                while (j < b.size() && identChar(b[j]))
                    ++j;
                const std::string name = b.substr(i, j - i);
                const std::string *a = argOf(name);
                out += a ? *a : name;
                i = j;
                continue;
            }
            out += b[i++];
        }
        return out;
    }
};

// The parser's tokens: names, numbers, strings and single characters.
struct Token {
    enum Kind { kName, kNumber, kString, kPunct, kEnd } kind = kEnd;
    std::string text;
    size_t start = 0; // in the text
    size_t end = 0;
    int line = 1;
};

std::vector<Token> tokenize(const std::string &text) {
    std::vector<Token> out;
    int line = 1;
    for (size_t i = 0; i < text.size();) {
        const char ch = text[i];
        if (ch == '\n') {
            ++line;
            ++i;
            continue;
        }
        if (std::isspace(uint8_t(ch))) {
            ++i;
            continue;
        }
        Token t;
        t.start = i;
        t.line = line;
        if (identStart(ch)) {
            while (i < text.size() && identChar(text[i]))
                ++i;
            t.kind = Token::kName;
        } else if (std::isdigit(uint8_t(ch)) ||
                   (ch == '.' && i + 1 < text.size() && std::isdigit(uint8_t(text[i + 1])))) {
            while (i < text.size() &&
                   (identChar(text[i]) || text[i] == '.' ||
                    ((text[i] == '+' || text[i] == '-') && (text[i - 1] == 'e' || text[i - 1] == 'E'))))
                ++i;
            t.kind = Token::kNumber;
        } else if (ch == '"') {
            ++i;
            while (i < text.size() && text[i] != '"' && text[i] != '\n')
                i += text[i] == '\\' ? 2 : 1;
            i = std::min(i + 1, text.size());
            t.kind = Token::kString;
        } else {
            ++i;
            t.kind = Token::kPunct;
        }
        t.end = i;
        t.text = text.substr(t.start, i - t.start);
        out.push_back(std::move(t));
    }
    Token end;
    end.start = end.end = text.size();
    end.line = line;
    out.push_back(end);
    return out;
}

// A string token's text without its quotes, escapes read.
std::string unquote(const std::string &token) {
    std::string out;
    for (size_t i = 1; i + 1 < token.size(); ++i) {
        if (token[i] == '\\' && i + 2 < token.size()) {
            const char e = token[++i];
            out += e == 'n' ? '\n' : e == 't' ? '\t' : e;
        } else {
            out += token[i];
        }
    }
    return out;
}

struct TypeOf {
    Class cls;
    Type type;
    uint32_t rows;
    uint32_t columns;
};

// A built-in type's name; nothing for any other.
std::optional<TypeOf> builtIn(const std::string &name) {
    const std::string n = lower(name);
    static const std::map<std::string, Type> kObjects = {
        {"string", Type::kString},
        {"texture", Type::kTexture},
        {"texture1d", Type::kTexture1d},
        {"texture2d", Type::kTexture2d},
        {"texture3d", Type::kTexture3d},
        {"texturecube", Type::kTextureCube},
        {"sampler", Type::kSampler},
        {"sampler1d", Type::kSampler1d},
        {"sampler2d", Type::kSampler2d},
        {"sampler3d", Type::kSampler3d},
        {"samplercube", Type::kSamplerCube},
        {"pixelshader", Type::kPixelShader},
        {"vertexshader", Type::kVertexShader},
    };
    if (const auto it = kObjects.find(n); it != kObjects.end())
        return TypeOf{Class::kObject, it->second, 1, 1};
    if (n == "vector")
        return TypeOf{Class::kVector, Type::kFloat, 1, 4};
    if (n == "matrix")
        return TypeOf{Class::kMatrixColumns, Type::kFloat, 4, 4};
    // A scalar's name, then N or NxM.
    static const std::pair<const char *, Type> kScalars[] = {
        {"bool", Type::kBool},  {"int", Type::kInt},     {"uint", Type::kInt},    {"dword", Type::kInt},
        {"half", Type::kFloat}, {"float", Type::kFloat}, {"double", Type::kFloat}};
    for (const auto &[scalar, type] : kScalars) {
        const size_t length = std::string_view(scalar).size();
        if (n.compare(0, length, scalar) != 0)
            continue;
        const std::string rest = n.substr(length);
        if (rest.empty())
            return TypeOf{Class::kScalar, type, 1, 1};
        if (rest.size() == 1 && rest[0] >= '1' && rest[0] <= '4')
            return TypeOf{Class::kVector, type, 1, uint32_t(rest[0] - '0')};
        if (rest.size() == 3 && rest[0] >= '1' && rest[0] <= '4' && rest[1] == 'x' && rest[2] >= '1' && rest[2] <= '4')
            return TypeOf{Class::kMatrixColumns, type, uint32_t(rest[0] - '0'), uint32_t(rest[2] - '0')};
    }
    return std::nullopt;
}

class Parser {
public:
    explicit Parser(const std::string &text) : _text(text), _t(tokenize(text)) {}

    Error run(Effect &out) {
        while (peek().kind != Token::kEnd) {
            if (Error e = topLevel(out))
                return e;
        }
        return Error::success();
    }

private:
    const std::string &_text;
    std::vector<Token> _t;
    size_t _at = 0;
    std::map<std::string, Variable> _structs;
    std::map<std::string, long long> _constants; // static const ints, for array sizes

    const Token &peek(size_t ahead = 0) const { return _t[std::min(_at + ahead, _t.size() - 1)]; }
    const Token &next() {
        const Token &t = peek();
        if (_at < _t.size() - 1)
            ++_at;
        return t;
    }
    bool is(const char *text, size_t ahead = 0) const {
        return peek(ahead).text == text && peek(ahead).kind != Token::kString;
    }
    bool take(const char *text) {
        if (!is(text))
            return false;
        next();
        return true;
    }
    Error fail(const std::string &what) const {
        return Error::fail(what + " on line " + std::to_string(peek().line) + " of the effect, at \"" + peek().text +
                           "\"");
    }
    Error expect(const char *text) {
        if (take(text))
            return Error::success();
        return fail(std::string("expected \"") + text + "\"");
    }
    // Past the brackets that open here, `open` and `close` counted.
    Error skipBalanced(const char *open, const char *close) {
        int depth = 0;
        do {
            if (peek().kind == Token::kEnd)
                return fail(std::string("\"") + open + "\" isn't closed");
            if (is(open))
                ++depth;
            else if (is(close))
                --depth;
            next();
        } while (depth > 0);
        return Error::success();
    }
    // The text of the tokens up to the first of `stops` outside brackets.
    std::string until(std::initializer_list<const char *> stops) {
        const size_t from = peek().start;
        size_t to = from;
        int depth = 0;
        while (peek().kind != Token::kEnd) {
            if (depth == 0 && std::any_of(stops.begin(), stops.end(), [&](const char *s) { return is(s); }))
                break;
            if (is("(") || is("{") || is("["))
                ++depth;
            else if (is(")") || is("}") || is("]"))
                --depth;
            to = next().end;
        }
        return trim(std::string_view(_text).substr(from, to - from));
    }

    Error topLevel(Effect &out) {
        if (take(";"))
            return Error::success();
        if (is("technique") || is("technique10")) {
            next();
            Technique t;
            if (Error e = technique(t))
                return e;
            out.techniques.push_back(std::move(t));
            return Error::success();
        }
        if (is("struct") && peek(1).kind == Token::kName && is("{", 2))
            return structure();
        if (take("typedef")) {
            until({";"});
            return expect(";");
        }
        return declaration(out);
    }

    Error structure() {
        next();
        Variable s;
        s.typeName = next().text;
        s.cls = Class::kStruct;
        s.type = Type::kVoid;
        if (Error e = expect("{"))
            return e;
        while (!take("}")) {
            if (peek().kind == Token::kEnd)
                return fail("a struct isn't closed");
            std::vector<Variable> members;
            bool isStatic = false;
            if (Error e = variables(members, isStatic))
                return e;
            for (Variable &v : members)
                s.members.push_back(std::move(v));
        }
        _structs[s.typeName] = s;
        if (take(";"))
            return Error::success();
        // Variables declared with it.
        return fail("a struct's variables aren't read");
    }

    // A declaration: a function, or one or more variables.
    Error declaration(Effect &out) {
        const size_t start = _at;
        std::vector<Variable> found;
        bool isStatic = false;
        while (is("static") || is("uniform") || is("extern") || is("shared") || is("const") || is("volatile") ||
               is("inline") || is("row_major") || is("column_major") || is("precise"))
            isStatic = next().text == "static" || isStatic;
        if (peek().kind != Token::kName)
            return fail("expected a declaration");
        if (peek(1).kind == Token::kName && is("(", 2)) {
            next();
            next();
            if (Error e = skipBalanced("(", ")"))
                return e;
            until({"{", ";"});
            ++out.functions;
            if (take(";"))
                return Error::success();
            return skipBalanced("{", "}");
        }
        _at = start;
        if (Error e = variables(found, isStatic))
            return e;
        if (!isStatic)
            for (Variable &v : found)
                out.parameters.push_back(std::move(v));
        return Error::success();
    }

    // One declaration's variables, through its ";".
    Error variables(std::vector<Variable> &out, bool &isStatic) {
        bool rowMajor = false;
        bool constant = false;
        while (is("static") || is("uniform") || is("extern") || is("shared") || is("const") || is("volatile") ||
               is("inline") || is("row_major") || is("column_major") || is("precise") || is("nointerpolation")) {
            const std::string word = next().text;
            isStatic = isStatic || word == "static";
            rowMajor = rowMajor || word == "row_major";
            constant = constant || word == "const";
        }
        if (peek().kind != Token::kName)
            return fail("expected a type");
        const std::string typeName = next().text;
        // A template's arguments, as in vector<float, 3>, aren't read.
        if (is("<") && (lower(typeName) == "vector" || lower(typeName) == "matrix"))
            return fail("a templated type isn't read");
        Variable kind;
        kind.typeName = typeName;
        if (const auto it = _structs.find(typeName); it != _structs.end()) {
            kind = it->second;
        } else if (const std::optional<TypeOf> t = builtIn(typeName)) {
            kind.cls = t->cls == Class::kMatrixColumns && rowMajor ? Class::kMatrixRows : t->cls;
            kind.type = t->type;
            kind.rows = t->rows;
            kind.columns = t->columns;
        } else {
            return fail("\"" + typeName + "\" isn't a type");
        }
        for (;;) {
            if (peek().kind != Token::kName)
                return fail("expected a name");
            Variable v = kind;
            v.name = next().text;
            if (take("[")) {
                const std::string size = until({"]"});
                if (Error e = expect("]"))
                    return e;
                const auto known = _constants.find(size);
                char *end = nullptr;
                const long long n = known != _constants.end() ? known->second : std::strtoll(size.c_str(), &end, 0);
                if (n <= 0 || n > 65536 || (known == _constants.end() && (!end || *end)))
                    return fail("an array's size, " + size + ", isn't read");
                v.elements = uint32_t(n);
            }
            while (take(":")) {
                if (is("register") || is("packoffset")) {
                    next();
                    if (Error e = skipBalanced("(", ")"))
                        return e;
                } else if (peek().kind == Token::kName) {
                    v.semantic = next().text;
                } else {
                    return fail("expected a semantic");
                }
            }
            if (is("<"))
                if (Error e = annotations(v.annotations))
                    return e;
            v.value.assign(
                v.cls == Class::kObject ? std::max(v.elements, 1u) : v.components() * std::max(v.elements, 1u), 0);
            if (take("=")) {
                if (v.cls == Class::kObject && v.type >= Type::kSampler && v.type <= Type::kSamplerCube &&
                    take("sampler_state")) {
                    if (Error e = states(v.states))
                        return e;
                } else {
                    initial(v, until({",", ";"}));
                }
            }
            if (isStatic && constant && v.cls == Class::kScalar && v.type == Type::kInt && !v.value.empty())
                _constants[v.name] = int32_t(v.value[0]);
            out.push_back(std::move(v));
            if (take(","))
                continue;
            return expect(";");
        }
    }

    // `< type name = value; ... >`.
    Error annotations(std::vector<Variable> &out) {
        if (Error e = expect("<"))
            return e;
        while (!take(">")) {
            if (peek().kind == Token::kEnd)
                return fail("annotations aren't closed");
            bool isStatic = false;
            const size_t before = out.size();
            if (Error e = variables(out, isStatic))
                return e;
            if (out.size() == before)
                return fail("expected an annotation");
        }
        return Error::success();
    }

    // `{ Name[index] = value; ... }`, through its "}".
    Error states(std::vector<State> &out) {
        if (Error e = expect("{"))
            return e;
        while (!take("}")) {
            if (take(";"))
                continue;
            if (peek().kind != Token::kName)
                return fail("expected a state");
            State s;
            s.name = next().text;
            if (take("[")) {
                const std::string index = until({"]"});
                if (Error e = expect("]"))
                    return e;
                s.index = uint32_t(std::strtoul(index.c_str(), nullptr, 0));
            }
            if (Error e = expect("="))
                return e;
            s.value = until({";", "}"});
            take(";");
            out.push_back(std::move(s));
        }
        return Error::success();
    }

    Error technique(Technique &t) {
        if (peek().kind == Token::kName)
            t.name = next().text;
        if (is("<"))
            if (Error e = annotations(t.annotations))
                return e;
        if (Error e = expect("{"))
            return e;
        while (!take("}")) {
            if (!take("pass"))
                return fail("expected a pass");
            Pass p;
            if (peek().kind == Token::kName)
                p.name = next().text;
            if (is("<"))
                if (Error e = annotations(p.annotations))
                    return e;
            if (Error e = states(p.states))
                return e;
            for (const State &s : p.states) {
                const std::string name = lower(s.name);
                if ((name == "vertexshader" || name == "pixelshader") && s.value.compare(0, 8, "compile ") == 0) {
                    const std::string profile = trim(s.value.substr(8, s.value.find_first_of(" \t\n(", 8) - 8));
                    (name == "vertexshader" ? p.vertexProfile : p.pixelProfile) = profile;
                }
            }
            t.passes.push_back(std::move(p));
        }
        return Error::success();
    }

    // A starting value: numbers, true and false, in braces or a
    // constructor's brackets, taken in order; anything else, an
    // expression, leaves the rest 0.
    void initial(Variable &v, const std::string &text) {
        if (v.type == Type::kString) {
            const std::vector<Token> tokens = tokenize(text);
            if (tokens.size() == 2 && tokens[0].kind == Token::kString)
                v.text = unquote(tokens[0].text);
            else
                v.valueRead = false;
            return;
        }
        if (v.cls == Class::kObject || v.cls == Class::kStruct) {
            v.valueRead = false;
            return;
        }
        const std::vector<Token> tokens = tokenize(text);
        size_t filled = 0;
        bool negative = false;
        for (size_t i = 0; i + 1 < tokens.size(); ++i) {
            const Token &k = tokens[i];
            if (k.kind == Token::kPunct &&
                (k.text == "{" || k.text == "}" || k.text == "," || k.text == "(" || k.text == ")" || k.text == "+"))
                continue;
            if (k.kind == Token::kPunct && k.text == "-") {
                negative = !negative;
                continue;
            }
            // A constructor's type, before its "(".
            if (k.kind == Token::kName && builtIn(k.text) && tokens[i + 1].text == "(")
                continue;
            double number = 0;
            if (k.kind == Token::kNumber) {
                std::string digits = k.text;
                while (!digits.empty() &&
                       (digits.back() == 'f' || digits.back() == 'F' || digits.back() == 'h' || digits.back() == 'H' ||
                        digits.back() == 'u' || digits.back() == 'U' || digits.back() == 'l' || digits.back() == 'L'))
                    digits.pop_back();
                const bool hex = digits.size() > 1 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X');
                number = hex ? double(std::strtoll(digits.c_str(), nullptr, 16)) : std::strtod(digits.c_str(), nullptr);
            } else if (k.kind == Token::kName && (k.text == "true" || k.text == "false")) {
                number = k.text == "true" ? 1 : 0;
            } else {
                v.valueRead = false;
                return;
            }
            if (negative)
                number = -number;
            negative = false;
            if (filled < v.value.size()) {
                v.value[filled] = v.type == Type::kFloat  ? std::bit_cast<uint32_t>(float(number))
                                  : v.type == Type::kBool ? (number != 0 ? 1u : 0u)
                                                          : uint32_t(int32_t(number));
            }
            ++filled;
        }
    }
};

} // namespace

uint32_t Variable::components() const {
    if (cls == Class::kStruct) {
        uint32_t n = 0;
        for (const Variable &m : members)
            n += m.cls == Class::kObject ? std::max(m.elements, 1u) : m.components() * std::max(m.elements, 1u);
        return n;
    }
    return cls == Class::kObject ? 1 : rows * columns;
}

uint32_t Variable::bytes() const {
    return 4 * components() * std::max(elements, 1u);
}

Error preprocess(const std::string &text, const std::vector<Define> &defines, const Include &include,
                 std::string &out) {
    out.clear();
    Preprocessor p(defines, include);
    return p.run(text, 0, out);
}

Error parse(const std::string &text, Effect &out) {
    out = Effect{};
    Parser p(text);
    return p.run(out);
}

} // namespace reluva::x86::fx
