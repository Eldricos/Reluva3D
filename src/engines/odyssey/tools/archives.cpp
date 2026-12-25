// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey commands for the archives: the key and its BIFs,
// ERF and RIM.

#include "common/fs.h"
#include "common/md5.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/erf_archive.h"
#include "engines/odyssey/formats/key.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/rim_archive.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::Md5;
namespace odyssey = reluva::odyssey;
namespace stdfs = std::filesystem;

// The kinds of archive, by their first four bytes.
enum class Kind { kUnknown, kKey, kBIF, kERF, kRIM };

Kind kindOf(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    char tag[4] = {};
    if (!in.read(tag, 4))
        return Kind::kUnknown;
    if (std::memcmp(tag, "KEY ", 4) == 0)
        return Kind::kKey;
    if (std::memcmp(tag, "BIFF", 4) == 0)
        return Kind::kBIF;
    if (std::memcmp(tag, "ERF ", 4) == 0 || std::memcmp(tag, "MOD ", 4) == 0 || std::memcmp(tag, "HAK ", 4) == 0)
        return Kind::kERF;
    if (std::memcmp(tag, "RIM ", 4) == 0)
        return Kind::kRIM;
    return Kind::kUnknown;
}

std::string relativeName(const stdfs::path &path, const stdfs::path &root) {
    return path.lexically_relative(root).generic_string();
}

// A type as the archives' names give it: its extension, or its number.
std::string typeName(uint16_t type) {
    const std::string name = odyssey::resourceName("", type);
    return name.substr(1);
}

// What the archives command counts: for an archive, and for a type.
struct Tally {
    uint64_t resources = 0;
    uint64_t bytes = 0;
};

// One archive's line, read resource by resource.
struct ArchiveLine {
    std::string path;
    int depth = 0; // a BIF is listed under its key
    Tally tally;
    uint64_t fileBytes = 0;
    std::optional<Md5> md5;
};

class ArchivesCheck {
public:
    ArchivesCheck(const stdfs::path &root, bool hash) : _root(root), _hash(hash) {}

    void key(const stdfs::path &path) {
        odyssey::KeyArchive key;
        const size_t keyLine = addLine(path, 0);
        if (Error err = key.open(path)) {
            problem(err.message);
            return;
        }
        ++_keys;
        const odyssey::KeyFile &file = key.key();
        // Each BIF's line, and how many of the key's resources name each of
        // its entries: one each.
        const size_t firstBIF = _lines.size();
        std::vector<std::vector<int>> named(file.bifs().size());
        std::vector<bool> opened(file.bifs().size());
        for (size_t i = 0; i < file.bifs().size(); ++i) {
            const size_t line = addLine(key.bifPath(i), 1);
            Error err;
            if (const odyssey::BIFFile *bif = key.bifFile(i, err)) {
                opened[i] = true;
                named[i].resize(bif->resources().size());
                ++_bifs;
            } else {
                problem(err.message);
            }
            if (opened[i] && _lines[line].fileBytes != file.bifs()[i].size)
                problem(file.bifs()[i].name + " is " + std::to_string(_lines[line].fileBytes) +
                        " bytes, the key says " + std::to_string(file.bifs()[i].size));
        }
        std::vector<uint8_t> data;
        for (const odyssey::KeyFile::Resource &r : file.resources()) {
            if (!opened[r.bif()])
                continue;
            odyssey::BIFFile::Resource entry;
            if (Error err = key.locate(r, entry)) {
                problem(err.message);
                continue;
            }
            const std::string name = odyssey::resourceName(r.resref, r.type);
            if (entry.id != r.id || entry.type != r.type)
                problem(file.bifs()[r.bif()].name + ": " + name + " is entry " + std::to_string(r.index()) +
                        ", whose id is " + std::to_string(entry.id) + " and type " + std::to_string(entry.type));
            ++named[r.bif()][r.index()];
            readOne(name, key.read(r, data), entry.size, data, {keyLine, firstBIF + r.bif()}, r.type);
        }
        for (size_t i = 0; i < named.size(); ++i)
            for (size_t j = 0; j < named[i].size(); ++j)
                if (named[i][j] != 1)
                    problem(file.bifs()[i].name + ": entry " + std::to_string(j) + " is named by " +
                            std::to_string(named[i][j]) + " of the key's resources");
    }

    template<class A>
    void archive(const stdfs::path &path) {
        A archive;
        const size_t line = addLine(path, 0);
        if (Error err = archive.open(path)) {
            problem(err.message);
            return;
        }
        if constexpr (std::is_same_v<A, odyssey::ERFArchive>)
            ++_erfs[archive.signature()];
        else
            ++_rims;
        std::vector<uint8_t> data;
        for (const typename A::Entry &e : archive.entries())
            readOne(odyssey::resourceName(e.resref, e.type), archive.read(e, data), e.size, data, {line}, e.type);
    }

    // Tells a problem, and counts it.
    void problem(const std::string &message) {
        std::fprintf(stderr, "%s\n", message.c_str());
        ++_problems;
    }

    // Prints the lines, the types and the totals; false if anything failed.
    bool report() {
        std::printf("%-40s %9s %12s %12s%s\n", "archive", "resources", "bytes", "file bytes", _hash ? "  md5" : "");
        Tally total;
        for (ArchiveLine &l : _lines) {
            const std::string md5 = l.md5 ? "  " + l.md5->hexDigest() : "";
            std::printf("%*s%-*s %9llu %12llu %12llu%s\n", l.depth * 2, "", 40 - l.depth * 2, l.path.c_str(),
                        static_cast<unsigned long long>(l.tally.resources),
                        static_cast<unsigned long long>(l.tally.bytes), static_cast<unsigned long long>(l.fileBytes),
                        md5.c_str());
            if (l.depth == 0) {
                total.resources += l.tally.resources;
                total.bytes += l.tally.bytes;
            }
        }
        std::printf("\n%-6s %6s %9s %12s\n", "type", "number", "resources", "bytes");
        for (const auto &[type, t] : _types)
            std::printf("%-6s %6u %9llu %12llu\n", typeName(type).c_str(), type,
                        static_cast<unsigned long long>(t.resources), static_cast<unsigned long long>(t.bytes));
        std::string erfs;
        for (const auto &[signature, n] : _erfs)
            erfs += ", " + std::to_string(n) + " " + signature.substr(0, signature.find(' '));
        std::printf("\n%u %s with %u BIFs%s, %u RIM: %llu resources of %zu types, %llu bytes; %u problems\n", _keys,
                    _keys == 1 ? "key" : "keys", _bifs, erfs.c_str(), _rims,
                    static_cast<unsigned long long>(total.resources), _types.size(),
                    static_cast<unsigned long long>(total.bytes), _problems);
        return _problems == 0;
    }

private:
    // A line for an archive, its file's size filled in; its index.
    size_t addLine(const stdfs::path &path, int depth) {
        ArchiveLine line;
        line.path = relativeName(path, _root);
        line.depth = depth;
        std::error_code ec;
        line.fileBytes = stdfs::file_size(path, ec);
        if (ec)
            line.fileBytes = 0;
        if (_hash)
            line.md5.emplace();
        _lines.push_back(std::move(line));
        return _lines.size() - 1;
    }

    // Counts a resource just read into its lines and its type, if it read
    // with its size; else tells the problem.
    void readOne(const std::string &name, const Error &err, uint32_t size, const std::vector<uint8_t> &data,
                 std::initializer_list<size_t> lines, uint16_t type) {
        if (err || data.size() != size) {
            problem(err ? err.message
                        : name + " read as " + std::to_string(data.size()) + " bytes, not " + std::to_string(size));
            return;
        }
        for (size_t l : lines) {
            ++_lines[l].tally.resources;
            _lines[l].tally.bytes += size;
            if (_lines[l].md5)
                _lines[l].md5->update(data.data(), data.size());
        }
        Tally &t = _types[type];
        ++t.resources;
        t.bytes += size;
    }

    stdfs::path _root;
    bool _hash = false;
    std::vector<ArchiveLine> _lines;
    std::map<uint16_t, Tally> _types;
    std::map<std::string, unsigned> _erfs; // by signature
    unsigned _keys = 0;
    unsigned _bifs = 0;
    unsigned _rims = 0;
    unsigned _problems = 0;
};

// The files of a folder of the install with an extension, in the order
// Windows lists them.
std::vector<stdfs::path> filesIn(const stdfs::path &root, const char *folder, const char *extension) {
    std::vector<stdfs::path> files;
    const std::optional<stdfs::path> dir = reluva::fs::findDirectory(root, folder);
    std::error_code ec;
    if (dir)
        for (const auto &entry : stdfs::directory_iterator(*dir, ec))
            if (entry.is_regular_file() && reluva::fs::toLower(entry.path().extension().string()) == extension)
                files.push_back(entry.path());
    std::stable_sort(files.begin(), files.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return reluva::fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    return files;
}

int cmdArchives(int argc, char **argv) {
    const bool hash = argc == 4 && std::strcmp(argv[3], "-hash") == 0;
    if (argc < 3 || argc > 4 || (argc == 4 && !hash)) {
        std::fprintf(stderr, "usage: reluva-tool odyssey archives <game folder> [-hash]\n");
        return 2;
    }
    const stdfs::path root = argv[2];
    ArchivesCheck check(root, hash);
    if (std::optional<stdfs::path> key = reluva::fs::findFile(root, "chitin.key"))
        check.key(*key);
    else
        check.problem(std::string(argv[2]) + " has no chitin.key");
    for (const stdfs::path &p : filesIn(root, "TexturePacks", ".erf"))
        check.archive<odyssey::ERFArchive>(p);
    for (const stdfs::path &p : filesIn(root, "lips", ".mod"))
        check.archive<odyssey::ERFArchive>(p);
    for (const stdfs::path &p : filesIn(root, "modules", ".rim"))
        check.archive<odyssey::RIMArchive>(p);
    for (const stdfs::path &p : filesIn(root, "rims", ".rim"))
        check.archive<odyssey::RIMArchive>(p);
    return check.report() ? 0 : 1;
}

int fail(const Error &err) {
    std::fprintf(stderr, "%s\n", err.message.c_str());
    return 1;
}

int listKey(const stdfs::path &path) {
    odyssey::KeyArchive key;
    if (Error err = key.open(path))
        return fail(err);
    const odyssey::KeyFile &file = key.key();
    std::printf("key: %zu BIFs, %zu resources, built in year %u, day %u\n", file.bifs().size(), file.resources().size(),
                file.buildYear(), file.buildDay());
    for (size_t i = 0; i < file.bifs().size(); ++i)
        std::printf("bif %2zu  %10u  drives %u  %s\n", i, file.bifs()[i].size, file.bifs()[i].drives,
                    file.bifs()[i].name.c_str());
    std::printf("%-20s %6s %10s %10s %5s  %s\n", "bif", "index", "offset", "size", "type", "name");
    int status = 0;
    for (const odyssey::KeyFile::Resource &r : file.resources()) {
        odyssey::BIFFile::Resource entry;
        if (Error err = key.locate(r, entry)) {
            status = fail(err);
            continue;
        }
        std::printf("%-20s %6u %10u %10u %5u  %s\n", file.bifs()[r.bif()].name.c_str(), r.index(), entry.offset,
                    entry.size, r.type, odyssey::resourceName(r.resref, r.type).c_str());
    }
    return status;
}

int listBIF(const stdfs::path &path) {
    odyssey::BIFFile bif;
    if (Error err = bif.open(path))
        return fail(err);
    std::printf("BIF: %zu resources, %u fixed\n", bif.resources().size(), bif.fixedResources());
    std::printf("%6s %10s %10s %10s %5s\n", "index", "id", "offset", "size", "type");
    for (size_t i = 0; i < bif.resources().size(); ++i) {
        const odyssey::BIFFile::Resource &r = bif.resources()[i];
        std::printf("%6zu %10u %10u %10u %5u\n", i, r.id, r.offset, r.size, r.type);
    }
    return 0;
}

void listEntries(const odyssey::ResourceArchive &archive) {
    std::printf("%6s %10s %10s %5s  %s\n", "id", "offset", "size", "type", "name");
    for (const odyssey::ResourceArchive::Entry &e : archive.entries())
        std::printf("%6u %10u %10u %5u  %s\n", e.id, e.offset, e.size, e.type,
                    odyssey::resourceName(e.resref, e.type).c_str());
}

int listERF(const stdfs::path &path) {
    odyssey::ERFArchive erf;
    if (Error err = erf.open(path))
        return fail(err);
    std::printf("%s: %zu resources, built in year %u, day %u, description %u (0x%08x), %zu descriptions\n",
                erf.signature().c_str(), erf.entries().size(), erf.buildYear(), erf.buildDay(), erf.descriptionStrRef(),
                erf.descriptionStrRef(), erf.strings().size());
    for (const odyssey::ERFArchive::LocalizedString &s : erf.strings())
        std::printf("language %u: %s\n", s.language, s.text.c_str());
    listEntries(erf);
    return 0;
}

int listRIM(const stdfs::path &path) {
    odyssey::RIMArchive rim;
    if (Error err = rim.open(path))
        return fail(err);
    std::printf("RIM: %zu resources, word at 20: %u\n", rim.entries().size(), rim.word20());
    listEntries(rim);
    return 0;
}

int cmdList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey list <archive file>\n");
        return 2;
    }
    const stdfs::path path = argv[2];
    switch (kindOf(path)) {
    case Kind::kKey:
        return listKey(path);
    case Kind::kBIF:
        return listBIF(path);
    case Kind::kERF:
        return listERF(path);
    case Kind::kRIM:
        return listRIM(path);
    case Kind::kUnknown:
        break;
    }
    std::fprintf(stderr, "%s isn't a key, BIF, ERF or RIM\n", argv[2]);
    return 1;
}

int cmdExtract(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool odyssey extract <archive file> <resref.ext> <out file>\n");
        return 2;
    }
    const stdfs::path path = argv[2];
    std::unique_ptr<reluva::Archive> archive;
    Error err;
    switch (kindOf(path)) {
    case Kind::kKey: {
        auto key = std::make_unique<odyssey::KeyArchive>();
        err = key->open(path);
        archive = std::move(key);
        break;
    }
    case Kind::kERF: {
        auto erf = std::make_unique<odyssey::ERFArchive>();
        err = erf->open(path);
        archive = std::move(erf);
        break;
    }
    case Kind::kRIM: {
        auto rim = std::make_unique<odyssey::RIMArchive>();
        err = rim->open(path);
        archive = std::move(rim);
        break;
    }
    case Kind::kBIF:
    case Kind::kUnknown:
        std::fprintf(stderr, "%s isn't a key, ERF or RIM (a BIF's resources are named by its key)\n", argv[2]);
        return 1;
    }
    std::vector<uint8_t> data;
    if (!err)
        err = archive->read(argv[3], data);
    if (err)
        return fail(err);
    std::ofstream out(argv[4], std::ios::binary);
    out.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    if (!out) {
        std::fprintf(stderr, "Can't write %s\n", argv[4]);
        return 1;
    }
    std::printf("%zu bytes written to %s\n", data.size(), argv[4]);
    return 0;
}

const Commands kCommands("odyssey",
                         {
                             {"archives", "<game folder> [-hash]",
                              "read every resource of every archive of an install (the key and its BIFs, the texture "
                              "packs, lips/, modules/ and rims/), with a line for each archive and each type; -hash "
                              "adds an MD5 of each archive's resources",
                              cmdArchives},
                             {"list", "<archive file>", "a key's, BIF's, ERF's or RIM's resources", cmdList},
                             {"extract", "<archive file> <resref.ext> <out file>",
                              "write a resource of a key, ERF or RIM to a file", cmdExtract},
                         });

} // namespace
