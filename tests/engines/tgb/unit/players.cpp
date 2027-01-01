// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Going on with a saved investigator of Majesty Manor's: who's listed, and
// the way through the menu to one, in a made-up game with one like it.

#include "engines/tgb/majestymanor/players.h"

#include "tests/engines/tgb/game_writer.h"
#include "tests/engines/tgb/played.h"
#include "tests/support/test.h"

#include <chrono>

using namespace reluva;
using tgb::test::Bytes;
using tgb::test::Played;

namespace {

namespace stdfs = std::filesystem;

const std::string kFolder = "ghost_hunter/data/savefiles/";
const std::string kList = "\r\nANN\t0\t3\r\n\t\t\r\nB\xC9"
                          "A\t2\t16\r\n\xC9VE\t3\t1\r\n";

Bytes encrypted(std::string text) {
    text.resize((text.size() + 15) / 16 * 16);
    Bytes file(text.begin(), text.end());
    const std::string keyText = tgb::test::kKeyText;
    const crypto::Key key = crypto::sha256(reinterpret_cast<const uint8_t *>(keyText.data()), keyText.size());
    crypto::encryptAes256Cbc(key, {}, file.data(), file.size());
    return file;
}

void write(const stdfs::path &file, const Bytes &data, int hoursAgo) {
    stdfs::create_directories(file.parent_path());
    CHECK(writeFile(file, data));
    stdfs::last_write_time(file, stdfs::file_time_type::clock::now() - std::chrono::hours(hoursAgo));
}

std::string told(const std::vector<SavedGameInfo> &players) {
    std::string text;
    for (const SavedGameInfo &player : players)
        text += player.id + " " + player.label + ";";
    return text;
}

void testListed(const stdfs::path &tmp) {
    GameTarget target;
    target.gameId = "majestymanor";
    target.path = tmp / "game";
    target.savePath = tmp / "saves";
    CHECK(tgb::majestymanor::savedPlayers(target).empty());
    write(target.path / "GHOST Hunters.exe", tgb::test::writeProgram(tgb::test::kKeyText), 0);
    CHECK(tgb::majestymanor::savedPlayers(target).empty());

    // An install's own, which the original wrote.
    write(target.path / (kFolder + "playernames.xav"), encrypted("\r\nOLD\t0\t2\r\n"), 9);
    CHECK(told(tgb::majestymanor::savedPlayers(target)) == "0 OLD, Day 2;");

    write(target.savePath / (kFolder + "playernames.xav"), encrypted(kList), 5);
    write(target.savePath / (kFolder + "2RA.xav"), {}, 7);
    write(target.savePath / (kFolder + "2RE.xav"), {}, 1);
    const std::string second = "2 B\xC3\x89"
                               "A, The Attic;";
    const std::string fourth = "3 \xC3\x89VE, Day 1;";
    CHECK(told(tgb::majestymanor::savedPlayers(target)) == second + "0 ANN, Day 3;" + fourth);
    // Of two with nothing but the list, the one who played last.
    const std::string settings = "\xC9VE\r\n0.8\r\n";
    write(target.savePath / (kFolder + "playersettings.sav"), Bytes(settings.begin(), settings.end()), 0);
    CHECK(told(tgb::majestymanor::savedPlayers(target)) == second + fourth + "0 ANN, Day 3;");

    write(target.savePath / (kFolder + "playernames.xav"), Bytes(40, 7), 0);
    CHECK(tgb::majestymanor::savedPlayers(target).empty());
}

// A logo that goes with a click, then a menu with a list and a button.
void addMenu(Played &played) {
    played.run(R"(
        $PlayerCount = 4;
        $player_name[0] = "ANN";
        $player_name[1] = "";
        $player_name[2] = "BEA";
        $player_name[3] = "EVE";
        function leave() {
            new GuiControl(gh_chooseplayergui) { profile = Back; extent = "1024 768"; };
            gh_chooseplayergui.add(new GuiListBoxCtrl(PlayerName_List) { extent = "100 100"; });
            gh_chooseplayergui.add(new GuiButtonCtrl(CP_Accept_button) { position = "0 200"; extent = "50 20"; });
            Canvas.pushDialog(gh_chooseplayergui);
        }
        function gh_chooseplayergui::onWake(%this) {
            PlayerName_List.addItem("EVE");
            PlayerName_List.addItem("BEA");
            PlayerName_List.addItem("ANN");
        }
        function CP_Accept_button::onClick(%this) {
            $chosen = $chosen @ PlayerName_List.getItemText(PlayerName_List.getSelectedItem());
        }
        Page.add(new GuiButtonCtrl(Logo) { extent = "1024 768"; command = "schedule(300, 0, leave);"; });
        Canvas.setContent(Page);
    )");
}

void testResumed(const stdfs::path &tmp) {
    const auto always = [] { return true; };
    for (const auto &[id, name] : {std::pair<std::string, std::string>{"0", "ANN"},
                                   {"1", ""},
                                   {"2", "BEA"},
                                   {"3", "EVE"},
                                   {"4", ""},
                                   {"", ""},
                                   {"0;quit()", ""}}) {
        Played played(tmp / ("as" + std::to_string(id.size() == 1 ? id[0] : id.size())));
        addMenu(played);
        CHECK(tgb::majestymanor::resume(*played.program, id, always) == !name.empty());
        CHECK(played.run("return $chosen;") == name);
    }
    Played stopped(tmp / "stopped");
    addMenu(stopped);
    CHECK(!tgb::majestymanor::resume(*stopped.program, "0", [] { return false; }));
    CHECK(stopped.run("return $chosen;") == "");
}

} // namespace

static const reluva::test::Suite kSuite("tgb.unit.players", {
                                                                {"listed", testListed},
                                                                {"resumed", testResumed},
                                                            });
