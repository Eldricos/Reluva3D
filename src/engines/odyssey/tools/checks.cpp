// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/tools/checks.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstdio>
#include <optional>
#include <system_error>

namespace reluva::odyssey::tools {

namespace stdfs = std::filesystem;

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

// The part of a file a byte is in, for where a written file first differs
// from the original: a header word names the section it gives.
const char *sectionAt(const std::vector<uint8_t> &file, size_t at) {
    static const char *const kNames[] = {"structs", "fields", "labels", "field data", "field indices", "list indices"};
    if (at < 8)
        return "header";
    if (at < kGFFHeaderSize)
        return kNames[(at - 8) / 8];
    const char *name = "header";
    for (size_t i = 0; i < 6; ++i)
        if (at >= readLE32(file.data() + 8 + 8 * i))
            name = kNames[i];
    return name;
}

} // namespace

std::vector<stdfs::path> filesIn(const stdfs::path &root, const char *folder, const char *extension) {
    std::vector<stdfs::path> files;
    const std::optional<stdfs::path> dir = fs::findDirectory(root, folder);
    std::error_code ec;
    if (dir)
        for (const auto &entry : stdfs::directory_iterator(*dir, ec))
            if (entry.is_regular_file() && fs::toLower(entry.path().extension().string()) == extension)
                files.push_back(entry.path());
    std::stable_sort(files.begin(), files.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    return files;
}

std::vector<InstallArchive> installArchives(const stdfs::path &root) {
    std::vector<InstallArchive> archives;
    if (std::optional<stdfs::path> key = fs::findFile(root, "chitin.key"))
        archives.push_back({InstallArchive::Kind::kKey, *key});
    for (const stdfs::path &p : filesIn(root, "TexturePacks", ".erf"))
        archives.push_back({InstallArchive::Kind::kERF, p});
    for (const stdfs::path &p : filesIn(root, "lips", ".mod"))
        archives.push_back({InstallArchive::Kind::kERF, p});
    for (const stdfs::path &p : filesIn(root, "modules", ".rim"))
        archives.push_back({InstallArchive::Kind::kRIM, p});
    for (const stdfs::path &p : filesIn(root, "rims", ".rim"))
        archives.push_back({InstallArchive::Kind::kRIM, p});
    return archives;
}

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

void GFFTotals::add(const GFFStruct &s, int depth) {
    ++structs;
    deepest = std::max(deepest, depth);
    for (const GFFField &field : s.fields()) {
        ++fields;
        ++byType[uint32_t(field.type())];
        if (const GFFStruct *child = field.toStruct())
            add(*child, depth + 1);
        if (const std::vector<GFFStruct> *list = field.toList()) {
            longestList = std::max(longestList, list->size());
            for (const GFFStruct &child : *list)
                add(child, depth + 1);
        }
    }
}

bool GFFCheck::check(const std::string &name, const std::vector<uint8_t> &data) {
    _tree = GFF();
    _differing = nullptr;
    if (Error e = _tree.read(data)) {
        _failures.push_back(name + ": " + e.message);
        _tree = GFF();
        return false;
    }
    Count &count = _byKind[_tree.kind()];
    ++count.files;
    const size_t structs = _totals.structs;
    const size_t fields = _totals.fields;
    _totals.add(_tree.root(), 0);
    count.structs += _totals.structs - structs;
    count.fields += _totals.fields - fields;
    std::vector<uint8_t> written;
    if (Error e = _tree.write(written)) {
        _failures.push_back(name + ": not written: " + e.message);
        return true;
    }
    GFF again;
    if (Error e = again.read(written)) {
        _failures.push_back(name + ": written, not read back: " + e.message);
        return true;
    }
    if (!(again == _tree)) {
        _failures.push_back(name + ": read back as another tree");
        return true;
    }
    if (written == data) {
        ++count.same;
        return true;
    }
    const auto mismatch = std::mismatch(data.begin(), data.end(), written.begin(), written.end()).first;
    _differing = sectionAt(data, size_t(mismatch - data.begin()));
    ++_differFirstIn[_differing];
    return true;
}

void TableCounts::add(const TwoDA &t, const std::string &name) {
    ++tables;
    names.insert(name);
    binary += t.binary();
    partedByNuls += t.partedByNuls();
    stringsMismatch += t.binary() && t.stringsField() != t.stringsBytes();
    rows += t.rows();
    columns += t.columns().size();
    bool numbered = true;
    for (size_t row = 0; row < t.rows(); ++row) {
        numbered = numbered && t.rowLabel(row) == std::to_string(row);
        for (size_t column = 0; column < t.columns().size(); ++column) {
            ++cells;
            emptyCells += t.cell(row, column).empty();
        }
    }
    numberedRows += numbered;
    if (numbered)
        numberedNames.insert(name);
    withDefault += !t.defaultValue().empty();
    if (t.rows() > mostRows) {
        mostRows = t.rows();
        mostRowsName = name;
    }
    if (t.columns().size() > mostColumns) {
        mostColumns = t.columns().size();
        mostColumnsName = name;
    }
    if (t.stringsBytes() > mostStrings) {
        mostStrings = t.stringsBytes();
        mostStringsName = name;
    }
}

void TableCounts::print() const {
    std::printf("tables: %d of %zu names (%d binary, %d text; %d parted by NULs); %d failed\n", tables, names.size(),
                binary, tables - binary, partedByNuls, failed);
    std::printf("  rows %llu, columns %llu, cells %llu, empty cells %llu\n", static_cast<unsigned long long>(rows),
                static_cast<unsigned long long>(columns), static_cast<unsigned long long>(cells),
                static_cast<unsigned long long>(emptyCells));
    std::printf("  rows labelled 0 to n-1: %d (%zu names); strings' size field not their bytes: %d; with a "
                "default: %d\n",
                numberedRows, numberedNames.size(), stringsMismatch, withDefault);
    std::printf("  most rows: %s %zu; most columns: %s %zu\n", mostRowsName.c_str(), mostRows, mostColumnsName.c_str(),
                mostColumns);
    if (binary)
        std::printf("  most strings' bytes: %s %zu\n", mostStringsName.c_str(), mostStrings);
}

TalkTableCounts::TalkTableCounts(const TalkTable &tlk) : strings(tlk.size()) {
    for (uint32_t i = 0; i < tlk.size(); ++i) {
        const TalkTable::Entry e = tlk.entry(i);
        Flags &f = byFlags[e.flags];
        ++f.strings;
        if (!e.text.empty()) {
            ++withText;
            ++f.withText;
        }
        if (!e.sound.empty()) {
            ++withSound;
            ++f.withSound;
            sounds.insert(text::toLower(e.sound));
        }
        soundLengths += e.soundLength != 0.0f;
        variances += e.volumeVariance != 0 || e.pitchVariance != 0;
        found += tlk.fetch(i).found;
        textBytes += e.text.size();
        for (char ch : e.text) {
            lineFeeds += ch == '\n';
            high += uint8_t(ch) > 0x7f;
        }
    }
}

void TalkTableCounts::print(const std::string &name, uint32_t language) const {
    std::printf("%s: language %u; strings %u, with text %d, with a sound %d (%zu names), found %d\n", name.c_str(),
                language, strings, withText, withSound, sounds.size(), found);
    std::printf("  text: %llu bytes, %llu line feeds, %llu above 0x7f; sound lengths not 0: %d; variances not 0: %d\n",
                static_cast<unsigned long long>(textBytes), static_cast<unsigned long long>(lineFeeds),
                static_cast<unsigned long long>(high), soundLengths, variances);
    for (const auto &[flags, f] : byFlags)
        std::printf("  flags 0x%x: %d strings, %d with text, %d with a sound\n", flags, f.strings, f.withText,
                    f.withSound);
}

} // namespace reluva::odyssey::tools
