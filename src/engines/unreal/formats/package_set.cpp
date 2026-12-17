// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/formats/package_set.h"

#include "common/fs.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <optional>

namespace reluva::unreal {

namespace {

std::string trim(std::string_view s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string_view::npos)
        return {};
    const size_t b = s.find_last_not_of(" \t\r\n");
    return std::string(s.substr(a, b - a + 1));
}

// The folder a search path names, relative to the System folder, found
// ignoring case ("..\\Textures" -> <game>/Textures).
std::optional<std::filesystem::path> resolveFolder(const std::filesystem::path &systemDir, std::string folder) {
    std::replace(folder.begin(), folder.end(), '\\', '/');
    std::filesystem::path current = systemDir;
    size_t start = 0;
    while (start <= folder.size()) {
        size_t slash = folder.find('/', start);
        if (slash == std::string::npos)
            slash = folder.size();
        const std::string part = folder.substr(start, slash - start);
        if (part == "..")
            current = current.parent_path();
        else if (!part.empty() && part != ".") {
            auto found = fs::findDirectory(current, part);
            if (!found)
                return std::nullopt;
            current = *found;
        }
        start = slash + 1;
    }
    return current;
}

} // namespace

std::optional<std::string> searchFolderFromTop(std::string folder) {
    std::replace(folder.begin(), folder.end(), '\\', '/');
    std::vector<std::string> parts{"System"};
    size_t start = 0;
    while (start <= folder.size()) {
        size_t slash = folder.find('/', start);
        if (slash == std::string::npos)
            slash = folder.size();
        const std::string part = folder.substr(start, slash - start);
        if (part == "..") {
            if (parts.empty())
                return std::nullopt;
            parts.pop_back();
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        start = slash + 1;
    }
    std::string out;
    for (const std::string &part : parts)
        out += (out.empty() ? "" : "/") + part;
    return out;
}

std::vector<std::string> defaultSearchPaths() {
    return {"*.u", "../Maps/*.unr", "../Textures/*.utx", "../Sounds/*.uax", "../Music/*.umx"};
}

std::vector<std::string> parseSearchPaths(std::string_view ini) {
    std::vector<std::string> out;
    bool inSection = false;
    size_t start = 0;
    while (start < ini.size()) {
        size_t nl = ini.find('\n', start);
        if (nl == std::string_view::npos)
            nl = ini.size();
        const std::string line = trim(ini.substr(start, nl - start));
        start = nl + 1;
        if (line.empty() || line[0] == ';')
            continue;
        if (line.front() == '[') {
            inSection = fs::toLower(line) == "[core.system]";
            continue;
        }
        const size_t eq = line.find('=');
        if (!inSection || eq == std::string::npos)
            continue;
        if (fs::toLower(trim(std::string_view(line).substr(0, eq))) == "paths")
            out.push_back(trim(std::string_view(line).substr(eq + 1)));
    }
    return out;
}

std::string iniValue(std::string_view ini, std::string_view section, std::string_view key) {
    const std::string wantSection = "[" + fs::toLower(section) + "]";
    const std::string wantKey = fs::toLower(key);
    bool inSection = false;
    size_t start = 0;
    while (start < ini.size()) {
        size_t nl = ini.find('\n', start);
        if (nl == std::string_view::npos)
            nl = ini.size();
        const std::string line = trim(ini.substr(start, nl - start));
        start = nl + 1;
        if (line.empty() || line[0] == ';')
            continue;
        if (line.front() == '[') {
            inSection = fs::toLower(line) == wantSection;
            continue;
        }
        const size_t eq = line.find('=');
        if (inSection && eq != std::string::npos && fs::toLower(trim(std::string_view(line).substr(0, eq))) == wantKey)
            return trim(std::string_view(line).substr(eq + 1));
    }
    return {};
}

Error PackageSet::open(const std::filesystem::path &gameDir, std::string_view iniName,
                       std::vector<std::string> *warnings) {
    return open(GameFiles(gameDir), iniName, warnings);
}

Error PackageSet::open(const GameFiles &files, std::string_view iniName, std::vector<std::string> *warnings) {
    _entries.clear();
    _paths.clear();
    _mapExtensions = {".unr"};
    _ini.clear();
    _files = files;
    const auto systemDir = fs::findDirectory(files.game(), "System");
    if (!systemDir)
        return Error::fail("No System folder in " + files.game().string());

    auto readIni = [&](const std::filesystem::path &file) {
        std::ifstream in(file, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        auto paths = parseSearchPaths(text);
        if (!paths.empty()) {
            _paths = std::move(paths);
            _ini = file;
        }
    };
    // The game's own settings, else the defaults it makes them from.
    for (std::string_view name : {iniName, std::string_view("Default.ini")})
        if (_paths.empty() && !name.empty())
            if (auto file = files.find("System/" + std::string(name)))
                readIni(*file);
    if (_paths.empty())
        for (const auto &f : files.list("System", ".ini")) {
            readIni(f);
            if (!_paths.empty())
                break;
        }
    if (_paths.empty())
        _paths = defaultSearchPaths();

    for (const std::string &p : _paths) {
        std::string spec = p;
        std::replace(spec.begin(), spec.end(), '\\', '/');
        const size_t slash = spec.rfind('/');
        const std::string folder = slash == std::string::npos ? "" : spec.substr(0, slash);
        const std::string pattern = fs::toLower(slash == std::string::npos ? spec : spec.substr(slash + 1));
        // Only "*.ext" patterns are used in practice.
        if (pattern.rfind("*.", 0) != 0) {
            if (warnings)
                warnings->push_back("Search path " + p + " isn't of the form folder/*.ext; skipped");
            continue;
        }
        const std::string ext = pattern.substr(1);
        const std::string lastFolder = fs::toLower(std::filesystem::path(folder).filename().string());
        if (lastFolder == "maps" &&
            std::find(_mapExtensions.begin(), _mapExtensions.end(), ext) == _mapExtensions.end())
            _mapExtensions.push_back(ext);
        std::vector<std::filesystem::path> found;
        if (const auto top = searchFolderFromTop(folder)) {
            if (!files.hasFolder(*top)) {
                if (warnings)
                    warnings->push_back("Search path " + p + ": no such folder");
                continue;
            }
            found = files.list(*top, ext);
        } else {
            // Outside the game's folder, where no mod reaches.
            const auto dir = resolveFolder(*systemDir, folder);
            if (!dir) {
                if (warnings)
                    warnings->push_back("Search path " + p + ": no such folder");
                continue;
            }
            std::error_code ec;
            for (std::filesystem::directory_iterator it(*dir, ec), end; !ec && it != end; it.increment(ec))
                if (it->is_regular_file(ec) && fs::toLower(it->path().extension().string()) == ext)
                    found.push_back(it->path());
            std::sort(found.begin(), found.end());
        }
        for (const auto &f : found)
            addFile(f);
    }
    if (_entries.empty())
        return Error::fail("No packages found from " + systemDir->string());
    return Error::success();
}

void PackageSet::addFile(const std::filesystem::path &file) {
    const std::string name = file.stem().string();
    Entry e;
    e.name = name;
    e.extension = fs::toLower(file.extension().string());
    e.file = file;
    _entries.try_emplace(fs::toLower(name), std::move(e));
}

std::string PackageSet::addLater(const std::filesystem::path &file) const {
    const std::string name = file.stem().string();
    auto it = _entries.find(fs::toLower(name));
    if (it != _entries.end() && it->second.file != file) {
        // Another file of the name (a save again, or a package): this one.
        it->second.file = file;
        it->second.package.reset();
        it->second.tried = false;
        it->second.error.clear();
    } else if (it == _entries.end()) {
        Entry e;
        e.name = name;
        e.extension = fs::toLower(file.extension().string());
        e.file = file;
        _entries.emplace(fs::toLower(name), std::move(e));
    }
    return name;
}

void PackageSet::addMemory(const std::string &name, const std::string &extension, std::vector<uint8_t> data) {
    Entry e;
    e.name = name;
    e.extension = fs::toLower(extension);
    e.memory = std::move(data);
    _entries.try_emplace(fs::toLower(name), std::move(e));
}

const Package *PackageSet::get(std::string_view name) const {
    auto it = _entries.find(fs::toLower(name));
    if (it == _entries.end())
        return nullptr;
    const Entry &e = it->second;
    if (!e.tried) {
        e.tried = true;
        auto pkg = std::make_unique<Package>();
        Error err = e.file.empty() ? pkg->openMemory(e.memory, e.name) : pkg->open(e.file);
        if (err)
            e.error = err.message;
        else
            e.package = std::move(pkg);
    }
    return e.package.get();
}

std::string PackageSet::error(std::string_view name) const {
    auto it = _entries.find(fs::toLower(name));
    if (it == _entries.end())
        return "No package " + std::string(name);
    return it->second.error;
}

ObjectRef PackageSet::resolve(const Package &from, int32_t ref) const {
    if (isExport(ref))
        return size_t(exportIndex(ref)) < from.exports().size() ? ObjectRef{&from, exportIndex(ref)} : ObjectRef{};
    if (!isImport(ref) || size_t(importIndex(ref)) >= from.imports().size())
        return {};
    const Import &imp = from.imports()[size_t(importIndex(ref))];
    const Package *target = get(from.importPackage(importIndex(ref)));
    if (!target)
        return {};
    // The import's groups, innermost first, to tell apart objects of the
    // same name in different groups.
    std::vector<std::string> groups;
    for (int32_t outer = imp.package, depth = 0;
         isImport(outer) && size_t(importIndex(outer)) < from.imports().size() && depth < 64; ++depth) {
        const Import &o = from.imports()[size_t(importIndex(outer))];
        if (o.package == 0)
            break; // the package itself
        groups.push_back(fs::toLower(from.name(o.objectName)));
        outer = o.package;
    }
    const std::string wanted = fs::toLower(from.name(imp.objectName));
    const std::string wantedClass = fs::toLower(from.name(imp.className));
    int fallback = -1;
    for (int i : target->exportsNamed(wanted)) {
        const Export &e = target->exports()[size_t(i)];
        if (fs::toLower(target->className(i + 1)) != wantedClass)
            continue;
        std::vector<std::string> outers;
        for (int32_t outer = e.package, depth = 0;
             isExport(outer) && size_t(exportIndex(outer)) < target->exports().size() && depth < 64; ++depth) {
            const Export &o = target->exports()[size_t(exportIndex(outer))];
            outers.push_back(fs::toLower(target->name(o.objectName)));
            outer = o.package;
        }
        if (outers == groups)
            return {target, i};
        if (fallback < 0)
            fallback = i;
    }
    return fallback >= 0 ? ObjectRef{target, fallback} : ObjectRef{};
}

std::vector<std::string> PackageSet::names(std::string_view extension) const {
    std::vector<std::string> out;
    const std::string ext = fs::toLower(extension);
    for (const auto &[key, e] : _entries)
        if (ext.empty() || e.extension == ext)
            out.push_back(e.name);
    return out;
}

std::string PackageSet::extension(std::string_view name) const {
    auto it = _entries.find(fs::toLower(name));
    return it == _entries.end() ? std::string() : it->second.extension;
}

bool PackageSet::isMap(std::string_view name) const {
    const std::string ext = extension(name);
    return !ext.empty() && std::find(_mapExtensions.begin(), _mapExtensions.end(), ext) != _mapExtensions.end();
}

std::vector<std::string> PackageSet::mapNames() const {
    std::vector<std::string> out;
    for (const auto &[key, e] : _entries)
        if (isMap(key))
            out.push_back(e.name);
    return out;
}

} // namespace reluva::unreal
