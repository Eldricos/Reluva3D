// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Need for Speed engine: Need for Speed III: Hot Pursuit and Need for
// Speed II SE (docs/engines/nfs/README.md).
//
// Everything in this engine must come from the game's data files, observed
// behaviour of the original, public format documentation, or documented
// reverse engineering of a legally owned copy. Never from leaked source
// code. See CONTRIBUTING.md.
//
// Each game is its retail program run in the x86 interpreter (host/):
// NFS III's nfs3.exe, NFS II SE's nfs2sen.exe or (renderer=glide) its 3dfx
// nfs2sea.exe, from the install or the CD, shown in the window by the Play
// page (ui/play_page.h). Without either NFS II SE shows what was found of
// it instead (nfs2se/status_page.h). The data viewer is reluva-viewer's
// (pages/viewer.cpp).

#include "common/config.h"
#include "common/detection.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/native_binding_sync.h"
#include "common/verify.h"
#include "engines/content_network.h"
#include "engines/engine.h"
#include "engines/nfs/folders.h"
#include "engines/nfs/formats/mus.h"
#include "engines/nfs/formats/viv.h"
#include "engines/nfs/games.h"
#include "engines/nfs/nfs3/controls.h"
#include "engines/nfs/nfs3/formats/mad.h"
#include "engines/nfs/nfs2se/controls.h"
#include "engines/nfs/nfs2se/files.h"
#include "engines/nfs/nfs2se/status_page.h"
#include "engines/nfs/translation.h"
#include "engines/nfs/ui/page.h"
#include "engines/nfs/ui/play_page.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva {

namespace {

using nfs::GameInfo;

// The *same files* option, a list: as engineOptions shows it and run reads it.
GameOption sameFilesOption() {
    GameOption o;
    o.key = kSameFilesOption;
    o.label = "Network Play: Only Players with the Same Files";
    o.tooltip = "Players with other mods, another order of them or another release of the game are told "
                "of it; with this on, they're cut off. Only copies of Reluva can tell.";
    o.choices = {{"off", "Off"}, {"on", "On"}};
    return o;
}

class NfsEngine : public Engine {
public:
    NfsEngine(System &system, GameTarget target, const GameInfo &game)
        : _sys(system), _target(std::move(target)), _game(game) {}

    Error run() override {
        // A mod profile's folders, over the install for the game itself.
        ContentFolderStart content;
        std::vector<std::string> unmet;
        if (Error err = nfs::startContent(_target, content, &unmet))
            return err;
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        // The retail executable runs independently of the frontend event pump.
        // Do not suspend only the frontend while its virtual machine continues.
        struct PausePolicy {
            System &sys;
            ~PausePolicy() { sys.setFocusPauseAllowed(true); }
        } pausePolicy{_sys};
        _sys.setFocusPauseAllowed(false);
        auto settings = _target.settings;
        bool blocked = false;
        auto makePages = [&](nfs::GameFolders folders, audio::Mixer *mixer) {
            folders.layers = content.layers;
            folders.patches = content.patches;
            translate(folders);
            std::vector<std::unique_ptr<nfs::Page>> pages;
            const ContentNetwork network = contentNetwork(_target, sameFilesOption());
            if (_game.game == nfs::Game::kNfs3) {
                synchronizeKeys(folders.install, true, blocked, settings);
                auto play = nfs::makePlayPage(folders, _target.savePath, mixer, settings);
                play->setContent(network.fingerprint, network.sameFilesOnly);
                pages.push_back(std::move(play));
            } else if (const auto program = nfs::nfs2se::playProgram(folders, glideChosen()); !program.empty()) {
                auto play = nfs::makePlayPage(folders, _target.savePath, mixer, _target.settings, program);
                play->setContent(network.fingerprint, network.sameFilesOnly);
                pages.push_back(std::move(play));
            } else
                pages.push_back(std::make_unique<nfs::nfs2se::StatusPage>(folders));
            return pages;
        };
        const Error err = nfs::runPages(_sys, _target, _game, makePages, false);
        if (!err && _game.game == nfs::Game::kNfs3)
            synchronizeKeys(nfs::findFolders(_target.path, _target.settings, _game.executable).install, false, blocked,
                            settings);
        return err;
    }

private:
    // A translation's text, written where the profile keeps its own
    // (hidden from the game), read over the mods'. Without a profile's,
    // the tools name a pack. What it can't show is told in the log; a
    // failure leaves the game in its own language.
    void translate(nfs::GameFolders &folders) const {
        const auto pack = _target.settings.find("translation-pack");
        if (!_target.content && pack == _target.settings.end())
            return;
        const std::filesystem::path folder =
            (_target.savePath.empty() ? std::filesystem::temp_directory_path() / "reluva-nfs"
                                      : _target.savePath / ".reluva-cache") /
            "translation";
        std::vector<std::string> told;
        if (Error e = nfs::translateFiles(folders, _target.content.get(),
                                          pack == _target.settings.end() ? "" : pack->second, folder, &told))
            log::warning("Translation: %s", e.message.c_str());
        for (const std::string &line : told)
            log::warning("%s", line.c_str());
    }

    // Two-way synchronization of NFS III's keys with its config.dat, opted
    // into per target: as play starts, then once it's over. Entering, the
    // keys both sides then hold leave `settings`: they're the game's.
    void synchronizeKeys(const std::filesystem::path &install, bool entering, bool &blocked,
                         std::map<std::string, std::string> &settings) const {
        if (blocked || !_target.bindingConfig || _target.savePath.empty() ||
            _target.bindingConfig->get(_target.target, "native_binding_sync") != "1")
            return;
        const auto actions = nfs::nfs3::keyboardActions();
        Config &config = *_target.bindingConfig;
        input::ConfigBindingAdapter launcher(config, _target.target, actions);
        nfs::nfs3::KeyBindingAdapter native(install, _target.savePath / "game");
        native.preferBindings(launcher.readBindings());
        if (!input::synchronizeNativeBindings(config, _target.target, actions, native, entering, blocked,
                                              _target.savePath / "game") ||
            !entering)
            return;
        settings = config.settingsFor(_target.target);
        std::set<std::string> invalid;
        input::useAcknowledgedNativeBindings(settings, launcher.readBaseline(invalid), native.readBindings());
    }

    // reluva.ini's renderer=glide: for NFS II SE, its 3dfx program.
    bool glideChosen() const {
        const auto it = _target.settings.find("renderer");
        return it != _target.settings.end() && it->second == "glide";
    }

    System &_sys;
    GameTarget _target;
    const GameInfo &_game;
};

// An install and a copy of its CD, in a folder or the folders directly in
// it, the first of each; the CD is the one with its music
// (nfs::hasCdFiles), and holds the game's program too.
struct NfsParts {
    std::vector<DetectedGame> game;
    std::filesystem::path install;
    std::filesystem::path cd;
};

// The CDs' installers and DirectX, which the game doesn't read
// (nfs2se research/first-survey.md).
const std::vector<std::string> kCdSkipped = {"SETUP", "REDIST", "DIRECTX"};

void addNfsPart(ImportPlan &plan, const NfsParts &parts) {
    // The install first, so its spelling of each folder is the one kept.
    if (!parts.install.empty())
        addFolderToImport(plan, parts.install);
    if (!parts.cd.empty())
        addFolderToImport(plan, parts.cd, {}, kCdSkipped);
}

// The Classic CD's Voodoo3 patch DLL, by its size and its Glide 3 (the
// retail one is 93,382 bytes, on Glide 2): nfs3 systems/thrash.md, The
// Voodoo3 patch's voodoo2a.dll.
constexpr uintmax_t kVoodoo3DllSize = 110592;
// Its official layer's ID, once kept apart from the folder (P9.2).
constexpr const char *kVoodoo3Layer = "patch-voodoo3";

bool isVoodoo3Dll(const std::filesystem::path &file) {
    std::error_code ec;
    if (std::filesystem::file_size(file, ec) != kVoodoo3DllSize || ec)
        return false;
    std::ifstream in(file, std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(in)), {});
    return fs::toLower(bytes).find("glide3x.dll") != std::string::npos;
}

// The patch's folder: `dir` itself, or its Voodoo3 or Patch/Voodoo3 (the
// CD's own place for it).
std::optional<std::filesystem::path> findVoodoo3Patch(const std::filesystem::path &dir) {
    for (const char *sub : {"", "Voodoo3", "Patch/Voodoo3"}) {
        const auto folder = *sub ? fs::findDirectory(dir, sub) : std::optional<std::filesystem::path>(dir);
        if (!folder)
            continue;
        if (const auto dll = fs::findFile(*folder, "voodoo2a.dll"); dll && isVoodoo3Dll(*dll))
            return folder;
    }
    return std::nullopt;
}

// As the patch's readme says: its DLL over the install's, and its
// 3ddata.dat into 3dSetup (which the game doesn't read: Reluva picks the
// renderer itself). Each to the plan's own spelling, where it has one.
bool addVoodoo3Patch(ImportPlan &plan, const std::filesystem::path &folder) {
    const auto planned = [&](const std::string &lower) {
        return std::find_if(plan.files.begin(), plan.files.end(),
                            [&](const ImportPlan::File &f) { return fs::toLower(f.to) == lower; });
    };
    const auto dll = fs::findFile(folder, "voodoo2a.dll");
    if (const auto it = planned("voodoo2a.dll"); it != plan.files.end()) {
        if (isVoodoo3Dll(it->from))
            return false;
        it->from = *dll;
        it->size = kVoodoo3DllSize;
    } else {
        plan.files.push_back({*dll, "voodoo2a.dll", kVoodoo3DllSize, std::nullopt, std::nullopt});
    }
    if (const auto dat = fs::findFile(folder, "3ddata.dat")) {
        std::string to = "3dSetup/3ddata.dat";
        for (const ImportPlan::File &f : plan.files)
            if (fs::toLower(f.to).rfind("3dsetup/", 0) == 0)
                to = f.to.substr(0, f.to.find('/')) + "/" + dat->filename().string();
        std::error_code ec;
        const uintmax_t size = std::filesystem::file_size(*dat, ec);
        if (const auto it = planned(fs::toLower(to)); it != plan.files.end()) {
            it->from = *dat;
            it->size = size;
        } else {
            plan.files.push_back({*dat, to, size, std::nullopt, std::nullopt});
        }
    }
    return true;
}

// The CD's files where the game finds them in its own folder
// (nfs::findFolders): without them NFS III won't start (missingParts) and
// NFS II SE can't race.
void noteNfsImport(ImportPlan &plan) {
    const bool cd = std::any_of(plan.files.begin(), plan.files.end(), [](const ImportPlan::File &f) {
        const std::string to = fs::toLower(f.to);
        return to.rfind("gamedata/audio/pc/", 0) == 0 && to.size() > 4 && to.substr(to.size() - 4) == ".mus";
    });
    plan.notes.clear();
    plan.incomplete.clear();
    if (std::any_of(plan.files.begin(), plan.files.end(), [](const ImportPlan::File &f) {
            return fs::toLower(f.to) == "voodoo2a.dll" && isVoodoo3Dll(f.from);
        }))
        plan.notes.push_back("With the Voodoo3 patch's renderer, which Voodoo on Glide runs.");
    if (cd) {
        plan.notes.insert(plan.notes.begin(), "The game and its CD's files, in one folder: everything the game needs.");
        return;
    }
    plan.notes.insert(plan.notes.begin(), "Add the game's CD too (Add CD or Installed Game...): the game reads its "
                                          "music, movies and, for NFS II SE, its tracks from it.");
    plan.incomplete = plan.game.gameId == "nfs3"
                          ? "Add the game's CD (or a copy of it) to import it: the game won't start without it."
                          : "Add the game's CD (or a copy of it) to import it: the game can't race without it.";
}

std::vector<uint8_t> readBytes(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A music file reads as a stream with at least one segment.
FileTest musicTest() {
    return [](const std::filesystem::path &file) -> std::string {
        nfs::MusicStream stream;
        if (Error err = stream.open(readBytes(file)))
            return err.message;
        return stream.segments().empty() ? "no music in it" : std::string();
    };
}

// A movie reads as frames, its audio header with them.
FileTest movieTest() {
    return [](const std::filesystem::path &file) -> std::string {
        nfs::nfs3::MadMovie movie;
        if (Error err = movie.open(readBytes(file)))
            return err.message;
        return {};
    };
}

class NfsMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "nfs"; }
    const char *name() const override { return "Need for Speed"; }

    // Mods are folders read over the install; the games have no mods of
    // their own to switch between. A translation's text is written into
    // copies of its tables, read the same way.
    ContentSupport contentSupport() const override { return {true, false, true}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        nfs::GameFolders folders;
        folders.install = target.path;
        folders.cd = nfs::cdFolder(target);
        for (const std::filesystem::path &folder : over)
            folders.layers.push_back({folder, {}});
        files = nfs::textFiles(folders);
        if (files->list().empty())
            return Error::fail("No Need for Speed text in " + target.path.string());
        adapter = nfs::translationAdapter();
        return Error::success();
    }
    // A mod may patch the program (P6.7) and have a script (P6.8), once
    // the player has agreed.
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentPatchCapability);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget &target, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = nfs::reviewPatches(session, target.path, nfs::cdFolder(target), review);
            e || (e = reviewContentScripts(session, nfs::scriptLimits().scriptBytes, review)))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return nfs::scriptLimits(); }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return nfs::officialFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        if (target.gameId == "nfs2se")
            return nfs::nfs2se::contentLayout();
        if (target.gameId != "nfs3")
            return std::nullopt;
        return nfs::nfs3ContentLayout(target.path);
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId == "nfs3")
            return {"nfs3.exe"};
        if (gameId == "nfs2se")
            return {"nfs2sen.exe", "nfs2sea.exe"};
        return {};
    }
    bool runsSeveralGames() const override { return true; }

    // One game's install and CD, in `dir` or the folders directly in it.
    NfsParts findParts(const std::filesystem::path &dir) const {
        NfsParts parts;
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
            const std::vector<DetectedGame> found = detect(folder);
            if (found.empty() || (!parts.game.empty() && found.front().gameId != parts.game.front().gameId))
                continue;
            std::filesystem::path &part = nfs::hasCdFiles(folder) ? parts.cd : parts.install;
            if (!part.empty())
                continue;
            part = folder;
            if (parts.game.empty() || &part == &parts.install)
                parts.game = found;
        }
        return parts;
    }

    // NFS III won't start without its CD: it looks for NFS3.EXE on each CD
    // drive and quits if none has it (0x4b6320). The host's drive D: is the
    // CD's files, where findFolders finds them, as the Play page starts it.
    // NFS II SE's install leaves its tracks on the CD (install.win), and the
    // game won't start a race without them; found as the game finds the CD.
    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &settings) const override {
        if (gameId == "nfs3")
            return nfs::findFolders(dir, settings, "nfs3.exe").cd.empty()
                       ? "Need for Speed III won't start without its CD, and the CD's files aren't in this folder or "
                         "in one beside it."
                       : "";
        const GameInfo *game = nfs::findGame(gameId);
        if (!game || game->game != nfs::Game::kNfs2Se ||
            !nfs::nfs2se::tracks(nfs::findFolders(dir, settings, game->executable)).empty())
            return {};
        return "Need for Speed II SE reads its tracks from its CD as it runs, and no copy of the CD's files was found "
               "in this folder or beside it.";
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), nfs::detectionTable(), dir);
        if (found.empty())
            found = detectFromTable(id(), nfs::fallbackTable(), dir);
        // NFS II SE's CD has both its programs, which the fallback table
        // knows it by: one game found, not two.
        for (size_t i = 1; i < found.size(); ++i)
            if (found[i].gameId == found[i - 1].gameId)
                found.erase(found.begin() + static_cast<std::ptrdiff_t>(i--));
        return found;
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        const NfsParts parts = findParts(source);
        if (parts.game.empty())
            return {};
        ImportPlan plan;
        plan.game = parts.game.front();
        addNfsPart(plan, parts);
        noteNfsImport(plan);
        if (plan.game.gameId == "nfs3") {
            plan.addPatchLabel = "Add Voodoo3 Patch...";
            plan.addPatchTooltip = "The voodoo2a.dll in the CD's Patch/Voodoo3 folder: the renderer the game's Voodoo "
                                   "on Glide setting then runs, on a Voodoo3";
        } else {
            plan.addPatchLabel.clear();
        }
        plan.addFolderLabel = "Add CD or Installed Game...";
        plan.addFolderTooltip = "Copy the game's CD too (or a copy of it), or the folder it was installed to";
        return {plan};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        // The Voodoo3 patch: its own folder, or the CD when the plan is the
        // patch alone (Apply Patch on a game's folder, which starts empty);
        // a CD added to an import is copied whole, the patch's folder with it.
        const bool alone = std::all_of(plan.files.begin(), plan.files.end(), [](const ImportPlan::File &f) {
            const std::string to = fs::toLower(f.to);
            return to == "voodoo2a.dll" || to.rfind("3dsetup/", 0) == 0;
        });
        // Apply Patch picks a file: the patch's folder is the one it's in.
        std::error_code ec;
        const std::filesystem::path where = std::filesystem::is_regular_file(file, ec) ? file.parent_path() : file;
        if (plan.game.gameId == "nfs3" && (alone || !nfs::hasCdFiles(where)))
            if (const auto patch = findVoodoo3Patch(where)) {
                if (!addVoodoo3Patch(plan, *patch)) {
                    message = "the Voodoo3 patch is being copied already";
                    return false;
                }
                if (alone)
                    plan.notes = {"The Voodoo3 patch's renderer, over the game's own: Voodoo on Glide then runs it."};
                else
                    noteNfsImport(plan);
                return true;
            }
        const NfsParts parts = findParts(file);
        if (parts.game.empty() || parts.game.front().gameId != plan.game.gameId) {
            message = "not " + plan.game.description + "'s CD, nor the folder it was installed to";
            return false;
        }
        const size_t before = plan.files.size();
        addNfsPart(plan, parts);
        if (plan.files.size() == before) {
            message = "its files are being copied already";
            return false;
        }
        // The install's release, where it's known, over the CD's.
        if (!parts.install.empty())
            plan.game = parts.game.front();
        noteNfsImport(plan);
        return true;
    }

    // NFS III's readme is in the install and on the CD (the same file); the
    // CD's Patch/README.txt, on its online updater, is in an import, which
    // copies the CD whole (nfs3 PLAN.md, systems/net.md). NFS II SE's set-up
    // copies its readme (the CD's README.TXT, the same file) and Microsoft's
    // licence for its software in the game beside the program (nfs2se
    // research/first-survey.md); an import of the CD alone has the readme.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId == "nfs2se")
            return {{"readme.txt", "Readme", ""}, {"license.txt", "License", ""}};
        if (gameId != "nfs3")
            return {};
        return {{"readme.txt", "Readme", ""}, {"Patch/README.txt", "Patch Readme", ""}};
    }

    // The one patch known is the Classic CD's Voodoo3 renderer.
    GameAddons addons(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "nfs3")
            return {};
        const auto dll = fs::findFile(dir, "voodoo2a.dll");
        if (!dll)
            return {};
        return {isVoodoo3Dll(*dll) ? AddonStatus::kInstalled : AddonStatus::kAvailable, AddonStatus::kUnsupported};
    }

    // The Voodoo3 patch kept apart (P9.2): its files over the folder's,
    // each where the patch's readme puts it, as addVoodoo3Patch planned.
    AddonLayers addonLayers(const std::string &gameId) const override {
        return gameId == "nfs3" ? AddonLayers{kVoodoo3Layer, ""} : AddonLayers{};
    }
    Error addOnLayers(const GameTarget &target, const ImportPlan &plan, bool expansion,
                      std::vector<OfficialLayerPlan> &out) const override {
        if (target.gameId != "nfs3" || expansion)
            return Error::fail("Only NFS III's Voodoo3 patch is known");
        auto files = std::make_shared<const ImportPlan>(plan);
        OfficialLayerPlan patch;
        patch.id = kVoodoo3Layer;
        patch.kind = ContentKind::kOfficialPatch;
        patch.sourceRelease = std::string(kBaseContentRelease);
        patch.resultRelease = "voodoo3";
        for (const ImportPlan::File &file : files->files) {
            const std::string to = fs::toLower(file.to);
            if ((to == "voodoo2a.dll" && isVoodoo3Dll(file.from)) || to.rfind("3dsetup/", 0) == 0)
                patch.files.push_back(importLayerSource(files, file, file.to));
        }
        if (std::none_of(patch.files.begin(), patch.files.end(),
                         [](const OfficialLayerSource &f) { return fs::toLower(f.name) == "voodoo2a.dll"; }))
            return Error::fail("The Voodoo3 patch's voodoo2a.dll isn't in it");
        out = {std::move(patch)};
        return Error::success();
    }

    // NFS III's one known release, the Classics re-release: its version is
    // the file version nfs3.exe's version resource gives (REVERSE_ENGINEERING.md).
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId == "nfs2se")
            return {"Need for Speed II SE", "", "", ""};
        if (gameId != "nfs3")
            return {};
        const auto known = detectFromTable(id(), nfs::detectionTable(), dir);
        const bool classics =
            std::any_of(known.begin(), known.end(), [](const DetectedGame &g) { return g.gameId == "nfs3"; });
        return {"Need for Speed III: Hot Pursuit", "", classics ? "27, 2.0" : "", ""};
    }

    // The release's files, and every .viv archive in the install's game
    // data (the cars', the front end's); the tracks NFS II SE leaves on its
    // CD aren't asked for. Where NFS III's CD files are in the folder too
    // (an import, or the CD), its music and movies.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        auto checks = releaseChecks(nfs::detectionTable(), nfs::fallbackTable(), gameId, dir);
        for (auto &check : filesIn(dir, "GameData", {".viv"}, archiveTest<nfs::VivArchive>(), true))
            checks.push_back(std::move(check));
        if (gameId == "nfs3" && nfs::hasCdFiles(dir)) {
            for (auto &check : filesIn(dir, "GameData/Audio/pc", {".mus"}, musicTest()))
                checks.push_back(std::move(check));
            for (auto &check : filesIn(dir, "FeData/movies", {".mad"}, movieTest()))
                checks.push_back(std::move(check));
        }
        return verifyFiles(dir, checks);
    }

    // NFS III's alone: the picture's size is THRASH's (NFS II SE draws in
    // software or on Glide), and only its network dialog has the choice
    // positionalupdates sets (GameHost::choosePositionalUpdates).
    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != "nfs3")
            return {};
        GameOption scale;
        scale.key = "renderscale";
        scale.label = "Picture Size";
        scale.tooltip = "The game's 640x480 drawn at this many times its size on the GPU.";
        scale.choices = {{"2", "2x"}, {"1", "1x"}, {"3", "3x"}, {"4", "4x"}};
        GameOption positional;
        positional.key = "positionalupdates";
        positional.label = "Positional Updates";
        positional.tooltip =
            "Network races with the game's positional updates (for slow links); every player needs the same.";
        positional.choices = {{"off", "Off"}, {"on", "On"}};
        return {scale, positional};
    }

    // The settings both games read (ui/play_page.cpp, makePlayPage): the
    // first choice of each is what the engine does when it's set nowhere.
    // The others (cdpath, serial, modem, broadcast, wheelpedals, glidedll,
    // glideboard) name things of the machine's, and are set in reluva.ini.
    std::vector<GameOption> engineOptions() const override {
        auto choice = [](const char *key, const char *label, const char *tooltip,
                         std::vector<std::pair<std::string, std::string>> choices) {
            GameOption o;
            o.key = key;
            o.label = label;
            o.tooltip = tooltip;
            o.choices = std::move(choices);
            return o;
        };
        return {
            choice("renderer", "Renderer the Game Is Told Of",
                   "The game draws as for a Voodoo 2 (with fog) through Reluva's own THRASH; or as for its "
                   "Direct3D renderer; or its own Voodoo renderer runs on the Glide stand-in. Need for Speed "
                   "II SE: its 3dfx program on Glide, else its software program.",
                   {{"voodoo2", "Voodoo 2"}, {"direct3d", "Direct3D"}, {"glide", "Voodoo on Glide"}}),
            choice("texturefilter", "Textures",
                   "Filtered as the game's renderers ask, or point-sampled: NFS III's in play, and the data viewer's "
                   "pages.",
                   {{"bilinear", "Filtered"}, {"point", "Point-Sampled"}}),
            choice("surround", "Dolby Surround",
                   "The game's Dolby Surround mode through a model of a Pro Logic decoder: to a 4.0 or 5.1 "
                   "device, the passive matrix alone, or folded back to stereo for headphones.",
                   {{"off", "Off (Stereo as Mixed)"},
                    {"prologic", "Pro Logic"},
                    {"passive", "Passive"},
                    {"headphones", "Headphones"}}),
            choice("joystick", "Game Controller", "A controller connected when the game starts, offered to it.",
                   {{"on", "Offered to the Game"}, {"off", "Left Out"}}),
            choice("forcefeedback", "Force Feedback", "The game's forces to a wheel's motor or a pad's rumble.",
                   {{"on", "On"}, {"off", "Off"}}),
            choice("network", "Network Play",
                   "The game's network play over the machine's network. A race over a link can't be paused.",
                   {{"on", "On"}, {"off", "Off"}}),
            sameFilesOption(),
            choice("movielines", "Movies' Black Lines", "The lines the game leaves black between a movie's.",
                   {{"fill", "Filled In"}, {"keep", "Kept"}}),
        };
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "nfs2se" || gameId == "nfs3";
        caps.drivingControls = caps.actionBindings;
        caps.manualPause = caps.actionBindings;
        if (caps.actionBindings) {
            caps.joystickEventMode = JoystickEventMode::kRaw;
            // NFS III's keys are in config.dat (nfs3/controls.h); NFS II SE's
            // are read from its own, which it writes only as it exits, and
            // whose other records aren't known well enough to write.
            if (gameId == "nfs3") {
                caps.nativeControls = NativeControls::kSynced;
                // Split screen: player 2's bindings name a joystick of
                // their own (0x43c040), its controller the second.
                caps.localPlayers = 2;
            } else {
                caps.nativeControls = NativeControls::kLimited;
                caps.nativeControlsNotice =
                    "Its Controls menu sets its keyboard keys, and gives its actions to the controller set up "
                    "here. A key set here is sent as the menu's; one changed in the menu counts here once the "
                    "game has been left.";
            }
        }
        // NFS III's readme: it saves replays, ghosts, knockouts and
        // tournaments (.kot and .trn, by name: nfs3.exe's strings).
        if (gameId == "nfs3")
            caps.resumeRestriction = "The game keeps its own saved tournaments and knockouts, and loads them from "
                                     "its own menus.";
        else if (gameId == "nfs2se")
            caps.resumeRestriction = "Its tournaments are saved and loaded in its own Load/Save menu; Reluva can't "
                                     "start it in one.";
        else
            caps.resumeRestriction = "The game has no saved games to load.";
        caps.fpsRestriction = "NFS uses its original game timing; a frontend cap can delay input and queued rendering.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        if (!gameplayCapabilities(gameId).actionBindings)
            return {};
        auto actions = nfs::PlayPage::inputActions();
        for (auto &action : gameId == "nfs3" ? nfs::nfs3::keyboardActions() : nfs::nfs2se::keyboardActions())
            actions.push_back(std::move(action));
        return actions;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        const GameInfo *game = nfs::findGame(target.gameId);
        if (!game)
            game = &nfs::games().front();
        return std::make_unique<NfsEngine>(system, target, *game);
    }
};

} // namespace

const MetaEngine &nfsMetaEngine() {
    static const NfsMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
