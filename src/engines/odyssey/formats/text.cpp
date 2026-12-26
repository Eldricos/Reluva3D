// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/text.h"

#include "common/md5.h"

#include <array>
#include <cinttypes>
#include <cstdio>

namespace reluva::odyssey {

namespace {

// Text in quotes, with what wouldn't print as itself escaped: CExoStrings
// hold line breaks, and a few bytes over 127.
std::string quoted(const std::string &text) {
    std::string out = "\"";
    for (const char c : text) {
        const uint8_t b = uint8_t(c);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\r') {
            out += "\\r";
        } else if (c == '\t') {
            out += "\\t";
        } else if (b < 0x20 || b >= 0x7f) {
            char hex[8];
            std::snprintf(hex, sizeof(hex), "\\x%02x", b);
            out += hex;
        } else {
            out += c;
        }
    }
    return out + "\"";
}

// printf's formatting, onto a string.
template<class... Args>
void append(std::string &out, const char *format, Args... args) {
    char buffer[256];
    const int n = std::snprintf(buffer, sizeof(buffer), format, args...);
    if (n < 0)
        return;
    if (size_t(n) < sizeof(buffer)) {
        out.append(buffer, size_t(n));
        return;
    }
    std::string big(size_t(n) + 1, '\0');
    std::snprintf(big.data(), big.size(), format, args...);
    out.append(big.data(), size_t(n));
}

// %.9g gives a float back exactly when it's read again.
std::string floats(const std::array<float, 4> &v, size_t count) {
    std::string out = "(";
    for (size_t i = 0; i < count; ++i)
        append(out, "%s%.9g", i ? ", " : "", double(v[i]));
    return out + ")";
}

void structText(std::string &out, const GFFStruct &s, int indent);

void fieldText(std::string &out, const GFFField &field, int indent) {
    append(out, "%*s%s %s", indent, "", field.label().c_str(), gffTypeName(field.type()));
    switch (field.type()) {
    case GFFType::kByte:
    case GFFType::kChar:
    case GFFType::kWord:
    case GFFType::kShort:
    case GFFType::kDword:
    case GFFType::kInt:
    case GFFType::kInt64:
        append(out, " %" PRId64 "\n", field.toInt());
        break;
    case GFFType::kDword64:
        append(out, " %" PRIu64 "\n", field.bits());
        break;
    case GFFType::kFloat:
        append(out, " %.9g\n", field.toDouble());
        break;
    case GFFType::kDouble:
        append(out, " %.17g\n", field.toDouble());
        break;
    case GFFType::kString:
    case GFFType::kResRef:
        out += " " + quoted(field.toString()) + "\n";
        break;
    case GFFType::kLocString: {
        const GFFLocString &text = field.toLocString();
        if (text.strRef == kGFFNoStrRef)
            out += " no strref";
        else
            append(out, " strref %u", text.strRef);
        append(out, ", %zu string%s\n", text.substrings.size(), text.substrings.size() == 1 ? "" : "s");
        for (const GFFLocString::Substring &s : text.substrings) {
            append(out, "%*sid %u (language %u%s) ", indent + 2, "", s.id, s.id / 2, s.id % 2 ? ", feminine" : "");
            out += quoted(s.text) + "\n";
        }
        break;
    }
    case GFFType::kVoid: {
        Md5 md5;
        md5.update(field.toData().data(), field.toData().size());
        append(out, " %zu bytes, MD5 %s\n", field.toData().size(), md5.hexDigest().c_str());
        break;
    }
    case GFFType::kStruct:
        out += ",";
        structText(out, *field.toStruct(), indent + 2);
        break;
    case GFFType::kList: {
        const std::vector<GFFStruct> &list = *field.toList();
        append(out, ", %zu struct%s\n", list.size(), list.size() == 1 ? "" : "s");
        for (size_t i = 0; i < list.size(); ++i) {
            append(out, "%*s[%zu]", indent + 2, "", i);
            structText(out, list[i], indent + 4);
        }
        break;
    }
    case GFFType::kFloat4:
        out += " " + floats(field.toFloats(), 4) + "\n";
        break;
    case GFFType::kFloat3:
        out += " " + floats(field.toFloats(), 3) + "\n";
        break;
    }
}

// The struct's type and field count end the line before it; its fields
// follow, indented.
void structText(std::string &out, const GFFStruct &s, int indent) {
    append(out, " type %u, %zu field%s\n", s.type(), s.fields().size(), s.fields().size() == 1 ? "" : "s");
    for (const GFFField &field : s.fields())
        fieldText(out, field, indent);
}

} // namespace

std::string escaped(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\\')
            out += "\\\\";
        else if (c == '\t')
            out += "\\t";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else
            out += c;
    }
    return out;
}

std::string gffText(const GFF &gff) {
    std::string out = quoted(gff.kind()) + " " + gff.version() + "\nroot";
    structText(out, gff.root(), 2);
    return out;
}

std::string twoDAText(const TwoDA &table) {
    std::string out;
    for (const std::string &column : table.columns())
        out += "\t" + escaped(column);
    out += "\n";
    for (size_t row = 0; row < table.rows(); ++row) {
        out += escaped(table.rowLabel(row));
        for (size_t column = 0; column < table.columns().size(); ++column)
            out += "\t" + escaped(table.cell(row, column));
        out += "\n";
    }
    return out;
}

std::string talkEntryText(const std::string &strref, const TalkTable::Entry &entry) {
    std::string out;
    append(out, "%s\t0x%x\t%s\t%g\t", strref.c_str(), entry.flags, entry.sound.c_str(), double(entry.soundLength));
    return out + escaped(entry.text) + "\n";
}

} // namespace reluva::odyssey
