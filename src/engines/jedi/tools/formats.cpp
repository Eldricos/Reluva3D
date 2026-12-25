// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Jedi engine commands for the files in a game's archives.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/pages/describe.h"

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace jedi = reluva::jedi;

// An archive of either kind, by its name's ending.
std::unique_ptr<jedi::IndexedArchive> openArchive(const std::filesystem::path &path, Error &err) {
    if (reluva::fs::toLower(path.extension().string()) == ".lfd") {
        auto lfd = std::make_unique<jedi::LfdArchive>();
        err = lfd->open(path);
        return lfd;
    }
    auto gob = std::make_unique<jedi::GobArchive>();
    err = gob->open(path);
    return gob;
}

int cmdList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool jedi list <file.gob|file.lfd>\n");
        return 2;
    }
    Error err;
    const auto archive = openArchive(argv[2], err);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    for (const auto &e : archive->entries())
        std::printf("%10u  %s\n", e.size, e.name.c_str());
    return 0;
}

int cmdExtract(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool jedi extract <file.gob|file.lfd> <name> <out>\n");
        return 2;
    }
    Error err;
    const auto archive = openArchive(argv[2], err);
    std::vector<uint8_t> bytes;
    if (!err)
        err = archive->read(argv[3], bytes);
    if (!err && !reluva::writeFile(argv[4], bytes))
        err = Error::fail(std::string("can't write ") + argv[4]);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    return 0;
}

/** One kind of file, as the formats command counts it. */
struct Tally {
    int files = 0;
    int bad = 0;
    jedi::Checksum sum;
};

// Reads every file of an install, or a set, and says what each is.
int cmdFormats(int argc, char **argv) {
    bool quiet = false;
    bool hash = false;
    const char *only = nullptr;
    for (int i = 3; i < argc; ++i) {
        if (!std::strcmp(argv[i], "-q"))
            quiet = true;
        else if (!std::strcmp(argv[i], "-hash"))
            hash = true;
        else
            only = argv[i];
    }
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool jedi formats <install> [kind] [-q] [-hash]\n"
                             "  kind: one kind only (bm, wax, delt...)\n"
                             "  -q: only the counts, and the files that can't be read\n"
                             "  -hash: a checksum of what each kind holds\n");
        return 2;
    }
    jedi::GameFiles files;
    if (Error err = files.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }

    std::map<std::string, Tally> tallies;
    int unopened = 0;
    auto readAll = [&](const jedi::IndexedArchive &archive) {
        for (const auto &e : archive.entries()) {
            const std::string kind = jedi::kindOf(e.name);
            if (only && kind != reluva::fs::toLower(only))
                continue;
            Tally &tally = tallies[kind];
            ++tally.files;
            if (!jedi::isKnownKind(kind))
                continue;
            std::vector<uint8_t> bytes;
            std::string line;
            Error err = archive.read(e.name, bytes);
            if (!err)
                err = jedi::describeFile(e.name, bytes, line, tally.sum);
            tally.bad += err ? 1 : 0;
            if (err || !quiet)
                std::printf("%s: %s: %s\n", archive.describe().c_str(), e.name.c_str(),
                            err ? ("CAN'T BE READ: " + err.message).c_str() : line.c_str());
        }
    };
    for (const auto &gob : files.gobs())
        readAll(*gob);
    for (const auto &path : files.lfds()) {
        jedi::LfdArchive lfd;
        if (Error err = lfd.open(path)) {
            std::printf("%s\n", err.message.c_str());
            ++unopened;
            continue;
        }
        readAll(lfd);
    }

    int bad = unopened;
    for (const auto &[kind, tally] : tallies) {
        std::printf("%-5s %4d files", kind.c_str(), tally.files);
        if (!jedi::isKnownKind(kind))
            std::printf(", not read yet");
        else if (tally.bad > 0)
            std::printf(", %d can't be read", tally.bad);
        else if (hash)
            std::printf("  %016" PRIx64, tally.sum.value());
        std::printf("\n");
        bad += tally.bad;
    }
    return bad == 0 ? 0 : 1;
}

const Commands
    kCommands("jedi",
              {
                  {"list", "<file.gob|file.lfd>", "list the files in an archive, with their sizes", cmdList},
                  {"extract", "<file.gob|file.lfd> <name> <out>", "write one of an archive's files out", cmdExtract},
                  {"formats", "<install> [kind] [-q] [-hash]",
                   "read every file in a game's archives and say what each is", cmdFormats},
              });

} // namespace
