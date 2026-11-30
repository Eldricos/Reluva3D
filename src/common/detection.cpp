// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/detection.h"
#include "common/fs.h"

#include <fstream>
#include <map>
#include <optional>
#include <set>

namespace reluva {

std::vector<size_t> importLanguageChoices(const std::vector<ImportPlan> &plans) {
    if (plans.empty() || plans.front().game.language.empty())
        return {};
    const DetectedGame &first = plans.front().game;
    std::set<std::string> seen;
    std::vector<size_t> choices;
    for (size_t index = 0; index < plans.size(); ++index) {
        const DetectedGame &game = plans[index].game;
        if (game.engineId == first.engineId && game.gameId == first.gameId && game.platform == first.platform &&
            !game.language.empty() && seen.insert(game.language).second)
            choices.push_back(index);
    }
    return choices.size() > 1 ? choices : std::vector<size_t>{};
}

std::vector<DetectedGame> detectFromTable(const std::string &engineId, const std::vector<GameVariant> &table,
                                          const std::filesystem::path &dir) {
    // Many variants share files, so cache per-file results.
    std::map<std::string, std::optional<std::filesystem::path>> found;
    std::map<std::string, std::optional<std::string>> hashes;

    auto locate = [&](const std::string &name) -> const std::optional<std::filesystem::path> & {
        auto it = found.find(name);
        if (it == found.end())
            it = found.emplace(name, fs::findFile(dir, name)).first;
        return it->second;
    };

    std::vector<DetectedGame> results;
    for (const GameVariant &variant : table) {
        bool matches = !variant.files.empty();
        for (const FileSignature &sig : variant.files) {
            const auto &path = locate(sig.name);
            if (!path) {
                matches = false;
                break;
            }
            if (sig.size >= 0) {
                std::error_code ec;
                auto size = std::filesystem::file_size(*path, ec);
                if (ec || static_cast<int64_t>(size) != sig.size) {
                    matches = false;
                    break;
                }
            }
            if (!sig.md5.empty()) {
                auto key = path->string();
                auto it = hashes.find(key);
                if (it == hashes.end())
                    it = hashes.emplace(key, fs::md5File(*path, kDetectionHashBytes)).first;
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

Error runImport(const ImportPlan &plan, const std::filesystem::path &dest,
                const std::function<bool(uint64_t done, uint64_t total)> &progress) {
    const uint64_t total = plan.totalBytes();
    uint64_t done = 0;
    std::vector<char> buffer(1 << 20);
    for (const ImportPlan::File &f : plan.files) {
        const auto relative = f.archiveFile ? std::filesystem::path(std::u8string(f.to.begin(), f.to.end()))
                                            : std::filesystem::path(f.to);
        const auto to = dest / relative;
        std::error_code ec;
        std::filesystem::create_directories(to.parent_path(), ec);
        if (ec)
            return Error::fail("Couldn't make " + to.parent_path().string() + ": " + ec.message());
        std::filesystem::path part = to;
        part += ".part";
        if (f.cdTrack) {
            Error result;
            bool cancelled = false;
            const auto report = [&](uint64_t written) {
                cancelled = progress && !progress(done + written, total);
                return !cancelled;
            };
            if (f.cdFile) {
                std::ofstream out(part, std::ios::binary | std::ios::trunc);
                uint64_t written = 0;
                result = readIsoFile(*f.cdTrack, *f.cdFile, f.cdFile->size, [&](std::span<const uint8_t> bytes) {
                    out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
                    written += bytes.size();
                    return out && report(written);
                });
                out.close();
                if (!out && !cancelled)
                    result = Error::fail("Couldn't write " + part.string());
            } else {
                result = writeCueTrackWav(*f.cdTrack, part, report);
            }
            if (result || cancelled) {
                std::filesystem::remove(part, ec);
                return cancelled ? Error::fail("Import cancelled") : result;
            }
            done += f.size;
        } else if (f.packed || f.cabinetFile || f.archiveFile) {
            // Out of an installer or a cabinet: unpacked whole, then written.
            std::vector<uint8_t> bytes;
            if (Error err = f.packed        ? extractWiseStream(f.from, *f.packed, bytes)
                            : f.archiveFile ? extractInstallShieldZFile(f.from, *f.archiveFile, bytes)
                            : plan.cabinet  ? extractInstallShieldFile(*plan.cabinet, *f.cabinetFile, bytes)
                                            : Error::fail("No cabinet for " + f.to))
                return err;
            std::ofstream out(part, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
            out.close();
            if (!out) {
                std::filesystem::remove(part, ec);
                return Error::fail("Couldn't write " + part.string() + " (is the disk full?)");
            }
            done += f.size;
            if (progress && !progress(done, total)) {
                std::filesystem::remove(part, ec);
                return Error::fail("Import cancelled");
            }
        } else {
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
                if (progress && !progress(done, total)) {
                    out.close();
                    std::filesystem::remove(part, ec);
                    return Error::fail("Import cancelled");
                }
            }
            if (in.bad())
                return Error::fail("Couldn't read all of " + f.from.string());
        }
        std::filesystem::rename(part, to, ec);
        if (ec)
            return Error::fail("Couldn't write " + to.string() + ": " + ec.message());
    }
    if (progress)
        progress(total, total);
    return Error::success();
}

} // namespace reluva
