// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that decodes every file of an install in
// the formats Reluva reads: each GFF, 2DA and talk table, in the archives
// and loose.

#include "common/fs.h"
#include "common/md5.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/erf_archive.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/key.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/rim_archive.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/tools/checks.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::Md5;
namespace odyssey = reluva::odyssey;
namespace stdfs = std::filesystem;
using odyssey::tools::GFFCheck;
using odyssey::tools::InstallArchive;
using odyssey::tools::TableCounts;
using odyssey::tools::TalkTableCounts;

constexpr uint16_t kTwoDAType = 2017;
constexpr uint16_t kTLKType = 2018;

class FormatsCheck {
public:
    explicit FormatsCheck(bool hash) : _hash(hash) {}

    // A file or resource's bytes, decoded if it's of a format Reluva reads:
    // a GFF by its signature, as gff-check finds one; a 2DA or a talk table
    // by its type.
    void decode(const std::string &name, uint16_t type, const std::vector<uint8_t> &data) {
        if (odyssey::isGFF(data.data(), data.size())) {
            if (_gff.check(name, data) && _hash)
                hashText(_gffMd5, name, odyssey::tools::gffText(_gff.tree()));
        } else if (type == kTwoDAType) {
            odyssey::TwoDA table;
            if (Error err = table.parse(data)) {
                ++_tables.failed;
                _failures.push_back(name + ": " + err.message);
                return;
            }
            const std::string resref = name.substr(name.rfind('/') + 1);
            _tables.add(table, reluva::text::toLower(resref.substr(0, resref.find('.'))));
            if (_hash)
                hashText(_twoDAMd5, name, odyssey::tools::twoDAText(table));
        } else if (type == kTLKType) {
            odyssey::TalkTable tlk;
            if (Error err = tlk.load(data)) {
                _failures.push_back(name + ": " + err.message);
                return;
            }
            const TalkTableCounts counts(tlk);
            ++_talkTables;
            _strings += counts.strings;
            _withText += counts.withText;
            _withSound += counts.withSound;
            if (_hash) {
                std::string text =
                    "language " + std::to_string(tlk.language()) + ", " + std::to_string(tlk.size()) + " strings\n";
                for (uint32_t i = 0; i < tlk.size(); ++i)
                    text += odyssey::tools::talkEntryText(std::to_string(i), tlk.entry(i));
                hashText(_tlkMd5, name, text);
            }
        } else {
            ++_others;
        }
    }

    void fail(const std::string &failure) { _failures.push_back(failure); }
    void countResource() { ++_resources; }
    void countFile() { ++_files; }

    // Prints the counts; false if anything failed.
    bool report(double seconds) const {
        std::printf("%-5s %6s %8s %9s %6s\n", "kind", "files", "structs", "fields", "same");
        size_t files = 0;
        size_t same = 0;
        for (const auto &[kind, c] : _gff.byKind()) {
            std::printf("%s %6zu %8zu %9zu %6zu\n", kind.c_str(), c.files, c.structs, c.fields, c.same);
            files += c.files;
            same += c.same;
        }
        const auto md5 = [&](const Md5 &m) { return _hash ? "; md5 " + Md5(m).hexDigest() : std::string(); };
        std::printf("gff: %zu files of %zu kinds, %zu structs, %zu fields, %zu written byte for byte%s\n", files,
                    _gff.byKind().size(), _gff.totals().structs, _gff.totals().fields, same, md5(_gffMd5).c_str());
        std::printf("2da: %d tables of %zu names, %llu rows, %llu columns, %llu cells%s\n", _tables.tables,
                    _tables.names.size(), static_cast<unsigned long long>(_tables.rows),
                    static_cast<unsigned long long>(_tables.columns), static_cast<unsigned long long>(_tables.cells),
                    md5(_twoDAMd5).c_str());
        std::printf("tlk: %d table%s, %llu strings, %llu with text, %llu with a sound%s\n", _talkTables,
                    _talkTables == 1 ? "" : "s", static_cast<unsigned long long>(_strings),
                    static_cast<unsigned long long>(_withText), static_cast<unsigned long long>(_withSound),
                    md5(_tlkMd5).c_str());
        std::vector<std::string> failures = _failures;
        failures.insert(failures.end(), _gff.failures().begin(), _gff.failures().end());
        for (const std::string &f : failures)
            std::printf("failed: %s\n", f.c_str());
        std::printf("formats: %zu resources and %zu files, %zu GFF, %d 2DA and %d TLK decoded in %.1f s, %zu of "
                    "other kinds; %zu failures\n",
                    _resources, _files, files, _tables.tables, _talkTables, seconds, _others, failures.size());
        return failures.empty();
    }

private:
    static void hashText(Md5 &md5, const std::string &name, const std::string &text) {
        md5.update(name.data(), name.size());
        md5.update("\n", 1);
        md5.update(text.data(), text.size());
    }

    bool _hash = false;
    GFFCheck _gff;
    TableCounts _tables;
    int _talkTables = 0;
    uint64_t _strings = 0;
    uint64_t _withText = 0;
    uint64_t _withSound = 0;
    size_t _resources = 0;
    size_t _files = 0;
    size_t _others = 0;
    std::vector<std::string> _failures;
    Md5 _gffMd5;
    Md5 _twoDAMd5;
    Md5 _tlkMd5;
};

std::string relativeName(const stdfs::path &path, const stdfs::path &root) {
    return path.lexically_relative(root).generic_string();
}

void keyResources(const stdfs::path &root, const stdfs::path &path, FormatsCheck &check) {
    odyssey::KeyArchive key;
    if (Error err = key.open(path)) {
        check.fail(err.message);
        return;
    }
    std::vector<uint8_t> data;
    for (const odyssey::KeyFile::Resource &r : key.key().resources()) {
        check.countResource();
        const std::string name =
            relativeName(key.bifPath(r.bif()), root) + "/" + odyssey::resourceName(r.resref, r.type);
        if (Error err = key.read(r, data))
            check.fail(name + ": " + err.message);
        else
            check.decode(name, r.type, data);
    }
}

template<class A>
void archiveResources(const stdfs::path &root, const stdfs::path &path, FormatsCheck &check) {
    A archive;
    if (Error err = archive.open(path)) {
        check.fail(err.message);
        return;
    }
    std::vector<uint8_t> data;
    for (const typename A::Entry &e : archive.entries()) {
        check.countResource();
        const std::string name = relativeName(path, root) + "/" + odyssey::resourceName(e.resref, e.type);
        if (Error err = archive.read(e, data))
            check.fail(name + ": " + err.message);
        else
            check.decode(name, e.type, data);
    }
}

// A loose file, its type by its extension.
void looseFile(const stdfs::path &root, const stdfs::path &path, FormatsCheck &check) {
    check.countFile();
    const std::string name = relativeName(path, root);
    Bytes data;
    if (!readFile(path.string().c_str(), data)) {
        check.fail(name + ": can't be read");
        return;
    }
    std::string resref;
    uint16_t type = odyssey::kResourceTypeNone;
    if (!odyssey::parseResourceName(path.filename().string(), resref, type))
        type = odyssey::kResourceTypeNone;
    check.decode(name, type, data);
}

int cmdFormats(int argc, char **argv) {
    const bool hash = argc == 4 && std::strcmp(argv[3], "-hash") == 0;
    if (argc < 3 || argc > 4 || (argc == 4 && !hash)) {
        std::fprintf(stderr, "usage: reluva-tool odyssey formats <game folder> [-hash]\n");
        return 2;
    }
    const auto started = std::chrono::steady_clock::now();
    const stdfs::path root = argv[2];
    FormatsCheck check(hash);
    const std::vector<InstallArchive> archives = odyssey::tools::installArchives(root);
    if (archives.empty() || archives[0].kind != InstallArchive::Kind::kKey)
        check.fail(std::string(argv[2]) + " has no chitin.key");
    for (const InstallArchive &a : archives) {
        switch (a.kind) {
        case InstallArchive::Kind::kKey:
            keyResources(root, a.path, check);
            break;
        case InstallArchive::Kind::kERF:
            archiveResources<odyssey::ERFArchive>(root, a.path, check);
            break;
        case InstallArchive::Kind::kRIM:
            archiveResources<odyssey::RIMArchive>(root, a.path, check);
            break;
        }
    }
    // Override's files, top only as the game lists them, then the string
    // table, which the game opens by its path.
    std::vector<stdfs::path> loose;
    if (const std::optional<stdfs::path> override = reluva::fs::findDirectory(root, "override")) {
        std::error_code ec;
        for (const auto &entry : stdfs::directory_iterator(*override, ec))
            if (entry.is_regular_file())
                loose.push_back(entry.path());
        std::stable_sort(loose.begin(), loose.end(), [](const stdfs::path &a, const stdfs::path &b) {
            return reluva::fs::windowsNameLess(a.filename().string(), b.filename().string());
        });
    }
    if (const std::optional<stdfs::path> tlk = reluva::fs::findFile(root, "dialog.tlk"))
        loose.push_back(*tlk);
    else
        check.fail(std::string(argv[2]) + " has no dialog.tlk");
    for (const stdfs::path &p : loose)
        looseFile(root, p, check);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return check.report(seconds) ? 0 : 1;
}

const Commands kCommands("odyssey",
                         {
                             {"formats", "<game folder> [-hash]",
                              "decode every GFF, 2DA and talk table of an install, in the archives the archives "
                              "command reads, in Override and dialog.tlk: GFFs written back and read again; count "
                              "each kind and list every failure (-hash: an MD5 of each kind's text as its command "
                              "prints it)",
                              cmdFormats},
                         });

} // namespace
