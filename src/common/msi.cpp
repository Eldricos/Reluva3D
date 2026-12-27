// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The tables' meaning is from Microsoft's Windows Installer documentation;
// how they are stored was worked out from the files: see docs/common/msi.md.

#include "common/msi.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <utility>

namespace reluva {

namespace {

// The 64 characters a packed name holds, by their 6-bit codes.
constexpr std::string_view kPackedChars = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._";
constexpr char16_t kPackedPairs = 0x3800; // two characters, the first in the low 6 bits
constexpr char16_t kPackedOne = 0x4800;   // one, the name's last
constexpr char16_t kTableMark = 0x4840;   // before a table's name

int packedCode(char c) {
    const size_t at = kPackedChars.find(c);
    return at == std::string_view::npos ? -1 : int(at);
}

// The column a name is in, or a failure naming it.
Error need(const MsiTable &table, std::string_view name, int &at) {
    at = table.column(name);
    return at < 0 ? Error::fail("The installer's " + table.name + " table has no " + std::string(name))
                  : Error::success();
}

const std::string &textOf(const std::vector<MsiValue> &row, int column) {
    return row[size_t(column)].text;
}

// The long name of a `short|long` pair, or the name alone.
std::string longName(std::string_view names) {
    const size_t bar = names.find('|');
    return std::string(bar == std::string_view::npos ? names : names.substr(bar + 1));
}

// A name that stays inside the folder it's in.
bool plainName(std::string_view name) {
    return !name.empty() && name != "." && name != ".." && name.find_first_of("/\\:") == std::string_view::npos;
}

} // namespace

int MsiTable::column(std::string_view name) const {
    for (size_t i = 0; i < columns.size(); ++i)
        if (columns[i].name == name)
            return int(i);
    return -1;
}

std::u16string msiPackedName(std::string_view name, bool table) {
    std::u16string out;
    if (table)
        out.push_back(kTableMark);
    for (size_t i = 0; i < name.size(); ++i) {
        const int first = packedCode(name[i]);
        const int second = i + 1 < name.size() ? packedCode(name[i + 1]) : -1;
        if (first >= 0 && second >= 0) {
            out.push_back(char16_t(kPackedPairs + first + (second << 6)));
            ++i;
        } else if (first >= 0 && i + 1 == name.size()) {
            out.push_back(char16_t(kPackedOne + first));
        } else {
            out.push_back(char16_t(uint8_t(name[i])));
        }
    }
    return out;
}

std::string msiUnpackedName(std::u16string_view packed) {
    std::string out;
    for (const char16_t unit : packed) {
        if (unit >= kPackedPairs && unit < kPackedOne) {
            out.push_back(kPackedChars[(unit - kPackedPairs) & 63]);
            out.push_back(kPackedChars[((unit - kPackedPairs) >> 6) & 63]);
        } else if (unit >= kPackedOne && unit < kTableMark) {
            out.push_back(kPackedChars[unit - kPackedOne]);
        } else if (unit == kTableMark) {
            out.push_back('!');
        } else {
            const uint16_t u = unit;
            out += text::utf16leToUtf8(&u, 1);
        }
    }
    return out;
}

Error MsiDatabase::open(std::vector<uint8_t> file) {
    _strings.clear();
    _tables.clear();
    _columns.clear();
    if (Error e = _file.open(std::move(file)))
        return e;
    std::vector<uint8_t> pool;
    std::vector<uint8_t> data;
    if (stream("!_StringPool", pool) || stream("!_StringData", data) || pool.size() < 4 || pool.size() % 4)
        return Error::fail("Not a Windows Installer database: no string pool");
    const uint16_t codePage = readLE16(pool.data());
    _stringWidth = readLE16(pool.data() + 2) & 0x8000 ? 3 : 2;
    _strings.emplace_back();
    size_t at = 0;
    for (size_t i = 4; i < pool.size(); i += 4) {
        const uint16_t length = readLE16(pool.data() + i);
        const uint16_t uses = readLE16(pool.data() + i + 2);
        // A string of 64 KiB or more is stored another way, not seen yet.
        if (length == 0 && uses != 0)
            return Error::fail("The installer's string pool has a string longer than Reluva reads");
        if (length > data.size() - at)
            return Error::fail("The installer's string pool is damaged");
        const std::string_view bytes(reinterpret_cast<const char *>(data.data()) + at, length);
        at += length;
        if (codePage == 0 || codePage == 1252) {
            _strings.push_back(text::windows1252ToUtf8(bytes));
        } else if (std::all_of(bytes.begin(), bytes.end(), [](char c) { return uint8_t(c) < 0x80; })) {
            _strings.emplace_back(bytes);
        } else {
            return Error::fail("The installer's text is in code page " + std::to_string(codePage) +
                               ", which Reluva doesn't read");
        }
    }

    std::vector<uint8_t> tables;
    if (stream("!_Tables", tables))
        return Error::fail("Not a Windows Installer database: no _Tables");
    const uint16_t kKeyString = 0x2d00; // a key, text: _Tables's and _Columns' own, as Windows Installer fixes them
    const uint16_t kKeyShort = 0x2502;
    const uint16_t kShort = 0x0502;
    std::vector<std::vector<MsiValue>> rows;
    if (Error e = readRows(tables, {{"Name", kKeyString}}, rows))
        return e;
    for (const auto &row : rows)
        _tables.push_back(row[0].text);
    std::vector<uint8_t> columns;
    if (stream("!_Columns", columns))
        return Error::fail("Not a Windows Installer database: no _Columns");
    if (Error e = readRows(
            columns, {{"Table", kKeyString}, {"Number", kKeyShort}, {"Name", kKeyString}, {"Type", kShort}}, rows))
        return e;
    std::map<std::string, std::vector<std::pair<int32_t, MsiColumn>>, std::less<>> numbered;
    for (const auto &row : rows) {
        if (row[1].null || row[3].null)
            return Error::fail("The installer's _Columns table is damaged");
        numbered[row[0].text].emplace_back(row[1].number, MsiColumn{row[2].text, uint16_t(row[3].number)});
    }
    for (auto &[name, list] : numbered) {
        std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        std::vector<MsiColumn> &out = _columns[name];
        for (size_t i = 0; i < list.size(); ++i) {
            if (list[i].first != int32_t(i + 1))
                return Error::fail("The installer's columns of " + name + " are damaged");
            out.push_back(list[i].second);
        }
    }
    return Error::success();
}

Error MsiDatabase::stream(std::string_view name, std::vector<uint8_t> &out) const {
    const bool table = name.starts_with('!');
    const int at = _file.find(msiPackedName(table ? name.substr(1) : name, table));
    if (at < 0)
        return Error::fail("The installer has no " + std::string(name));
    return _file.read(_file.entries()[size_t(at)], out);
}

Error MsiDatabase::columnsOf(std::string_view table, std::vector<MsiColumn> &out) const {
    const auto found = _columns.find(table);
    if (std::find(_tables.begin(), _tables.end(), table) == _tables.end() || found == _columns.end())
        return Error::fail("The installer has no " + std::string(table) + " table");
    out = found->second;
    return Error::success();
}

Error MsiDatabase::readRows(const std::vector<uint8_t> &stream, const std::vector<MsiColumn> &columns,
                            std::vector<std::vector<MsiValue>> &out) const {
    out.clear();
    std::vector<size_t> widths;
    size_t rowBytes = 0;
    for (const MsiColumn &c : columns) {
        const size_t width = c.isString() ? size_t(_stringWidth) : c.isStream() ? 2 : size_t(c.type & 0xff);
        if (!c.isString() && width != 2 && width != 4)
            return Error::fail("The installer's column " + c.name + " is of a type Reluva doesn't read");
        widths.push_back(width);
        rowBytes += width;
    }
    if (rowBytes == 0 || stream.size() % rowBytes)
        return Error::fail("The installer's table isn't a whole number of rows");
    const size_t count = stream.size() / rowBytes;
    out.assign(count, std::vector<MsiValue>(columns.size()));
    // Stored a column at a time: each column's cells for every row, then the next column's.
    size_t at = 0;
    for (size_t c = 0; c < columns.size(); ++c) {
        for (size_t r = 0; r < count; ++r, at += widths[c]) {
            const uint8_t *p = stream.data() + at;
            const uint32_t raw = widths[c] == 2   ? readLE16(p)
                                 : widths[c] == 3 ? readLE16(p) | uint32_t(p[2]) << 16
                                                  : readLE32(p);
            MsiValue &v = out[r][c];
            if (raw == 0)
                continue;
            v.null = false;
            if (columns[c].isString()) {
                if (raw >= _strings.size())
                    return Error::fail("The installer's table names a string it hasn't");
                v.text = _strings[raw];
            } else if (columns[c].isStream()) {
                v.number = int32_t(raw);
            } else {
                // Stored with the top bit flipped, so that 0 is left for null.
                v.number = widths[c] == 2 ? int32_t(raw) - 0x8000 : int32_t(raw ^ 0x80000000u);
            }
        }
    }
    return Error::success();
}

Error MsiDatabase::table(std::string_view name, MsiTable &out) const {
    out = MsiTable{std::string(name), {}, {}};
    if (Error e = columnsOf(name, out.columns))
        return e;
    std::vector<uint8_t> bytes;
    if (_file.find(msiPackedName(name, true)) < 0)
        return Error::success();
    if (Error e = stream("!" + std::string(name), bytes))
        return e;
    if (Error e = readRows(bytes, out.columns, out.rows))
        return Error::fail(e.message + " (" + std::string(name) + ")");
    return Error::success();
}

std::optional<std::string> MsiDatabase::property(std::string_view name) const {
    MsiTable t;
    if (table("Property", t) || t.columns.size() < 2)
        return std::nullopt;
    for (const auto &row : t.rows)
        if (row[0].text == name)
            return row[1].text;
    return std::nullopt;
}

Error msiInstalledFiles(const MsiDatabase &db, std::string_view root, std::vector<MsiFile> &out, size_t *elsewhere) {
    out.clear();
    if (elsewhere)
        *elsewhere = 0;
    MsiTable dirs;
    MsiTable components;
    MsiTable files;
    if (Error e = db.table("Directory", dirs))
        return e;
    if (Error e = db.table("Component", components))
        return e;
    if (Error e = db.table("File", files))
        return e;
    int dirKey = 0;
    int dirParent = 0;
    int dirName = 0;
    int compKey = 0;
    int compDir = 0;
    int fileKey = 0;
    int fileComp = 0;
    int fileName = 0;
    int fileSize = 0;
    int fileVersion = 0;
    int fileAttributes = 0;
    int fileSequence = 0;
    for (const Error &e :
         {need(dirs, "Directory", dirKey), need(dirs, "Directory_Parent", dirParent), need(dirs, "DefaultDir", dirName),
          need(components, "Component", compKey), need(components, "Directory_", compDir), need(files, "File", fileKey),
          need(files, "Component_", fileComp), need(files, "FileName", fileName), need(files, "FileSize", fileSize),
          need(files, "Version", fileVersion), need(files, "Attributes", fileAttributes),
          need(files, "Sequence", fileSequence)})
        if (e)
            return e;

    // Each folder's parent and its name where installed: DefaultDir's
    // target, before a ':', its long name; "." is the parent itself.
    std::map<std::string, std::pair<std::string, std::string>, std::less<>> parentAndName;
    for (const auto &row : dirs.rows) {
        const std::string &dir = textOf(row, dirKey);
        std::string target = textOf(row, dirName).substr(0, textOf(row, dirName).find(':'));
        target = target == "." ? "" : longName(target);
        if (!target.empty() && !plainName(target))
            return Error::fail("The installer names a folder outside its own: " + target);
        // A folder its own parent is a root (TARGETDIR's is null instead).
        const std::string &parent = textOf(row, dirParent);
        parentAndName[dir] = {parent == dir ? std::string() : parent, target};
    }
    // Each folder's path under `root`; none when it isn't below it.
    std::map<std::string, std::optional<std::string>, std::less<>> paths;
    for (const auto &entry : parentAndName) {
        std::vector<std::string> parts;
        std::string at = entry.first;
        bool below = true;
        for (size_t steps = 0; at != root; ++steps) {
            const auto found = parentAndName.find(at);
            if (found == parentAndName.end()) {
                below = false;
                break;
            }
            if (steps == parentAndName.size())
                return Error::fail("The installer's folder " + entry.first + " is inside itself");
            if (!found->second.second.empty())
                parts.push_back(found->second.second);
            at = found->second.first;
        }
        std::string path;
        for (auto it = parts.rbegin(); it != parts.rend(); ++it)
            path += *it + "/";
        paths[entry.first] = below ? std::optional<std::string>(path) : std::nullopt;
    }
    std::map<std::string, std::string, std::less<>> componentDir;
    for (const auto &row : components.rows)
        componentDir[textOf(row, compKey)] = textOf(row, compDir);

    for (const auto &row : files.rows) {
        MsiFile f;
        f.key = textOf(row, fileKey);
        f.component = textOf(row, fileComp);
        const auto comp = componentDir.find(f.component);
        if (comp == componentDir.end())
            return Error::fail("The installer's file " + f.key + " has no component");
        const auto dir = paths.find(comp->second);
        if (dir == paths.end())
            return Error::fail("The installer's file " + f.key + " has no folder");
        if (!dir->second) {
            if (elsewhere)
                ++*elsewhere;
            continue;
        }
        const std::string name = longName(textOf(row, fileName));
        if (!plainName(name))
            return Error::fail("The installer names a file outside its folder: " + name);
        f.path = *dir->second + name;
        f.size = uint32_t(row[size_t(fileSize)].number);
        f.sequence = row[size_t(fileSequence)].number;
        f.attributes = row[size_t(fileAttributes)].number;
        f.version = textOf(row, fileVersion);
        out.push_back(std::move(f));
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const MsiFile &a, const MsiFile &b) { return a.sequence < b.sequence; });
    return Error::success();
}

Error msiMedia(const MsiDatabase &db, std::vector<MsiMedia> &out) {
    out.clear();
    MsiTable media;
    if (Error e = db.table("Media", media))
        return e;
    int disk = 0;
    int last = 0;
    int cabinet = 0;
    int label = 0;
    for (const Error &e : {need(media, "DiskId", disk), need(media, "LastSequence", last),
                           need(media, "Cabinet", cabinet), need(media, "VolumeLabel", label)})
        if (e)
            return e;
    for (const auto &row : media.rows)
        out.push_back({row[size_t(disk)].number, row[size_t(last)].number, textOf(row, cabinet), textOf(row, label)});
    std::stable_sort(out.begin(), out.end(), [](const MsiMedia &a, const MsiMedia &b) { return a.diskId < b.diskId; });
    return Error::success();
}

Error msiFileHashes(const MsiDatabase &db, std::map<std::string, std::array<uint8_t, 16>> &out) {
    out.clear();
    if (std::find(db.tables().begin(), db.tables().end(), "MsiFileHash") == db.tables().end())
        return Error::success();
    MsiTable hashes;
    if (Error e = db.table("MsiFileHash", hashes))
        return e;
    int file = 0;
    int parts[4] = {};
    for (const Error &e :
         {need(hashes, "File_", file), need(hashes, "HashPart1", parts[0]), need(hashes, "HashPart2", parts[1]),
          need(hashes, "HashPart3", parts[2]), need(hashes, "HashPart4", parts[3])})
        if (e)
            return e;
    for (const auto &row : hashes.rows) {
        std::array<uint8_t, 16> md5{};
        // Each part is four bytes of the MD5, the first lowest.
        for (size_t i = 0; i < 4; ++i)
            writeLE32(md5.data() + i * 4, uint32_t(row[size_t(parts[i])].number));
        out[textOf(row, file)] = md5;
    }
    return Error::success();
}

} // namespace reluva
