// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/config.h"

#include <fstream>
#include <iterator>
#include <sstream>
#include <cstdio>
#ifdef _WIN32
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
#include <chrono>
#include <system_error>

namespace reluva {

static std::string trim(const std::string &s) {
    const char *ws = " \t\r\n";
    size_t b = s.find_first_not_of(ws);
    if (b == std::string::npos)
        return {};
    size_t e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

static bool readConfigBytes(const std::filesystem::path &path, bool &exists, std::string &bytes) {
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return false;
    exists = std::filesystem::exists(status);
    bytes.clear();
    if (!exists)
        return true;
    if (!std::filesystem::is_regular_file(status))
        return false;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    bytes.assign(std::istreambuf_iterator<char>(in), {});
    return !in.bad();
}

bool Config::fileUnchanged() const {
    bool exists = false;
    std::string bytes;
    return !_path.empty() && readConfigBytes(_path, exists, bytes) && exists == _fileExists && bytes == _fileBytes;
}

bool Config::parseSections(const std::string &bytes, decltype(_sections) &sections) {
    std::istringstream in(bytes);
    std::string line;
    std::string section;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            sections[section];
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos || section.empty())
            continue;
        sections[section][trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return !in.bad();
}

Error Config::loadText(const std::string &bytes) {
    decltype(_sections) sections;
    if (!parseSections(bytes, sections))
        return Error::fail("Error reading settings");
    _path.clear();
    _fileExists = false;
    _fileBytes.clear();
    _sections = std::move(sections);
    _bindingSyncOutcomes.clear();
    bindingConflictReviews.clear();
    _bindingAuthorities.clear();
    return Error::success();
}

Error Config::load(const std::filesystem::path &path) {
    bool exists = false;
    std::string bytes;
    if (!readConfigBytes(path, exists, bytes))
        return Error::fail("Cannot read configuration: " + path.string());
    if (!exists) {
        _path = path;
        _fileExists = false;
        _fileBytes.clear();
        _sections.clear();
        _bindingSyncOutcomes.clear();
        bindingConflictReviews.clear();
        _bindingAuthorities.clear();
        return Error::success();
    }
    decltype(_sections) sections;
    if (!parseSections(bytes, sections))
        return Error::fail("Error reading " + path.string());
    if (_path != path) {
        _bindingSyncOutcomes.clear();
        bindingConflictReviews.clear();
        _bindingAuthorities.clear();
    } else {
        for (auto it = _bindingAuthorities.begin(); it != _bindingAuthorities.end();) {
            const auto oldTarget = _sections.find(it->first);
            const auto newTarget = sections.find(it->first);
            if (oldTarget == _sections.end() || newTarget == sections.end() || oldTarget->second != newTarget->second)
                it = _bindingAuthorities.erase(it);
            else
                ++it;
        }
        for (auto it = bindingConflictReviews.begin(); it != bindingConflictReviews.end();) {
            const auto oldTarget = _sections.find(it->first);
            const auto newTarget = sections.find(it->first);
            if (oldTarget == _sections.end() || newTarget == sections.end() || oldTarget->second != newTarget->second)
                it = bindingConflictReviews.erase(it);
            else
                ++it;
        }
        for (auto it = _bindingSyncOutcomes.begin(); it != _bindingSyncOutcomes.end();) {
            const auto oldTarget = _sections.find(it->first);
            const auto newTarget = sections.find(it->first);
            if (oldTarget == _sections.end() || newTarget == sections.end() || oldTarget->second != newTarget->second)
                it = _bindingSyncOutcomes.erase(it);
            else
                ++it;
        }
    }
    _path = path;
    _sections = std::move(sections);
    _fileExists = true;
    _fileBytes = std::move(bytes);
    return Error::success();
}

namespace {

// The whole file on the disk, not just in the system's cache, before it
// replaces reluva.ini: otherwise a power cut just after the rename can
// leave an empty file on some file systems.
bool writeToDisk(const std::filesystem::path &file, const std::string &bytes) {
#ifdef _WIN32
    std::FILE *out = _wfopen(file.c_str(), L"wb");
#else
    std::FILE *out = std::fopen(file.c_str(), "wb");
#endif
    if (!out)
        return false;
    bool ok = std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size() && std::fflush(out) == 0;
#ifdef _WIN32
    ok = ok && _commit(_fileno(out)) == 0;
#else
    ok = ok && fsync(fileno(out)) == 0;
#endif
    return std::fclose(out) == 0 && ok;
}

// The rename itself on the disk; Windows has no such call for a folder.
void syncFolder(const std::filesystem::path &folder) {
#ifndef _WIN32
    const int fd = open(folder.empty() ? "." : folder.c_str(), O_RDONLY);
    if (fd >= 0) {
        fsync(fd);
        close(fd);
    }
#else
    (void)folder;
#endif
}

} // namespace

Error Config::save() const {
    // Commit only a fully written file. A failed write must leave the old library intact.
    if (_path.empty())
        return Error::fail("No configuration path");
    if (!_frozen.empty())
        return Error::fail(_frozen);
    for (const auto &[name, values] : _sections) {
        if (name.empty() || name.find_first_of("[]\r\n") != std::string::npos)
            return Error::fail("Invalid configuration section");
        for (const auto &[key, value] : values)
            if (key.empty() || key.find_first_of("=\r\n") != std::string::npos ||
                value.find_first_of("\r\n") != std::string::npos)
                return Error::fail("Invalid configuration setting");
    }
    if (!fileUnchanged())
        return Error::fail("Configuration changed externally: " + _path.string());
    const auto staging =
        _path.string() + ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::error_code ec;
    if (!std::filesystem::create_directory(staging, ec))
        return Error::fail("Cannot reserve configuration staging directory: " + staging);
    const auto temp = std::filesystem::path(staging) / "config.ini";
    std::ostringstream serialized;
    for (const auto &[name, values] : _sections) {
        serialized << '[' << name << "]\n";
        for (const auto &[k, v] : values)
            serialized << k << '=' << v << '\n';
        serialized << '\n';
    }
    const auto bytes = serialized.str();
    if (!writeToDisk(temp, bytes)) {
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        return Error::fail("Error writing " + _path.string());
    }
    if (!fileUnchanged()) {
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        return Error::fail("Configuration changed during save: " + _path.string());
    }
    std::filesystem::rename(temp, _path, ec);
    if (ec) {
        const auto message = ec.message();
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        return Error::fail("Cannot replace " + _path.string() + ": " + message);
    }
    std::filesystem::remove(staging, ec);
    syncFolder(_path.parent_path());
    _fileExists = true;
    _fileBytes = bytes;
    return Error::success();
}

std::string Config::get(const std::string &section, const std::string &key, const std::string &fallback) const {
    auto s = _sections.find(section);
    if (s == _sections.end())
        return fallback;
    auto v = s->second.find(key);
    return v == s->second.end() ? fallback : v->second;
}

void Config::set(const std::string &section, const std::string &key, const std::string &value) {
    _sections[section][key] = value;
}

void Config::unset(const std::string &section, const std::string &key) {
    const auto it = _sections.find(section);
    if (it != _sections.end())
        it->second.erase(key);
}

bool Config::has(const std::string &section, const std::string &key) const {
    const auto it = _sections.find(section);
    return it != _sections.end() && it->second.count(key) != 0;
}

bool Config::hasSection(const std::string &section) const {
    return _sections.count(section) != 0;
}

void Config::removeSection(const std::string &section) {
    _sections.erase(section);
    _bindingSyncOutcomes.erase(section);
    bindingConflictReviews.erase(section);
    _bindingAuthorities.erase(section);
}

std::map<std::string, std::string> Config::values(const std::string &section) const {
    const auto it = _sections.find(section);
    return it == _sections.end() ? std::map<std::string, std::string>{} : it->second;
}

std::map<std::string, std::string> Config::settingsFor(const std::string &target) const {
    std::map<std::string, std::string> out = values(kGlobalSection);
    const std::string engine = get(target, "engine");
    if (!engine.empty())
        for (const auto &[k, v] : values(engineSection(engine)))
            out[k] = v;
    for (const auto &[k, v] : values(target))
        out[k] = v;
    return out;
}

std::vector<std::string> Config::targets() const {
    std::vector<std::string> out;
    for (const auto &[name, values] : _sections)
        if (name != kGlobalSection && !isEngineSection(name))
            out.push_back(name);
    return out;
}

} // namespace reluva
