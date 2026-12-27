// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Fable's CD and install, with files made here in their places: the
// import from the CD (a folder of its files, or its image), the CD added
// to an install's import, what's missing, and the settings written for
// the game to run with no sound card. Its releases' signatures are
// checked with the game's own files (tests/engines/dos/gamedata-fable.cmake).
//
//   reluva-tests dos.unit.fable

#include "engines/dos/fable/fable.h"

#include "tests/support/iso_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

// The CD's top files that the import and the game look for, with the
// sizes the game's own have where a check reads them.
const std::vector<std::string> kInstallOnCd = {"FABLE.EX_", "PART1.DAT", "PART2.DAT",  "PART3.DAT", "PART4.DAT",
                                               "HERO.DAT",  "MISC.DAT",  "HMIDRV.386", "HMIDET.386"};
const std::vector<std::string> kPlayedFromCd = {"SPEECH.DAT", "DECORS.DAT",  "SOUNDS.DAT", "TITLE.DAT",
                                                "TITLE.WAV",  "PRESENT.IMX", "INTRO.IMX",  "OUTRO.IMX"};

void put(const stdfs::path &path, const std::string &text) {
    stdfs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string get(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

// A folder of the CD's files: DISK.ID marked as the English release's.
void makeCd(const stdfs::path &dir, const std::string &diskId = "FABLE V1.00E\r\n") {
    put(dir / "DISK.ID", diskId);
    for (const std::string &name : kInstallOnCd)
        put(dir / name, name);
    for (const std::string &name : kPlayedFromCd)
        put(dir / name, name);
    put(dir / "DIRECTX" / "DXSETUP.EXE", "not the game's");
}

bool has(const ImportPlan &plan, const std::string &to) {
    return std::ranges::any_of(plan.files, [&](const ImportPlan::File &f) { return f.to == to; });
}

// From a folder of the CD's files: the install as its setup makes it,
// the program renamed, and every top file into CD/; not its folders.
void testFromCdFolder(const stdfs::path &tmp) {
    makeCd(tmp / "cd");
    const std::vector<ImportPlan> plans = dos::fable::planImport(tmp / "cd");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    const ImportPlan &plan = plans[0];
    CHECK(plan.game.engineId == "dos" && plan.game.gameId == "fable");
    CHECK(plan.incomplete.empty() && plan.addFolderLabel.empty());
    CHECK(has(plan, "FABLE.EXE") && !has(plan, "FABLE.EX_") && has(plan, "HMIDET.386"));
    CHECK(has(plan, "CD/DISK.ID") && has(plan, "CD/SPEECH.DAT") && has(plan, "CD/FABLE.EX_"));
    CHECK(
        !std::ranges::any_of(plan.files, [](const ImportPlan::File &f) { return f.to.find("DXSETUP") != f.to.npos; }));
    CHECK(plan.files.size() == kInstallOnCd.size() + 1 + kInstallOnCd.size() + kPlayedFromCd.size());
    // The files into CD/ in name order, the same everywhere.
    std::vector<std::string> cd;
    for (const ImportPlan::File &f : plan.files)
        if (f.to.starts_with("CD/"))
            cd.push_back(f.to);
    CHECK(std::ranges::is_sorted(cd));

    // Another release's disc, and a disc without one of the install's files.
    makeCd(tmp / "other", "FABLE V1.00G\r\n");
    CHECK(dos::fable::planImport(tmp / "other").empty());
    makeCd(tmp / "short");
    stdfs::remove(tmp / "short" / "HMIDET.386");
    CHECK(dos::fable::planImport(tmp / "short").empty());
}

// From the CD's image in a folder: the files taken from its sectors.
void testFromImage(const stdfs::path &tmp) {
    std::vector<test::IsoEntry> entries = {{"DISK.ID", {'F', 'A', 'B', 'L', 'E', ' ', 'V', '1', '.', '0', '0', 'E'}}};
    for (const std::string &name : kInstallOnCd)
        entries.push_back({name, std::vector<uint8_t>(name.begin(), name.end())});
    for (const std::string &name : kPlayedFromCd)
        entries.push_back({name, std::vector<uint8_t>(name.begin(), name.end())});
    entries.push_back({"DIRECTX/DXSETUP.EXE", {1, 2, 3}});
    const std::vector<uint8_t> image = test::makeIsoImage(entries, "FABLE_ENGLISH");
    stdfs::create_directories(tmp / "image");
    std::ofstream(tmp / "image" / "fable.iso", std::ios::binary)
        .write(reinterpret_cast<const char *>(image.data()), std::streamsize(image.size()));
    const std::vector<ImportPlan> plans = dos::fable::planImport(tmp / "image");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    const ImportPlan &plan = plans[0];
    CHECK(has(plan, "FABLE.EXE") && has(plan, "CD/INTRO.IMX") && !has(plan, "CD/DIRECTX/DXSETUP.EXE"));
    CHECK(std::ranges::all_of(plan.files, [](const ImportPlan::File &f) { return f.disc && f.discSector >= 18; }));
    const auto exe = std::ranges::find_if(plan.files, [](const ImportPlan::File &f) { return f.to == "FABLE.EXE"; });
    CHECK(exe != plan.files.end() && exe->size == 9);
}

// The CD added to an install's import: once, and only Fable's.
void testAddCd(const stdfs::path &tmp) {
    makeCd(tmp / "cd");
    put(tmp / "elsewhere" / "README.TXT", "no disc");
    ImportPlan plan;
    plan.game = {"dos", "fable", "Fable (English, 1.00E)", "en", "dos"};
    plan.incomplete = "needs its CD";
    std::string message;
    CHECK(!dos::fable::addToImport(plan, tmp / "elsewhere", message) &&
          message.find("isn't Fable's CD") != std::string::npos);
    CHECK(dos::fable::addToImport(plan, tmp / "cd", message) && plan.incomplete.empty());
    CHECK(has(plan, "CD/SPEECH.DAT"));
    CHECK(!dos::fable::addToImport(plan, tmp / "cd", message) && message.find("already") != std::string::npos);
    ImportPlan another;
    another.game.gameId = "simant";
    CHECK(!dos::fable::addToImport(another, tmp / "cd", message));
}

// What's missing from a game's folder, and its checks: by the CD's
// files' sizes, so made-up ones are taken for none of the CD's.
void testMissing(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    put(game / "FABLE.EXE", "not the game's");
    CHECK(dos::fable::missingParts(game).find("Add Disc") != std::string::npos);
    CHECK(dos::fable::detect(game).empty()); // its signature isn't the release's
    makeCd(game / "CD");
    CHECK(dos::fable::missingParts(game).empty());
    stdfs::remove(game / "CD" / "OUTRO.IMX");
    CHECK(!dos::fable::missingParts(game).empty());
    const Error checked = dos::fable::verifyGameFiles(game);
    CHECK(checked && checked.message.find("FABLE.EXE") != std::string::npos);
}

// The machine for the game: C: its folder, D: its CD with the disc's
// label, an SB16, and its settings written apart naming HMI's driver for
// it, keeping the player's language and install type.
void testHostOptions(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    put(game / "FABLE.EXE", "MZ");
    dos::HostOptions options;
    CHECK(dos::fable::hostOptions(game, tmp / "saves", options)); // no CD folder
    makeCd(game / "CD");
    put(game / "FABLE.CFG", "\r\n[PROGRAM]\r\nLanguage    = 1\r\nType        = 2\r\n\r\n[DIGITAL]\r\n"
                            "DeviceName  = Sound Blaster AWE32\r\nDeviceID    = 57360\r\n");
    CHECK(!dos::fable::hostOptions(game, tmp / "saves", options));
    CHECK(options.drives['C'] == game && options.drives['D'] == game / "CD" && options.cdDrives == "D");
    CHECK(options.labels['D'] == "FABLE_ENGLISH" && options.program == "C:\\FABLE.EXE");
    CHECK(options.saves == tmp / "saves");
    CHECK(options.soundBlaster && options.soundBlaster->model == pc::SoundBlaster::Model::kSb16);
    const std::string written = get(tmp / "saves" / "C" / "FABLE.CFG");
    CHECK(written.find("Language    = 1\r\nType        = 2\r\n") != std::string::npos);
    CHECK(written.find("[DIGITAL]\r\nDeviceName  = Sound Blaster 16\r\nDeviceIRQ   = 5\r\nDeviceDMA   = 5\r\n"
                       "DevicePort  = 0x220\r\nDeviceID    = 0xe018\r\n") != std::string::npos);
    CHECK(written.find("AWE32") == std::string::npos);
    CHECK(get(game / "FABLE.CFG").find("AWE32") != std::string::npos); // the game's own, as it was
    // With none of its own: the release's language and type.
    stdfs::remove(game / "FABLE.CFG");
    CHECK(!dos::fable::hostOptions(game, tmp / "saves", options));
    CHECK(get(tmp / "saves" / "C" / "FABLE.CFG").find("Language    = 3\r\nType        = 3\r\n") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("dos.unit.fable", {
                                                              {"from the CD's files", testFromCdFolder},
                                                              {"from the CD's image", testFromImage},
                                                              {"the CD added", testAddCd},
                                                              {"what's missing", testMissing},
                                                              {"host options", testHostOptions},
                                                          });
