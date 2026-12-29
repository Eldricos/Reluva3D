// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Jinx at the Sphinx's content and translation (T49): a mod profile's
// folders on its drives, C: the game and D: its cd folder; the spoken
// sounds listed for subtitles, through the mods' sounds files; and what
// the adapter says of the game's text.
//
//   reluva-tests scoobydoo.unit.content

#include "common/archive.h"
#include "common/subtitles.h"
#include "engines/scoobydoo/content.h"
#include "engines/scoobydoo/host/game_process.h"
#include "engines/scoobydoo/translation.h"

#include "tests/engines/scoobydoo/unit/mmfw_files.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <fstream>
#include <iterator>
#include <memory>

using namespace reluva;
using namespace reluva::test;
using namespace reluva::scoobydoo;
using namespace reluva::scoobydoo::testing;

namespace {

namespace stdfs = std::filesystem;

struct Sound {
    std::string name;
    uint8_t kind = 0; // 69 a line with lips, 77 one in stereo, 5 an effect
    uint32_t lips = 0;
};

// A sounds file with `sounds`, numbered `number`, each a byte long: their
// table's fields one after the other, as the game's are.
std::vector<uint8_t> soundsFile(const std::vector<Sound> &sounds, uint16_t number) {
    std::vector<uint8_t> table = {0, 8};
    for (const Sound &s : sounds)
        table.push_back(s.kind);
    for (size_t i = 0; i < sounds.size(); ++i)
        table.push_back(2); // EPAC
    const auto be32 = [&table](uint32_t v) {
        for (int shift = 24; shift >= 0; shift -= 8)
            table.push_back(uint8_t(v >> shift));
    };
    for (const Sound &s : sounds)
        be32(s.lips);
    for (const Sound &s : sounds)
        be32(s.lips * 1764);
    std::vector<Entry> entries;
    for (const Sound &s : sounds)
        entries.push_back({s.name, {0}, 0});
    return makeFile("MMFW Sounds", true, true, entries, false, table, number);
}

void writeBytes(const stdfs::path &path, const std::vector<uint8_t> &bytes) {
    stdfs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

// A release with both sounds files, as an import lays them out.
void makeRelease(const stdfs::path &release) {
    writeBytes(release / "HD.MMA",
               soundsFile({{"Fred_Hi.AIF", 69, 50}, {"Click.AIF", 5, 0}, {"Duet.aif", 77, 25}}, 10000));
    writeBytes(release / "cd" / "Mummy.MMA", soundsFile({{"Velma.aif", 69, 75}}, 0));
}

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Only the sounds with lips, by their file's number and entry, keyed by
// the file's path and their name, as long as their lips.
void testSpoken(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    makeRelease(release);
    std::unique_ptr<Archive> files;
    CHECK(succeeded(releaseFiles(release, {}, files)));
    std::vector<SpokenSound> sounds;
    CHECK(files && succeeded(spokenSounds(*files, sounds)));
    CHECK(sounds.size() == 3);
    if (sounds.size() == 3) {
        CHECK(sounds[0].file == 10000 && sounds[0].index == 0 && sounds[0].sound == "hd.mma/fred_hi" &&
              sounds[0].length == 2000);
        CHECK(sounds[1].file == 10000 && sounds[1].index == 2 && sounds[1].sound == "hd.mma/duet" &&
              sounds[1].length == 1000);
        CHECK(sounds[2].file == 0 && sounds[2].index == 0 && sounds[2].sound == "cd/mummy.mma/velma" &&
              sounds[2].length == 3000);
    }
    // Their lines: places for a pack's words, none on file.
    const std::vector<SubtitleLine> lines = translationAdapter()->subtitles(*files);
    CHECK(lines.size() == 3);
    if (lines.size() == 3)
        CHECK(lines[2].sound == "cd/mummy.mma/velma" && lines[2].length == 3000 && lines[2].english.empty() &&
              lines[2].speaker.empty() && !lines[2].shownByGame);
}

// A mod's sounds file is read in place of the release's, on either drive.
void testLayers(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    makeRelease(release);
    writeBytes(tmp / "mod" / "cd" / "MUMMY.MMA", soundsFile({{"Ahmed.aif", 5, 0}, {"Shaggy.aif", 69, 25}}, 0));
    std::unique_ptr<Archive> files;
    CHECK(succeeded(releaseFiles(release, {tmp / "mod"}, files)));
    std::vector<SpokenSound> sounds;
    CHECK(files && succeeded(spokenSounds(*files, sounds)));
    CHECK(sounds.size() == 3 && sounds.back().sound == "cd/mummy.mma/shaggy" && sounds.back().index == 1);
    // A folder that isn't there, and a release without its sounds.
    CHECK(releaseFiles(release, {tmp / "none"}, files));
    stdfs::remove(release / "HD.MMA");
    CHECK(speechFiles(release, {}, files));
}

// Lists that aren't speechFiles' are refused, not half read.
void testBadLists(const stdfs::path &tmp) {
    writeFile(tmp / "a" / "HD.MMA", "10000\n0\t2000\tok\n");
    writeFile(tmp / "a" / "cd" / "Mummy.MMA", "no number\n");
    DirectoryArchive bad;
    CHECK(!bad.open(tmp / "a"));
    std::vector<SpokenSound> sounds;
    CHECK(spokenSounds(bad, sounds));
    writeFile(tmp / "b" / "HD.MMA", "10000\n0\t2000\n");
    writeFile(tmp / "b" / "cd" / "Mummy.MMA", "0\n");
    DirectoryArchive cut;
    CHECK(!cut.open(tmp / "b"));
    CHECK(spokenSounds(cut, sounds));
    writeFile(tmp / "c" / "HD.MMA", "70000\n");
    writeFile(tmp / "c" / "cd" / "Mummy.MMA", "0\n");
    DirectoryArchive big;
    CHECK(!big.open(tmp / "c"));
    CHECK(spokenSounds(big, sounds));
    CHECK(translationAdapter()->subtitles(big).empty());
    writeFile(tmp / "d" / "HD.MMA", "10000\n70000\t2000\tfar\n");
    writeFile(tmp / "d" / "cd" / "Mummy.MMA", "0\n");
    DirectoryArchive distant;
    CHECK(!distant.open(tmp / "d"));
    CHECK(spokenSounds(distant, sounds));
}

// The game has no text a pack writes into, and says where it is typed.
void testAdapter(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    makeRelease(release);
    std::unique_ptr<Archive> files;
    CHECK(succeeded(releaseFiles(release, {}, files)));
    const auto adapter = translationAdapter();
    CHECK(files && adapter->text(*files).empty());
    CHECK(adapter->table("hd.mma").empty());
    std::vector<uint8_t> out;
    CHECK(adapter->fill("hd.mma", {}, {}, out));
    CHECK(adapter->typing().size() == 1 && adapter->typing()[0].find("Sign In") != std::string::npos);
    CHECK(adapter->forLanguage("fr")->subtitles(*files).size() == 3);
}

// The program's drives: a mod's files over C:, and its cd folder's over D:.
void testDrives(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    writeFile(release / "HD.MMP", "release pictures");
    writeFile(release / "cd" / "Mummy.MMP", "release cd pictures");
    writeFile(release / "cd" / "Mummy.MMF", "release films");
    writeFile(tmp / "mod" / "hd.mmp", "mod pictures");
    writeFile(tmp / "mod" / "CD" / "mummy.mmp", "mod cd pictures");
    GameProcess game(release, tmp / "saves", ContentFolderStart{{{tmp / "mod", {}}}, {}}, 16);
    const auto read = [&game](const std::string &name) {
        const auto path = game.process().mapPath(name, false);
        return path ? fileText(*path) : std::string("(missing)");
    };
    CHECK(read("C:\\HD.MMP") == "mod pictures");
    CHECK(read("D:\\MUMMY.MMP") == "mod cd pictures");
    CHECK(read("D:\\MUMMY.MMF") == "release films");
    CHECK(read("C:\\CD\\MUMMY.MMF") == "release films");
}

// What the content system is told of the game.
void testContent() {
    CHECK(isProgram("scooby.exe") && !isProgram("mummy.mms"));
    CHECK(officialFiles("jinx").size() == 13 && officialFiles("other").empty());
    CHECK(secretFiles("jinx") == std::vector<std::string>({"Scooby.ini", "My Documents/"}));
    const ContentScriptLimits limits = scriptLimits();
    CHECK(limits.readBytes > 0 && limits.writeBytes > 0);
}

const reluva::test::Suite kSuite("scoobydoo.unit.content",
                                 {
                                     {"spoken", [](const stdfs::path &tmp) { testSpoken(tmp); }},
                                     {"layers", [](const stdfs::path &tmp) { testLayers(tmp); }},
                                     {"bad lists", [](const stdfs::path &tmp) { testBadLists(tmp); }},
                                     {"adapter", [](const stdfs::path &tmp) { testAdapter(tmp); }},
                                     {"drives", [](const stdfs::path &tmp) { testDrives(tmp); }},
                                     {"content", [](const stdfs::path &) { testContent(); }},
                                 });

} // namespace
