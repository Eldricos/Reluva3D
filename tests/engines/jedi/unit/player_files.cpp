// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The files the game keeps for the player: its agents and its settings,
// and where Reluva reads and writes them.

#include "common/bytes.h"
#include "common/stream.h"
#include "engines/jedi/formats/agents.h"
#include "engines/jedi/formats/settings.h"
#include "engines/jedi/game/player_files.h"
#include "tests/engines/jedi/parsers.h"
#include "tests/support/test.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

void testAgents(const std::filesystem::path &) {
    Agents agents;
    CHECK(agents[0].empty() && agents[0].name().empty() && agents[0].reached() == 0);
    agents[2].start("Somebody");
    agents[2].setReached(5);
    agents[2].setMission(4);
    agents[2].setDifficulty(Difficulty::kHard);
    const Bytes file = encodeAgents(agents);
    CHECK(file.size() == 14943 && Bytes(file.begin(), file.begin() + 5) == Bytes({'P', 'C', 'F', 0x12, 14}));
    // The places of what's in a record, by the format's page.
    const uint8_t *record = &file[5 + 2 * 0x42b];
    CHECK(record[0] == 'S' && record[8] == 0 && record[0x20] == 4 && record[0x24] == 5 && record[0x28] == 2);
    CHECK(record[0x29] == 1 && record[0x36] == 1 && record[0x37] == 0xff && readLE32(&record[0x1f7]) == 100);

    Agents read;
    CHECK(!parseAgents(file, read));
    CHECK(read[2].name() == "Somebody" && read[2].mission() == 4 && read[2].reached() == 5);
    CHECK(read[2].difficulty() == Difficulty::kHard && read[2].finishedAt(3) == Difficulty::kMedium);
    CHECK(encodeAgents(read) == file);
    checkCutShort(parseAgents, file);

    // One who is removed leaves the rest of the record as it was.
    read[2].remove();
    CHECK(read[2].empty() && read[2].mission() == 0 && read[2].reached() == 0);
    CHECK(read[2].bytes()[1] == 'o' && read[2].difficulty() == Difficulty::kHard);

    // A name as long as its place, and a difficulty there is none of.
    Bytes odd = file;
    std::fill_n(odd.begin() + 5, 0x20, uint8_t('x'));
    odd[5 + 0x28] = 9;
    CHECK(!parseAgents(odd, read));
    CHECK(read[0].name() == std::string(0x20, 'x') && read[0].difficulty() == Difficulty::kHard);
    odd[4] = 13;
    CHECK(parseAgents(odd, read));
}

void testSettings(const std::filesystem::path &) {
    GameSettings settings;
    settings.screenSize = 7;
    settings.graphicDetail = 1;
    settings.shipDetail = 2;
    settings.gamma = 3;
    settings.mouseSensitivity = 0;
    settings.joystick = true;
    settings.statusDisplay = false;
    settings.superShield = true;
    settings.soundVolume = 10;
    settings.musicVolume = 20;
    settings.cutSceneSoundVolume = 30;
    settings.cutSceneMusicVolume = 40;
    const Bytes file = settings.encode();
    CHECK(file.size() == GameSettings::kFileSize && file[3] == 100);
    CHECK(file[37] == 7 && file[42] == 0 && file[43] == 0xff && file[44] == 10 && file[76] == 40);
    checkCutShort(parseSettings, file);

    GameSettings read;
    CHECK(!parseSettings(file, read));
    CHECK(read.screenSize == 7 && read.graphicDetail == 1 && read.shipDetail == 2 && read.gamma == 3);
    CHECK(read.mouseSensitivity == 0 && read.joystick && !read.statusDisplay && read.superShield);
    CHECK(read.soundVolume == 10 && read.musicVolume == 20);
    CHECK(read.cutSceneSoundVolume == 30 && read.cutSceneMusicVolume == 40);

    // What isn't a setting here comes back as it was, and numbers stay in their ranges.
    Bytes odd = file;
    odd[201] = 0x12;
    writeLE32(&odd[44], 1000);
    writeLE32(&odd[56], uint32_t(-3));
    CHECK(!parseSettings(odd, read));
    CHECK(read.soundVolume == GameSettings::kMaxVolume && read.gamma == 0 && read.encode()[201] == 0x12);
    odd[4] = 61;
    CHECK(parseSettings(odd, read));
}

void testPlaces(const std::filesystem::path &tmp) {
    const std::filesystem::path install = tmp / "install";
    const std::filesystem::path folder = tmp / "saves" / "darkforces";
    std::filesystem::create_directories(install);

    // Nothing anywhere yet.
    PlayerFiles files(install, folder);
    files.read();
    CHECK(files.agents[0].empty() && files.settings.gamma == 0);

    // The install's own, whatever its case, are read but never written.
    files.agents[0].start("Original");
    files.settings.gamma = 2;
    const Bytes agents = encodeAgents(files.agents);
    writeBytes(install / "darkpilo.cfg", agents);
    writeBytes(install / "jedi.cfg", files.settings.encode());
    files.read();
    CHECK(files.agents[0].name() == "Original" && files.settings.gamma == 2);
    files.agents[1].start("Reluva's");
    files.settings.gamma = 4;
    CHECK(!files.writeAgents() && !files.writeSettings());
    Bytes left;
    CHECK(readFile(install / "darkpilo.cfg", left) && left == agents);

    // From then on it's Reluva's that count, unless they're damaged.
    PlayerFiles again(install, folder);
    again.read();
    CHECK(again.agents[1].name() == "Reluva's" && again.settings.gamma == 4);
    writeBytes(folder / "DARKPILO.CFG", bytesOf("PCF"));
    writeBytes(folder / "JEDI.CFG", {});
    again.read();
    CHECK(again.agents[0].name() == "Original" && again.agents[1].empty() && again.settings.gamma == 2);

    // Without a folder of its own nothing is written; one that can't be is said.
    CHECK(!PlayerFiles(install, {}).writeAgents());
    writeBytes(tmp / "file", bytesOf("not a folder"));
    CHECK(PlayerFiles(install, tmp / "file").writeAgents());
}

} // namespace

static const Suite kSuite("jedi.unit.player_files",
                          {{"agents", testAgents}, {"settings", testSettings}, {"places", testPlaces}});
