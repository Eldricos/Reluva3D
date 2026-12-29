// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Phoenix VR command that plays a level without a window,
// from a list of moves: to walk through a level and see what it reports.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/phoenixvr/game/game.h"
#include "engines/phoenixvr/translation.h"
#include "image/image.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::phoenixvr;

constexpr float kDegree = 3.14159265f / 180;

// What a move changed, said after it: the warp, the panel, the message, the hand and the items.
struct Seen {
    std::string warp;
    int panel = -2;
    std::string message;
    std::string held;
    std::vector<std::string> items;
    // With `trace`, each click's screen point and the view, so the moves can be made again by hand.
    bool tracing = false;
    // With `sounds`, each sound and music started.
    bool listingSounds = false;
};

std::vector<std::string> itemNames(const Game &g) {
    std::vector<std::string> names;
    for (const Item &item : g.inventory().shown())
        names.push_back(item.name);
    return names;
}

void report(Game &g, Seen &seen) {
    for (const std::string &r : g.takeReports())
        std::printf("  ! %s\n", r.c_str());
    const std::string warp = g.warp() ? g.warp()->picture : "";
    if (warp != seen.warp)
        std::printf("  -> %s\n", warp.c_str());
    if (g.panels().current() != seen.panel)
        std::printf("  panel %d\n", g.panels().current());
    if (g.messages().text() != seen.message && !g.messages().text().empty())
        std::printf("  \"%s\"\n", g.messages().text().c_str());
    const Item *held = g.inventory().held();
    const std::string hand = held ? held->name : "";
    if (hand != seen.held)
        std::printf("  hand: %s\n", hand.empty() ? "nothing" : hand.c_str());
    const std::vector<std::string> items = itemNames(g);
    for (const std::string &name : items)
        if (std::find(seen.items.begin(), seen.items.end(), name) == seen.items.end())
            std::printf("  + %s\n", name.c_str());
    for (const std::string &name : seen.items)
        if (std::find(items.begin(), items.end(), name) == items.end())
            std::printf("  - %s\n", name.c_str());
    for (const std::string &started : g.sounds().takeStarted())
        if (seen.listingSounds)
            std::printf("  %s\n", started.c_str());
    seen = {warp, g.panels().current(), g.messages().text(), hand, items, seen.tracing, seen.listingSounds};
}

void run(Game &g, Seen &seen, float seconds) {
    for (float t = 0; t < seconds && !g.ended(); t += Game::kStepSeconds)
        g.step(false);
    report(g, seen);
}

void click(Game &g, Seen &seen) {
    if (seen.tracing)
        std::printf("  click at %.0f %.0f, the view at yaw %.1f, pitch %.1f, the pointer at %.2f %.2f, mode %d, "
                    "spot %d, in %s\n",
                    double((g.look().pointerX() + 1) * Game::kWidth / 2),
                    double((g.look().pointerY() + 1) * Game::kHeight / 2), double(g.look().view().yaw / kDegree),
                    double(g.look().view().pitch / kDegree), double(g.look().pointerYaw() / kDegree),
                    double(g.look().pointerPitch() / kDegree), int(g.look().mode()), g.spotUnderPointer(),
                    g.warp() ? g.warp()->picture.c_str() : "-");
    g.setButtons(true, false);
    g.step(true);
    g.setButtons(false, false);
    report(g, seen);
    run(g, seen, 0.5f);
}

void listSpots(const Game &g) {
    for (size_t n = 0; n < g.spots().size(); n++) {
        const HotSpot &s = g.spots()[n];
        const Test *test = g.warp() ? g.warp()->test(int(n)) : nullptr;
        std::printf("  %zu: yaw %.0f to %.0f, pitch %.0f to %.0f%s\n", n, s.yaw0 / kDegree, s.yaw1 / kDegree,
                    s.pitch0 / kDegree, s.pitch1 / kDegree, test ? "" : " (no test)");
    }
}

bool spotMiddle(const HotSpot &s, float &yaw, float &pitch) {
    float from = 0;
    float to = 0;
    s.yawSpan(from, to);
    yaw = std::fmod((from + to) / 2, 2 * 3.14159265f);
    pitch = (s.pitch0 + s.pitch1) / 2;
    return true;
}

// Points at (x, y) on the screen, the view kept if it can be.
void pointAtScreen(Game &g, float x, float y) {
    float yaw = 0;
    float pitch = 0;
    viewDirection(g.look().view(), Game::kWidth, Game::kHeight, x, y, yaw, pitch);
    g.pointAt(yaw, pitch);
    g.step(false);
}

// Pressed at the first point, moved to the second a few pixels a step, let go: a drag over the griddlers.
void drag(Game &g, Seen &seen, float x0, float y0, float x1, float y1) {
    if (seen.tracing)
        std::printf("  drag from %.0f %.0f to %.0f %.0f\n", double(x0), double(y0), double(x1), double(y1));
    pointAtScreen(g, x0, y0);
    g.setButtons(true, false);
    g.step(true);
    const int steps = std::max(1, int(std::max(std::abs(x1 - x0), std::abs(y1 - y0)) / 4));
    for (int n = 1; n <= steps; n++)
        pointAtScreen(g, x0 + (x1 - x0) * float(n) / float(steps), y0 + (y1 - y0) * float(n) / float(steps));
    g.setButtons(false, false);
    g.step(false);
    report(g, seen);
}

// Clicks an item's cell in the inventory open, its rows moved by the arrows until it's shown.
bool clickCell(Game &g, Seen &seen, const std::string &name) {
    const Item *item = g.inventory().find(name);
    if (!item || item->cell < 0 || (item->state & (Item::kUsedUp | Item::kInvisible)))
        return false;
    for (;;) {
        const int row = item->cell / Inventory::kColumns - g.inventory().scroll();
        if (row >= 0 && row < Inventory::kRows)
            break;
        const Button *arrow = g.panels().findButton(row < 0 ? "arrow2" : "arrow");
        const int was = g.inventory().scroll();
        if (!arrow)
            return false;
        pointAtScreen(g, float(arrow->x), float(arrow->y));
        click(g, seen);
        if (g.inventory().scroll() == was)
            return false;
    }
    const int slot = item->cell - g.inventory().scroll() * Inventory::kColumns;
    const Inventory::Rect r = Inventory::slotRect(slot);
    pointAtScreen(g, float(r.left + r.right) / 2, float(r.top + r.bottom) / 2);
    click(g, seen);
    return true;
}

// Takes an item in the hand as a player does: the inventory opened by its button, wherever the panel
// has it, the item's cell clicked, and the inventory closed by its own. With `onto`, the item in the
// hand is then put to that one, in the inventory, as the torches are made.
// Prints the middle of the screen's points in hot spot n, as the view stands: where a click on it goes.
void where(const Game &g, size_t n) {
    double sumX = 0;
    double sumY = 0;
    int count = 0;
    for (int y = 0; y < Game::kHeight; y += 2)
        for (int x = 0; x < Game::kWidth; x += 2) {
            float yaw = 0;
            float pitch = 0;
            viewDirection(g.look().view(), Game::kWidth, Game::kHeight, float(x), float(y), yaw, pitch);
            if (g.spots()[n].contains(yaw, pitch)) {
                sumX += x;
                sumY += y;
                count++;
            }
        }
    const double yaw = g.look().view().yaw / kDegree;
    const double pitch = g.look().view().pitch / kDegree;
    if (count)
        std::printf("  %zu: at (%.0f, %.0f), the view at yaw %.6f, pitch %.6f\n", n, sumX / count, sumY / count, yaw,
                    pitch);
    else
        std::printf("  %zu: not on the screen, the view at yaw %.6f, pitch %.6f\n", n, yaw, pitch);
}

// Clicks the frame's notebook button: the general menu, the warp and the screen kept for a save.
bool openMenu(Game &g, Seen &seen) {
    const Button *button = g.panels().findButton("notebook");
    if (!button)
        return false;
    pointAtScreen(g, float(button->x), float(button->y));
    click(g, seen);
    return g.panels().current() == Panels::kGeneralMenu;
}

// Clicks the shown panel's button of that name, which should show `panel`.
bool openPanel(Game &g, Seen &seen, const std::string &name, int panel) {
    const Button *button = g.panels().findButton(name);
    if (!button)
        return false;
    pointAtScreen(g, float(button->x), float(button->y));
    click(g, seen);
    return g.panels().current() == panel;
}

// Clicks a panel's hot spot 0, its way out.
void closePanel(Game &g, Seen &seen) {
    if (g.spots().empty())
        return;
    float yaw = 0;
    float pitch = 0;
    spotMiddle(g.spots()[0], yaw, pitch);
    g.pointAt(yaw, pitch);
    g.step(false);
    click(g, seen);
}

bool hold(Game &g, Seen &seen, const std::string &name, const std::string &onto = {}) {
    const Item *item = g.inventory().find(name);
    if (!item || item->cell < 0 || (item->state & (Item::kUsedUp | Item::kInvisible)))
        return false;
    const Button *button = g.panels().findButton("inventory");
    if (!button)
        return false;
    pointAtScreen(g, float(button->x), float(button->y));
    click(g, seen);
    if (g.panels().current() != Panels::kInventory)
        return false;
    // What's in the hand put back on its cell first: on another's, a click does nothing.
    if (const Item *held = g.inventory().held(); held && held->name != name) {
        const std::string back = held->name;
        if (!clickCell(g, seen, back))
            return false;
    }
    if (!clickCell(g, seen, name))
        return false;
    if (!onto.empty() && !clickCell(g, seen, onto))
        return false;
    if (g.spots().empty())
        return false;
    closePanel(g, seen);
    return true;
}

// Points at the middle of what a warp sprite slot shows, as it's on the screen now.
bool pointAtSprite(Game &g, int slot) {
    const Shown *shown = g.sprites().slot(true, slot);
    const image::Image *picture = shown ? g.sprites().picture(*shown) : nullptr;
    if (!picture)
        return false;
    // Turned to it first, so that it's in sight.
    g.pointAt(shown->x, shown->y);
    g.step(false);
    float x = 0;
    float y = 0;
    if (!screenPoint(g.look().view(), Game::kWidth, Game::kHeight, shown->x, shown->y, x, y))
        return false;
    const Sprite *sprite = g.sprites().at(shown->sprite);
    pointAtScreen(g, std::floor(x) - float(sprite->hotX) + float(picture->w) / 2,
                  std::floor(y) - float(sprite->hotY) + float(picture->h) / 2);
    return true;
}

bool writeShot(const Game &g, const std::string &file) {
    Surface screen;
    screen.create(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32);
    g.draw(screen);
    image::Image picture{screen.w, screen.h, screen.pixels};
    const std::vector<uint8_t> png = image::encodePng(picture);
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    return bool(out);
}

// One move; false if it isn't one.
bool move(Game &g, Seen &seen, const std::string &line) {
    std::istringstream in(line);
    std::string verb;
    in >> verb;
    if (verb.empty() || verb[0] == '#')
        return true;
    std::printf("> %s\n", line.c_str());
    if (verb == "spots") {
        listSpots(g);
    } else if (verb == "click") {
        size_t n = 0;
        if (!(in >> n) || n >= g.spots().size())
            return false;
        float yaw = 0;
        float pitch = 0;
        spotMiddle(g.spots()[n], yaw, pitch);
        g.pointAt(yaw, pitch);
        g.step(false);
        if (g.spotUnderPointer() != int(n))
            std::printf("  ! the pointer is over %d, not %zu\n", g.spotUnderPointer(), n);
        click(g, seen);
    } else if (verb == "point" || verb == "screen") {
        float a = 0;
        float b = 0;
        std::string also;
        if (!(in >> a >> b))
            return false;
        in >> also;
        if (verb == "point") {
            g.pointAt(a * kDegree, b * kDegree);
            g.step(false);
        } else {
            pointAtScreen(g, a, b);
        }
        if (also == "click")
            click(g, seen);
        else
            report(g, seen);
    } else if (verb == "drag") {
        float x0 = 0;
        float y0 = 0;
        float x1 = 0;
        float y1 = 0;
        if (!(in >> x0 >> y0 >> x1 >> y1))
            return false;
        drag(g, seen, x0, y0, x1, y1);
    } else if (verb == "face") {
        size_t n = 0;
        if (!(in >> n) || n >= g.spots().size())
            return false;
        float yaw = 0;
        float pitch = 0;
        spotMiddle(g.spots()[n], yaw, pitch);
        g.pointAt(yaw, pitch);
        run(g, seen, 0.5f);
    } else if (verb == "nudge") {
        // The same move of the mouse each of n steps, the view and the pointer after each,
        // for comparing with the original's `nudge` and `watch`; then m steps more watched.
        int dx = 0;
        int dy = 0;
        int n = 0;
        int more = 0;
        if (!(in >> dx >> dy >> n))
            return false;
        in >> more;
        for (int i = 0; i < n + more; i++) {
            if (i < n)
                g.moveMouse(dx, dy);
            g.step(false);
            std::printf("  step %d: view %.6f %.6f pointer %.6f %.6f\n", i + 1, double(g.look().view().yaw),
                        double(g.look().view().pitch), double(g.look().pointerX()), double(g.look().pointerY()));
        }
    } else if (verb == "original") {
        // The original's Windows folder, for the saves' sounds (the launcher's Original game's folder).
        std::string folder;
        std::getline(in >> std::ws, folder);
        g.setOriginalFolder(folder);
    } else if (verb == "trace") {
        seen.tracing = true;
    } else if (verb == "sounds") {
        seen.listingSounds = true;
    } else if (verb == "pointer") {
        // Which of the pointers is shown, by its number, for comparing with the original's.
        int shown = -1;
        for (int n = 0; n < Pointers::kCount; n++)
            if (g.pointers().pointer(n) && g.pointers().pointer(n) == g.pointers().shown(g.over()))
                shown = n;
        std::printf("  the pointer at (%.0f, %.0f), pointer %d%s\n",
                    double((g.look().pointerX() + 1) * Game::kWidth / 2),
                    double((g.look().pointerY() + 1) * Game::kHeight / 2), shown, g.over() ? ", over a hot spot" : "");
    } else if (verb == "where") {
        size_t n = 0;
        if (!(in >> n) || n >= g.spots().size())
            return false;
        where(g, n);
    } else if (verb == "wait") {
        float seconds = 0;
        if (!(in >> seconds))
            return false;
        run(g, seen, seconds);
    } else if (verb == "goto") {
        std::string warp;
        in >> warp;
        if (!g.goTo(warp))
            std::printf("  ! no warp %s\n", warp.c_str());
        run(g, seen, 0.5f);
    } else if (verb == "var") {
        std::string name;
        float value = 0;
        in >> name;
        if (in >> value)
            g.interpreter().setVariable(name, value);
        const std::optional<float> v = g.interpreter().variable(name);
        if (v)
            std::printf("  %s = %g\n", name.c_str(), double(*v));
        else
            std::printf("  ! no variable %s\n", name.c_str());
    } else if (verb == "sprite") {
        int slot = 0;
        std::string also;
        if (!(in >> slot))
            return false;
        in >> also;
        if (!pointAtSprite(g, slot))
            std::printf("  ! nothing in warp sprite slot %d\n", slot);
        else if (also == "click")
            click(g, seen);
        else
            report(g, seen);
    } else if (verb == "key") {
        // A letter or digit, or a Windows key code.
        std::string name;
        in >> name;
        const int code = name.size() == 1 ? std::toupper(static_cast<unsigned char>(name[0])) : std::atoi(name.c_str());
        g.setKey(code, true);
        g.step(false);
        g.setKey(code, false);
        run(g, seen, 0.5f);
    } else if (verb == "hold") {
        std::string name;
        in >> name;
        if (!hold(g, seen, name))
            std::printf("  ! couldn't take %s in the hand\n", name.c_str());
    } else if (verb == "put") {
        std::string name;
        std::string onto;
        in >> name >> onto;
        if (!hold(g, seen, name, onto))
            std::printf("  ! couldn't put %s to %s\n", name.c_str(), onto.c_str());
    } else if (verb == "items") {
        for (const Item &item : g.inventory().shown())
            std::printf("  %s: cell %d, state %d\n", item.name.c_str(), item.cell, item.state);
    } else if (verb == "shot") {
        std::string file;
        in >> file;
        if (!writeShot(g, file))
            std::printf("  ! couldn't write %s\n", file.c_str());
    } else if (verb == "save" || verb == "load") {
        int n = 0;
        if (!(in >> n))
            return false;
        // A save is made from the general menu, the warp it was opened from kept, so it's opened first; a
        // load from the loading menu over it, the two closed by the load.
        if (!openMenu(g, seen))
            std::printf("  ! couldn't open the general menu\n");
        else if (verb == "load" && !openPanel(g, seen, "b_load", Panels::kLoad))
            std::printf("  ! couldn't open the loading menu\n");
        const Error err = verb == "save" ? g.save(n) : g.load(n);
        if (verb == "save")
            closePanel(g, seen);
        if (err)
            std::printf("  ! %s\n", err.message.c_str());
        run(g, seen, 0.5f);
    } else {
        return false;
    }
    return true;
}

// Plays one level's moves; true if the level ended.
bool playLevel(Game &g, Seen &seen, std::istream &moves) {
    run(g, seen, 1);
    std::string line;
    while (!g.ended() && std::getline(moves, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!move(g, seen, line))
            std::printf("  ! not a move: %s\n", line.c_str());
    }
    return g.ended();
}

int cmdPlay(int argc, char **argv) {
    // -translation <pack>: its files over the game's, as the engine lays them.
    std::filesystem::path pack;
    if (argc >= 4 && std::string_view(argv[2]) == "-translation") {
        pack = argv[3];
        argv += 2;
        argc -= 2;
    }
    if (argc < 4) {
        std::fprintf(stderr, "play [-translation <pack>] <game folder> <level> [moves file...]\n");
        return 2;
    }
    Game g;
    const std::filesystem::path release = argv[2];
    std::vector<ContentFolderLayer> layers;
    if (!pack.empty()) {
        std::map<std::string, std::string> tips;
        std::vector<std::string> told;
        const std::filesystem::path written = std::filesystem::temp_directory_path() / "reluva-play-translation";
        if (Error err = translateFiles(release, layers, nullptr, pack, written, tips, &told)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        std::printf("translated: %zu file folder(s), %zu tip(s)\n", layers.size(), tips.size());
        g.setTips(std::move(tips));
    }
    const Folder files(release, std::move(layers));
    const std::filesystem::path saves = std::filesystem::temp_directory_path() / "reluva-play-saves";
    std::filesystem::create_directories(saves);
    g.setSaveFolder(saves);
    g.newGame();
    std::string level = argv[3];
    // Each file of moves after the first is the next level's, which starts as the game starts it once
    // the one before has ended (0x40b580).
    for (int n = 4; n == 4 || n < argc; n++) {
        if (Error err = g.start(files, level)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        // The main menu's buttons are the program's own panel, shown over its script as the game does (0x40b470).
        if (level.empty())
            g.display(Panels::kMainMenu, true);
        std::printf("%s\n", level.c_str());
        Seen seen;
        bool ended = false;
        if (n < argc) {
            std::ifstream file(argv[n]);
            if (!file) {
                std::fprintf(stderr, "%s: can't be read\n", argv[n]);
                return 1;
            }
            ended = playLevel(g, seen, file);
        } else {
            ended = playLevel(g, seen, std::cin);
        }
        if (!ended) {
            std::printf("the level goes on\n");
            return 0;
        }
        if (g.quitAsked()) {
            std::printf("the game ended\n");
            return 0;
        }
        g.endLevel();
        std::printf("the level ended; kept for the next:");
        for (const std::string &name : itemNames(g))
            std::printf(" %s", name.c_str());
        std::printf("\n");
        if (g.level() + 1 >= Game::kLevels)
            break;
        level = "level" + std::to_string(g.level() + 2);
    }
    return 0;
}

const reluva::tool::Commands kCommands(
    "phoenixvr",
    {
        {"play", "[-translation <pack>] <game folder> <level> [moves file...]",
         "play a level without a window (a translation pack's text over the game's), and with more files the levels after it, from moves read one a line (spots, click <n>, point <yaw> <pitch> [click], "
         "screen <x> <y> [click], face <n>, where <n>, pointer, trace, sounds, drag <x0> <y0> <x1> <y1>, nudge <dx> <dy> <n> [more], original <windows folder>, wait <s>, hold <item>, put <item> <onto>, sprite <slot> [click], key <key>, goto <warp>, var <name> [value], items, shot <file.png>, save <n>, load "
         "<n>), saying what each changed",
         cmdPlay},
    });

} // namespace
