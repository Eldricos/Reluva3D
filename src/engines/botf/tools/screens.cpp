// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's botf screens: each screen Reluva plays drawn without a
// window, as the engine draws it when opened, with or without a
// translation pack, and its frame checksummed; so the game-files steps see
// a pack's text on the screens, and the English as its own translation
// draw as the game.

#include "common/sha256.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/botf/formats/font.h"
#include "engines/botf/formats/lexicon.h"
#include "engines/botf/game_files.h"
#include "engines/botf/translation.h"
#include "engines/botf/ui/assets.h"
#include "engines/botf/ui/empire_screen.h"
#include "engines/botf/ui/fame_screen.h"
#include "engines/botf/ui/load_save_screen.h"
#include "engines/botf/ui/main_menu.h"
#include "engines/botf/ui/multiplayer_screen.h"
#include "engines/botf/ui/options_screen.h"
#include "engines/botf/ui/setup_screen.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::botf;

namespace {

namespace stdfs = std::filesystem;

constexpr int kScreenW = 800;
constexpr int kScreenH = 600;

std::string frameSum(const Surface &screen) {
    Sha256 sum;
    sum.update(screen.pixels.data(), screen.pixels.size());
    return sum.hexDigest().substr(0, 16);
}

int cmdScreens(int argc, char **argv) {
    if (argc != 3 && !(argc == 5 && std::strcmp(argv[3], "-translation") == 0)) {
        std::fprintf(stderr, "Usage: reluva-tool botf screens <game folder> [-translation <pack folder>]\n");
        return 2;
    }
    const stdfs::path game = argv[2];
    const stdfs::path pack = argc == 5 ? stdfs::path(argv[4]) : stdfs::path();
    std::vector<ContentFolderLayer> layers;
    TranslatedLetters letters;
    std::vector<std::string> told;
    const stdfs::path folder = stdfs::temp_directory_path() / "reluva-botf-screens";
    if (Error e = translateFiles(game, layers, nullptr, pack, folder, letters, &told)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    for (const std::string &line : told)
        std::printf("%s\n", line.c_str());
    const GameFiles files(game, layers);
    const auto stbof = files.find("stbof.res");
    ZipArchive zip;
    if (!stbof || zip.open(*stbof)) {
        std::fprintf(stderr, "No stbof.res in %s\n", game.string().c_str());
        return 1;
    }
    StbofArchive archive(zip, files);
    std::vector<uint8_t> data;
    Lexicon lexicon;
    if (Error e = archive.read("lexicon.dic", data); e || (e = lexicon.load(data, letters.codePage))) {
        std::fprintf(stderr, "lexicon.dic: %s\n", e.message.c_str());
        return 1;
    }
    Assets assets(archive);
    assets.setLettering([&letters](Font &font) { addPackLetters(font, letters); });

    MainMenu menu(assets, lexicon);
    OptionsScreen options(assets, lexicon);
    LoadSaveScreen loading(assets, lexicon);
    FameScreen fame(assets, lexicon);
    MultiplayerScreen multiplayer(assets, lexicon);
    SetupScreen setup(assets, lexicon);
    EmpireScreen empires(assets, lexicon);
    // As the engine opens each from the main menu of a fresh install.
    const std::vector<std::pair<const char *, std::function<Error(Surface &)>>> screens = {
        {"main menu",
         [&](Surface &screen) {
             if (Error e = menu.load())
                 return e;
             menu.draw(screen);
             return Error::success();
         }},
        {"options",
         [&](Surface &screen) {
             if (Error e = options.load())
                 return e;
             options.open(optionsFromIni(files.ini()));
             options.draw(screen);
             return Error::success();
         }},
        {"load game",
         [&](Surface &screen) {
             if (Error e = loading.load())
                 return e;
             loading.open({}, LoadSaveScreen::Mode::kLoad);
             loading.draw(screen);
             return Error::success();
         }},
        {"hall of fame",
         [&](Surface &screen) {
             if (Error e = fame.load())
                 return e;
             fame.open({});
             fame.draw(screen);
             return Error::success();
         }},
        {"multiplayer",
         [&](Surface &screen) {
             if (Error e = multiplayer.load())
                 return e;
             multiplayer.open();
             multiplayer.draw(screen);
             return Error::success();
         }},
        {"game setup",
         [&](Surface &screen) {
             if (Error e = setup.load())
                 return e;
             setup.draw(screen);
             return Error::success();
         }},
        {"empire selection",
         [&](Surface &screen) {
             if (Error e = empires.load())
                 return e;
             empires.draw(screen);
             return Error::success();
         }},
    };
    for (const auto &[name, draw] : screens) {
        Surface screen;
        screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        if (Error e = draw(screen)) {
            std::fprintf(stderr, "%s: %s\n", name, e.message.c_str());
            return 1;
        }
        std::printf("%s: %s\n", name, frameSum(screen).c_str());
    }
    return 0;
}

const tool::Commands
    kCommands("botf",
              {
                  {"screens", "<game folder> [-translation <pack folder>]",
                   "each screen Reluva plays (the main menu, options, load game, the hall of fame, multiplayer, game "
                   "setup, empire selection) drawn without a window as it opens, with a translation pack's text and "
                   "letters where given, and its frame's checksum",
                   cmdScreens},
              });

} // namespace
