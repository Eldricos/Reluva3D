// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Birth of the Federation commands for the
// game-files test (tests/engines/botf/gamedata.cmake): every file read,
// every saved game written back, and the game and the data viewer run
// headless, each printing what a record can compare.

#include "common/headless_system.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/botf/formats/alt_res.h"
#include "engines/botf/formats/animation.h"
#include "engines/botf/formats/data_table.h"
#include "engines/botf/formats/font.h"
#include "engines/botf/formats/lexicon.h"
#include "engines/botf/formats/menu_file.h"
#include "engines/botf/formats/save_game.h"
#include "engines/botf/formats/snd_archive.h"
#include "engines/botf/formats/text_table.h"
#include "engines/botf/formats/window_layout.h"
#include "engines/botf/game/game_state.h"
#include "engines/botf/game_files.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "image/image.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::botf;

// FNV-1a, 64 bits: the same on every machine.
struct Hash {
    uint64_t h = 0xcbf29ce484222325ull;
    void bytes(const uint8_t *p, size_t n) {
        for (size_t i = 0; i < n; ++i)
            h = (h ^ p[i]) * 0x100000001b3ull;
    }
    std::string hex() const {
        char s[17];
        std::snprintf(s, sizeof s, "%016llx", static_cast<unsigned long long>(h));
        return s;
    }
};

std::vector<uint8_t> fileBytes(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The game in the folder, printed; or says there's none.
bool findGame(const std::filesystem::path &dir, DetectedGame &game) {
    const MetaEngine *engine = findEngine("botf");
    const std::vector<DetectedGame> found = engine ? engine->detect(dir) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No Birth of the Federation in %s\n", dir.string().c_str());
        return false;
    }
    game = found.front();
    std::printf("game: %s %s (%s)\n", game.gameId.c_str(), game.description.c_str(), game.language.c_str());
    return true;
}

// Counts what a kind of file came to, and lists what failed.
struct Tally {
    std::map<std::string, int> read;
    std::vector<std::string> failed;
    Hash hash;

    void add(const std::string &kind, const std::string &name, const Error &err,
             const std::vector<uint8_t> &decoded = {}) {
        if (err) {
            failed.push_back(kind + " " + name + ": " + err.message);
            return;
        }
        ++read[kind];
        hash.bytes(reinterpret_cast<const uint8_t *>(name.data()), name.size());
        hash.bytes(decoded.data(), decoded.size());
    }
};

// stbof.res's files, each by its reader: pictures, animations, fonts,
// text tables, layouts, menus, the lexicon and the data tables.
void checkStbof(const ZipArchive &stbof, Tally &tally) {
    std::vector<std::string> names = stbof.list();
    std::sort(names.begin(), names.end());
    for (const std::string &name : names) {
        const std::string n = lower(name);
        const std::string ext = n.size() > 4 ? n.substr(n.size() - 4) : "";
        std::vector<uint8_t> data;
        if (Error err = stbof.read(name, data)) {
            tally.add("file", name, err);
            continue;
        }
        if (ext == ".tga") {
            image::Image img;
            const Error err = image::decode(data, img);
            tally.add("picture", name, err, img.rgba);
        } else if (ext == ".ani") {
            Animation ani;
            const Error err = readAnimation(data, ani);
            tally.add("animation", name, err);
        } else if (ext == ".fnt") {
            Font font;
            tally.add("font", name, font.load(data));
        } else if (ext == ".tdb") {
            TextTable table;
            tally.add("text table", name, table.load(data));
        } else if (ext == ".wdf") {
            WindowLayout layout;
            const Error err = layout.load(data);
            tally.add("layout", name, err);
            // Widgets past the ones the counts cover, which the game
            // doesn't read (docs/engines/botf/formats/wdf.md).
            if (!err && layout.used() < data.size())
                ++tally.read["layout with leftovers"];
        } else if (ext == ".mnu") {
            MenuFile menu;
            tally.add("menu", name, menu.load(data));
        } else if (n == "lexicon.dic") {
            Lexicon lexicon;
            tally.add("lexicon", name, lexicon.load(data));
        }
    }
    for (const TableLayout &layout : tableLayouts()) {
        if (!stbof.has(layout.file))
            continue;
        std::vector<uint8_t> data;
        std::vector<uint8_t> descriptions;
        Error err = stbof.read(layout.file, data);
        if (!err && layout.descriptions && stbof.has(layout.descriptions))
            err = stbof.read(layout.descriptions, descriptions);
        DataTable table;
        if (!err)
            err = table.load(layout, std::move(data), std::move(descriptions));
        tally.add("data table", layout.file, err);
    }
}

// Every file of stbof.res, alt.res and the .snd archives read and decoded.
int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool botf check <game folder>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    DetectedGame game;
    if (!findGame(dir, game))
        return 1;
    const GameFiles files(dir);
    Tally tally;
    ZipArchive stbof;
    const auto stbofPath = files.find("stbof.res");
    if (Error err = stbofPath ? stbof.open(*stbofPath) : Error::fail("not found"))
        tally.add("archive", "stbof.res", err);
    else
        checkStbof(stbof, tally);
    if (const auto altPath = files.find("alt.res")) {
        AltResArchive alt;
        if (Error err = alt.open(*altPath)) {
            tally.add("archive", "alt.res", err);
        } else {
            for (const auto &entry : alt.entries()) {
                std::vector<uint8_t> data;
                const Error err = alt.read(entry, data);
                tally.add("alt.res file", entry.name, err, data);
            }
        }
    }
    for (const std::string &name : std::vector<std::string>{"sfx.snd", "english.snd", "german.snd", "music.snd"}) {
        const auto path = files.find(name);
        if (!path) {
            std::printf("%s: not here\n", name.c_str());
            continue;
        }
        SndArchive snd;
        if (Error err = snd.open(*path, name == "music.snd")) {
            tally.add("archive", name, err);
            continue;
        }
        for (size_t i = 0; i < snd.entries().size(); ++i) {
            audio::Sound sound;
            const Error err = snd.decode(i, 22050, sound);
            tally.add(name + " sound", std::to_string(i), err);
        }
    }
    for (const auto &[kind, count] : tally.read)
        std::printf("%s: %d\n", kind.c_str(), count);
    for (const std::string &failure : tally.failed)
        std::printf("FAILED %s\n", failure.c_str());
    std::printf("read: %d failed, checksum %s\n", int(tally.failed.size()), tally.hash.hex().c_str());
    return tally.failed.empty() ? 0 : 1;
}

// The install's saved games (.sav, any case, the empty ones left out),
// sorted by name.
std::vector<std::filesystem::path> savesIn(const std::filesystem::path &dir) {
    std::vector<std::filesystem::path> saves;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec))
        if (entry.is_regular_file(ec) && lower(entry.path().extension().string()) == ".sav" && entry.file_size(ec) > 0)
            saves.push_back(entry.path());
    std::sort(saves.begin(), saves.end(),
              [](const auto &a, const auto &b) { return lower(a.filename().string()) < lower(b.filename().string()); });
    return saves;
}

// Every saved game read into a game state and written back: each one's
// name, turn and empire, and whether the file written is the same.
int cmdSaves(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool botf saves <game folder>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    const std::filesystem::path out = std::filesystem::temp_directory_path() / "reluva-botf-saves";
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    int failed = 0;
    int same = 0;
    const auto saves = savesIn(dir);
    for (const auto &path : saves) {
        const std::string file = lower(path.filename().string());
        SaveSummary summary;
        GameState state;
        Error err = readSaveSummary(path, summary);
        if (!err)
            err = GameState::load(path, state);
        const std::filesystem::path written = out / file;
        if (!err)
            err = state.save(written);
        if (err) {
            std::printf("FAILED %s: %s\n", file.c_str(), err.message.c_str());
            ++failed;
            continue;
        }
        const bool unchanged = fileBytes(path) == fileBytes(written);
        same += unchanged ? 1 : 0;
        failed += unchanged ? 0 : 1;
        std::printf("%s: \"%s\", turn %d, empire %d, written back %s\n", file.c_str(), summary.description.c_str(),
                    summary.turn, summary.empire, unchanged ? "unchanged" : "CHANGED");
    }
    std::filesystem::remove_all(out, ec);
    std::printf("saves: %d, %d unchanged, %d failed\n", int(saves.size()), same, failed);
    return failed ? 1 : 0;
}

// The headless System with a player: events at given times. It keeps a
// checksum of every screen shown, and with a folder for them, writes one
// a second as a PNG.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    Hash screens;
    int shown = 0;
    std::vector<std::string> titles;
    std::filesystem::path shots;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        screens.bytes(s.pixels.data(), s.pixels.size());
        shown++;
        if (!shots.empty() && getMillis() / 1000 != _lastShot) {
            _lastShot = getMillis() / 1000;
            image::Image img;
            img.w = s.w;
            img.h = s.h;
            img.rgba = s.pixels;
            const std::vector<uint8_t> png = image::encodePng(img);
            char name[32];
            std::snprintf(name, sizeof name, "%06llu.png", static_cast<unsigned long long>(getMillis()));
            std::ofstream(shots / name, std::ios::binary)
                .write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
        }
    }
    void setWindowTitle(const std::string &t) override {
        if (titles.empty() || titles.back() != t)
            titles.push_back(t);
    }
    bool pollEvent(Event &ev) override {
        if (_next < inputs.size() && inputs[_next].at <= getMillis()) {
            ev = inputs[_next++].event;
            return true;
        }
        return false;
    }

private:
    size_t _next = 0;
    uint64_t _lastShot = ~uint64_t(0);
};

Event keyDown(uint32_t k) {
    Event e;
    e.type = EventType::kKeyDown;
    e.key = k;
    return e;
}

Event mouse(EventType type, int x, int y, MouseButton button = MouseButton::kLeft) {
    Event e;
    e.type = type;
    e.button = button;
    e.mouseX = x;
    e.mouseY = y;
    e.clicks = type == EventType::kMouseDown ? 1 : 0;
    return e;
}

// The game folder and options both runs take.
struct RunArgs {
    std::filesystem::path gameDir;
    std::filesystem::path shots;
};

RunArgs runArgs(int argc, char **argv) {
    RunArgs a;
    a.gameDir = argv[2];
    for (int i = 3; i < argc; ++i)
        if (std::strcmp(argv[i], "-shots") == 0 && i + 1 < argc)
            a.shots = argv[++i];
    return a;
}

void printRun(const PlayingSystem &sys, const Error &err) {
    std::printf("result: %s\n", err ? ("error: " + err.message).c_str() : "ok");
    std::printf("screens: %d %s, %.1f s\n", sys.shown, sys.screens.hex().c_str(), double(sys.getMillis()) / 1000);
    std::string titles;
    for (const std::string &title : sys.titles)
        titles += (titles.empty() ? "" : " / ") + title;
    std::printf("titles: %s\n", titles.c_str());
}

// The middle of the widget `id` in stbof.res's layout `file`, on the
// screen; false if it isn't there.
bool widgetCentre(const ZipArchive &stbof, const std::string &file, int32_t id, int &x, int &y) {
    std::vector<uint8_t> data;
    WindowLayout layout;
    if (stbof.read(file, data) || layout.load(data))
        return false;
    for (const WindowLayout::Placed &p : layout.placed())
        if (p.widget->id == id) {
            x = p.x + p.widget->w / 2;
            y = p.y + p.widget->h / 2;
            return true;
        }
    return false;
}

// The main menu's, Load and Save Game's, the options' and the game menu's
// buttons (src/engines/botf/ui/*.cpp).
constexpr int32_t kLoadGame = 142;
constexpr int32_t kSaveGame = 355;
constexpr int32_t kOptions = 356;
constexpr int32_t kQuit = 143;
constexpr int32_t kSlotAccept = 9503;
constexpr int32_t kFirstSlot = 9507; // then every other id
constexpr int32_t kOptionsAccept = 8100;
constexpr int32_t kSystemScreen = 8002;
constexpr char kMenuLetters[] = "chfkr"; // each empire's game menu, cmarker.wdf ...

int cmdGameRun(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool botf game-run <game folder> [-shots <folder>]\n");
        return 2;
    }
    const RunArgs args = runArgs(argc, argv);
    DetectedGame game;
    const MetaEngine *engine = findEngine("botf");
    if (!engine || !findGame(args.gameDir, game))
        return 1;
    const GameFiles files(args.gameDir);
    const auto stbofPath = files.find("stbof.res");
    ZipArchive stbof;
    if (!stbofPath || stbof.open(*stbofPath)) {
        std::fprintf(stderr, "No stbof.res to read in %s\n", args.gameDir.string().c_str());
        return 1;
    }
    // The first slot's game, whose empire's game menu it opens.
    const auto saves = savesIn(args.gameDir);
    SaveSummary first;
    const auto firstSave = std::find_if(saves.begin(), saves.end(),
                                        [](const auto &p) { return lower(p.filename().string()) == "game0.sav"; });
    if (firstSave == saves.end() || readSaveSummary(*firstSave, first) || first.empire < 0 || first.empire > 4) {
        std::fprintf(stderr, "No game0.sav of one of the five empires in %s\n", args.gameDir.string().c_str());
        return 1;
    }
    const std::string gameMenu = std::string(1, kMenuLetters[first.empire]) + "marker.wdf";

    // Played: the opening movie skipped; Load Game, the first slot, Accept:
    // its galaxy; a right click for the game menu, and the system screen;
    // Esc to the main menu, Save Game in the sixth slot, Accept: back to
    // the game; Esc, the options accepted unchanged, and Quit Game.
    PlayingSystem sys;
    sys.shots = args.shots;
    if (!args.shots.empty())
        std::filesystem::create_directories(args.shots);
    uint64_t t = 1000;
    bool missing = false;
    const auto at = [&](const Event &e, uint64_t wait) {
        sys.inputs.push_back({t, e});
        t += wait;
    };
    const auto clickAt = [&](int x, int y, uint64_t wait, MouseButton button = MouseButton::kLeft) {
        at(mouse(EventType::kMouseMove, x, y), 100);
        at(mouse(EventType::kMouseDown, x, y, button), 100);
        at(mouse(EventType::kMouseUp, x, y, button), wait);
    };
    const auto click = [&](const std::string &file, int32_t id, uint64_t wait = 1500) {
        int x = 0;
        int y = 0;
        if (!widgetCentre(stbof, file, id, x, y)) {
            std::fprintf(stderr, "No widget %d in %s\n", id, file.c_str());
            missing = true;
            return;
        }
        clickAt(x, y, wait);
    };
    at(keyDown(key::kSpace), 2000); // the opening movie, if it's there
    click("opening.wdf", kLoadGame);
    click("loadsave.wdf", kFirstSlot);
    click("loadsave.wdf", kSlotAccept, 3000);
    clickAt(400, 300, 1000, MouseButton::kRight);
    {
        // The game menu opens centred on the click (GameMenu::open).
        std::vector<uint8_t> data;
        WindowLayout layout;
        int x = 0;
        int y = 0;
        if (stbof.read(gameMenu, data) || layout.load(data) || !widgetCentre(stbof, gameMenu, kSystemScreen, x, y)) {
            std::fprintf(stderr, "No system screen button in %s\n", gameMenu.c_str());
            missing = true;
        } else {
            const int left = std::clamp(400 - layout.root().w / 2, 0, std::max(0, 800 - layout.root().w));
            const int top = std::clamp(300 - layout.root().h / 2, 0, std::max(0, 600 - layout.root().h));
            clickAt(left + x - layout.root().x, top + y - layout.root().y, 3000);
        }
    }
    at(keyDown(key::kEscape), 1500);
    click("opening.wdf", kSaveGame);
    click("loadsave.wdf", kFirstSlot + 2 * 5);
    click("loadsave.wdf", kSlotAccept, 2000);
    at(keyDown(key::kEscape), 1500);
    click("opening.wdf", kOptions);
    click("options.wdf", kOptionsAccept);
    click("opening.wdf", kQuit);
    // Quit Game should have ended it: this only stops a run that didn't.
    sys.inputs.push_back({t + 5000, Event{EventType::kReturnToLauncher}});
    if (missing)
        return 1;

    const std::filesystem::path saveDir = std::filesystem::temp_directory_path() / "reluva-botf-game-run";
    std::error_code ec;
    std::filesystem::remove_all(saveDir, ec);
    GameTarget target{"botf", "botf", game.gameId, game.description, args.gameDir, saveDir, {}};
    const Error err = engine->create(sys, target)->run();
    printRun(sys, err);
    std::printf("left by: %s\n", sys.getMillis() < t + 5000 ? "Quit Game" : "nothing: still running");
    SaveSummary saved;
    if (readSaveSummary(saveDir / "game5.sav", saved))
        std::printf("saved: none\n");
    else
        std::printf("saved: game5.sav \"%s\", turn %d\n", saved.description.c_str(), saved.turn);
    std::printf("stbof.ini written: %s\n", std::filesystem::exists(saveDir / "Stbof.ini") ? "yes" : "no");
    std::filesystem::remove_all(saveDir, ec);
    return err ? 1 : 0;
}

int cmdViewerRun(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool botf viewer-run <game folder> [-shots <folder>]\n");
        return 2;
    }
    const RunArgs args = runArgs(argc, argv);
    const MetaViewer *viewer = findViewer("botf");
    DetectedGame game;
    if (!viewer || !findGame(args.gameDir, game))
        return 1;

    // Every page, as reluva-viewer shows it: the pictures (the next, ten
    // on, the next archive), the fonts (the next, bigger), the sounds (the
    // next, played, the next archive), the text (the next table,
    // scrolled), the data tables (the next, scrolled) and the layouts (the
    // next); Tab round to the pictures, and Esc leaves, ending the run.
    PlayingSystem sys;
    sys.shots = args.shots;
    if (!args.shots.empty())
        std::filesystem::create_directories(args.shots);
    uint64_t t = 1000;
    const auto press = [&](uint32_t key, uint64_t wait = 500) {
        sys.inputs.push_back({t, keyDown(key)});
        t += wait;
    };
    press(key::kRight);
    press(key::kPageDown);
    press('s');
    press(key::kTab);
    press(key::kRight);
    press('+');
    press(key::kTab);
    press(key::kDown);
    press(key::kSpace, 1000);
    press(key::kRight);
    press(key::kTab);
    press(key::kRight);
    press(key::kDown);
    press(key::kTab);
    press(key::kRight);
    press(key::kDown);
    press(key::kTab);
    press(key::kRight);
    press(key::kTab, 1000);
    press(key::kEscape, 1000);
    sys.inputs.push_back({t + 5000, Event{EventType::kReturnToLauncher}});

    GameTarget target{"botf", "botf", game.gameId, game.description, args.gameDir, {}, {}};
    const Error err = viewer->create(sys, target)->run();
    printRun(sys, err);
    std::printf("left by: %s\n", sys.getMillis() < t + 5000 ? "Esc" : "nothing: still running");
    return err ? 1 : 0;
}

const Commands kCommands(
    "botf",
    {
        {"check", "<game folder>",
         "read every file of stbof.res, alt.res and the .snd archives with its reader; a count of each kind and "
         "a checksum",
         cmdCheck},
        {"saves", "<game folder>",
         "read each saved game in the folder into a game state and write it back: whether it comes out the same",
         cmdSaves},
        {"game-run", "<game folder> [-shots <folder>]",
         "play the game headless: the first saved game loaded, its galaxy and system screens, saved in the sixth "
         "slot, the options accepted, Quit Game; a checksum of every screen shown (-shots writes a screen a second)",
         cmdGameRun},
        {"viewer-run", "<game folder> [-shots <folder>]",
         "run the data viewer headless: every page, a few keys on each, then Esc; a checksum of every screen shown "
         "(-shots writes a screen a second)",
         cmdViewerRun},
    });

} // namespace
