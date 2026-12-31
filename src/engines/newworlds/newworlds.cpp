// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: New Worlds engine (clean-room reimplementation).
//
// Everything in this engine must come from the game's data files, observed
// behaviour of the original, or documented reverse engineering of a legally
// owned copy. Never from leaked source code. See CONTRIBUTING.md.
//
// The game starts as the original does: its movies, then its front end
// (front_end.h: the main menu, Single Player Campaign, Game Options), which
// runs the missions. What the engine reads is shown by its data viewer
// (pages/), in reluva-viewer.

#include "common/content_code.h"
#include "common/log.h"
#include "common/settings.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/newworlds/content.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/render/movie_player.h"
#include "engines/newworlds/translation.h"
#include "engines/newworlds/ui/controls.h"
#include "engines/newworlds/ui/cursors.h"
#include "engines/newworlds/ui/front_end.h"
#include "engines/newworlds/ui/game_folder.h"
#include "engines/newworlds/ui/mission.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>

namespace reluva {

namespace {

using newworlds::CatArchive;
using newworlds::Mission;

// Detection table. Built with `reluva --hash`: each entry needs the size and
// the MD5 of the first kDetectionHashBytes bytes.
//
// Detection keys on glblgame.cat: patches tend to replace the executable but
// not the large archives, so the executable is only required to exist.
const std::vector<GameVariant> kVariants = {
    {"newworlds",
     "Star Trek: New Worlds",
     "en",
     "windows",
     {{"glblgame.cat", "9b5c322aef388f8e58e72b81bd9a91ad", 6883984}, {"STNW.exe", "", -1}}},
};

// For Verify Game Files on an install that isn't the release's (its
// archives changed): the files the game needs, whatever their contents.
const std::vector<GameVariant> kAnyRelease = {
    {"newworlds", "Star Trek: New Worlds", "en", "windows", {{"glblgame.cat", "", -1}, {"STNW.exe", "", -1}}},
};

// The install's archives (docs/engines/newworlds/README.md#what-the-game-is-made-of): each side's,
// the native races', each planet type's and the shared ones.
constexpr const char *kArchives[] = {
    "fedactor", "fedbuild", "fedgui",  "fedmisc", "kliactor", "klibuild", "kligui",  "klimisc",
    "romactor", "rombuild", "romgui",  "rommisc", "foractor", "forbuild", "formisc", "alnwrld",
    "alpwrld",  "deswrld",  "icewrld", "redwrld", "vlcwrld",  "glblgame", "glblgui", "misc",
};

// The movies the game plays: the logos and the introduction as it starts
// (and from Introductory Movie), each race's when its campaign is won.
constexpr const char *kMovies[] = {"LOGOS.BIK", "STNW.BIK", "FEDWIN.BIK", "KLIWIN.BIK", "ROMWIN.BIK"};

constexpr int kScreenW = 640;
constexpr int kScreenH = 480;

class NewWorldsEngine : public Engine {
public:
    NewWorldsEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}
    // The translation's hooks are the program's, and this one's letters
    // go with it.
    ~NewWorldsEngine() override {
        newworlds::setFontLettering(nullptr);
        newworlds::setScriptWords({});
    }
    NewWorldsEngine(const NewWorldsEngine &) = delete;
    NewWorldsEngine &operator=(const NewWorldsEngine &) = delete;

    Error run() override {
        // A mod profile's folders, over the game's.
        std::vector<ContentFolderLayer> layers;
        std::vector<std::string> unmet;
        std::vector<std::string> printed;
        if (Error err = newworlds::startContent(_target, layers, &unmet, &printed))
            return err;
        for (const std::string &line : printed)
            log::warning("Mod script, %s", line.c_str());
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        _files = newworlds::GameFiles(_target.path, std::move(layers));
        // A translation's tables and lists, written where the profile keeps
        // its own and read over the mods'; its letters added to the fonts
        // as they're read. Without a profile's, the tools name a pack.
        const auto pack = _target.settings.find("translation-pack");
        if (_target.content || pack != _target.settings.end()) {
            const std::filesystem::path folder =
                (_target.savePath.empty() ? std::filesystem::temp_directory_path() / "reluva-newworlds"
                                          : _target.savePath / ".reluva-cache") /
                "translation";
            std::vector<std::string> told;
            if (Error err = newworlds::translateFiles(_files, _target.content.get(),
                                                      pack == _target.settings.end() ? "" : pack->second, folder,
                                                      _translated, &told))
                return err;
            for (const std::string &line : told)
                log::warning("%s", line.c_str());
            if (_translated.translated)
                newworlds::setFontLettering(
                    [this](newworlds::GameFont &font) { newworlds::addPackLetters(font, _translated); });
        }
        if (Error err = newworlds::openArchives(_files, _archives))
            return err;
        const std::vector<newworlds::Level> levels = newworlds::readLevels(_files);
        // One mixer for the whole game, playing for as long as the engine
        // runs; without an audio device the game shows and doesn't play.
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};
        audio::Mixer *const output = audioOut ? &mixer : nullptr;
        // The front end, from the exe's own art: the game can't start
        // without it. game.ini, which it and the missions write, is kept in
        // the player's saves folder (game_folder.h).
        const newworlds::GameIni gameIni = newworlds::findGameIni(_target.path, _target.savePath);
        newworlds::FrontEnd front(_screen, _archives, _files, gameIni, output);
        if (!front.ready())
            return Error::fail("Star Trek: New Worlds can't start: " + front.why() + ".");
        if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
            return err;
        _screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        Mission missions(_sys, _screen, _archives, levels, output, _files);
        newworlds::useGameIni(gameIni, missions);
        // The system's pause on losing the focus (and its Pause key, the
        // game's own) stops play, rather than the mission's own freeze.
        missions.setFocusFreeze(false);
        // The player's bindings (Game Controls), in front of the game's keys.
        newworlds::Controls controls;
        controls.configure(_target.settings);
        // What is up: the front end, or a mission run it started.
        enum class Mode { kFront, kRun };
        Mode mode = Mode::kFront;
        // The game's movies (docs/engines/newworlds/formats/media.md#movies): the logos and the intro at
        // launch; a race's movie when its campaign is won.
        newworlds::MoviePlayer movies(_sys, _screen, output, _files);
        // The options' volumes, for the session (the music's is the
        // missions' own, under the movies' sound).
        auto applyVolumes = [&] {
            mixer.setTypeVolume(audio::SoundType::kEffects, front.effectsVolume() * audio::kMaxVolume / 127);
            mixer.setTypeVolume(audio::SoundType::kSpeech, front.voiceVolume() * audio::kMaxVolume / 127);
            missions.setMusicVolume(front.musicVolume());
        };
        applyVolumes();
        // What the screen shows when a movie ends: the front end, with its
        // fanfare after the intro or a race's movie, as the launcher comes
        // up again.
        bool fanfare = true;
        auto showAgain = [&] {
            if (mode == Mode::kFront) {
                front.activate(fanfare);
                fanfare = false;
            }
        };
        movies.play({"LOGOS.BIK", "STNW.BIK"});
        if (!movies.playing())
            showAgain();
        auto raceMovie = [](char side) {
            return side == 'K' ? "KLIWIN.BIK" : side == 'R' ? "ROMWIN.BIK" : "FEDWIN.BIK";
        };

        bool moviesOn = movies.playing();
        // A frame every kFrameMs at most: the loop sleeps for what's left
        // of it after the work, not a fixed time on top.
        constexpr uint64_t kFrameMs = 16;
        uint64_t frameStart = _sys.getMillis();
        int shownW = _screen.w;
        int shownH = _screen.h;
        // The game's own cursors (cursors.h), as the system's pointer where
        // it is over the frame; none over the movies, nor before the mouse
        // has moved over the frame.
        newworlds::GameCursors cursors;
        cursors.load(_archives);
        struct CursorShow {
            System &sys;
            ~CursorShow() {
                sys.setMouseCursor(nullptr);
                sys.setMouseCursorVisible(true);
                sys.setMouseConfinementAllowed(true);
            }
        } cursorShow{_sys};
        bool pointerSeen = false;
        bool outside = false;
        // The screen shown; the display resized to it first if it changed
        // (a mission played at the game's size, the menu at 640 x 480).
        auto present = [&]() -> Error {
            if (_screen.w != shownW || _screen.h != shownH) {
                if (Error err = _sys.initGraphics(_screen.w, _screen.h, PixelFormat::kRGBA32))
                    return err;
                shownW = _screen.w, shownH = _screen.h;
            }
            if (!cursors.loaded() || outside) {
                _sys.setMouseCursor(nullptr); // (over the bars round the frame, the system's)
                _sys.setMouseCursorVisible(true);
            } else if (!pointerSeen || movies.playing()) {
                _sys.setMouseCursorVisible(false);
            } else {
                _sys.setMouseCursor(
                    &cursors.cursor(mode == Mode::kRun ? missions.cursorKind() : newworlds::CursorKind::kPoint));
                _sys.setMouseCursorVisible(true);
            }
            _sys.updateScreen(_screen);
            // (In a mission the pointer kept to the game's screen, as the
            // game's ClipCursor while it's active, 0x56086a, as far as the
            // player's display settings confine it; free over the movies
            // and the menu.)
            _sys.setMouseConfinementAllowed(mode == Mode::kRun && !movies.playing());
            return Error::success();
        };
        // What the game reads now, for the player's bindings.
        auto context = [&] {
            return movies.playing()       ? "movies"
                   : mode == Mode::kFront ? "menus"
                   : missions.inPlay()    ? "play"
                                          : "briefing";
        };
        // An event as the game takes it.
        auto handle = [&](const Event &ev) {
            if (movies.playing())
                movies.handleEvent(ev);
            else if (mode == Mode::kFront)
                front.handleEvent(ev);
            else
                missions.handleEvent(ev);
        };
        std::vector<Event> taken;
        auto handleTaken = [&] {
            for (const Event &e : taken)
                handle(e);
            taken.clear();
        };
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown ||
                    ev.type == EventType::kMouseUp) {
                    outside = newworlds::clampPointer(ev, _screen);
                    pointerSeen = pointerSeen || !outside;
                }
                controls.setContext(context(), taken);
                handleTaken();
                controls.event(ev, _sys.getMillis(), taken);
                handleTaken();
            }
            if (controls.active()) {
                controls.setContext(context(), taken);
                handleTaken();
                GamepadState pad;
                const bool connected = _sys.readGamepad(pad);
                controls.poll(connected ? &pad : nullptr, _sys.getMillis(), taken);
                handleTaken();
            }
            movies.update(_sys.getMillis());
            if (moviesOn && !movies.playing())
                showAgain(); // the front end back (the movies ended or were skipped)
            moviesOn = movies.playing();
            if (moviesOn) {
                if (Error err = present())
                    return err;
                _sys.delayMillis(5);
                continue;
            }
            if (mode == Mode::kFront) {
                front.update(_sys.getMillis());
                int w = 0;
                int h = 0;
                if (front.takeResolution(w, h))
                    missions.setPlayResolution(w, h);
                applyVolumes();
                switch (front.take()) {
                case newworlds::FrontEnd::Action::kPlay:
                    if (missions.startRun(front.level(), front.side(), front.cadet()))
                        mode = Mode::kRun;
                    else
                        front.activate(false);
                    break;
                case newworlds::FrontEnd::Action::kMovie:
                    moviesOn = movies.play({"STNW.BIK"}) > 0;
                    break;
                case newworlds::FrontEnd::Action::kQuit:
                    return Error::success();
                case newworlds::FrontEnd::Action::kNone:
                    break;
                }
            } else {
                missions.update(_sys.getMillis());
                if (const char won = missions.takeCampaignWon()) {
                    // The race's movie, the mission quiet under it; the
                    // front end then.
                    missions.deactivate();
                    mode = Mode::kFront, fanfare = true;
                    moviesOn = movies.play({raceMovie(won)}) > 0;
                    if (!moviesOn)
                        showAgain();
                } else if (!missions.inRun()) { // back to the main menu
                    missions.deactivate();
                    mode = Mode::kFront;
                    front.activate(true);
                }
            }
            if (Error err = present())
                return err;
            const uint64_t spent = _sys.getMillis() - frameStart;
            _sys.delayMillis(uint32_t(spent < kFrameMs ? kFrameMs - spent : 1));
            frameStart = _sys.getMillis();
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
    // Before the archives, which read a mod's members through it.
    newworlds::GameFiles _files{std::filesystem::path()};
    newworlds::Archives _archives;
    newworlds::TranslatedText _translated;
};

class NewWorldsMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "newworlds"; }
    const char *name() const override { return "New Worlds"; }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        return gameId == "newworlds" ? GameTitleInfo{"Star Trek: New Worlds", "", "", ""} : GameTitleInfo{};
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "newworlds" ? std::vector<std::string>{"STNW.exe"} : std::vector<std::string>{};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectFromTable(id(), kVariants, dir);
    }

    // docs/engines/newworlds/README.md#what-the-game-is-made-of
    std::vector<GameDocument> documents(const std::string & /*gameId*/) const override {
        return {{"Readme.txt", "Readme", ""}};
    }

    // The release's files; the 24 .cat archives of the install
    // (docs/engines/newworlds/README.md#what-the-game-is-made-of), each opening as far as its
    // directory, and any other the folder has; STNW.exe with the front
    // end's art, and level.dat, the missions the front end's Play starts,
    // as the game reads them.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "newworlds")
            return MetaEngine::verifyGameFiles(gameId, dir);
        auto checks = releaseChecks(kVariants, kAnyRelease, gameId, dir);
        const FileTest exe = [](const std::filesystem::path &file) -> std::string {
            const std::string why = newworlds::frontEndProblem(file);
            return why.empty() ? std::string() : "can't be used: " + why;
        };
        const FileTest cat = opensTest<CatArchive>();
        // A file's own test after the release's (its size and contents).
        const auto andThen = [](const FileTest &first, const FileTest &then) -> FileTest {
            if (!first)
                return then;
            return [first, then](const std::filesystem::path &file) {
                std::string why = first(file);
                return why.empty() ? then(file) : why;
            };
        };
        const auto same = [](const std::string &a, const std::string &b) {
            return newworlds::fs::toLower(a) == newworlds::fs::toLower(b);
        };
        for (FileCheck &check : checks)
            if (same(check.name, "STNW.exe"))
                check.test = andThen(check.test, exe);
        std::vector<std::string> named;
        for (const char *archive : kArchives) {
            const std::string name = std::string(archive) + ".cat";
            named.push_back(name);
            const auto it = std::find_if(checks.begin(), checks.end(),
                                         [&](const FileCheck &check) { return same(check.name, name); });
            if (it != checks.end())
                it->test = andThen(it->test, cat);
            else
                checks.push_back({name, cat});
        }
        for (auto &check : filesIn(dir, "", {".cat"}, cat))
            if (std::none_of(named.begin(), named.end(), [&](const std::string &n) { return same(n, check.name); }))
                checks.push_back(std::move(check));
        checks.push_back({"level.dat", [](const std::filesystem::path &file) -> std::string {
                              std::ifstream in(file, std::ios::binary);
                              const std::string text((std::istreambuf_iterator<char>(in)),
                                                     std::istreambuf_iterator<char>());
                              std::vector<newworlds::Level> levels;
                              if (!in && text.empty())
                                  return "can't be read";
                              if (Error err = newworlds::parseLevelList(text, levels))
                                  return err.message.empty() ? "isn't a mission list" : err.message;
                              if (levels.empty())
                                  return "lists no missions";
                              return {};
                          }});
        return verifyFiles(dir, checks);
    }

    // The movies are on the CD, in its MOVIES folder, which an install
    // doesn't copy (docs/engines/newworlds/README.md#what-the-game-is-made-of); the game starts at
    // its front end without them. These are the ones the game plays.
    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "newworlds")
            return {};
        for (const char *movie : kMovies)
            if (newworlds::MoviePlayer::find(dir, movie))
                return {};
        return "Its movies (the introduction, and each race's at the end of its campaign) are on the CD, in its "
               "MOVIES folder, which installing the game doesn't copy. Copy that folder into the game's folder to "
               "see them.";
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != "newworlds")
            return caps;
        caps.actionBindings = true;
        // It has no key settings: Game Options holds the volumes and the
        // screen size alone (front_end.h).
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "Star Trek: New Worlds has no saved games: a mission is played from its start, and "
                                 "the campaign keeps only how far each race has got.";
        // Its Pause key is the system's: play's time, sound and held keys
        // stop with it (docs/engines/newworlds/TESTING.md#what-the-automated-checks-dont-cover).
        caps.manualPause = true;
        // Play moves in fixed ticks of 50 ms, the camera too, whatever the
        // frame rate; the game's own frames are at most 62 a second.
        caps.minimumSafeFps = 30;
        caps.maximumSafeFps = 60;
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == "newworlds" ? newworlds::controlActions() : std::vector<InputAction>{};
    }

    // Mods are folders of files found before the game's, and members of
    // its archives as files of their names, kept at their numbers: it has
    // no mods of its own to switch between. A translation's text is
    // written into the string tables and mission lists, and given to
    // Reluva's scripts; its letters into the fonts as Reluva draws them.
    // The briefings' voices have no subtitles: their pages are on screen
    // as they speak.
    ContentSupport contentSupport() const override { return {true, false, true, false}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        if (Error e = newworlds::releaseFiles(target.path, over, files))
            return e;
        adapter = newworlds::translationAdapter();
        return Error::success();
    }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return newworlds::officialFiles(gameId);
    }
    std::vector<std::string> secretFiles(const std::string &gameId) const override {
        return newworlds::secretFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        if (target.gameId != "newworlds")
            return std::nullopt;
        return newworlds::contentLayout(target.path);
    }
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget & /*target*/, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = reviewContentScripts(session, newworlds::scriptLimits().scriptBytes, review))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return newworlds::scriptLimits(); }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<NewWorldsEngine>(system, target);
    }
};

} // namespace

const MetaEngine &newWorldsMetaEngine() {
    static const NewWorldsMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
