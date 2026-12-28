// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// NetImmerse engine, for games built on Numerical Design's NetImmerse,
// starting with LEGO Alpha Team (docs/engines/netimmerse/README.md). Clean-room:
// everything comes from the games' data, observing them run, or study of
// owned executables; never from NetImmerse SDK source. See CONTRIBUTING.md.
//
// LEGO Alpha Team is played by running its own program in the x86
// interpreter (alphateam/player.h), after the CD's intro movie if it's
// beside the game (video/movie.h). Its data viewer is in pages/, for
// reluva-viewer.

#include "common/log.h"
#include "engines/engine.h"
#include "engines/netimmerse/alphateam/content.h"
#include "engines/netimmerse/alphateam/player.h"
#include "engines/netimmerse/alphateam/translation.h"
#include "engines/netimmerse/formats/pac_archive.h"
#include "engines/netimmerse/pointer_input.h"
#include "audio/mixer.h"
#include "common/content_patch.h"
#include "common/content_script.h"
#include "common/detection.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/settings.h"
#include "common/verify.h"
#include "common/input_actions.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include "video/movie.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace reluva {

namespace {

// Built with `reluva --hash`: each entry needs the size and the MD5 of the
// first kDetectionHashBytes bytes.
//
// Detection keys on the language's archive, which also tells the languages
// apart; the executable, which a patch would replace, is only required to
// exist. See docs/engines/netimmerse/games/legoalphateam/formats/install.md.
const std::vector<GameVariant> kVariants = {
    // English Windows retail CD, volume LEGOATEN (October 2026).
    {"legoalphateam",
     "LEGO Alpha Team",
     "en",
     "windows",
     {{"Locale_en.pac", "333f2476ec15acf658af87f09dcbca43", 82323720}, {"LEGOATeam.exe", "", -1}}},
};

// The same game by file names alone, for releases whose hashes aren't in
// kVariants yet (other languages, patches). Used only when nothing there
// matches.
const std::vector<GameVariant> kFallback = {
    {"legoalphateam",
     "LEGO Alpha Team (unknown release)",
     "",
     "windows",
     {{"LEGOATeam.exe", "", -1}, {"Bhvr.pac", "", -1}}},
};

class NetImmerseEngine : public Engine {
public:
    NetImmerseEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        // The retail executable runs independently of the frontend event pump.
        // Do not suspend only the frontend while its virtual machine continues.
        struct PausePolicy {
            System &sys;
            ~PausePolicy() { sys.setFocusPauseAllowed(true); }
        } pausePolicy{_sys};
        _sys.setFocusPauseAllowed(false);
        if (!fs::findFile(_target.path, "LEGOATeam.exe"))
            return Error::fail("LEGO Alpha Team's program, LEGOATeam.exe, isn't in " + _target.path.string());
        // One mixer for the movie and the game; without an audio device
        // nothing plays.
        _mixer = std::make_unique<audio::Mixer>(_sys.audioRate());
        _mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        _audioOut = !audio::startMixerOutput(_sys, *_mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, _audioOut};
        // The CD's intro movie first, if it's been copied beside the game
        // (the installer leaves it on the CD); a key or click skips it.
        if (const auto intro = fs::findFile(_target.path, "lmiintro.avi")) {
            bool quit = false;
            if (Error err = video::playMovie(_sys, _audioOut ? _mixer.get() : nullptr, *intro, quit))
                std::fprintf(stderr, "%s\n", err.message.c_str());
            if (quit)
                return Error::success();
        }
        return play();
    }

private:
    // The game, until it ends or the player leaves. The mouse is held by
    // the window (the game reads its movement and draws its own pointer).
    Error play() {
        // A mod profile's folders, over the game folder.
        ContentFolderStart content;
        std::vector<std::string> unmet;
        std::vector<std::string> printed;
        if (Error e = netimmerse::alphateam::startContent(_target, content, &unmet, &printed))
            return e;
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        for (const std::string &line : printed)
            log::warning("Mod script, %s", line.c_str());
        // A translation's tables and fonts, in archives rebuilt over the
        // rest; the tools name a pack where there's no profile.
        const auto pack = _target.settings.find("translation-pack");
        std::vector<std::string> told;
        if (Error e = netimmerse::alphateam::translateFiles(
                _target.path, _target.content.get(), pack == _target.settings.end() ? "" : pack->second,
                _target.savePath / ".reluva-translation", content.layers, &told))
            return e;
        for (const std::string &line : told)
            log::warning("%s", line.c_str());
        netimmerse::alphateam::Player player(_target.path, _target.savePath, _audioOut ? _mixer.get() : nullptr);
        player.setContent(std::move(content.layers), std::move(content.patches));
        netimmerse::PointerInput<netimmerse::alphateam::Player> input(_target.settings);
        player.start();
        struct PauseHandshakeScope {
            System &sys;
            netimmerse::alphateam::Player &player;
            ~PauseHandshakeScope() {
                sys.setFocusPauseAllowed(false);
                sys.setPauseHandshake({});
                player.pause(false);
            }
        } pauseScope{_sys, player};
        _sys.setPauseHandshake([&](bool suspend) {
            if (suspend)
                input.release(player);
            return player.pause(suspend);
        });
        _sys.setFocusPauseAllowed(true);
        int width = 640;
        int height = 480;
        auto screen = [&] {
            log::warnIfFailed(_sys.initGraphics(width, height, PixelFormat::kRGBA32), "no picture");
            _screen.create(width, height, PixelFormat::kRGBA32);
            _sys.setMouseCursorVisible(false);
            _sys.setRelativeMouse(true);
        };
        screen();
        _sys.updateScreen(_screen); // black while it loads
        std::vector<uint32_t> pixels;
        // The game's frames a second, in the window's title: those it
        // shows (flips), counted over each second.
        uint64_t rateFrom = _sys.getMillis();
        uint64_t rateFrames = player.framesShown();
        auto showRate = [&](const std::string &rate) {
            _sys.setWindowTitle("Reluva - " + _target.description + (rate.empty() ? "" : " - " + rate));
        };
        showRate("");
        while (true) {
            if (const uint64_t now = _sys.getMillis(); now - rateFrom >= 1000) {
                const uint64_t frames = player.framesShown();
                char rate[48];
                std::snprintf(rate, sizeof rate, "%.1f frames a second",
                              double(frames - rateFrames) * 1000.0 / double(now - rateFrom));
                showRate(frames > 0 ? rate : "");
                rateFrom = now, rateFrames = frames;
            }
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    input.release(player);
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                input.event(player, ev);
            }
            input.update(_sys, player, _sys.getMillis());
            int w = 0;
            int h = 0;
            if (player.frame(pixels, w, h)) {
                if (w != width || h != height) {
                    width = w, height = h;
                    screen();
                }
                // 0xAARRGGBB to R, G, B, A in memory.
                for (int y = 0; y < height; ++y) {
                    uint8_t *row = _screen.row(y);
                    for (int x = 0; x < width; ++x, row += 4) {
                        const uint32_t v = pixels[size_t(y) * size_t(width) + size_t(x)];
                        row[0] = uint8_t(v >> 16), row[1] = uint8_t(v >> 8), row[2] = uint8_t(v), row[3] = 255;
                    }
                }
                _sys.updateScreen(_screen);
            }
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            bool ended = false;
            std::string error;
            if (player.finished(ended, error))
                return error.empty() ? Error::success() : Error::fail(_target.description + " stopped: " + error);
            _sys.delayMillis(5);
        }
    }

    // Whether to leave after the window was closed (or, `toLauncher`,
    // Ctrl+F5 was pressed): the player is asked, as what the game hasn't
    // saved would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. Anything since the game last saved (it saves on finishing a "
                                    "mission, and on leaving through its Exit Game) will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
    std::unique_ptr<audio::Mixer> _mixer;
    bool _audioOut = false;
};

// The CD's files an install doesn't have: the intro movie, played when
// it's beside the program, and the text the installer leaves on the CD
// (docs/engines/netimmerse/games/legoalphateam/formats/install.md).
constexpr const char *kCdOnly[] = {"lmiintro.avi", "readme.txt", "license.txt"};

// The language of the install's one locale archive, Locale_<xx>.pac, by its
// code; "" when it has none or several. Only Locale_en.pac has been seen:
// that other languages name theirs so is guessed (formats/install.md).
std::string localeLanguage(const std::filesystem::path &dir) {
    std::string found;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = fs::toLower(it->path().filename().string());
        if (name.size() != 13 || name.rfind("locale_", 0) != 0 || name.substr(9) != ".pac")
            continue;
        if (!found.empty())
            return {};
        found = name.substr(7, 2);
    }
    return found;
}

// The installer's cabinets mark the CD; the install already holds what
// they unpack, so they aren't copied.
bool isAlphaTeamCd(const std::filesystem::path &dir) {
    return fs::findFile(dir, "data1.hdr") && fs::findFile(dir, "lmiintro.avi");
}

// An install and the CD, in `dir` or the folders directly in it, the first
// of each; either may be empty.
struct AlphaTeamParts {
    std::filesystem::path install;
    std::filesystem::path cd;
};

AlphaTeamParts findAlphaTeamParts(const std::filesystem::path &dir) {
    AlphaTeamParts parts;
    std::vector<std::filesystem::path> folders = {dir};
    std::vector<std::filesystem::path> children;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec))
        if (entry.is_directory(ec))
            children.push_back(entry.path());
    std::stable_sort(children.begin(), children.end(), [](const auto &a, const auto &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    folders.insert(folders.end(), children.begin(), children.end());
    for (const auto &folder : folders) {
        if (parts.install.empty() && !detectFromTable("netimmerse", kFallback, folder).empty())
            parts.install = folder;
        else if (parts.cd.empty() && isAlphaTeamCd(folder))
            parts.cd = folder;
    }
    return parts;
}

void addAlphaTeamCd(ImportPlan &plan, const std::filesystem::path &cd) {
    for (const char *name : kCdOnly)
        if (const auto file = fs::findFile(cd, name)) {
            std::error_code ec;
            const uint64_t size = std::filesystem::file_size(*file, ec);
            const bool planned = std::any_of(plan.files.begin(), plan.files.end(),
                                             [&](const ImportPlan::File &f) { return fs::toLower(f.to) == name; });
            if (!planned)
                plan.files.push_back({*file, name, ec ? 0 : size, std::nullopt, std::nullopt});
        }
}

void noteAlphaTeamImport(ImportPlan &plan) {
    const auto has = [&](const char *name) {
        return std::any_of(plan.files.begin(), plan.files.end(),
                           [&](const ImportPlan::File &f) { return fs::toLower(f.to) == fs::toLower(name); });
    };
    plan.notes.clear();
    plan.incomplete.clear();
    if (!has("LEGOATeam.exe")) {
        plan.notes.push_back("The installed game isn't here: install it with its own setup, then add its folder "
                             "(the one with LEGOATeam.exe). Reluva doesn't install it from the CD.");
        plan.incomplete = "Add the installed game's folder (the one with LEGOATeam.exe) to import it.";
    }
    if (!has("lmiintro.avi"))
        plan.notes.push_back("Add the CD too (Add CD or Installed Game...) for the intro movie and the readme: the "
                             "game plays without them.");
    if (plan.notes.empty())
        plan.notes.push_back("The installed game, and the CD's intro movie and readme: everything the game has.");
}

class NetImmerseMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "netimmerse"; }
    const char *name() const override { return "NetImmerse"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "legoalphateam" ? std::vector<std::string>{"LEGOATeam.exe"} : std::vector<std::string>{};
    }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), kVariants, dir);
        return found.empty() ? detectFromTable(id(), kFallback, dir) : found;
    }

    // LEGO Alpha Team's mods are folders read over the game's, its archives
    // rebuilt from their members; it has none of its own to switch between.
    // A translation's text and fonts are laid over it so too.
    ContentSupport contentSupport() const override { return {true, false, true}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        if (!fs::findFile(target.path, "LEGOATeam.exe"))
            return Error::fail("LEGO Alpha Team's program, LEGOATeam.exe, isn't in " + target.path.string());
        std::vector<ContentFolderLayer> layers;
        for (const std::filesystem::path &folder : over)
            layers.push_back({folder, {}});
        files = netimmerse::alphateam::textFiles(target.path, layers);
        adapter = netimmerse::alphateam::translationAdapter();
        return Error::success();
    }
    // A mod may patch the program and its DLLs (P6.7) and have a script
    // (P6.8), once the player has agreed.
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentPatchCapability);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget &target, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = netimmerse::alphateam::reviewPatches(session, target.path, review);
            e || (e = reviewContentScripts(session, netimmerse::alphateam::scriptLimits().scriptBytes, review)))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override {
        return netimmerse::alphateam::scriptLimits();
    }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return netimmerse::alphateam::officialFiles(gameId);
    }
    std::vector<std::string> secretFiles(const std::string &gameId) const override {
        return netimmerse::alphateam::secretFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        return netimmerse::alphateam::contentLayout(target.path);
    }

    // No version is known by the files, only the one release.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "legoalphateam")
            return {};
        return {"LEGO Alpha Team", "", "", localeLanguage(dir)};
    }

    // The installer leaves the intro movie on the CD, and the game plays
    // without it.
    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "legoalphateam" || fs::findFile(dir, "lmiintro.avi"))
            return {};
        return "Its intro movie (lmiintro.avi) stays on the CD when the game is installed, so it doesn't play. To "
               "add it, import the game with its CD (Import Game..., then Add CD or Installed Game...), or copy "
               "lmiintro.avi from the CD into the game's folder.";
    }

    // Left on the CD by the installer; an import copies them in.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != "legoalphateam")
            return {};
        return {{"readme.txt", "Readme", ""}, {"license.txt", "License", ""}};
    }

    // The install, as it is, with the CD's files beside the program.
    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        const AlphaTeamParts parts = findAlphaTeamParts(source);
        if (parts.install.empty() && parts.cd.empty())
            return {};
        ImportPlan plan;
        plan.game = DetectedGame{id(), "legoalphateam", "LEGO Alpha Team", "en", "windows"};
        if (!parts.install.empty()) {
            if (const auto found = detect(parts.install); !found.empty())
                plan.game = found.front();
            addFolderToImport(plan, parts.install);
        }
        if (!parts.cd.empty())
            addAlphaTeamCd(plan, parts.cd);
        noteAlphaTeamImport(plan);
        plan.addPatchLabel.clear(); // no patch is known
        plan.addFolderLabel = "Add CD or Installed Game...";
        plan.addFolderTooltip = "Copy the game's CD too (or a copy of it), or the folder it was installed to";
        return {plan};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        const AlphaTeamParts parts = findAlphaTeamParts(file);
        if (parts.install.empty() && parts.cd.empty()) {
            message = "not LEGO Alpha Team's CD, nor the folder it was installed to";
            return false;
        }
        const size_t before = plan.files.size();
        if (!parts.install.empty()) {
            if (const auto found = detect(parts.install); !found.empty())
                plan.game = found.front();
            addFolderToImport(plan, parts.install);
        }
        if (!parts.cd.empty())
            addAlphaTeamCd(plan, parts.cd);
        if (plan.files.size() == before) {
            message = "its files are being copied already";
            return false;
        }
        noteAlphaTeamImport(plan);
        return true;
    }

    // The release's files; the DLLs the program loads; and the archives its
    // DLLs read, every file in each read back. The voices' archive is the
    // language's (Locale_en.pac), so any is taken.
    // docs/engines/netimmerse/games/legoalphateam/formats/install.md
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        auto checks = releaseChecks(kVariants, kFallback, gameId, dir);
        for (const char *dll : {"BaseClassComp", "BehaviorComp", "LegoLogicComp", "LoadComp", "DDPackedDirFileLib",
                                "NiMain", "NiAnimation", "NiCollision", "NiDirect3d", "NiA3dSound"})
            checks.push_back({std::string(dll) + ".dll", {}});
        const auto pac = archiveTest<netimmerse::PacArchive>();
        for (const char *name : {"Ambient", "Audio", "Bhvr", "Etc", "Fin", "LMap", "Map"})
            checks.push_back({std::string(name) + ".pac", pac});
        bool locale = false;
        for (auto &check : filesIn(dir, "", {".pac"}, pac))
            if (fs::toLower(check.name).rfind("locale_", 0) == 0) {
                checks.push_back(std::move(check));
                locale = true;
            }
        if (!locale)
            checks.push_back({"Locale_en.pac", pac});
        return verifyFiles(dir, checks);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "legoalphateam";
        if (caps.actionBindings)
            caps.nativeControls = NativeControls::kLauncherOnly; // Options sets mouse speed, not keys
        caps.manualPause = caps.actionBindings;
        if (caps.actionBindings)
            caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.fpsRestriction = "LEGO Alpha Team uses its native 60 Hz virtual display pacing.";
        caps.resumeRestriction = "Reluva runs the game's own program; load saved games from its own menu.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameplayCapabilities(gameId).actionBindings ? netimmerse::pointerActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<NetImmerseEngine>(system, target);
    }
};

} // namespace

const MetaEngine &netImmerseMetaEngine() {
    static const NetImmerseMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
