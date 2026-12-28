// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/graphics/sdl3/sdl_compute.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "common/config.h"
#include "common/content_launch.h"
#include "common/content_manager.h"
#include "common/content_storage.h"
#include "common/detection.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/settings.h"
#include "common/frame_pacer.h"
#include "engines/registry.h"
#include "gui/launcher.h"
#include "gui/launcher_parts.h"
#include "gui/library_maintenance.h"
#include "common/developer.h"
#include "gui/desktop_integration.h"
#include "gui/discord_presence.h"

#include <SDL3/SDL_main.h>

#include <algorithm>
#include <exception>
#include <chrono>
#include <ctime>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <limits>
#include <string>

using namespace reluva;

static std::filesystem::path dataDir() {
    return desktop::dataDir();
}

// Content storage under the same folder as reluva.ini: the platform's, or
// the portable one beside Reluva.
static Error applicationStorageRoots(ContentStorageRoots &out) {
    return contentStorageRootsFromPreference(std::filesystem::absolute(dataDir()), out);
}

// `reluva --hash <file>...` prints detection signatures for building tables.
static int printHashes(int argc, char **argv) {
    for (int i = 2; i < argc; ++i) {
        std::error_code ec;
        auto size = std::filesystem::file_size(argv[i], ec);
        auto md5 = fs::md5File(argv[i], kDetectionHashBytes);
        if (ec || !md5) {
            std::fprintf(stderr, "%s: cannot read\n", argv[i]);
            continue;
        }
        std::printf("{\"%s\", \"%s\", %llu},\n", std::filesystem::path(argv[i]).filename().string().c_str(),
                    md5->c_str(), static_cast<unsigned long long>(size));
    }
    return 0;
}

// `reluva --detect <folder>...` lists the games found in each folder, as
// the launcher's Add Game does.
static int printDetected(int argc, char **argv) {
    int found = 0;
    for (int i = 2; i < argc; ++i)
        for (const DetectedGame &g : detectGames(argv[i])) {
            std::printf("%s: %s/%s  %s  [%s, %s]\n", argv[i], g.engineId.c_str(), g.gameId.c_str(),
                        g.description.c_str(), g.language.c_str(), g.platform.c_str());
            ++found;
        }
    if (!found)
        std::printf("no games found\n");
    return found ? 0 : 1;
}

int main(int argc, char **argv) {
    // GPU work for engines that ask (the Glide stand-in on the GPU), each on a
    // device of its own.
    reluva::gfx::setComputeFactory(reluva::makeSdlCompute);
    if (argc >= 2 && std::strcmp(argv[1], "--hash") == 0)
        return printHashes(argc, argv);
    if (argc >= 2 && std::strcmp(argv[1], "--detect") == 0)
        return printDetected(argc, argv);

    ContentStorageRoots storage;
    if (Error err = applicationStorageRoots(storage)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    // A copy of every message in a file, for when there's no console to see
    // them in (or it closed with the program); SDL's log goes there too.
    StderrLog log(storage.state / "reluva.log");
    SDL_SetLogOutputFunction(
        [](void *, int, SDL_LogPriority, const char *message) { std::fprintf(stderr, "%s\n", message); }, nullptr);

    SdlSystem system;
    if (Error err = system.init()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Reluva", err.message.c_str(), nullptr);
        SDL_Log("%s", err.message.c_str());
        return 1;
    }

    Config config;
    std::string unread; // why the player's settings aren't there
    if (Error err = config.load(storage.config / "reluva.ini")) {
        unread = "Your games and settings can't be read, so changes aren't kept: " + err.message;
        log::warning("%s", unread.c_str());
        config.freeze(unread);
    }
    desktop::resolvePortablePaths(config, dataDir());
    setDeveloperMode(config.get(Config::kGlobalSection, "developer_mode", "0") == "1");

    // `reluva <target>` starts a configured game directly and exits when it
    // ends; otherwise the launcher runs. (The testbed is reluva-viewer's.)
    std::optional<GameTarget> direct;
    if (argc >= 2) {
        std::string name = argv[1];
        if (config.hasSection(name) && name != Config::kGlobalSection && !Config::isEngineSection(name))
            direct = targetFromConfig(config, name);
        else {
            std::fprintf(stderr, "Unknown target '%s'\n", name.c_str());
            return 1;
        }
    }

    Launcher launcher(system, config);
    launcher.setLibraryDir(storage.data / "library");
    launcher.setContentStorage(storage, storage.config / "reluva.ini");
    if (!unread.empty())
        launcher.setStatus(unread);
    while (auto target = direct ? direct : launcher.run()) {
        const MetaEngine *meta = findEngine(target->engineId);
        if (!meta) {
            launcher.setStatus("Unknown engine '" + target->engineId + "' for " + target->target);
            if (direct)
                return 1;
            continue;
        }

        // Each game's own files (settings, saves) go in a folder named after its target.
        if (!maintenance::safeTarget(target->target)) {
            launcher.setStatus("Unsafe game target name; cannot open its save directory.");
            if (direct)
                return 1;
            continue;
        }
        // Started directly, without a profile: the release its entry chose,
        // as the launcher's start would have it.
        if (direct && (meta->contentSupport().overlays || meta->contentSupport().nativeMods)) {
            ContentManager content;
            Error err =
                content.open(storage, storage.config / "reluva.ini", target->target, target->gameId, target->path);
            if (!err)
                err = content.vanillaLaunch(meta->contentGame(*target), target->official);
            if (err) {
                std::fprintf(stderr, "%s\n", err.message.c_str());
                return 1;
            }
        }
        setSavePaths(*target, storage.data / "games");
        // How the picture is shown: the player's display settings for it
        // (Reluva's own where none are set); the launcher puts its own back.
        auto display = settings::display(target->settings);
        const auto capabilities = meta->gameplayCapabilities(target->gameId);
        display.manualPause = display.manualPause && capabilities.manualPause;
        display.fpsLimit = supportedFps(display.fpsLimit, capabilities.minimumSafeFps, capabilities.maximumSafeFps);
        if (!target->resumeSave.empty()) {
            std::vector<SavedGameInfo> saves;
            try {
                if (capabilities.resume)
                    saves = maintenance::normalizeSaves(meta->savedGames(*target));
            } catch (const std::exception &err) {
                launcher.setStatus("Save discovery failed: " + std::string(err.what()));
                if (direct)
                    return 1;
                continue;
            }
            if (std::none_of(saves.begin(), saves.end(),
                             [&](const SavedGameInfo &save) { return save.id == target->resumeSave; })) {
                launcher.setStatus("The requested saved game is no longer available.");
                if (direct)
                    return 1;
                continue;
            }
        }
        const auto remember = target->settings.find(settings::kRememberGameWindow);
        const bool rememberWindow = remember == target->settings.end() || remember->second != "0";
        auto geometry = [&](const char *key) {
            try {
                return std::clamp(std::stoi(config.get(target->target, key, "0")), -65536, 65536);
            } catch (const std::exception &) {
                return 0;
            }
        };
        const int width = geometry("game_window_w");
        const int height = geometry("game_window_h");
        const bool haveGeometry = rememberWindow && width > 0 && height > 0;
        if (haveGeometry) {
            SDL_RestoreWindow(system.window());
            SDL_Rect bounds{};
            const SDL_Point center{geometry("game_window_x") + width / 2, geometry("game_window_y") + height / 2};
            auto monitor = SDL_GetDisplayForPoint(&center);
            if (!monitor)
                monitor = SDL_GetPrimaryDisplay();
            if (SDL_GetDisplayUsableBounds(monitor, &bounds)) {
                const int w = std::clamp(width, 1, bounds.w);
                const int h = std::clamp(height, 1, bounds.h);
                SDL_SetWindowSize(system.window(), w, h);
                SDL_SetWindowPosition(system.window(),
                                      std::clamp(geometry("game_window_x"), bounds.x, bounds.x + bounds.w - w),
                                      std::clamp(geometry("game_window_y"), bounds.y, bounds.y + bounds.h - h));
                display.windowScale = 0;
                if (config.get(target->target, "game_window_maximized") == "1" && !display.fullscreen)
                    SDL_MaximizeWindow(system.window());
                SDL_SyncWindow(system.window());
            }
        }
        system.setDisplayOptions(display);
        // Settings the launcher doesn't offer for this game (a second player's,
        // pedals for a game without driving) are left out, as if unset.
        auto offered = target->settings;
        std::erase_if(offered, [&](const auto &entry) {
            return (capabilities.localPlayers < 2 && settings::secondPlayerSetting(entry.first)) ||
                   (!capabilities.drivingControls && settings::drivingSetting(entry.first));
        });
        for (int player = 0; player < 2; ++player) {
            const auto profile =
                offered.find(player == 0 ? settings::kControllerProfile : settings::kSecondControllerProfile);
            const auto device =
                offered.find(player == 0 ? settings::kControllerDevice : settings::kSecondControllerDevice);
            system.setControllerProfile(
                player,
                profile == offered.end() || profile->second.empty() || profile->second == "default"
                    ? settings::ControllerProfile{}
                    : settings::controllerProfile(
                          config.values(Config::engineSection("controller-profile:" + profile->second))),
                device == offered.end() ? "" : device->second);
            system.setAutomaticDevicePreference(
                player,
                config.get(target->target, player == 0 ? "last_auto_controller" : "last_auto_controller_2", ""));
            const auto pedals = offered.find(settings::kPedalDevice[player]);
            const auto shifter = offered.find(settings::kShifterDevice[player]);
            const std::string pedalDevice = pedals == offered.end() ? "" : pedals->second;
            system.setAuxiliaryDevices(
                player, pedalDevice, shifter == offered.end() ? "" : shifter->second,
                pedalDevice.empty() || pedalDevice == "disabled" || pedalDevice == "auto"
                    ? settings::PedalProfile{}
                    : settings::pedalProfile(config.values(Config::engineSection("pedal-device:" + pedalDevice))));
        }
        const auto shot = target->settings.find(settings::kScreenshotKey);
        const std::string shotKey = shot == target->settings.end() ? "F12" : shot->second;
        const SDL_Keycode captureKey = shotKey == "F11"           ? SDLK_F11
                                       : shotKey == "PrintScreen" ? SDLK_PRINTSCREEN
                                       : shotKey == "off"         ? SDLK_UNKNOWN
                                                                  : SDLK_F12;
        system.setScreenshotDirectory(
            captureKey != SDLK_UNKNOWN ? target->savePath / "screenshots" : std::filesystem::path{}, captureKey);
        auto title = meta->titleInfo(target->gameId, target->path);
        std::string description = target->description;
        if (title.language.empty())
            title.language = config.get(target->target, "language");
        // Use current detection rather than stale saved metadata where possible.
        for (const auto &detected : meta->detect(target->path))
            if (detected.gameId == target->gameId) {
                description = detected.description;
                if (!detected.language.empty())
                    title.language = detected.language;
                break;
            }
        if (title.name.empty())
            title.name = description;
        // The language as the library names it ("English (UK)" for en-gb).
        title.language = launcher_parts::languageName(title.language);
        system.setGameWindowTitle(title.name, title.expansion, title.language, title.version);
        // The game's own copy of what it logs, for the launcher's log viewer;
        // the newest few runs are kept.
        constexpr size_t kRunLogsKept = 5;
        const auto runLogFolder = dataDir() / "logs" / target->target;
        struct RunLogScope {
            StderrLog &log;
            std::filesystem::path folder;
            ~RunLogScope() {
                log.endRun();
                pruneRunLogs(folder, kRunLogsKept);
            }
        };
        if (!log.beginRun(runLogPath(runLogFolder, std::time(nullptr))))
            SDL_Log("This run's log couldn't be made in %s", runLogFolder.string().c_str());
        RunLogScope runLog{log, runLogFolder};
        SDL_Log("Starting %s (%s)", target->description.c_str(), meta->name());
        // A start with a mod profile is noted until it ends well, so one
        // that crashes or fails can be followed by safe mode.
        const ContentReviewScope *scope = target->content ? &target->content->scope() : nullptr;
        if (scope)
            if (Error err = beginContentLaunch(storage, scope->targetId, scope->profileId))
                SDL_Log("Can't note the start: %s", err.message.c_str());
        if (capabilities.joystickEventMode != JoystickEventMode::kUnspecified) {
            system.setRawJoystickEvents(capabilities.joystickEventMode == JoystickEventMode::kRaw);
            system.setJoystickEventPlayers(capabilities.joystickEventPlayers);
        }
        target->bindingConfig = &config;
        auto engine = meta->create(system, *target);
        const auto started = std::chrono::steady_clock::now();
        const auto pausedBefore = system.focusPausedMillis();
        const auto playedAt = std::time(nullptr);
        long long launches = 0;
        try {
            launches = std::max(0LL, std::stoll(config.get(target->target, "launch_count", "0")));
        } catch (const std::exception &) {}
        if (launches < std::numeric_limits<long long>::max())
            ++launches;
        config.set(target->target, "launch_count", std::to_string(launches));
        if (Error saveError = config.save())
            SDL_Log("%s", saveError.message.c_str());
        const bool presence =
            discord::available() && config.get(Config::kGlobalSection, "discord_presence", "0") == "1";
        if (presence)
            discord::begin(config.get(Config::kGlobalSection, "discord_title", "1") == "1"
                               ? title.name + (title.expansion.empty() ? "" : " - " + title.expansion)
                               : "Playing a game",
                           config.get(Config::kGlobalSection, "discord_elapsed", "1") == "1");
        // Keep the presence lifetime bounded to gameplay even on an exception.
        struct PresenceScope {
            bool active;
            ~PresenceScope() {
                if (active)
                    discord::end();
            }
        };
        Error err;
        {
            PresenceScope activity{presence};
            try {
                err = engine->run();
            } catch (const std::exception &e) { // so the settings are saved, and the launcher says why
                err = Error::fail(std::string("The game stopped: ") + e.what());
            }
        }
        // Remember successful automatic selections without turning them into
        // explicit assignments. An absent device still permits fallback.
        bool preferencesChanged = false;
        for (int player = 0; player < 2; ++player) {
            const auto key = player == 0 ? "last_auto_controller" : "last_auto_controller_2";
            const auto preferred = system.automaticDevicePreference(player);
            if (!preferred.empty() && preferred != config.get(target->target, key, "")) {
                config.set(target->target, key, preferred);
                preferencesChanged = true;
            }
        }
        if (preferencesChanged && err)
            if (Error saveError = config.save())
                SDL_Log("%s", saveError.message.c_str());
        if (!err) {
            long long total = 0;
            try {
                total = std::max(0LL, std::stoll(config.get(target->target, "play_seconds", "0")));
            } catch (const std::exception &) {}
            const auto elapsed =
                std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started).count();
            config.set(target->target, "last_played", std::to_string(playedAt));
            const auto pausedSeconds = (system.focusPausedMillis() - pausedBefore) / 1000;
            const auto activeSeconds =
                std::max(0LL, static_cast<long long>(elapsed) - static_cast<long long>(pausedSeconds));
            config.set(target->target, "play_seconds", std::to_string(total + activeSeconds));
            if (Error saveError = config.save())
                SDL_Log("%s", saveError.message.c_str());
        }
        if (rememberWindow) {
            const auto flags = SDL_GetWindowFlags(system.window());
            if (!(flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MINIMIZED))) {
                const bool maximized = (flags & SDL_WINDOW_MAXIMIZED) != 0;
                config.set(target->target, "game_window_maximized", maximized ? "1" : "0");
                int w = 0;
                int h = 0;
                int x = 0;
                int y = 0;
                if (!maximized && SDL_GetWindowSize(system.window(), &w, &h) &&
                    SDL_GetWindowPosition(system.window(), &x, &y) && w > 0 && h > 0) {
                    config.set(target->target, "game_window_w", std::to_string(w));
                    config.set(target->target, "game_window_h", std::to_string(h));
                    config.set(target->target, "game_window_x", std::to_string(x));
                    config.set(target->target, "game_window_y", std::to_string(y));
                }
                if (Error saveError = config.save())
                    SDL_Log("%s", saveError.message.c_str());
            }
        }
        engine.reset();
        if (scope)
            if (Error noted = endContentLaunch(storage, scope->targetId, err))
                SDL_Log("Can't note how the start ended: %s", noted.message.c_str());

        if (direct) {
            if (err)
                std::fprintf(stderr, "%s\n", err.message.c_str());
            return err ? 1 : 0;
        }
        if (system.quitRequested())
            break;
        if (err)
            system.showError(target->description + " stopped", err.message);
        launcher.setStatus(err ? target->description + ": " + err.message : "Returned from " + target->description);
    }
    return 0;
}
