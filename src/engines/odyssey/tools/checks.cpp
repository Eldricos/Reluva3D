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
