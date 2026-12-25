// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey commands for the game's order of search: what each
// container supplies after start-up and with each module, and where a
// resource is read from.

#include "common/fs.h"
#include "common/md5.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/tools/checks.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::Md5;
using reluva::odyssey::kotor::Aliases;
using reluva::odyssey::kotor::Container;
using reluva::odyssey::kotor::Resources;
namespace odyssey = reluva::odyssey;
namespace stdfs = std::filesystem;

// The ini's text, "" for none, which takes every default: `given`'s file,
// none for "none", else the install's swkotor.ini if it has one that reads.
// The install's is the player's, rewritten by the options screen, so a run
// to compare gives its own. False if the file given doesn't read.
bool iniText(const stdfs::path &root, const std::string &given, std::string &text, std::string &shown) {
    text.clear();
    shown = "none: the program's defaults";
    if (given == "none")
        return true;
    const std::optional<stdfs::path> ini =
        given.empty() ? reluva::fs::findFile(root, "swkotor.ini") : std::optional<stdfs::path>(given);
    Bytes data;
    if (!ini || !readFile(ini->string().c_str(), data))
        return given.empty();
    shown = given.empty() ? ini->lexically_relative(root).generic_string() : ini->generic_string();
    text.assign(data.begin(), data.end());
    return true;
}

std::string relativeName(const stdfs::path &path, const stdfs::path &root) {
    return path.empty() ? "missing" : path.lexically_relative(root).generic_string();
}

std::string flagOf(const Container &c) {
    return c.flag() ? std::to_string(c.flag()) : "-";
}

// The modules in modules/: each MOD, and each RIM but a module's _s, in the
// order Windows lists them.
std::vector<std::string> modulesIn(const stdfs::path &root) {
    std::set<std::string> seen;
    std::vector<std::string> modules;
    std::vector<stdfs::path> files = odyssey::tools::filesIn(root, "modules", ".mod");
    for (const stdfs::path &p : odyssey::tools::filesIn(root, "modules", ".rim"))
        files.push_back(p);
    for (const stdfs::path &p : files) {
        const std::string stem = p.stem().string();
        const std::string lower = reluva::fs::toLower(stem);
        if (reluva::fs::toLower(p.extension().string()) == ".rim" && lower.ends_with("_s"))
            continue;
        if (seen.insert(lower).second)
            modules.push_back(stem);
    }
    std::stable_sort(modules.begin(), modules.end(),
                     [](const std::string &a, const std::string &b) { return reluva::fs::windowsNameLess(a, b); });
    return modules;
}

// What the resources command prints and counts, state by state.
class ResourcesCheck {
public:
    ResourcesCheck(const Resources &resources, bool hash) : _resources(resources), _hash(hash) {}

    // A state's containers, and what each supplies; those of `read` have
    // each of what they supply read.
    void state(const std::string &title, const std::vector<const Container *> &shown,
               const std::vector<const Container *> &read) {
        const std::vector<const Container *> all = _resources.containers();
        // Whom each resource is read from: the first in the order asked.
        std::unordered_map<std::string, const Container *> supplier;
        Md5 md5;
        size_t supplied = 0;
        for (const Container *c : all) {
            for (const Container::Resource &r : c->resources()) {
                if (!supplier.emplace(odyssey::resourceKey(r.resref, r.type), c).second)
                    continue;
                ++supplied;
                if (_hash) {
                    const std::string line = odyssey::resourceName(r.resref, r.type) + "\t" + c->name() + "\n";
                    md5.update(line.data(), line.size());
                }
            }
        }
        const auto supplies = [&](const Container *c) {
            size_t n = 0;
            for (const Container::Resource &r : c->resources())
                n += supplier[odyssey::resourceKey(r.resref, r.type)] == c;
            return n;
        };

        std::printf("\n%s\n", title.c_str());
        std::printf("  %3s  %-6s %4s  %-32s %-36s %9s %9s\n", "#", "kind", "flag", "name", "file", "resources",
                    "supplies");
        for (const Container *c : shown) {
            const size_t place = size_t(std::find(all.begin(), all.end(), c) - all.begin()) + 1;
            std::printf("  %3zu  %-6s %4s  %-32s %-36s %9zu %9zu\n", place, containerKindName(c->kind()),
                        flagOf(*c).c_str(), c->name().c_str(), relativeName(c->file(), _resources.gameFolder()).c_str(),
                        c->resources().size(), supplies(c));
        }

        size_t readCount = 0;
        uint64_t bytes = 0;
        std::vector<uint8_t> data;
        for (const Container *c : read) {
            for (const Container::Resource &r : c->resources()) {
                if (supplier[odyssey::resourceKey(r.resref, r.type)] != c)
                    continue;
                if (Error err = c->read(r.resref, r.type, data)) {
                    problem(c->name() + ": " + err.message);
                    continue;
                }
                ++readCount;
                bytes += data.size();
            }
        }
        _read += readCount;
        _bytes += bytes;
        std::printf("  %zu containers, %zu resources supplied; %zu read from the %zu above, %llu bytes%s\n", all.size(),
                    supplied, readCount, read.size(), static_cast<unsigned long long>(bytes),
                    _hash ? ("; md5 " + md5.hexDigest()).c_str() : "");
        ++_states;
    }

    // Tells a problem where it's met, and counts it: on stdout only, so
    // that the output comes in one order however it's read.
    void problem(const std::string &message) {
        std::printf("  problem: %s\n", message.c_str());
        ++_problems;
    }

    size_t states() const { return _states; }
    size_t read() const { return _read; }
    uint64_t bytes() const { return _bytes; }
    unsigned problems() const { return _problems; }

private:
    const Resources &_resources;
    bool _hash = false;
    size_t _states = 0;
    size_t _read = 0;
    uint64_t _bytes = 0;
    unsigned _problems = 0;
};

void printAliases(const Resources &resources) {
    std::printf("%-16s %-24s %s\n", "alias", "value", "folder");
    for (const Aliases::Alias &a : resources.aliases().list()) {
        const std::optional<stdfs::path> folder = Aliases::folderIn(resources.gameFolder(), a.value);
        std::string where = "missing";
        if (folder) {
            const std::string relative = folder->lexically_relative(resources.gameFolder()).generic_string();
            where = relative == "." ? "./" : "./" + relative;
        }
        std::printf("%-16s %-24s %s\n", a.name.c_str(), a.value.c_str(), where.c_str());
    }
}

int cmdResources(int argc, char **argv) {
    const char *usage =
        "usage: reluva-tool odyssey resources <game folder> [-ini <file>|none] [-module <name>... | -modules] [-hash]\n";
    if (argc < 3) {
        std::fputs(usage, stderr);
        return 2;
    }
    const stdfs::path root = argv[2];
    bool hash = false;
    bool every = false;
    std::string iniGiven;
    std::vector<std::string> modules;
    for (int i = 3; i < argc; ++i) {
        if (std::strcmp(argv[i], "-hash") == 0) {
            hash = true;
        } else if (std::strcmp(argv[i], "-ini") == 0 && i + 1 < argc) {
            iniGiven = argv[++i];
        } else if (std::strcmp(argv[i], "-modules") == 0) {
            every = true;
        } else if (std::strcmp(argv[i], "-module") == 0 && i + 1 < argc) {
            modules.emplace_back(argv[++i]);
        } else {
            std::fputs(usage, stderr);
            return 2;
        }
    }
    if (every && !modules.empty()) {
        std::fputs(usage, stderr);
        return 2;
    }
    const auto started = std::chrono::steady_clock::now();
    std::string ini;
    std::string shown;
    if (!iniText(root, iniGiven, ini, shown))
        return 1;
    Resources resources;
    if (Error err = resources.open(root, ini)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("ini: %s\n", shown.c_str());
    printAliases(resources);

    ResourcesCheck check(resources, hash);
    for (const std::string &p : resources.problems())
        check.problem(p);
    const std::vector<const Container *> startUp = resources.containers();
    check.state("start-up: texture packs " + resources.worldPack() + " and " + resources.interfacePack(), startUp,
                startUp);

    if (every)
        modules = modulesIn(root);
    size_t loaded = 0;
    for (const std::string &m : modules) {
        const size_t before = resources.problems().size();
        if (Error err = resources.loadModule(m)) {
            check.problem(err.message);
            continue;
        }
        for (size_t i = before; i < resources.problems().size(); ++i)
            check.problem(resources.problems()[i]);
        ++loaded;
        const std::vector<const Container *> added = resources.moduleContainers();
        check.state("module " + m + ": " + std::to_string(added.size()) + " containers added", added, added);
        resources.unloadModule();
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    std::printf("\nresources: start-up and %zu modules of %zu, %zu resources read in %.1f s, %llu bytes; %u "
                "problems\n",
                loaded, modules.size(), check.read(), seconds, static_cast<unsigned long long>(check.bytes()),
                check.problems());
    return check.problems() ? 1 : 0;
}

int cmdFind(int argc, char **argv) {
    const char *usage =
        "usage: reluva-tool odyssey find <game folder> [-ini <file>|none] [-module <name>] <resref.ext>...\n";
    if (argc < 4) {
        std::fputs(usage, stderr);
        return 2;
    }
    const stdfs::path root = argv[2];
    int first = 3;
    std::string iniGiven;
    std::string module;
    while (first + 1 < argc && (std::strcmp(argv[first], "-ini") == 0 || std::strcmp(argv[first], "-module") == 0)) {
        (std::strcmp(argv[first], "-ini") == 0 ? iniGiven : module) = argv[first + 1];
        first += 2;
    }
    if (first >= argc) {
        std::fputs(usage, stderr);
        return 2;
    }
    std::string ini;
    std::string shown;
    if (!iniText(root, iniGiven, ini, shown))
        return 1;
    Resources resources;
    if (Error err = resources.open(root, ini)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    if (!module.empty()) {
        if (Error err = resources.loadModule(module)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
    }
    int missing = 0;
    for (int i = first; i < argc; ++i) {
        std::string resref;
        uint16_t type = 0;
        if (!odyssey::parseResourceName(argv[i], resref, type)) {
            std::fprintf(stderr, "%s: not <resref>.<extension>\n", argv[i]);
            return 2;
        }
        const std::vector<const Container *> with = resources.containersWith(resref, type);
        if (with.empty()) {
            std::printf("%s: in none\n", argv[i]);
            ++missing;
            continue;
        }
        std::printf("%s:\n", argv[i]);
        for (size_t j = 0; j < with.size(); ++j)
            std::printf("  %-8s %-6s %4s  %-32s %s\n", j ? "also in" : "read from", containerKindName(with[j]->kind()),
                        flagOf(*with[j]).c_str(), with[j]->name().c_str(),
                        relativeName(with[j]->fileOf(resref, type), root).c_str());
    }
    return missing ? 1 : 0;
}

const Commands kCommands(
    "odyssey",
    {
        {"resources", "<game folder> [-ini <file>|none] [-module <name>... | -modules] [-hash]",
         "open a KotOR install as the game starts, with its swkotor.ini or the one given (none: the program's "
         "defaults): its aliases, then each container in the order searched with its kind, flag, file, resources and "
         "how many it supplies, each supplied resource read; then each module given (-modules: every one in "
         "modules/) loaded alone, and what its containers add (-hash: an MD5 of each state's names and suppliers)",
         cmdResources},
        {"find", "<game folder> [-ini <file>|none] [-module <name>] <resref.ext>...",
         "where a KotOR install's game reads each resource from, after start-up or with a module loaded, then every "
         "other container that has it",
         cmdFind},
    });

} // namespace
