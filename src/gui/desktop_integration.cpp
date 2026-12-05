// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/desktop_integration.h"
#include "gui/library_maintenance.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <fstream>
#include <system_error>
#include <string_view>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#endif

#ifdef RELUVA_HAVE_CURL
#include <curl/curl.h>
#endif

namespace reluva::desktop {
namespace fs = std::filesystem;
namespace {
fs::path baseDir() {
    const char *base = SDL_GetBasePath();
    return base ? fs::u8path(base) : fs::path();
}

fs::path markerPath() {
    const auto base = baseDir();
    return base.empty() ? fs::path() : base / "portable.flag";
}

std::string safeFilename(const std::string &description) {
    std::string name;
    for (unsigned char c : description) {
        if (c < 32 || c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' || c == '?' ||
            c == '*')
            name += '_';
        else
            name += static_cast<char>(c);
    }
    if (name.size() > 100)
        name.resize(100);
    return "Reluva - " + name;
}

#ifndef _WIN32
std::string quoteShell(const std::string &value) {
    std::string result = "'";
    for (char c : value)
        result += c == '\'' ? "'\\''" : std::string(1, c);
    return result + "'";
}

std::string desktopExec(const std::string &value) {
    // Desktop Entry Exec uses its own quoting, not shell quoting.
    std::string result = "\"";
    for (char c : value) {
        if (c == '%')
            result += "%%";
        else if (c == '\\')
            result += "\\\\\\\\";
        else if (c == '"' || c == '`' || c == '$') {
            result += "\\\\";
            result += c;
        } else
            result += c;
    }
    return result + "\"";
}
#endif

#ifdef RELUVA_HAVE_CURL
size_t receive(char *data, size_t size, size_t count, void *userdata) {
    auto &body = *static_cast<std::string *>(userdata);
    if (size && count > 1024 * 1024 / size)
        return 0;
    const auto bytes = size * count;
    if (bytes > 1024 * 1024 - body.size())
        return 0;
    body.append(data, bytes);
    return bytes;
}

#endif

bool parseVersion(std::string_view text, std::array<unsigned, 3> &parts) {
    if (!text.empty() && (text.front() == 'v' || text.front() == 'V'))
        text.remove_prefix(1);
    parts = {};
    for (size_t i = 0; i < parts.size(); ++i) {
        const auto dot = text.find('.');
        const auto segment = text.substr(0, dot);
        if (segment.empty())
            return false;
        auto [end, err] = std::from_chars(segment.data(), segment.data() + segment.size(), parts[i]);
        if (err != std::errc() || end != segment.data() + segment.size())
            return false;
        if (dot == std::string_view::npos)
            return i >= 1;
        text.remove_prefix(dot + 1);
    }
    return false;
}
} // namespace

void setInstallPath(Config &config, const std::string &target, const fs::path &path, const fs::path &root) {
    std::error_code ec;
    const auto absolute = fs::absolute(path, ec);
    config.set(target, "path", (ec ? path : absolute).string());
    config.unset(target, "portable_path");
    if (root.empty())
        return;
    const auto relative = fs::relative(path, root, ec);
    if (!ec && !relative.empty() && !relative.is_absolute() && *relative.begin() != "..")
        config.set(target, "portable_path", relative.generic_string());
}

void resolvePortablePaths(Config &config, const fs::path &root) {
    if (!portableMode() || root.empty())
        return;
    for (const auto &target : config.targets()) {
        const fs::path relative = config.get(target, "portable_path");
        if (relative.empty() || relative.is_absolute() || relative.has_root_name())
            continue;
        const auto normalized = relative.lexically_normal();
        if (normalized.empty() || normalized == "." || *normalized.begin() == "..")
            continue;
        const auto candidate = root / normalized;
        std::error_code ec;
        const auto canonicalRoot = fs::weakly_canonical(root, ec);
        if (ec)
            continue;
        const auto canonicalCandidate = fs::weakly_canonical(candidate, ec);
        if (ec)
            continue;
        const auto inside = canonicalCandidate.lexically_relative(canonicalRoot);
        if (inside.empty() || inside == "." || inside.is_absolute() || *inside.begin() == "..")
            continue;
        config.set(target, "path", candidate.string());
    }
}

bool portableMode() {
    const auto marker = markerPath();
    std::error_code ec;
    return !marker.empty() && fs::is_regular_file(fs::symlink_status(marker, ec)) && !ec;
}

fs::path dataDir() {
    if (portableMode()) {
        auto path = baseDir() / "reluva-data";
        std::error_code ec;
        fs::create_directories(path, ec);
        return path;
    }
    if (char *pref = SDL_GetPrefPath("reluva", "reluva")) {
        const auto path = fs::u8path(pref);
        SDL_free(pref);
        return path;
    }
    return ".";
}

Error setPortableMode(bool enabled) {
    const auto marker = markerPath();
    if (marker.empty())
        return Error::fail("Cannot locate Reluva's executable directory");
    std::error_code ec;
    if (enabled) {
        const auto markerStatus = fs::symlink_status(marker, ec);
        if (ec && ec != std::errc::no_such_file_or_directory)
            return Error::fail("Cannot inspect portable.flag: " + ec.message());
        if (fs::exists(markerStatus) && !fs::is_regular_file(markerStatus))
            return Error::fail("Portable marker must be an ordinary file");
        ec.clear();
        const auto data = baseDir() / "reluva-data";
        const auto dataStatus = fs::symlink_status(data, ec);
        if (ec && ec != std::errc::no_such_file_or_directory)
            return Error::fail("Cannot inspect portable data: " + ec.message());
        if (fs::exists(dataStatus) && !fs::is_directory(dataStatus))
            return Error::fail("Portable data must be an ordinary directory");
        ec.clear();
        fs::create_directories(data, ec);
        if (ec)
            return Error::fail("Cannot create portable data directory: " + ec.message());
        std::ofstream out(marker);
        if (!out)
            return Error::fail("Cannot write portable.flag beside Reluva");
        out << "Reluva portable mode\n";
        out.close();
        if (!out)
            return Error::fail("Cannot save portable.flag");
    } else {
        fs::remove(marker, ec);
        if (ec)
            return Error::fail("Cannot remove portable.flag: " + ec.message());
    }
    return Error::success();
}

Error migrateToPortable(const fs::path &source, const std::atomic<bool> &cancel) {
    const auto base = baseDir();
    if (base.empty())
        return Error::fail("Cannot locate Reluva's executable directory");
    const auto destination = base / "reluva-data";
    if (maintenance::overlaps(source, destination))
        return Error::fail("Existing and portable data directories overlap");
    std::error_code ec;
    const auto status = fs::symlink_status(destination, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return Error::fail("Cannot inspect portable data: " + ec.message());
    ec.clear();
    const bool existed = fs::exists(status);
    if (existed && (!fs::is_directory(status) || !fs::is_empty(destination, ec) || ec))
        return Error::fail("Portable data already exists. It will not be overwritten.");
    const auto stage =
        base / ("reluva-data-migration-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (Error err = maintenance::copyVerifiedInstall(source, stage, cancel, true))
        return err;
    auto fail = [&](const std::string &message) {
        std::error_code ignored;
        fs::remove_all(stage, ignored);
        return Error::fail(message);
    };
    if (!fs::is_regular_file(fs::symlink_status(stage / "reluva.ini", ec)) || ec)
        return fail("Migrated profile has no readable configuration file");
    Config migrated;
    if (Error err = migrated.load(stage / "reluva.ini"))
        return fail(err.message);
    for (const auto &target : migrated.targets()) {
        const fs::path original = migrated.get(target, "path");
        migrated.unset(target, "portable_path");
        if (original.empty())
            continue;
        const auto relative = fs::relative(original, source, ec);
        if (!ec && !relative.empty() && relative != "." && !relative.is_absolute() && !relative.has_root_name() &&
            *relative.begin() != "..") {
            migrated.set(target, "portable_path", relative.generic_string());
            migrated.set(target, "path", (destination / relative).string());
        }
        ec.clear();
    }
    if (Error err = migrated.save())
        return fail(err.message);
    if (cancel)
        return fail("Migration cancelled");
    const auto finalStatus = fs::symlink_status(destination, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return fail("Cannot recheck portable destination: " + ec.message());
    ec.clear();
    if (fs::exists(finalStatus)) {
        if (!existed || !fs::is_directory(finalStatus) || !fs::is_empty(destination, ec) || ec)
            return fail("Portable destination changed during migration.");
        if (!fs::remove(destination, ec) || ec)
            return fail("Portable data directory is no longer empty or cannot be removed.");
    }
    fs::rename(stage, destination, ec);
    if (ec)
        return fail("Cannot publish portable copy: " + ec.message());
    // The source remains untouched even if enabling the marker fails.
    if (Error err = setPortableMode(true))
        return Error::fail(err.message + ". Verified copy retained at " + destination.string());
    return Error::success();
}

Error createShortcut(const std::string &target, const std::string &description, bool viewer) {
    if (!maintenance::safeTarget(target))
        return Error::fail("Invalid game target");
    const auto base = baseDir();
    if (base.empty())
        return Error::fail("Cannot locate the executable directory");
    const char *desktop = SDL_GetUserFolder(SDL_FOLDER_DESKTOP);
    if (!desktop)
        return Error::fail("Desktop folder is unavailable");
    const auto folder = fs::u8path(desktop);
    const auto name = safeFilename(description);
    std::error_code ec;
#ifdef _WIN32
    const auto exe = base / (viewer ? "reluva-viewer.exe" : "reluva.exe");
    const auto shortcut = folder / fs::u8path(name + ".lnk");
#elif defined(__APPLE__)
    const auto exe = base / (viewer ? "reluva-viewer" : "reluva");
    const auto shortcut = folder / fs::u8path(name + ".command");
#else
    const auto exe = base / (viewer ? "reluva-viewer" : "reluva");
    const auto shortcut = folder / fs::u8path(name + ".desktop");
#endif
    if (!fs::is_regular_file(exe, ec))
        return Error::fail("Reluva executable not found: " + exe.string());
    if (fs::exists(shortcut, ec) || ec)
        return Error::fail("A shortcut with this name already exists or cannot be checked");
#ifdef _WIN32
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE)
        return Error::fail("Cannot initialize Windows shortcut services");
    IShellLinkW *link = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                  reinterpret_cast<void **>(&link));
    if (SUCCEEDED(hr)) {
        hr = link->SetPath(exe.c_str());
        if (SUCCEEDED(hr))
            hr = link->SetArguments(fs::u8path(target).c_str());
        if (SUCCEEDED(hr))
            hr = link->SetWorkingDirectory(base.c_str());
        IPersistFile *persist = nullptr;
        if (SUCCEEDED(hr))
            hr = link->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&persist));
        if (SUCCEEDED(hr)) {
            hr = persist->Save(shortcut.c_str(), TRUE);
            persist->Release();
        }
        link->Release();
    }
    if (SUCCEEDED(initialized))
        CoUninitialize();
    return SUCCEEDED(hr) ? Error::success() : Error::fail("Windows could not save the shortcut");
#else
    std::ofstream out(shortcut);
    if (!out)
        return Error::fail("Cannot create shortcut");
#ifdef __APPLE__
    out << "#!/bin/sh\nexec " << quoteShell(exe.string()) << ' ' << quoteShell(target) << '\n';
#else
    std::string display = name;
    std::replace(display.begin(), display.end(), '\n', ' ');
    std::replace(display.begin(), display.end(), '\r', ' ');
    out << "[Desktop Entry]\nType=Application\nName=" << display << "\nExec=" << desktopExec(exe.string()) << ' '
        << desktopExec(target) << "\nTerminal=false\n";
#endif
    out.close();
    if (!out)
        return Error::fail("Cannot write shortcut");
    fs::permissions(shortcut, fs::perms::owner_exec, fs::perm_options::add, ec);
    return ec ? Error::fail("Cannot make shortcut executable: " + ec.message()) : Error::success();
#endif
}

const char *version() {
    return RELUVA_BUILD_VERSION;
}

std::string compareReleaseVersion(const std::string &installedVersion, const std::string &tag, bool &available) {
    available = false;
    std::array<unsigned, 3> installed{}, latest{};
    if (!parseVersion(installedVersion, installed) || !parseVersion(tag, latest))
        return "Release version could not be compared; see the releases page.";
    available = latest > installed;
    return available ? "Reluva " + tag + " is available."
                     : latest == installed ? "Reluva is up to date." : "Installed build is newer than the stable release.";
}

std::string checkUpdates(bool &available) {
    available = false;
#ifndef RELUVA_HAVE_CURL
    return "Automatic update checking is unavailable in this build. Open the releases page to check manually.";
#else
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return "Cannot initialize HTTPS update check.";
    CURL *curl = curl_easy_init();
    if (!curl) {
        curl_global_cleanup();
        return "Cannot initialize HTTPS update check.";
    }
    std::string body;
    curl_easy_setopt(curl, CURLOPT_URL, "https://api.github.com/repos/Eldricos/Reluva3D/releases/latest");
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Reluva/" RELUVA_BUILD_VERSION);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 4L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    const auto result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(curl);
    curl_global_cleanup();
    if (result != CURLE_OK)
        return "Could not reach the update service.";
    if (status == 404)
        return "No stable release is published.";
    if (status == 403 || status == 429)
        return "Update service access denied or rate limited. Check the releases page manually.";
    if (status != 200)
        return "Update service returned HTTP " + std::to_string(status);
    // GitHub's tag_name is a JSON string; only accept plain numeric release tags.
    const auto key = body.find("\"tag_name\"");
    if (key == std::string::npos)
        return "Release response has no version tag.";
    const auto colon = body.find(':', key + 10);
    if (colon == std::string::npos)
        return "Invalid release response.";
    const auto first = body.find_first_not_of(" \t\r\n", colon + 1);
    if (first == std::string::npos || body[first] != '"')
        return "Invalid release tag.";
    const auto last = body.find('"', first + 1);
    if (last == std::string::npos)
        return "Invalid release tag.";
    const auto tag = body.substr(first + 1, last - first - 1);
    return compareReleaseVersion(RELUVA_BUILD_VERSION, tag, available);
#endif
}
} // namespace reluva::desktop
