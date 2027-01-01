// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Tile Puzzle commands, for making games outside the editor.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/tilepuzzle/audio/music.h"
#include "engines/tilepuzzle/audio/sounds.h"
#include "engines/tilepuzzle/editor/game_list.h"
#include "engines/tilepuzzle/editor/pieces.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/packed_game.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/game/check.h"
#include "engines/tilepuzzle/game/solution.h"
#include "engines/tilepuzzle/game/solver.h"
#include "engines/tilepuzzle/render/art.h"
#include "engines/tilepuzzle/render/story_page.h"
#include "engines/tilepuzzle/render/view.h"
#include "engines/tilepuzzle/ui/progress.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tilepuzzle;

int failed(const std::string &what, const std::string &why) {
    std::fprintf(stderr, "%s: %s\n", what.c_str(), why.c_str());
    return 1;
}

int usage(const char *text) {
    std::fprintf(stderr, "usage: reluva-tool tilepuzzle %s\n", text);
    return 2;
}

int writePng(const image::Image &img, const std::filesystem::path &file) {
    const std::vector<uint8_t> png = image::encodePng(img);
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    out.close();
    if (!out)
        return failed(fs::toUtf8(file), "can't be written");
    std::printf("%s\n", fs::toUtf8(file).c_str());
    return 0;
}

// The game in a folder, with its own tiles if it has them.
Error loadGame(const std::filesystem::path &folder, Pack &pack, Art &art) {
    if (Error err = Pack::load(folder, pack))
        return err;
    std::error_code ec;
    return std::filesystem::exists(folder / kTilesFile, ec) ? art.loadSheet(folder / kTilesFile) : Error::success();
}

int cmdNew(int argc, char **argv) {
    if (argc < 3)
        return usage("new <folder> [title]");
    if (Error err = createPack(argv[2], argc > 3 ? argv[3] : "Untitled"))
        return failed(argv[2], err.message);
    std::printf("%s holds a new game: add the folder in the launcher, and open its level editor.\n", argv[2]);
    return 0;
}

// Where a problem is, after what it says.
std::string placesText(const Problem &problem) {
    std::string where;
    for (const Cell &c : problem.cells)
        where += (where.empty() ? " At " : "; ") + std::to_string(c.x) + "," + std::to_string(c.y);
    return where;
}

// What's wrong with the hub, with the chapters, and with the files a game can be played without.
std::vector<std::string> sideProblems(const Pack &pack) {
    std::vector<std::string> problems;
    for (const GameProblem &problem : checkChapters(pack))
        problems.push_back("chapter \"" + pack.chapters[problem.row.index].title + "\": " + problem.text);
    if (pack.hasHub())
        for (const Problem &problem : hubProblems(pack))
            problems.push_back("the hub, " + pack.hub.file + ": " + problem.text + placesText(problem));
    std::set<std::string> tunes{pack.titleTune(), pack.levelTune(Pack::kHub)};
    for (size_t c = 0; c < pack.chapters.size(); ++c)
        tunes.insert(pack.chapterTune(c));
    for (size_t i = 0; i < pack.levels.size(); ++i)
        tunes.insert(pack.levelTune(i));
    std::set<std::string> pictures;
    for (const Tale *tale : pack.tales()) {
        if (!tale->problem.empty())
            problems.push_back(tale->file + ": " + tale->problem);
        else if (tale->story.empty())
            problems.push_back(tale->file + ": there's nothing in it, so it isn't told");
        if (tale->story.music != kNoMusic)
            tunes.insert(tale->story.music);
        for (const StoryPage &page : tale->story.pages)
            pictures.insert(page.picture);
    }
    tunes.erase("");
    pictures.erase("");
    for (const std::string &file : tunes) {
        Tune tune;
        if (!isThere(pack.folder, file))
            problems.push_back(file + ": it isn't there");
        else if (Error err = loadTune(pathOf(pack.folder, file), tune))
            problems.push_back(file + ": " + err.message);
    }
    for (const std::string &file : pictures) {
        Surface picture;
        if (!isThere(pack.folder, file))
            problems.push_back(file + ": it isn't there");
        else if (Error err = loadPicture(pathOf(pack.folder, file), picture))
            problems.push_back(file + ": " + err.message);
    }
    for (const std::string &name : pieceNames(pack.folder)) {
        Level piece;
        if (Error err = loadPiece(pack.folder, name, piece))
            problems.push_back("piece \"" + name + "\": " + err.message);
    }
    for (std::string &problem : Sounds::problems(pack.folder))
        problems.push_back(std::move(problem));
    return problems;
}

int cmdCheck(int argc, char **argv) {
    if (argc < 3)
        return usage("check <game folder>");
    Pack pack;
    Art art;
    if (Error err = loadGame(argv[2], pack, art))
        return failed(argv[2], err.message);
    int bad = 0;
    for (const Pack::Entry &e : pack.levels) {
        const Proof proof = prove(e.level);
        const std::string state = proof.solved ? "beaten in " + timeText(proof.ticks) + ", " + movesText(proof.moves)
                                  : e.level.solution.empty() ? "NOT BEATEN YET"
                                                             : "ITS SOLUTION DOESN'T WORK";
        std::printf("%-32s %-28s %s\n", e.file.c_str(), e.level.title.c_str(), state.c_str());
        bad += proof.solved ? 0 : 1;
        for (const Problem &p : checkLevel(e.level))
            std::printf("    %s%s%s\n", p.fatal ? "can't be won: " : "", p.text.c_str(), placesText(p).c_str());
    }
    const std::vector<std::string> beside = sideProblems(pack);
    for (const std::string &problem : beside)
        std::printf("%s\n", problem.c_str());
    std::printf("%zu levels, %d without a solution that works\n", pack.levels.size(), bad);
    return bad || !beside.empty() ? 1 : 0;
}

int cmdRender(int argc, char **argv) {
    if (argc < 4)
        return usage("render <game folder> <output folder>");
    Pack pack;
    Art art;
    if (Error err = loadGame(argv[2], pack, art))
        return failed(argv[2], err.message);
    std::error_code ec;
    std::filesystem::create_directories(argv[3], ec);
    std::vector<Pack::Entry> all = pack.levels;
    if (pack.hasHub())
        all.push_back(pack.hub);
    for (const Pack::Entry &e : all) {
        image::Image img;
        img.w = e.level.width() * kTileSize;
        img.h = e.level.height() * kTileSize;
        Surface picture;
        picture.create(img.w, img.h, PixelFormat::kCLUT8);
        drawLevel(picture, art, e.level, {{0, 0, img.w, img.h}, {}});
        for (uint8_t c : picture.pixels) {
            const Color rgb = palette()[c];
            img.rgba.insert(img.rgba.end(), {rgb.r, rgb.g, rgb.b, 255});
        }
        std::filesystem::path name = fs::fromUtf8(e.file).stem();
        name += ".png";
        if (writePng(img, std::filesystem::path(argv[3]) / name))
            return 1;
    }
    return 0;
}

int cmdTiles(int argc, char **argv) {
    if (argc < 3)
        return usage("tiles <out.png>");
    return writePng(Art().sheet(), argv[2]);
}

int cmdSolve(int argc, char **argv) {
    if (argc < 3)
        return usage("solve <level file> [most positions] [--write]");
    std::string text;
    Level level;
    if (Error err = readTextFile(argv[2], text))
        return failed(argv[2], err.message);
    if (Error err = parseLevel(text, level))
        return failed(argv[2], err.message);
    size_t most = 300000;
    bool write = false;
    for (int i = 3; i < argc; ++i) {
        if (std::strcmp(argv[i], "--write") == 0)
            write = true;
        else
            most = size_t(tool::parseNumber(argv[i]));
    }
    const SolverResult result = solve(level, most);
    if (result.outcome == SolverResult::Outcome::kUnsolvable)
        return failed(argv[2], "can't be beaten: all " + std::to_string(result.states) + " positions were tried");
    if (result.outcome == SolverResult::Outcome::kUnfinished)
        return failed(argv[2], "no solution in the first " + std::to_string(result.states) + " positions");
    std::printf("%s, %zu positions looked at\n%s\n", movesText(proveRun(level, result.solution).moves).c_str(),
                result.states, result.solution.c_str());
    if (!write)
        return 0;
    level.solution = result.solution;
    if (Error err = writeTextFile(argv[2], writeLevel(level)))
        return failed(argv[2], err.message);
    return 0;
}

int cmdSounds(int argc, char **argv) {
    if (argc < 3)
        return usage("sounds <game folder>");
    int written = 0;
    if (Error err = Sounds::writeOwn(argv[2], written))
        return failed(argv[2], err.message);
    std::printf("%d written to %s\n", written, (std::filesystem::path(argv[2]) / kSoundsFolder).string().c_str());
    return 0;
}

int cmdPack(int argc, char **argv) {
    if (argc < 4)
        return usage("pack <game folder> <file>");
    if (Error err = packGame(argv[2], argv[3]))
        return failed(argv[2], err.message);
    std::printf("%s\n", argv[3]);
    return 0;
}

int cmdUnpack(int argc, char **argv) {
    if (argc < 4)
        return usage("unpack <file> <new folder>");
    std::error_code ec;
    if (std::filesystem::exists(argv[3], ec) && !std::filesystem::is_empty(argv[3], ec))
        return failed(argv[3], "isn't an empty folder");
    if (Error err = unpackGame(argv[2], argv[3]))
        return failed(argv[2], err.message);
    std::printf("%s is in %s\n", Pack::readTitle(argv[3]).c_str(), argv[3]);
    return 0;
}

const tool::Commands kCommands(
    "tilepuzzle",
    {
        {"new", "<folder> [title]", "make a new game with one empty level", cmdNew},
        {"pack", "<game folder> <file>", "put a whole game into one .tilepuzzle file, to send to someone", cmdPack},
        {"unpack", "<file> <new folder>", "make such a file into a game's folder again", cmdUnpack},
        {"check", "<game folder>", "look for mistakes in a game's files, and play each level's solution", cmdCheck},
        {"render", "<game folder> <output folder>", "draw each of a game's levels as a PNG", cmdRender},
        {"tiles", "<out.png>", "write the engine's tiles as a sheet, to draw a game's own tiles.png from", cmdTiles},
        {"sounds", "<game folder>", "write the engine's sounds into a game's folder as WAV files, to be changed there",
         cmdSounds},
        {"solve", "<level file> [most positions] [--write]",
         "search for a small level's solution, and keep it in the file with --write", cmdSolve},
    });

} // namespace
