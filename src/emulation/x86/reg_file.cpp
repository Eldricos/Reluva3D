// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/reg_file.h"

#include "common/text.h"

#include <cstdio>
#include <string_view>

namespace reluva::x86 {

namespace {

constexpr std::string_view kRegedit4 = "REGEDIT4";
constexpr std::string_view kVersion5 = "Windows Registry Editor Version 5.00";
// Registry Editor's hex lists stop short of 80 columns, going on after a
// backslash on lines indented by two spaces (reg-file.md).
constexpr size_t kLineWidth = 76;

bool isText(uint32_t type) {
    return type == kRegSz || type == kRegExpandSz || type == kRegMultiSz;
}

bool isSpace(char c) {
    return c == ' ' || c == '\t';
}

std::string_view trimmed(std::string_view s) {
    while (!s.empty() && isSpace(s.front()))
        s.remove_prefix(1);
    while (!s.empty() && (isSpace(s.back()) || s.back() == '\r'))
        s.remove_suffix(1);
    return s;
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

// A number in hex, all of `s`, of up to `digits` digits.
bool parseHex(std::string_view s, size_t digits, uint32_t &out) {
    if (s.empty() || s.size() > digits)
        return false;
    out = 0;
    for (const char c : s) {
        const int d = hexDigit(c);
        if (d < 0)
            return false;
        out = out << 4 | uint32_t(d);
    }
    return true;
}

// A quoted string from `at` (its opening quote), with \\ and \" for a
// backslash and a quote; `at` ends after the closing quote.
bool parseQuoted(std::string_view line, size_t &at, std::string &out) {
    if (at >= line.size() || line[at] != '"')
        return false;
    out.clear();
    for (++at; at < line.size(); ++at) {
        const char c = line[at];
        if (c == '"') {
            ++at;
            return true;
        }
        if (c == '\\' && at + 1 < line.size() && (line[at + 1] == '\\' || line[at + 1] == '"'))
            ++at;
        out += line[at];
    }
    return false;
}

// The file as text in Windows-1252, the UTF-16 form's narrowed.
std::string decode(std::span<const uint8_t> bytes, RegFile::Form &form) {
    std::string text;
    if (bytes.size() >= 2 && bytes[0] == 0xff && bytes[1] == 0xfe) {
        form = RegFile::Form::kVersion5;
        for (size_t i = 2; i + 1 < bytes.size(); i += 2)
            text += char(text::toWindows1252(uint32_t(bytes[i]) | uint32_t(bytes[i + 1]) << 8));
        return text;
    }
    form = RegFile::Form::kRegedit4;
    return std::string(bytes.begin(), bytes.end());
}

// The file's logical lines: a line ending in a backslash goes on in the
// next, whose leading spaces are dropped.
std::vector<std::string> logicalLines(const std::string &text) {
    std::vector<std::string> lines;
    std::string current;
    bool continuing = false;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos)
            end = text.size();
        std::string_view line = std::string_view(text).substr(start, end - start);
        start = end + 1;
        if (continuing) {
            while (!line.empty() && isSpace(line.front()))
                line.remove_prefix(1);
        } else {
            current.clear();
        }
        const std::string_view body = trimmed(line);
        continuing = !body.empty() && body.back() == '\\';
        current += continuing ? body.substr(0, body.size() - 1) : std::string_view(line);
        if (!continuing)
            lines.push_back(current);
        if (end == text.size())
            break;
    }
    if (continuing)
        lines.push_back(current);
    return lines;
}

// A list of bytes in hex, "4a,00,ff": empty is no bytes.
bool parseBytes(std::string_view s, std::vector<uint8_t> &out) {
    out.clear();
    s = trimmed(s);
    if (s.empty())
        return true;
    size_t at = 0;
    while (true) {
        const size_t comma = s.find(',', at);
        const std::string_view item = trimmed(s.substr(at, comma == std::string_view::npos ? s.npos : comma - at));
        uint32_t byte = 0;
        if (!parseHex(item, 2, byte))
            return false;
        out.push_back(uint8_t(byte));
        if (comma == std::string_view::npos)
            return true;
        at = comma + 1;
    }
}

// The data after a value's `=`.
bool parseData(std::string_view s, RegFile::Form form, RegFileValue &value) {
    s = trimmed(s);
    if (s == "-") {
        value.remove = true;
        return true;
    }
    if (!s.empty() && s.front() == '"') {
        size_t at = 0;
        std::string text;
        if (!parseQuoted(s, at, text) || !trimmed(s.substr(at)).empty())
            return false;
        value.type = kRegSz;
        value.data.assign(text.begin(), text.end());
        value.data.push_back(0);
        return true;
    }
    const size_t colon = s.find(':');
    if (colon == std::string_view::npos)
        return false;
    const std::string_view kind = s.substr(0, colon);
    const std::string_view rest = s.substr(colon + 1);
    if (text::equalsIgnoreCase(kind, "dword")) {
        uint32_t number = 0;
        if (!parseHex(trimmed(rest), 8, number))
            return false;
        value.type = kRegDword;
        value.data = {uint8_t(number), uint8_t(number >> 8), uint8_t(number >> 16), uint8_t(number >> 24)};
        return true;
    }
    if (text::equalsIgnoreCase(kind, "hex")) {
        value.type = kRegBinary;
    } else if (kind.size() > 5 && text::equalsIgnoreCase(kind.substr(0, 4), "hex(") && kind.back() == ')') {
        if (!parseHex(kind.substr(4, kind.size() - 5), 8, value.type))
            return false;
    } else {
        return false;
    }
    if (!parseBytes(rest, value.data))
        return false;
    // Version 5 gives text's bytes in UTF-16, kept here in Windows-1252.
    if (form == RegFile::Form::kVersion5 && isText(value.type)) {
        if (value.data.size() % 2)
            return false;
        std::vector<uint8_t> narrow;
        for (size_t i = 0; i < value.data.size(); i += 2)
            narrow.push_back(text::toWindows1252(uint32_t(value.data[i]) | uint32_t(value.data[i + 1]) << 8));
        value.data = std::move(narrow);
    }
    return true;
}

std::string quoted(const std::string &s) {
    std::string out = "\"";
    for (const char c : s) {
        if (c == '\\' || c == '"')
            out += '\\';
        out += c;
    }
    return out + '"';
}

// A string Registry Editor can write between quotes: one NUL, at its end.
bool plainString(const RegFileValue &value) {
    if (value.type != kRegSz || value.data.empty() || value.data.back() != 0)
        return false;
    for (size_t i = 0; i + 1 < value.data.size(); ++i)
        if (value.data[i] == 0 || value.data[i] == '\r' || value.data[i] == '\n')
            return false;
    return true;
}

void appendValue(std::string &out, const RegFileValue &value, RegFile::Form form) {
    std::string line = value.name.empty() ? std::string("@") : quoted(value.name);
    line += '=';
    if (value.remove) {
        out += line + "-\r\n";
        return;
    }
    if (plainString(value)) {
        out += line + quoted(std::string(value.data.begin(), value.data.end() - 1)) + "\r\n";
        return;
    }
    if (value.type == kRegDword && value.data.size() == 4) {
        char number[16];
        std::snprintf(
            number, sizeof number, "dword:%08x",
            unsigned(value.data[0] | value.data[1] << 8 | value.data[2] << 16 | uint32_t(value.data[3]) << 24));
        out += line + number + "\r\n";
        return;
    }
    char kind[16];
    if (value.type == kRegBinary)
        std::snprintf(kind, sizeof kind, "hex:");
    else
        std::snprintf(kind, sizeof kind, "hex(%x):", unsigned(value.type));
    line += kind;
    std::vector<uint8_t> bytes = value.data;
    if (form == RegFile::Form::kVersion5 && isText(value.type)) {
        bytes.clear();
        for (const uint8_t byte : value.data) {
            const uint16_t unit = text::fromWindows1252(byte);
            bytes.push_back(uint8_t(unit));
            bytes.push_back(uint8_t(unit >> 8));
        }
    }
    for (size_t i = 0; i < bytes.size(); ++i) {
        char byte[4];
        std::snprintf(byte, sizeof byte, "%02x", unsigned(bytes[i]));
        line += byte;
        if (i + 1 == bytes.size())
            break;
        line += ',';
        if (line.size() >= kLineWidth) {
            out += line + "\\\r\n";
            line = "  ";
        }
    }
    out += line + "\r\n";
}

} // namespace

Error RegFile::read(std::span<const uint8_t> bytes, RegFile &out) {
    out = RegFile();
    const std::vector<std::string> lines = logicalLines(decode(bytes, out.form));
    size_t first = 0;
    while (first < lines.size() && trimmed(lines[first]).empty())
        ++first;
    const std::string_view header = first < lines.size() ? trimmed(lines[first]) : std::string_view();
    if (header != (out.form == Form::kVersion5 ? kVersion5 : kRegedit4))
        return Error::fail("not a registration entries file: its first line is \"" + std::string(header) + "\"");
    for (size_t i = first + 1; i < lines.size(); ++i) {
        const std::string_view line = trimmed(lines[i]);
        if (line.empty() || line.front() == ';')
            continue;
        const std::string where = "line " + std::to_string(i + 1) + ": ";
        if (line.front() == '[') {
            if (line.back() != ']')
                return Error::fail(where + "a key without its ]");
            RegFileKey key;
            std::string_view path = line.substr(1, line.size() - 2);
            if (!path.empty() && path.front() == '-') {
                key.remove = true;
                path.remove_prefix(1);
            }
            while (!path.empty() && path.back() == '\\')
                path.remove_suffix(1);
            if (path.empty())
                return Error::fail(where + "a key without a name");
            key.path = std::string(path);
            out.keys.push_back(std::move(key));
            continue;
        }
        if (out.keys.empty() || out.keys.back().remove)
            return Error::fail(where + "a value outside a key");
        RegFileValue value;
        size_t at = 0;
        if (line.front() == '@') {
            at = 1;
        } else if (!parseQuoted(line, at, value.name)) {
            return Error::fail(where + "a value without a name");
        }
        while (at < line.size() && isSpace(line[at]))
            ++at;
        if (at >= line.size() || line[at] != '=')
            return Error::fail(where + "a value without its =");
        if (!parseData(line.substr(at + 1), out.form, value))
            return Error::fail(where + "data that doesn't read: " + std::string(line.substr(at + 1)));
        out.keys.back().values.push_back(std::move(value));
    }
    return Error::success();
}

std::vector<uint8_t> RegFile::write() const {
    std::string text(form == Form::kVersion5 ? kVersion5 : kRegedit4);
    text += "\r\n\r\n";
    for (const RegFileKey &key : keys) {
        text += (key.remove ? "[-" : "[") + key.path + "]\r\n";
        if (!key.remove)
            for (const RegFileValue &value : key.values)
                appendValue(text, value, form);
        text += "\r\n";
    }
    if (form == Form::kRegedit4)
        return std::vector<uint8_t>(text.begin(), text.end());
    std::vector<uint8_t> bytes = {0xff, 0xfe};
    for (const char c : text) {
        const uint16_t unit = text::fromWindows1252(uint8_t(c));
        bytes.push_back(uint8_t(unit));
        bytes.push_back(uint8_t(unit >> 8));
    }
    return bytes;
}

} // namespace reluva::x86
