// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Fable's CD and install, with files made here in their places: the
// import from the CD (a folder of its files, or its image), the CD added
// to an install's import, what's missing, and the settings written for
// the game to run with no sound card. Its releases' signatures are
// checked with the game's own files (tests/engines/dos/gamedata-fable.cmake).
//
//   reluva-tests dos.unit.fable

#include "audio/general_midi.h"
#include "engines/dos/fable/fable.h"
#include "engines/dos/host.h"
#include "engines/dos/machine_settings.h"
#include "engines/registry.h"
#include "common/state.h"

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
// label, the player's card (an SB16 by default), and its settings written
// apart naming HMI's driver for it, keeping the player's language and
// install type.
void testHostOptions(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    put(game / "FABLE.EXE", "MZ");
    dos::HostOptions options;
    CHECK(!dos::machineSettings({}, options));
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
    // Each card's driver, as the game's setup names them.
    const auto digital = [&](const char *card) {
        dos::HostOptions o;
        CHECK(!dos::machineSettings({{"dos_sound_card", card}}, o));
        CHECK(!dos::fable::hostOptions(game, tmp / "saves", o));
        const std::string cfg = get(tmp / "saves" / "C" / "FABLE.CFG");
        return cfg.substr(cfg.find("[DIGITAL]"));
    };
    CHECK(digital("sbpro") == "[DIGITAL]\r\nDeviceName  = Sound Blaster Pro\r\nDeviceIRQ   = 5\r\nDeviceDMA   = 1\r\n"
                              "DevicePort  = 0x220\r\nDeviceID    = 0xe001\r\n");
    CHECK(digital("sbpro2").find("0xe001") != std::string::npos);
    CHECK(digital("sb20").find("= Sound Blaster\r\n") != std::string::npos);
    CHECK(digital("sb20").find("DeviceID    = 0xe000\r\n") != std::string::npos);
    CHECK(digital("none") == "[DIGITAL]\r\nDeviceName  = No Digital Device\r\nDeviceIRQ   = 0\r\nDeviceDMA   = 0\r\n"
                             "DevicePort  = 0x0\r\nDeviceID    = -1\r\n");
}

// The machine's settings: each value of each, and those not known taken
// as the default.
void testMachineSettings(const stdfs::path &tmp) {
    using Model = pc::SoundBlaster::Model;
    dos::HostOptions o;
    CHECK(!dos::machineSettings({}, o));
    CHECK(o.speedLimit == 0 && o.memoryBytes == 32u << 20 && o.midiInstruments == audio::generalMidi());
    CHECK(o.soundBlaster && o.soundBlaster->model == Model::kSb16 && o.mpu401 && o.mpu401->base == 0x330);
    CHECK(o.joysticks == 0);
    CHECK(!dos::machineSettings({{"dos_joystick", "two-button"}}, o) && o.joysticks == 1);
    CHECK(!dos::machineSettings({{"dos_joystick", "four-button"}}, o) && o.joysticks == 2);
    CHECK(!dos::machineSettings({{"dos_cpu_speed", "486"}, {"dos_memory", "8"}, {"dos_sound_card", "sbpro2"}}, o));
    CHECK(o.speedLimit == 54000000 && o.memoryBytes == 8u << 20);
    CHECK(o.soundBlaster && o.soundBlaster->model == Model::kSbPro2 && !o.mpu401);
    CHECK(!dos::machineSettings({{"dos_cpu_speed", "386"}, {"dos_sound_card", "sb20"}, {"dos_memory", "64"}}, o));
    CHECK(o.speedLimit == 11000000 && o.soundBlaster->model == Model::kSb20 && o.memoryBytes == 64u << 20);
    CHECK(!dos::machineSettings({{"dos_cpu_speed", "pentium"}, {"dos_sound_card", "none"}}, o));
    CHECK(o.speedLimit == 150000000 && !o.soundBlaster && !o.mpu401);
    CHECK(!dos::machineSettings({{"dos_cpu_speed", "z80"}, {"dos_sound_card", "awe64"}, {"dos_memory", "3"}}, o));
    CHECK(o.speedLimit == 0 && o.soundBlaster->model == Model::kSb16 && o.memoryBytes == 32u << 20);
    // The MPU-401's MIDI on the player's choice: OPL3 FM voices.
    CHECK(!dos::machineSettings({{"midi_synth", "opl3"}}, o) && o.midiInstruments->frequencyModulation());
    // Instruments that can't be read fail, playing on Reluva's set, the rest set all the same.
    put(tmp / "bad.sf2", "not a sound font");
    const Error bad = dos::machineSettings({{"midi_instruments", (tmp / "bad.sf2").string()}, {"dos_memory", "16"}}, o);
    CHECK(bad && bad.message.find("bad.sf2") != std::string::npos);
    CHECK(o.memoryBytes == 16u << 20 && o.midiInstruments == audio::generalMidi());
    CHECK(dos::machineSettings({{"midi_instruments", (tmp / "none.dls").string()}}, o));
    // Offered for every game: each key, and its values the ones read.
    const std::vector<GameOption> offered = dos::machineOptions();
    CHECK(offered.size() == 5 && offered[0].key == "dos_cpu_speed" && offered[0].choices[0].first == "max");
    CHECK(offered[1].key == "dos_sound_card" && offered[1].choices.size() == 5);
    CHECK(offered[2].key == "dos_joystick" && offered[2].choices[0].first == "none" && offered[3].key == "dos_memory");
    // Kept on quitting only when asked: off, a checkbox.
    CHECK(offered[4].key == "dos_keep_machine" && !offered[4].defaultOn && offered[4].choices.empty());
    CHECK(!dos::machineSettings({}, o) && !o.keepMachine);
    CHECK(!dos::machineSettings({{"dos_keep_machine", "1"}}, o) && o.keepMachine);
}

// Continue Game: the machine kept on quitting, beside the drive's writes,
// listed only while the player keeps it, and only a whole file of this
// layout. The game's own saves aren't listed.
void testKeptMachine(const stdfs::path &tmp) {
    const MetaEngine *engine = findEngine("dos");
    CHECK(engine != nullptr && engine->gameplayCapabilities(dos::fable::kGameId).resume);
    GameTarget target;
    target.gameId = dos::fable::kGameId;
    target.savePath = tmp / "saves";
    const stdfs::path file = dos::machineFile(target.savePath);
    CHECK(file.parent_path() == target.savePath && file.filename() != "C");
    put(target.savePath / "C" / "SAVE1.SAV", "the game's own save");
    CHECK(engine->savedGames(target).empty());
    target.settings["dos_keep_machine"] = "1";
    CHECK(engine->savedGames(target).empty()); // nothing kept yet
    const std::vector<uint8_t> sealed = SavedState::seal("dos machine", 1, {1, 2, 3});
    put(file, std::string(sealed.begin(), sealed.end()));
    const std::vector<SavedGameInfo> listed = engine->savedGames(target);
    CHECK(listed.size() == 1 && listed[0].id == "machine" && listed[0].modified > 0);
    CHECK(dos::machineFileUsable(file));
    put(file, std::string(sealed.begin(), sealed.end() - 1)); // cut short
    CHECK(engine->savedGames(target).empty() && !dos::machineFileUsable(file));
    const std::vector<uint8_t> other = SavedState::seal("dos real-mode machine", 1, {1, 2, 3});
    put(file, std::string(other.begin(), other.end()));
    CHECK(engine->savedGames(target).empty());
    target.settings["dos_keep_machine"] = "0";
    put(file, std::string(sealed.begin(), sealed.end()));
    CHECK(engine->savedGames(target).empty());
}

} // namespace

static const reluva::test::Suite kSuite("dos.unit.fable", {
                                                              {"from the CD's files", testFromCdFolder},
                                                              {"from the CD's image", testFromImage},
                                                              {"the CD added", testAddCd},
                                                              {"what's missing", testMissing},
                                                              {"host options", testHostOptions},
                                                              {"machine settings", testMachineSettings},
                                                              {"the kept machine", testKeptMachine},
                                                          });
