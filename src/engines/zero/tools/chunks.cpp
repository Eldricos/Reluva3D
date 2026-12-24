// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Zero commands for the ucfb files: their chunks, and the
// names hashed in them.

#include "devtools/tool.h"

#include "engines/zero/formats/property_names.h"
#include "engines/zero/formats/ucfb.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

struct Tally {
    size_t count = 0;
    uint64_t bytes = 0;
    size_t containers = 0;
};

struct Walk {
    std::map<std::string, Tally> kinds;
    size_t broken = 0;
};

void walk(UcfbReader reader, uint32_t parent, const std::string &where, Walk &out) {
    UcfbChunk chunk;
    while (reader.next(chunk)) {
        const std::string name = tagText(chunk.tag);
        const bool container = holdsChunks(chunk, parent);
        Tally &tally = out.kinds[name];
        ++tally.count;
        tally.bytes += chunk.size;
        tally.containers += container;
        if (container)
            walk(UcfbReader(chunk), chunk.tag, where + "/" + name, out);
    }
    if (reader.err()) {
        ++out.broken;
        std::printf("%s: a chunk is cut short or runs past its parent\n", where.c_str());
    }
}

// The ucfb files under a folder, or the one file, by path. An error is
// printed and gives none.
std::vector<std::filesystem::path> ucfbFiles(const char *path) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    if (std::filesystem::is_regular_file(path, ec))
        return {path};
    for (std::filesystem::recursive_directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string extension = extensionOf(it->path().filename().string());
        if (it->is_regular_file() && (extension == ".lvl" || extension == ".bnk" || extension == ".mvs"))
            files.push_back(it->path());
    }
    if (ec)
        std::fprintf(stderr, "%s: %s\n", path, ec.message().c_str());
    std::stable_sort(files.begin(), files.end());
    return files;
}

// Whether it's text to its NUL: printable, and nothing after.
bool isText(const UcfbChunk &chunk) {
    const std::string text = chunk.text();
    return text.size() + 1 == chunk.size &&
           std::all_of(text.begin(), text.end(), [](char c) { return c >= ' ' && c <= '~'; });
}

void printChunks(UcfbReader reader, uint32_t parent, int depth, int most) {
    UcfbChunk chunk;
    while (reader.next(chunk)) {
        std::string note;
        // A sound's or an effect's name is a hash, its own only field.
        const bool hashed = chunk.tag == tagLE('N', 'A', 'M', 'E') && chunk.size == 4 && !isText(chunk);
        if (hashed)
            note = "  " + tagText(chunk.u32(0));
        else if (tagText(chunk.tag) == "NAME" || tagText(chunk.tag) == "TYPE" || tagText(chunk.tag) == "BASE")
            note = "  " + chunk.text();
        std::printf("%*s%s %zu%s\n", depth * 2, "", tagText(chunk.tag).c_str(), chunk.size, note.c_str());
        if (depth + 1 < most && holdsChunks(chunk, parent))
            printChunks(UcfbReader(chunk), chunk.tag, depth + 1, most);
    }
    if (reader.err())
        std::printf("%*s(cut short)\n", depth * 2, "");
}

int cmdChunks(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero chunks <file> [depth]\n");
        return 2;
    }
    Bytes data;
    if (!tool::readFile(argv[2], data))
        return 1;
    UcfbReader reader;
    if (Error err = openUcfb(data, reader)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    printChunks(reader, 0, 0, argc > 3 ? int(parseNumber(argv[3])) : 1);
    return 0;
}

int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero check <file or folder>\n");
        return 2;
    }
    Walk found;
    const std::vector<std::filesystem::path> files = ucfbFiles(argv[2]);
    for (const std::filesystem::path &path : files) {
        Bytes data;
        UcfbReader reader;
        if (!tool::readFile(path.string().c_str(), data)) {
            ++found.broken;
        } else if (Error err = openUcfb(data, reader)) {
            ++found.broken;
            std::printf("%s: %s\n", path.string().c_str(), err.message.c_str());
        } else {
            walk(reader, 0, path.string(), found);
        }
    }
    size_t chunks = 0;
    for (const auto &[name, tally] : found.kinds) {
        chunks += tally.count;
        std::printf("%-12s %8zu %12llu%s\n", name.c_str(), tally.count, static_cast<unsigned long long>(tally.bytes),
                    !tally.containers                ? ""
                    : tally.containers < tally.count ? "  some hold chunks"
                                                     : "  holds chunks");
    }
    std::printf("%zu files, %zu chunks of %zu kinds, %zu problems\n", files.size(), chunks, found.kinds.size(),
                found.broken);
    return files.empty() || found.broken ? 1 : 0;
}

struct Property {
    size_t uses = 0;
    std::map<std::string, size_t> bases;
    std::map<std::string, size_t> values;
};

struct Classes {
    size_t count = 0;
    size_t uses = 0;
    std::map<uint32_t, Property> properties;
};

void readClass(const UcfbChunk &chunk, Classes &out) {
    ++out.count;
    std::string base;
    UcfbReader reader(chunk);
    UcfbChunk part;
    while (reader.next(part)) {
        if (part.tag == tagLE('B', 'A', 'S', 'E')) {
            base = part.text();
        } else if (part.tag == tagLE('P', 'R', 'O', 'P')) {
            Property &property = out.properties[part.u32(0)];
            ++out.uses;
            ++property.uses;
            ++property.bases[base];
            ++property.values[part.text(4)];
        }
    }
}

void readClasses(UcfbReader reader, Classes &out) {
    UcfbChunk chunk;
    while (reader.next(chunk)) {
        const std::string kind = tagText(chunk.tag);
        if (kind == "lvl_")
            readClasses(UcfbReader(chunk), out);
        else if (kind == "entc" || kind == "expc" || kind == "ordc" || kind == "wpnc")
            readClass(chunk, out);
    }
}

const char *sourceText(NameSource source) {
    switch (source) {
    case NameSource::kDocumented:
        return "documented";
    case NameSource::kFitted:
        return "fitted";
    case NameSource::kMisspelt:
        return "misspelt";
    case NameSource::kMarkedOut:
        return "marked out";
    }
    return "";
}

// The most used of a tally, up to three.
std::string mostUsed(const std::map<std::string, size_t> &tally) {
    std::vector<std::pair<std::string, size_t>> list(tally.begin(), tally.end());
    std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    std::string text;
    for (size_t i = 0; i < list.size() && i < 3; ++i)
        text += (i ? " | " : "") + list[i].first;
    return text;
}

int cmdProperties(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero properties <file or folder> [unnamed]\n");
        return 2;
    }
    const bool unnamedOnly = argc > 3 && std::string(argv[3]) == "unnamed";
    Classes classes;
    for (const std::filesystem::path &path : ucfbFiles(argv[2])) {
        // The films hold no classes, and are most of a gigabyte.
        if (extensionOf(path.filename().string()) == ".mvs")
            continue;
        Bytes data;
        UcfbReader reader;
        if (tool::readFile(path.string().c_str(), data) && !openUcfb(data, reader))
            readClasses(reader, classes);
    }
    std::map<std::string, size_t> sources;
    size_t unnamed = 0;
    size_t unnamedUses = 0;
    for (const auto &[hash, property] : classes.properties) {
        const PropertyName *name = findPropertyName(hash);
        if (name) {
            ++sources[sourceText(name->source)];
        } else {
            ++unnamed;
            unnamedUses += property.uses;
        }
        if (name && unnamedOnly)
            continue;
        std::printf("0x%08x %5zu  %s (%s)  in %s: %s\n", unsigned(hash), property.uses, name ? name->name : "?",
                    name ? sourceText(name->source) : "unnamed", mostUsed(property.bases).c_str(),
                    mostUsed(property.values).c_str());
    }
    std::printf("%zu classes, %zu properties, %zu different:", classes.count, classes.uses, classes.properties.size());
    for (const auto &[source, count] : sources)
        std::printf(" %zu %s,", count, source.c_str());
    std::printf(" %zu unnamed (used %zu times)\n", unnamed, unnamedUses);
    return classes.count ? 0 : 1;
}

int cmdHash(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero hash <name...>\n");
        return 2;
    }
    for (int i = 2; i < argc; ++i)
        std::printf("0x%08x  %s\n", unsigned(hashName(argv[i])), argv[i]);
    return 0;
}

const Commands
    kCommands("zero",
              {
                  {"chunks", "<file> [depth]", "list a file's chunks, and those in them down to a depth", cmdChunks},
                  {"check", "<file or folder>",
                   "read every chunk of every .lvl, .bnk and .mvs file, and count them by kind", cmdCheck},
                  {"properties", "<file or folder> [unnamed]",
                   "list the classes' properties with their names, uses and commonest values, or only those "
                   "without a name",
                   cmdProperties},
                  {"hash", "<name...>", "print names' hashes", cmdHash},
              });

} // namespace
