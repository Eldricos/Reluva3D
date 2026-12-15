// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/content_check.h"

#include "common/config.h"
#include "common/content_package.h"
#include "common/sha256.h"
#include "common/zip.h"
#include "engines/content_start.h"

#include <cstdio>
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

} // namespace

Error ContentCheck::open(const std::filesystem::path &scratch, const GameTarget &game) {
    _scratch = scratch;
    _game = game;
    std::error_code ec;
    std::filesystem::remove_all(_scratch, ec);
    const std::filesystem::path data = _scratch / "data";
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

Error ContentCheck::launch(const MetaEngine &meta, bool modded, GameTarget &out) {
    if (Error err = select(modded))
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

Error ContentCheck::launchSafe(const MetaEngine &meta, GameTarget &out) {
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
    auto report = [&](const char *how, const std::string &name) {
        if (expected.count(name))
            return;
        std::printf("  %s %s\n", how, name.c_str());
        ++found;
    };
    for (const auto &[name, digest] : before) {
        const auto it = after.find(name);
        if (it == after.end())
            report("missing", name);
        else if (it->second != digest)
            report("different", name);
    }
    for (const auto &[name, digest] : after)
        if (!before.count(name))
            report("added", name);
    if (found)
        std::printf("%s: %d difference(s)\n", what.c_str(), found);
    else
        std::printf("%s: the same, %zu files\n", what.c_str(), after.size());
    return found;
}

} // namespace reluva::tool
