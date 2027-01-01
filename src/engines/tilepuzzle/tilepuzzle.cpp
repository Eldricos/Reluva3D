// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tile Puzzle: an engine of Reluva's own for new games, not one worked out
// from an old one. Its MetaEngine takes any folder with a list of levels
// for a game; its Engine runs the screens.

#include "common/settings.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/tilepuzzle/formats/packed_game.h"
#include "engines/tilepuzzle/formats/starter.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/game/world.h"
#include "engines/tilepuzzle/ui/menus.h"
#include "engines/tilepuzzle/ui/pace.h"
#include "engines/tilepuzzle/ui/play_screen.h"

#include <algorithm>

namespace reluva::tilepuzzle {

namespace {

constexpr const char *kGameId = "tilepuzzle";
constexpr const char *kName = "Tile Puzzle";
constexpr const char *kMusicVolume = "music_volume";
constexpr const char *kColorSymbols = "color_symbols";
constexpr size_t kMostNamed = 4; // of the files that are missing
constexpr const char *kGameSpeed = "game_speed";
constexpr int kSlowest = 50; // percent of full speed

/** The game running: its screens, one over the other. */
class TilePuzzleEngine : public Engine {
public:
    TilePuzzleEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        Pack pack;
        if (Error err = Pack::load(_target.path, pack))
            return err;
        Art art;
        std::error_code ec;
        const std::filesystem::path tiles = _target.path / kTilesFile;
        if (std::filesystem::exists(tiles, ec))
            if (Error err = art.loadSheet(tiles))
                return err;
        const auto symbols = _target.settings.find(kColorSymbols);
        art.setSymbols(symbols == _target.settings.end() || symbols->second != "off");
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const int musicVolume = settings::volume(_target.settings, kMusicVolume);
        mixer.setTypeVolume(audio::SoundType::kMusic, musicVolume);
        // Without an output, the game is silent but plays.
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        struct AudioOff { // stops the output before the mixer goes
            System &sys;
            ~AudioOff() { sys.stopAudio(); }
        } audioOff{_sys};
        Sounds sounds(mixer, _target.path);
        Music music(_sys, heard && musicVolume > 0 ? &mixer : nullptr, _target.path, instruments());
        Context ctx{std::move(pack),
                    std::move(art),
                    Progress(_target.savePath),
                    Unfinished(_target.savePath),
                    sounds,
                    music,
                    _sys,
                    {},
                    {},
                    {},
                    0};
        _sys.setWindowTitle("Reluva - " + ctx.pack.title);
        _screens.push_back(makeTitleScreen());
        _screens.back()->shown(ctx);
        if (!_target.resumeSave.empty()) {
            std::unique_ptr<Screen> left = makeResumedScreen(ctx, _target.resumeSave);
            if (!left)
                return Error::fail("The game left in " + _target.resumeSave + " can't be gone on with");
            ctx.push(std::move(left));
            change(ctx);
        }

        Controls controls(_target.settings);
        Pace pace(_sys.getMillis());
        const int speed = gameSpeed();
        while (!_screens.empty()) {
            controls.beginFrame();
            bool changed = false;
            bool touched = false;
            Event ev;
            while (!_screens.empty() && _sys.pollEvent(ev)) {
                touched = true;
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (!mayLeave(ctx, ev.type == EventType::kReturnToLauncher))
                        continue;
                    for (const auto &screen : _screens)
                        screen->leaving(ctx);
                    return Error::success();
                }
                controls.event(ev);
                _screens.back()->event(ctx, ev);
                changed |= change(ctx);
            }
            const int ticks =
                pace.ticks(_sys.getMillis(), !_screens.empty() && _screens.back()->isPlay() ? speed : 100);
            // Between two ticks, nothing moves unless there's an event.
            if (ticks == 0 && !touched) {
                _sys.delayMillis(1);
                continue;
            }
            controls.endFrame(_sys, ticks);
            if (_screens.empty())
                break;
            // The key that closed a screen isn't meant for the one behind it.
            if (!changed)
                _screens.back()->update(ctx, controls, ticks);
            change(ctx);
            if (_screens.empty())
                break;
            if (Error err = show(ctx))
                return err;
            // Once the screen is there: a long recording takes a moment to read.
            if (const std::optional<std::string> tune = _screens.back()->tune(ctx))
                music.play(*tune);
            _sys.delayMillis(1);
        }
        return Error::success();
    }

private:
    // In percent.
    int gameSpeed() const {
        const auto speed = _target.settings.find(kGameSpeed);
        int percent = 0;
        return speed != _target.settings.end() && parseNumber(speed->second, percent)
                   ? std::clamp(percent, kSlowest, 100)
                   : 100;
    }

    std::filesystem::path instruments() const {
        const auto file = _target.settings.find(settings::kMidiInstruments);
        return file == _target.settings.end() ? "" : file->second;
    }

    // Takes away and adds the screens asked for, if any.
    bool change(Context &ctx) {
        bool changed = false;
        // One that's shown may ask at once: a level for its story, before it's seen or heard itself.
        while (ctx.popped > 0 || !ctx.pushed.empty()) {
            for (; ctx.popped > 0; --ctx.popped)
                _screens.pop_back();
            for (auto &screen : std::exchange(ctx.pushed, {}))
                _screens.push_back(std::move(screen));
            if (!_screens.empty())
                _screens.back()->shown(ctx);
            changed = true;
        }
        return changed;
    }

    bool mayLeave(const Context &ctx, bool toLauncher) {
        const bool unsaved =
            std::any_of(_screens.begin(), _screens.end(), [&ctx](const auto &screen) { return screen->unsaved(ctx); });
        return !unsaved || _sys.confirmQuit("The game isn't saved. Leave without saving it?", toLauncher);
    }

    Error show(const Context &ctx) {
        const Screen &screen = *_screens.back();
        if (screen.width() != _surface.w || screen.height() != _surface.h) {
            if (Error err = _sys.initGraphics(screen.width(), screen.height(), PixelFormat::kCLUT8))
                return err;
            _surface.create(screen.width(), screen.height(), PixelFormat::kCLUT8);
            _sys.setPalette(palette().data(), 0, int(palette().size()));
        }
        screen.draw(ctx, _surface);
        _sys.updateScreen(_surface);
        return Error::success();
    }

    System &_sys;
    GameTarget _target;
    Surface _surface;
    std::vector<std::unique_ptr<Screen>> _screens;
};

/** The engine as the launcher sees it: each folder with a game made for it is a game of its own. */
class TilePuzzleMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "tilepuzzle"; }
    const char *name() const override { return kName; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        const std::string title = Pack::readTitle(dir);
        if (title.empty())
            return {};
        return {{id(), kGameId, title, "", ""}};
    }

    Error verifyGameFiles(const std::string & /*gameId*/, const std::filesystem::path &dir) const override {
        Pack pack;
        if (Error err = Pack::load(dir, pack))
            return err;
        std::error_code ec;
        Art art;
        return std::filesystem::exists(dir / kTilesFile, ec) ? art.loadSheet(dir / kTilesFile) : Error::success();
    }

    std::string missingContent(const std::string & /*gameId*/, const std::filesystem::path &dir) const override {
        const std::vector<std::string> missing = Pack::missingFiles(dir);
        if (missing.empty())
            return {};
        std::string names;
        for (size_t i = 0; i < std::min(missing.size(), kMostNamed); ++i)
            names += (i ? ", " : "") + missing[i];
        if (missing.size() > kMostNamed)
            names += " and " + std::to_string(missing.size() - kMostNamed) + " more";
        return "The game names files that aren't in its folder, and is played without them: " + names +
               ". Put them there to have them.";
    }

    GameTitleInfo titleInfo(const std::string & /*gameId*/, const std::filesystem::path &dir) const override {
        const std::string title = Pack::readTitle(dir);
        return {title.empty() ? kName : title, "", "", ""};
    }

    std::vector<std::string> iconCandidates(const std::string & /*gameId*/) const override { return {"icon.png"}; }

    std::string newGameNote() const override {
        return "A new game has one empty level. Start it and choose Level Editor to build it; F1 there shows the keys.";
    }
    Error makeNewGame(const std::filesystem::path &dir, const std::string &title) const override {
        return createPack(dir, title);
    }

    std::vector<IncludedGame> includedGames() const override {
        return {{starterTitle(),
                 "A copy of the game that comes with Reluva, to play, or to take apart in its Level Editor."}};
    }
    Error copyIncludedGame(size_t /*which*/, const std::filesystem::path &dir,
                           const std::string &title) const override {
        return copyStarter(dir, title);
    }

    std::string gameFileType() const override { return kPackedType; }
    Error openGameFile(const std::filesystem::path &file, const std::filesystem::path &dir) const override {
        return unpackGame(file, dir);
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption volume;
        volume.key = kMusicVolume;
        volume.label = "Music Volume";
        volume.tooltip = "The music, beside the sounds.";
        volume.choices = {{"100", "100%"}};
        for (int percent = 0; percent <= 200; percent += 10)
            if (percent != 100)
                volume.choices.push_back({std::to_string(percent), std::to_string(percent) + "%"});
        GameOption instruments;
        instruments.key = settings::kMidiInstruments;
        instruments.label = "Music Instruments";
        instruments.tooltip = "A sound font (.sf2) or DLS file of your own for a game's MIDI music to play on. Left "
                              "empty, Reluva's own instruments, which sound like a sound card of the time.";
        instruments.text = true;
        instruments.fileTypes = "sf2;dls";
        GameOption speed;
        speed.key = kGameSpeed;
        speed.label = "Game Speed";
        speed.tooltip = "How fast a level goes, for those who want longer to think or to press a key. Everything in it "
                        "slows alike, its time limit too, so medals and best times mean the same.";
        for (int percent = 100; percent >= kSlowest; percent -= 10)
            speed.choices.push_back({std::to_string(percent), std::to_string(percent) + "%"});
        GameOption symbols;
        symbols.key = kColorSymbols;
        symbols.label = "Colour Symbols";
        symbols.tooltip =
            "A small shape for each colour on doors, keys, gates and all else that goes by its colour, for "
            "those who can't tell the colours apart.";
        symbols.choices = {{"on", "On"}, {"off", "Off"}};
        return {std::move(volume), std::move(instruments), std::move(speed), std::move(symbols)};
    }

    GameplayCapabilities gameplayCapabilities(const std::string & /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.manualPause = true;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        // The game goes by its own ticks, however many frames are drawn.
        caps.minimumSafeFps = 30;
        caps.maximumSafeFps = 360;
        caps.resume = true;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        const Unfinished unfinished(target.savePath);
        Pack pack;
        if (unfinished.last().empty() || Pack::load(target.path, pack))
            return {};
        std::vector<SavedGameInfo> games;
        for (const Pack::Entry &e : pack.levels)
            if (const Unfinished::Game *game = unfinished.find(e.file, e.level))
                games.push_back({e.file, e.level.title + ", " + movesText(game->moves), game->left});
        return games;
    }

    std::vector<InputAction> inputActions(const std::string & /*gameId*/) const override { return gameActions(); }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<TilePuzzleEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::tilepuzzle

namespace reluva {

const MetaEngine &tilepuzzleMetaEngine() {
    static const tilepuzzle::TilePuzzleMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
