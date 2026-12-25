// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego as a whole, without the game's files: a game made up of
// blocks of colour, played from its title to the way out by a player who
// does the same each time. What's on the screen as they go, and which
// sounds are playing, is in a record
// (tests/support/record.h), compared with
// tests/engines/carmen/data/engine-record.txt.
//
//   reluva-tests carmen.engine [--update]

#include "common/stream.h"
#include "engines/carmen/formats/agents.h"
#include "engines/carmen/game/game.h"
#include "engines/carmen/tools/player.h"
#include "engines/registry.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

/** A player whose screen goes in a record at the times it's asked for. */
class RecordedPlayer : public carmen::Player {
public:
    explicit RecordedPlayer(test::Record &record) : _record(record) {}

    void note(uint64_t millis, const std::string &step) {
        at(millis, [this, step] {
            test::Hash hash;
            hash.bytes(screen().pixels);
            for (const Color &color : colors())
                hash.i32(color.r << 16 | color.g << 8 | color.b);
            _record.add(step, hash.hex());
        });
    }

private:
    test::Record &_record;
};

// From the title, by the lift to see an empty roster, to be hired, and out of the building.
void playThrough(const carmen::GameData &data, const std::filesystem::path &saves, test::Record &rec) {
    RecordedPlayer player(rec);
    player.note(2000, "title.crowns");
    player.note(8000, "title.name");
    player.note(20000, "title.credits");
    player.note(34000, "title.waiting"); // for its tune to end
    player.note(37000, "title.again");
    player.press(38000, 'x');
    player.note(40000, "building");
    player.note(42000, "building.where");
    player.note(43500, "hall");
    player.click(44000, 250, 120); // the button that calls the lift
    player.note(44300, "hall.called");
    player.note(49000, "lift.lobby");
    player.click(50000, 255, 176); // the basement
    player.note(50500, "lift.closing");
    player.note(55000, "lift.basement");
    player.click(55500, 140, 130); // its way in, to the records
    player.note(57000, "roster.empty");
    player.press(57500, 'x');
    player.click(59500, 255, 152); // the second floor
    player.click(67000, 146, 95);  // its door, to Personnel
    player.note(68500, "personnel");
    player.press(69000, 'x');
    player.press(69500, 'x');
    player.type(70000, "aba");
    player.note(70550, "personnel.typed");
    player.press(71000, key::kReturn);
    player.note(71500, "personnel.hired");
    player.press(72000, 'x');
    player.press(72500, 'x');
    player.note(73700, "desk.new");
    player.press(74000, 'x');
    player.note(74500, "desk.chronoskimmer");
    player.press(75000, 'x');
    player.note(75700, "chronoskimmer.closed");
    player.note(79500, "chronoskimmer.opening");
    player.note(84500, "chronoskimmer.open");
    player.press(86000, 'x'); // what it says of there being no cases yet
    player.note(88000, "lift.again");
    player.click(89000, 170, 100); // the way out
    player.note(89500, "lift.leave");
    player.press(90000, key::kEscape); // no
    player.press(91000, key::kReturn);
    player.press(91500, key::kLeft); // from No to Yes
    player.press(91600, key::kLeft);
    player.press(92000, key::kReturn);
    player.leave(150000); // which it shouldn't come to
    carmen::Sounds sounds(player, data, {});
    for (const uint64_t millis : {3000, 8000, 34000, 37000, 44500, 45700, 46500, 50400, 50800, 51400, 51900, 52500,
                                  53200, 55000, 77500, 79500, 82500})
        player.at(millis, [&rec, &sounds, millis] {
            std::string ids;
            for (const uint16_t id : sounds.playing())
                ids += " " + std::to_string(id);
            rec.add("playing." + std::to_string(millis), ids.empty() ? "none" : ids.substr(1));
        });
    const Error err = carmen::play(player, data, sounds, {.settings = {}, .saves = saves, .seed = 1, .year = 1995});
    CHECK(!err);
    std::vector<uint8_t> roster;
    test::Hash hash;
    CHECK(readFile(saves / carmen::kRosterFile, roster));
    hash.bytes(roster);
    rec.add("roster", hash.hex());
    rec.add("left", std::to_string(player.getMillis() / 100) + " tenths of a second");
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("carmen");
    if (!engine)
        return test::fail("carmen isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    const carmen::Release release = test::makeCarmen(dir, true);
    rec.add("detect.games", static_cast<int64_t>(carmen::detectIn({release}, dir).size()));

    // A release it doesn't know doesn't start, and says so.
    GameTarget target;
    target.gameId = carmen::kGameId;
    target.path = dir;
    HeadlessSystem system;
    const Error e = engine->create(system, target)->run();
    CHECK(e && e.message.find("Verify Game Files") != std::string::npos);

    carmen::GameData data;
    CHECK(!data.open({release}, dir));
    playThrough(data, tmp / "saves", rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/carmen/data/engine-record.txt", "carmen.engine",
              "tests/engines/carmen/engine.cpp");
}

} // namespace

static const test::Suite kSuite("carmen.engine", {{"play through", engineTest}});
