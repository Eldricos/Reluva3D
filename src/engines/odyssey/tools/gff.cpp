// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey commands for GFF files: one dumped as text, and
// every one in some folders read and written back.

#include "common/bytes.h"
#include "common/md5.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/gff.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::odyssey::GFF;
using reluva::odyssey::GFFField;
using reluva::odyssey::GFFLocString;
using reluva::odyssey::GFFStruct;
using reluva::odyssey::GFFType;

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

// %.9g gives a float back exactly when it's read again.
std::string floats(const std::array<float, 4> &v, size_t count) {
    std::string out = "(";
    for (size_t i = 0; i < count; ++i) {
        char number[32];
        std::snprintf(number, sizeof(number), "%s%.9g", i ? ", " : "", double(v[i]));
        out += number;
    }
    return out + ")";
}

void printStruct(const GFFStruct &s, int indent);

void printField(const GFFField &field, int indent) {
    std::printf("%*s%s %s", indent, "", field.label().c_str(), reluva::odyssey::gffTypeName(field.type()));
    switch (field.type()) {
    case GFFType::kByte:
    case GFFType::kChar:
    case GFFType::kWord:
    case GFFType::kShort:
    case GFFType::kDword:
    case GFFType::kInt:
    case GFFType::kInt64:
        std::printf(" %" PRId64 "\n", field.toInt());
        break;
    case GFFType::kDword64:
        std::printf(" %" PRIu64 "\n", field.bits());
        break;
    case GFFType::kFloat:
        std::printf(" %.9g\n", field.toDouble());
        break;
    case GFFType::kDouble:
        std::printf(" %.17g\n", field.toDouble());
        break;
    case GFFType::kString:
    case GFFType::kResRef:
        std::printf(" %s\n", quoted(field.toString()).c_str());
        break;
    case GFFType::kLocString: {
        const GFFLocString &text = field.toLocString();
        if (text.strRef == reluva::odyssey::kGFFNoStrRef)
            std::printf(" no strref");
        else
            std::printf(" strref %u", text.strRef);
        std::printf(", %zu string%s\n", text.substrings.size(), text.substrings.size() == 1 ? "" : "s");
        for (const GFFLocString::Substring &s : text.substrings)
            std::printf("%*sid %u (language %u%s) %s\n", indent + 2, "", s.id, s.id / 2, s.id % 2 ? ", feminine" : "",
                        quoted(s.text).c_str());
        break;
    }
    case GFFType::kVoid: {
        reluva::Md5 md5;
        md5.update(field.toData().data(), field.toData().size());
        std::printf(" %zu bytes, MD5 %s\n", field.toData().size(), md5.hexDigest().c_str());
        break;
    }
    case GFFType::kStruct:
        std::printf(",");
        printStruct(*field.toStruct(), indent + 2);
        break;
    case GFFType::kList: {
        const std::vector<GFFStruct> &list = *field.toList();
        std::printf(", %zu struct%s\n", list.size(), list.size() == 1 ? "" : "s");
        for (size_t i = 0; i < list.size(); ++i) {
            std::printf("%*s[%zu]", indent + 2, "", i);
            printStruct(list[i], indent + 4);
        }
        break;
    }
    case GFFType::kFloat4:
        std::printf(" %s\n", floats(field.toFloats(), 4).c_str());
        break;
    case GFFType::kFloat3:
        std::printf(" %s\n", floats(field.toFloats(), 3).c_str());
        break;
    }
}

// The struct's type and field count end the line before it; its fields
// follow, indented.
void printStruct(const GFFStruct &s, int indent) {
    std::printf(" type %u, %zu field%s\n", s.type(), s.fields().size(), s.fields().size() == 1 ? "" : "s");
    for (const GFFField &field : s.fields())
        printField(field, indent);
}

// A GFF file's tree, as text.
int cmdGFF(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey gff <file>\n");
        return 2;
    }
    Bytes data;
    if (!readFile(argv[2], data))
        return 1;
    GFF gff;
    if (Error e = gff.read(data)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    std::printf("%s %s\nroot", quoted(gff.kind()).c_str(), gff.version().c_str());
    printStruct(gff.root(), 2);
    return 0;
}

// What a tree holds, summed over the files checked, to compare with gff.md.
struct Totals {
    size_t structs = 0;
    size_t fields = 0;
    size_t byType[reluva::odyssey::kGFFLastType + 1] = {};
    int deepest = 0; // below the root
    size_t longestList = 0;

    void add(const GFFStruct &s, int depth) {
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
};

// The part of a file a byte is in, for where a written file first differs
// from the original: a header word names the section it gives.
const char *sectionAt(const Bytes &file, size_t at) {
    static const char *const kNames[] = {"structs", "fields", "labels", "field data", "field indices", "list indices"};
    if (at < 8)
        return "header";
    if (at < reluva::odyssey::kGFFHeaderSize)
        return kNames[(at - 8) / 8];
    const char *name = "header";
    for (size_t i = 0; i < 6; ++i)
        if (at >= reluva::readLE32(file.data() + 8 + 8 * i))
            name = kNames[i];
    return name;
}

// Every GFF file under some folders, found by its signature: read, written,
// read again and compared.
int cmdGFFCheck(int argc, char **argv) {
    bool listDiffering = false;
    std::vector<std::filesystem::path> folders;
    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "--differing") == 0)
            listDiffering = true;
        else
            folders.emplace_back(argv[i]);
    }
    if (folders.empty()) {
        std::fprintf(stderr, "usage: reluva-tool odyssey gff-check [--differing] <folder>...\n");
        return 2;
    }

    std::vector<std::filesystem::path> files;
    for (const std::filesystem::path &folder : folders) {
        std::error_code ec;
        for (const auto &entry : std::filesystem::recursive_directory_iterator(folder, ec))
            if (entry.is_regular_file())
                files.push_back(entry.path());
        if (ec) {
            std::fprintf(stderr, "%s: %s\n", folder.string().c_str(), ec.message().c_str());
            return 1;
        }
    }
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) { return a < b; });

    struct Count {
        size_t files = 0;
        size_t same = 0;
    };
    std::map<std::string, Count> byKind;
    std::map<std::string, size_t> differFirstIn;
    Totals totals;
    std::vector<std::string> failures;
    size_t others = 0;
    for (const std::filesystem::path &path : files) {
        uint8_t signature[8];
        {
            std::ifstream in(path, std::ios::binary);
            if (!in.read(reinterpret_cast<char *>(signature), sizeof(signature)) ||
                !reluva::odyssey::isGFF(signature, sizeof(signature))) {
                ++others;
                continue;
            }
        }
        const std::string name = path.generic_string();
        Bytes original;
        if (!readFile(name.c_str(), original)) {
            failures.push_back(name + ": can't be read");
            continue;
        }
        GFF gff;
        if (Error e = gff.read(original)) {
            failures.push_back(name + ": " + e.message);
            continue;
        }
        Count &count = byKind[gff.kind()];
        ++count.files;
        totals.add(gff.root(), 0);
        Bytes written;
        if (Error e = gff.write(written)) {
            failures.push_back(name + ": not written: " + e.message);
            continue;
        }
        GFF again;
        if (Error e = again.read(written)) {
            failures.push_back(name + ": written, not read back: " + e.message);
            continue;
        }
        if (!(again == gff)) {
            failures.push_back(name + ": read back as another tree");
            continue;
        }
        if (written == original) {
            ++count.same;
            continue;
        }
        const auto mismatch = std::mismatch(original.begin(), original.end(), written.begin(), written.end()).first;
        const char *section = sectionAt(original, size_t(mismatch - original.begin()));
        ++differFirstIn[section];
        if (listDiffering)
            std::printf("differs in %s: %s\n", section, name.c_str());
    }

    Count all;
    std::printf("kind  files  written the same\n");
    for (const auto &[kind, count] : byKind) {
        std::printf("%s %6zu %6zu\n", kind.c_str(), count.files, count.same);
        all.files += count.files;
        all.same += count.same;
    }
    std::printf("all  %6zu %6zu\n", all.files, all.same);
    std::printf("%zu structs, %zu fields; structs nest %d below the root, lists hold up to %zu\n", totals.structs,
                totals.fields, totals.deepest, totals.longestList);
    std::printf("fields by type:");
    for (uint32_t type = 0; type <= reluva::odyssey::kGFFLastType; ++type)
        std::printf("%s %s %zu", type ? "," : "", reluva::odyssey::gffTypeName(GFFType(type)), totals.byType[type]);
    std::printf("\n");
    for (const auto &[section, count] : differFirstIn)
        std::printf("differing first in the %s: %zu\n", section.c_str(), count);
    std::printf("%zu other files passed over, %zu failures\n", others, failures.size());
    for (const std::string &failure : failures)
        std::printf("  %s\n", failure.c_str());
    return failures.empty() ? 0 : 1;
}

const Commands kCommands("odyssey",
                         {
                             {"gff", "<file>",
                              "dump a GFF file's tree: each field's label, type and value, a localised string's "
                              "strings with their language ids, void data as its size and MD5",
                              cmdGFF},
                             {"gff-check", "[--differing] <folder>...",
                              "read every GFF file in the folders, by its signature, write each back and read it "
                              "again; count them by kind and those written byte for byte as they were, list every "
                              "failure (--differing: and each file written otherwise)",
                              cmdGFFCheck},
                         });

} // namespace
