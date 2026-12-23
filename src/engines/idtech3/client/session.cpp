// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/client/session.h"

#include "audio/mixer.h"
#include "common/events.h"
#include "common/log.h"
#include "common/config.h"
#include "common/native_binding_sync.h"
#include "engines/idtech3/client/player_input.h"
#include "common/settings.h"
#include "common/zip.h"
#include "engines/idtech3/client/menu_page.h"
#include "engines/idtech3/client/play_page.h"
#include "engines/idtech3/client/sp_play_page.h"
#include "engines/idtech3/client/start_page.h"
#include "engines/idtech3/filesystem.h"

#include <cstdio>

namespace reluva::idtech3 {

namespace {

constexpr int kScreenW = 640;
constexpr int kScreenH = 480;

GameInfo gameFor(const GameTarget &target) {
    // As the release in its folder has it.
    const GameInfo *found = findGame(target.gameId);
    return forRelease(found ? *found : games().front(), target.path);
}

} // namespace

Session::Session(System &system, GameTarget target, ToolPages tools)
    : _sys(system), _target(std::move(target)), _tools(std::move(tools)), _game(gameFor(_target)) {
}

Error Session::run() {
    std::vector<std::string> warnings;
    // The Expansion Pack, unless this game's entry says to leave it out.
    const auto setting = _target.settings.find("expansion");
    const bool expansion = setting == _target.settings.end() || setting->second != "0";
    const std::vector<std::string> skip =
        expansion ? std::vector<std::string>{} : std::vector<std::string>{kExpansionPak};
    // The mod the entry plays (as the original's +set fs_game), if any.
    const auto modSetting = _target.settings.find("mod");
    std::string mod =
        modSetting == _target.settings.end() ? std::string() : modFolderName(modSetting->second, _game.baseDir);
    if (!_target.resumeSave.empty()) {
        const auto saves = SpPlayPage::localSaves(_target);
        if (std::none_of(saves.begin(), saves.end(), [&](const auto &save) { return save.id == _target.resumeSave; }))
            return Error::fail("Requested Elite Force save is unavailable or incompatible");
    }
    if (Error err = mountFiles(mod, skip, warnings))
        return err;

    if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
        return err;
    _screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);

    // One mixer for every page's sounds; without audio output, none.
    audio::Mixer mixer(_sys.audioRate());
    mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
    const bool audioOut = !audio::startMixerOutput(_sys, mixer);
    struct AudioOff { // stops the output before the mixer goes
        System &sys;
        ~AudioOff() { sys.stopAudio(); }
    } audioOff{_sys};

    PageContext ctx{_sys,
                    _screen,
                    _files,
                    _shaders,
                    _game,
                    warnings,
                    modSavePath(_target.savePath, mod),
                    audioOut ? &mixer : nullptr,
                    {},
                    {},
                    {},
                    {},
                    {},
                    {},
                    {},
                    {},
                    _target.path,
                    false,
                    {},
                    singlePlayerDir(_target.path, _game, expansion),
                    mod,
                    _target.savePath,
                    false,
                    {},
                    {},
                    {},
                    {},
                    false,
                    false};
    // A pak just downloaded: in the search path at once, above the
    // rest, and the shader scripts read again (it may bring its own).
    int added = 0;
    ctx.addPak = [this, &added](const std::filesystem::path &path) {
        auto zip = std::make_unique<ZipArchive>();
        if (Error err = zip->open(path))
            return err;
        _files.add(std::move(zip), kDownloadPriority + ++added);
        _shaders.load(_files, _game.shaderDir, nullptr);
        return Error::success();
    };
    ctx.addFile = [this, &added](const std::string &name, const std::filesystem::path &path) {
        _files.add(std::make_unique<FileArchive>(name, path), kDownloadPriority + ++added);
    };
    ctx.actionSettings = _target.settings;
    startSettings(ctx);
    // Opt in per target. Mods have separate native configuration and must
    // not share a baseline with the unmodified game.
    bool synchronizationBlocked = false;
    auto synchronize = [&](bool entering) {
        if (synchronizationBlocked)
            return;
        if (!_target.bindingConfig || !_target.bindingConfig->has(_target.target, "native_binding_sync") ||
            _target.bindingConfig->get(_target.target, "native_binding_sync") != "1" || !ctx.gameDir.empty() ||
            _target.gameId != "stvef" || ctx.savePath.empty())
            return;
        class SavedNativeAdapter : public input::NativeBindingAdapter {
        public:
            SavedNativeAdapter(PageContext &context, input::BindingSnapshot order)
                : _context(context), _order(std::move(order)) {}
            input::BindingSnapshot readBindings() const override { return adapter().readBindings(); }
            bool storageUnchanged() const override { return nativeConfigUnchanged(_context); }
            bool canApplyBindings(const input::BindingSnapshot &expected,
                                  const input::BindingSnapshot &changes) const override {
                return adapter().canApplyBindings(expected, changes);
            }
            bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override {
                const auto before = _context.bindings;
                if (!adapter().applyBindings(expected, changes))
                    return false;
                if (saveConfig(_context))
                    return true;
                _context.bindings = before;
                return false;
            }

        private:
            NativeKeyBindingAdapter adapter() const {
                NativeKeyBindingAdapter keys(_context.bindings);
                keys.preferOrder(_order);
                return keys;
            }
            PageContext &_context;
            input::BindingSnapshot _order;
        };
        const auto actions = PlayerInput::inputActions();
        SavedNativeAdapter native(
            ctx, input::ConfigBindingAdapter(*_target.bindingConfig, _target.target, actions).readBindings());
        if (!input::synchronizeNativeBindings(*_target.bindingConfig, _target.target, actions, native, entering,
                                              synchronizationBlocked))
            return;
        ctx.actionSettings = _target.bindingConfig->settingsFor(_target.target);
        input::ConfigBindingAdapter launcher(*_target.bindingConfig, _target.target, actions);
        std::set<std::string> invalid;
        input::useAcknowledgedNativeBindings(ctx.actionSettings, launcher.readBaseline(invalid), native.readBindings());
    };
    synchronize(true);
    struct SaveConfig { // keeps settings changed while running, however it ends
        PageContext &ctx;
        ~SaveConfig() { saveConfig(ctx); }
    } saveOnExit{ctx};

    // The pages, built again (from the start page, or the page that
    // asked) each time the game's files change: a mod chosen in the
    // menus.
    std::string resumePage;
    while (true) {
        std::string switchedFrom;
        if (Error err = runPages(ctx, resumePage, switchedFrom))
            return err;
        if (switchedFrom.empty()) {
            if (saveConfig(ctx))
                synchronize(false);
            else if (_target.bindingConfig && ctx.gameDir.empty() && _target.gameId == "stvef" &&
                     _target.bindingConfig->get(_target.target, "native_binding_sync") == "1")
                _target.bindingConfig->setBindingSyncOutcome(
                    _target.target, "Native configuration save failed; baseline not advanced.");
            return Error::success();
        }
        // fs_game changed and vid_restart run: the files mounted again
        // for the mod (or none), its own settings, and the menus over.
        const std::string next = modFolderName(ctx.cvars.string("fs_game"), _game.baseDir);
        if (saveConfig(ctx))
            synchronize(false);
        else if (_target.bindingConfig && ctx.gameDir.empty() && _target.gameId == "stvef" &&
                 _target.bindingConfig->get(_target.target, "native_binding_sync") == "1")
            _target.bindingConfig->setBindingSyncOutcome(_target.target,
                                                         "Native configuration save failed; baseline not advanced.");
        warnings.clear();
        if (Error err = mountFiles(next, skip, warnings))
            return err;
        added = 0;
        ctx.gameDir = next;
        ctx.savePath = modSavePath(_target.savePath, next);
        ctx.cvars = CvarStore();
        ctx.bindings = KeyBindings();
        ctx.actionSettings = _target.settings;
        startSettings(ctx);
        synchronize(true);
        resumePage = switchedFrom;
    }
}

// The game's files for a mod (or none), and their shader scripts.
// Damaged archives or scripts don't stop the game; they're kept in
// `warnings` (the viewer's Files page lists them) and logged, so they're
// seen in reluva too.
Error Session::mountFiles(const std::string &mod, const std::vector<std::string> &skip,
                          std::vector<std::string> &warnings) {
    const size_t before = warnings.size();
    if (Error err = mountGame(_files, _target.path, _target.savePath, _game.baseDir, mod, warnings, skip))
        return err;
    std::printf("Game files: %s%s\n", _game.baseDir.c_str(), mod.empty() ? "" : (" and the mod " + mod).c_str());
    _shaders.load(_files, _game.shaderDir, &warnings);
    for (size_t i = before; i < warnings.size(); i++)
        log::warning("%s", warnings[i].c_str());
    return Error::success();
}

// The settings for the files mounted: the mod's own, or, until it has
// some, the game's; fs_game says which mod is played (set only from
// the command line, as the original's, but for the menus' Mods screens).
void Session::startSettings(PageContext &ctx) {
    const std::filesystem::path own = ctx.savePath;
    if (!ctx.gameDir.empty() && !std::filesystem::exists(own / "reluva.cfg"))
        ctx.savePath = ctx.homePath;
    loadConfig(ctx);
    if (ctx.savePath != own) {
        // Inherited base settings are not the mod's own file. The latter
        // was absent when selected; a newly created file must not be overwritten.
        ctx.configSnapshotPath = own / "reluva.cfg";
        ctx.configSnapshotBytes.clear();
        ctx.configSnapshotExists = false;
        ctx.configSnapshotValid = !own.empty();
    }
    ctx.savePath = own;
    ctx.cvars.create("fs_game", ctx.gameDir, CvarStore::kSystemInfo | CvarStore::kInit);
    ctx.cvars.set("fs_game", ctx.gameDir, true);
}

// The pages, from `resume` if it's one of the game's (else the start),
// until the player leaves (switchedFrom empty) or the game's files are to
// start again (switchedFrom: the page that asked).
Error Session::runPages(PageContext &ctx, const std::string &resume, std::string &switchedFrom) {
    // The pages: the start (what to play), then the game's own (single
    // player, Holomatch's menus and play).
    Pages pages;
    pages.push_back(nullptr); // the start, made once the rest are known
    auto single = std::make_unique<SpPlayPage>(ctx);
    auto *singlePlayer = single.get();
    pages.push_back(std::move(single));
    pages.push_back(std::make_unique<MenuPage>(ctx));
    pages.push_back(std::make_unique<PlayPage>(ctx));
    const size_t gamePages = pages.size();
    std::vector<StartPage::Choice> choices;
    if (pages[1]->count() > 0)
        choices.push_back({"Single Player", "The story, from the game's own menus", pages[1]->name()});
    if (pages[2]->count() > 0)
        choices.push_back({_game.multiplayerName, "Multiplayer: bots, LAN and Internet servers", pages[2]->name()});
    const size_t firstTool = pages.size();
    if (_tools)
        _tools(ctx, pages);
    for (size_t i = firstTool; i < pages.size(); ++i)
        if (pages[i]->count() > 0) {
            choices.push_back({"Developer Tools", "The game's maps, models, textures and files (Ctrl+Tab between them)",
                               pages[i]->name()});
            break;
        }
    if (choices.empty()) {
        const std::string folder = _target.path.string() + "/" + _game.baseDir;
        if (_files.list().empty())
            return Error::fail("No files found in " + folder);
        if (_game.code == GameCode::kNone)
            return Error::fail("Reluva can't play " + _game.name + " yet; reluva-viewer shows its files");
        return Error::fail("Nothing to play in " + folder + ": neither single player (its game code, " +
                           _game.spGameDll + ", and its maps) nor Holomatch's menus (vm/ui.qvm) were found");
    }
    pages[0] = std::make_unique<StartPage>(ctx, std::move(choices));
    size_t page = 0;
    for (size_t i = 1; i < gamePages; ++i)
        if (!resume.empty() && pages[i]->name() == resume && pages[i]->count() > 0)
            page = i;
    const bool directResume = !_target.resumeSave.empty();
    if (directResume) {
        if (singlePlayer->count() == 0)
            return Error::fail("Single player is unavailable for the requested save");
        page = 1;
        singlePlayer->setResumeSave(std::move(_target.resumeSave));
        _target.resumeSave.clear();
    }
    // Only the start screen and single-player page permit backend suspension.
    // Holomatch menus may discover servers; gameplay may host or join them.
    struct RestorePausePolicy {
        System &sys;
        ~RestorePausePolicy() {
            sys.setFocusPauseAllowed(true);
            sys.setFrameLimitAllowed(true);
            sys.setMouseConfinementAllowed(true);
        }
    } restorePause{_sys};
    // The window holds the mouse only in play; the start screen, the
    // menus and the tools draw a pointer that may leave it.
    const auto playing = [&] { return page == 1 || page == 3; };
    _sys.setFocusPauseAllowed(page <= 1);
    _sys.setFrameLimitAllowed(page <= 1);
    _sys.setMouseConfinementAllowed(playing());
    pages[page]->activate();
    if (directResume) {
        if (Error err = singlePlayer->resumeError()) {
            singlePlayer->deactivate();
            return err;
        }
    }
    // The tools are chosen on the Start page and left by going back to it;
    // while they're chosen, Ctrl+Tab steps through every page.
    bool inTools = false;
    // Leaving a 3D page: its renderer goes, the framebuffer comes back.
    auto switchTo = [&](size_t next) -> Error {
        const bool was3D = pages[page]->uses3D();
        pages[page]->deactivate();
        if (was3D)
            if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
                return err;
        if (page == 0 || next == 0)
            inTools = next >= firstTool;
        page = next;
        _sys.setFocusPauseAllowed(page <= 1);
        _sys.setFrameLimitAllowed(page <= 1);
        _sys.setMouseConfinementAllowed(playing());
        pages[page]->activate();
        return Error::success();
    };
    // The page shown left, its renderer gone, before the pages go.
    auto leave = [&]() -> Error {
        const bool was3D = pages[page]->uses3D();
        pages[page]->deactivate();
        if (was3D)
            return _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32);
        return Error::success();
    };

    while (true) {
        Event ev;
        while (_sys.pollEvent(ev)) {
            if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                return Error::success();
            const bool takenByPage = pages[page]->takesKey(ev);
            if (ev.type == EventType::kKeyDown && ev.key == key::kEscape && !takenByPage) {
                // Back to the start; from there, to the launcher.
                if (page == 0)
                    return Error::success();
                if (Error err = switchTo(0))
                    return err;
                continue;
            }
            if (inTools && ev.type == EventType::kKeyDown && ev.key == key::kTab && (ev.mods & keymod::kCtrl)) {
                size_t next = page;
                do
                    next = next + 1 < pages.size() ? next + 1 : 1;
                while (pages[next]->count() == 0);
                if (Error err = switchTo(next))
                    return err;
                continue;
            }
            pages[page]->handleEvent(ev);
        }
        // A page asking for another (the menus starting a level).
        if (!ctx.requestPage.empty()) {
            const std::string wanted = std::move(ctx.requestPage);
            ctx.requestPage.clear();
            for (size_t i = 0; i < pages.size(); ++i)
                if (wanted == pages[i]->name() && pages[i]->count() > 0 && i != page) {
                    if (Error err = switchTo(i))
                        return err;
                    break;
                }
        }
        pages[page]->update(_sys.getMillis());
        // vid_restart with a different fs_game: the files start again
        // (FS_ConditionalRestart in the original's).
        if (ctx.requestRestart) {
            ctx.requestRestart = false;
            if (modFolderName(ctx.cvars.string("fs_game"), _game.baseDir) != ctx.gameDir) {
                switchedFrom = pages[page]->name();
                return leave();
            }
        }
        _sys.updateScreen(_screen);
        // 3D pages are paced by presenting (vsync); the rest needn't spin.
        if (!pages[page]->uses3D())
            _sys.delayMillis(10);
    }
}

} // namespace reluva::idtech3
