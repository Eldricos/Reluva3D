// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/packed_game.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/zip.h"
#include "engines/tilepuzzle/audio/sounds.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/pack.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

// The largest file a game can use is a recording of this size. An archive
// from anyone could hold far more than it's large itself.
constexpr uint64_t kLargestFile = uint64_t(64) << 20;
constexpr uint64_t kMostBytes = uint64_t(1) << 30;
constexpr const char *kIconFile = "icon.png";

Error withName(const std::string &file, const std::string &why) {
    return Error::fail(file + ": " + why);
}

// The files the game uses, but for its own sounds, each once: those it can't
// be played without first. Of stories that haven't been read, not the pictures.
std::vector<std::string> usedFiles(const Pack &pack) {
    std::vector<std::string> files;
    std::set<std::string> seen{"", kNoMusic};
    const auto use = [&](const std::string &file) {
        if (seen.insert(fs::toLower(file)).second)
            files.push_back(file);
    };
    use(kPackFile);
    for (const Pack::Entry &e : pack.levels)
        use(e.file);
    use(pack.hub.file);
    use(kTilesFile);
    use(kIconFile);
    for (const Tale *tale : pack.tales()) {
        use(tale->file);
        for (const StoryPage &page : tale->story.pages)
            use(page.picture);
        use(tale->story.music);
    }
    use(pack.music);
    use(pack.hub.music);
    for (const Pack::Chapter &c : pack.chapters)
        use(c.music);
    for (const Pack::Entry &e : pack.levels)
        use(e.music);
    return files;
}

// Counts the files of a game against what one may come to.
class Room {
public:
    Error take(const std::string &file, uint64_t size) {
        if (size > kLargestFile)
            return withName(file, "it's too large: " + std::to_string(kLargestFile >> 20) + " MB at most");
        _left -= std::min(_left, size);
        return _left > 0 ? Error::success()
                         : Error::fail("the game is too large: " + std::to_string(kMostBytes >> 20) + " MB at most");
    }

private:
    uint64_t _left = kMostBytes;
};

} // namespace

Error packGame(const std::filesystem::path &folder, const std::filesystem::path &file) {
    Pack pack;
    if (Error err = Pack::load(folder, pack))
        return err;
    std::vector<std::string> files = usedFiles(pack);
    const std::filesystem::path sounds = pathOf(folder, kSoundsFolder);
    std::error_code ec;
    for (std::filesystem::directory_iterator at(sounds, ec), end; !ec && at != end; at.increment(ec)) {
        const std::string name = std::string(kSoundsFolder) + "/" + fs::toUtf8(at->path().filename());
        if (Sounds::isOwn(name))
            files.push_back(name);
    }
    // Whatever fails, a file that's there stays as it is.
    std::filesystem::path part = file;
    part += ".part";
    const auto write = [&] {
        ZipWriter zip;
        if (Error err = zip.open(part))
            return err;
        Room room;
        for (const std::string &name : files) {
            if (!isThere(folder, name))
                continue;
            std::vector<uint8_t> data;
            if (Error err = readGameFile(pathOf(folder, name), kLargestFile, data))
                return withName(name, err.message);
            if (Error err = room.take(name, data.size()))
                return err;
            if (Error err = zip.add(name, data))
                return err;
        }
        return zip.finish();
    };
    Error err = write();
    if (!err) {
        std::filesystem::rename(part, file, ec);
        if (!ec)
            return err;
        err = Error::fail(fs::toUtf8(file.filename()) + " can't be written: " + ec.message());
    }
    std::filesystem::remove(part, ec);
    return err;
}

Error unpackGame(const std::filesystem::path &file, const std::filesystem::path &folder) {
    ZipArchive zip;
    if (zip.open(file))
        return Error::fail(fs::toUtf8(file.filename()) + " isn't a game packed into a file, or it's damaged");
    // Packing a folder by other means often puts the folder itself in front of its files' names.
    const ZipArchive::Entry *list = zip.entry(kPackFile);
    for (const ZipArchive::Entry &e : zip.entries()) {
        if (!list && normalizeArchiveName(e.name).ends_with(std::string("/") + kPackFile))
            list = &e;
    }
    if (!list)
        return Error::fail("there's no game in " + fs::toUtf8(file.filename()));
    std::string front = normalizeArchiveName(list->name);
    front.resize(front.size() - std::string_view(kPackFile).size());

    Room room;
    std::set<std::string> taken;
    const auto take = [&](const std::string &name) {
        const ZipArchive::Entry *entry = zip.entry(front + name);
        if (!entry || !taken.insert(fs::toLower(name)).second)
            return Error::success();
        if (Error err = room.take(name, entry->size))
            return err;
        std::vector<uint8_t> data;
        if (zip.read(*entry, data))
            return withName(name, "it's damaged");
        const std::filesystem::path to = folder / fs::fromUtf8(name);
        std::error_code ec;
        std::filesystem::create_directories(to.parent_path(), ec);
        return writeFile(to, data) ? Error::success() : withName(name, "it can't be written");
    };
    if (Error err = take(kPackFile))
        return err;
    // Only names a game's files can have get written, and so none outside the folder.
    Pack pack;
    if (Error err = Pack::loadList(folder, pack))
        return err;
    for (const std::string &name : usedFiles(pack))
        if (Error err = take(name))
            return err;
    if (Error err = Pack::load(folder, pack))
        return err;
    for (const std::string &name : usedFiles(pack)) // with the stories' pictures
        if (Error err = take(name))
            return err;
    for (const ZipArchive::Entry &e : zip.entries()) {
        std::string name = normalizeArchiveName(e.name);
        if (!name.starts_with(front))
            continue;
        name = name.substr(front.size());
        if (staysInFolder(name) && Sounds::isOwn(name))
            if (Error err = take(name))
                return err;
    }
    return Error::success();
}

} // namespace reluva::tilepuzzle
