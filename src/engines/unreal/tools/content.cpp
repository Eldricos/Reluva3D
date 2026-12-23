// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's unreal content-check and capture-check: The Fallen under
// mod profiles of a content system of its own, as the launcher starts
// them, checked with the real game against the content system's adapter
// obligations (docs/common/content-system.md).

#include "common/archive.h"
#include "common/content_names.h"
#include "common/events.h"
#include "devtools/set_content_check.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "engines/unreal/content.h"
#include "engines/unreal/formats/game_files.h"
#include "engines/unreal/games.h"
#include "engines/unreal/tools/soft_renderer.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>

using namespace reluva;
using namespace reluva::unreal;

namespace {

// The files the game finds (GameFiles) as an archive, for the check to
// list and read.
class GameFilesArchive : public Archive {
public:
    explicit GameFilesArchive(GameFiles files) : _files(std::move(files)) {
        std::set<std::string> seen;
        // Highest first, so a name is spelled as the folder that gives it.
        std::vector<std::filesystem::path> roots;
        for (auto layer = _files.layers().rbegin(); layer != _files.layers().rend(); ++layer)
            roots.push_back(layer->folder);
        roots.push_back(_files.game());
        for (const std::filesystem::path &root : roots) {
            std::error_code ec;
            for (std::filesystem::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
                if (!it->is_regular_file(ec))
                    continue;
                const std::string name = it->path().lexically_relative(root).generic_string();
                if (_files.find(name) && seen.insert(normalizeArchiveName(name)).second)
                    _names.push_back(name);
            }
        }
    }

    std::vector<std::string> list() const override { return _names; }
    bool has(std::string_view name) const override { return _files.find(name).has_value(); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto file = _files.find(name);
        std::ifstream in(file ? *file : std::filesystem::path(), std::ios::binary);
        if (!file || !in)
            return Error::fail("Can't read " + std::string(name));
        out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return Error::success();
    }
    std::string describe() const override { return _files.game().string(); }

private:
    GameFiles _files;
    std::vector<std::string> _names;
};

// The game in `folder` as the check takes it; false, said why, if there's none.
bool findGame(const std::filesystem::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("unreal");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty() || !unreal::findGame(found[0].gameId)) {
        std::fprintf(stderr, "No Unreal engine game in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("game: %s %s\n", found[0].gameId.c_str(), found[0].description.c_str());
    out = {"The Fallen (" + purpose + ")", "unreal", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool unreal content-check <game folder> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path folder = argv[2];
    const std::filesystem::path scratch =
        argc == 4 ? std::filesystem::path(argv[3]) : std::filesystem::temp_directory_path() / "reluva-ue-content";
    tool::SetContentGame game;
    game.meta = findEngine("unreal");
    if (!findGame(folder, "content check", game.base))
        return 1;
    const GameInfo &info = *unreal::findGame(game.base.gameId);
    // The layers the last start made, scripts' included, which the game
    // reads its files through.
    auto started = std::make_shared<std::vector<ContentFolderLayer>>();
    game.runScripts = [&info, started](const GameTarget &target, ContentScriptFolders &out,
                                       std::vector<std::string> &log) {
        if (Error e = startContent(target, info, *started, nullptr, &log))
            return e;
        const std::filesystem::path cache = target.savePath / ".reluva-cache";
        for (const ContentFolderLayer &layer : *started) {
            const auto within = layer.folder.lexically_relative(cache);
            if (!within.empty() && *within.begin() != "..")
                out.emplace("script:" + within.generic_string(), layer.folder);
        }
        return Error::success();
    };
    game.mount = [folder, started](const ContentSession *session, const ContentScriptFolders &,
                                   std::shared_ptr<const SearchSet> &out) {
        auto set = std::make_shared<SearchSet>();
        set->add(std::make_unique<GameFilesArchive>(
                     GameFiles(folder, session ? *started : std::vector<ContentFolderLayer>{})),
                 0);
        out = set;
        return Error::success();
    };
    // Read as the game starts, with no DS9.ini of the player's yet.
    game.replaceable = [](const std::string &name) { return name == "system/default.ini"; };
    // The opening movie skipped; a second Esc would quit from the level.
    game.keys = {{2000, key::kEscape}};
    game.runMillis = 15000;
    // Its level loop takes a frame for each screen, never waiting.
    game.frameMillis = 33;
    // Its level drawn in software, as the window would show it.
    game.renderer3D = [](int width, int height) -> std::unique_ptr<gfx::Renderer3D> {
        return std::make_unique<tools::SoftRenderer3D>(width, height);
    };
    // The level it starts in, the title's, made another of the game's.
    game.shown = "system/default.ini";
    game.showChanged = [](std::string text) {
        const std::string key = "LocalMap=";
        const auto at = text.find(key);
        if (at == std::string::npos)
            return text;
        const auto end = text.find_first_of("\r\n", at);
        return text.replace(at + key.size(), end == std::string::npos ? std::string::npos : end - at - key.size(),
                            "Entry.dsm");
    };
    return tool::setContentCheck(game, scratch) ? 1 : 0;
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr,
                     "usage: reluva-tool unreal capture-check <release folder> <changed copy> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path scratch =
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::temp_directory_path() / "reluva-ue-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("unreal"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "unreal",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "it reads with an empty profile and a test mod (System/Default.ini with a line more, from a package), a "
         "rival's files left out by the profile's choices, a script, against none; runs of the game, its level "
         "drawn in software, the same screens as without a profile, then with a mod of Default.ini starting "
         "another level, not once it's shown; safe mode; the install and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing; the mod kept, and both folders unchanged after",
         cmdCaptureCheck},
    });

} // namespace
