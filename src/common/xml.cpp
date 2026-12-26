// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/xml.h"

#include "common/text.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace reluva::xml {

namespace {

bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

// Any byte of a UTF-8 sequence may be in a name: the Recommendation's
// ranges of letters beyond ASCII aren't checked.
bool isNameStart(char c) {
    const auto u = static_cast<unsigned char>(c);
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '_' || u == ':' || u >= 0x80;
}

bool isNameChar(char c) {
    return isNameStart(c) || (c >= '0' && c <= '9') || c == '-' || c == '.';
}

// The Char production of the Recommendation: what a character reference may name.
bool isXmlChar(uint32_t cp) {
    return cp == 0x9 || cp == 0xa || cp == 0xd || (cp >= 0x20 && cp <= 0xd7ff) || (cp >= 0xe000 && cp <= 0xfffd) ||
           (cp >= 0x10000 && cp <= 0x10ffff);
}

void appendUtf8(std::string &out, uint32_t cp) {
    if (cp < 0x80) {
        out += char(cp);
    } else if (cp < 0x800) {
        out += char(0xc0 | (cp >> 6));
        out += char(0x80 | (cp & 0x3f));
    } else if (cp < 0x10000) {
        out += char(0xe0 | (cp >> 12));
        out += char(0x80 | ((cp >> 6) & 0x3f));
        out += char(0x80 | (cp & 0x3f));
    } else {
        out += char(0xf0 | (cp >> 18));
        out += char(0x80 | ((cp >> 12) & 0x3f));
        out += char(0x80 | ((cp >> 6) & 0x3f));
        out += char(0x80 | (cp & 0x3f));
    }
}

// Whether `s` is well-formed UTF-8, overlong forms and surrogates refused;
// `bad` is the offset of the first byte that isn't.
bool validUtf8(std::string_view s, size_t &bad) {
    for (size_t i = 0; i < s.size();) {
        const auto b = static_cast<unsigned char>(s[i]);
        size_t n = 0;
        uint32_t cp = 0;
        uint32_t least = 0;
        if (b < 0x80) {
            ++i;
            continue;
        }
        if ((b & 0xe0) == 0xc0) {
            n = 1;
            cp = b & 0x1f;
            least = 0x80;
        } else if ((b & 0xf0) == 0xe0) {
            n = 2;
            cp = b & 0x0f;
            least = 0x800;
        } else if ((b & 0xf8) == 0xf0) {
            n = 3;
            cp = b & 0x07;
            least = 0x10000;
        } else {
            bad = i;
            return false;
        }
        for (size_t k = 1; k <= n; ++k) {
            if (i + k >= s.size() || (static_cast<unsigned char>(s[i + k]) & 0xc0) != 0x80) {
                bad = i;
                return false;
            }
            cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3f);
        }
        if (cp < least || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) {
            bad = i;
            return false;
        }
        i += n + 1;
    }
    return true;
}

// The document's bytes after its declaration as UTF-8, by the encoding named.
Error toUtf8(std::string_view in, const std::string &encoding, std::string &out) {
    if (encoding == "utf-8") {
        size_t bad = 0;
        if (!validUtf8(in, bad))
            return Error::fail("not UTF-8 at byte " + std::to_string(bad) + " of the text after the declaration");
        out.assign(in);
    } else if (encoding == "us-ascii") {
        for (size_t i = 0; i < in.size(); ++i)
            if (static_cast<unsigned char>(in[i]) >= 0x80)
                return Error::fail("a byte that isn't ASCII, at " + std::to_string(i) + " after the declaration");
        out.assign(in);
    } else if (encoding == "iso-8859-1") {
        out.clear();
        for (const char c : in)
            appendUtf8(out, static_cast<unsigned char>(c));
    } else {
        out = text::windows1252ToUtf8(in);
    }
    return Error::success();
}

// An encoding's name as toUtf8 knows it; empty when it isn't supported.
std::string canonicalEncoding(std::string_view name) {
    const std::string lower = text::toLower(name);
    if (lower == "utf-8" || lower == "utf8")
        return "utf-8";
    if (lower == "us-ascii" || lower == "ascii")
        return "us-ascii";
    if (lower == "iso-8859-1" || lower == "latin1" || lower == "iso_8859-1")
        return "iso-8859-1";
    if (lower == "windows-1252" || lower == "cp1252")
        return "windows-1252";
    return {};
}

// CR LF and a lone CR made LF, as the Recommendation has a reader do
// before anything else.
std::string normalizeLineEnds(std::string_view in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '\r') {
            out += '\n';
            if (i + 1 < in.size() && in[i + 1] == '\n')
                ++i;
        } else {
            out += in[i];
        }
    }
    return out;
}

class Parser {
public:
    Parser(std::string_view text, int maxDepth) : _s(text), _maxDepth(maxDepth) {}

    Error document(Element &root);

private:
    Error fail(const std::string &what) const {
        return Error::fail("line " + std::to_string(lineAt(_pos)) + ": " + what);
    }
    int lineAt(size_t pos) const;
    bool startsWith(std::string_view prefix) const { return _s.substr(_pos, prefix.size()) == prefix; }
    void skipSpace() {
        while (_pos < _s.size() && isSpace(_s[_pos]))
            ++_pos;
    }
    Error name(std::string &out);
    Error reference(std::string &out);
    Error comment();
    Error instruction();
    Error doctype();
    Error misc(bool beforeRoot, bool &sawDoctype);
    Error element(Element &out, int depth);
    Error attributes(Element &out);
    Error content(Element &out, int depth);

    std::string_view _s;
    size_t _pos = 0;
    int _maxDepth = 0;
    mutable size_t _linePos = 0; // lineAt's last answer, as counting is from the start otherwise
    mutable int _line = 1;
};

int Parser::lineAt(size_t pos) const {
    if (pos < _linePos) {
        _linePos = 0;
        _line = 1;
    }
    for (; _linePos < pos && _linePos < _s.size(); ++_linePos)
        if (_s[_linePos] == '\n')
            ++_line;
    return _line;
}

Error Parser::name(std::string &out) {
    if (_pos >= _s.size() || !isNameStart(_s[_pos]))
        return fail("a name was expected");
    const size_t start = _pos;
    while (_pos < _s.size() && isNameChar(_s[_pos]))
        ++_pos;
    out.assign(_s.substr(start, _pos - start));
    return Error::success();
}

// At '&': the reference's text appended to `out`.
Error Parser::reference(std::string &out) {
    const size_t semicolon = _s.find(';', _pos);
    if (semicolon == std::string_view::npos || semicolon - _pos > 32)
        return fail("an '&' that doesn't start a reference");
    const std::string_view ref = _s.substr(_pos + 1, semicolon - _pos - 1);
    if (!ref.empty() && ref[0] == '#') {
        const bool hex = ref.size() > 1 && ref[1] == 'x';
        const std::string_view digits = ref.substr(hex ? 2 : 1);
        uint32_t cp = 0;
        for (const char c : digits) {
            uint32_t d = 0;
            if (c >= '0' && c <= '9')
                d = uint32_t(c - '0');
            else if (hex && c >= 'a' && c <= 'f')
                d = uint32_t(c - 'a' + 10);
            else if (hex && c >= 'A' && c <= 'F')
                d = uint32_t(c - 'A' + 10);
            else
                return fail("a character reference with a digit that isn't one");
            cp = cp * (hex ? 16 : 10) + d;
            if (cp > 0x10ffff)
                return fail("a character reference past U+10FFFF");
        }
        if (digits.empty() || !isXmlChar(cp))
            return fail("a character reference to no character XML allows");
        appendUtf8(out, cp);
    } else if (ref == "lt") {
        out += '<';
    } else if (ref == "gt") {
        out += '>';
    } else if (ref == "amp") {
        out += '&';
    } else if (ref == "quot") {
        out += '"';
    } else if (ref == "apos") {
        out += '\'';
    } else {
        return fail("the entity '" + std::string(ref) + "', which isn't one of XML's own");
    }
    _pos = semicolon + 1;
    return Error::success();
}

// The Recommendation forbids "--" in a comment; files written by hand have
// them, and nothing is lost by taking them.
Error Parser::comment() {
    const size_t end = _s.find("-->", _pos + 4);
    if (end == std::string_view::npos)
        return fail("a comment that doesn't end");
    _pos = end + 3;
    return Error::success();
}

Error Parser::instruction() {
    const size_t end = _s.find("?>", _pos + 2);
    if (end == std::string_view::npos)
        return fail("a processing instruction that doesn't end");
    _pos += 2;
    std::string target;
    if (Error err = name(target))
        return err;
    if (text::equalsIgnoreCase(target, "xml"))
        return fail("an XML declaration that isn't at the start");
    _pos = end + 2;
    return Error::success();
}

// Passed over whole: its internal subset's brackets, quoted literals and
// comments are followed only to find its end.
Error Parser::doctype() {
    _pos += 9;
    int brackets = 0;
    while (_pos < _s.size()) {
        const char c = _s[_pos];
        if (c == '"' || c == '\'') {
            const size_t close = _s.find(c, _pos + 1);
            if (close == std::string_view::npos)
                break;
            _pos = close + 1;
        } else if (startsWith("<!--")) {
            if (Error err = comment())
                return err;
        } else if (c == '[') {
            ++brackets;
            ++_pos;
        } else if (c == ']') {
            --brackets;
            ++_pos;
        } else if (c == '>' && brackets <= 0) {
            ++_pos;
            return Error::success();
        } else {
            ++_pos;
        }
    }
    return fail("a document type declaration that doesn't end");
}

// White space, comments and processing instructions around the root; a
// document type declaration before it, once.
Error Parser::misc(bool beforeRoot, bool &sawDoctype) {
    for (;;) {
        skipSpace();
        if (startsWith("<!--")) {
            if (Error err = comment())
                return err;
        } else if (startsWith("<?")) {
            if (Error err = instruction())
                return err;
        } else if (beforeRoot && !sawDoctype && startsWith("<!DOCTYPE")) {
            if (Error err = doctype())
                return err;
            sawDoctype = true;
        } else {
            return Error::success();
        }
    }
}

Error Parser::document(Element &root) {
    bool sawDoctype = false;
    if (Error err = misc(true, sawDoctype))
        return err;
    if (_pos >= _s.size() || _s[_pos] != '<')
        return fail(_pos >= _s.size() ? "no root element" : "text before the root element");
    if (Error err = element(root, 1))
        return err;
    if (Error err = misc(false, sawDoctype))
        return err;
    if (_pos < _s.size())
        return fail("more than white space, comments and instructions after the root element");
    return Error::success();
}

Error Parser::attributes(Element &out) {
    for (;;) {
        const size_t before = _pos;
        skipSpace();
        if (_pos >= _s.size())
            return fail("a start tag that doesn't end");
        if (_s[_pos] == '>' || _s[_pos] == '/')
            return Error::success();
        if (_pos == before)
            return fail("no space before an attribute");
        Attribute attr;
        if (Error err = name(attr.name))
            return err;
        skipSpace();
        if (_pos >= _s.size() || _s[_pos] != '=')
            return fail("the attribute '" + attr.name + "' has no value");
        ++_pos;
        skipSpace();
        if (_pos >= _s.size() || (_s[_pos] != '"' && _s[_pos] != '\''))
            return fail("the attribute '" + attr.name + "' has a value without quotes");
        const char quote = _s[_pos++];
        for (;;) {
            if (_pos >= _s.size())
                return fail("the attribute '" + attr.name + "' has a value that doesn't end");
            const char c = _s[_pos];
            if (c == quote) {
                ++_pos;
                break;
            }
            if (c == '<')
                return fail("a '<' in the value of '" + attr.name + "'");
            if (c == '&') {
                if (Error err = reference(attr.value))
                    return err;
                continue;
            }
            attr.value += isSpace(c) ? ' ' : c;
            ++_pos;
        }
        for (const Attribute &other : out.attributes)
            if (other.name == attr.name)
                return fail("the attribute '" + attr.name + "' given twice");
        out.attributes.push_back(std::move(attr));
    }
}

Error Parser::element(Element &out, int depth) {
    if (depth > _maxDepth)
        return fail("elements nested more than " + std::to_string(_maxDepth) + " deep");
    out.line = lineAt(_pos);
    ++_pos;
    if (Error err = name(out.name))
        return err;
    if (Error err = attributes(out))
        return err;
    if (_s[_pos] == '/') {
        if (_pos + 1 >= _s.size() || _s[_pos + 1] != '>')
            return fail("a '/' in a start tag that isn't its end");
        _pos += 2;
        return Error::success();
    }
    ++_pos;
    return content(out, depth);
}

Error Parser::content(Element &out, int depth) {
    for (;;) {
        if (_pos >= _s.size())
            return fail("the element '" + out.name + "' doesn't end");
        const char c = _s[_pos];
        if (c == '&') {
            if (Error err = reference(out.text))
                return err;
        } else if (c != '<') {
            if (startsWith("]]>"))
                return fail("']]>' in text");
            out.text += c;
            ++_pos;
        } else if (startsWith("<!--")) {
            if (Error err = comment())
                return err;
        } else if (startsWith("<![CDATA[")) {
            const size_t end = _s.find("]]>", _pos + 9);
            if (end == std::string_view::npos)
                return fail("a CDATA section that doesn't end");
            out.text.append(_s.substr(_pos + 9, end - _pos - 9));
            _pos = end + 3;
        } else if (startsWith("<?")) {
            if (Error err = instruction())
                return err;
        } else if (startsWith("</")) {
            _pos += 2;
            std::string endName;
            if (Error err = name(endName))
                return err;
            skipSpace();
            if (_pos >= _s.size() || _s[_pos] != '>')
                return fail("an end tag that doesn't end");
            if (endName != out.name)
                return fail("the end tag '" + endName + "' closes '" + out.name + "'");
            ++_pos;
            return Error::success();
        } else {
            Element child;
            if (Error err = element(child, depth + 1))
                return err;
            out.children.push_back(std::move(child));
        }
    }
}

// The declaration's pseudo-attributes, from just after "<?xml".
Error declaration(std::string_view s, size_t &pos, Document &doc) {
    const size_t end = s.find("?>", pos);
    if (end == std::string_view::npos)
        return Error::fail("line 1: an XML declaration that doesn't end");
    std::string_view body = s.substr(pos, end - pos);
    pos = end + 2;
    while (!body.empty()) {
        size_t i = 0;
        while (i < body.size() && isSpace(body[i]))
            ++i;
        body.remove_prefix(i);
        if (body.empty())
            break;
        const size_t eq = body.find('=');
        if (eq == std::string_view::npos)
            return Error::fail("line 1: a declaration's item without a value");
        std::string key(body.substr(0, eq));
        while (!key.empty() && isSpace(key.back()))
            key.pop_back();
        size_t q = eq + 1;
        while (q < body.size() && isSpace(body[q]))
            ++q;
        if (q >= body.size() || (body[q] != '"' && body[q] != '\''))
            return Error::fail("line 1: a declaration's value without quotes");
        const size_t close = body.find(body[q], q + 1);
        if (close == std::string_view::npos)
            return Error::fail("line 1: a declaration's value that doesn't end");
        const std::string value(body.substr(q + 1, close - q - 1));
        if (key == "version")
            doc.version = value;
        else if (key == "encoding")
            doc.encoding = value;
        else if (key != "standalone")
            return Error::fail("line 1: the declaration's '" + key + "', which XML doesn't have");
        body.remove_prefix(close + 1);
    }
    return Error::success();
}

} // namespace

const std::string *Element::attribute(std::string_view attributeName) const {
    for (const Attribute &attr : attributes)
        if (attr.name == attributeName)
            return &attr.value;
    return nullptr;
}

const std::string *Element::attributeIgnoreCase(std::string_view attributeName) const {
    for (const Attribute &attr : attributes)
        if (text::equalsIgnoreCase(attr.name, attributeName))
            return &attr.value;
    return nullptr;
}

const Element *Element::child(std::string_view childName) const {
    for (const Element &c : children)
        if (c.name == childName)
            return &c;
    return nullptr;
}

bool isSupportedEncoding(std::string_view name) {
    return !canonicalEncoding(name).empty();
}

Error read(std::string_view data, Document &out, const ReadOptions &options) {
    out = Document();
    if (data.size() >= 2 && ((data[0] == '\xff' && data[1] == '\xfe') || (data[0] == '\xfe' && data[1] == '\xff') ||
                             (data[0] == '<' && data[1] == '\0') || (data[0] == '\0' && data[1] == '<')))
        return Error::fail("UTF-16, which isn't supported");
    bool bom = false;
    if (data.substr(0, 3) == "\xef\xbb\xbf") {
        data.remove_prefix(3);
        bom = true;
    }
    size_t pos = 0;
    if (data.substr(0, 5) == "<?xml" && data.size() > 5 && isSpace(data[5])) {
        pos = 5;
        if (Error err = declaration(data, pos, out))
            return err;
    }
    std::string encoding = canonicalEncoding(out.encoding.empty() ? options.defaultEncoding : out.encoding);
    if (bom)
        encoding = "utf-8";
    if (encoding.empty())
        return Error::fail("the encoding '" +
                           (out.encoding.empty() ? std::string(options.defaultEncoding) : out.encoding) +
                           "', which isn't supported");
    std::string text;
    if (Error err = toUtf8(data.substr(pos), encoding, text))
        return err;
    const std::string normalized = normalizeLineEnds(text);
    Parser parser(normalized, options.maxDepth);
    return parser.document(out.root);
}

} // namespace reluva::xml
