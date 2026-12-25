// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/aliases.h"

#include "common/fs.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/kotor/game_ini.h"

#include <algorithm>
#include <array>

namespace reluva::odyssey::kotor {

namespace {

// The program's list, with each PC default (0x5e4650); the Xbox's beside
// them aren't read on the PC (0x5e4320).
constexpr std::array<Aliases::Default, 33> kDefaults = {{
    {"HD0", ".\\"},
    {"CD0", "d:\\"},
    {"OVERRIDE", ".\\override"},
    {"ERRORTEX", ".\\errortex"},
    {"TEMP", ".\\temp"},
    {"MODULES", ".\\modules"},
    {"NWMFILES", ".\\nwm"},
    {"LOGS", ".\\logs"},
    {"LOCALVAULT", ".\\localvault"},
    {"DMVAULT", ".\\dmvault"},
    {"SERVERVAULT", ".\\servervault"},
    {"SAVES", ".\\saves"},
    {"MUSIC", ".\\music"},
    {"STREAMMUSIC", ".\\streammusic"},
    {"MOVIES", ".\\movies"},
    {"TEMPCLIENT", ".\\tempclient"},
    {"CURRENTGAME", ".\\currentgame"},
    {"HAK", ".\\hak"},
    {"TEXTUREPACKS", ".\\texturepacks"},
    {"STREAMWAVES", ".\\streamwaves"},
    {"DOWNLOADS", ".\\downloads"},
    {"OPTIONS", ".\\"},
    {"AMBIENT", ".\\ambient"},
    {"PATCH", ".\\patch"},
    {"PORTRAITS", ".\\portraits"},
    {"MUSIC", ".\\music"},
    {"CURRENTGAME", ".\\currentgame"},
    {"GAMEINPROGRESS", ".\\gameinprogress"},
    {"FUTUREGAME", ".\\futuregame"},
    {"RIMS", ".\\rims"},
    {"RIMSXBOX", ".\\rimsxbox"},
    {"REBOOTDATA", ".\\rebootdata"},
    {"LIPS", ".\\lips"},
}};

char upper(char c) {
    return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
}

// A resolved path's folders under the game's, '/' between them; nullopt
// for one that isn't under it.
std::optional<std::string> relativePath(std::string_view resolved) {
    if (resolved.find(':') != std::string_view::npos || resolved.empty() || resolved[0] == '\\' || resolved[0] == '/')
        return std::nullopt;
    std::string relative;
    for (size_t start = 0; start <= resolved.size();) {
        const size_t end = std::min(resolved.find_first_of("\\/", start), resolved.size());
        const std::string_view part = resolved.substr(start, end - start);
        if (part == "..")
            return std::nullopt;
        if (!part.empty() && part != ".") {
            if (!relative.empty())
                relative += '/';
            relative += part;
        }
        start = end + 1;
    }
    return relative;
}

} // namespace

std::span<const Aliases::Default> Aliases::defaults() {
    return kDefaults;
}

Aliases::Aliases(const GameIni &ini) {
    for (const Default &d : kDefaults) {
        const std::optional<std::string> value = ini.value("Alias", d.name);
        set(d.name, value ? *value : std::string(d.pc));
    }
}

void Aliases::set(std::string_view name, std::string_view value) {
    if (value.empty())
        return;
    Alias alias;
    for (char c : name)
        alias.name += upper(c);
    alias.value = value;
    if (alias.value.back() != '\\')
        alias.value += '\\';
    auto at = _aliases.begin();
    while (at != _aliases.end() && !(alias.name < at->name))
        ++at;
    _aliases.insert(at, std::move(alias));
}

const Aliases::Alias *Aliases::find(std::string_view name) const {
    if (name.empty())
        return nullptr;
    for (const Alias &a : _aliases) {
        if (a.name.size() < name.size())
            continue;
        bool same = true;
        for (size_t i = 0; i < name.size() && same; ++i)
            same = upper(a.name[i]) == upper(name[i]);
        if (same)
            return &a;
    }
    return nullptr;
}

std::string Aliases::resolve(std::string_view path, uint16_t type) const {
    const size_t colon = path.find(':');
    if (colon == std::string_view::npos || colon == 0)
        return {};
    const Alias *alias = find(path.substr(0, colon));
    if (!alias)
        return {};
    std::string_view rest = path.substr(colon + 1);
    if (!rest.empty() && rest[0] == '\\')
        rest.remove_prefix(1);
    std::string out = alias->value;
    out += rest;
    const std::string_view extension = resourceExtension(type);
    if (!extension.empty()) {
        out += '.';
        out += extension;
    }
    return out;
}

std::optional<std::filesystem::path> Aliases::fileIn(const std::filesystem::path &gameFolder,
                                                     std::string_view resolved) {
    const std::optional<std::string> relative = relativePath(resolved);
    if (!relative || relative->empty())
        return std::nullopt;
    return fs::findFile(gameFolder, *relative);
}

std::optional<std::filesystem::path> Aliases::folderIn(const std::filesystem::path &gameFolder,
                                                       std::string_view resolved) {
    const std::optional<std::string> relative = relativePath(resolved);
    if (!relative)
        return std::nullopt;
    if (relative->empty())
        return std::filesystem::is_directory(gameFolder) ? std::optional(gameFolder) : std::nullopt;
    return fs::findDirectory(gameFolder, *relative);
}

} // namespace reluva::odyssey::kotor
