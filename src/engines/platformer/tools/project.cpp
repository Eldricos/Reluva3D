// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's platformer commands: for making a game's files and
// checking them (docs/engines/platformer/README.md, Using it).

#include "devtools/tool.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/formats/tileset.h"
#include "engines/platformer/formats/words.h"
#include "engines/platformer/frontend/editor_built.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"
#include "engines/platformer/sample/sample_game.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::platformer;
using namespace reluva::tool;

bool writePng(const std::filesystem::path &file, const image::Image &img) {
    if (!writeFile(file, image::encodePng(img))) {
        std::fprintf(stderr, "%s: can't be written\n", file.string().c_str());
        return false;
    }
    return true;
}

// The engine's own art as a game's files, to draw over: tiles.png and
// tiles.ini, sprites.png and sprites.ini.
int cmdExportArt(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool platformer export-art <folder>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const TileSet &tiles = builtinTiles();
    const SpriteSheet &sprites = builtinSprites();
    const std::string tileInfo = writeTileInfo(tiles.info, tiles.groups);
    const std::string frames = writeSpriteFrames(sprites.frames);
    if (!writePng(dir / "tiles.png", tiles.image) || !writePng(dir / "sprites.png", sprites.image) ||
        !writeFile(dir / "tiles.ini", std::vector<uint8_t>(tileInfo.begin(), tileInfo.end())) ||
        !writeFile(dir / "sprites.ini", std::vector<uint8_t>(frames.begin(), frames.end()))) {
        std::fprintf(stderr, "%s: can't be written\n", dir.string().c_str());
        return 1;
    }
    std::printf("%d tiles and %zu sprite frames written to %s\n", tiles.count(), sprites.frames.size(),
                dir.string().c_str());
    return 0;
}

// The engine's own words in English, as a game's lang/<code>.txt is written, to translate.
int cmdExportWords(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool platformer export-words <file.txt>\n");
        return 2;
    }
    const std::string text = englishWordsFile();
    if (!writeFile(argv[2], std::vector<uint8_t>(text.begin(), text.end()))) {
        std::fprintf(stderr, "%s: can't be written\n", argv[2]);
        return 1;
    }
    std::printf("%zu of the engine's words written to %s\n", wordSpecs().size(), argv[2]);
    return 0;
}

// A new game in a folder: the sample game, or with --empty one level to start from, or with --episodes so many
// episodes of one level each.
int cmdNewGame(int argc, char **argv) {
    std::vector<std::string> words;
    bool empty = false;
    int episodes = 0;
    bool good = true;
    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "--empty") == 0)
            empty = true;
        else if (std::strcmp(argv[i], "--episodes") == 0)
            good = good && i + 1 < argc && parseNumber(argv[++i], episodes, 2, kMaxEpisodes);
        else
            words.push_back(argv[i]);
    }
    if (!good || words.empty() || words.size() > 2) {
        std::fprintf(stderr, "usage: reluva-tool platformer new-game <folder> [title] [--empty] [--episodes <2-%d>]\n",
                     kMaxEpisodes);
        return 2;
    }
    empty = empty || episodes > 0;
    const std::filesystem::path dir = words[0];
    if (const Error e = writeNewGame(dir, words.size() > 1 ? words[1] : "", empty, episodes)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::printf("%s written to %s: add the folder to Reluva to play it%s\n", empty ? "A new game" : "The sample game",
                dir.string().c_str(), kEditorBuilt ? ", or open its level editor" : "");
    return 0;
}

bool loadGame(const std::filesystem::path &dir, Project &project) {
    if (const Error e = loadProject(dir, project)) {
        std::fprintf(stderr, "%s: %s\n", dir.string().c_str(), e.message.c_str());
        return false;
    }
    return true;
}

// Reads a game's art and every level and says what Check finds wrong with them.
int cmdCheck(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool platformer check <folder>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    Project project;
    if (!loadGame(dir, project))
        return 1;
    Art art;
    art.setEnemyTypes(project.enemies);
    int problems = 0;
    for (const std::string &problem : art.load(dir)) {
        std::printf("art: %s\n", problem.c_str());
        ++problems;
    }
    for (const std::string &problem : mediaProblems(dir, art, nullptr, &project)) {
        std::printf("art: %s\n", problem.c_str());
        ++problems;
    }
    int count = 0;
    for (const Problem &problem : checkGameFolder(dir, project, art.tiles(), {}, nullptr, &count)) {
        std::printf("%s\n", problem.line().c_str());
        ++problems;
    }
    // Which of the art and sound are the game's own, which the engine's.
    int ownSounds = 0;
    for (int i = 0; i < int(Sfx::kCount); ++i)
        ownSounds += hasOwnSound(dir, Sfx(i)) ? 1 : 0;
    const int frames = int(builtinSprites().frames.size());
    int ownFrames = 0;
    for (const auto &[name, f] : builtinSprites().frames)
        ownFrames += art.ownFrame(name) ? 1 : 0;
    std::printf("art: %d of %d sprite frames and %d of %d sounds the game's own, the rest the engine's; tiles %s\n",
                ownFrames, frames, ownSounds, int(Sfx::kCount), art.ownTiles() ? "the game's own" : "the engine's");
    std::printf("%d levels, %d problems\n", count, problems);
    return problems == 0 ? 0 : 1;
}

// A whole level as a picture, as it is when it starts.
int cmdRender(int argc, char **argv) {
    if (argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool platformer render <folder> <level.lvl> <out.png>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    Project project;
    if (!loadGame(dir, project))
        return 1;
    Art art;
    art.load(dir);
    art.setEnemyTypes(project.enemies);
    // In levels/, else the first episode's folder that has it.
    std::optional<std::filesystem::path> file;
    for (int i = -1; i < int(project.episodes.size()) && !file; ++i) {
        const auto levels = fs::findDirectory(dir, i < 0 ? std::string(kLevelsFolder) : levelsFolder(project, i));
        file = levels ? fs::findFile(*levels, argv[3]) : std::nullopt;
    }
    Level level;
    if (!file) {
        std::fprintf(stderr, "%s isn't in %s's levels/, nor its episodes' folders\n", argv[3], dir.string().c_str());
        return 1;
    }
    if (const Error e = loadLevel(*file, level, art.tiles().count())) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    const World world(level, argv[3], art.tiles(), project, kHard, Carried{});
    Surface surface;
    surface.create(level.width * kTileSize, level.height * kTileSize, PixelFormat::kRGBA32);
    // The level as it's laid, without its weather and darkness over it.
    drawWorld(surface, world, art, Camera{}, true, Effects::kOff);
    image::Image img;
    img.w = surface.w;
    img.h = surface.h;
    img.rgba = surface.pixels;
    if (!writePng(argv[4], img))
        return 1;
    std::printf("%s: %dx%d tiles, %zu objects\n", argv[3], level.width, level.height, level.objects.size());
    return 0;
}

const Commands kCommands("platformer",
                         {
                             {"new-game", "<folder> [title] [--empty] [--episodes <n>]",
                              "write the sample game, Skyseed Valley, into a folder to play and change; with "
                              "--empty, just a game.ini and one level to start a game of one's own from; with "
                              "--episodes, that many episodes of one level each, each after the one before",
                              cmdNewGame},
                             {"check", "<folder>",
                              "read a game's game.ini, art and every level, and say what's wrong with them and "
                              "with the game as a whole, as the editor's Check does",
                              cmdCheck},
                             {"render", "<folder> <level.lvl> <out.png>",
                              "draw a whole level as it is when it starts, every object in it, to a PNG", cmdRender},
                             {"export-art", "<folder>",
                              "write the engine's own tiles and sprites as tiles.png, tiles.ini, sprites.png and "
                              "sprites.ini, to draw over for a game of one's own",
                              cmdExportArt},
                             {"export-words", "<file.txt>",
                              "write the engine's own words, its menus, windows and messages, in English as a "
                              "game's lang/<code>.txt, to translate",
                              cmdExportWords},
                         });

} // namespace
