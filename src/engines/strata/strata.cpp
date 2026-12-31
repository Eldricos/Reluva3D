// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata: an engine of Reluva's own for games in the style of the
// early-90s first-person shooters, with its level editor. A game made
// with it is a folder with a strata.ini (docs/engines/strata/formats/
// project.md), or a folder holding it packed in one .spak file
// (formats/pack.md); reluva-tool strata new makes one to start from.

#include "common/settings.h"
#include "engines/engine.h"
#include "engines/strata/app/audio_out.h"
#include "engines/strata/app/canvas.h"
#include "engines/strata/app/content.h"
#include "engines/strata/app/controls.h"
#include "engines/strata/app/game.h"
#include "engines/strata/app/saves.h"
#include "engines/strata/editor/editor.h"
#include "common/zip.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/pack.h"
#include "engines/strata/starter/demo.h"

#include <algorithm>
#include <memory>

namespace reluva::strata {

namespace {

// Every project is one game to the launcher: its title comes from its strata.ini.
constexpr const char *kGameId = "project";
constexpr const char *kUnnamed = "Strata Game";
constexpr int kWidth = 1280;
constexpr int kHeight = 800;
constexpr const char *kStartSetting = "strata_start";

/**
 * A Strata game running: the game itself and the level editor, one at a
 * time on the one screen, with the content they share.
 */
class StrataEngine : public Engine {
public:
    StrataEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        auto content = std::make_unique<Content>();
        Project project;
        // A packed game is played from a copy unpacked for the while, every file read as a folder's would be.
        UnpackedPack unpacked;
        if (Error e = loadProject(_target.path, project, unpacked))
            return Error::fail("Strata: " + e.message);
        content->load(project);

        if (Error e = _sys.initGraphics(kWidth, kHeight, PixelFormat::kRGBA32))
            return e;
        _sys.setWindowTitle(("Reluva - " + project.title).c_str());
        Surface screen;
        screen.create(kWidth, kHeight, PixelFormat::kRGBA32);
        Canvas canvas;
        if (Error e = canvas.init())
            return e;
        canvas.target(screen);

        AudioOut audio;
        audio.start(_sys, _target.settings);
        Game game(_sys, *content, _target, audio, canvas);
        Editor editor(_sys, *content, canvas);

        bool inEditor = false;
        if (!_target.resumeSave.empty()) {
            if (Error e = game.loadGame(_target.resumeSave)) {
                audio.stop(_sys);
                return Error::fail("Strata couldn't continue the saved game: " + e.message);
            }
        } else if (setting(kStartSetting) == "editor" && project.pack.empty()) {
            openEditor(editor, project, "");
            editor.resume();
            inEditor = true;
        } else {
            game.showTitle();
        }

        for (bool running = true; running;) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    const bool toLauncher = ev.type == EventType::kReturnToLauncher;
                    if (!editor.unsaved() ||
                        _sys.confirmQuit("The map " + editor.mapName() + " has changes not saved. Leave anyway?",
                                         toLauncher))
                        running = false;
                    continue;
                }
                if (inEditor)
                    editor.event(ev);
                else
                    game.event(ev);
            }
            const uint64_t now = _sys.getMillis();
            if (inEditor) {
                editor.update(now);
                switch (editor.request()) {
                case Editor::Request::kNone:
                    break;
                case Editor::Request::kTestPlay:
                    editor.clearRequest();
                    game.testPlay(editor.level(), editor.mapName(), editor.testFrom(), editor.testSkill());
                    game.resume();
                    inEditor = false;
                    break;
                case Editor::Request::kGame:
                    editor.clearRequest();
                    game.showTitle();
                    game.resume();
                    inEditor = false;
                    break;
                case Editor::Request::kQuit:
                    running = false;
                    break;
                }
            } else {
                game.update(now);
                switch (game.request()) {
                case Game::Request::kNone:
                    break;
                case Game::Request::kQuit:
                    running = false;
                    break;
                case Game::Request::kEditor:
                    game.clearRequest();
                    // What a packed game's editor saved would go with the copy it plays from.
                    if (!project.pack.empty())
                        break;
                    if (game.testing())
                        game.showTitle();
                    else
                        openEditor(editor, project, "");
                    editor.resume();
                    audio.stopEffects();
                    inEditor = true;
                    break;
                }
            }
            if (!running)
                break;
            if (inEditor)
                editor.draw(screen);
            else
                game.draw(screen);
            _sys.updateScreen(screen);
            _sys.delayMillis(1);
        }
        audio.stop(_sys);
        _sys.setRelativeMouse(false);
        // As the launcher had it.
        _sys.setMouseConfinementAllowed(true);
        return Error::success();
    }

private:
    std::string setting(const char *key) const {
        const auto it = _target.settings.find(key);
        return it == _target.settings.end() ? std::string() : it->second;
    }

    // The editor on the map it had, or the first episode's first, or the first map there is.
    void openEditor(Editor &editor, const Project &project, const std::string &name) {
        if (editor.hasMap() && name.empty())
            return;
        std::string map = name;
        if (map.empty() && !project.episodes.empty())
            map = project.episodes[0].start;
        const auto maps = project.maps();
        if (map.empty() || (std::find(maps.begin(), maps.end(), map) == maps.end() && !maps.empty()))
            map = maps.empty() ? "map01" : maps.front();
        editor.open(map);
    }

    System &_sys;
    GameTarget _target;
};

/** The engine as the launcher sees it: finding Strata projects, and running one. */
class StrataMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "strata"; }
    const char *name() const override { return "Strata"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        Project p;
        if (Project::load(dir, p))
            return {};
        DetectedGame g;
        g.engineId = id();
        g.gameId = kGameId;
        g.description = p.title;
        g.language = "en";
        g.platform = "reluva";
        return {g};
    }

    // Every map the project names, and every map in its folder, read as Strata reads them.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return Error::fail("Strata has no game " + gameId);
        Project p;
        if (Error e = Project::load(dir, p))
            return e;
        Palette palette;
        TextureSet textures(palette);
        std::vector<std::string> problems;
        const std::vector<std::string> maps = p.maps();
        for (const Episode &e : p.episodes) {
            std::error_code ec;
            const bool there = p.readFromPack ? std::find(maps.begin(), maps.end(), e.start) != maps.end()
                                              : std::filesystem::is_regular_file(p.mapFile(e.start), ec);
            if (!there)
                problems.push_back("the episode " + e.title + " starts at " + e.start + ", which isn't in maps/");
        }
        // A pack's maps are read where they are, each file's CRC-32 checked as it's read.
        ZipArchive zip;
        if (p.readFromPack)
            if (Error e = zip.open(p.pack))
                return e;
        for (const std::string &name : maps) {
            Level level;
            if (!p.readFromPack) {
                if (Error e = loadMap(p.mapFile(name), textures, level))
                    problems.push_back(e.message);
                continue;
            }
            std::vector<uint8_t> bytes;
            const std::string file = std::string(kMapsFolder) + "/" + name + kMapExtension;
            Error e = zip.read(file, bytes);
            if (!e)
                e = parseMap(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), textures,
                             level);
            if (e)
                problems.push_back(file + ": " + e.message);
        }
        if (problems.empty())
            return Error::success();
        std::string text =
            "The project has " + std::to_string(problems.size()) + " problem" + (problems.size() == 1 ? "" : "s") + ":";
        for (const std::string &s : problems)
            text += "\n" + s;
        return Error::fail(text);
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        Project p;
        if (Project::load(dir, p))
            return {kUnnamed, "", "", ""};
        return {p.title, "", p.version, ""};
    }

    // A project's own icon, if it has one.
    std::vector<std::string> iconCandidates(const std::string &) const override { return {"icon.png"}; }

    // The readme a project made by Strata has; a project of someone else's may have none.
    std::vector<GameDocument> documents(const std::string &) const override { return {{kReadmeFile, "Read Me", ""}}; }

    std::vector<GameOption> options(const std::string &, const std::filesystem::path &) const override {
        GameOption start;
        start.key = kStartSetting;
        start.label = "Start In";
        start.tooltip = "The title screen, or straight into the level editor.";
        start.choices = {{"title", "Title Screen"}, {"editor", "Level Editor"}};
        GameOption detail;
        detail.key = "strata_detail";
        detail.label = "Detail";
        detail.tooltip = "How finely the view is drawn: 640 by 400, 320 by 200, or the window's 1280 by 800. "
                         "The game's own Options change it after.";
        detail.choices = {{"high", "High"}, {"low", "Low"}, {"full", "Full"}};
        GameOption run;
        run.key = "strata_always_run";
        run.label = "Always Run";
        run.tooltip = "Run without holding Run; holding it walks. The game's own Options change it after.";
        GameOption aim;
        aim.key = "strata_autoaim";
        aim.label = "Autoaim";
        aim.tooltip = "Shots go up or down to a monster in line, as in the games of the time. The game's own "
                      "Options change it after.";
        GameOption look;
        look.key = "strata_mouse_look";
        look.label = "Mouse Look";
        look.tooltip = "Moving the mouse forward and back looks up and down. The game's own Options change it "
                       "after.";
        GameOption bright;
        bright.key = "strata_brightness";
        bright.label = "Brightness";
        bright.tooltip = "How much the view's darker colours are raised, for a dim screen or a bright room. The "
                         "game's own Options change it after.";
        bright.choices = {{"0", "Off"}, {"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}};
        return {start, detail, run, aim, look, bright};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &) const override {
        GameplayCapabilities caps;
        caps.resume = true;
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly;
        // Every event goes to the bindings as SDL gives it, never calibrated.
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.pauseRestriction = "Escape opens the game's own menu, which pauses it; the launcher's pause hasn't "
                                "been checked by hand yet.";
        caps.fpsRestriction = "The game ticks 60 times a second whatever the frame rate, drawing between ticks, "
                              "and its title, menus and tally keep time by the clock; a frame cap hasn't been "
                              "tried on displays yet.";
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        Project p;
        if (Project::load(target.path, p))
            return {};
        return listSaves(target.savePath, p.title);
    }

    std::vector<InputAction> inputActions(const std::string &) const override { return controls(); }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StrataEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::strata

namespace reluva {

const MetaEngine &strataMetaEngine() {
    static const strata::StrataMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
