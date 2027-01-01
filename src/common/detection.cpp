// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/detection.h"
#include "common/fs.h"
#include "common/md5.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <map>
#include <optional>
#include <set>

namespace reluva {

namespace {

// A file to add to a plan, by its path in the folder or on the disc it's from.
struct FoundForImport {
    std::string relative;
    ImportPlan::File file;
};

// Whether `relative` is in a folder directly in the source named in `skip`.
bool inSkippedFolder(const std::string &relative, const std::vector<std::string> &skip) {
    const size_t slash = relative.find('/');
    return slash != std::string::npos && std::any_of(skip.begin(), skip.end(), [&](const std::string &name) {
               return fs::toLower(name) == fs::toLower(relative.substr(0, slash));
           });
}

// Adds what was found at `to`, in name order, as addFolderToImport says.
size_t addToPlan(ImportPlan &plan, std::vector<FoundForImport> found, const std::string &to) {
    // The plan's folders and files by their lower-case paths, as it spells them.
    std::map<std::string, std::string> folders;
    std::set<std::string> files;
    for (const ImportPlan::File &f : plan.files) {
        files.insert(fs::toLower(f.to));
        for (size_t slash = f.to.find('/'); slash != std::string::npos; slash = f.to.find('/', slash + 1))
            folders.emplace(fs::toLower(f.to.substr(0, slash)), f.to.substr(0, slash));
    }
    std::stable_sort(found.begin(), found.end(), [](const FoundForImport &a, const FoundForImport &b) {
        return fs::windowsNameLess(a.relative, b.relative);
    });
    size_t added = 0;
    for (FoundForImport &f : found) {
        // The path in the import, one part at a time, each folder as the plan spells it.
        std::string out;
        std::string whole = to.empty() ? f.relative : to + "/" + f.relative;
        size_t start = 0;
        for (size_t slash = whole.find('/'); slash != std::string::npos; slash = whole.find('/', start)) {
            const std::string folder = out + (out.empty() ? "" : "/") + whole.substr(start, slash - start);
            const auto spelt = folders.emplace(fs::toLower(folder), folder).first->second;
            out = spelt;
            start = slash + 1;
        }
        out += (out.empty() ? "" : "/") + std::string(fs::withoutIsoVersion(whole.substr(start)));
        if (!files.insert(fs::toLower(out)).second)
            continue;
        f.file.to = out;
        plan.files.push_back(std::move(f.file));
        added++;
    }
    return added;
}

} // namespace

size_t addFolderToImport(ImportPlan &plan, const std::filesystem::path &from, const std::string &to,
                         const std::vector<std::string> &skip,
                         const std::function<bool(const std::string &relative)> &take) {
    std::vector<FoundForImport> found;
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(from, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string rel = it->path().lexically_relative(from).generic_string();
        if (it->is_directory(ec)) {
            if (it.depth() == 0 && inSkippedFolder(rel + "/", skip))
                it.disable_recursion_pending();
            continue;
        }
        if (it->is_regular_file(ec) && (!take || take(rel))) {
            std::error_code sizeError;
            const uint64_t size = std::filesystem::file_size(it->path(), sizeError);
            found.push_back({rel, {it->path(), {}, sizeError ? 0 : size}});
        }
    }
    return addToPlan(plan, std::move(found), to);
}

size_t addImageToImport(ImportPlan &plan, const IsoImage &from, const std::string &to,
                        const std::vector<std::string> &skip,
                        const std::function<bool(const std::string &relative)> &take) {
    std::vector<FoundForImport> found;
    for (const IsoFile &f : from.files()) {
        if (inSkippedFolder(f.path, skip) || (take && !take(f.path)))
            continue;
        ImportPlan::File file{from.track().file, {}, f.size};
        file.disc = from.track();
        file.discSector = f.sector;
        found.push_back({f.path, std::move(file)});
    }
    return addToPlan(plan, std::move(found), to);
}

FileLookup importLookup(const ImportPlan &plan) {
    std::map<std::string, ImportPlan::File> files;
    for (const ImportPlan::File &f : plan.files)
        if (!f.packed && !f.cabinetFile && !f.audioTrack && !f.archiveFile)
            files.insert_or_assign(fs::toLower(f.to), f);
    return [files = std::move(files)](const std::string &name) -> std::optional<FoundFile> {
        const auto it = files.find(fs::toLower(name));
        if (it == files.end())
            return std::nullopt;
        return FoundFile{it->second.size, [file = it->second]() -> std::optional<std::string> {
                             Md5 md5;
                             if (file.contents) {
                                 md5.update(file.contents->data(),
                                            size_t(std::min<uint64_t>(file.contents->size(), kDetectionHashBytes)));
                                 return md5.hexDigest();
                             }
                             if (!file.disc)
                                 return fs::md5File(file.from, kDetectionHashBytes);
                             IsoTrackReader reader;
                             std::vector<uint8_t> start(size_t(std::min<uint64_t>(file.size, kDetectionHashBytes)));
                             if (reader.open(*file.disc) || reader.read(file.discSector, 0, start.data(), start.size()))
                                 return std::nullopt;
                             md5.update(start.data(), start.size());
                             return md5.hexDigest();
                         }};
    };
}

std::vector<size_t> importLanguageChoices(const std::vector<ImportPlan> &plans) {
    if (plans.empty() || plans.front().game.language.empty())
        return {};
    const DetectedGame &first = plans.front().game;
    std::set<std::string> seen;
    std::vector<size_t> choices;
    for (size_t index = 0; index < plans.size(); ++index) {
        const DetectedGame &game = plans[index].game;
        const bool sameGame =
            game.gameId == first.gameId ||
            (!plans.front().languageGroup.empty() && plans[index].languageGroup == plans.front().languageGroup);
        if (game.engineId == first.engineId && sameGame && game.platform == first.platform && !game.language.empty() &&
            seen.insert(game.language).second)
            choices.push_back(index);
    }
    return choices.size() > 1 ? choices : std::vector<size_t>{};
}

FileLookup folderLookup(const std::filesystem::path &dir) {
    return [dir](const std::string &name) -> std::optional<FoundFile> {
        const auto path = fs::findFile(dir, name);
        if (!path)
            return std::nullopt;
        std::error_code ec;
        const auto size = std::filesystem::file_size(*path, ec);
        if (ec)
            return std::nullopt;
        return FoundFile{size, [p = *path] { return fs::md5File(p, kDetectionHashBytes); }};
    };
}

std::vector<DetectedGame> detectFromTable(const std::string &engineId, const std::vector<GameVariant> &table,
                                          const std::filesystem::path &dir) {
    return detectFromTable(engineId, table, folderLookup(dir));
}

std::vector<DetectedGame> detectFromTable(const std::string &engineId, const std::vector<GameVariant> &table,
                                          const FileLookup &files) {
    // Many variants share files, so cache per-file results.
    std::map<std::string, std::optional<FoundFile>> found;
    std::map<std::string, std::optional<std::string>> hashes;
    auto locate = [&](const std::string &name) -> const std::optional<FoundFile> & {
        auto it = found.find(name);
        if (it == found.end())
            it = found.emplace(name, files(name)).first;
        return it->second;
    };

    std::vector<DetectedGame> results;
    for (const GameVariant &variant : table) {
        bool matches = !variant.files.empty();
        for (const FileSignature &sig : variant.files) {
            const auto &file = locate(sig.name);
            if (!file || (sig.size >= 0 && static_cast<int64_t>(file->size) != sig.size)) {
                matches = false;
                break;
            }
            if (!sig.md5.empty()) {
                auto it = hashes.find(sig.name);
                if (it == hashes.end())
                    it = hashes.emplace(sig.name, file->md5()).first;
                if (!it->second || *it->second != sig.md5) {
                    matches = false;
                    break;
                }
            }
        }
        if (matches)
            results.push_back({engineId, variant.gameId, variant.description, variant.language, variant.platform});
    }
    return results;
}

namespace {

// A plan's name for a file, from a disc's or an installer's listing, must
// stay inside the folder it's written to.
bool insideFolder(const std::string &relative) {
    const std::filesystem::path path(relative);
    if (relative.empty() || path.is_absolute() || path.has_root_name() || path.has_root_directory())
        return false;
    for (const auto &part : path)
        if (part == "..")
            return false;
    return true;
}

// Where a file of the plan goes, under the folder. An installer
// archive's names are UTF-8.
std::filesystem::path relativePath(const ImportPlan::File &f) {
    return f.archiveFile ? std::filesystem::path(std::u8string(f.to.begin(), f.to.end())) : std::filesystem::path(f.to);
}

// Writes one file of the plan to `part`; false from `progress` cancels.
Error writePart(const ImportPlan &plan, const ImportPlan::File &f, const std::filesystem::path &part,
                std::vector<char> &buffer, uint64_t &done, uint64_t total,
                const std::function<bool(uint64_t done, uint64_t total)> &progress) {
    const auto cancelled = [&] { return progress && !progress(done, total); };
    if (f.audioTrack) {
        bool stopped = false;
        const auto result = writeCueTrackWav(*f.audioTrack, part, [&](uint64_t written) {
            stopped = progress && !progress(done + written, total);
            return !stopped;
        });
        if (stopped)
            return Error::fail("Import cancelled");
        if (result)
            return result;
        done += f.size;
        return Error::success();
    }
    if (f.contents || f.packed || f.cabinetFile || f.archiveFile) {
        // Out of an installer or a cabinet: unpacked whole, then written.
        std::vector<uint8_t> bytes;
        if (f.contents)
            bytes = *f.contents;
        else if (Error err = f.packed        ? extractWiseStream(f.from, *f.packed, bytes)
                             : f.archiveFile ? extractInstallShieldZFile(f.from, *f.archiveFile, bytes)
                             : plan.cabinet  ? extractInstallShieldFile(*plan.cabinet, *f.cabinetFile, bytes)
                                             : Error::fail("No cabinet for " + f.to))
            return err;
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size())))
            return Error::fail("Couldn't write " + part.string() + " (is the disk full?)");
        out.close();
        if (!out)
            return Error::fail("Couldn't write " + part.string() + " (is the disk full?)");
        done += f.size;
        return cancelled() ? Error::fail("Import cancelled") : Error::success();
    }
    if (f.disc) {
        IsoTrackReader in;
        if (Error err = in.open(*f.disc))
            return err;
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out)
            return Error::fail("Couldn't write " + part.string());
        for (uint64_t at = 0; at < f.size;) {
            const size_t n = size_t(std::min<uint64_t>(buffer.size(), f.size - at));
            if (Error err = in.read(f.discSector, at, buffer.data(), n))
                return err;
            if (!out.write(buffer.data(), std::streamsize(n)))
                return Error::fail("Couldn't write " + part.string() + " (is the disk full?)");
            at += n;
            done += n;
            if (cancelled())
                return Error::fail("Import cancelled");
        }
        out.close();
        return out ? Error::success() : Error::fail("Couldn't write " + part.string() + " (is the disk full?)");
    }
    std::ifstream in(f.from, std::ios::binary);
    if (!in)
        return Error::fail("Couldn't read " + f.from.string());
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    if (!out)
        return Error::fail("Couldn't write " + part.string());
    while (in) {
        in.read(buffer.data(), std::streamsize(buffer.size()));
        const std::streamsize n = in.gcount();
        if (n <= 0)
            break;
        out.write(buffer.data(), n);
        if (!out)
            return Error::fail("Couldn't write " + part.string() + " (is the disk full?)");
        done += uint64_t(n);
        if (cancelled())
            return Error::fail("Import cancelled");
    }
    if (in.bad())
        return Error::fail("Couldn't read all of " + f.from.string());
    out.close();
    return out ? Error::success() : Error::fail("Couldn't write " + part.string() + " (is the disk full?)");
}

} // namespace

Error runImport(const ImportPlan &plan, const std::filesystem::path &dest,
                const std::function<bool(uint64_t done, uint64_t total)> &progress) {
    namespace fs = std::filesystem;
    for (const ImportPlan::File &f : plan.files)
        if (!insideFolder(f.to))
            return Error::fail("The game's files name a place outside the folder: " + f.to);
    const uint64_t total = plan.totalBytes();
    uint64_t done = 0;
    std::vector<char> buffer(1 << 20);
    // A patch writes over the game's own files: each is kept here until
    // the whole run has worked, so a failure or a cancel puts them back.
    const auto kept =
        dest / (".reluva-replaced-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::vector<fs::path> written;
    std::vector<std::pair<fs::path, fs::path>> replaced; // (the file, its original in `kept`)
    const auto undo = [&](Error err) {
        std::error_code ec;
        for (const auto &file : written)
            fs::remove(file, ec);
        bool restored = true;
        for (auto it = replaced.rbegin(); it != replaced.rend(); ++it) {
            fs::rename(it->second, it->first, ec);
            restored = restored && !ec;
        }
        if (restored)
            fs::remove_all(kept, ec);
        else
            err.message += "; the replaced files are kept in " + kept.string();
        return err;
    };
    for (const ImportPlan::File &f : plan.files) {
        const fs::path to = dest / relativePath(f);
        std::error_code ec;
        fs::create_directories(to.parent_path(), ec);
        if (ec)
            return undo(Error::fail("Couldn't make " + to.parent_path().string() + ": " + ec.message()));
        fs::path part = to;
        part += ".part";
        Error err;
        try {
            err = writePart(plan, f, part, buffer, done, total, progress);
        } catch (const std::exception &e) { // no memory for what a damaged archive says is in it
            err = Error::fail("Couldn't unpack " + f.to + ": " + e.what());
        }
        if (err) {
            fs::remove(part, ec);
            return undo(err);
        }
        const auto status = fs::symlink_status(to, ec);
        const bool ours = std::find(written.begin(), written.end(), to) != written.end();
        if (fs::exists(status) && !ours) {
            if (status.type() != fs::file_type::regular) {
                fs::remove(part, ec);
                return undo(Error::fail(to.string() + " isn't a file; left as it is"));
            }
            const auto original = kept / relativePath(f);
            fs::create_directories(original.parent_path(), ec);
            if (!ec)
                fs::rename(to, original, ec);
            if (ec) {
                fs::remove(part, ec);
                return undo(Error::fail("Couldn't set " + to.string() + " aside: " + ec.message()));
            }
            replaced.emplace_back(to, original);
        }
        fs::rename(part, to, ec);
        if (ec) {
            const auto message = ec.message();
            fs::remove(part, ec);
            return undo(Error::fail("Couldn't write " + to.string() + ": " + message));
        }
        if (!ours)
            written.push_back(to);
    }
    std::error_code ec;
    fs::remove_all(kept, ec);
    if (progress)
        progress(total, total);
    return Error::success();
}

} // namespace reluva
