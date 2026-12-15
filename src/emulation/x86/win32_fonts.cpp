// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/fs.h"
#include "emulation/x86/win32.h"
#include "graphics/truetype.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <system_error>

namespace reluva::x86 {

namespace {

// Fonts Windows has that others make to the same measurements, so text
// sets as it would: Liberation's, for a computer without Windows' own.
struct Likeness {
    const char *file;
    const char *face;
    const char *like;
};
constexpr Likeness kLikenesses[] = {
    {"arial.ttf", "Arial", "liberationsans-regular.ttf"},
    {"arialbd.ttf", "Arial", "liberationsans-bold.ttf"},
    {"times.ttf", "Times New Roman", "liberationserif-regular.ttf"},
    {"cour.ttf", "Courier New", "liberationmono-regular.ttf"},
};

// The first file named `name`, in any case, in a folder or under it.
std::optional<std::filesystem::path> findFile(const std::vector<std::filesystem::path> &folders,
                                              const std::string &name) {
    for (const std::filesystem::path &folder : folders) {
        std::error_code error;
        for (auto it = std::filesystem::recursive_directory_iterator(
                 folder, std::filesystem::directory_options::skip_permission_denied, error);
             !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error))
            if (fs::toLower(it->path().filename().string()) == name && it->is_regular_file(error))
                return it->path();
    }
    return std::nullopt;
}

} // namespace

std::vector<std::filesystem::path> Win32Process::systemFontFolders() {
    std::vector<std::filesystem::path> folders;
    for (const char *var : {"WINDIR", "SystemRoot"})
        if (const char *dir = std::getenv(var))
            folders.emplace_back(std::filesystem::path(dir) / "Fonts");
    for (const char *dir : {"/System/Library/Fonts", "/Library/Fonts", "/usr/share/fonts", "/usr/local/share/fonts"})
        folders.emplace_back(dir);
    if (const char *home = std::getenv("HOME"))
        for (const char *dir : {"Library/Fonts", ".local/share/fonts", ".fonts"})
            folders.emplace_back(std::filesystem::path(home) / dir);
    std::erase_if(folders, [](const std::filesystem::path &f) {
        std::error_code error;
        return !std::filesystem::is_directory(f, error);
    });
    // WINDIR and SystemRoot are often the same folder.
    for (size_t i = 0; i < folders.size(); ++i)
        for (size_t j = folders.size(); j-- > i + 1;)
            if (folders[j] == folders[i])
                folders.erase(folders.begin() + std::ptrdiff_t(j));
    return folders;
}

bool Win32Process::addFontFile(const std::string &windowsPath) {
    const std::string full = drivePath(windowsPath);
    std::optional<std::filesystem::path> file;
    if (std::filesystem::path p = hostPath(full, false); !p.empty() && std::filesystem::is_regular_file(p))
        file = p;
    // Windows' folder isn't the program's to fill: its fonts are this
    // computer's.
    const std::string lower = fs::toLower(full);
    const size_t slash = lower.rfind('\\');
    const std::string name = slash == std::string::npos ? lower : lower.substr(slash + 1);
    std::string face;
    if (!file && lower.starts_with("c:\\windows\\fonts\\") && slash == 16) {
        file = findFile(fontFolders, name);
        for (const Likeness &l : kLikenesses)
            if (!file && name == l.file && (file = findFile(fontFolders, l.like)))
                face = l.face;
    }
    if (!file)
        return false;
    auto &font = _fontFiles[*file];
    if (!font) {
        std::ifstream in(*file, std::ios::binary);
        std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        font = std::make_shared<ttf::Font>();
        if (font->load(std::move(bytes))) {
            _fontFiles.erase(*file);
            return false;
        }
    }
    _fontFaces[fs::toLower(face.empty() ? font->family() : face)] = font;
    return true;
}

std::pair<ttf::Font *, float> Win32Process::trueTypeFont(const GdiFont &f) const {
    auto it = _fontFaces.find(fs::toLower(f.face));
    if (it == _fontFaces.end())
        return {nullptr, 0.0f};
    ttf::Font &font = *it->second;
    // Windows' sizes are at 96 pixels an inch; a character height is the
    // em's.
    if (f.logHeight < 0)
        return {&font, font.sizeForPoints(float(-f.logHeight) * 72.0f / 96.0f)};
    return {&font, float(f.logHeight ? f.logHeight : f.height)};
}

} // namespace reluva::x86
