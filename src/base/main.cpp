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
#include "engines/registry.h"
#include "gui/launcher.h"

#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>

using namespace reluva;

static Error applicationStorageRoots(ContentStorageRoots &out) {
    char *pref = SDL_GetPrefPath("reluva", "reluva");
    if (!pref)
        return Error::fail("Cannot obtain Reluva preference directory");
    // SDL gives the path in UTF-8.
    const std::filesystem::path path(reinterpret_cast<const char8_t *>(pref));
    SDL_free(pref);
    return contentStorageRootsFromPreference(path, out);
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
    config.load(storage.config / "reluva.ini");

    // `reluva <target>` starts a configured game directly and exits when it
    // ends; otherwise the launcher runs. (The testbed is reluva-viewer's.)
    std::optional<GameTarget> direct;
    if (argc >= 2) {
        std::string name = argv[1];
        if (config.hasSection(name) && name != Config::kGlobalSection && !Config::isEngineSection(name))
            direct = GameTarget{name,
                                config.get(name, "engine"),
                                config.get(name, "gameid"),
                                config.get(name, "description", name),
                                config.get(name, "path"),
                                {},
                                config.settingsFor(name),
                                {}};
        else {
            std::fprintf(stderr, "Unknown target '%s'\n", name.c_str());
            return 1;
        }
    }

    Launcher launcher(system, config);
    launcher.setLibraryDir(storage.data / "library");
    launcher.setContentStorage(storage, storage.config / "reluva.ini");
    while (auto target = direct ? direct : launcher.run()) {
        const MetaEngine *meta = findEngine(target->engineId);
        if (!meta) {
            launcher.setStatus("Unknown engine '" + target->engineId + "' for " + target->target);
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
        system.setDisplayOptions(settings::display(target->settings));
        SDL_Log("Starting %s (%s)", target->description.c_str(), meta->name());
        // A start with a mod profile is noted until it ends well, so one
        // that crashes or fails can be followed by safe mode.
        const ContentReviewScope *scope = target->content ? &target->content->scope() : nullptr;
        if (scope)
            if (Error err = beginContentLaunch(storage, scope->targetId, scope->profileId))
                SDL_Log("Can't note the start: %s", err.message.c_str());
        auto engine = meta->create(system, *target);
        Error err = engine->run();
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
