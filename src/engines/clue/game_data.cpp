// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/clue/game_data.h"

#include "common/archive.h"
#include "common/content_names.h"
#include "common/fs.h"
#include "common/text.h"
#include "engines/clue/own_text.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <optional>

namespace reluva::clue {

namespace {

// The data's own folders, as Clue.exe names them.
const char *const kSubfolders[] = {"UI", "Resource", "Levels", "Sounds", "NSSounds", "Text", "Video"};

// The file a resource drive keeps each kind of resource in.
const char *kindExtension(char kind) {
    switch (kind) {
    case 'I':
        return ".res"; // images
    case 'A':
        return ".a"; // animations
    case 'O':
        return ".o"; // objects
    default:
        return nullptr;
    }
}

// The folders a game folder's files are in, its top first: an install's
// (Data/Classic/...), else the CD's in `language`.
std::vector<std::filesystem::path> dataFolders(const std::filesystem::path &gameDir, Language language) {
    std::vector<std::filesystem::path> roots;
    if (auto classic = fs::findDirectory(gameDir, "Data/Classic")) {
        roots.push_back(*classic);
    } else {
        // The CD: the language's own files first, then the shared ones.
        for (const char *name :
             {language == Language::kUK ? "Data/UK" : "Data/US", "Data/ClueSpecific", "Data/LangIndepend"})
            if (auto dir = fs::findDirectory(gameDir, name))
                roots.push_back(*dir);
    }
    std::vector<std::filesystem::path> folders{gameDir};
    for (const auto &root : roots) {
        folders.push_back(root);
        for (const char *sub : kSubfolders)
            if (auto dir = fs::findDirectory(root, sub))
                folders.push_back(*dir);
    }
    return folders;
}

} // namespace

Error GameData::open(const std::filesystem::path &gameDir, Language language,
                     const std::vector<ContentFolderLayer> &layers) {
    _language = language;
    _folders.clear();
    _files.clear();
    _drives.clear();
    _images.clear();
    _animations.clear();
    _objects.clear();
    std::vector<std::filesystem::path> release = dataFolders(gameDir, language);
    if (release.size() == 1)
        return Error::fail("No Data/Classic (an install) or Data/LangIndepend (the CD) in " + gameDir.string());
    // The first of a name wins: the highest layer's, then the release's.
    const auto add = [&](const std::filesystem::path &dir, const ContentFolderLayer *layer) {
        std::error_code ec;
        for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec))
                continue;
            if (layer) {
                const std::string key =
                    normalizeArchiveName(it->path().lexically_relative(layer->folder).generic_string());
                if (key.empty() || isContentManagementName(key) || contentDeletionHides(layer->hidden, key))
                    continue;
            }
            _files.emplace(fs::toLower(it->path().filename().string()), it->path());
        }
    };
    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer)
        for (const auto &dir : dataFolders(layer->folder, language)) {
            _folders.push_back(dir);
            add(dir, &*layer);
        }
    for (const auto &dir : release) {
        _folders.push_back(dir);
        add(dir, nullptr);
    }
    // A CD copy patched to 2.2 has the patch's dialogInfo.res beside
    // Clue.exe, which is the US game's text: Cluedo keeps its own. A
    // layer's is the layer's.
    const auto dialogs = _files.find("dialoginfo.res");
    if (language == Language::kUK && dialogs != _files.end() && dialogs->second.parent_path() == gameDir &&
        !fs::findDirectory(gameDir, "Data/Classic"))
        if (auto uk = fs::findDirectory(gameDir, "Data/UK"))
            if (auto own = fs::findFile(*uk, "dialogInfo.res"))
                dialogs->second = *own;
    _archive.reset();
    readOwnText();
    return Error::success();
}

Error GameData::open(std::shared_ptr<const Archive> files, Language language) {
    _language = language;
    _folders.clear();
    _files.clear();
    _drives.clear();
    _images.clear();
    _animations.clear();
    _objects.clear();
    if (!files)
        return Error::fail("no files");
    for (const std::string &name : files->list()) {
        // By name alone, as the game finds them, the first of a name winning.
        const std::string base = fs::toLower(std::filesystem::path(name).filename().string());
        _files.emplace(base, name);
    }
    _archive = std::move(files);
    readOwnText();
    return Error::success();
}

void GameData::readOwnText() {
    _own.clear();
    const std::filesystem::path *file = find(kOwnTextFile);
    if (!file)
        return;
    std::vector<uint8_t> bytes;
    if (_archive) {
        if (_archive->read(file->generic_string(), bytes))
            return;
    } else {
        std::ifstream in(*file, std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    // Each line its English and, after a tab, what's shown in its place.
    std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        const size_t tab = line.find('\t');
        if (tab != std::string_view::npos)
            _own[std::string(line.substr(0, tab))] = std::string(line.substr(tab + 1));
    }
}

std::string GameData::say(std::string_view english, const std::vector<std::string> &args) const {
    const auto it = _own.find(std::string(english));
    return text::withArgs(it == _own.end() ? english : std::string_view(it->second), args);
}

std::string GameData::sayLine(std::string_view line) const {
    if (_own.empty())
        return std::string(line);
    for (const OwnText &own : ownText()) {
        const auto it = _own.find(own.english);
        if (it == _own.end())
            continue;
        if (const auto args = argsOf(own.english, line))
            return text::withArgs(it->second, *args);
    }
    return std::string(line);
}

const std::filesystem::path *GameData::find(std::string_view fileName) const {
    auto it = _files.find(fs::toLower(fileName));
    return it == _files.end() ? nullptr : &it->second;
}

std::vector<std::filesystem::path> GameData::withExtension(std::string_view ext) const {
    std::vector<std::filesystem::path> out;
    const std::string want = fs::toLower(ext);
    for (const auto &[name, path] : _files)
        if (name.size() > want.size() && name.compare(name.size() - want.size(), want.size(), want) == 0)
            out.push_back(path);
    return out;
}

const DataDrive *GameData::drive(std::string_view driveName, char kind) const {
    const char *ext = kindExtension(kind);
    if (!ext)
        return nullptr;
    const std::string file = fs::toLower(driveName) + ext;
    auto it = _drives.find(file);
    if (it == _drives.end()) {
        std::unique_ptr<DataDrive> d;
        if (const auto *path = find(file)) {
            d = std::make_unique<DataDrive>();
            Error err;
            if (_archive) {
                std::vector<uint8_t> raw;
                std::vector<uint8_t> bytes;
                err = _archive->read(path->generic_string(), raw);
                if (!err)
                    err = unpack(raw, bytes);
                if (!err)
                    err = d->load(std::move(bytes));
            } else {
                err = d->open(*path);
            }
            if (err) {
                _lastError = err.message;
                d.reset();
            }
        } else {
            _lastError = "no " + file;
        }
        it = _drives.emplace(file, std::move(d)).first;
    }
    return it->second.get();
}

const Image *GameData::image(std::string_view fullName) const {
    const std::string key = fs::toLower(fullName);
    auto it = _images.find(key);
    if (it != _images.end())
        return it->second.get();
    std::unique_ptr<Image> img;
    ResourceName n;
    if (!splitResourceName(fullName, n)) {
        _lastError = "not a resource name: " + std::string(fullName);
    } else if (const DataDrive *d = drive(n.drive, 'I')) {
        if (const DataDrive::Entry *e = d->find(n.name)) {
            img = std::make_unique<Image>();
            if (Error err = decodeImage(d->read(*e), *img)) {
                _lastError = std::string(fullName) + ": " + err.message;
                img.reset();
            }
        } else {
            _lastError = "no " + n.name + " in " + n.drive + ".res";
        }
    }
    return _images.emplace(key, std::move(img)).first->second.get();
}

const Animation *GameData::animation(std::string_view fullName) const {
    const std::string key = fs::toLower(fullName);
    auto it = _animations.find(key);
    if (it != _animations.end())
        return it->second.get();
    std::unique_ptr<Animation> anim;
    ResourceName n;
    if (!splitResourceName(fullName, n)) {
        _lastError = "not a resource name: " + std::string(fullName);
    } else if (const DataDrive *d = drive(n.drive, 'A')) {
        if (const DataDrive::Entry *e = d->find(n.name)) {
            anim = std::make_unique<Animation>();
            if (Error err = parseAnimation(d->read(*e), *anim)) {
                _lastError = std::string(fullName) + ": " + err.message;
                anim.reset();
            }
        } else {
            _lastError = "no " + n.name + " in " + n.drive + ".a";
        }
    }
    return _animations.emplace(key, std::move(anim)).first->second.get();
}

const ObjectDef *GameData::object(std::string_view fullName) const {
    const std::string key = fs::toLower(fullName);
    auto it = _objects.find(key);
    if (it != _objects.end())
        return it->second.get();
    std::unique_ptr<ObjectDef> obj;
    ResourceName n;
    if (!splitResourceName(fullName, n)) {
        _lastError = "not a resource name: " + std::string(fullName);
    } else if (const DataDrive *d = drive(n.drive, 'O')) {
        if (const DataDrive::Entry *e = d->find(n.name)) {
            obj = std::make_unique<ObjectDef>();
            if (Error err = parseObject(d->read(*e), *obj)) {
                _lastError = std::string(fullName) + ": " + err.message;
                obj.reset();
            }
        } else {
            _lastError = "no " + n.name + " in " + n.drive + ".o";
        }
    }
    return _objects.emplace(key, std::move(obj)).first->second.get();
}

} // namespace reluva::clue
