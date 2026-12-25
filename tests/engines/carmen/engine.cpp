// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego as a whole, without the game's files: a game made up of
// blocks of colour, played from its title to the way out by a player who
// does the same each time. What's on the screen as they go is in a record
// (tests/support/record.h), compared with
// tests/engines/carmen/data/engine-record.txt.
//
//   reluva-tests carmen.engine [--update]

#include "engines/carmen/game/game.h"
#include "engines/carmen/tools/player.h"
#include "engines/registry.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <string>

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

// From the title, by the lift to a floor and back, and out of the building.
void playThrough(const carmen::GameData &data, test::Record &rec) {
    RecordedPlayer player(rec);
    player.note(2000, "title.crowns");
    player.note(8000, "title.name");
    player.note(20000, "title.credits");
    player.note(35000, "title.again");
    player.press(36000, 'x');
    player.note(38000, "building");
    player.note(40000, "building.where");
    player.note(41500, "hall");
    player.click(42000, 250, 120); // the button that calls the lift
    player.note(42300, "hall.called");
    player.note(47000, "lift.lobby");
    player.click(48000, 255, 176); // the basement
    player.note(48500, "lift.closing");
    player.note(53000, "lift.basement");
    player.click(53500, 140, 130); // its way in, which isn't there yet
    player.note(54000, "lift.basement.room");
    player.press(54500, 'x');
    player.click(55000, 255, 164); // back to the lobby
    player.click(60000, 170, 100); // the way out
    player.note(60500, "lift.leave");
    player.press(61000, key::kEscape); // no
    player.press(62000, key::kReturn);
    player.press(62500, key::kLeft); // from No to Yes
    player.press(62600, key::kLeft);
    player.press(63000, key::kReturn);
    player.leave(120000); // which it shouldn't come to
    const Error err = carmen::play(player, data, {}, 1);
    CHECK(!err);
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
    playThrough(data, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/carmen/data/engine-record.txt", "carmen.engine",
              "tests/engines/carmen/engine.cpp");
}

} // namespace

static const test::Suite kSuite("carmen.engine", {{"play through", engineTest}});
