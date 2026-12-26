// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/detection.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/jedi/formats/archives.h"
#include "engines/jedi/formats/lists.h"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <system_error>

namespace reluva::jedi {

namespace {

constexpr const char *kKnownRelease = "Star Wars: Dark Forces (1.0, English)";

// The same in every language, and in copies with other levels.
const FileSignature kProgram = {"DARK.EXE", "46b40a891c8b0860ccf1dd70679d2ee9", 1172219};

// DARK.GOB tells the language: each has a size of its own. No unchanged one
// was at hand to hash its start.
const std::vector<GameVariant> kVariants = {
    {kDarkForces,
     kKnownRelease,
     "en",
     "dos",
     {kProgram, {"DARK.GOB", "", 14244049}, {"SOUNDS.GOB", "", -1}, {"SPRITES.GOB", "", -1}, {"TEXTURES.GOB", "", -1}}},
};

// Used only when nothing above matches.
const std::vector<GameVariant> kFallback = {
    {kDarkForces,
     "Star Wars: Dark Forces (unknown release)",
     "",
     "dos",
     {{"DARK.EXE", "", -1},
      {"DARK.GOB", "", -1},
      {"SOUNDS.GOB", "", -1},
      {"SPRITES.GOB", "", -1},
      {"TEXTURES.GOB", "", -1}}},
};

// What a Standard install leaves on the hard disk: the program and the sounds.
// By the program alone, a custom one without the sounds too.
const std::vector<GameVariant> kSmallInstalls = {
    {kDarkForces, "Star Wars: Dark Forces (without its CD)", "", "dos", {kProgram}},
    {kDarkForces, "Star Wars: Dark Forces (without its CD)", "", "dos", {{"DARK.EXE", "", -1}, {"SOUNDS.GOB", "", -1}}},
};

// The menus' and the briefings', which every install has; the rest of the LFD folder is cut scenes.
constexpr std::string_view kMenuArchives[] = {"LFD/AGENTMNU.LFD", "LFD/DFBRIEF.LFD", "LFD/MENU.LFD",
                                              "LFD/STANDARD.LFD"};

/** A file of the known release, with the MD5 of the whole of it. */
struct WholeFile {
    const char *name;
    const char *md5;
    uint64_t size;
};

// By the digital edition's file listing, which the CD's sizes agree with
// (docs/engines/jedi/games/darkforces/README.md).
const WholeFile kFiles[] = {
    {"DARK.EXE", "43f1d2f9aed67613515a15de03ab4d35", 1172219},
    {"DARK.GOB", "4ea874b38b1272db67b6e04401bd4274", 14244049},
    {"SOUNDS.GOB", "ce83e202f2f1d2aa7a058b87d9eb114a", 5950117},
    {"SPRITES.GOB", "868b1af11d6fc8f44fca990ee9ed01f1", 2816419},
    {"TEXTURES.GOB", "aeb130d09420a9ceae401e4627931d23", 8929232},
    {"LOCAL.MSG", "3460437ca721f493290d6bf925962056", 2989},
    {"LFD/1E.LFD", "86e051c1786297919f32dc9ca0898cdf", 386159},
    {"LFD/AGENTMNU.LFD", "ddf58d7849cbf3f0191553a6bdd28e7c", 51808},
    {"LFD/ARCEXT.LFD", "44e5f661f37bb7e928d7e71735b5f75a", 69403},
    {"LFD/ARCFLY.LFD", "f15e8657b43cd3fb0c838de0a6e24170", 449178},
    {"LFD/AWARD1.LFD", "3bbd5c9a6cd3faf5fa39d5e7b27164cc", 1339773},
    {"LFD/AWARD2.LFD", "1f3005f80ae565f81593da04ab305720", 99827},
    {"LFD/AWARD3.LFD", "7f1f786c616da8e8a69990eb5ad70bd1", 809308},
    {"LFD/AWARD4.LFD", "6e94d4cc36a50f02379859c383ca2a8c", 837011},
    {"LFD/BOBA.LFD", "2fb5ce17615332ddd946c65a387ac44f", 591083},
    {"LFD/BRIEF1.LFD", "131085014b80d4c9a69afa940f9ea134", 486992},
    {"LFD/BRIEF2.LFD", "01d58bbffb4d64920f63b16c78e77438", 378007},
    {"LFD/CARGO1.LFD", "6e2b855ee09607221789d9dbc3af3bc0", 742172},
    {"LFD/CARGO3.LFD", "ef06fcf2c776a7b1ca2c1e2e8193c6ae", 1682384},
    {"LFD/DARKLOGO.LFD", "0bc0eefb390473149a3f309f3696da9b", 611741},
    {"LFD/DFBRIEF.LFD", "52d5b43021a440a4df8d21bb29f74b08", 1073784},
    {"LFD/ENDFLY.LFD", "952db351c7cd1c227514de1b2209681a", 88001},
    {"LFD/EXECCOMP.LFD", "760b68e78b8a2c62b4f53f6380bc9811", 397323},
    {"LFD/EXECX.LFD", "846588b1727d75085de64e6807f0dd75", 1217657},
    {"LFD/EXITNEB.LFD", "c8535e5397060e4d1155d704b5a33aef", 452579},
    {"LFD/EXP1XX.LFD", "2d71e958ce7316083de976f9208a2238", 223728},
    {"LFD/EXP2X.LFD", "6fd03e7a80d7e7b2e3d797618d59a064", 932081},
    {"LFD/EXP3XX.LFD", "b5036e7170d8ab780b0cce159317afdd", 428211},
    {"LFD/FTEXTCRA.LFD", "10f7fdc62db7950d8d100c54ef14dbbf", 85891},
    {"LFD/FULLCRED.LFD", "31957290f4e4e520daf6470a454f543a", 611729},
    {"LFD/GROMAS1.LFD", "8d7bc2a7d6fcca4689884f1ef26627d6", 824906},
    {"LFD/GROMASX.LFD", "32935c7bb1e5715b83cbeaa33670a607", 1495927},
    {"LFD/HOLOCU.LFD", "d0b06c1e32796c367b41f86b5875d511", 1292375},
    {"LFD/JABBA1.LFD", "07eeaf8869cd5025ad94354652728841", 1746245},
    {"LFD/JABBA2.LFD", "81cf1db0c59d49304414d42c07918656", 1071870},
    {"LFD/JABBA3.LFD", "7c0ddaaa01afac6024671a923436cd32", 1192747},
    {"LFD/JABESCP.LFD", "f3d62ae6a332948922a476d87bd12426", 569161},
    {"LFD/JEDISFX.LFD", "4de4eb975c3f25756d0100009c0ac52c", 7175669},
    {"LFD/KFLYBY.LFD", "a02f8f76440542ee1c29827d5fa88a20", 87977},
    {"LFD/LOGO.LFD", "ef75a5ee53dd748518c7fe3bb2a9f588", 67779},
    {"LFD/MADINE1.LFD", "6cdb7711b162f45d7c8880385d147d13", 216483},
    {"LFD/MENU.LFD", "6f9f7198c31e72f72997da0a9055c8f0", 207749},
    {"LFD/NEB1.LFD", "3d2cfb2ff8a3f8ff9a9f46f429a9e942", 1106290},
    {"LFD/PIT.LFD", "c099cad3cec88d9132ecac9db208c096", 1244180},
    {"LFD/ROB1.LFD", "8edcd43c361caf08b1667677d9514a88", 869213},
    {"LFD/ROBOTX.LFD", "2a9c7a44bef73a848847dc1e03fc6494", 1247007},
    {"LFD/STANDARD.LFD", "6cbfa96b14bee64caecc1c47206e2da7", 19191},
    {"LFD/SUCCES.LFD", "16025364b79a0b7f842682c440523cfe", 124435},
    {"LFD/SWLOGO.LFD", "75edacf703dbb46eb3bd35e1138904eb", 431268},
    {"LFD/TUBECOMP.LFD", "26ba09759399a7a1ef654d055d0d447c", 1410657},
};

FileTest sameAs(const WholeFile &known) {
    return [known](const std::filesystem::path &file) -> std::string {
        std::error_code ec;
        const uint64_t size = std::filesystem::file_size(file, ec);
        if (ec)
            return "can't be read";
        if (size != known.size)
            return std::to_string(size) + " bytes, not the " + std::to_string(known.size) + " of " + kKnownRelease;
        if (fs::md5File(file, 0) != known.md5)
            return std::string("damaged, or changed from ") + kKnownRelease;
        return {};
    };
}

/**
 * Whether a file of another release is whole, as far as its kind can tell:
 * an archive is walked to its end, and the messages read to theirs.
 */
FileTest isWhole(std::string_view name) {
    return [name](const std::filesystem::path &file) -> std::string {
        Error err;
        if (name.ends_with(".GOB")) {
            err = GobArchive().open(file);
        } else if (name.ends_with(".LFD")) {
            err = LfdArchive().open(file);
        } else {
            std::vector<uint8_t> data;
            std::vector<Message> messages;
            if (!readFile(file, data))
                return "can't be read";
            if (name.ends_with(".MSG"))
                err = parseMessages(data, messages);
            else if (data.size() < 2 || data[0] != 'M' || data[1] != 'Z')
                err = Error::fail("not a program");
        }
        return err ? "damaged, or not one of the game's" : "";
    };
}

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    if (found.empty())
        found = detectFromTable(engineId, kFallback, dir);
    if (found.empty())
        found = detectFromTable(engineId, kSmallInstalls, dir);
    if (found.size() > 1)
        found.resize(1);
    return found;
}

Lack lackOf(const std::function<bool(const std::string &name)> &has) {
    Lack lack = Lack::kNothing;
    for (const WholeFile &file : kFiles) {
        if (has(file.name))
            continue;
        const std::string_view name = file.name;
        if (!name.starts_with("LFD/") || std::ranges::count(kMenuArchives, name) != 0)
            return Lack::kNeeded;
        lack = Lack::kCutScenes;
    }
    return lack;
}

Lack lackOf(const std::filesystem::path &dir) {
    return lackOf([&dir](const std::string &name) { return fs::findFile(dir, name).has_value(); });
}

bool isKnownRelease(const std::filesystem::path &dir) {
    return !detectFromTable("", kVariants, dir).empty();
}

std::string programVersion(const std::filesystem::path &dir) {
    const std::vector<GameVariant> program = {{kDarkForces, "", "", "", {kProgram}}};
    return detectFromTable("", program, dir).empty() ? "" : "1.0";
}

Error verifyGame(const std::filesystem::path &dir) {
    const bool known = isKnownRelease(dir);
    std::vector<FileCheck> checks;
    checks.reserve(std::size(kFiles));
    for (const WholeFile &file : kFiles)
        checks.push_back({file.name, known ? sameAs(file) : isWhole(file.name)});
    return verifyFiles(dir, checks);
}

} // namespace reluva::jedi
