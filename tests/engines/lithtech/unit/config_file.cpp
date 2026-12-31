// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The engine's settings files, and the switch that opens every course.
//
//   reluva-tests lithtech.unit.config_file

#include "common/stream.h"
#include "engines/lithtech/formats/config_file.h"
#include "tests/engines/lithtech/made_up_game.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

std::string read(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    CHECK(readFile(file, bytes));
    return {bytes.begin(), bytes.end()};
}

void write(const std::filesystem::path &file, const std::string &text) {
    CHECK(writeFile(file, {text.begin(), text.end()}));
}

void testVariables(const std::filesystem::path & /*tmp*/) {
    std::string text = "// \"a\" \"comment\"\r\n\"Gamma\" \"1.0\"\r\nenabledevice \"##mouse\"\r\n"
                       "rangebind \"##mouse\" \"button 0\" 0.0 0.0 \"HitBall\" \r\n\"gamma\" \"2.0\"\r\n\"Empty\" \"\"";
    CHECK(lithtech::variable(text, "GAMMA") == "2.0"); // the last to set it
    CHECK(lithtech::variable(text, "empty") == "");
    CHECK(!lithtech::variable(text, "a"));
    CHECK(!lithtech::variable(text, "##mouse"));
    CHECK(!lithtech::variable("", "Gamma"));
    CHECK(!lithtech::variable("\"Gamma\" \"1.0", "Gamma")); // cut short

    lithtech::setVariable(text, "Gamma", "1.25");
    CHECK(lithtech::variable(text, "Gamma") == "1.25");
    CHECK(text.find("\"Gamma\" \"1.0\"\r\n") != std::string::npos);
    lithtech::setVariable(text, "New", "3");
    CHECK(text.ends_with("\"Empty\" \"\"\r\n\"New\" \"3\"\r\n"));
}

void testUnlocking(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    const std::filesystem::path saves = tmp / "saves";
    const std::filesystem::path profile = saves / "game.cfg";
    test::makeInstall(dir);
    // A new player's: nothing is written until it's asked for.
    CHECK(!lithtech::unlockCourses(dir, saves, false));
    CHECK(!std::filesystem::exists(profile));
    CHECK(!lithtech::unlockCourses(dir, saves, true));
    CHECK(read(profile) == "\"unlockallcourses\" \"1.0\"\r\n");
    // As the game writes it, the rest of the profile left alone.
    write(profile, "\"completed_woodridgeA\" \"1.0\"\r\n\"unlockallcourses\" \"1\"\r\n\"numruns\" \"2.00\"\r\n");
    CHECK(!lithtech::unlockCourses(dir, saves, true));
    CHECK(lithtech::variable(read(profile), "unlockallcourses") == "1");
    CHECK(!lithtech::unlockCourses(dir, saves, false));
    CHECK(read(profile) ==
          "\"completed_woodridgeA\" \"1.0\"\r\n\"unlockallcourses\" \"0.0\"\r\n\"numruns\" \"2.00\"\r\n");
    // An install's own profile is carried over, and stays as it was.
    std::filesystem::remove_all(saves);
    write(dir / "Game" / "game.cfg", "\"completed_woodridgeA\" \"1.0\"\r\n");
    CHECK(!lithtech::unlockCourses(dir, saves, true));
    CHECK(read(profile) == "\"completed_woodridgeA\" \"1.0\"\r\n\"unlockallcourses\" \"1.0\"\r\n");
    CHECK(read(dir / "Game" / "game.cfg") == "\"completed_woodridgeA\" \"1.0\"\r\n");
}

} // namespace

static const test::Suite kSuite("lithtech.unit.config_file", {
                                                                 {"variables", testVariables},
                                                                 {"unlocking", testUnlocking},
                                                             });
