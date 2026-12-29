// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's age commands that run the game and its data viewer: each
// as reluva and reluva-viewer run it, on a System with no window whose
// clock moves only as it waits, so a run is the same on every machine.
// Without a window there is no 3D renderer, so the race screen and the 3D
// pages say they need one; the rest is drawn. Used by the game-files test
// (tests/engines/age/gamedata.cmake).

#include "common/archive.h"
#include "common/content_session.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "common/types.h"
#include "devtools/content_check.h"
#include "devtools/tool.h"
#include "engines/age/filesystem.h"
#include "engines/age/formats/lang.h"
#include "engines/age/game/record.h"
#include "engines/age/render/city_scene.h"
#include "engines/age/translation.h"
#include "engines/age/ui/front_end.h"
#include "engines/age/ui/game_menus.h"
#include "engines/age/ui/screen.h"
#include "graphics/font.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "image/image.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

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

// The headless System with a player: keys at given times. It keeps a
// checksum of every screen shown and the window's titles in turn.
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

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        screens.bytes(s.pixels.data(), s.pixels.size());
        shown++;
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
};

Event keyDown(uint32_t k) {
    Event e;
    e.type = EventType::kKeyDown;
    e.key = k;
    return e;
}

// Detects the game in the folder and prints it; false, with a message, if
// there's none.
bool findGame(const std::filesystem::path &dir, std::vector<DetectedGame> &found) {
    const MetaEngine *engine = findEngine("age");
    if (engine)
        found = engine->detect(dir);
    if (found.empty()) {
        std::fprintf(stderr, "No Midtown Madness 2 in %s\n", dir.generic_string().c_str());
        return false;
    }
    std::printf("game: %s %s\n", found[0].gameId.c_str(), found[0].description.c_str());
    return true;
}

// How a run ended, every screen's checksum and the window's titles.
void printRun(const PlayingSystem &sys, const Error &err) {
    std::printf("result: %s\n", err ? ("error: " + err.message).c_str() : "ok");
    std::printf("screens: %d %s, %.1f s\n", sys.shown, sys.screens.hex().c_str(), double(sys.getMillis()) / 1000);
    std::string titles;
    for (const std::string &title : sys.titles)
        titles += (titles.empty() ? "" : " / ") + title;
    std::printf("titles: %s\n", titles.c_str());
}

// Runs what create() makes for `target` with the keys given, half a second
// apart, then says whether Esc ended it; `screens`, if given, gets the
// checksum of every screen shown.
int runKeys(const GameTarget &target, bool viewer, const std::vector<uint32_t> &keys, std::string *screens = nullptr) {
    PlayingSystem sys;
    uint64_t t = 1000;
    for (const uint32_t k : keys) {
        sys.inputs.push_back({t, keyDown(k)});
        t += 500;
    }
    // Esc should have ended it: this only stops a run that didn't.
    sys.inputs.push_back({t + 5000, Event{EventType::kReturnToLauncher}});
    std::unique_ptr<Engine> run;
    if (viewer) {
        const MetaViewer *v = findViewer("age");
        if (!v) {
            std::fprintf(stderr, "age's viewer isn't in this build\n");
            return 1;
        }
        run = v->create(sys, target);
    } else {
        run = findEngine("age")->create(sys, target);
    }
    const Error err = run->run();
    printRun(sys, err);
    if (screens)
        *screens = sys.screens.hex();
    std::printf("left by: %s\n", sys.getMillis() < t + 5000 ? "Esc" : "nothing: still running");
    return err ? 1 : 0;
}

// The same for the game in a folder, as it is, its writes thrown away.
int playKeys(const std::filesystem::path &gameDir, bool viewer, const std::vector<uint32_t> &keys) {
    std::vector<DetectedGame> found;
    if (!findGame(gameDir, found))
        return 1;
    const std::filesystem::path save = std::filesystem::temp_directory_path() / "reluva-age-run";
    std::filesystem::remove_all(save);
    const GameTarget target{"mm2", "age", found[0].gameId, found[0].description, gameDir, save, {}, {}};
    const int result = runKeys(target, viewer, keys);
    std::filesystem::remove_all(save);
    return result;
}

// What a search set gives the game: each name with its bytes' SHA-256.
// A name listed twice, or listed and not read, is counted in `problems`.
FileDigests playedFiles(const SearchSet &set, int &problems) {
    FileDigests out;
    std::vector<uint8_t> bytes;
    for (const std::string &name : set.list()) {
        const std::string key = normalizeArchiveName(name);
        if (set.read(name, bytes)) {
            std::printf("  listed, not read: %s\n", name.c_str());
            ++problems;
            continue;
        }
        if (!out.emplace(key, digestBytes(std::string(bytes.begin(), bytes.end()))).second) {
            std::printf("  listed twice: %s\n", name.c_str());
            ++problems;
        }
    }
    return out;
}

// A mod profile with the real game (the content system's adapter
// obligations, docs/common/content-system.md): what it plays without a
// profile, with an empty one and with a test mod, through the launcher's
// start, and a run of the game with the mod; the install unchanged and
// every write in the profile's folder.
int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool age content-check <game folder> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path gameDir = argv[2];
    const std::filesystem::path scratch =
        argc == 4 ? std::filesystem::path(argv[3]) : std::filesystem::temp_directory_path() / "reluva-age-content";
    std::vector<DetectedGame> found;
    if (!findGame(gameDir, found))
        return 1;
    const MetaEngine &meta = *findEngine("age");
    const FileDigests installBefore = digestFiles(gameDir);
    std::printf("install: %zu files\n", installBefore.size());
    int problems = 0;

    std::vector<std::string> warnings;
    SearchSet set;
    if (Error err = age::mountGame(set, gameDir, warnings)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const FileDigests vanilla = playedFiles(set, problems);
    std::printf("played without a profile: %zu files\n", vanilla.size());
    // The test mod replaces one of the game's tuning tables, keeping it as
    // it was with a line more, and adds a file; the unused mod's marker
    // must reach nothing.
    std::string replaced;
    std::string second; // another table, which a rival mod changes too
    for (const auto &[name, digest] : vanilla)
        if (name.rfind("tune/", 0) == 0 && name.ends_with(".csv")) {
            if (replaced.empty())
                replaced = name;
            else if (second.empty())
                second = name;
        }
    if (replaced.empty() || second.empty()) {
        replaced = vanilla.begin()->first;
        second = std::next(vanilla.begin())->first;
    }
    std::vector<uint8_t> original;
    set.read(replaced, original);
    const std::string modded = std::string(original.begin(), original.end()) + "\r\n";
    const std::string marker = "RELUVA-UNUSED-MOD-MARKER";
    std::printf("the test mod replaces %s\n", replaced.c_str());
    // A rival mod, enabled after it so above it, changes that table and
    // another; the profile takes the first from the test mod and the
    // second from the game's own release (P6.1), so neither of the
    // rival's is played, though it adds a file of its own.
    std::printf("a rival mod above it replaces %s too, and %s\n", replaced.c_str(), second.c_str());

    // A mod above them both has a script (P6.8), which reads the two
    // tables as they are under its mod, one a member of the game's
    // archives, and writes a file saying how long they were.
    std::vector<uint8_t> secondBytes;
    set.read(second, secondBytes);
    const std::string script = "-- reluva-script 1\n-- level content\nfunction build()\n"
                               "    local tuned = reluva.read('" +
                               replaced +
                               "')\n"
                               "    local other = reluva.read('" +
                               second +
                               "')\n"
                               "    reluva.write('reluva-script.txt', 'written by a script from ' .. #tuned .. ' and ' "
                               ".. #other .. ' bytes')\n"
                               "end\n";
    const std::string scriptFile = "written by a script from " + std::to_string(modded.size()) + " and " +
                                   std::to_string(secondBytes.size()) + " bytes";
    ContentCheck check;
    check.runCode = true;
    const GameTarget base{
        "Midtown Madness 2 (content check)", "age", found[0].gameId, found[0].description, gameDir, {}, {}, {}};
    // The test mod is imported from a package, as a player's would be
    // (P6.4): in a folder of its own with a readme, laid out by the game's
    // layout (P6.9d), which leaves the folder out and keeps the readme in
    // the mod's Readme folder, where the game reads it too.
    const ContentLayout layout = age::mm2ContentLayout();
    const std::string wrap = "Reluva Test Mod/";
    if (Error err = check.open(scratch, base);
        err ||
        (err = check.addPackage("test",
                                {{wrap + replaced, modded},
                                 {wrap + "reluva-check.ini", "added by the test mod"},
                                 {wrap + "readme.txt", "the test mod's readme"}},
                                true, &layout)) ||
        (err = check.addMod("rival", {{replaced, marker}, {second, marker}, {"reluva-rival.txt", "the rival's own"}},
                            true)) ||
        (err = check.choose(replaced, "test")) || (err = check.choose(second, "")) ||
        // Code runs only from a mod with a version.
        (err = check.addMod(
             "scripted",
             {{"reluva.mod.ini", "[mod]\nschema=1\nname=Scripted\nversion=1\n"}, {"reluva.mod.lua", script}}, true)) ||
        (err = check.addMod("unused", {{replaced, marker}, {"tune/unused.csv", marker}}, false))) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const FileDigests modsBefore = digestFiles(scratch / "mods");
    const FileDigests packagesBefore = digestFiles(check.modFolder("test"));
    for (const bool withMod : {false, true}) {
        GameTarget target;
        if (Error err = check.launch(meta, withMod, target)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        set.clear();
        age::ScriptFolders scripts;
        std::vector<std::string> printed;
        // As the engine's run starts it.
        if (Error err = age::startContent(target, set, warnings, printed, &scripts)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        if (target.content->approvedScripts().size() != (withMod ? 1u : 0u) || scripts.size() != (withMod ? 1u : 0u)) {
            std::printf("  %zu script(s) agreed to, %zu wrote files\n", target.content->approvedScripts().size(),
                        scripts.size());
            ++problems;
        }
        const FileDigests played = playedFiles(set, problems);
        if (!withMod) {
            problems += compareDigests(vanilla, played, "played with an empty profile, against none");
            // And run so: the same screens as without a profile.
            std::string none;
            std::string empty;
            std::printf("the game run without a profile:\n");
            GameTarget plain = base;
            plain.savePath = scratch / "plain";
            problems += runKeys(plain, false, {key::kEscape, key::kEscape}, &none);
            std::printf("the game run with an empty profile:\n");
            problems += runKeys(target, false, {key::kEscape, key::kEscape}, &empty);
            if (none != empty) {
                std::printf("  not the same screens\n");
                ++problems;
            }
            continue;
        }
        problems += compareDigests(vanilla, played, "played with the test mod, against none",
                                   {replaced, "reluva-check.ini", "readme/reluva test mod/readme.txt",
                                    "reluva-rival.txt", "reluva.mod.lua", "reluva-script.txt"});
        if (played.count(replaced) == 0 || played.at(replaced) != digestBytes(modded) ||
            played.count("reluva-check.ini") == 0 || played.count("readme/reluva test mod/readme.txt") == 0) {
            std::printf("  the test mod's files aren't played: %s\n", replaced.c_str());
            ++problems;
        }
        if (played.count("reluva-script.txt") == 0 || played.at("reluva-script.txt") != digestBytes(scriptFile)) {
            std::printf("  the script's file isn't played as expected\n");
            ++problems;
        }
        if (played.count("reluva-rival.txt") == 0) {
            std::printf("  the rival mod's own file isn't played\n");
            ++problems;
        }
        // The game itself under the profile: the opening skipped, the race
        // screen (which needs 3D) left.
        std::printf("the game run with the test mod:\n");
        problems += runKeys(target, false, {key::kEscape, key::kEscape});
        const FileDigests written = digestFiles(scratch / "saves");
        std::printf("written by the launches and the run: %zu files\n", written.size());
        for (const auto &[name, digest] : written) {
            const auto within = (scratch / "saves" / name).lexically_relative(target.savePath);
            if (within.empty() || *within.begin() == "..") {
                std::printf("  written outside the profile's folder: %s\n", name.c_str());
                ++problems;
            } else {
                // Within its folder, whose name (the profile's ID) differs each time.
                std::printf("  the profile's %s\n", within.generic_string().c_str());
            }
        }
    }
    // Safe mode, the modded profile selected: what no profile plays, the
    // game's own save folder, and the profile left as it was (P6.2).
    {
        if (Error err = check.select(true)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        const FileDigests dataBefore = digestFiles(check.dataFolder());
        GameTarget target;
        if (Error err = check.launchSafe(meta, target)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        set.clear();
        if (Error err = age::mountGame(set, gameDir, warnings)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        problems += compareDigests(vanilla, playedFiles(set, problems), "played in safe mode, against none");
        if (target.savePath != sharedSavePath(target) || !target.official.empty()) {
            std::printf("  safe mode isn't the game without a profile: %s\n", target.savePath.string().c_str());
            ++problems;
        }
        problems += compareDigests(dataBefore, digestFiles(check.dataFolder()), "the content system after safe mode");
    }
    problems += compareDigests(modsBefore, digestFiles(scratch / "mods"), "the mods after");
    problems += compareDigests(packagesBefore, digestFiles(check.modFolder("test")), "the package's mod after");
    problems += compareDigests(installBefore, digestFiles(gameDir), "the install after");
    std::printf("content check: %d problem(s)\n", problems);
    return problems ? 1 : 0;
}

int cmdGameRun(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool age game-run <game folder>\n");
        return 2;
    }
    // The opening movie skipped, the race screen (which needs 3D) left.
    return playKeys(argv[2], false, {key::kEscape, key::kEscape});
}

// The menus' text without 3D: the front end drawn over a blank screen,
// as the race screen draws it over the city, on the race picker and the
// garage, then the help; each screen's checksum, and its picture with -png.
int cmdMenus(int argc, char **argv) {
    std::filesystem::path pack;
    std::filesystem::path png;
    std::string typed;
    bool ok = argc >= 3;
    for (int a = 3; ok && a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-translation" && a + 1 < argc)
            pack = argv[++a];
        else if (arg == "-png" && a + 1 < argc)
            png = argv[++a];
        else if (arg == "-type" && a + 1 < argc)
            typed = argv[++a];
        else
            ok = false;
    }
    if (!ok) {
        std::fprintf(stderr, "usage: reluva-tool age menus <game folder> [-translation <pack folder>] "
                             "[-png <file prefix>] [-type <driver's name>]\n");
        return 2;
    }
    std::vector<DetectedGame> found;
    if (!findGame(argv[2], found))
        return 1;
    std::vector<std::string> warnings;
    SearchSet files;
    if (Error err = age::mountGame(files, argv[2], warnings)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::vector<std::string> told;
    font::ExtraLetters letters;
    if (Error err = age::translateFiles(files, nullptr, pack, told, letters)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    for (const std::string &line : told)
        std::printf("translation: %s\n", line.c_str());
    font::setExtraLetters(letters);
    const std::vector<age::CityInfo> cities = age::findCities(files);
    const std::vector<age::CarInfo> cars = age::findCars(files);
    age::GameStrings strings;
    strings.load(files);
    const age::PlayerRecord record;
    age::FrontEnd front(files, cities, cars, strings, record);
    int result = 0;
    if (!front.loaded()) {
        std::fprintf(stderr, "The menus' files aren't all there\n");
        result = 1;
    }
    // Off the splash, down to RACES and in; then SELECT VEHICLE.
    Event click;
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kLeft;
    click.mouseX = 520;
    click.mouseY = 447;
    const std::vector<std::pair<std::string, std::vector<Event>>> screens = {
        {"races", {keyDown(key::kEscape), keyDown(key::kDown), keyDown(key::kReturn)}},
        {"garage", {click}},
    };
    for (const auto &[name, events] : screens) {
        if (result)
            break;
        for (const Event &ev : events)
            front.handle(ev);
        Surface shown;
        shown.create(640, 480, PixelFormat::kRGBA32);
        front.draw(shown);
        Hash hash;
        hash.bytes(shown.pixels.data(), shown.pixels.size());
        std::printf("%s: %s\n", name.c_str(), hash.hex().c_str());
        if (!png.empty() &&
            !writeFile(png.string() + "-" + name + ".png", image::encodePng({shown.w, shown.h, shown.pixels})))
            result = 1;
    }
    // The help, at its first topic, as the front end's ? opens it.
    if (!result) {
        HelpViewer help;
        if (Error err = age::loadHelp(help, files, strings)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            result = 1;
        } else {
            help.open();
            help.handle(keyDown(key::kReturn));
            Surface shown;
            shown.create(640, 480, PixelFormat::kRGBA32);
            help.draw(shown);
            Hash hash;
            hash.bytes(shown.pixels.data(), shown.pixels.size());
            std::printf("help: %s\n", hash.hex().c_str());
            if (!png.empty() &&
                !writeFile(png.string() + "-help.png", image::encodePng({shown.w, shown.h, shown.pixels})))
                result = 1;
        }
    }
    if (!result && !typed.empty()) {
        // CREATE NEW DRIVER over the garage, the name typed a letter at a
        // time as the player's keyboard gives it; nothing saved.
        HeadlessSystem sys;
        const std::filesystem::path scratch =
            std::filesystem::temp_directory_path() / ("reluva-age-menus-" + std::to_string(std::random_device{}()));
        {
            age::GameMenus menus(sys, files, strings, nullptr, scratch);
            menus.open(age::GameMenus::Screen::kNewDriver);
            for (size_t i = 0; i < typed.size();) {
                size_t n = 1;
                while (i + n < typed.size() && (uint8_t(typed[i + n]) & 0xc0) == 0x80 && n < 4)
                    ++n;
                Event e;
                e.type = EventType::kTextInput;
                typed.copy(e.text, std::min(n, sizeof e.text - 1), i);
                menus.handle(e);
                i += n;
            }
            Surface shown;
            shown.create(640, 480, PixelFormat::kRGBA32);
            front.draw(shown);
            menus.draw(shown, 0);
            Hash hash;
            hash.bytes(shown.pixels.data(), shown.pixels.size());
            std::printf("new driver: %s\n", hash.hex().c_str());
            if (!png.empty() &&
                !writeFile(png.string() + "-newdriver.png", image::encodePng({shown.w, shown.h, shown.pixels})))
                result = 1;
        }
        std::error_code ec;
        std::filesystem::remove_all(scratch, ec);
    }
    font::setExtraLetters(nullptr);
    return result;
}

int cmdViewerRun(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool age viewer-run <game folder>\n");
        return 2;
    }
    // Past the 3D pages to the textures, three of them; the files, three
    // down, one opened and closed; round, and Esc.
    return playKeys(argv[2], true,
                    {key::kTab, key::kTab, key::kTab, key::kTab, key::kRight, key::kRight, key::kRight, key::kTab,
                     key::kDown, key::kDown, key::kDown, key::kReturn, key::kEscape, key::kTab, key::kEscape});
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool age capture-check <release folder> <changed copy> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path release = argv[2];
    const std::filesystem::path scratch =
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::temp_directory_path() / "reluva-age-capture";
    std::vector<DetectedGame> found;
    if (!findGame(release, found))
        return 1;
    const GameTarget base{
        "Midtown Madness 2 (capture check)", "age", found[0].gameId, found[0].description, release, {}, {}, {}};
    return captureCheck(*findEngine("age"), base, argv[3], scratch);
}

const Commands
    kCommands("age",
              {
                  {"game-run", "<game folder>",
                   "run the game headless: the opening skipped and the race screen left; a checksum of "
                   "every screen shown and the window's titles",
                   cmdGameRun},
                  {"menus", "<game folder> [-translation <pack folder>] [-png <file prefix>] [-type <driver's name>]",
                   "the menus' text without 3D: the race picker and the garage drawn as the race "
                   "screen draws them, and the help, with a translation pack's text; each screen's checksum, and "
                   "its picture; with -type, CREATE NEW DRIVER with that name typed, not saved",
                   cmdMenus},
                  {"viewer-run", "<game folder>",
                   "run the data viewer headless: its pages in turn, a few keys on the textures and the "
                   "files, then Esc; a checksum of every screen shown and the window's titles",
                   cmdViewerRun},
                  {"content-check", "<game folder> [scratch folder]",
                   "the game under mod profiles of a scratch content system, started as the launcher "
                   "starts them: what an empty profile and a test mod play against no profile, a run "
                   "with the mod, and the install and mods unchanged after",
                   cmdContentCheck},
                  {"capture-check", "<release folder> <changed copy> [scratch folder]",
                   "a copy of the game changed outside Reluva against a release: what is the same, what "
                   "is kept as a mod, the official files still missing and the programs left out; the "
                   "mod kept, and both folders unchanged after",
                   cmdCaptureCheck},
              });

} // namespace
