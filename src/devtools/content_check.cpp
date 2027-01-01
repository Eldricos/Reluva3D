// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/content_check.h"

#include "common/config.h"
#include "common/content_capture.h"
#include "common/content_package.h"
#include "common/content_provenance.h"
#include "common/sha256.h"
#include "common/zip.h"
#include "engines/content_start.h"
#include "engines/registry.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>

namespace reluva::tool {

namespace {

Error writeText(const std::filesystem::path &path, const std::string &bytes) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), std::streamsize(bytes.size()));
    return out ? Error::success() : Error::fail("Can't write " + path.string());
}

// What `list` holds, a line each, at most `most` of them.
void printList(const char *what, const std::vector<std::string> &list, size_t most = 20) {
    std::printf("%s: %zu\n", what, list.size());
    for (size_t i = 0; i < list.size() && i < most; ++i)
        std::printf("  %s\n", list[i].c_str());
    if (list.size() > most)
        std::printf("  and %zu more\n", list.size() - most);
}

} // namespace

Error ContentCheck::open(const std::filesystem::path &scratch, const GameTarget &game, bool keep) {
    _scratch = scratch;
    _game = game;
    std::error_code ec;
    const std::filesystem::path data = _scratch / "data";
    if (keep) {
        if (!std::filesystem::exists(data / "reluva.ini"))
            return Error::fail("No content system kept in " + _scratch.string());
        if (Error err =
                _manager.open({data, data, data, data}, data / "reluva.ini", _game.target, _game.gameId, _game.path))
            return err;
        for (const ContentProfileInventoryEntry &entry : _manager.profiles()) {
            if (entry.profile.name == "Empty")
                _empty = entry.profile.profileId;
            else if (entry.profile.name == "Modded")
                _modded = entry.profile.profileId;
        }
        if (_empty.empty() || _modded.empty())
            return Error::fail("The content system kept in " + _scratch.string() + " lacks its profiles");
        return Error::success();
    }
    std::filesystem::remove_all(_scratch, ec);
    std::filesystem::create_directories(data, ec);
    Config config;
    if (Error err = config.load(data / "reluva.ini"))
        return err;
    config.set(_game.target, "engine", _game.engineId);
    config.set(_game.target, "gameid", _game.gameId);
    config.set(_game.target, "path", _game.path.string());
    if (Error err = config.save())
        return err;
    if (Error err =
            _manager.open({data, data, data, data}, data / "reluva.ini", _game.target, _game.gameId, _game.path))
        return err;
    if (Error err = _manager.createProfile("Empty", _empty))
        return err;
    return _manager.createProfile("Modded", _modded);
}

Error ContentCheck::addMod(const std::string &name, const std::map<std::string, std::string> &files, bool used) {
    for (const auto &[file, bytes] : files)
        if (Error err = writeText(modFolder(name) / file, bytes))
            return err;
    std::string id;
    if (Error err = _manager.addModFolder(_scratch / "mods" / name, id))
        return err;
    _ids[name] = id;
    return used ? _manager.setEnabled(_modded, id, true) : Error::success();
}

Error ContentCheck::addPackage(const std::string &name, const std::map<std::string, std::string> &files, bool used,
                               const ContentLayout *layout) {
    const auto package = _scratch / "packages" / (name + ".zip");
    if (Error err = writeText(package, storedZip(files)))
        return err;
    std::map<std::string, std::string> placed;
    if (layout) {
        ContentPackageInfo info;
        if (Error err = inspectContentPackage(package, {}, info))
            return err;
        const ContentLayoutCheck check = checkContentLayout(*layout, info.names);
        if (check.verdict != ContentLayoutVerdict::kAsIs)
            return Error::fail(name + "'s package isn't laid out as " + layout->game + "'s files are");
        if (Error err = placeContentPackage(*layout, check, {}, placed))
            return err;
    }
    std::string id;
    std::vector<std::string> warnings;
    if (Error err = _manager.importPackage(package, id, warnings, {}, layout ? &placed : nullptr))
        return err;
    _ids[name] = id;
    return used ? _manager.setEnabled(_modded, id, true) : Error::success();
}

Error ContentCheck::addPackageFile(const std::string &name, const std::filesystem::path &package, bool used,
                                   const ContentLayout &layout, const std::string &slot) {
    ContentPackageInfo info;
    if (Error err = inspectContentPackage(package, {}, info))
        return err;
    const ContentLayoutCheck check = checkContentLayout(layout, info.names);
    std::vector<ContentLayoutChoice> choices;
    // Of other ways to lay it out, the first.
    for (const ContentLayoutGroup &group : check.groups)
        choices.push_back({!check.alternatives || choices.empty(), group.slots < 0       ? std::string()
                                                                   : group.named.empty() ? slot
                                                                                         : group.named});
    std::map<std::string, std::string> placed;
    if (Error err = placeContentPackage(layout, check, choices, placed))
        return err;
    std::string id;
    std::vector<std::string> warnings;
    if (Error err = _manager.importPackage(package, id, warnings, {}, &placed))
        return err;
    _ids[name] = id;
    return used ? _manager.setEnabled(_modded, id, true) : Error::success();
}

Error ContentCheck::use(const std::string &name, bool used) {
    const auto it = _ids.find(name);
    if (it == _ids.end())
        return Error::fail("No mod added as " + name);
    return _manager.setEnabled(_modded, it->second, used);
}

Error ContentCheck::choose(const std::string &resource, const std::string &name) {
    const auto it = _ids.find(name);
    if (!name.empty() && it == _ids.end())
        return Error::fail("No mod added as " + name);
    return _manager.chooseResource(_modded, resource, name.empty() ? std::string() : it->second);
}

std::filesystem::path ContentCheck::modFolder(const std::string &name) const {
    const auto it = _ids.find(name);
    const RegisteredModObservation *mod = it == _ids.end() ? nullptr : _manager.findMod(it->second);
    return mod ? mod->record.folder : _scratch / "mods" / name;
}

Error ContentCheck::select(bool modded) {
    return _manager.select(modded ? _modded : _empty);
}

Error ContentCheck::shareFirst() {
    const char *file = std::getenv(kShareVariable);
    if (!file || !*file)
        return Error::success();
    ContentDedupReport report;
    if (Error err = _manager.shareIdenticalFiles(report))
        return err;
    std::ofstream out(std::filesystem::path(file), std::ios::binary | std::ios::app);
    out << _game.target << ": " << report.files << " files looked at, " << report.shared << " shared (" << report.bytes
        << " bytes), " << report.unsupported << " on a disk that can't share, " << report.problems.size()
        << " problems\n";
    for (const std::string &problem : report.problems)
        out << "  " << problem << "\n";
    return out ? Error::success() : Error::fail(std::string("Can't write ") + file);
}

Error ContentCheck::launch(const MetaEngine &meta, bool modded, GameTarget &out) {
    if (Error err = select(modded))
        return err;
    if (Error err = shareFirst())
        return err;
    ContentStart start;
    ContentStart::Step step = start.begin(_manager, meta, _game, _scratch / "saves");
    if (step == ContentStart::Step::kWarnings)
        step = start.acceptWarnings();
    if (step == ContentStart::Step::kCode)
        step = start.runCode(runCode);
    if (step != ContentStart::Step::kLaunch)
        return Error::fail("The profile didn't start: " + start.error());
    auto target = start.take();
    if (!target || !target->content)
        return Error::fail("The profile started without a session");
    out = std::move(*target);
    return Error::success();
}

Error ContentCheck::addAddOn(const MetaEngine &meta, const std::filesystem::path &from, bool expansion) {
    ImportPlan plan;
    for (const DetectedGame &game : detectGames(_game.path))
        if (game.engineId == _game.engineId && game.gameId == _game.gameId)
            plan.game = game;
    std::string message;
    if (plan.game.gameId.empty())
        return Error::fail("The game isn't found in " + _game.path.string());
    if (!meta.addToImport(plan, from, message))
        return Error::fail("Not an add-on of the game's: " + message);
    std::vector<OfficialLayerPlan> layers;
    if (Error err = meta.addOnLayers(_game, plan, expansion, layers))
        return err;
    return _manager.storeAddOnLayers(meta.contentGame(_game), layers);
}

Error ContentCheck::launchSafe(const MetaEngine &meta, GameTarget &out) {
    if (Error err = shareFirst())
        return err;
    ContentStart start;
    if (start.beginSafe(_manager, meta, _game, _scratch / "saves") != ContentStart::Step::kLaunch)
        return Error::fail("Safe mode didn't start: " + start.error());
    auto target = start.take();
    if (!target || target->content)
        return Error::fail("Safe mode started with a session");
    out = std::move(*target);
    return Error::success();
}

std::string storedZip(const std::map<std::string, std::string> &files) {
    std::string out;
    std::string directory;
    const auto put16 = [](std::string &to, uint32_t value) {
        to += char(value & 0xff);
        to += char((value >> 8) & 0xff);
    };
    const auto put32 = [&](std::string &to, uint32_t value) {
        put16(to, value & 0xffff);
        put16(to, value >> 16);
    };
    for (const auto &[name, bytes] : files) {
        const uint32_t crc = crc32(reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size());
        const auto offset = uint32_t(out.size());
        // The local header, then the central directory's: version 2.0,
        // no flags, stored, no time.
        put32(out, 0x04034b50);
        for (const uint32_t field : {20u, 0u, 0u, 0u, 0u})
            put16(out, field);
        put32(out, crc);
        put32(out, uint32_t(bytes.size()));
        put32(out, uint32_t(bytes.size()));
        put16(out, uint32_t(name.size()));
        put16(out, 0);
        out += name;
        out += bytes;
        put32(directory, 0x02014b50);
        for (const uint32_t field : {20u, 20u, 0u, 0u, 0u, 0u})
            put16(directory, field);
        put32(directory, crc);
        put32(directory, uint32_t(bytes.size()));
        put32(directory, uint32_t(bytes.size()));
        put16(directory, uint32_t(name.size()));
        for (const uint32_t field : {0u, 0u, 0u, 0u})
            put16(directory, field);
        put32(directory, 0);
        put32(directory, offset);
        directory += name;
    }
    const auto start = uint32_t(out.size());
    out += directory;
    put32(out, 0x06054b50);
    put16(out, 0);
    put16(out, 0);
    put16(out, uint32_t(files.size()));
    put16(out, uint32_t(files.size()));
    put32(out, uint32_t(directory.size()));
    put32(out, start);
    put16(out, 0);
    return out;
}

std::string stampPatch(const std::filesystem::path &file, uint32_t &address, uint8_t &after) {
    std::ifstream in(file, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const auto u32 = [&](size_t at) {
        uint32_t v = 0;
        for (int i = 3; i >= 0; --i)
            v = (v << 8) | uint8_t(bytes[at + size_t(i)]);
        return v;
    };
    if (bytes.size() < 0x40)
        return {};
    const uint32_t header = u32(0x3c);
    if (uint64_t(header) + 0x40 > bytes.size() || bytes.compare(header, 4, std::string("PE\0\0", 4)) != 0)
        return {};
    const uint8_t before = uint8_t(bytes[header + 8]);
    after = uint8_t(before ^ 0xff);
    address = u32(header + 0x34) + header + 8;
    char edit[64];
    std::snprintf(edit, sizeof edit, "%x %02x %02x\n", address, before, after);
    return "reluva-patch 1\nprogram " + digestBytes(bytes) + "\n" + edit;
}

std::string invertedBitmap(const std::string &bytes) {
    // BITMAPFILEHEADER: "BM", then at 10 where the pixels start.
    if (bytes.size() < 54 || bytes[0] != 'B' || bytes[1] != 'M')
        return bytes;
    const auto at = [&](size_t i) { return uint32_t(uint8_t(bytes[i])); };
    const uint32_t pixels = at(10) | at(11) << 8 | at(12) << 16 | at(13) << 24;
    std::string out = bytes;
    for (size_t i = pixels; i < out.size(); ++i)
        out[i] = char(~uint8_t(out[i]));
    return out;
}

std::string digestBytes(const std::string &bytes) {
    Sha256 hash;
    hash.update(bytes.data(), bytes.size());
    return hash.hexDigest();
}

FileDigests digestFiles(const std::filesystem::path &root) {
    FileDigests out;
    std::error_code ec;
    std::vector<char> chunk(1 << 20);
    for (auto it = std::filesystem::recursive_directory_iterator(root, ec);
         !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec))
            continue;
        std::ifstream in(it->path(), std::ios::binary);
        Sha256 hash;
        while (in.read(chunk.data(), std::streamsize(chunk.size())) || in.gcount() > 0)
            hash.update(chunk.data(), size_t(in.gcount()));
        out[it->path().lexically_relative(root).generic_string()] = hash.hexDigest();
    }
    return out;
}

int compareDigests(const FileDigests &before, const FileDigests &after, const std::string &what,
                   const std::set<std::string> &expected) {
    int found = 0;
    auto differs = [&](const char *how, const std::string &name) {
        if (expected.count(name))
            return;
        std::printf("  %s %s\n", how, name.c_str());
        ++found;
    };
    for (const auto &[name, digest] : before) {
        const auto it = after.find(name);
        if (it == after.end())
            differs("missing", name);
        else if (it->second != digest)
            differs("different", name);
    }
    for (const auto &[name, digest] : after)
        if (!before.count(name))
            differs("added", name);
    if (found)
        std::printf("%s: %d difference(s)\n", what.c_str(), found);
    else
        std::printf("%s: the same, %zu files\n", what.c_str(), after.size());
    return found;
}

int captureCheck(const MetaEngine &meta, const GameTarget &base, const std::filesystem::path &copy,
                 const std::filesystem::path &scratch) {
    const auto fail = [](const Error &err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    };
    const std::filesystem::path &release = base.path;
    const FileDigests releaseBefore = digestFiles(release);
    const FileDigests copyBefore = digestFiles(copy);
    std::printf("release: %zu files; the copy: %zu\n", releaseBefore.size(), copyBefore.size());
    ContentCheck check;
    if (Error err = check.open(scratch, base))
        return fail(err);
    ContentCaptureSurvey survey;
    const ContentCaptureRules rules{meta.officialFiles(base.gameId), meta.secretFiles(base.gameId)};
    if (Error err = check.manager().surveyInstall(copy, rules, survey))
        return fail(err);
    std::vector<std::string> kept;
    for (const auto &file : survey.kept)
        kept.push_back(file.name + " " + std::to_string(file.size) +
                       (file.replaces ? ", in place of the release's" : ""));
    std::printf("the same as the release's: %zu\n", survey.same);
    printList("kept", kept);
    printList("official, still missing", survey.missing);
    printList("the game's own programs, changed, left out", survey.programs);
    printList("the player's own (a CD key, their settings, saved games), left out", survey.secret);
    printList("written by the system in any folder, left out", survey.system);
    printList("the release's, not in the copy", survey.absent);
    int problems = 0;
    if (survey.kept.empty()) {
        std::printf("nothing to keep\n");
    } else {
        std::string id;
        if (Error err = check.manager().captureInstall(survey, "Changed copy (captured)", id))
            return fail(err);
        const RegisteredModObservation *mod = check.manager().findMod(id);
        const FileDigests captured = mod ? digestFiles(mod->record.folder) : FileDigests();
        for (const auto &file : survey.kept)
            if (!captured.count(file.name) || captured.at(file.name) != file.sha256) {
                std::printf("  not kept as it was: %s\n", file.name.c_str());
                ++problems;
            }
        // None of the player's own files, whatever its case, nor the system's.
        for (const auto &[name, digest] : captured)
            if (namedPlayersOwn(rules.secret, name) || writtenBySystem(name)) {
                std::printf("  the player's own file, or the system's, kept: %s\n", name.c_str());
                ++problems;
            }
        ContentProvenance provenance;
        if (Error err = check.manager().provenance(id, provenance))
            return fail(err);
        const bool recorded = provenance.capture && provenance.capture->files == survey.kept.size();
        std::printf("kept as a mod of %zu files, where they came from %s\n", captured.size() - 1,
                    recorded ? "recorded" : "not recorded");
        problems += recorded ? 0 : 1;
    }
    problems += compareDigests(releaseBefore, digestFiles(release), "the release after");
    problems += compareDigests(copyBefore, digestFiles(copy), "the copy after");
    std::printf("capture check: %d problem(s)\n", problems);
    return problems ? 1 : 0;
}

} // namespace reluva::tool
