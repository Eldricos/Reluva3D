// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/content_patch.h"
#include "common/content_script.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/yahtzee/cd_audio.h"
#include "engines/yahtzee/content.h"
#include "engines/yahtzee/host.h"
#include "engines/yahtzee/translation.h"
#include "graphics/font.h"
#include "common/verify.h"

#include <algorithm>
#include <array>
#include <map>

namespace reluva::yahtzee {

namespace {

constexpr const char *kDisplayBits = "display_bits";

struct Edition {
    const char *language;
    const char *label;
    const char *description;
    const char *folder;
    const char *help;
    const char *contents;
    const char *readme;
    FileSignature executable;
    const char *cones;
};

const std::array kEditions = {
    Edition{"en",
            "English",
            "Ultimate Yahtzee",
            "ENGLISH",
            "YAHTZEE.HLP",
            "YAHTZEE.CNT",
            "README.TXT",
            {"YAHTZEE.EXE", "c4cab322e8dacd2d8acb72b669fb1fd2", 317952},
            "ENGLISH/Econes1.rle"},
    Edition{"fr",
            "French",
            "Ultimate Yahtzee (French)",
            "FRENCH",
            "FYAHTZEE.HLP",
            "FYAHTZEE.CNT",
            "README.FRA",
            {"FYAHTZEE.EXE", "dd0b0aece35b591e9187af5050e4ea44", 319488},
            "FRENCH/FCONES1.RLE"},
    Edition{"de",
            "German",
            "Ultimate Yahtzee (German)",
            "GERMAN",
            "DYAHTZEE.HLP",
            "DYAHTZEE.CNT",
            "README.DEU",
            {"DYAHTZEE.EXE", "730d9ea3cf6a27666bddba27cf3538cc", 320512},
            "GERMAN/GCONES1.RLE"},
};

const std::vector<GameVariant> kVariants = [] {
    std::vector<GameVariant> variants;
    for (const auto &edition : kEditions)
        variants.push_back({"yahtzee",
                            edition.description,
                            edition.language,
                            "windows",
                            {edition.executable,
                             {"DLLS/WIN95/MSVCRT40.DLL", ""},
                             {"DLLS/WIN95/MFC40.DLL", ""},
                             {"DLLS/RWWIN/RWX20.DLL", ""},
                             {"DLLS/RWWIN/RWDX8D20.DLL", ""},
                             {"MSS32.DLL", ""},
                             {"SMACKW32.DLL", ""},
                             {edition.cones, ""}}});
    return variants;
}();

} // namespace

std::filesystem::path gameFolder(const std::filesystem::path &dir) {
    if (const auto subdir = fs::findDirectory(dir, "YAHTZEE"))
        if (std::any_of(kEditions.begin(), kEditions.end(),
                        [&](const Edition &edition) { return fs::findFile(*subdir, edition.executable.name); }))
            return *subdir;
    return dir;
}

std::filesystem::path discFolder(const std::filesystem::path &game) {
    const auto parent = game.parent_path();
    if (fs::findFile(parent, "YAHTZEE.ID"))
        return parent;
    return fs::findFile(game, "YAHTZEE.ID") ? game : std::filesystem::path{};
}

bool isProgram(std::string_view name) {
    static constexpr std::array<std::string_view, 5> kBelowTop = {"msvcrt40.dll", "mfc40.dll", "rwx20.dll",
                                                                  "rwdx8d20.dll", "rwdx6d20.dll"};
    return name == "mss32.dll" || name == "smackw32.dll" ||
           std::find(kBelowTop.begin(), kBelowTop.end(), name) != kBelowTop.end() ||
           std::any_of(kEditions.begin(), kEditions.end(),
                       [&](const Edition &edition) { return name == fs::toLower(edition.executable.name); });
}

namespace {

std::array<const char *, 6> gameFiles(const Edition &edition) {
    return {
        edition.executable.name.c_str(), edition.help, edition.contents, edition.readme, "MSS32.DLL", "SMACKW32.DLL"};
}

std::array<const char *, 6> gameFolders(const Edition &edition) {
    return {edition.folder, "SCRIPTS", "TEXTURES", "WAVES", "DLLS/RWWIN", "DLLS/WIN95"};
}

bool isGameFile(const Edition &edition, std::string_view relative) {
    const auto files = gameFiles(edition);
    const auto folders = gameFolders(edition);
    return std::any_of(files.begin(), files.end(), [&](const char *name) { return relative == fs::toLower(name); }) ||
           std::any_of(folders.begin(), folders.end(),
                       [&](const char *name) { return relative.starts_with(fs::toLower(name) + '/'); });
}

const auto kDiscFiles = {"YAHTZEE.ID", "YAHTZEE.SMK", "CREDITS.SMK"};

bool addLooseFile(ImportPlan &plan, const std::filesystem::path &source, const std::filesystem::path &destination) {
    std::error_code error;
    const uint64_t size = std::filesystem::file_size(source, error);
    if (error)
        return false;
    plan.files.push_back({source, destination.generic_string(), size, {}, {}});
    return true;
}

struct DiscImage {
    std::vector<CueTrack> tracks;
    IsoTrack data;
    std::map<std::string, IsoFile> files;
    std::string gamePrefix;
};

std::optional<DiscImage> loadImage(const std::filesystem::path &cue) {
    DiscImage image;
    if (readCueSheet(cue, image.tracks))
        return {};
    const auto data = std::find_if(image.tracks.begin(), image.tracks.end(),
                                   [](const auto &track) { return track.number == 1 && !track.audio; });
    if (data == image.tracks.end())
        return {};
    IsoImage iso;
    if (iso.openFile(cue))
        return {};
    image.data = iso.track();
    for (const auto &file : iso.files())
        image.files.try_emplace(fs::toLower(file.path), file);
    if (!image.files.contains("yahtzee.id"))
        return {};
    if (std::any_of(kEditions.begin(), kEditions.end(), [&](const Edition &edition) {
            return image.files.contains("yahtzee/" + fs::toLower(edition.executable.name));
        }))
        image.gamePrefix = "yahtzee/";
    return image;
}

bool matchesImage(const DiscImage &image, const GameVariant &variant) {
    for (const auto &signature : variant.files) {
        const auto file = image.files.find(image.gamePrefix + fs::toLower(signature.name));
        if (file == image.files.end() || (signature.size >= 0 && file->second.size != uint64_t(signature.size)))
            return false;
        if (!signature.md5.empty()) {
            IsoTrackReader reader;
            std::array<uint8_t, kDetectionHashBytes> bytes;
            const size_t size = size_t(std::min(file->second.size, kDetectionHashBytes));
            if (reader.open(image.data) || reader.read(file->second.sector, 0, bytes.data(), size))
                return false;
            Md5 hash;
            hash.update(bytes.data(), size);
            if (hash.hexDigest() != signature.md5)
                return false;
        }
    }
    return true;
}

std::optional<std::filesystem::path> findCue(const std::filesystem::path &folder) {
    if (folder.empty())
        return {};
    if (auto cue = fs::findFile(folder, "YAHTZEE.CUE"))
        return cue;
    // An image may keep the title generated by a disc ripper.
    std::optional<std::filesystem::path> only;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        if (fs::toLower(it->path().extension().string()) != ".cue")
            continue;
        if (only)
            return {};
        only = it->path();
    }
    return error ? std::nullopt : only;
}

void addImageFiles(ImportPlan &plan, const DiscImage &image, const Edition &edition) {
    for (const auto &[key, file] : image.files) {
        const auto add = [&](std::string to) {
            ImportPlan::File entry{image.data.file, std::move(to), file.size};
            entry.disc = image.data;
            entry.discSector = file.sector;
            plan.files.push_back(std::move(entry));
        };
        if (std::any_of(kDiscFiles.begin(), kDiscFiles.end(),
                        [&](const char *name) { return key == fs::toLower(name); })) {
            add(file.path);
            continue;
        }
        if (key.starts_with(image.gamePrefix) &&
            isGameFile(edition, std::string_view(key).substr(image.gamePrefix.size())))
            add("YAHTZEE/" + file.path.substr(image.gamePrefix.size()));
    }
}

void addMusic(ImportPlan &plan, const DiscImage *image, const std::array<std::filesystem::path, 3> &folders) {
    size_t copied = 0;
    size_t extracted = 0;
    for (unsigned number = 2; number <= 99; ++number) {
        bool found = false;
        for (const auto &folder : folders) {
            const auto files = cdTrackFiles(folder, number);
            if (files.empty())
                continue;
            const std::string filename = files.front().filename().string();
            const auto name = std::filesystem::path(fs::withoutIsoVersion(filename));
            if (addLooseFile(plan, files.front(),
                             "YAHTZEE/" + cdTrackStem(number) + fs::toLower(name.extension().string()))) {
                ++copied;
                found = true;
                break;
            }
        }
        if (found || !image)
            continue;
        const auto track = std::find_if(image->tracks.begin(), image->tracks.end(), [number](const auto &item) {
            return item.number == int(number) && item.audio && item.size >= 4 && item.size <= UINT32_MAX - 36;
        });
        if (track == image->tracks.end())
            continue;
        ImportPlan::File entry{track->file, "YAHTZEE/" + cdTrackStem(number) + ".wav",
                               (track->size & ~uint64_t(3)) + 44};
        entry.audioTrack = *track;
        plan.files.push_back(std::move(entry));
        ++extracted;
    }
    if (copied)
        plan.notes.push_back("Copy " + std::to_string(copied) + " already-ripped CD music tracks.");
    if (extracted)
        plan.notes.push_back("Extract " + std::to_string(extracted) + " CD audio tracks as numbered WAV files.");
}

bool addLooseDiscFiles(ImportPlan &plan, const std::filesystem::path &disc) {
    if (!disc.empty())
        for (const char *name : kDiscFiles)
            if (const auto file = fs::findFile(disc, name); file && !addLooseFile(plan, *file, name))
                return false;
    return true;
}

bool addLooseFiles(ImportPlan &plan, const Edition &edition, const std::filesystem::path &game,
                   const std::filesystem::path &disc) {
    for (const char *name : gameFiles(edition)) {
        auto file = fs::findFile(game, name);
        if (!file && !disc.empty())
            file = fs::findFile(disc, name);
        if (file && !addLooseFile(plan, *file, std::filesystem::path("YAHTZEE") / name))
            return false;
    }
    for (const char *name : gameFolders(edition)) {
        const auto folder = fs::findDirectory(game, name);
        if (!folder)
            return false;
        std::error_code error;
        for (std::filesystem::recursive_directory_iterator it(*folder, error), end; !error && it != end;
             it.increment(error)) {
            if (it->is_regular_file(error) &&
                !addLooseFile(plan, it->path(),
                              std::filesystem::path("YAHTZEE") / name / it->path().lexically_relative(*folder)))
                return false;
        }
        if (error)
            return false;
    }
    return addLooseDiscFiles(plan, disc);
}

bool addSetupFiles(ImportPlan &plan, const Edition &edition, const GameVariant &variant,
                   const std::filesystem::path &setup) {
    const std::array<std::pair<std::string, const char *>, 4> archives{{
        {"DATA.Z", ""},
        {std::string(edition.folder) + ".Z", ""},
        {"RWWIN.Z", "DLLS/RWWIN/"},
        {"WIN95.Z", "DLLS/WIN95/"},
    }};
    std::map<std::string, ImportPlan::File> files;
    for (const auto &[name, prefix] : archives) {
        const auto archive = fs::findFile(setup, name);
        std::vector<InstallShieldZFile> entries;
        if (!archive || readInstallShieldZ(*archive, entries))
            return false;
        for (auto &entry : entries) {
            const auto relative = prefix + entry.path;
            const auto key = fs::toLower(relative);
            if (!isGameFile(edition, key))
                continue;
            ImportPlan::File file{*archive, "YAHTZEE/" + relative, entry.size};
            file.archiveFile = std::move(entry);
            if (!files.emplace(key, std::move(file)).second)
                return false;
        }
    }
    for (const char *folder : gameFolders(edition)) {
        const auto prefix = fs::toLower(folder) + '/';
        const auto first = files.lower_bound(prefix);
        if (first == files.end() || !first->first.starts_with(prefix))
            return false;
    }
    for (const auto &signature : variant.files) {
        const auto file = files.find(fs::toLower(signature.name));
        if (file == files.end() || (signature.size >= 0 && file->second.size != uint64_t(signature.size)))
            return false;
        if (!signature.md5.empty()) {
            std::vector<uint8_t> bytes;
            const auto &entry = file->second;
            if (extractInstallShieldZFile(entry.from, *entry.archiveFile, bytes))
                return false;
            Md5 hash;
            hash.update(bytes.data(), std::min(bytes.size(), size_t(kDetectionHashBytes)));
            if (hash.hexDigest() != signature.md5)
                return false;
        }
    }
    for (auto &[key, file] : files)
        plan.files.push_back(std::move(file));
    return true;
}

std::vector<ImportPlan> planInstall(const std::filesystem::path &source) {
    const auto game = gameFolder(source);
    const auto matches = detectFromTable("yahtzee", kVariants, game);
    const auto disc = discFolder(game);
    const auto setup = fs::findDirectory(source, "SETUP").value_or(source);
    auto cue = findCue(source);
    if (!cue && game != source)
        cue = findCue(game);
    if (!cue && disc != source)
        cue = findCue(disc);
    const auto image = cue ? loadImage(*cue) : std::nullopt;
    std::array<bool, kEditions.size()> discEditions{};
    if (image)
        std::transform(kVariants.begin(), kVariants.end(), discEditions.begin(),
                       [&](const GameVariant &variant) { return matchesImage(*image, variant); });
    const bool matchesDisc = std::any_of(discEditions.begin(), discEditions.end(), [](bool found) { return found; });

    std::vector<ImportPlan> plans;
    for (size_t index = 0; index < kEditions.size(); ++index) {
        const auto &edition = kEditions[index];
        const auto &variant = kVariants[index];
        ImportPlan plan;
        plan.game = {"yahtzee", variant.gameId, variant.description, variant.language, variant.platform};
        plan.addPatchLabel.clear();
        plan.addFolderLabel.clear();
        const std::string label = edition.label;
        if (discEditions[index]) {
            addImageFiles(plan, *image, edition);
            plan.notes.push_back(label + " game files and CD data from the disc image.");
        } else if (std::any_of(matches.begin(), matches.end(),
                               [&](const DetectedGame &match) { return match.language == edition.language; }) &&
                   addLooseFiles(plan, edition, game, disc)) {
            if (!disc.empty())
                plan.notes.push_back(label + " Windows game files and CD data for all five game modes.");
            else
                plan.notes.push_back(
                    label + " Windows game files. Import the CD folder to include the movies and all five modes.");
        } else {
            plan.files.clear();
            if (!addSetupFiles(plan, edition, variant, setup) || !addLooseDiscFiles(plan, disc))
                continue;
            plan.notes.push_back(label + " game files from the InstallShield setup archives.");
            if (disc.empty())
                plan.notes.push_back("Import the original CD for the movies and all five game modes.");
        }
        if (cue && !matchesDisc)
            plan.notes.push_back("The CUE image could not be read as a Yahtzee game disc.");
        addMusic(plan, matchesDisc ? &*image : nullptr, {game, disc, source});
        std::stable_sort(
            plan.files.begin(), plan.files.end(),
            [](const ImportPlan::File &a, const ImportPlan::File &b) { return fs::windowsNameLess(a.to, b.to); });
        plans.push_back(std::move(plan));
    }
    return plans;
}

class YahtzeeEngine : public Engine {
public:
    YahtzeeEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        HostOptions options;
        options.game = gameFolder(_target.path);
        const auto matches = detectFromTable("yahtzee", kVariants, options.game);
        const auto language = _target.settings.find("language");
        const auto match = std::find_if(matches.begin(), matches.end(), [&](const DetectedGame &game) {
            return language == _target.settings.end() || language->second.empty() || game.language == language->second;
        });
        if (match == matches.end())
            return Error::fail("The Ultimate Yahtzee executable or retail data for this language is missing");
        // A translation is a language beside the game's own, over the
        // English edition's program; the tools name a pack where there's
        // no profile.
        const auto pack = _target.settings.find("translation-pack");
        TranslatedPrograms translated;
        std::vector<std::string> told;
        if (Error err = translatePrograms(options.game, _target.content.get(),
                                          pack == _target.settings.end() ? "" : pack->second, told, translated))
            return err;
        for (const std::string &line : told)
            log::warning("%s", line.c_str());
        selectRetailEdition(options, translated.images.empty() ? match->language : "en");
        options.programs = std::move(translated.images);
        options.codePage = translated.codePage;
        options.ownText = std::move(translated.own);
        options.helpWords = std::move(translated.help);
        struct LettersOff { // the font's own again once the game is left
            bool on;
            ~LettersOff() {
                if (on)
                    font::setExtraLetters(nullptr);
            }
        } lettersOff{bool(translated.letters)};
        font::setExtraLetters(std::move(translated.letters));
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle("Reluva - " + _target.description);
        options.saves = _target.savePath;
        options.system = &_sys;
        if (const auto depth = _target.settings.find(kDisplayBits);
            depth != _target.settings.end() && depth->second == "16")
            options.displayBits = 16;
        options.disc = discFolder(options.game);
        // A mod profile's folders, over the game as drive C and the disc as D.
        ContentFolderStart content;
        std::vector<std::string> unmet;
        std::vector<std::string> printed;
        if (Error e = startContent(_target, content, &unmet, &printed))
            return e;
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        for (const std::string &line : printed)
            log::warning("Mod script, %s", line.c_str());
        options.gameLayers = driveLayers(content.layers, _target.path, options.game);
        options.discLayers = driveLayers(content.layers, _target.path, options.disc);
        options.patches = std::move(content.patches);
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioStop {
            System &system;
            bool started;
            ~AudioStop() {
                if (started)
                    system.stopAudio();
            }
        } audioStop{_sys, audioOut};
        if (audioOut)
            options.mixer = &mixer;
        return runRetail(options);
    }

private:
    static constexpr int kWidth = 640;
    static constexpr int kHeight = 480;
    System &_sys;
    GameTarget _target;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a YahtzeeEngine to run one.
 */
class YahtzeeMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "yahtzee"; }
    const char *name() const override { return "Ultimate Yahtzee"; }

    // An import keeps the game in YAHTZEE/, one edition's program in it.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != "yahtzee")
            return {};
        return {"YAHTZEE/YAHTZEE.EXE", "YAHTZEE/FYAHTZEE.EXE", "YAHTZEE/DYAHTZEE.EXE",
                "YAHTZEE.EXE",         "FYAHTZEE.EXE",         "DYAHTZEE.EXE"};
    }

    // The movies and every mode but Classic read the CD's files, found
    // beside the game (discFolder); an import from SETUP alone hasn't them.
    std::string missingContent(const std::string & /*gameId*/, const std::filesystem::path &dir) const override {
        if (!discFolder(gameFolder(dir)).empty())
            return {};
        return "Without the CD's files, only Classic Yahtzee is played, with no movies. Import the game again "
               "from its CD (or an image of it) for all five game modes.";
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectFromTable(id(), kVariants, gameFolder(dir));
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return planInstall(source);
    }

    // Mods are folders read over the game and the disc; it has none of its
    // own to switch between. A translation's text is written into the
    // English edition's programs (T30).
    ContentSupport contentSupport() const override { return {true, false, true}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> & /*over*/,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        const std::filesystem::path game = gameFolder(target.path);
        if (!fs::findFile(game, kProgram))
            return Error::fail("A translation is shown over the English edition, whose YAHTZEE.EXE isn't in " +
                               game.string());
        files = programFiles(game);
        adapter = translationAdapter();
        return Error::success();
    }
    // A mod may patch the programs (P6.7) and have a script (P6.8), once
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
        if (Error e = reviewPatches(session, gameFolder(target.path), review);
            e || (e = reviewContentScripts(session, scriptLimits().scriptBytes, review)))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return scriptLimits(); }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return yahtzee::officialFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        return yahtzee::contentLayout(target.path);
    }

    // The edition's files that detection knows, by size and hash; the
    // closest edition where a copy holds several.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        const auto game = gameFolder(dir);
        return verifyFiles(game, releaseChecks(kVariants, gameId, game));
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != id())
            return {};
        return {"Ultimate Yahtzee", "", "", ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != id())
            return caps;
        // Game Settings holds advice, sound and scoring, no keys (systems/startup.md).
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "The game keeps its own saved matches and loads them from its own menus.";
        caps.pauseRestriction = "Pausing the game's own program, run in Reluva's x86 interpreter, hasn't been tested.";
        caps.fpsRestriction = "The game's own program sets its pace; a shared frame cap hasn't been tested with it.";
        return caps;
    }

    // Where an import puts them (YAHTZEE/), and where a game folder added
    // as it is has them.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != id())
            return {};
        std::vector<GameDocument> out;
        for (const char *folder : {"", "YAHTZEE/"})
            for (const auto &edition : kEditions) {
                const std::string language = std::string(edition.label);
                out.push_back({folder + std::string(edition.readme), "Readme (" + language + ")", ""});
                out.push_back({folder + std::string(edition.help), "Rules (" + language + ")",
                               "the game's Help menu, or F1, at a table"});
            }
        return out;
    }

    std::vector<GameOption> engineOptions() const override {
        return {{kDisplayBits,
                 "Display Colors",
                 "Color depth reported to the original game at startup.",
                 false,
                 {{"8", "256 Colors"}, {"16", "High Color (16-bit)"}}}};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<YahtzeeEngine>(system, target);
    }
};

} // namespace

bool selectRetailEdition(HostOptions &options, std::string_view language) {
    const auto edition = std::find_if(kEditions.begin(), kEditions.end(),
                                      [language](const Edition &item) { return language == item.language; });
    if (edition == kEditions.end())
        return false;
    options.executable = edition->executable.name;
    options.language = edition->language;
    options.help = edition->help;
    options.contents = edition->contents;
    return true;
}

} // namespace reluva::yahtzee

namespace reluva {

const MetaEngine &yahtzeeMetaEngine() {
    static const yahtzee::YahtzeeMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
