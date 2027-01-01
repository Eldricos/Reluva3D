// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: its files (docs/engines/platformer/formats/),
// written and read back, and damaged ones refused rather than half read.

#include "audio/fm_synth.h"
#include "audio/mixer.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/platformer/audio/sound.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/story.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/formats/tileset.h"
#include "engines/platformer/formats/times.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/music.h"
#include "engines/platformer/sample/sample_game.h"

#include "tests/support/test.h"

#include <algorithm>
#include <set>

using namespace reluva;
using namespace reluva::platformer;

namespace {

Level smallLevel() {
    Level level;
    level.name = "Test \"Level\" One";
    level.music = "caves.mid";
    level.sky = {1, 2, 3};
    level.next = "two.lvl";
    level.final = true;
    level.create(5, 3);
    level.setTile(kFrontPlane, 0, 2, 1);
    level.setTile(kFrontPlane, 4, 2, 4095);
    level.setTile(kBackPlane, 2, 0, 7);
    level.par = 90;
    level.objects.push_back({"start", 1, 1, 1, 1, {}});
    level.objects.push_back({"sign", 2, 1, 1, 1, {{"text", "Two words, \"quoted\" = here"}}});
    level.objects.push_back({"door", 3, 0, 1, 3, {{"color", "red"}, {"id", "d1"}}});
    level.objects.push_back({"walker", 0, 1, 1, 1, {{"stomp", "on"}}});
    level.objects.push_back({"switch", 1, 0, 1, 1, {{"target", "d1"}, {"by", "either"}}});
    level.objects.push_back({"plate", 2, 2, 1, 1, {{"target", "d1"}, {"ticks", "120"}}});
    return level;
}

void testLevelRoundTrip() {
    const Level level = smallLevel();
    Level back;
    CHECK(!parseLevel(writeLevel(level), back));
    CHECK(back.name == level.name && back.music == level.music && back.next == level.next);
    CHECK(back.final && back.sky.r == 1 && back.sky.g == 2 && back.sky.b == 3);
    CHECK(back.par == 90);
    CHECK(back.width == 5 && back.height == 3);
    CHECK(back.planes == level.planes);
    CHECK(back.objects == level.objects);
    CHECK(writeLevel(back) == writeLevel(level));
    // A byte-order mark before the first line.
    Level marked;
    CHECK(!parseLevel("\xEF\xBB\xBF" + writeLevel(level), marked));
    CHECK(writeLevel(marked) == writeLevel(level));
}

// What the engine doesn't know, a later version's keys and sections, is written back as it was.
void testUnusedKept() {
    std::string text = writeLevel(smallLevel());
    text.insert(text.find("[background]"), "glow=3 4\n");
    text += "\n[notes]\nHere be = dragons\nsee \"the map\"\n[empty]\n";
    Level level;
    CHECK(!parseLevel(text, level));
    const std::string written = writeLevel(level);
    CHECK(written.find("\nglow=3 4\n") < written.find("[background]"));
    CHECK(written.find("\n[notes]\nHere be = dragons\nsee \"the map\"\n") != std::string::npos);
    CHECK(written.find("\n[empty]\n") != std::string::npos);
    Level back;
    CHECK(!parseLevel(written, back));
    CHECK(writeLevel(back) == written);

    Project p;
    p.title = "Kept";
    std::string game = writeProject(p);
    game.insert(game.find("editor="), "difficulty=gentle\n");
    game += "\n[player]\nglide=12\njump=60\n\n[launcher]\nicon=big.png\n\n[notes]\nA cave goes here\n";
    Project project;
    CHECK(!parseProject(game, project));
    CHECK(project.tuning.jump == 60);
    const std::string again = writeProject(project);
    CHECK(again.find("\ndifficulty=gentle\n") < again.find("[player]"));
    CHECK(again.find("[player]\njump=60\nglide=12\n") != std::string::npos);
    CHECK(again.find("\n[launcher]\nicon=big.png\n") != std::string::npos);
    CHECK(again.find("\n[notes]\nA cave goes here\n") != std::string::npos);
    Project projectBack;
    CHECK(!parseProject(again, projectBack));
    CHECK(projectBack == project);
    CHECK(writeProject(projectBack) == again);
    // [player] is written for a key kept alone, every number the default.
    Project tuned;
    CHECK(!parseProject("[game]\nengine=platformer\n[player]\nglide=12\n", tuned));
    CHECK(writeProject(tuned).find("[player]\nglide=12\n") != std::string::npos);
}

// A level written by hand with comments: at the top, before keys, rows, objects and sections, and at sections' ends.
const char *const kCommentedLevel = "# Meadow, drawn by hand.\n"
                                    "#\n"
                                    "#   Keep the secret room on the right.\n"
                                    "\n"
                                    "[level]\n"
                                    "# What the map calls it\n"
                                    "name=Meadow\n"
                                    "kind=level\n"
                                    "width=4\n"
                                    "height=3\n"
                                    "sky=#000000\n"
                                    "; for a later version\n"
                                    "glow=3 4\n"
                                    "# the end of the keys\n"
                                    "\n"
                                    "[background]\n"
                                    "0*4\n"
                                    "# the middle row\n"
                                    "0 1 0 0\n"
                                    "0*4\n"
                                    "# the ground\n"
                                    "\n"
                                    "# and what stands on it\n"
                                    "[foreground]\n"
                                    "0*4\n"
                                    "0*4\n"
                                    "1*4\n"
                                    "\n"
                                    "[objects]\n"
                                    "# where the player starts\n"
                                    "start 0 1\n"
                                    "# the coin trail\n"
                                    "coin 1 1\n"
                                    "coin 2 1\n"
                                    "# the gate, then the cellar's door\n"
                                    "door 3 0 1 2 color=red id=gate\n"
                                    "door 2 0 color=blue id=cellar\n"
                                    "# the end of the objects\n"
                                    "\n"
                                    "[notes]\n"
                                    "#  a note on the notes\n"
                                    "Here be = dragons\n";

// Comments outlive the editor's saves: a file saved unchanged is the same text, and changed, each comment stays with
// the line or section after it, or at its section's end; one before a line taken out goes with it.
void testCommentsKept(const std::filesystem::path &tmp) {
    Level level;
    CHECK(!parseLevel(kCommentedLevel, level));
    CHECK(keepComments(kCommentedLevel, writeLevel(level), levelLines) == kCommentedLevel);
    // Saved over itself, the same; and in Windows' line ends, read the same.
    const std::filesystem::path file = tmp / "meadow.lvl";
    CHECK(!writeText(file, kCommentedLevel) && !saveLevel(file, level));
    std::string text;
    CHECK(readText(file, text) && text == kCommentedLevel);
    std::string crlf;
    for (const char c : std::string(kCommentedLevel))
        crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
    CHECK(keepComments(crlf, writeLevel(level), levelLines) == kCommentedLevel);
    // Saved under a new name, from the old file.
    CHECK(!saveLevel(tmp / "copy.lvl", level, file) && readText(tmp / "copy.lvl", text) && text == kCommentedLevel);
    CHECK(!saveLevel(tmp / "plain.lvl", level) && readText(tmp / "plain.lvl", text) && text == writeLevel(level));

    // With a key more and one fewer, a coin moved, the doors swapped and the gate's id another.
    Level changed = level;
    changed.music = "tune.mid";
    changed.unused.keys.clear();
    changed.objects[1].x = 0;
    changed.objects[1].y = 2;
    std::swap(changed.objects[3], changed.objects[4]);
    changed.objects[4].props["id"] = "gate2";
    const std::string written = keepComments(kCommentedLevel, writeLevel(changed), levelLines);
    const auto before = [&](const std::string &comment, const std::string &line) {
        const size_t at = written.find(comment + "\n");
        return at != std::string::npos && written.compare(at + comment.size() + 1, line.size(), line) == 0;
    };
    CHECK(written.starts_with("# Meadow, drawn by hand.\n#\n#   Keep the secret room on the right.\n\n[level]\n"));
    CHECK(before("# What the map calls it", "name=Meadow\n"));
    CHECK(written.find("; for a later version") == std::string::npos);
    CHECK(before("# the end of the keys", "\n[background]"));
    CHECK(before("sky=#000000", "music=tune.mid\n# the end of the keys\n"));
    CHECK(before("# the middle row", "0 1 0 0\n"));
    CHECK(before("# the ground", "\n# and what stands on it\n[foreground]\n"));
    CHECK(before("# where the player starts", "start 0 1\n"));
    CHECK(before("# the coin trail", "coin 0 2\ncoin 2 1\n"));
    CHECK(before("# the gate, then the cellar's door", "door 3 0 1 2 color=red id=gate2\n"));
    CHECK(before("door 2 0 color=blue id=cellar", "# the gate"));
    CHECK(before("# the end of the objects", "\n[notes]\n#  a note on the notes\nHere be = dragons\n"));
    Level back;
    CHECK(!parseLevel(written, back) && back == changed);
    // A row more: the comments among the rows go to their section's start; the rest stay where they were.
    changed.resize(4, 4, 0, 0);
    const std::string taller = keepComments(kCommentedLevel, writeLevel(changed), levelLines);
    CHECK(taller.find("[background]\n# the middle row\n0*4\n0 1 0 0\n") != std::string::npos);
    CHECK(taller.find("# the ground\n\n# and what stands on it\n[foreground]\n") != std::string::npos);
    // A section taken out takes its comments.
    changed.unused.sections.clear();
    CHECK(keepComments(kCommentedLevel, writeLevel(changed), levelLines).find("note") == std::string::npos);
    // Of lines alike by id or key, as a hand-made file can have, one the same keeps its own comment.
    CHECK(keepComments("[objects]\n# one\ncoin 1 1 id=a\n# two\ncoin 2 2 id=a\n",
                       "[objects]\ncoin 2 2 id=a\ncoin 1 1 id=a\ncoin 3 3 id=a\n",
                       levelLines) == "[objects]\n# two\ncoin 2 2 id=a\n# one\ncoin 1 1 id=a\ncoin 3 3 id=a\n");
    CHECK(keepComments("[game]\n# first\nlevel=a\n# second\nlevel=b\n", "[game]\nlevel=b\nlevel=c\nlevel=a\n") ==
          "[game]\n# second\nlevel=b\nlevel=c\n# first\nlevel=a\n");
    // A file of no comments, or none there, is as written.
    CHECK(keepComments(writeLevel(level), writeLevel(changed), levelLines) == writeLevel(changed));
    CHECK(keepComments("", writeLevel(changed), levelLines) == writeLevel(changed));

    // game.ini, the same.
    Project p;
    p.title = "Comments";
    p.author = "Someone";
    std::string game = writeProject(p);
    game.insert(game.find("author="), "# who made it\n");
    game.insert(game.find("lives="), "; how many to start with\n");
    game += "\n# what jumping is like\n[player]\n# higher than the engine's\njump=60\n# that's all\n";
    Project project;
    CHECK(!parseProject(game, project) && project.tuning.jump == 60);
    CHECK(keepComments(game, writeProject(project)) == game);
    project.author.clear();
    project.lives = 5;
    project.tuning.jump = 62;
    const std::string gameChanged = keepComments(game, writeProject(project));
    CHECK(gameChanged.find("who made it") == std::string::npos);
    CHECK(gameChanged.find("; how many to start with\nlives=5\n") != std::string::npos);
    CHECK(gameChanged.find("\n# what jumping is like\n[player]\n# higher than the engine's\njump=62\n# that's all\n") !=
          std::string::npos);

    // tiles.ini: a comment before a tile's line, and a group's.
    std::vector<TileInfo> info(4);
    info[1].solid = side::kAll;
    info[2].solid = side::kTop;
    std::string tiles = writeTileInfo(info);
    tiles.insert(tiles.find("2="), "# a ledge to stand on\n");
    tiles += "# the end\n";
    std::vector<TileInfo> tilesBack(4);
    CHECK(!parseTileInfo(tiles, tilesBack) && keepComments(tiles, writeTileInfo(tilesBack)) == tiles);
    tilesBack[2].front = true;
    tilesBack[3].solid = side::kAll;
    CHECK(keepComments(tiles, writeTileInfo(tilesBack))
              .ends_with("# a ledge to stand on\n2=top front\n3=solid\n"
                         "# the end\n"));

    // sprites.ini: by each frame's name, wherever it's written.
    SpriteFrames frames = {{"hero.stand", {0, 0, 16, 16, 8, 16}}, {"hero.walk", {16, 0, 16, 16, 8, 16}}};
    std::string sprites = writeSpriteFrames(frames);
    sprites.insert(sprites.find("hero.walk="), "; two frames, one drawn\n");
    SpriteFrames framesBack;
    CHECK(!parseSpriteFrames(sprites, 64, 64, framesBack) &&
          keepComments(sprites, writeSpriteFrames(framesBack)) == sprites);
    framesBack["hero.jump"] = {32, 0, 16, 16, 8, 16};
    framesBack["hero.walk"].x = 48;
    CHECK(keepComments(sprites, writeSpriteFrames(framesBack)).find("; two frames, one drawn\nhero.walk=48 0") !=
          std::string::npos);
}

void testLevelDamaged() {
    const std::string good = writeLevel(smallLevel());
    Level out;
    // Cut short: the front plane's first row and no more.
    const size_t front = good.find("[foreground]");
    CHECK(parseLevel(good.substr(0, good.find('\n', good.find('\n', front) + 1)), out));
    // A tile past those the tileset has.
    CHECK(parseLevel(good, out, 100));
    // Sizes out of range, and not numbers.
    std::string text = good;
    text.replace(text.find("width=5"), 7, "width=0");
    CHECK(parseLevel(text, out));
    text = good;
    text.replace(text.find("width=5"), 7, "width=x");
    CHECK(parseLevel(text, out));
    text = good;
    text.replace(text.find("par=90"), 6, "par=-1");
    CHECK(parseLevel(text, out));
    // An object outside the level.
    Level outside = smallLevel();
    outside.objects.push_back({"walker", 9, 9, 1, 1, {}});
    CHECK(parseLevel(writeLevel(outside), out));
    // Not a level at all.
    CHECK(parseLevel("", out));
    CHECK(parseLevel("\x00\x01\x02", out));
}

void testLevelResize() {
    Level level = smallLevel();
    level.resize(7, 4, 1, 1);
    CHECK(level.width == 7 && level.height == 4);
    CHECK(level.tile(kFrontPlane, 1, 3) == 1);
    CHECK(level.objects[0].x == 2 && level.objects[0].y == 2);
    // Shrunk from the left, what's off it goes: only the door is left.
    level.resize(3, 4, -4, 0);
    CHECK(level.tile(kFrontPlane, 1, 3) == 4095);
    CHECK(level.objects.size() == 1 && level.objects[0].type == "door" && level.objects[0].x == 0);
}

void testProject() {
    Project p;
    p.title = "A Game";
    p.author = "Someone";
    p.start = "map.lvl";
    p.lives = 5;
    p.goalCount = 3;
    p.goalName = "stars";
    p.editor = false;
    p.cheats = false;
    p.tuning.jump = 70;
    p.tuning.coyote = 0;
    p.tuning.jumpBuffer = 12;
    p.demoWait = 0;
    const std::string text = writeProject(p);
    CHECK(text.find("\ncoyote=0\n") != std::string::npos && text.find("\njump_buffer=12\n") != std::string::npos);
    CHECK(text.find("\ndemo_wait=0\n") != std::string::npos);
    CHECK(writeProject(Project{}).find("demo_wait") == std::string::npos); // only when it isn't the default
    CHECK(text.find("\ncheats=0\n") != std::string::npos);
    CHECK(writeProject(Project{}).find("cheats") == std::string::npos);
    CHECK(isProjectText(text));
    Project back;
    CHECK(!parseProject(text, back));
    CHECK(back == p);
    CHECK(!isProjectText("[game]\nengine=other\n"));
    // A byte-order mark, as some editors save UTF-8 with, before the first line.
    const std::string marked = "\xEF\xBB\xBF" + text;
    CHECK(isProjectText(marked));
    CHECK(!isProjectText("\xEF\xBB\xBF[game]\nengine=other\n"));
    CHECK(isProjectText("\xEF\xBB\xBF[game]\nengine=platformer\n"));
    CHECK(!parseProject(marked, back));
    CHECK(back == p);
    CHECK(parseProject("[game]\nengine=platformer\nlives=500\n", back));
    CHECK(parseProject("[game]\nengine=platformer\njunk\n", back));
    CHECK(parseProject("[player]\njump=0\n[game]\nengine=platformer\n", back));
    CHECK(parseProject("[game]\nengine=platformer\n[player]\ncoyote=61\n", back));
    CHECK(parseProject("[game]\nengine=platformer\n[player]\njump_buffer=-1\n", back));
    // sound_effects: written only when it isn't the sound card's with the speaker's to choose.
    CHECK(writeProject(Project{}).find("sound_effects") == std::string::npos);
    for (const char *value : {"speaker", "card-only", "speaker-only"}) {
        Project sounds;
        CHECK(parseSoundEffects(value, sounds.speaker, sounds.soundChoice));
        CHECK(writeProject(sounds).find(std::string("\nsound_effects=") + value + "\n") != std::string::npos);
        CHECK(!parseProject(writeProject(sounds), back) && back == sounds);
    }
    CHECK(!parseProject("[game]\nengine=platformer\nsound_effects=card\n", back) && back == Project{});
    CHECK(parseProject("[game]\nengine=platformer\nsound_effects=beeper\n", back));
}

// The tiles' numbers in [player], each difficulty's section, and the level's end's bonuses: written only where not
// the default, and read back the same; refused out of range.
void testProjectSkills() {
    Project p;
    p.tuning.conveyor = 0;
    p.tuning.spring = 90;
    p.tuning.swim = 30;
    p.tuning.waterWalk = 10;
    p.tuning.waterGravity = 0;
    p.tuning.waterFall = 20;
    p.timeBonus = 25;
    p.secretBonus = 0;
    p.itemsBonus = 5000;
    p.skills[kEasy].extraLives = 4;
    p.skills[kHard].extraShots = 1;
    p.skills[kHard].enemySpeed = 150;
    const std::string text = writeProject(p);
    CHECK(text.find("\nconveyor=0\nspring=90\nswim=30\nwater_walk=10\nwater_gravity=0\nwater_fall=20\n") !=
          std::string::npos);
    CHECK(text.find("\ntime_bonus=25\nsecret_bonus=0\nitems_bonus=5000\n") != std::string::npos);
    CHECK(text.find("\n[easy]\nextra_lives=4\n") != std::string::npos);
    CHECK(text.find("[normal]") == std::string::npos);
    CHECK(text.find("\n[hard]\nenemy_speed=150\nextra_shots=1\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(text, back));
    CHECK(back == p);
    // The defaults: Easy kinder and Hard quicker, Normal as the game is; none written.
    const Project plain;
    CHECK(plain.skills[kEasy].extraLives == 2 && plain.skills[kEasy].enemySpeed == 75);
    CHECK(plain.skills[kNormal] == SkillTuning{});
    CHECK(plain.skills[kHard].enemySpeed == 125 && plain.skills[kHard].dartInterval == 75);
    CHECK(writeProject(plain).find("[easy]") == std::string::npos);
    CHECK(skillTuning(plain, 7) == plain.skills[kNormal]);
    // A key of theirs the engine doesn't know is kept in its section.
    CHECK(!parseProject("[game]\nengine=platformer\n[normal]\nmood=calm\n", back));
    CHECK(writeProject(back).find("\n[normal]\nmood=calm\n") != std::string::npos);
    CHECK(parseProject("[game]\nengine=platformer\n[hard]\nenemy_speed=10\n", back));
    CHECK(parseProject("[game]\nengine=platformer\n[easy]\nextra_lives=lots\n", back));
    CHECK(parseProject("[game]\nengine=platformer\ntime_bonus=-1\n", back));
    CHECK(parseProject("[game]\nengine=platformer\n[player]\nspring=0\n", back));
}

// The view's numbers in [view]: written only where not the default, after [player], and read back the same; each
// key's ends taken and a step past them refused; a key of theirs kept.
void testProjectView() {
    Project p;
    p.tuning.jump = 70;
    p.view.lead = 0;
    p.view.leadTurn = 240;
    p.view.zone = 100;
    p.view.bottom = 50;
    p.view.lookDown = 120;
    p.unused.addKey("view", "shake=1");
    const std::string text = writeProject(p);
    CHECK(text.find("\n[player]\njump=70\n\n[view]\nlead=0\nlead_turn=240\nzone=100\nbottom=50\nlook_down=120\n"
                    "shake=1\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(text, back));
    CHECK(back == p);
    CHECK(writeProject(Project{}).find("[view]") == std::string::npos);
    const struct {
        const char *key;
        int min;
        int max;
    } ranges[] = {{"lead", 0, 160},      {"lead_turn", 0, 240},  {"lead_speed", 1, 32},  {"zone", 0, 100},
                  {"stand_at", 0, 100},  {"settle", 1, 60},      {"top", 0, 50},         {"bottom", 0, 50},
                  {"fast_fall", 1, 256}, {"fall_shows", 0, 200}, {"look_after", 1, 240}, {"look_up", 0, 200},
                  {"look_down", 0, 200}, {"look_speed", 1, 32}};
    for (const auto &r : ranges) {
        const auto with = [&](int value) {
            return std::string("[game]\nengine=platformer\n[view]\n") + r.key + "=" + std::to_string(value) + "\n";
        };
        CHECK(!parseProject(with(r.min), back));
        CHECK(!parseProject(with(r.max), back));
        CHECK(parseProject(with(r.min - 1), back));
        CHECK(parseProject(with(r.max + 1), back));
    }
    const Error err = parseProject("[game]\nengine=platformer\n[view]\nlead=far\n", back);
    CHECK(err && err.message.find("line 4") != std::string::npos);
}

void testProgress() {
    Progress p;
    p.name = "Slot \"one\"";
    p.skill = kHard;
    p.score = 123456789012;
    p.lives = 7;
    p.map = "world.lvl";
    p.mapX = 100;
    p.mapY = 200;
    p.place = "The Wide World";
    p.done = {"a.lvl", "b.lvl"};
    p.taken = {"a.lvl#3,4", "b.lvl#10,2"};
    p.assisted = true;
    p.cheated = true;
    p.saved = 1700000000;
    Progress back;
    CHECK(!parseProgress(writeProgress(p), back));
    CHECK(back == p);
    CHECK(writeProgress(p).find("\ncheated=1\n") != std::string::npos);
    CHECK(progressSummary(p) == "The Wide World, Hard, score 123456789012");
    // Shortened, the place gives way to the difficulty and the score.
    CHECK(progressSummary(p, 37) == "The Wide..., Hard, score 123456789012");
    CHECK(progressSummary(p, 40) == "The Wide World, Hard, score 123456789012");
    CHECK(progressSummary(p, 10) == "..., Hard, score 123456789012");
    // A name and place are kept to 40 characters, written so as well as read, and cut between characters.
    p.name = std::string(39, 'n') + "\xC3\xA9\xC3\xA9";
    p.place = std::string(39, 'p') + "\xC3\xA9" + "\xC3\xA9 and on";
    const std::string written = writeProgress(p);
    CHECK(written.find("name=" + std::string(39, 'n') + "\xC3\xA9\n") != std::string::npos);
    CHECK(written.find("place=" + std::string(39, 'p') + "\xC3\xA9\n") != std::string::npos);
    CHECK(!parseProgress(written, back));
    CHECK(back.place == std::string(39, 'p') + "\xC3\xA9" && writeProgress(back) == written);
    CHECK(!parseProgress("[saved game]\nmap=world.lvl\nplace=" + std::string(39, 'p') + "\xC3\xA9\xC3\xA9\n", back));
    CHECK(back.place == std::string(39, 'p') + "\xC3\xA9");
    // A save that names no place is shown by its file; one that doesn't say it was assisted wasn't.
    CHECK(!parseProgress("[saved game]\nmap=world.lvl\n", back));
    CHECK(back.place.empty() && !back.assisted && progressSummary(back) == "world.lvl, Normal, score 0");
    CHECK(parseProgress("[saved game]\nmap=world.lvl\nassisted=2\n", back));
    // Nor cheated: and a game played without cheats is written with no word of them.
    CHECK(!back.cheated && writeProgress(back).find("cheated") == std::string::npos);
    CHECK(parseProgress("[saved game]\nmap=world.lvl\ncheated=yes\n", back));
    // A goal item is named by its tile, x and y.
    for (const char *taken : {"a.lvl#3", "a.lvl#3,x", "a.lvl", "../a.lvl#3,4", "a.lvl#-1,4"})
        CHECK(parseProgress(std::string("[saved game]\nlevel=a.lvl\ntaken=") + taken + "\n", back));
    CHECK(!parseProgress("[saved game]\nlevel=a.lvl\ntaken=a.lvl#3,4 b.lvl#0,0\n", back));
    CHECK((back.taken == std::set<std::string>{"a.lvl#3,4", "b.lvl#0,0"}));
    CHECK(parseProgress("[saved game]\nscore=1\n", back)); // nowhere to go on from
    CHECK(parseProgress("garbage", back));
    CHECK(saveFile("/s", 3) == std::filesystem::path("/s") / "saves" / "slot3.sav");
}

// settings.ini written and read back; `sound` and `music`, on or off, read as 100% or Off where there's no
// volume; a volume between Options' levels taken as the nearest, and values it can't have left as they were.
void testPreferences(const std::filesystem::path &tmp) {
    Preferences prefs;
    prefs.soundVolume = 25;
    prefs.musicVolume = 0;
    prefs.scoreBox = false;
    prefs.speed = 70;
    prefs.endlessLives = true;
    prefs.keySymbols = false;
    prefs.levelTimer = true;
    savePreferences(tmp, prefs);
    Preferences back;
    loadPreferences(tmp, back);
    CHECK(back == prefs);
    const auto read = [&](const std::string &text) {
        CHECK(!writeText(tmp / "settings.ini", text));
        Preferences p;
        loadPreferences(tmp, p);
        return p;
    };
    Preferences old = read("[preferences]\nsound=0\nmusic=1\nscore_box=0\n");
    CHECK(old.soundVolume == 0 && old.musicVolume == 100 && !old.scoreBox);
    old = read("[preferences]\nsound_volume=60\nsound=0\nmusic=0\nmusic_volume=10\n");
    CHECK(old.soundVolume == 50 && old.musicVolume == 0);
    old = read("[preferences]\nsound_volume=101\ngame_speed=50\nendless_lives=yes\n");
    CHECK(old == Preferences());
    CHECK(read("[preferences]\ngame_speed=85\n").speed == 85);
    CHECK(!Preferences().levelTimer && read("[preferences]\nlevel_timer=1\n").levelTimer);
    // Sound Effects, written only once chosen: a file without it is as it was.
    std::string text;
    savePreferences(tmp, Preferences());
    CHECK(readText(tmp / "settings.ini", text) && text.find("sound_effects") == std::string::npos);
    CHECK(read("[preferences]\nsound_effects=speaker\n").speaker == true);
    CHECK(read("[preferences]\nsound_effects=card\n").speaker == false);
    CHECK(!read("[preferences]\nsound_effects=loud\n").speaker);
    prefs.speaker = false;
    savePreferences(tmp, prefs);
    loadPreferences(tmp, back);
    CHECK(back == prefs && readText(tmp / "settings.ini", text) &&
          text.find("sound_effects=card\n") != std::string::npos);
}

// times.txt: each difficulty's best for each level, kept only when beaten, read back the same; what can't be read is
// left out, and a file that can't be, whole.
void testBestTimes() {
    CHECK(timeText(0) == "0:00.00" && timeText(59) == "0:00.98" && timeText(61) == "0:01.01");
    CHECK(timeText(60 * 60 * 61 + 30) == "61:00.50");
    BestTimes times;
    CHECK(times.record(kNormal, "one.lvl", 600) && times.best(kNormal, "one.lvl") == uint64_t(600));
    CHECK(!times.record(kNormal, "one.lvl", 600) && !times.record(kNormal, "one.lvl", 700));
    CHECK(times.record(kNormal, "one.lvl", 599) && times.best(kNormal, "one.lvl") == uint64_t(599));
    CHECK(!times.best(kHard, "one.lvl") && times.record(kHard, "one.lvl", 900));
    CHECK(times.record(kEasy, "two.lvl", 1));
    for (const char *file : {"", "../one.lvl", "a b.lvl", "x=y.lvl"})
        CHECK(!times.record(kNormal, file, 10));
    CHECK(!times.record(kNormal, "three.lvl", 0) && !times.record(kNormal, "three.lvl", kMostTicks + 1));
    CHECK(!times.record(3, "three.lvl", 10) && !times.record(-1, "three.lvl", 10));
    CHECK(parseBestTimes(writeBestTimes(times)) == times);
    CHECK(writeBestTimes(times).find("[easy]\ntwo.lvl=1\n[normal]\none.lvl=599\n[hard]\none.lvl=900\n") !=
          std::string::npos);

    const BestTimes read = parseBestTimes("# kept\n[normal]\none.lvl=300\none.lvl=200\none.lvl=250\nbad line\n"
                                          "two.lvl=-5\nthree.lvl=fast\nfour.lvl=0\n../five.lvl=10\n[later]\nsix.lvl=1\n"
                                          "[hard]\nseven.lvl=12\n");
    CHECK(read.best(kNormal, "one.lvl") == uint64_t(200) && read.best(kHard, "seven.lvl") == uint64_t(12));
    CHECK(read.levels[kNormal].size() == 1 && read.levels[kEasy].empty() && read.levels[kHard].size() == 1);
    for (const char *bad : {"one.lvl=10\n", "[normal\none.lvl=10\n", ""})
        CHECK(parseBestTimes(bad) == BestTimes());
}

void testHighScores() {
    std::vector<HighScore> scores = {{"Ann", 5000, 2}, {"Bob", 1000, 0}};
    const std::vector<HighScore> back = parseHighScores(writeHighScores(scores));
    CHECK(back.size() == 2 && back[0].name == "Ann" && back[0].score == 5000 && back[1].goals == 0);
    CHECK(highScorePlace(scores, 9000) == 0);
    CHECK(highScorePlace(scores, 2000) == 1);
    CHECK(highScorePlace(scores, 10) == 2);
    CHECK(highScorePlace(scores, 0) == -1);
    std::vector<HighScore> full(size_t(kHighScores), {"X", 100, 0});
    CHECK(highScorePlace(full, 50) == -1);
    CHECK(parseHighScores("[scores]\nnot numbers\n").empty());
}

void testTileInfo() {
    std::vector<TileInfo> info(6);
    info[1].solid = side::kAll;
    info[2].solid = side::kTop;
    info[2].slope = Slope::kUpLow;
    info[3].kind = TileKind::kHazard;
    info[3].animNext = 4;
    info[3].animTicks = 12;
    info[5].front = true;
    std::vector<TileInfo> back(6);
    CHECK(!parseTileInfo(writeTileInfo(info), back));
    CHECK(back == info);
    // Every kind, by its name.
    for (int k = 0; k < kTileKinds; ++k) {
        std::vector<TileInfo> one(2);
        one[1].solid = side::kAll;
        one[1].kind = TileKind(k);
        std::vector<TileInfo> oneBack(2);
        CHECK(!parseTileInfo(writeTileInfo(one), oneBack));
        CHECK(oneBack == one);
    }
    CHECK(!parseTileInfo("[tiles]\n1=solid kind=conveyor-left\n2=kind=water front\n3=top kind=spring\n"
                         "4=solid kind=breakable\n5=solid kind=conveyor-right\n",
                         back));
    CHECK(back[1].kind == TileKind::kConveyorLeft && back[2].kind == TileKind::kWater && back[2].front);
    CHECK(back[3].kind == TileKind::kSpring && back[4].kind == TileKind::kBreakable);
    CHECK(back[5].kind == TileKind::kConveyorRight);
    CHECK(parseTileInfo("[tiles]\n9 solid=all\n", back));
    CHECK(parseTileInfo("[tiles]\n1 slope=sideways\n", back));
    // A bad line refuses the whole file: no tile, before it or after, takes its settings. A line for a tile past
    // the picture's end is still read, to be refused for a bad word.
    for (const char *bad : {"[tiles]\n1=top\n3=anim=4:0\n5=solid\n", "[tiles]\n1=top\n9=sollid\n5=solid\n",
                            "[tiles]\n1=top\n0=solid\n", "[tiles]\n1=top\n4096=solid\n", "[tiles]\nx=solid\n"}) {
        std::vector<TileInfo> kept = info;
        CHECK(parseTileInfo(bad, kept));
        CHECK(kept == info);
    }
    // One for a tile past the picture's end, as when the picture is made smaller, is passed over, as is an
    // animation into such a tile: the rest are read.
    std::vector<TileInfo> fewer(6);
    CHECK(!parseTileInfo("[tiles]\n1=top\n9=solid\n3=kind=hazard anim=9:12\n5=solid\n", fewer));
    CHECK(fewer.size() == 6);
    CHECK(fewer[1].solid == side::kTop && fewer[5].solid == side::kAll);
    CHECK(fewer[3].kind == TileKind::kHazard && fewer[3].animNext == -1 && fewer[3].animTicks == 0);
    // An animation of no ticks doesn't play, so it isn't written as one the file can't have.
    std::vector<TileInfo> still(6);
    still[2].solid = side::kTop;
    still[2].animNext = 3;
    still[4].animNext = 1;
    const std::string stillText = writeTileInfo(still);
    CHECK(stillText.find(":0") == std::string::npos);
    CHECK(stillText.find("4=") == std::string::npos);
    std::vector<TileInfo> stillBack(6);
    CHECK(!parseTileInfo(stillText, stillBack));
    CHECK(stillBack[2].solid == side::kTop && stillBack[2].animNext == -1);
    // The built-in tiles' own settings write and read back the same.
    std::vector<TileInfo> builtin(builtinTiles().info.size());
    CHECK(!parseTileInfo(writeTileInfo(builtinTiles().info), builtin));
    CHECK(builtin == builtinTiles().info);
    // Slopes: from one side of their tile to the other.
    CHECK(slopeHeight(Slope::kUp, 0) == 15 && slopeHeight(Slope::kUp, 15) == 0);
    CHECK(slopeHeight(Slope::kDown, 0) == 0 && slopeHeight(Slope::kDown, 15) == 15);
    CHECK(slopeHeight(Slope::kNone, 7) == 0);
}

void testSpriteFrames() {
    const SpriteSheet &sprites = builtinSprites();
    SpriteFrames back;
    CHECK(!parseSpriteFrames(writeSpriteFrames(sprites.frames), sprites.image.w, sprites.image.h, back));
    CHECK(back.size() == sprites.frames.size());
    CHECK(back.at("player.stand").w == sprites.frames.at("player.stand").w);
    // Off the picture, refused.
    CHECK(parseSpriteFrames("[frames]\nx 500 0 16 16 8 16\n", 64, 64, back));
    // Each object type's icon is a frame the engine has.
    for (const ObjectSpec &spec : objectSpecs())
        CHECK(!spec.icon[0] || sprites.find(spec.icon) != nullptr);
}

void testTextFile() {
    int n = 0;
    CHECK(parseNumber("42", n, 0, 100) && n == 42);
    CHECK(!parseNumber("101", n, 0, 100));
    CHECK(!parseNumber("4x", n, 0, 100));
    CHECK(!parseNumber("", n, 0, 100));
    Color c;
    CHECK(parseColor("#55aaff", c) && c.r == 0x55 && c.g == 0xaa && c.b == 0xff);
    CHECK(formatColor(c) == "#55aaff");
    CHECK(!parseColor("55aaff", c) && !parseColor("#55aaf", c));
    CHECK(plainFileName("level-1_b.lvl"));
    CHECK(!plainFileName("../x.lvl") && !plainFileName("a/b.lvl") && !plainFileName("") && !plainFileName(".lvl"));
    std::vector<std::string> words;
    CHECK(splitWords("a \"b c\" d", words) && words.size() == 3 && words[1] == "b c");
    CHECK(!splitWords("a \"b", words));
    CHECK(quoteWord("b c") == "\"b c\"");
}

// The files of a game it can't use for their names, of the kinds it reads from each folder, as Check names them.
void testBadFileNames(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    std::filesystem::create_directories(dir / kLevelsFolder);
    std::filesystem::create_directories(dir / kMusicFolder);
    for (const char *file : {"levels/Level 2.lvl", "levels/level3.lvl", "levels/a..b.LVL", "levels/notes here.txt",
                             "music/Forest Theme.mid", "music/theme.mid", "music/Big Tune.XM", "music/b c.txt",
                             "Sky Picture.png", "sky.png"})
        CHECK(!writeText(dir / file, ""));
    CHECK(
        (badlyNamedFiles(dir) == std::vector<std::string>{"levels/Level 2.lvl", "levels/a..b.LVL", "music/Big Tune.XM",
                                                          "music/Forest Theme.mid", "Sky Picture.png"}));
    CHECK(badFileName("levels/Level 2.lvl").starts_with("levels/Level 2.lvl can't be used: up to 64 letters"));
    CHECK(badlyNamedFiles(tmp / "none").empty());
}

// A story or an ending: plain text is one page of it whole, as it always was; [page] and [picture] lines make pages
// with pictures, and a line of either that's wrong is said to be and left out.
void testStory() {
    const std::string plain = "Once upon a time.\n\n[not markup]\nThe end.\n\n";
    CHECK((parseStory(plain) == std::vector<StoryPage>{{"", PicturePlace::kAbove, plain, {}}}));
    CHECK(parseStory("").empty() && parseStory(" \n\n").empty());
    // A plain one's line breaks as the editor types them, so its preview is the game's screen.
    CHECK((parseStory("One.\r\nTwo.\r\n") == std::vector<StoryPage>{{"", PicturePlace::kAbove, "One.\nTwo.\n", {}}}));

    std::vector<int> starts = {9};
    CHECK(parseStory(plain, nullptr, &starts).size() == 1 && starts == std::vector<int>{1});
    CHECK(parseStory("", nullptr, &starts).empty() && starts.empty());

    std::vector<std::string> problems;
    const std::vector<StoryPage> pages = parseStory("[picture dawn.png]\n\nThe sun came up.\r\nIt was warm.\n"
                                                    "[page]\nNo picture here.\n[picture hill.png left]\nBeside.\n"
                                                    "[picture sky.png full]\n[picture]\n[picture a.png aside]\n"
                                                    "[picture ../up.png]\n[page]\n[page]\n[picture end.png right]\n",
                                                    &problems, &starts);
    // Each page from its own line; the empty one at line 13 is no page, and the last begins at its [page].
    CHECK((starts == std::vector<int>{1, 5, 7, 9, 14}));
    CHECK(pages.size() == 5);
    CHECK((pages.size() == 5 &&
           pages[0] == StoryPage{"dawn.png", PicturePlace::kAbove, "The sun came up.\nIt was warm.", {}}));
    CHECK((pages.size() == 5 && pages[1] == StoryPage{"", PicturePlace::kAbove, "No picture here.", {}}));
    CHECK((pages.size() == 5 && pages[2] == StoryPage{"hill.png", PicturePlace::kLeft, "Beside.", {}}));
    CHECK((pages.size() == 5 && pages[3] == StoryPage{"sky.png", PicturePlace::kFull, "", {}}));
    CHECK((pages.size() == 5 && pages[4] == StoryPage{"end.png", PicturePlace::kRight, "", {}}));
    CHECK((problems ==
           std::vector<std::string>{"line 10: a picture is [picture <file>.png], then above, left, right or full",
                                    "line 11: a picture is [picture <file>.png], then above, left, right or full",
                                    "line 12: a picture is [picture <file>.png], then above, left, right or full"}));
}

// A page's motion: each line read with the tick it begins at, the lines after a [wait] later; a line that's wrong is
// said to be, with its number, and is text, as it was before; a line in brackets of another word, or a plain story,
// is text as always.
void testStoryMotion() {
    std::vector<std::string> problems;
    std::vector<int> starts;
    const std::vector<StoryPage> pages = parseStory("[picture hill.png]\n"
                                                    "[sprite hero player.walk0,player.walk1 -20 150]\n"
                                                    "[move hero to 100 150 in 50]\n"
                                                    "[pan to 10 20 in 40]\n"
                                                    "[slide from right in 30]\n"
                                                    "[wait 60]\n"
                                                    "[sound goal]\n"
                                                    "[music theme.mid]\n"
                                                    "[type 3]\n"
                                                    "Hello there.\n"
                                                    "[hide hero]\n"
                                                    "[turn]\n"
                                                    "[page]\n"
                                                    "[move nobody to 1 1]\n"
                                                    "[sprite a b 1]\n"
                                                    "[sprite a b,,c 1 2]\n"
                                                    "[wait]\n"
                                                    "[wait 0]\n"
                                                    "[slide from above in 9]\n"
                                                    "[type fast]\n"
                                                    "[pan 1 2]\n"
                                                    "[music ../x.mid]\n"
                                                    "[turn now]\n"
                                                    "[sound]\n"
                                                    "[hide]\n"
                                                    "[sprite \"open 1 2]\n"
                                                    "[spritely 1]\n"
                                                    "[music]\n"
                                                    "Left.\n",
                                                    &problems, &starts);
    CHECK(pages.size() == 2 && (starts == std::vector<int>{1, 13}));
    if (pages.size() != 2)
        return;
    const std::vector<StoryCue> &cues = pages[0].cues;
    CHECK(pages[0].picture == "hill.png" && pages[0].text == "Hello there." && cues.size() == 10);
    CHECK(
        (cues[0] ==
         StoryCue{
             CueKind::kSprite, 0, 0, "hero", {"player.walk0", "player.walk1"}, -20, 150, false, SlideFrom::kLeft, 2}));
    CHECK((cues[1] == StoryCue{CueKind::kMove, 0, 50, "hero", {}, 100, 150, false, SlideFrom::kLeft, 3}));
    CHECK((cues[2] == StoryCue{CueKind::kPan, 0, 40, "", {}, 10, 20, false, SlideFrom::kLeft, 4}));
    CHECK((cues[3] == StoryCue{CueKind::kSlide, 0, 30, "", {}, 0, 0, false, SlideFrom::kRight, 5}));
    CHECK((cues[4] == StoryCue{CueKind::kWait, 0, 60, "", {}, 0, 0, false, SlideFrom::kLeft, 6}));
    CHECK((cues[5] == StoryCue{CueKind::kSound, 60, 0, "goal", {}, 0, 0, false, SlideFrom::kLeft, 7}));
    CHECK((cues[6] == StoryCue{CueKind::kMusic, 60, 0, "theme.mid", {}, 0, 0, false, SlideFrom::kLeft, 8}));
    CHECK((cues[7] == StoryCue{CueKind::kType, 60, 3, "", {}, 0, 0, false, SlideFrom::kLeft, 9}));
    CHECK((cues[8] == StoryCue{CueKind::kHide, 60, 0, "hero", {}, 0, 0, false, SlideFrom::kLeft, 11}));
    CHECK((cues[9] == StoryCue{CueKind::kTurn, 60, 0, "", {}, 0, 0, false, SlideFrom::kLeft, 12}));
    // The second page keeps its wrong lines as text, as they were before, those of other words too; and its [music]
    // of none.
    CHECK(pages[1].text.starts_with("[move nobody to 1 1]\n[sprite a b 1]\n") &&
          pages[1].text.ends_with("[sprite \"open 1 2]\n[spritely 1]\nLeft."));
    CHECK(pages[1].cues.size() == 1 && pages[1].cues[0].name.empty());
    const std::vector<std::string> wrong = {
        "line 14: no sprite nobody is on the page before it",
        "line 15: a sprite is [sprite <name> <frame> <x> <y>], then flip to face left",
        "line 16: a sprite's frames are named with commas between them",
        "line 17: a wait is [wait <ticks>]",
        "line 18: a wait is [wait <ticks>]",
        "line 19: a slide is [slide from <left, right, top or bottom> in <ticks>]",
        "line 20: typing is [type], or [type <ticks a letter>]",
        "line 21: a pan is [pan to <x> <y>], then in <ticks>",
        "line 22: music is [music <file>], or [music] for none",
        "line 23: a page turns by itself at [turn]",
        "line 24: a sound is [sound <name>]",
        "line 25: a sprite is taken away by [hide <name>]",
        "line 26: a quote isn't closed",
    };
    CHECK(problems.size() == wrong.size());
    for (size_t i = 0; i < std::min(problems.size(), wrong.size()); ++i)
        CHECK(problems[i] == wrong[i] + ", so it's shown as text");
    CHECK(storyEnd(pages[0], 12) == 60 + 3 * 12 && storyEnd(pages[0], 0) == 60 && storyTurn(pages[0]) == 60);
    CHECK(storyEnd(pages[1], 5) == 0 && storyTurn(pages[1]) == -1);
    CHECK(storyMarkupLine(" [wait 5] ") && storyMarkupLine("[type]") && storyMarkupLine("[wait]") &&
          !storyMarkupLine("[spritely 1]") && !storyMarkupLine("[not markup]") && !storyMarkupLine("Text."));

    // A plain story, and one of the older markup alone, read as they did: no motion.
    const std::string plain = "Once upon a time [wait] for it.\n[wait for me]\n";
    problems.clear();
    CHECK((parseStory(plain, &problems) == std::vector<StoryPage>{{"", PicturePlace::kAbove, plain, {}}}));
    CHECK((problems == std::vector<std::string>{"line 2: a wait is [wait <ticks>], so it's shown as text"}));
    problems.clear();
    CHECK(
        (parseStory("[picture a.png]\nOne.\n[page]\nTwo.\n", &problems) ==
         std::vector<StoryPage>{{"a.png", PicturePlace::kAbove, "One.", {}}, {"", PicturePlace::kAbove, "Two.", {}}}));
    CHECK(problems.empty());
    // A page of motion alone is a page.
    CHECK(parseStory("[sprite a b 1 2]\n").size() == 1);

    // However long its waits and its typing, a page's ticks are whole numbers: a wait past the latest tick is text.
    std::string waits;
    for (int i = 0; i < 59700; ++i)
        waits += "[wait 36000]\n";
    problems.clear();
    const std::vector<StoryPage> waited = parseStory(waits + "[sound goal]\n", &problems);
    CHECK(waited.size() == 1 && !waited[0].cues.empty() && waited[0].cues.back().kind == CueKind::kSound);
    if (waited.size() == 1 && !waited[0].cues.empty()) {
        CHECK(waited[0].cues.back().at >= 0 && waited[0].cues.back().at <= kMaxStoryTick);
        CHECK(storyEnd(waited[0], 0) >= 0 && storyEnd(waited[0], 0) <= kMaxStoryTick);
    }
    CHECK(!problems.empty() &&
          problems[0] == text::format("line %d: a page's waits come to %d ticks at most, so it's shown as text",
                                      kMaxStoryTick / 36000 + 1, kMaxStoryTick));
    const StoryPage typing = parseStory("[type 36000]\n" + std::string(60000, 'a'))[0];
    CHECK(storyEnd(typing, 60000) == kMaxStoryTick && storyEnd(typing, 10) == 360000);
}

// Each motion's frame at a tick, the same each time: a sprite moving in whole pixels and going through its frames, a
// move begun from where the last had it, a pan, a slide coming in, typing, a sprite hidden.
void testStoryScene() {
    const std::vector<StoryPage> pages = parseStory("[sprite hero a,b,c 0 100]\n"
                                                    "[move hero to 100 0 in 50]\n"
                                                    "[pan to 40 0 in 20]\n"
                                                    "[wait 10]\n"
                                                    "[slide from top in 20]\n"
                                                    "[wait 15]\n"
                                                    "[move hero to 0 0 in 10]\n"
                                                    "[sprite star s 5 5 flip]\n"
                                                    "[type 2]\n"
                                                    "[wait 20]\n"
                                                    "[hide star]\n"
                                                    "Words.\n");
    CHECK(pages.size() == 1);
    if (pages.empty())
        return;
    const StoryPage &page = pages[0];
    const auto sprites = [&](int ticks) { return storyScene(page, ticks, 10, 30).sprites; };
    CHECK((sprites(0) == std::vector<StorySprite>{{"hero", "a", 0, 100, false}}));
    CHECK((sprites(8) == std::vector<StorySprite>{{"hero", "b", 16, 84, false}}));
    CHECK((sprites(17) == std::vector<StorySprite>{{"hero", "c", 34, 66, false}}));
    CHECK((sprites(24) == std::vector<StorySprite>{{"hero", "a", 48, 52, false}}));
    // At 25 the second move begins from (50, 50), and the star is placed; half way, at 30.
    CHECK((sprites(30) == std::vector<StorySprite>{{"hero", "a", 25, 25, false}, {"star", "s", 5, 5, true}}));
    CHECK((sprites(35) == std::vector<StorySprite>{{"hero", "b", 0, 0, false}, {"star", "s", 5, 5, true}}));
    CHECK((sprites(45) == std::vector<StorySprite>{{"hero", "c", 0, 0, false}}));
    // The pan from the middle the layout gives, (10, 30), to (40, 0).
    CHECK(storyScene(page, 0, 10, 30).panX == 10 && storyScene(page, 0, 10, 30).panY == 30);
    CHECK(storyScene(page, 10, 10, 30).panX == 25 && storyScene(page, 10, 10, 30).panY == 15);
    CHECK(storyScene(page, 99, 10, 30).panX == 40 && storyScene(page, 99, 10, 30).panY == 0);
    // Out of sight till its slide begins at 10, then coming in over 20 ticks.
    const StoryScene before = storyScene(page, 5);
    CHECK(before.slideFrom == SlideFrom::kTop && before.slideLeft == 20 && before.slideTicks == 20);
    CHECK(storyScene(page, 15).slideLeft == 15 && storyScene(page, 30).slideLeft == 0);
    // No letters till 25, then one each two ticks.
    CHECK(storyScene(page, 24).typed == 0 && storyScene(page, 25).typed == 0 && storyScene(page, 30).typed == 2);
    CHECK(storyScene(page, kMaxStoryTicks).typed > 6);
    CHECK(storyEnd(page, 6) == 45 && storyTurn(page) == -1);
    // A page without motion is all there at once.
    const StoryScene still = storyScene(parseStory("[page]\nWords.\n")[0], 0);
    CHECK(still.typed == -1 && still.sprites.empty() && still.slideLeft == 0);
}

// The sample is fine by Check, each level and the game as a whole, and its tunes are MIDI files.
void testSample() {
    const auto levels = sampleLevels();
    CHECK(levels.size() == 6);
    std::set<std::string> files = {"music/title.mid", "music/map.mid", "music/meadow.mid", "music/caves.mid"};
    for (const BackdropArt art :
         {BackdropArt::kMountains, BackdropArt::kHills, BackdropArt::kClouds, BackdropArt::kPlanet})
        files.insert(backdropArtFile(art));
    for (const auto &[file, level] : levels) {
        files.insert("levels/" + file);
        Level back;
        CHECK(!parseLevel(writeLevel(level), back, builtinTiles().count()));
    }
    for (const Problem &problem :
         checkGame(sampleProject(""), levels, [&](const std::string &file) { return files.count(file) > 0; }))
        reluva::test::fail("the sample: " + problem.line());
    for (const char *tune : {"title", "map", "meadow", "caves"}) {
        std::string error;
        const std::vector<uint8_t> midi = writeMidi(sampleTune(tune), &error);
        CHECK(error.empty() && midi.size() > 100);
        CHECK(midi.size() > 4 && midi[0] == 'M' && midi[1] == 'T' && midi[2] == 'h' && midi[3] == 'd');
    }
    Tune bad;
    bad.parts.push_back({0, 0, 100, "Q9.4"});
    std::string error;
    writeMidi(bad, &error);
    CHECK(!error.empty());
}

// A tune plays on the instruments the player chose, made once it's heard; without any, on the FM synthesizer. The
// sound and music volumes are the mixer's.
void testMusicInstruments(const std::filesystem::path &tmp) {
    std::string error;
    std::filesystem::create_directories(tmp / kMusicFolder);
    const std::vector<uint8_t> midi = writeMidi(sampleTune("meadow"), &error);
    CHECK(error.empty() && writeFile(tmp / kMusicFolder / "meadow.mid", midi));
    const auto heard = [&](const audio::MidiPlayer::MakeSynth &instruments) {
        audio::Mixer mixer(22050);
        SoundPlayer sounds(&mixer, tmp, instruments);
        sounds.music("meadow.mid");
        std::vector<int16_t> out(size_t(2 * 4096));
        mixer.mix(out.data(), 4096);
        return std::any_of(out.begin(), out.end(), [](int16_t v) { return v != 0; });
    };
    int made = 0;
    CHECK(heard([&](int rate) -> std::unique_ptr<audio::MidiSynth> {
        ++made;
        return std::make_unique<audio::FMSynth>(rate);
    }));
    CHECK(made == 1);
    CHECK(heard({}));

    // The volumes are the mixer's for effects and music; another player on the same mixer, as the editor after the
    // game, starts them at full again.
    audio::Mixer mixer(22050);
    {
        SoundPlayer game(&mixer, tmp);
        game.setSoundVolume(25);
        game.setMusicVolume(0);
        CHECK(mixer.typeVolume(audio::SoundType::kEffects) == audio::kMaxVolume / 4);
        CHECK(mixer.typeVolume(audio::SoundType::kMusic) == 0);
        CHECK(mixer.typeVolume(audio::SoundType::kSpeech) == audio::kMaxVolume);
    }
    SoundPlayer editor(&mixer, tmp);
    CHECK(mixer.typeVolume(audio::SoundType::kEffects) == audio::kMaxVolume);
    CHECK(mixer.typeVolume(audio::SoundType::kMusic) == audio::kMaxVolume);
}

// checkLevel names what the game would play around.
void testCheckLevel() {
    Level level;
    level.create(10, 10);
    level.objects.push_back({"switch", 1, 1, 1, 1, {{"target", "nothing"}}});
    level.objects.push_back({"entrance", 2, 2, 1, 1, {{"level", "gone.lvl"}}});
    level.objects.push_back({"wobbler", 3, 3, 1, 1, {}});
    const auto problems = checkLevel(level, [](const std::string &) { return false; });
    // No start, a link to nothing, a map's object in a level, a missing level, an unknown type.
    CHECK(problems.size() >= 5);

    // Values a property can't have, and two goal items on one tile.
    Level values;
    values.create(10, 10);
    values.objects.push_back({"start", 1, 1, 1, 1, {}});
    values.objects.push_back({"exit", 2, 1, 1, 1, {}});
    values.objects.push_back({"points", 3, 1, 1, 1, {{"value", "-1000"}}});
    values.objects.push_back({"walker", 4, 1, 1, 1, {{"dir", "up"}, {"shots", "51"}}});
    values.objects.push_back({"ammo", 5, 1, 1, 1, {{"amount", "lots"}}});
    values.objects.push_back({"goal", 6, 1, 1, 1, {}});
    values.objects.push_back({"goal", 6, 1, 1, 1, {}});
    values.objects.push_back({"zapper", 7, 1, 1, 4, {{"on_ticks", "6000"}, {"on", "on"}}});
    const auto found = checkLevel(values, [](const std::string &) { return false; });
    CHECK(found.size() == 5);
    const auto says = [&](const std::string &text) {
        return std::any_of(found.begin(), found.end(),
                           [&](const Problem &p) { return p.text.find(text) != std::string::npos; });
    };
    CHECK(says("-1000") && says("up") && says("51") && says("lots") && says("6,1"));

    // What a switch, plate or holder can't work: a type that isn't switched, and a door switched back.
    Level targets;
    targets.create(20, 10);
    for (int x = 4; x < 9; ++x)
        targets.setTile(kFrontPlane, x, 1, 1); // for the door's and the bridge's areas to open
    targets.objects.push_back({"start", 1, 1, 1, 1, {}});
    targets.objects.push_back({"exit", 2, 1, 1, 1, {}});
    targets.objects.push_back({"key", 9, 1, 1, 1, {}}); // for the holder
    targets.objects.push_back({"walker", 3, 1, 1, 1, {{"id", "w1"}}});
    targets.objects.push_back({"door", 4, 1, 1, 3, {{"id", "d1"}}});
    targets.objects.push_back({"bridge", 5, 1, 4, 1, {{"id", "b1"}}});
    targets.objects.push_back({"switch", 10, 1, 1, 1, {{"target", "w1"}}});
    targets.objects.push_back({"holder", 11, 1, 1, 1, {{"target", "w1"}}});
    targets.objects.push_back({"switch", 12, 1, 1, 1, {{"target", "d1"}, {"ticks", "60"}}});
    targets.objects.push_back({"plate", 13, 1, 1, 1, {{"target", "d1"}}});
    targets.objects.push_back({"switch", 14, 1, 1, 1, {{"target", "d1"}}});
    targets.objects.push_back({"switch", 15, 1, 1, 1, {{"target", "b1"}, {"ticks", "60"}}});
    targets.objects.push_back({"plate", 16, 1, 1, 1, {{"target", "b1"}}});
    const auto wrong = checkLevel(targets, [](const std::string &) { return false; });
    CHECK(wrong.size() == 4);
    const auto lists = [&](const std::string &text) {
        return std::count_if(wrong.begin(), wrong.end(),
                             [&](const Problem &p) { return p.text.find(text) != std::string::npos; });
    };
    CHECK(lists("is a Walker, which it can't switch") == 2);
    CHECK(lists("The Switch at 12,1 opens its Door for good") == 1);
    CHECK(lists("The Floor Plate at 13,1 opens its Door for good") == 1);

    // An enemy needs no target; one it has must be something it can switch, and a door it opens is opened.
    Level arena;
    arena.create(20, 10);
    for (int y = 1; y < 4; ++y)
        arena.setTile(kFrontPlane, 8, y, 1);
    arena.objects.push_back({"start", 1, 1, 1, 1, {}});
    arena.objects.push_back({"exit", 2, 1, 1, 1, {}});
    arena.objects.push_back({"door", 8, 1, 1, 3, {{"id", "gate"}}});
    arena.objects.push_back({"walker", 3, 1, 1, 1, {{"target", "gate"}}});
    arena.objects.push_back({"charger", 4, 1, 1, 1, {{"target", "gate"}}});
    arena.objects.push_back({"flyer", 5, 1, 1, 1, {}});
    arena.objects.push_back({"hopper", 6, 1, 1, 1, {{"target", "coin"}}});
    arena.objects.push_back({"points", 7, 1, 1, 1, {{"id", "coin"}}});
    const auto fought = checkLevel(arena, [](const std::string &) { return false; });
    CHECK(fought.size() == 1);
    CHECK(fought.size() == 1 && fought[0].text == "The Hopper at 6,1's target is a Points, which it can't switch");
}

// A door or a holder that nothing in its level opens or fills, and an area with no front tiles to open.
void testCheckLocks() {
    Level level;
    level.create(30, 10);
    for (int x = 0; x < 12; ++x)
        level.setTile(kFrontPlane, x, 5, 1);
    level.objects.push_back({"start", 1, 4, 1, 1, {}});
    level.objects.push_back({"exit", 2, 3, 1, 2, {}});
    level.objects.push_back({"key", 1, 1, 1, 1, {{"color", "blue"}}});
    level.objects.push_back({"door", 3, 3, 1, 3, {{"color", "blue"}}});
    level.objects.push_back({"door", 4, 3, 1, 3, {{"color", "red"}}});
    level.objects.push_back({"door", 5, 3, 1, 3, {}});
    level.objects.push_back({"door", 6, 3, 1, 3, {{"color", "red"}, {"id", "d4"}}});
    level.objects.push_back({"switch", 7, 4, 1, 1, {{"target", "d4"}}});
    level.objects.push_back({"holder", 8, 4, 1, 1, {{"color", "green"}, {"target", "d4"}}});
    level.objects.push_back({"holder", 9, 4, 1, 1, {{"color", "blue"}, {"target", "d4"}}});
    level.objects.push_back({"door", 14, 0, 1, 3, {{"color", "blue"}}});
    level.objects.push_back({"bridge", 16, 1, 3, 1, {{"id", "b1"}}});
    level.objects.push_back({"switch", 20, 1, 1, 1, {{"target", "b1"}}});
    const auto found = checkLevel(level, [](const std::string &) { return true; });
    CHECK(found.size() == 5);
    const auto about = [&](int object, const std::string &text) {
        return std::any_of(found.begin(), found.end(), [&](const Problem &p) {
            return p.object == object && p.x == level.objects[size_t(object)].x &&
                   p.y == level.objects[size_t(object)].y && p.text.find(text) != std::string::npos;
        });
    };
    CHECK(about(4, "The Door at 4,3 takes a red key gem, but the level has none, and no switch"));
    CHECK(about(5, "The Door at 5,3 takes no key gem, and no switch, plate, holder or enemy opens it"));
    CHECK(about(8, "The Gem Holder at 8,4 takes a green key gem, but the level has none"));
    CHECK(about(10, "The Door at 14,0 has no front tiles in its area to open"));
    CHECK(about(11, "The Bridge at 16,1 has no front tiles in its area to switch"));
    // A gate's area on a map, the same.
    Level map;
    map.kind = LevelKind::kMap;
    map.create(10, 10);
    map.setTile(kFrontPlane, 4, 4, 1);
    map.objects.push_back({"start", 1, 1, 1, 1, {}});
    map.objects.push_back({"gate", 4, 4, 1, 1, {{"level", "one.lvl"}}});
    map.objects.push_back({"gate", 6, 4, 2, 1, {{"level", "one.lvl"}}});
    const auto gates = checkLevel(map, [](const std::string &) { return true; });
    CHECK(gates.size() == 1 && gates[0].object == 2 && gates[0].text.find("Gate at 6,4 has no front tiles") == 4);
    // A level's own problems are a level's, unnamed till checkGame names it; those without a place have none.
    Level bare;
    bare.create(5, 5);
    const auto none = checkLevel(bare, [](const std::string &) { return true; });
    CHECK(none.size() == 2);
    for (const Problem &p : none)
        CHECK(p.level.empty() && p.object == -1 && p.x == -1 && p.y == -1 && p.line() == p.text);
}

// What keeps a game from being played or finished as meant: files that aren't there, goals the levels haven't,
// nothing that wins it, a level leading nowhere, a map taken for a level.
void testCheckGame() {
    Level world;
    world.kind = LevelKind::kMap;
    world.create(20, 10);
    world.music = "gone.mid";
    world.setTile(kFrontPlane, 8, 3, 1);
    world.objects.push_back({"start", 1, 1, 1, 1, {}});
    world.objects.push_back({"entrance", 3, 3, 1, 1, {{"level", "one.lvl"}}});
    world.objects.push_back({"entrance", 5, 3, 1, 1, {{"level", "other.lvl"}}});
    world.objects.push_back({"gate", 8, 3, 1, 1, {{"level", "other.lvl"}}});
    Level one;
    one.create(10, 5);
    one.backdrops = {{"sky.png"}};
    one.objects.push_back({"start", 1, 1, 1, 1, {}});
    one.objects.push_back({"exit", 3, 0, 1, 2, {}});
    one.objects.push_back({"goal", 5, 1, 1, 1, {}});
    Level other = world;
    other.music.clear();
    other.objects.resize(1);
    std::vector<std::pair<std::string, Level>> levels = {{"world.lvl", world}, {"one.lvl", one}, {"other.lvl", other}};
    const std::set<std::string> files = {"levels/world.lvl", "levels/one.lvl", "levels/other.lvl", "music/map.mid"};
    const auto hasFile = [&](const std::string &file) { return files.count(file) > 0; };
    Project project;
    project.start = "world.lvl";
    project.titleMusic = "title.mid";
    project.mapMusic = "map.mid";
    const auto check = [&] { return checkGame(project, levels, hasFile); };
    const auto lines = [](const std::vector<Problem> &problems) {
        std::vector<std::string> out;
        for (const Problem &p : problems)
            out.push_back(p.line());
        return out;
    };
    auto found = check();
    CHECK((lines(found) == std::vector<std::string>{
                               "game.ini: the title music, title.mid, isn't in music/",
                               "world.lvl: Its music, gone.mid, isn't in music/",
                               "world.lvl: The Gate at 8,3 needs other.lvl, a world map, which can't be finished",
                               "one.lvl: Its backdrop, sky.png, isn't in the game's folder",
                               "Nothing wins the game: with a world map, a level finished goes back to it, so a level "
                               "needs Wins Game, or game.ini a goal_count",
                           }));
    // The gate's place, to go to; an entrance to a map is none, for it goes from map to map.
    CHECK(found.size() == 5 && found[2].object == 3 && found[2].x == 8 && found[2].y == 3);
    // A level that wins it, or goal items, and nothing is said of winning; more goal items than the levels have, and
    // that's said.
    levels[1].second.final = true;
    found = check();
    CHECK(found.size() == 4 && found.back().text.starts_with("Its backdrop"));
    levels[1].second.final = false;
    project.goalCount = 1;
    CHECK(check().size() == 4);
    project.goalCount = 2;
    found = check();
    CHECK(found.size() == 5 && found.back().line() == "game.ini: goal_count is 2, but the levels have 1 Goal Item, so "
                                                      "collecting them can't win the game");

    // Two maps, each with an entrance to the other and to a level of its own, one of them winning: nothing to say.
    Level east = world;
    east.music.clear();
    east.setTile(kFrontPlane, 8, 3, 0);
    east.objects = {{"start", 1, 1, 1, 1, {}},
                    {"entrance", 3, 3, 1, 1, {{"level", "west.lvl"}}},
                    {"entrance", 5, 3, 1, 1, {{"level", "near.lvl"}}}};
    Level west = east;
    west.objects[1].props["level"] = "east.lvl";
    west.objects[2].props["level"] = "far.lvl";
    Level near = one;
    near.backdrops.clear();
    Level far = near;
    far.final = true;
    const std::vector<std::pair<std::string, Level>> maps = {
        {"east.lvl", east}, {"west.lvl", west}, {"near.lvl", near}, {"far.lvl", far}};
    Project travel;
    travel.start = "east.lvl";
    const auto all = [](const std::string &file) { return file.starts_with("levels/"); };
    CHECK(checkGame(travel, maps, all).empty());

    // Without a map, each level the game reaches needs a next or to win it; one not reached isn't asked.
    Level a = one;
    a.backdrops.clear();
    a.next = "b.lvl";
    Level b = a;
    b.next.clear();
    Level c = b;
    std::vector<std::pair<std::string, Level>> chain = {{"a.lvl", a}, {"b.lvl", b}, {"c.lvl", c}};
    Project plain;
    plain.start = "a.lvl";
    found = checkGame(plain, chain, all);
    CHECK(found.size() == 1 && found[0].level == "b.lvl" && found[0].x == -1 &&
          found[0].text.starts_with("It has no Next Level and doesn't win the game"));
    // The start and a next named in another case than their files, as the game finds them: the same.
    plain.start = "A.lvl";
    chain[0].second.next = "B.LVL";
    found = checkGame(plain, chain, all);
    CHECK(found.size() == 1 && found[0].level == "b.lvl" &&
          found[0].text.starts_with("It has no Next Level and doesn't win the game"));
    travel.start = "EAST.lvl";
    CHECK(checkGame(travel, maps, all).empty());
    project.start = "World.lvl";
    project.goalCount = 0;
    found = checkGame(project, levels, [&](const std::string &file) { return files.count(text::toLower(file)) > 0; });
    CHECK(found.size() == 5 && found.back().text.starts_with("Nothing wins the game"));
    chain[1].second.final = true;
    CHECK(checkGame(plain, chain, all).empty());
    plain.start = "a.lvl";
    // A start that isn't there, and a level's own problems named with its file.
    plain.start = "none.lvl";
    chain[2].second.objects.clear();
    found = checkGame(plain, chain, [&](const std::string &file) { return file != "levels/none.lvl" && all(file); });
    CHECK((lines(found) == std::vector<std::string>{"game.ini: the start level, none.lvl, isn't in levels/",
                                                    "c.lvl: It has no Player Start", "c.lvl: It has no Exit Door"}));
}

// A game's folder checked as the editor and reluva-tool check it: its levels found whatever the case of .lvl, one
// that can't be read named, a level being edited checked in place of its file.
void testCheckGameFolder(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    std::filesystem::create_directories(dir / kLevelsFolder);
    Level level;
    level.create(10, 5);
    level.objects.push_back({"start", 1, 1, 1, 1, {}});
    level.next = "new.lvl";
    CHECK(!saveLevel(dir / kLevelsFolder / "One.LVL", level));
    CHECK(!writeText(dir / kLevelsFolder / "two.lvl", "[level]\nwidth=lots\n"));
    CHECK(!saveLevel(dir / kLevelsFolder / "Bad Name.lvl", level));
    CHECK(!writeText(dir / kLevelsFolder / "notes.txt", ""));
    Project project;
    project.start = "One.LVL";
    TileSet tiles;
    tiles.info.resize(kMaxTiles);
    int count = 0;
    auto found = checkGameFolder(dir, project, tiles, {}, nullptr, &count);
    const auto has = [&](const std::string &line) {
        return std::any_of(found.begin(), found.end(), [&](const Problem &p) { return p.line() == line; });
    };
    CHECK(count == 2);
    CHECK(has(badFileName("levels/Bad Name.lvl")));
    CHECK(std::any_of(found.begin(), found.end(), [](const Problem &p) {
        return p.level == "two.lvl" && p.text.starts_with("It can't be read: line 2:");
    }));
    CHECK(has("One.LVL: It has no Exit Door") && has("One.LVL: The next level, new.lvl, isn't in the game"));
    CHECK(!has("game.ini: the start level, One.LVL, isn't in levels/"));
    // A new level being edited, not yet saved, is in the game; the level on disk under its name isn't read.
    Level edited = level;
    edited.objects.push_back({"exit", 3, 0, 1, 2, {}});
    edited.next.clear();
    edited.final = true;
    found = checkGameFolder(dir, project, tiles, "new.lvl", &edited, &count);
    CHECK(count == 3);
    CHECK(!has("One.LVL: The next level, new.lvl, isn't in the game"));
    CHECK(std::none_of(found.begin(), found.end(), [](const Problem &p) { return p.level == "new.lvl"; }));
    found = checkGameFolder(dir, project, tiles, "One.LVL", &edited);
    CHECK(!has("One.LVL: It has no Exit Door"));
    // Opened by another case of its name, it's still in place of its file, once, by the file's name.
    Level twice = level;
    twice.next.clear();
    found = checkGameFolder(dir, project, tiles, "one.lvl", &twice, &count);
    CHECK(count == 2);
    CHECK(has("One.LVL: It has no Exit Door"));
    CHECK(std::count_if(found.begin(), found.end(), [](const Problem &p) { return p.text == "It has no Exit Door"; }) ==
          1);
    CHECK(checkGameFolder(tmp / "none", project, tiles).size() == 1);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.formats",
           {
               {"level round trip", [](const std::filesystem::path &) { testLevelRoundTrip(); }},
               {"level damaged", [](const std::filesystem::path &) { testLevelDamaged(); }},
               {"level resize", [](const std::filesystem::path &) { testLevelResize(); }},
               {"unused kept", [](const std::filesystem::path &) { testUnusedKept(); }},
               {"comments kept", [](const std::filesystem::path &tmp) { testCommentsKept(tmp); }},
               {"project", [](const std::filesystem::path &) { testProject(); }},
               {"project skills", [](const std::filesystem::path &) { testProjectSkills(); }},
               {"project view", [](const std::filesystem::path &) { testProjectView(); }},
               {"progress", [](const std::filesystem::path &) { testProgress(); }},
               {"preferences", [](const std::filesystem::path &tmp) { testPreferences(tmp); }},
               {"high scores", [](const std::filesystem::path &) { testHighScores(); }},
               {"best times", [](const std::filesystem::path &) { testBestTimes(); }},
               {"tile info", [](const std::filesystem::path &) { testTileInfo(); }},
               {"sprite frames", [](const std::filesystem::path &) { testSpriteFrames(); }},
               {"text file", [](const std::filesystem::path &) { testTextFile(); }},
               {"bad file names", [](const std::filesystem::path &tmp) { testBadFileNames(tmp); }},
               {"sample", [](const std::filesystem::path &) { testSample(); }},
               {"story", [](const std::filesystem::path &) { testStory(); }},
               {"story motion", [](const std::filesystem::path &) { testStoryMotion(); }},
               {"story scene", [](const std::filesystem::path &) { testStoryScene(); }},
               {"music instruments", [](const std::filesystem::path &tmp) { testMusicInstruments(tmp); }},
               {"check level", [](const std::filesystem::path &) { testCheckLevel(); }},
               {"check locks", [](const std::filesystem::path &) { testCheckLocks(); }},
               {"check game", [](const std::filesystem::path &) { testCheckGame(); }},
               {"check game folder", [](const std::filesystem::path &tmp) { testCheckGameFolder(tmp); }},
           });
