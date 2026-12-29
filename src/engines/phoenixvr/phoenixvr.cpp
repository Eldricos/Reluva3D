// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine, which plays
// the game from its logos.

#include "audio/mixer.h"
#include "common/content_code.h"
#include "common/developer.h"
#include "common/log.h"
#include "common/settings.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/phoenixvr/content.h"
#include "engines/phoenixvr/controls.h"
#include "engines/phoenixvr/detection.h"
#include "engines/phoenixvr/formats/save.h"
#include "engines/phoenixvr/formats/script.h"
#include "engines/phoenixvr/game/game.h"
#include "engines/phoenixvr/game/movie.h"
#include "engines/phoenixvr/translation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <optional>

namespace reluva::phoenixvr {

namespace {

// The game steps as fast as it draws (0x43a9b5), and its turning speeds are
// a step's; it was recorded stepping 60 times a second, a display's refresh
// (systems/panorama.md) *(inferred)*.
constexpr uint64_t kStepsASecond = 60;

constexpr float kDegree = 0.017453292f;

// The colours the game is drawn in: "16", as game.exe on a 16-bit display (the
// first, so the default), or "24", the pictures' own.
constexpr const char *kColour = "colour";

// How often the screen is drawn: "display", as often as the display takes, the
// view drawn between its steps and the pointer where the mouse is (the first,
// so the default); or "step", once a step, as the game.
constexpr const char *kFrames = "frames";

// Where the player's original game.exe is on Windows, typed in, for the saves' sounds' paths
// (docs/engines/phoenixvr/games/shmummy/systems/saves.md#the-original-games-folder).
constexpr const char *kOriginalFolder = "original_folder";

// A developer setting, not the game's: the scripts' reports on the console at 1 and over.
constexpr const char *kDebugLevel = "debug_level";

const char *const kGameId = "shmummy";

// A saved game's id: its file's name, Slot<n>.sav, as the game writes it (0x4326f0).
std::string slotFile(int n) {
    return "Slot" + std::to_string(n) + ".sav";
}

std::optional<int> slotOf(const std::string &id) {
    for (int n = 0; n < kSaveSlots; n++)
        if (id == slotFile(n))
            return n;
    return std::nullopt;
}

// A key's Windows key code (VK_), as the game keeps its keys by, or -1 for one it has no use for.
int windowsKey(uint32_t k) {
    if (k >= 'a' && k <= 'z')
        return int(k - 'a' + 'A');
    if ((k >= '0' && k <= '9') || k == key::kBackspace || k == key::kTab || k == key::kReturn || k == key::kEscape ||
        k == key::kSpace)
        return int(k);
    if (k >= key::kF1 && k < key::kF1 + 12)
        return int(0x70 + k - key::kF1);
    if (k >= key::kKp0 && k <= key::kKp0 + 9)
        return int(0x60 + k - key::kKp0);
    switch (k) {
    case key::kPageUp:
        return 0x21;
    case key::kPageDown:
        return 0x22;
    case key::kEnd:
        return 0x23;
    case key::kHome:
        return 0x24;
    case key::kLeft:
        return 0x25;
    case key::kUp:
        return 0x26;
    case key::kRight:
        return 0x27;
    case key::kDown:
        return 0x28;
    case key::kInsert:
        return 0x2d;
    case key::kDelete:
        return 0x2e;
    case key::kKpMultiply:
        return 0x6a;
    case key::kKpPlus:
        return 0x6b;
    case key::kKpMinus:
        return 0x6d;
    case key::kKpPeriod:
        return 0x6e;
    case key::kKpDivide:
        return 0x6f;
    case key::kLShift:
        return 0xa0;
    case key::kRShift:
        return 0xa1;
    case key::kLCtrl:
        return 0xa2;
    case key::kRCtrl:
        return 0xa3;
    default:
        return -1;
    }
}

/**
 * The game running: its logos, its main menu and its five levels, until
 * the player quits.
 */
class PhoenixvrEngine : public Engine {
public:
    PhoenixvrEngine(System &system, const GameTarget &target)
        : _sys(system), _target(target), _controls(target.settings) {}

    Error run() override {
        if (Error err = _sys.initGraphics(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle(("Reluva - " + _target.description).c_str());
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        // Without sound the game plays on silent.
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        _game.setMixer(heard ? &mixer : nullptr);
        _game.setMoviePlayer([this, &mixer, heard](const std::filesystem::path &file, int track) {
            playMovie(file, track, heard ? &mixer : nullptr);
        });
        _game.setSaveFolder(_target.savePath);
        if (const auto folder = _target.settings.find(kOriginalFolder); folder != _target.settings.end())
            _game.setOriginalFolder(folder->second);
        const auto colour = _target.settings.find(kColour);
        _game.setColour(colour != _target.settings.end() && colour->second == "24" ? ColourDepth::kTrue
                                                                                   : ColourDepth::kHigh);
        const auto frames = _target.settings.find(kFrames);
        _everyRefresh = frames == _target.settings.end() || frames->second != "step";
        _sys.setRelativeMouse(true);
        if (kDeveloperKeys) {
            const auto level = _target.settings.find(kDebugLevel);
            log::setDebugLevel(level == _target.settings.end() ? 0 : std::atoi(level->second.c_str()));
        }
        // A mod profile's folders, over the game's.
        std::vector<ContentFolderLayer> layers;
        std::vector<std::string> unmet;
        std::vector<std::string> printed;
        if (Error err = startContent(_target, layers, &unmet, &printed))
            return err;
        for (const std::string &line : printed)
            log::warning("Mod script, %s", line.c_str());
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        // A translation's files, written where the profile keeps its own,
        // read over the mods'. Without a profile's, the tools name a pack.
        const auto pack = _target.settings.find("translation-pack");
        if (_target.content || pack != _target.settings.end()) {
            const std::filesystem::path folder =
                (_target.savePath.empty() ? std::filesystem::temp_directory_path() / "reluva-phoenixvr"
                                          : _target.savePath / ".reluva-cache") /
                "translation";
            std::map<std::string, std::string> tips;
            std::vector<std::string> told;
            if (Error err = translateFiles(_target.path, layers, _target.content.get(),
                                           pack == _target.settings.end() ? "" : pack->second, folder, tips, &told))
                return err;
            for (const std::string &line : told)
                log::warning("%s", line.c_str());
            _game.setTips(std::move(tips));
        }
        _files = Folder(_target.path, std::move(layers));
        const Error err = playGame();
        if (_timed)
            _sys.setFocusPauseScreen(FocusPauseScreen::kDimmed);
        log::setDebugLevel(0);
        _sys.setRelativeMouse(false);
        _game.setMoviePlayer({});
        _game.setMixer(nullptr);
        if (heard)
            _sys.stopAudio();
        return err;
    }

private:
    /**
     * The game as game.exe runs it (0x427440, 0x40b470): the logos, then over
     * and over the main menu's script and, once it ends, the levels from the
     * first or the one a game was loaded in, each when the one before ends
     * (0x40b580), until a script or the player quits.
     */
    Error playGame() {
        // Continue Game: the saved game loaded from the main menu, as its Load does, without the logos first.
        std::optional<int> resume;
        if (!_target.resumeSave.empty()) {
            resume = slotOf(_target.resumeSave);
            if (!resume || !_game.slot(*resume))
                return Error::fail("phoenixvr: no saved game " + _target.resumeSave);
        } else if (Error err = _game.start(_files, "", "Logos.lst")) {
            log::warning("phoenixvr: %s", err.message.c_str());
        } else {
            play();
        }
        while (!_quit && !_game.quitAsked()) {
            if (Error err = _game.start(_files, "", "Script.lst"))
                return err;
            _game.display(Panels::kMainMenu, true);
            if (resume) {
                const Error err = _game.load(*resume);
                resume.reset();
                if (err)
                    return err;
            }
            play();
            if (_quit || _game.quitAsked())
                break;
            int level = 0;
            if (_game.loadPending())
                level = _game.level();
            else
                _game.newGame();
            while (level < Game::kLevels && !_quit && !_game.quitAsked() && !_game.menuAsked()) {
                if (Error err = _game.start(_files, "level" + std::to_string(level + 1)))
                    return err;
                play();
                _game.endLevel();
                // A game loaded from another level has set the one before its own.
                level = _game.level() + 1;
            }
        }
        return Error::success();
    }

    /**
     * Plays the script started until it ends or the window is closed. Esc
     * is only kept, as the game's: it reads it only in the engine's states
     * 1 and 2 (0x43ea53), and the game makes it in state 0 (0x427419).
     */
    void play() {
        logReports();
        Surface screen;
        screen.create(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32);
        const uint64_t start = _sys.getMillis();
        uint64_t last = start;
        uint64_t steps = 0; // since the start
        while (!_quit && !_game.ended() && !_game.quitAsked()) {
            // While the gauge runs out a puzzle's time (levels 3 to 5), a pause hides the screen from study.
            const bool timed = _game.gauge().shown();
            if (timed != _timed) {
                _sys.setFocusPauseScreen(timed ? FocusPauseScreen::kBlack : FocusPauseScreen::kDimmed);
                _timed = timed;
            }
            pollEvents();
            applyControls();
            const uint64_t now = _sys.getMillis();
            const uint64_t due = (now - start) * kStepsASecond / 1000;
            if (due > steps) {
                stepControls(float(now - last) / 1000);
                applyControls();
                // A button pressed since the last step counts as held in it, though let go since.
                const bool pressedLeft = _controls.takePressed(false);
                const bool pressedRight = _controls.takePressed(true);
                _game.setButtons(_controls.left() || pressedLeft, _controls.right() || pressedRight);
                // The gauge goes by the clock, not by the steps (0x41c64d), so a slow machine doesn't slow it;
                // a movie the step played counts too, as nothing sets the clock's mark again after one.
                _game.step(pressedLeft || pressedRight, float(now - last) / 1000);
                last = now;
                logReports();
                // Behind, the game steps slower rather than catching up, as it steps once a frame.
                steps = due;
                if (!_everyRefresh) {
                    _game.draw(screen);
                    _sys.updateScreen(screen);
                }
            }
            if (_everyRefresh) {
                const float into = float(_sys.getMillis() - start) * float(kStepsASecond) / 1000 - float(steps);
                _game.draw(screen, std::clamp(into, 0.0f, 1.0f));
                _sys.updateScreen(screen);
            }
            _sys.delayMillis(1);
        }
    }

    /** Plays a movie to its end, or until Esc or the space bar, or what they're bound to (0x43c97c: keys 27 and 32). */
    void playMovie(const std::filesystem::path &file, int track, audio::Mixer *mixer) {
        if (_quit)
            return;
        Movie movie;
        if (Error err = movie.open(file, track)) {
            log::warning("phoenixvr: %s", err.message.c_str());
            return;
        }
        log::debug(1, "phoenixvr: movie %s", file.filename().string().c_str());
        Surface screen;
        screen.create(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32);
        movie.start(mixer);
        const uint64_t start = _sys.getMillis();
        (void)_controls.takeSkip();
        uint64_t last = start;
        for (bool playing = true; playing;) {
            pollEvents();
            const uint64_t now = _sys.getMillis();
            stepControls(float(now - last) / 1000);
            last = now;
            if (_controls.takeSkip())
                playing = false;
            if (_quit)
                break;
            playing = movie.step(double(_sys.getMillis() - start) / 1000) && playing;
            movie.draw(screen);
            _sys.updateScreen(screen);
            _sys.delayMillis(5);
        }
        movie.stop();
        // What the pointer and its buttons did over the movie isn't the game's; the keys are, let go or not.
        (void)_controls.takeMove();
        (void)_controls.takePressed(false);
        (void)_controls.takePressed(true);
        log::debug(1, "phoenixvr: movie over");
    }

    void pollEvents() {
        Event ev;
        while (_sys.pollEvent(ev)) {
            if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                _quit = true;
            else if (kDeveloperKeys && ev.type == EventType::kKeyDown && ev.key == key::kF1 + 11 &&
                     (ev.mods & keymod::kShift))
                logState();
            else
                _controls.event(ev);
        }
    }

    void stepControls(float seconds) {
        std::array<GamepadState, 2> states;
        std::array<const GamepadState *, 2> pads{};
        for (int player = 0; player < 2; player++)
            if (_sys.readGamepad(player, states[size_t(player)]))
                pads[size_t(player)] = &states[size_t(player)];
        _controls.step(pads, seconds);
    }

    // The keys and the pointer's moves the controls have given since the last time, to the game.
    void applyControls() {
        for (const auto &[k, down] : _controls.takeKeys())
            _game.setKey(windowsKey(k), down);
        if (const auto [dx, dy] = _controls.takeMove(); dx || dy)
            _game.moveMouse(dx, dy);
    }

    // Shift+F12, a developer key: where the player is, for a test to point the mouse by.
    void logState() {
        const Look &look = _game.look();
        log::debug(1, "phoenixvr: state %s panel %d mode %d view %.2f %.2f pointer %.1f %.1f %.2f %.2f spot %d",
                   _game.warp() ? _game.warp()->picture.c_str() : "-", _game.panels().current(), int(look.mode()),
                   double(look.view().yaw / kDegree), double(look.view().pitch / kDegree),
                   double((look.pointerX() + 1) * Game::kWidth / 2), double((look.pointerY() + 1) * Game::kHeight / 2),
                   double(look.pointerYaw() / kDegree), double(look.pointerPitch() / kDegree),
                   _game.spotUnderPointer());
    }

    void logReports() {
        for (const std::string &r : _game.takeReports())
            log::debug(1, "phoenixvr: %s", r.c_str());
    }

    System &_sys;
    GameTarget _target;
    Folder _files; // the game's, a profile's layers over it
    Game _game;
    Controls _controls;
    bool _quit = false;
    bool _everyRefresh = false; // the frames setting's "display": drawn every pass, between steps
    bool _timed = false;        // the pause's screen set black for the gauge
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a PhoenixvrEngine to run one.
 */
class PhoenixvrMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "phoenixvr"; }
    const char *name() const override { return "Phoenix VR"; }

    // 4X Technologies' engine for a family of adventures (docs/engines/phoenixvr/README.md).
    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"game.exe", "shicon.ico"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kGameId)
            return title;
        title.name = "Sherlock Holmes: The Mystery of the Mummy";
        // The one release in the table is the English CD's; an unknown one's language isn't known.
        if (!detectFromTable(id(), variants(), dir).empty())
            title.language = "English";
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"ReadMe.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found = detectGame(id(), dir);
        if (!found.empty() && !phoenixvr::missingParts(dir).empty())
            found.front().description += " (without its CD: import it with the CD to play)";
        return found;
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kGameId ? phoenixvr::missingParts(dir) : std::string();
    }

    // The release's two files, and each level's script and the logos': as the game passes over a line it
    // can't use, a script is only known to be whole by its warps, which every one of the game's has.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        static const std::vector<GameVariant> kByName = {
            {kGameId, "", "", "", {{"game.exe", "", -1}, {"Script.lst", "", -1}}}};
        std::vector<FileCheck> checks = releaseChecks(variants(), kByName, gameId, dir);
        const FileTest script = [](const std::filesystem::path &file) -> std::string {
            std::vector<uint8_t> data;
            Script parsed;
            if (!readFile(file, data))
                return "can't be read";
            if (Error err =
                    parseScript(std::string_view(reinterpret_cast<const char *>(data.data()), data.size()), parsed))
                return err.message;
            return parsed.warps.empty() ? "has no warps" : std::string();
        };
        checks.push_back({"logos.lst", script});
        for (int level = 1; level <= Game::kLevels; level++)
            checks.push_back({"level" + std::to_string(level) + "/Script.lst", script});
        return verifyFiles(dir, checks);
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return phoenixvr::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return phoenixvr::addToImport(id(), plan, file, message);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        // It has no controls menu: every control is Reluva's to bind (playActions).
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.actionBindings = true;
        caps.resume = true;
        // The steps and the gauge go by the clock, which the pause stops, and the sound is paused with it.
        caps.manualPause = true;
        // A cap below the 60 steps a second would slow the game in its once-a-step frames, which step as drawn.
        caps.minimumSafeFps = 60;
        caps.maximumSafeFps = 240;
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? playActions() : std::vector<InputAction>{};
    }

    // Each slot the game's own menus would list, if its file is sound.
    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        std::vector<SavedGameInfo> saves;
        if (target.gameId != kGameId || target.savePath.empty())
            return saves;
        for (int n = 0; n < kSaveSlots; n++) {
            const std::filesystem::path file = target.savePath / slotFile(n);
            std::vector<uint8_t> data;
            SaveGame save;
            if (!readFile(file, data) || readSave(data, save) || save.level >= uint32_t(Game::kLevels))
                continue;
            std::error_code ec;
            const auto written = std::filesystem::last_write_time(file, ec);
            int64_t modified = 0;
            if (!ec)
                modified = std::chrono::duration_cast<std::chrono::seconds>(
                               (written - std::filesystem::file_time_type::clock::now()) +
                               std::chrono::system_clock::now().time_since_epoch())
                               .count();
            saves.push_back(
                {slotFile(n), "Slot " + std::to_string(n + 1) + ", Level " + std::to_string(save.level + 1), modified});
        }
        return saves;
    }

    std::vector<GameOption> engineOptions() const override {
        std::vector<GameOption> options = {
            {kColour,
             "Colours",
             "16-bit as the game draws them, its pictures dithered to 65,536 colours; or the pictures' own 24-bit "
             "colour, without the dither's grain",
             true,
             {{"16", "16-bit, as the Game"}, {"24", "24-bit"}}},
            {kFrames,
             "Frames",
             "As often as the display refreshes, the turning drawn between steps and the pointer where the mouse is, "
             "the game still stepping 60 times a second; or once a step, 60 times a second, as the game",
             true,
             {{"display", "As the Display Refreshes"}, {"step", "Once a Step, as the Game"}}}};
        GameOption folder{kOriginalFolder,
                          "Original Game's Folder",
                          "Where the original game is on Windows, as C:\\Games\\Mummy or its game.exe, for saves "
                          "copied to it: it plays a saved game's sounds only from its own folder. Left empty, "
                          "the folder its installer uses, or the one a loaded game had. If the original is moved, "
                          "set its new folder here, then load and save again each game that's to go to it",
                          true,
                          {}};
        folder.text = true;
        options.push_back(folder);
        if (kDeveloperKeys)
            options.push_back({kDebugLevel,
                               "Developer: Console Output",
                               "What the scripts report, on the console, as the game runs",
                               true,
                               {{"0", "None"}, {"1", "The Scripts' Reports"}}});
        return options;
    }

    // Mods are folders of files found before the game's: it has no mods of
    // its own to switch between.
    // A translation's text is written into the game's lists and its font.
    // Its messages are shown as they're spoken, so they are its subtitles:
    // Reluva draws none of its own.
    ContentSupport contentSupport() const override { return {true, false, true, false}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        if (Error e = releaseFiles(target.path, over, files))
            return e;
        adapter = translationAdapter();
        return Error::success();
    }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return phoenixvr::officialFiles(gameId);
    }
    std::vector<std::string> secretFiles(const std::string &gameId) const override {
        return phoenixvr::secretFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        if (target.gameId != kGameId)
            return std::nullopt;
        return phoenixvr::contentLayout(target.path);
    }
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget & /*target*/, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = reviewContentScripts(session, scriptLimits().scriptBytes, review))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return scriptLimits(); }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<PhoenixvrEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::phoenixvr

namespace reluva {

const MetaEngine &phoenixvrMetaEngine() {
    static const phoenixvr::PhoenixvrMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
