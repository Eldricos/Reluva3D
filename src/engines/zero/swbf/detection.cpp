// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/detection.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/zero/formats/ucfb.h"
#include "engines/zero/swbf/files.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <system_error>
#include <utility>

namespace reluva::zero::swbf {

namespace stdfs = std::filesystem;

namespace {

constexpr const char *kProgram = "GameData/Battlefront.exe";
constexpr const char *kMissions = "GameData/Data/_LVL_PC/mission.lvl";
constexpr const char *kUnknown = "Star Wars Battlefront (unknown release)";
constexpr const char *kCabinetHeader = "GameData/data1.hdr";
constexpr const char *kCabinetFolder = "GameData";
// The two groups of the cabinet its setup installs; the others are the setup's own.
constexpr const char *kLauncherGroup = "Launcher Files";
constexpr const char *kGameGroup = "Game Files";
// The program on the first CD, outside the cabinet.
constexpr const char *kDiscProgram = "GameData/GameData/Battlefront.exe";
constexpr const char *kDocuments = "Install/docs/";
// The most of an unknown release's file read whole to check it: all but the films.
constexpr uint64_t kMostChecked = uint64_t(256) << 20;

/** The CD volume `n` of the cabinet is on: 1 and 2 on the first, 3 on the second, 4 and 5 on the third. */
int discOf(size_t n) {
    return n <= 2 ? 1 : n == 3 ? 2 : 3;
}

const InstallShieldGroup *group(const InstallShieldCabinet &cabinet, const std::string &name) {
    const auto it = std::find_if(cabinet.groups.begin(), cabinet.groups.end(),
                                 [&](const InstallShieldGroup &g) { return g.name == name; });
    return it == cabinet.groups.end() ? nullptr : &*it;
}

bool isGame(const InstallShieldCabinet &cabinet) {
    const InstallShieldGroup *files = group(cabinet, kGameGroup);
    return files && group(cabinet, kLauncherGroup) && cabinet.find(*files, kMissions) >= 0;
}

/** Collects the game's files into a plan, the first found of each path. */
class Gatherer {
public:
    explicit Gatherer(ImportPlan &plan) : _plan(plan) {
        for (const ImportPlan::File &f : plan.files)
            remember(f.to);
        if (plan.cabinet)
            _cabinet = std::make_shared<InstallShieldCabinet>(*plan.cabinet);
    }

    /** `source` itself and the folders in it, installs first, then the images in them. */
    void gather(const stdfs::path &source) {
        std::vector<stdfs::path> folders = {source};
        std::error_code ec;
        for (stdfs::directory_iterator it(source, ec), end; !ec && it != end; it.increment(ec))
            if (std::error_code unreadable; it->is_directory(unreadable))
                folders.push_back(it->path());
        std::stable_sort(folders.begin() + 1, folders.end());
        for (const stdfs::path &f : folders)
            install(f);
        for (const stdfs::path &f : folders)
            disc(f);
        for (const stdfs::path &f : folders)
            for (const stdfs::path &image : discImagesIn(f))
                discImage(image);
        addCabinet();
    }

    /** Whether it found anything the plan didn't have. */
    bool added() const { return _added; }
    /** Whether the plan has the file, any case. */
    bool has(const std::string &path) const { return _paths.count(fs::toLower(path)) != 0; }

private:
    void install(const stdfs::path &dir) {
        if (!fs::findFile(dir, kProgram) || !fs::findDirectory(dir, "GameData/Data/_LVL_PC"))
            return;
        if (addFolderToImport(_plan, dir) == 0)
            return;
        _added = true;
        for (const ImportPlan::File &f : _plan.files)
            remember(f.to);
    }

    /** A CD, or a copy of one. */
    void disc(const stdfs::path &dir) {
        if (_cabinet) {
            if (const auto folder = fs::findDirectory(dir, kCabinetFolder))
                _added |= findInstallShieldVolumes(*_cabinet, *folder) > 0;
        } else if (const auto header = fs::findFile(dir, kCabinetHeader)) {
            auto cabinet = std::make_shared<InstallShieldCabinet>();
            if (!readInstallShieldCabinet(*header, *cabinet) && isGame(*cabinet)) {
                _cabinet = std::move(cabinet);
                _added = true;
            }
        }
        const auto program = fs::findFile(dir, kDiscProgram);
        const auto documents = fs::findDirectory(dir, kDocuments);
        if (!program || !documents)
            return;
        std::error_code ec;
        add({*program, kProgram, stdfs::file_size(*program, ec)});
        std::vector<std::pair<std::string, stdfs::path>> found;
        for (stdfs::recursive_directory_iterator it(*documents, ec), end; !ec && it != end; it.increment(ec))
            if (std::error_code unreadable; it->is_regular_file(unreadable))
                found.emplace_back(it->path().lexically_relative(*documents).generic_string(), it->path());
        std::stable_sort(found.begin(), found.end());
        for (const auto &[name, path] : found)
            add({path, kDocuments + std::string(fs::withoutIsoVersion(name)), stdfs::file_size(path, ec)});
    }

    /** A CD's image. */
    void discImage(const stdfs::path &file) {
        IsoImage image;
        if (image.openFile(file, IsoImage::Names::kLong))
            return;
        if (_cabinet) {
            _added |= findInstallShieldVolumes(*_cabinet, image, kCabinetFolder) > 0;
        } else if (const IsoFile *header = image.find(kCabinetHeader)) {
            auto cabinet = std::make_shared<InstallShieldCabinet>();
            if (!readInstallShieldCabinet(image, *header, *cabinet) && isGame(*cabinet)) {
                _cabinet = std::move(cabinet);
                _added = true;
            }
        }
        const IsoFile *program = image.find(kDiscProgram);
        if (!program)
            return;
        const auto addFrom = [&](const IsoFile &f, const std::string &to) {
            ImportPlan::File out{image.track().file, to, f.size};
            out.disc = image.track();
            out.discSector = f.sector;
            add(std::move(out));
        };
        addFrom(*program, kProgram);
        for (const IsoFile &f : image.files())
            if (fs::toLower(f.path).rfind(fs::toLower(kDocuments), 0) == 0)
                addFrom(f, f.path);
    }

    /** What the setup would install from its cabinet, whether or not the CDs with it are here yet. */
    void addCabinet() {
        if (!_cabinet)
            return;
        _plan.cabinet = _cabinet;
        for (const char *name : {kLauncherGroup, kGameGroup}) {
            const InstallShieldGroup *files = group(*_cabinet, name);
            for (size_t i = files->first; i <= files->last && i < _cabinet->files.size(); ++i) {
                const InstallShieldFile &f = _cabinet->files[i];
                // The folder at the top has no name, but the slash after it.
                const std::string to = f.path.substr(std::min(f.path.find_first_not_of('/'), f.path.size()));
                if (!to.empty())
                    add({_cabinet->header, to, f.size, std::nullopt, i});
            }
        }
    }

    void add(ImportPlan::File file) {
        if (has(file.to))
            return;
        file.to = remember(file.to);
        _plan.files.push_back(std::move(file));
        _added = true;
    }

    /** Notes the path, and gives it with its folders as they were first spelled. */
    std::string remember(const std::string &path) {
        std::string out;
        size_t from = 0;
        for (size_t slash = path.find('/'); slash != std::string::npos; slash = path.find('/', from)) {
            const std::string folder = out + path.substr(from, slash - from);
            out = _folders.emplace(fs::toLower(folder), folder).first->second + "/";
            from = slash + 1;
        }
        _paths.insert(fs::toLower(path));
        return out + path.substr(from);
    }

    ImportPlan &_plan;
    std::shared_ptr<InstallShieldCabinet> _cabinet;
    std::set<std::string> _paths;                // in lower case
    std::map<std::string, std::string> _folders; // their spelling, by lower case
    bool _added = false;
};

/** What the plan still needs, and how the launcher asks for it. */
void setIncomplete(ImportPlan &plan, const Gatherer &gathered) {
    std::set<int> discs;
    if (!gathered.has(kProgram))
        discs.insert(1);
    if (!plan.cabinet)
        for (const DataFile &f : dataFiles())
            if (!gathered.has(std::string(kDataFolder) + f.name))
                discs = {1, 2, 3};
    for (const ImportPlan::File &f : plan.files) {
        if (!f.cabinetFile || plan.cabinet->reachable(*f.cabinetFile))
            continue;
        const InstallShieldFile &data = plan.cabinet->files[plan.cabinet->files[*f.cabinetFile].data];
        const size_t last = data.split ? plan.cabinet->volumes.size() - 1 : data.volume;
        for (size_t v = data.volume; v <= last; ++v)
            if (plan.cabinet->volumes[v].path.empty())
                discs.insert(discOf(v));
    }
    plan.incomplete.clear();
    plan.addPatchLabel.clear(); // its patches haven't been looked at
    plan.addFolderLabel.clear();
    if (discs.empty())
        return;
    std::string names;
    for (const int n : discs)
        names += (names.empty() ? "CD " : n == *discs.rbegin() ? " and CD " : ", CD ") + std::to_string(n);
    plan.incomplete = std::string(kName) + "'s files are packed across its three CDs. Still to add: " + names + ".";
    plan.addFolderLabel = "Add CD...";
    plan.addFolderTooltip = "Another of the game's three CDs (or a copy of it, or the folder of its image)";
}

/** Whether every file `variant` is known by is in the plan at its size. */
bool matches(const GameVariant &variant, const ImportPlan &plan) {
    return std::all_of(variant.files.begin(), variant.files.end(), [&](const FileSignature &sig) {
        return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) {
            return fs::toLower(f.to) == fs::toLower(sig.name) && (sig.size < 0 || f.size == uint64_t(sig.size));
        });
    });
}

bool readsWhole(UcfbReader reader, uint32_t parent) {
    UcfbChunk chunk;
    while (reader.next(chunk))
        if (holdsChunks(chunk, parent) && !readsWhole(UcfbReader(chunk), chunk.tag))
            return false;
    return !reader.err();
}

/** A data file of no known release: a whole ucfb file, by its chunks, or by its size if it's very large. */
std::string testContainer(const stdfs::path &file) {
    std::error_code ec;
    const uint64_t size = stdfs::file_size(file, ec);
    if (ec)
        return "can't be read";
    if (size > kMostChecked) {
        std::ifstream in(file, std::ios::binary);
        uint8_t header[8] = {};
        if (!in.read(reinterpret_cast<char *>(header), sizeof header))
            return "can't be read";
        const bool whole = readLE32(header) == tagLE('u', 'c', 'f', 'b') && readLE32(header + 4) == size - 8;
        return whole ? "" : "is cut short, or isn't one of the game's files";
    }
    std::vector<uint8_t> data;
    UcfbReader reader;
    if (!readFile(file, data))
        return "can't be read";
    if (Error err = openUcfb(data, reader))
        return err.message;
    return readsWhole(reader, 0) ? "" : "is damaged";
}

FileTest sameAs(const DataFile &known) {
    return [size = known.size, md5 = std::string(known.md5)](const stdfs::path &file) -> std::string {
        std::error_code ec;
        if (stdfs::file_size(file, ec) != size || ec)
            return "isn't the original's size";
        return fs::md5File(file, 0) == md5 ? "" : "isn't the same as the original";
    };
}

} // namespace

const std::vector<GameVariant> &variants() {
    static const std::vector<GameVariant> kVariants = {
        {kGameId,
         "Star Wars Battlefront (English, 1.0)",
         "en",
         "windows",
         {{kProgram, "7b7d32da693c4d0dba0f5c8f63bcefd0", 5128192}, {kMissions, "", -1}}},
    };
    return kVariants;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, variants(), dir);
    if (found.empty() && fs::findFile(dir, kProgram) && fs::findFile(dir, kMissions))
        found.push_back({engineId, kGameId, kUnknown, "", "windows"});
    return found;
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    ImportPlan plan;
    Gatherer gathered(plan);
    gathered.gather(source);
    if (plan.files.empty())
        return {};
    plan.game = {engineId, kGameId, kUnknown, "", "windows"};
    for (const GameVariant &v : variants())
        if (matches(v, plan))
            plan.game = {engineId, v.gameId, v.description, v.language, v.platform};
    setIncomplete(plan, gathered);
    return {plan};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    ImportPlan more = plan;
    Gatherer gathered(more);
    gathered.gather(source);
    if (!gathered.added()) {
        message = plan.cabinet ? "not another of Star Wars Battlefront's CDs, or it's been added already"
                               : "not Star Wars Battlefront's first CD, which has to be added before the others";
        return false;
    }
    setIncomplete(more, gathered);
    plan = std::move(more);
    return true;
}

std::string missingParts(const stdfs::path &dir) {
    size_t missing = 0;
    std::string first;
    for (const DataFile &f : dataFiles()) {
        const std::string name = std::string(kDataFolder) + f.name;
        if (fs::findFile(dir, name))
            continue;
        if (missing++ == 0)
            first = name;
    }
    if (missing == 0)
        return {};
    return std::string(kName) + " needs all of its data files, and this copy lacks " +
           (missing == 1 ? first : std::to_string(missing) + " of them (" + first + " among them)") +
           ". They can be imported from its three CDs.";
}

Error verifyGameFiles(const std::string &gameId, const stdfs::path &dir) {
    static const std::vector<GameVariant> kByName = {{kGameId, "", "", "", {{kProgram, "", -1}, {kMissions, "", -1}}}};
    std::vector<FileCheck> checks = releaseChecks(variants(), kByName, gameId, dir);
    const bool known = !detectFromTable("", variants(), dir).empty();
    for (const DataFile &f : dataFiles()) {
        const std::string name = std::string(kDataFolder) + f.name;
        checks.push_back({name, known                                       ? sameAs(f)
                                : stdfs::path(f.name).extension() == ".def" ? FileTest()
                                                                            : testContainer});
    }
    return verifyFiles(dir, checks);
}

} // namespace reluva::zero::swbf
