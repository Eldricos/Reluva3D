// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/desktop_integration.h"
#include "gui/library_maintenance.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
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
        if (c < 32 || c == 127 || c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' ||
            c == '?' || c == '*')
            name += '_';
        else
            name += static_cast<char>(c);
    }
    if (name.size() > 100) {
        // Cut on a character's first byte, so the name stays valid UTF-8.
        size_t end = 100;
        while (end > 0 && (static_cast<unsigned char>(name[end]) & 0xc0) == 0x80)
            --end;
        name.resize(end);
    }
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

std::string escapeXml(const std::string &value) {
    std::string result;
    for (char c : value) {
        switch (c) {
        case '&':
            result += "&amp;";
            break;
        case '<':
            result += "&lt;";
            break;
        case '>':
            result += "&gt;";
            break;
        case '"':
            result += "&quot;";
            break;
        case '\'':
            result += "&apos;";
            break;
        default:
            result += c;
        }
    }
    return result;
}
#endif

// The files writeAppBundle makes, relative to the bundle.
constexpr std::array kBundleFiles{"Contents/Info.plist", "Contents/MacOS/launch"};

#ifdef RELUVA_HAVE_CURL
int updateProgress(void *userdata, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    const auto *cancel = static_cast<const std::atomic<bool> *>(userdata);
    return cancel && cancel->load() ? 1 : 0;
}

size_t receive(char *data, size_t size, size_t count, void *userdata) {
    auto &body = *static_cast<std::string *>(userdata);
    if (size && count > 1024 * 1024 / size)
        return 0;
    const auto bytes = size * count;
    if (bytes > 1024 * 1024 - body.size())
        return 0;
    try {
        body.append(data, bytes);
        return bytes;
    } catch (...) {
        return 0;
    }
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
// Only the top-level release tag is meaningful; nested asset fields and strings are not.
class ReleaseResponse {
public:
    explicit ReleaseResponse(std::string_view body) : _body(body) {}

    bool read(std::string &tag) {
        if (!take('{'))
            return false;
        bool found = false;
        if (take('}'))
            return false;
        do {
            std::string key;
            if (!string(key) || !take(':'))
                return false;
            if (key == "tag_name") {
                if (found || !string(tag))
                    return false;
                found = true;
            } else if (!skip(0)) {
                return false;
            }
        } while (take(','));
        return take('}') && found && peek() == '\0' && _pos == _body.size();
    }

private:
    char peek() {
        while (_pos < _body.size() && std::string_view(" \t\r\n").find(_body[_pos]) != std::string_view::npos)
            ++_pos;
        return _pos < _body.size() ? _body[_pos] : '\0';
    }

    bool take(char c) {
        if (peek() != c || _pos == _body.size())
            return false;
        ++_pos;
        return true;
    }

    bool string(std::string &value) {
        if (!take('"'))
            return false;
        value.clear();
        while (_pos < _body.size()) {
            const char c = _body[_pos++];
            if (c == '"')
                return true;
            if (static_cast<unsigned char>(c) < 32)
                return false;
            if (c != '\\') {
                value += c;
                continue;
            }
            if (_pos == _body.size())
                return false;
            const char escape = _body[_pos++];
            if (escape == 'u') {
                unsigned code = 0;
                if (_body.size() - _pos < 4)
                    return false;
                for (int i = 0; i < 4; ++i) {
                    const char digit = _body[_pos++];
                    const auto index =
                        std::string_view("0123456789abcdef")
                            .find(digit >= 'A' && digit <= 'F' ? static_cast<char>(digit + 'a' - 'A') : digit);
                    if (index == std::string_view::npos)
                        return false;
                    code = code * 16 + static_cast<unsigned>(index);
                }
                // Non-ASCII escapes cannot form a numeric tag or its field name.
                value += code < 128 ? static_cast<char>(code) : '?';
            } else if (std::string_view("\"\\/bfnrt").find(escape) != std::string_view::npos) {
                value += escape == '"' || escape == '\\' || escape == '/' ? escape : '?';
            } else {
                return false;
            }
        }
        return false;
    }

    bool skip(unsigned depth) {
        if (depth >= 32)
            return false;
        std::string ignored;
        const char c = peek();
        if (c == '"')
            return string(ignored);
        if (c == '{' || c == '[') {
            ++_pos;
            const char end = c == '{' ? '}' : ']';
            if (take(end))
                return true;
            do {
                if (c == '{' && (!string(ignored) || !take(':')))
                    return false;
                if (!skip(depth + 1))
                    return false;
            } while (take(','));
            return take(end);
        }
        for (const auto literal : {std::string_view("true"), std::string_view("false"), std::string_view("null")}) {
            if (_body.substr(_pos).starts_with(literal)) {
                _pos += literal.size();
                return true;
            }
        }
        // JSON numbers have an optional sign, fraction and exponent.
        if (_pos < _body.size() && _body[_pos] == '-')
            ++_pos;
        auto digits = [&] {
            const auto start = _pos;
            while (_pos < _body.size() && _body[_pos] >= '0' && _body[_pos] <= '9')
                ++_pos;
            return _pos != start;
        };
        if (_pos < _body.size() && _body[_pos] == '0')
            ++_pos;
        else if (!digits())
            return false;
        if (_pos < _body.size() && _body[_pos] == '.') {
            ++_pos;
            if (!digits())
                return false;
        }
        if (_pos < _body.size() && (_body[_pos] == 'e' || _body[_pos] == 'E')) {
            ++_pos;
            if (_pos < _body.size() && (_body[_pos] == '+' || _body[_pos] == '-'))
                ++_pos;
            if (!digits())
                return false;
        }
        return true;
    }

    std::string_view _body;
    size_t _pos = 0;
};

} // namespace

void setInstallPath(Config &config, const std::string &target, const fs::path &path, const fs::path &root) {
    std::error_code ec;
    const auto absolute = fs::absolute(path, ec);
    config.set(target, "path", (ec ? path : absolute).string());
    config.unset(target, "portable_path");
    if (root.empty() || path.empty())
        return;
    const auto relative = fs::relative(path, root, ec);
    if (!ec && !relative.empty() && relative != "." && !relative.is_absolute() && !relative.has_root_name() &&
        *relative.begin() != "..")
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

namespace {

fs::path programPath(bool viewer) {
    const auto base = baseDir();
    if (base.empty())
        return {};
#ifdef _WIN32
    return base / (viewer ? "reluva-viewer.exe" : "reluva.exe");
#else
    return base / (viewer ? "reluva-viewer" : "reluva");
#endif
}

} // namespace

Error createShortcut(const std::string &target, const std::string &description, bool viewer, const fs::path &icon,
                     fs::path *written) {
    const auto exe = programPath(viewer);
    if (exe.empty())
        return Error::fail("Cannot locate the executable directory");
    const char *desktop = SDL_GetUserFolder(SDL_FOLDER_DESKTOP);
    if (!desktop)
        return Error::fail("Desktop folder is unavailable");
    return writeShortcut(fs::u8path(desktop), exe, target, description, icon, written);
}

fs::path menuFolder() {
#ifdef _WIN32
    PWSTR programs = nullptr;
    fs::path folder;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &programs)))
        folder = fs::path(programs) / "Reluva";
    CoTaskMemFree(programs);
    return folder;
#else
    const char *home = SDL_GetUserFolder(SDL_FOLDER_HOME);
#ifdef __APPLE__
    return home ? fs::u8path(home) / "Applications" / "Reluva" : fs::path();
#else
    // The XDG base directory spec: an unset or relative value means the default.
    if (const char *data = std::getenv("XDG_DATA_HOME"); data && fs::u8path(data).is_absolute())
        return fs::u8path(data) / "applications";
    return home ? fs::u8path(home) / ".local" / "share" / "applications" : fs::path();
#endif
#endif
}

Error createMenuEntry(const std::string &target, const std::string &description, bool viewer, const fs::path &icon,
                      fs::path *written) {
    const auto exe = programPath(viewer);
    if (exe.empty())
        return Error::fail("Cannot locate the executable directory");
    const auto folder = menuFolder();
    if (folder.empty())
        return Error::fail("The system's menu of programs can't be found");
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Cannot make " + folder.string() + ": " + ec.message());
    return writeShortcut(folder, exe, target, description, icon, written);
}

namespace {

// A bundle Reluva wrote: a real folder holding only its files and the
// .DS_Store files Finder leaves, so a recorded path never takes more.
bool isOurBundle(const fs::path &bundle) {
    std::error_code ec;
    if (bundle.extension() != ".app" || fs::symlink_status(bundle, ec).type() != fs::file_type::directory)
        return false;
    for (fs::recursive_directory_iterator it(bundle, ec), end; !ec && it != end; it.increment(ec)) {
        const auto type = it->symlink_status(ec).type();
        const auto relative = it->path().lexically_relative(bundle).generic_string();
        if (type == fs::file_type::directory)
            continue;
        const bool ours = std::find(kBundleFiles.begin(), kBundleFiles.end(), relative) != kBundleFiles.end();
        if (type != fs::file_type::regular || (!ours && it->path().filename() != ".DS_Store"))
            return false;
    }
    return !ec;
}

} // namespace

Error writeIconFile(const fs::path &png, const fs::path &ico) {
    std::ifstream in(png, std::ios::binary);
    if (!in)
        return Error::fail("Cannot read " + png.string());
    std::string bytes((std::istreambuf_iterator<char>(in)), {});
    // The PNG signature, then IHDR first with its big-endian width and height.
    static constexpr std::string_view kSignature("\x89PNG\r\n\x1a\n", 8);
    if (bytes.size() < 24 || bytes.compare(0, 8, kSignature) != 0 || bytes.compare(12, 4, "IHDR") != 0 ||
        bytes.size() > 16 * 1024 * 1024)
        return Error::fail("Not a PNG image: " + png.string());
    const auto be32 = [&](size_t at) {
        uint32_t value = 0;
        for (size_t i = 0; i < 4; ++i)
            value = value << 8 | static_cast<unsigned char>(bytes[at + i]);
        return value;
    };
    const auto width = be32(16);
    const auto height = be32(20);
    if (width == 0 || height == 0 || width > 256 || height > 256)
        return Error::fail("An icon is at most 256 pixels square: " + png.string());
    std::string header;
    const auto le = [&](uint32_t value, int count) {
        for (int i = 0; i < count; ++i)
            header += static_cast<char>(value >> (8 * i) & 0xff);
    };
    // ICONDIR (reserved, type 1 = icon, one image), then its ICONDIRENTRY:
    // 0 stands for 256 in the one-byte sizes.
    le(0, 2);
    le(1, 2);
    le(1, 2);
    le(width & 0xff, 1);
    le(height & 0xff, 1);
    le(0, 2);
    le(1, 2);
    le(32, 2);
    le(static_cast<uint32_t>(bytes.size()), 4);
    le(6 + 16, 4);
    auto temp = ico;
    temp += ".part";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << header << bytes;
    out.close();
    std::error_code ec;
    if (out)
        fs::rename(temp, ico, ec);
    if (!out || ec) {
        fs::remove(temp, ec);
        return Error::fail("Cannot write " + ico.string());
    }
    return Error::success();
}

std::vector<fs::path> shortcutFolders() {
    std::vector<fs::path> folders;
    if (const char *desktop = SDL_GetUserFolder(SDL_FOLDER_DESKTOP))
        folders.push_back(fs::u8path(desktop));
    if (auto menu = menuFolder(); !menu.empty())
        folders.push_back(std::move(menu));
    return folders;
}

namespace {

// A file Reluva could have written: its kind's first bytes.
bool startsWith(const fs::path &file, std::string_view head) {
    std::ifstream in(file, std::ios::binary);
    std::string start(head.size(), '\0');
    return in.read(start.data(), static_cast<std::streamsize>(start.size())) && start == head;
}

} // namespace

Error removeShortcut(const fs::path &shortcut, const std::vector<fs::path> &folders) {
    std::error_code ec;
    const auto status = fs::symlink_status(shortcut, ec);
    if (ec == std::errc::no_such_file_or_directory || status.type() == fs::file_type::not_found)
        return Error::success();
    if (ec)
        return Error::fail("Cannot check " + shortcut.string() + ": " + ec.message());
    const auto kept = [&] { return Error::fail(shortcut.string() + " isn't a shortcut Reluva made; left as it is"); };
    const bool inFolder = std::any_of(folders.begin(), folders.end(), [&](const fs::path &folder) {
        return maintenance::sameFolder(shortcut.parent_path(), folder);
    });
    const auto name = shortcut.filename().u8string();
    if (!inFolder || name.rfind(u8"Reluva - ", 0) != 0)
        return kept();
    const auto extension = shortcut.extension();
    if (extension == ".app") {
        if (!isOurBundle(shortcut))
            return kept();
        if (fs::remove_all(shortcut, ec) == static_cast<std::uintmax_t>(-1) || ec)
            return Error::fail("Cannot delete " + shortcut.string() + ": " + ec.message());
        return Error::success();
    }
    // A .lnk's header begins with its size, 0x4c; a .desktop entry with its group.
    static constexpr std::string_view kLinkHeader("\x4c\0\0\0", 4);
    const bool ours = status.type() == fs::file_type::regular &&
                      ((extension == ".lnk" && startsWith(shortcut, kLinkHeader)) ||
                       (extension == ".desktop" && startsWith(shortcut, "[Desktop Entry]\n")));
    if (!ours)
        return kept();
    if (!fs::remove(shortcut, ec) || ec)
        return Error::fail("Cannot delete " + shortcut.string() + ": " + ec.message());
    return Error::success();
}

Error writeShortcut(const fs::path &folder, const fs::path &program, const std::string &target,
                    const std::string &description, const fs::path &icon, fs::path *written) {
#ifdef __APPLE__
    // Finder shows a bundle's own icon only from an .icns file.
    (void)icon;
    return writeAppBundle(folder, program, target, description, written);
#else
    if (!maintenance::safeTarget(target))
        return Error::fail("Invalid game target");
    const auto name = safeFilename(description);
    std::error_code ec;
#ifdef _WIN32
    const auto shortcut = folder / fs::u8path(name + ".lnk");
#else
    const auto shortcut = folder / fs::u8path(name + ".desktop");
#endif
    if (!fs::is_regular_file(program, ec))
        return Error::fail("Reluva executable not found: " + program.string());
    const auto status = fs::symlink_status(shortcut, ec);
    if (fs::exists(status) || (ec && ec != std::errc::no_such_file_or_directory))
        return Error::fail("A shortcut with this name already exists or cannot be checked");
    ec.clear();
#ifdef _WIN32
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE)
        return Error::fail("Cannot initialize Windows shortcut services");
    IShellLinkW *link = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                  reinterpret_cast<void **>(&link));
    if (SUCCEEDED(hr)) {
        hr = link->SetPath(program.c_str());
        if (SUCCEEDED(hr))
            hr = link->SetArguments(fs::u8path(target).c_str());
        if (SUCCEEDED(hr))
            hr = link->SetWorkingDirectory(program.parent_path().c_str());
        // A .lnk can't name a PNG; without an .ico it shows Reluva's own icon.
        if (SUCCEEDED(hr) && !icon.empty()) {
            auto ico = icon;
            ico.replace_extension(".ico");
            if (!writeIconFile(icon, ico))
                link->SetIconLocation(ico.c_str(), 0);
        }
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
    if (FAILED(hr))
        return Error::fail("Windows could not save the shortcut");
    if (written)
        *written = shortcut;
    return Error::success();
#else
    std::ofstream out(shortcut);
    if (!out)
        return Error::fail("Cannot create shortcut");
    std::string display = name;
    std::replace(display.begin(), display.end(), '\n', ' ');
    std::replace(display.begin(), display.end(), '\r', ' ');
    out << "[Desktop Entry]\nType=Application\nName=" << display << "\nExec=" << desktopExec(program.string()) << ' '
        << desktopExec(target) << "\nTerminal=false\n";
    // An absolute path is a valid Icon value; one with a line break would
    // end the entry's line, so it's left out.
    const auto iconPath = icon.string();
    if (!icon.empty() && icon.is_absolute() && iconPath.find_first_of("\r\n") == std::string::npos)
        out << "Icon=" << iconPath << '\n';
    out.close();
    // The file is ours from here: a failure takes it away again.
    const auto fail = [&](const std::string &message) {
        std::error_code ignored;
        fs::remove(shortcut, ignored);
        return Error::fail(message);
    };
    if (!out)
        return fail("Cannot write shortcut");
    fs::permissions(shortcut, fs::perms::owner_exec, fs::perm_options::add, ec);
    if (ec)
        return fail("Cannot make shortcut executable: " + ec.message());
    if (written)
        *written = shortcut;
    return Error::success();
#endif
#endif
}

#ifndef _WIN32
Error writeAppBundle(const fs::path &folder, const fs::path &program, const std::string &target,
                     const std::string &description, fs::path *written) {
    if (!maintenance::safeTarget(target))
        return Error::fail("Invalid game target");
    const auto name = safeFilename(description);
    const auto bundle = folder / fs::u8path(name + ".app");
    std::error_code ec;
    if (!fs::is_regular_file(program, ec))
        return Error::fail("Reluva executable not found: " + program.string());
    const auto status = fs::symlink_status(bundle, ec);
    if (fs::exists(status) || (ec && ec != std::errc::no_such_file_or_directory))
        return Error::fail("A shortcut with this name already exists or cannot be checked");
    ec.clear();
    if (!fs::create_directory(bundle, ec) || ec)
        return Error::fail("Cannot create shortcut: " + ec.message());
    // From here the folder is ours, so a failure takes all of it away again.
    const auto fail = [&](const std::string &message) {
        std::error_code ignored;
        fs::remove_all(bundle, ignored);
        return Error::fail(message);
    };
    fs::create_directories(bundle / "Contents" / "MacOS", ec);
    if (ec)
        return fail("Cannot create shortcut: " + ec.message());
    std::string identifier = target;
    // A bundle identifier holds letters, digits, hyphens and dots only.
    std::replace(identifier.begin(), identifier.end(), '_', '-');
    std::ofstream plist(bundle / kBundleFiles[0]);
    plist << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
             "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
             "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
             "<plist version=\"1.0\">\n<dict>\n"
             "\t<key>CFBundleExecutable</key>\n\t<string>launch</string>\n"
             "\t<key>CFBundleIdentifier</key>\n\t<string>io.github.eldricos.reluva.shortcut."
          << identifier
          << "</string>\n"
             "\t<key>CFBundleInfoDictionaryVersion</key>\n\t<string>6.0</string>\n"
             "\t<key>CFBundleName</key>\n\t<string>"
          << escapeXml(name)
          << "</string>\n"
             "\t<key>CFBundlePackageType</key>\n\t<string>APPL</string>\n"
             "</dict>\n</plist>\n";
    plist.close();
    if (!plist)
        return fail("Cannot write shortcut");
    const auto script = bundle / kBundleFiles[1];
    std::ofstream out(script);
    out << "#!/bin/sh\nexec " << quoteShell(program.string()) << ' ' << quoteShell(target) << '\n';
    out.close();
    if (!out)
        return fail("Cannot write shortcut");
    fs::permissions(script, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec,
                    fs::perm_options::add, ec);
    if (ec)
        return fail("Cannot make shortcut executable: " + ec.message());
    if (written)
        *written = bundle;
    return Error::success();
}
#endif

const char *version() {
    return RELUVA_BUILD_VERSION;
}

std::string compareReleaseVersion(const std::string &installedVersion, const std::string &tag, bool &available) {
    available = false;
    std::array<unsigned, 3> installed{};
    std::array<unsigned, 3> latest{};
    if (!parseVersion(installedVersion, installed) || !parseVersion(tag, latest))
        return "Release version could not be compared; see the releases page.";
    available = latest > installed;
    return available             ? "Reluva " + tag + " is available."
           : latest == installed ? "Reluva is up to date."
                                 : "Installed build is newer than the stable release.";
}

std::string compareReleaseResponse(const std::string &installed, const std::string &body, bool &available) {
    available = false;
    std::string tag;
    if (body.size() > 1024 * 1024 || !ReleaseResponse(body).read(tag))
        return "Invalid release response; see the releases page.";
    return compareReleaseVersion(installed, tag, available);
}

bool updateCheckAvailable() {
#ifdef RELUVA_HAVE_CURL
    return true;
#else
    return false;
#endif
}

const char *updateCheckMissing() {
#if defined(RELUVA_HAVE_CURL)
    return "";
#elif defined(RELUVA_UPDATE_CHECKS_OFF)
    return "This build leaves update checks out (RELUVA_UPDATE_CHECKS was turned off).";
#else
    return "This build has no update checks: libcurl wasn't found when it was built.";
#endif
}

bool updateCheckDue(const Config &config, int64_t now) {
    const auto section = Config::kGlobalSection;
    if (config.get(section, "update_checked_build") != version())
        return true;
    const auto timestamp = config.get(section, "update_checked_at");
    int64_t previous = 0;
    const auto [end, error] = std::from_chars(timestamp.data(), timestamp.data() + timestamp.size(), previous);
    if (error != std::errc() || end != timestamp.data() + timestamp.size() || previous <= 0 || previous > now)
        return true;
    const int64_t interval = config.get(section, "update_check_success") == "1" ? 86400 : 3600;
    return now - previous >= interval;
}

void recordUpdateCheck(Config &config, int64_t now, const std::string &message, bool success) {
    const auto section = Config::kGlobalSection;
    config.set(section, "update_checked_at", std::to_string(now));
    config.set(section, "update_checked_build", version());
    config.set(section, "update_check_success", success ? "1" : "0");
    auto safe = message.substr(0, 512);
    // Do not leave a partial UTF-8 sequence at the truncation boundary.
    if (safe.size() < message.size()) {
        size_t boundary = safe.size();
        while (boundary > 0 && (static_cast<unsigned char>(message[boundary]) & 0xc0) == 0x80)
            --boundary;
        safe.resize(boundary);
    }
    for (char &c : safe)
        if (static_cast<unsigned char>(c) < 32 || c == 127)
            c = ' ';
    config.set(section, "update_check_result", safe);
}

std::string checkUpdates(bool &available, bool &success, const std::atomic<bool> *cancel) {
    available = false;
    success = false;
    if (cancel && cancel->load())
        return "Update check cancelled.";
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
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, updateProgress);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, const_cast<std::atomic<bool> *>(cancel));
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    const auto result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(curl);
    curl_global_cleanup();
    if (result == CURLE_ABORTED_BY_CALLBACK || (cancel && cancel->load()))
        return "Update check cancelled.";
    if (result == CURLE_OPERATION_TIMEDOUT)
        return "Update check timed out.";
    if (result == CURLE_COULDNT_RESOLVE_HOST || result == CURLE_COULDNT_RESOLVE_PROXY)
        return "Could not resolve the update service.";
    if (result == CURLE_PEER_FAILED_VERIFICATION || result == CURLE_SSL_CONNECT_ERROR)
        return "Could not establish a trusted HTTPS connection to the update service.";
    if (result == CURLE_WRITE_ERROR)
        return "Update response exceeded the size limit or could not be received.";
    if (result != CURLE_OK)
        return "Could not reach the update service.";
    if (status == 404) {
        success = true;
        return "No stable release is published.";
    }
    if (status == 403 || status == 429)
        return "Update service access denied or rate limited. Check the releases page manually.";
    if (status != 200)
        return "Update service returned HTTP " + std::to_string(status);
    std::string tag;
    std::array<unsigned, 3> installed{};
    std::array<unsigned, 3> latest{};
    success = body.size() <= 1024 * 1024 && ReleaseResponse(body).read(tag) &&
              parseVersion(RELUVA_BUILD_VERSION, installed) && parseVersion(tag, latest);
    return compareReleaseResponse(RELUVA_BUILD_VERSION, body, available);
#endif
}
} // namespace reluva::desktop
