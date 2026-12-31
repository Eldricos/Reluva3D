// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: a game of several episodes, each its game.ini's
// [episode <id>] (docs/engines/platformer/formats/game-ini.md#episodes):
// read and written, the game as each plays it, their saves, demos, high
// scores' and times' files and the episodes finished, what Check says of
// each, the launcher's checks, and the editor's episodes.

#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/sample_game.h"
#include "engines/registry.h"

#if RELUVA_PLATFORMER_EDITOR
#include "tests/engines/platformer/unit/editing.h"
#endif

#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;

namespace {

bool has(const std::vector<std::string> &lines, const std::string &line) {
    return std::find(lines.begin(), lines.end(), line) != lines.end();
}

std::vector<std::string> lines(const std::vector<Problem> &problems) {
    std::vector<std::string> out;
    for (const Problem &problem : problems)
        out.push_back(problem.line());
    return out;
}

const char *const kTwoEpisodes = "[game]\nengine=platformer\ntitle=Trips\nstart=map.lvl\nlives=4\n"
                                 "\n[episode one]\ntitle=First Trip\n"
                                 "\n[episode two]\ntitle=Second Trip\nblurb=Up the cliffs.\npicture=cliffs.png\n"
                                 "levels=two\nneeds=one\nstart=hills.lvl\nstory=cliffs.txt\nending=cliffs-end.txt\n"
                                 "map_music=cliffs.mid\ngoal_name=feathers\nlives=7\nammo=0\ngoal_count=3\n"
                                 "abilities=\nweather=windy\n";

// Every key read, the rest kept, and written back the same; a game without them has no word of them.
void testFormat() {
    Project p;
    CHECK(!parseProject(kTwoEpisodes, p));
    CHECK(p.episodes.size() == 2);
    const Episode &one = p.episodes[0];
    CHECK(one.id == "one" && one.title == "First Trip" && one.levels.empty() && one.start.empty() && one.lives < 0 &&
          one.abilities < 0);
    const Episode &two = p.episodes[1];
    CHECK(two.id == "two" && two.blurb == "Up the cliffs." && two.picture == "cliffs.png" && two.levels == "two" &&
          two.needs == "one" && two.start == "hills.lvl" && two.story == "cliffs.txt" &&
          two.ending == "cliffs-end.txt" && two.mapMusic == "cliffs.mid" && two.goalName == "feathers");
    CHECK(two.lives == 7 && two.ammo == 0 && two.goalCount == 3 && two.abilities == 0);
    CHECK(two.unused == std::vector<std::string>{"weather=windy"});
    Project back;
    CHECK(!parseProject(writeProject(p), back) && back == p);
    CHECK(writeProject(p).find("\n[episode two]\ntitle=Second Trip\nblurb=Up the cliffs.\n") != std::string::npos);
    CHECK(writeProject(Project()).find("episode") == std::string::npos);
    Episode bare;
    bare.id = "bare";
    CHECK(one.shownName() == "First Trip" && bare.shownName() == "bare");

    // Refused, with the line at fault.
    const std::string game = "[game]\nengine=platformer\n";
    for (const char *bad : {"[episode a b]\n", "[episode one]\n[episode ONE]\n", "[episode x]\nlevels=a/b\n",
                            "[episode x]\nlives=100\n", "[episode x]\nneeds=no way\n", "[episode x]\nabilities=fly\n",
                            "[episode x]\nstart=../a.lvl\n", "[episode x]\ngoal_count=-1\n"}) {
        Project refused;
        const Error e = parseProject(game + bad, refused);
        CHECK(e && e.message.find("line ") != std::string::npos);
        if (!e)
            test::fail(std::string("read as an episode: ") + bad);
    }
    std::string many = game;
    for (int i = 0; i <= kMaxEpisodes; ++i)
        many += "[episode e" + std::to_string(i) + "]\n";
    Project tooMany;
    CHECK(parseProject(many, tooMany));
}

// The game as each episode plays it, where its levels are, and which a save names.
void testEpisodeProject() {
    Project p;
    CHECK(!parseProject(kTwoEpisodes, p));
    const Project first = episodeProject(p, 0);
    CHECK(first.start == "map.lvl" && first.lives == 4 && first.abilities == kAllAbilities &&
          first.goalName == "goal items");
    const Project second = episodeProject(p, 1);
    CHECK(second.start == "hills.lvl" && second.lives == 7 && second.ammo == 0 && second.goalCount == 3 &&
          second.goalName == "feathers" && second.mapMusic == "cliffs.mid" && second.abilities == 0);
    CHECK(episodeProject(p, -1) == p && episodeProject(p, 5) == p);
    CHECK(levelsFolder(p, 0) == "levels" && levelsFolder(p, 1) == "levels/two" && levelsFolder(p, -1) == "levels");
    CHECK(episodeIndex(p, "two") == 1 && episodeIndex(p, "three") == -1);
    CHECK(episodeOf(p, "") == 0 && episodeOf(p, "two") == 1 && episodeOf(p, "three") == kNoEpisode);
    CHECK(episodeOf(Project(), "") == -1 && episodeOf(Project(), "one") == kNoEpisode);

    // An episode that can never be played.
    Project locked;
    CHECK(!parseProject("[game]\nengine=platformer\n[episode a]\nneeds=a\n[episode b]\nneeds=nowhere\n"
                        "[episode c]\nneeds=d\n[episode d]\nneeds=c\n[episode e]\nneeds=c\n",
                        locked));
    const std::vector<std::string> problems = episodeProblems(locked);
    CHECK(has(problems, "The episode a needs itself finished first, so it can never be played"));
    CHECK(has(problems, "The episode b needs nowhere, which isn't one of the game's episodes, so it can never be "
                        "played"));
    CHECK(has(problems, "The episode c needs episodes that need each other, so it can never be played"));
    CHECK(has(problems, "The episode d needs episodes that need each other, so it can never be played"));
    CHECK(has(problems, "The episode e needs episodes that need each other, so it can never be played"));
    CHECK(problems.size() == 5);
    CHECK(episodeProblems(p).empty());
    // Alone, needing even itself or one the game hasn't, it's played: its needs does nothing.
    for (const char *needs : {"a", "nowhere"}) {
        Project alone;
        CHECK(!parseProject(std::string("[game]\nengine=platformer\n[episode a]\nneeds=") + needs + "\n", alone));
        const std::vector<std::string> said = episodeProblems(alone);
        CHECK(said.size() == 1 && has(said, std::string("The episode a needs ") + needs +
                                                ", which does nothing in a game of one episode: New Game starts it "
                                                "at once"));
    }
}

// A save says its episode only in a game of them; the episodes finished and the files kept for each.
void testSaves() {
    Progress p;
    p.level = "a.lvl";
    CHECK(writeProgress(p).find("episode") == std::string::npos);
    Progress back;
    CHECK(!parseProgress(writeProgress(p), back) && back.episode.empty());
    p.episode = "two";
    CHECK(writeProgress(p).find("\nepisode=two\n") != std::string::npos);
    CHECK(!parseProgress(writeProgress(p), back) && back == p);
    CHECK(parseProgress("[saved game]\nlevel=a.lvl\nepisode=no way\n", back));

    // Said first in the summary, the place giving way to it.
    p.place = "Cave Mouth";
    CHECK(progressSummary(p, 0, Words::english(), "Second Trip") == "Second Trip, Cave Mouth, Normal, score 0");
    CHECK(progressSummary(p, 36, Words::english(), "Second Trip") == "Second Trip, Cav..., Normal, score 0");
    CHECK(progressSummary(p) == "Cave Mouth, Normal, score 0");

    CHECK(episodeFile("s", "scores", "") == std::filesystem::path("s") / "scores.txt");
    CHECK(episodeFile("s", "times", "two") == std::filesystem::path("s") / "times-two.txt");
    const std::set<std::string> finished = {"one", "two"};
    CHECK(parseFinished(writeFinished(finished)) == finished);
    CHECK(parseFinished("[finished]\none\nnot one\n\n[other]\nthree\n") == std::set<std::string>{"one"});
    CHECK(parseFinished("").empty());
    // A line it can't read is left out, not the rest with it.
    CHECK(parseFinished("stray\n[finished]\none\n[bad\ntwo\n[finished]\nthree\n") ==
          std::set<std::string>({"one", "three"}));
    CHECK(parseFinished("\xEF\xBB\xBF[finished]\none\n") == std::set<std::string>{"one"});

    Demo d;
    d.level = "a.lvl";
    d.ticks = {1, 2};
    CHECK(writeDemo(d).find("episode") == std::string::npos);
    d.episode = "two";
    Demo demo;
    CHECK(!parseDemo(writeDemo(d), demo) && demo == d);
    CHECK(parseDemo("[demo]\nlevel=a.lvl\nepisode=a b\n[presses]\n1 -\n", demo));
}

// A level 20 x 8, a floor along its foot, with its start; with `exit`, an exit that wins.
Level level(bool exit) {
    Level l;
    l.create(20, 8);
    l.name = "Level";
    for (int x = 0; x < l.width; ++x)
        l.setTile(kFrontPlane, x, 7, tile::kGrass);
    l.objects.push_back({"start", 2, 6, 1, 1, {}});
    if (exit) {
        l.objects.push_back({"exit", 10, 5, 1, 2, {}});
        l.final = true;
    }
    return l;
}

// Check reads each episode's folder with its settings: what's of one episode names it; what all say alike is the
// game's, said once; then the episodes' own files.
void testCheck(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    std::filesystem::create_directories(dir / kLevelsFolder / "two");
    CHECK(!writeText(dir / kProjectFile, "[game]\nengine=platformer\nstart=a.lvl\ntitle_music=gone.mid\n"
                                         "[episode one]\n[episode two]\nlevels=two\nneeds=one\npicture=gone.png\n"
                                         "goal_count=5\n[episode three]\nlevels=three\nstory=gone.txt\n"));
    CHECK(!saveLevel(dir / kLevelsFolder / "a.lvl", level(true)));
    CHECK(!saveLevel(dir / kLevelsFolder / "two" / "a.lvl", level(false)));
    CHECK(!saveLevel(dir / kLevelsFolder / "two" / "Bad Name.lvl", level(true)));
    Project project;
    CHECK(!loadProject(dir, project));
    int count = 0;
    const std::vector<Problem> problems = checkGameFolder(dir, project, builtinTiles(), {}, nullptr, &count);
    const std::vector<std::string> found = lines(problems);
    CHECK(has(found, "levels/two/Bad Name.lvl can't be used: up to 64 letters, digits, -, _ and dots, no dot first "
                     "or two together"));
    CHECK(has(found, "game.ini: the title music, gone.mid, isn't in music/"));
    CHECK(has(found, "episode two, a.lvl: It has no Exit Door"));
    CHECK(has(found, "episode two, game.ini: goal_count is 5, but the levels have 0 Goal Items, so collecting them "
                     "can't win the game"));
    CHECK(has(found, "episode three, game.ini: the start level, a.lvl, isn't in levels/three/"));
    CHECK(has(found, "episode two, game.ini: the episode two's picture, gone.png, isn't in the game's folder"));
    CHECK(has(found, "episode three, game.ini: the episode three's folder, levels/three/, isn't there"));
    CHECK(has(found, "episode three, game.ini: the episode three's story, gone.txt, isn't in the game's folder"));
    // The game's music said once, not once an episode; the first's level is fine.
    CHECK(std::count_if(found.begin(), found.end(),
                        [](const std::string &l) { return l.find("gone.mid") != std::string::npos; }) == 1);
    CHECK(std::none_of(found.begin(), found.end(), [](const std::string &l) { return l.starts_with("episode one"); }));
    const auto noExit = std::find_if(problems.begin(), problems.end(),
                                     [](const Problem &p) { return p.text == "It has no Exit Door"; });
    CHECK(noExit != problems.end() && noExit->episode == "two" && noExit->level == "a.lvl");
    CHECK(count == 2);

    // The open level in place of its file, in its own episode's folder alone.
    const Level open = level(true);
    const std::vector<std::string> edited =
        lines(checkGameFolder(dir, project, builtinTiles(), "a.lvl", &open, nullptr, 1));
    CHECK(!has(edited, "episode two, a.lvl: It has no Exit Door"));

    // Two episodes of one folder have its levels' problems said once, of the first.
    Project shared;
    CHECK(!parseProject("[game]\nengine=platformer\nstart=a.lvl\n[episode x]\nlevels=two\n[episode y]\nlevels=two\n",
                        shared));
    const std::vector<std::string> both = lines(checkGameFolder(dir, shared, builtinTiles()));
    CHECK(has(both, "episode x, a.lvl: It has no Exit Door") && !has(both, "episode y, a.lvl: It has no Exit Door"));

    // A game of one episode is checked as ever: no word of episodes.
    CHECK(!writeText(dir / kProjectFile, "[game]\nengine=platformer\nstart=a.lvl\n"));
    CHECK(!loadProject(dir, project));
    for (const std::string &line : lines(checkGameFolder(dir, project, builtinTiles())))
        CHECK(line.find("episode") == std::string::npos);

    // reluva-tool's new game of episodes has nothing wrong with it.
    const std::filesystem::path made = tmp / "made";
    CHECK(!writeNewGame(made, "Three Trips", true, 3));
    CHECK(!loadProject(made, project));
    CHECK(project.episodes.size() == 3 && project.episodes[2].needs == "episode2" &&
          levelsFolder(project, 1) == "levels/episode2");
    CHECK(lines(checkGameFolder(made, project, builtinTiles())).empty());
}

// The launcher needs each episode's first level to play it.
void testVerify(const std::filesystem::path &tmp) {
    const MetaEngine &engine = *findEngine("platformer");
    const std::filesystem::path dir = tmp / "game";
    CHECK(!writeNewGame(dir, "Trips", true, 2));
    CHECK(!engine.verifyGameFiles("platformer", dir));
    CHECK(engine.detect(dir).size() == 1);
    std::filesystem::remove(dir / kLevelsFolder / "episode2" / "level1.lvl");
    const Error e = engine.verifyGameFiles("platformer", dir);
    CHECK(e && e.message == "its first level, level1.lvl, isn't in levels/episode2/");
}

#if RELUVA_PLATFORMER_EDITOR
using editing::Editing;

// The editor's toolbar's Check, the panel's rows, and the first problem listed.
constexpr int kCheckButtonX = 509;
constexpr int kToolbarY = 10;
constexpr int kPanelRowX = 520;
constexpr int kFirstProblemY = 46;

// The editor works on one episode's folder at a time: switched, made and deleted; Check opens another's level in it.
void testEditor(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.episode() == -1);
    // A game of one becomes the first of two, its levels where they were.
    CHECK(!ed.newEpisode("no way"));
    CHECK(ed.newEpisode("hills"));
    CHECK(ed.episode() == 1 && ed.file() == "level1.lvl" && ed.project().episodes.size() == 2);
    CHECK(std::filesystem::exists(e.target.path / kLevelsFolder / "hills" / "level1.lvl"));
    Project saved;
    CHECK(!loadProject(e.target.path, saved));
    CHECK(saved.episodes.size() == 2 && saved.episodes[0].id == "episode1" && saved.episodes[0].levels.empty() &&
          saved.episodes[1].id == "hills" && saved.episodes[1].levels == "hills" &&
          saved.episodes[1].title == "Episode 2");
    CHECK(!ed.newEpisode("HILLS"));
    // Its levels alone listed, and made, in its folder.
    CHECK(ed.newLevel("peak", LevelKind::kLevel));
    CHECK(std::filesystem::exists(e.target.path / kLevelsFolder / "hills" / "peak.lvl"));
    CHECK(ed.levelFiles() == std::vector<std::string>({"level1.lvl", "peak.lvl"}));
    // Renamed, its start follows; the first episode's, of the game's own folder, doesn't.
    CHECK(ed.renameLevel("level1.lvl", "foot"));
    CHECK(!loadProject(e.target.path, saved));
    CHECK(saved.episodes[1].start == "foot.lvl" && saved.start == "level1.lvl" && saved.episodes[0].start.empty());
    CHECK(std::filesystem::exists(e.target.path / kLevelsFolder / "level1.lvl"));
    CHECK(!ed.deleteLevel("foot.lvl"));
    CHECK(ed.status() == "The first level can't be deleted: game.ini starts the episode in it");

    // Back to the first: the game's own levels.
    CHECK(ed.openEpisode(0));
    CHECK(ed.episode() == 0 && ed.file() == "level1.lvl" && ed.levelFiles() == std::vector<std::string>{"level1.lvl"});
    // Check names the other's levels, after this one's, and opens one there.
    CHECK(!saveLevel(e.target.path / kLevelsFolder / "hills" / "peak.lvl", level(false)));
    CHECK(ed.step());
    e.sys.click(kCheckButtonX, kToolbarY);
    CHECK(ed.step());
    const std::vector<Problem> problems = ed.problems();
    CHECK(std::any_of(problems.begin(), problems.end(), [](const Problem &p) {
        return p.episode == "hills" && p.level == "peak.lvl" && p.text == "It has no Exit Door";
    }));
    CHECK(!problems.empty() && problems.front().episode == "hills");
    e.sys.click(kPanelRowX, kFirstProblemY);
    CHECK(ed.step());
    CHECK(!problems.empty() && ed.episode() == 1 && ed.file() == problems.front().level);
    // Delete takes it out of game.ini, its files left.
    CHECK(ed.deleteEpisode(1));
    CHECK(!loadProject(e.target.path, saved));
    CHECK(saved.episodes.size() == 1 && ed.episode() == 0);
    CHECK(std::filesystem::exists(e.target.path / kLevelsFolder / "hills" / "peak.lvl"));

    // The first taken out, what names no episode stays its: a saved game from before there were episodes, and the
    // plain tables it read, aren't the next one's.
    std::filesystem::create_directories(e.target.savePath / "saves");
    Progress old;
    old.level = "level1.lvl";
    CHECK(!writeText(saveFile(e.target.savePath, 1), writeProgress(old)));
    CHECK(!writeText(e.target.savePath / "scores.txt", writeHighScores({{"Ann", 900, 0}})));
    CHECK(ed.newEpisode("cliffs") && ed.deleteEpisode(0));
    CHECK(!loadProject(e.target.path, saved));
    CHECK(saved.episodes.size() == 1 && saved.episodes[0].id == "cliffs");
    std::string text;
    Progress back;
    CHECK(readText(saveFile(e.target.savePath, 1), text) && !parseProgress(text, back) && back.episode == "episode1");
    CHECK(!std::filesystem::exists(e.target.savePath / "scores.txt") &&
          std::filesystem::exists(e.target.savePath / "scores-episode1.txt"));
}

// Episodes sharing a folder: none's first level deleted from it, by whichever is edited; a new episode whose id
// names another's folder, in any case, given a folder of its own.
void testSharedFolder(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    CHECK(!writeNewGame(dir, "Shared", true));
    Project p;
    CHECK(!loadProject(dir, p));
    p.start = "level1.lvl";
    p.episodes.resize(4);
    for (const auto &[i, id, levels, start] : {std::tuple{0, "one", "", "own.lvl"},
                                               {1, "two", "hills", "foot.lvl"},
                                               {2, "three", "Hills", "top.lvl"},
                                               {3, "four", "", ""}}) {
        p.episodes[size_t(i)].id = id;
        p.episodes[size_t(i)].levels = levels;
        p.episodes[size_t(i)].start = start;
    }
    CHECK(!writeText(dir / kProjectFile, writeProject(p)));
    std::filesystem::create_directories(dir / kLevelsFolder / "hills");
    for (const char *file : {"own.lvl", "level1.lvl", "spare.lvl"})
        CHECK(!saveLevel(dir / kLevelsFolder / file, level(true)));
    for (const char *file : {"foot.lvl", "top.lvl", "other.lvl"})
        CHECK(!saveLevel(dir / kLevelsFolder / "hills" / file, level(true)));

    Editing e(tmp, true);
    Editor &ed = e.ed();
    CHECK(ed.episode() == 0 && ed.file() == "own.lvl");
    // The game's own start, the first level of an episode of levels/ without its own.
    CHECK(!ed.deleteLevel("level1.lvl"));
    CHECK(ed.status() == "level1.lvl can't be deleted: it's the first level of the episode four, whose levels are "
                         "in this folder too");
    CHECK(!ed.deleteLevel("own.lvl"));
    CHECK(ed.status() == "The first level can't be deleted: game.ini starts the episode in it");
    CHECK(ed.deleteLevel("spare.lvl"));
    // levels=Hills is levels/hills/ too.
    CHECK(ed.openEpisode(1));
    CHECK(!ed.deleteLevel("TOP.lvl"));
    CHECK(ed.status() == "TOP.lvl can't be deleted: it's the first level of the episode three, whose levels are in "
                         "this folder too");
    CHECK(std::filesystem::exists(dir / kLevelsFolder / "hills" / "top.lvl"));
    CHECK(ed.openEpisode(2));
    CHECK(!ed.deleteLevel("foot.lvl") && ed.deleteLevel("other.lvl"));

    // An id that is another's folder's name in another case: a folder of its own, by a number not taken, nor there.
    std::filesystem::create_directories(dir / kLevelsFolder / "hills-2");
    CHECK(ed.newEpisode("HILLS"));
    CHECK(ed.project().episodes.back().levels == "HILLS-3");
    CHECK(ed.status() == "Made the episode HILLS, its levels in levels/HILLS-3/, as levels/HILLS/ is the episode "
                         "two's; game.ini saved");
    CHECK(std::filesystem::exists(dir / kLevelsFolder / "HILLS-3" / "level1.lvl"));
    // A folder no episode's, there already, is used as it is, and said to be.
    std::filesystem::create_directories(dir / kLevelsFolder / "dale");
    CHECK(!saveLevel(dir / kLevelsFolder / "dale" / "level1.lvl", level(false)));
    CHECK(ed.newEpisode("Dale") && ed.project().episodes.back().levels == "Dale");
    CHECK(ed.status() == "Made the episode Dale, its levels those already in levels/Dale/; game.ini saved");
}
#endif

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.episodes",
           {
               {"format", [](const std::filesystem::path &) { testFormat(); }},
               {"episode project", [](const std::filesystem::path &) { testEpisodeProject(); }},
               {"saves", [](const std::filesystem::path &) { testSaves(); }},
               {"check", [](const std::filesystem::path &tmp) { testCheck(tmp); }},
               {"verify", [](const std::filesystem::path &tmp) { testVerify(tmp); }},
#if RELUVA_PLATFORMER_EDITOR
               {"editor", [](const std::filesystem::path &tmp) { testEditor(tmp); }},
               {"shared folder", [](const std::filesystem::path &tmp) { testSharedFolder(tmp); }},
#endif
           });
