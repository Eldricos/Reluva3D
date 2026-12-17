// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/system_fonts.h"

#include "common/fs.h"

#include <cstdlib>

namespace reluva::ttf {

std::vector<std::filesystem::path> systemFontFiles(const std::string &face, bool bold) {
    const std::string n = fs::toLower(face);
    // The file's name on Windows, on macOS, from the core fonts packages
    // (as named there and in lower case), and Liberation's, with the folder
    // Liberation's packages put it in besides the shared ones.
    struct Names {
        const char *win;
        const char *mac;
        const char *core;
        const char *coreLower;
        const char *liberation;
        const char *liberationFolder;
    };
    Names f;
    if (n == "arial")
        f = bold ? Names{"arialbd.ttf", "Arial Bold.ttf",          "Arial_Bold.ttf",
                         "arialbd.ttf", "LiberationSans-Bold.ttf", "/usr/share/fonts/liberation-sans"}
                 : Names{"arial.ttf",
                         "Arial.ttf",
                         "Arial.ttf",
                         "arial.ttf",
                         "LiberationSans-Regular.ttf",
                         "/usr/share/fonts/liberation-sans"};
    else if (n == "times new roman")
        f = bold ? Names{"timesbd.ttf", "Times New Roman Bold.ttf", "Times_New_Roman_Bold.ttf",
                         "timesbd.ttf", "LiberationSerif-Bold.ttf", "/usr/share/fonts/liberation-serif"}
                 : Names{"times.ttf", "Times New Roman.ttf",         "Times_New_Roman.ttf",
                         "times.ttf", "LiberationSerif-Regular.ttf", "/usr/share/fonts/liberation-serif"};
    else if (n == "courier new")
        f = bold ? Names{"courbd.ttf", "Courier New Bold.ttf",    "Courier_New_Bold.ttf",
                         "courbd.ttf", "LiberationMono-Bold.ttf", "/usr/share/fonts/liberation-mono"}
                 : Names{"cour.ttf",
                         "Courier New.ttf",
                         "Courier_New.ttf",
                         "cour.ttf",
                         "LiberationMono-Regular.ttf",
                         "/usr/share/fonts/liberation-mono"};
    else
        return {};
    std::vector<std::filesystem::path> out;
    for (const char *var : {"WINDIR", "SystemRoot"})
        if (const char *dir = std::getenv(var))
            out.push_back(std::filesystem::path(dir) / "Fonts" / f.win);
    for (const char *dir : {"/System/Library/Fonts/Supplemental", "/Library/Fonts"})
        out.push_back(std::filesystem::path(dir) / f.mac);
    if (const char *home = std::getenv("HOME"))
        out.push_back(std::filesystem::path(home) / "Library/Fonts" / f.mac);
    for (const char *dir :
         {"/usr/share/fonts/truetype/msttcorefonts", "/usr/share/fonts/msttcore", "/usr/share/fonts/msttcorefonts"})
        out.push_back(std::filesystem::path(dir) / f.core);
    for (const char *dir : {"/usr/share/fonts/TTF", "/usr/share/fonts/truetype/msttcorefonts"})
        out.push_back(std::filesystem::path(dir) / f.coreLower);
    for (const char *dir :
         {"/usr/share/fonts/truetype/liberation", "/usr/share/fonts/truetype/liberation2", f.liberationFolder,
          "/usr/share/fonts/liberation", "/usr/share/fonts/TTF", "/usr/local/share/fonts"})
        out.push_back(std::filesystem::path(dir) / f.liberation);
    return out;
}

} // namespace reluva::ttf
