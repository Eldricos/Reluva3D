// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Clue: Master Detective commands for what the game's files
// hold: its pictures, its text and its board
// (docs/engines/cluemd/formats/), and the data viewer's pages without a
// window.

#include "common/events.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/cluemd/pages/pages.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::cluemd;
using namespace reluva::tool;

bool failed(const Error &err) {
    if (err)
        std::fprintf(stderr, "%s\n", err.message.c_str());
    return bool(err);
}

bool writePng(const std::filesystem::path &path, const Surface &s) {
    image::Image img;
    img.w = s.w;
    img.h = s.h;
    img.rgba = s.pixels;
    if (writeFile(path, image::encodePng(img)))
        return true;
    std::fprintf(stderr, "can't write %s\n", path.string().c_str());
    return false;
}

// One of the game's files, as one picture: `columns` to a row.
struct Sheet {
    std::string file;
    std::vector<Surface> pictures;
    std::span<const Color> colours;
    int columns = 1;
};

// Reads every picture, and writes each file's as a PNG when a folder is given.
int cmdPictures(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool cluemd pictures <game folder> [output folder]\n");
        return 2;
    }
    std::vector<Sheet> sheets;
    for (const Display display : {Display::kEga, Display::kCga}) {
        Pictures pictures;
        if (failed(loadPictures(argv[2], display, pictures)))
            return 1;
        const std::string extension = display == Display::kEga ? ".EGA" : ".CGA";
        for (int i = 0; i < kScreens; ++i)
            sheets.push_back({screenName(Screen(i)) + extension, {pictures.screens[size_t(i)]}, palette(display), 1});
        sheets.push_back({"CARDS" + extension, pictures.cards, palette(display), 8});
        sheets.push_back({"SPRITES" + extension, pictures.figures, palette(display), kFiguresPerSuspect});
    }
    static constexpr Color kInk[] = {{0, 0, 0}, {255, 255, 255}};
    std::vector<Surface> font;
    if (failed(loadFont(argv[2], font)))
        return 1;
    sheets.push_back({"CHARSET", font, kInk, 16});
    for (const Display display : {Display::kEga, Display::kCga}) {
        ProgramData program;
        if (failed(loadProgramData(argv[2], display, program)))
            return 1;
        const std::string extension = display == Display::kEga ? ".EGA" : ".CGA";
        sheets.push_back({"pointers" + extension,
                          {program.pointers.begin(), program.pointers.end()},
                          palette(display),
                          kPointerShapes});
        const auto pieces = [&](const char *name, int first, int count, int columns) {
            const auto start = program.pieces.begin() + first;
            sheets.push_back({name + extension, {start, start + count}, palette(display), columns});
        };
        pieces("tokens", kToken, kDiceNumber, kSuspects);
        pieces("numbers", kDiceNumber, kDicePanel - kDiceNumber, kDicePanel - kDiceNumber);
        pieces("panels", kDicePanel, kRollingDice - kDicePanel, 1);
        pieces("dice", kRollingDice, kStepToCome - kRollingDice, kStepToCome - kRollingDice);
        pieces("steps", kStepToCome, kPieces - kStepToCome, kPieces - kStepToCome);
    }

    if (argc > 3) {
        std::error_code ec;
        std::filesystem::create_directories(argv[3], ec);
    }
    for (const Sheet &sheet : sheets) {
        const int count = int(sheet.pictures.size());
        const Surface &first = sheet.pictures.front();
        std::printf("%-12s %3d of %dx%d\n", sheet.file.c_str(), count, first.w, first.h);
        if (argc <= 3)
            continue;
        Surface s; // clear where a figure is see-through
        s.create(sheet.columns * first.w, (count + sheet.columns - 1) / sheet.columns * first.h, PixelFormat::kRGBA32);
        drawSheet(s, sheet.pictures, sheet.colours, sheet.columns, 0, 0);
        if (!writePng(std::filesystem::path(argv[3]) / (sheet.file + ".png"), s))
            return 1;
    }
    return 0;
}

void printStrings(const std::string &heading, const std::vector<std::string> &strings) {
    std::printf("%s (%zu)\n", heading.c_str(), strings.size());
    for (const std::string &s : strings) {
        std::string line = s;
        std::ranges::replace_if(line, [](char c) { return c == '\r' || c == '\n'; }, ' ');
        std::printf("  %s\n", line.c_str());
    }
}

// The text in the program, table by table.
int cmdText(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool cluemd text <game folder>\n");
        return 2;
    }
    ProgramData program;
    if (failed(loadProgramData(argv[2], Display::kEga, program)))
        return 1;
    const GameText &text = program.text;
    printStrings("suspects", text.suspects);
    printStrings("introductions", text.introductions);
    printStrings("rooms", text.rooms);
    printStrings("weapons", text.weapons);
    printStrings("players", text.players);
    printStrings("prompts", text.prompts);
    printStrings("remarks", text.remarks);
    printStrings("about", text.about);
    printStrings("messages", text.messages);
    for (const Menu &menu : text.menus)
        printStrings("menu" + menu.title, menu.items);
    return 0;
}

std::string at(int position) {
    return std::to_string(position % Board::kColumns) + "," + std::to_string(position / Board::kColumns);
}

// The board in the program: every place, then each room's tables.
int cmdBoard(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool cluemd board <game folder>\n");
        return 2;
    }
    ProgramData program;
    if (failed(loadProgramData(argv[2], Display::kEga, program)))
        return 1;
    const auto &[text, board, pieces, pointers] = program;
    for (int i = 0; i < Board::kPlaces; ++i) {
        const Board::Place &place = board.places[size_t(i)];
        std::printf("%3d %-14s at %5s, ways to", i, placeName(text, i).c_str(), at(place.position).c_str());
        for (const uint8_t way : place.ways)
            std::printf(" %d", way);
        std::printf("\n");
    }
    for (size_t i = 0; i < board.areas.size(); ++i) {
        std::printf("%s: %s to %s", placeName(text, Board::kFirstRoom + int(i)).c_str(),
                    at(board.areas[i].first).c_str(), at(board.areas[i].last).c_str());
        if (i < board.views.size())
            std::printf("; view from %s", at(board.views[i]).c_str());
        if (i < board.standing.size()) {
            std::printf("; standing at");
            for (const uint16_t position : board.standing[i])
                std::printf(" %s", at(position).c_str());
        }
        std::printf("\n");
    }
    for (const Board::Door &door : board.doors)
        std::printf("from %d in at %s\n", door.place, at(door.inside).c_str());
    return 0;
}

// A key by the name the command takes: a named one, or a letter.
uint32_t keyNamed(const std::string &name) {
    const std::pair<const char *, uint32_t> names[] = {
        {"left", key::kLeft},   {"right", key::kRight},   {"up", key::kUp},     {"down", key::kDown},
        {"pgup", key::kPageUp}, {"pgdn", key::kPageDown}, {"home", key::kHome}, {"end", key::kEnd}};
    for (const auto &[n, k] : names)
        if (name == n)
            return k;
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : key::kUnknown;
}

int cmdPage(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool cluemd page <game folder> <page> <out.png> [key...]\n"
                             "  pages: screens cards figures font text board\n"
                             "  keys: left right up down pgup pgdn home end, or a letter; at<x>,<y> clicks there\n");
        return 2;
    }
    ViewerData data;
    if (failed(data.load(argv[2])))
        return 1;
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    const std::vector<std::unique_ptr<Page>> pages = makePages(screen, data);
    const auto page = std::ranges::find_if(
        pages, [&](const std::unique_ptr<Page> &p) { return text::equalsIgnoreCase(argv[3], p->name()); });
    if (page == pages.end()) {
        std::fprintf(stderr, "no page %s\n", argv[3]);
        return 2;
    }
    for (int i = 5; i < argc; ++i) {
        int x = 0;
        int y = 0;
        if (std::sscanf(argv[i], "at%d,%d", &x, &y) == 2) {
            (*page)->handleClick(x, y);
            continue;
        }
        const uint32_t k = keyNamed(argv[i]);
        if (k == key::kUnknown) {
            std::fprintf(stderr, "no key %s\n", argv[i]);
            return 2;
        }
        (*page)->handleKey(k);
    }
    (*page)->draw();
    return writePng(argv[4], screen) ? 0 : 1;
}

const Commands kCommands(
    "cluemd",
    {
        {"pictures", "<game folder> [output folder]",
         "read every screen, card, figure, letter and pointer, for EGA and CGA (and write each file's as a PNG)",
         cmdPictures},
        {"text", "<game folder>", "the text in EGACLUE.EXE, table by table", cmdText},
        {"board", "<game folder>", "the board in EGACLUE.EXE: its places, the ways between them, and its rooms",
         cmdBoard},
        {"page", "<game folder> <page> <out.png> [key...]",
         "draw one of the data viewer's pages, after the keys given (run it alone for the pages and keys)", cmdPage},
    });

} // namespace
