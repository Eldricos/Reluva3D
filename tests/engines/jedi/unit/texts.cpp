// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's text files: levels, what stands in them and what they
// do, models and paths, and the game's lists.

#include "engines/jedi/formats/level.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/formats/model.h"
#include "engines/jedi/formats/objects.h"
#include "engines/jedi/formats/text.h"
#include "tests/engines/jedi/fixtures.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <string>
#include <string_view>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

/** Whether `parse` takes the text; if not, why, in `why`. */
template<typename Out>
bool reads(Error (*parse)(const Bytes &, Out &), std::string_view text, Out &out, std::string *why = nullptr) {
    const Error err = parse(bytesOf(text), out);
    if (why)
        *why = err.message;
    return !err;
}

/** `text` with the first `from` in it changed to `to`. */
std::string with(std::string text, std::string_view from, std::string_view to) {
    const size_t at = text.find(from);
    CHECK(at != std::string::npos);
    return at == std::string::npos ? text : text.replace(at, from.size(), to);
}

/** Checks that the text is refused without any one of its lines, where every line is needed. */
template<typename Out>
void checkEveryLine(Error (*parse)(const Bytes &, Out &), const std::string &text) {
    Out out;
    CHECK(reads(parse, text, out));
    for (size_t at = 0; at < text.size();) {
        const size_t end = text.find('\n', at) + 1;
        const std::string without = text.substr(0, at) + text.substr(end);
        if (reads(parse, without, out))
            fail("read without the line \"" + text.substr(at, end - at - 1) + "\"");
        at = end;
    }
}

template<typename Out>
void checkDamaged(Error (*parse)(const Bytes &, Out &), const std::string &text) {
    Out out;
    eachDamaged(bytesOf(text), 500, [&](const Bytes &data) { (void)parse(data, out); });
}

void testLines(const std::filesystem::path &) {
    const Bytes text = bytesOf("# note\r\n\r\n one # two\r\n\t# note\n/two\nthree");
    TextLines lines(text, Comments::kHash);
    CHECK(lines.text().empty());
    CHECK(lines.next() && lines.text() == " one # two");
    CHECK(lines.fail("why").message == "line 3: why");
    CHECK(lines.next() && lines.text() == "/two");
    CHECK(lines.next() && lines.text() == "three");
    CHECK(!lines.next() && lines.text().empty() && !lines.next());
    CHECK(lines.fail("why").message == "at its end: why");

    // As in C, but that a comment between /* and */ takes whole lines.
    TextLines c(bytesOf("a // b\n// c\nd /* e */ f\ng /* h\ni\nj */ k\n#l\n\x1am"), Comments::kC);
    CHECK(c.next() && c.text() == "A ");
    CHECK(c.next() && c.text() == "#L");
    CHECK(!c.next());

    TextLines all(bytesOf("# a\n\n // b"), Comments::kNone);
    CHECK(all.next() && all.text() == "# a" && all.next() && all.text() == " // b" && !all.next());
    CHECK(words(" a\tbc  d ") == std::vector<std::string>({"a", "bc", "d"}));
}

void testScan(const std::filesystem::path &) {
    int n = 0;
    float f = 0;
    std::string word;
    CHECK(LineScan("WALL LEFT:  12 x").is("WALL").is("LEFT:").number(n).ok() && n == 12);
    CHECK(LineScan("LEV2.1").is("LEV").number(n).is(".").number(n).ok() && n == 1);
    CHECK(!LineScan("wall").is("WALL").ok());
    LineScan scan("one two");
    CHECK(!scan.word(word).number(n).word(word).ok() && scan.read() == 1 && word == "one" && n == 1);
    CHECK(LineScan("-.5").number(f).ok() && f == -0.5f && !LineScan("-.").number(f).ok());
    CHECK(!LineScan("99999999999").number(n).ok());

    // Cut off at 16 bits of fraction, not rounded.
    Fixed fixed = 0;
    CHECK(LineScan("1.5").fixed(fixed).ok() && fixed == 0x18000);
    CHECK(LineScan("0.99999").fixed(fixed).ok() && fixed == 0xffff);
    CHECK(LineScan("-0.99999").fixed(fixed).ok() && fixed == -0xffff);
    CHECK(LineScan("99999").fixed(fixed).ok() && fixed == INT32_MAX);

    char a = 0;
    char b = 0;
    CHECK(LineScan("A 7 B").character(a).number(n).blanks().character(b).ok() && a == 'A' && n == 7 && b == 'B');
}

const std::string kLevel = "LEV 2.1\n"
                           "LEVELNAME made-up\n"
                           "PALETTE MADEUP.PAL\n"
                           "PARALLAX 1024.0000 512.5000\n"
                           "TEXTURES 2\n"
                           "TEXTURE: WALL.BM\n"
                           "TEXTURE: <NoTexture>\n"
                           "NUMSECTORS 2\n"
                           "SECTOR 0\n"
                           "NAME door\n"
                           "AMBIENT 31\n"
                           "FLOOR TEXTURE 0 1.00 -2.00 0\n"
                           "FLOOR ALTITUDE -8.00\n"
                           "CEILING TEXTURE 1 0.00 0.00 0\n"
                           "CEILING ALTITUDE -24.50\n"
                           "SECOND ALTITUDE 0.00\n"
                           "FLAGS 524289 0 4\n"
                           "LAYER -1\n"
                           "VERTICES 3\n"
                           "X: 0.00 Z: 0.00\n"
                           "X: 0.00 Z: 8.00\n"
                           "X: 8.00 Z: 0.00\n"
                           "WALLS 3\n"
                           "WALL LEFT: 0 RIGHT: 1 MID: 0 0.50 0.00 0 TOP: -1 0.00 0.00 0 BOT: -1 0.00 0.00 0 "
                           "SIGN: 0 1.00 2.00 ADJOIN: 1 MIRROR: 0 WALK: 1 FLAGS: 1 2 3 LIGHT: -4\n"
                           "WALL LEFT: 1 RIGHT: 2 MID: 0 0.00 0.00 0 TOP: 0 0.00 0.00 0 BOT: 0 0.00 0.00 0 "
                           "SIGN: -1 0.00 0.00 ADJOIN: -1 MIRROR: -1 WALK: -1 FLAGS: 0 0 0 LIGHT: 0\n"
                           "WALL LEFT: 2 RIGHT: 0 MID: 0 0.00 0.00 0 TOP: 0 0.00 0.00 0 BOT: 0 0.00 0.00 0 "
                           "SIGN: -1 0.00 0.00 ADJOIN: -1 MIRROR: -1 WALK: -1 FLAGS: 0 0 0 LIGHT: 0\n"
                           "SECTOR 1\n"
                           "NAME\n"
                           "AMBIENT 0\n"
                           "FLOOR TEXTURE 0 0.00 0.00 0\n"
                           "FLOOR ALTITUDE 0.00\n"
                           "CEILING TEXTURE 0 0.00 0.00 0\n"
                           "CEILING ALTITUDE -8.00\n"
                           "SECOND ALTITUDE 0.00\n"
                           "FLAGS 0 0 0\n"
                           "LAYER 0\n"
                           "VERTICES 2\n"
                           "X: 0.00 Z: 8.00\n"
                           "X: 0.00 Z: 0.00\n"
                           "WALLS 1\n"
                           "WALL LEFT: 0 RIGHT: 1 MID: 0 0.00 0.00 0 TOP: 0 0.00 0.00 0 BOT: 0 0.00 0.00 0 "
                           "SIGN: -1 0.00 0.00 ADJOIN: 0 MIRROR: 0 WALK: 0 FLAGS: 0 0 0 LIGHT: 0\n";

void testLevel(const std::filesystem::path &) {
    Level level;
    std::string why;
    CHECK(reads(parseLevel, kLevel, level, &why));
    CHECK(level.name == "made-up" && level.palette == "MADEUP.PAL" && level.music.empty());
    CHECK(level.parallaxX == 1024 << 16 && level.parallaxY == (512 << 16) + 0x8000);
    CHECK(level.textures == std::vector<std::string>({"WALL.BM", ""}));
    CHECK(level.sectors.size() == 2 && level.sectors[0].walls.size() == 3 && level.sectors[1].walls.size() == 1);
    if (level.sectors.size() != 2 || level.sectors[0].walls.size() != 3)
        return;
    const Level::Sector &s = level.sectors[0];
    CHECK(s.name == "door" && s.light == 31 && s.layer == -1 && level.sectors[1].name.empty());
    CHECK((s.flags[0] & Level::kSectorSecret) != 0 && (s.flags[0] & Level::kSectorSky) != 0 && s.flags[2] == 4);
    CHECK(s.floorHeight == -(8 << 16) && s.ceilingHeight == -(24 << 16) - 0x8000);
    CHECK(s.floor.texture == 0 && s.floor.x == 1 << 16 && s.floor.y == -(2 << 16) && s.ceiling.texture == 1);
    const Level::Wall &wall = s.walls[0];
    CHECK(wall.left == 0 && wall.right == 1 && wall.adjoin == 1 && wall.mirror == 0 && wall.light == -4);
    CHECK(wall.middle.x == 0x8000 && wall.top.texture == -1 && wall.sign.texture == 0 && wall.sign.y == 2 << 16);
    CHECK(wall.flags[0] == 1 && wall.flags[1] == 2 && wall.flags[2] == 3);

    // MUSIC comes after PALETTE, where it's given.
    CHECK(reads(parseLevel, with(kLevel, "PARALLAX", "MUSIC tune.GMD\nPARALLAX"), level) && level.music == "tune.GMD");
    // The count of textures is only the most there may be.
    CHECK(reads(parseLevel, with(kLevel, "TEXTURES 2", "TEXTURES 3"), level) && level.textures.size() == 2);
    CHECK(!reads(parseLevel, with(kLevel, "TEXTURES 2", "TEXTURES 1"), level));
}

void testBadLevel(const std::filesystem::path &) {
    Level level;
    std::string why;
    CHECK(!reads(parseLevel, with(kLevel, "LEV 2.1", "LEV 1.9"), level, &why) && why == "line 1: not LEV 2.1");
    CHECK(!reads(parseLevel, with(kLevel, "RIGHT: 1", "RIGHT: 3"), level, &why));
    CHECK(why == "line 24: the wall ends at a vertex that isn't there");
    CHECK(!reads(parseLevel, with(kLevel, "ADJOIN: 1", "ADJOIN: 2"), level, &why));
    CHECK(why == "sector 0's wall 0 opens on a wall that isn't there");
    CHECK(!reads(parseLevel, with(kLevel, "MIRROR: 0", "MIRROR: 1"), level));
    CHECK(!reads(parseLevel, with(kLevel, "FLOOR TEXTURE 0", "FLOOR TEXTURE 2"), level, &why));
    CHECK(why == "sector 0 has a texture that isn't there");
    checkEveryLine(parseLevel,
                   with(with(kLevel, "TEXTURE: <NoTexture>\n", ""), "CEILING TEXTURE 1", "CEILING TEXTURE 0"));
    checkDamaged(parseLevel, kLevel);
}

const std::string kObjects = "/* made up */\n"
                             "O 1.1\n"
                             "LEVELNAME made-up\n"
                             "PODS 1\n"
                             "POD: box.3do\n"
                             "SPRS 0\n"
                             "FMES 1\n"
                             "FME: lamp.fme // hangs\n"
                             "SOUNDS 0\n"
                             "OBJECTS 2\n"
                             "CLASS: 3D DATA: 0 X: 1.5 Y: -2.00 Z: 3.00 PCH: 0.00 YAW: 90.00 ROL: -90.00 DIFF: -2\n"
                             "SEQ\n"
                             "LOGIC: Item Shield\n"
                             "EYE: TRUE\n"
                             "SEQEND\n"
                             "CLASS: SAFE DATA: 0 X: 0.00 Y: 0.00 Z: 0.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\n";

void testObjects(const std::filesystem::path &) {
    LevelObjects objects;
    std::string why;
    CHECK(reads(parseObjects, kObjects, objects, &why));
    CHECK(objects.models == std::vector<std::string>{"BOX.3DO"} &&
          objects.frames == std::vector<std::string>{"LAMP.FME"});
    CHECK(objects.sprites.empty() && objects.sounds.empty() && objects.objects.size() == 2);
    if (objects.objects.size() != 2)
        return;
    const LevelObjects::Object &box = objects.objects[0];
    CHECK(box.kind == "3D" && box.x == 0x18000 && box.y == -(2 << 16) && box.difficulty == -2);
    // A quarter turn, a little less than 4096.
    CHECK(box.yaw == 4095 && box.roll == -4095 && box.pitch == 0);
    CHECK(box.settings.size() == 2 && box.settings[0].name == "LOGIC:");
    CHECK(box.settings.size() == 2 && box.settings[0].values == std::vector<std::string>({"ITEM", "SHIELD"}));
    CHECK(objects.objects[1].settings.empty());

    CHECK(!reads(parseObjects, with(kObjects, "O 1.1", "O 1.0"), objects));
    CHECK(!reads(parseObjects, with(kObjects, "PODS 1", "PODS 2"), objects, &why) && why == "line 6: no POD:");
    CHECK(!reads(parseObjects, with(kObjects, "OBJECTS 2", "OBJECTS 3"), objects, &why));
    CHECK(why == "at its end: 2 objects, not 3");
    CHECK(!reads(parseObjects, with(kObjects, "OBJECTS 2", ""), objects));
    checkDamaged(parseObjects, kObjects);
}

const std::string kScript = "INF 1.0\n"
                            "ITEMS 3\n"
                            "item: sector name: lift\n"
                            "  seq\n"
                            "    flags: 1\n"
                            "    class: elevator move_floor\n"
                            "      stop: 0 hold\n"
                            "      stop: 8 5\n"
                            "    class: trigger\n"
                            "      client: lift\n"
                            "  seqend\n"
                            "item: line name: wall num: 4\n"
                            "  seq\n"
                            "    class: trigger switch1\n"
                            "  seqend\n";

void testScript(const std::filesystem::path &) {
    LevelScript script;
    // Fewer than the count is no fault.
    CHECK(reads(parseScript, kScript, script) && script.items.size() == 2);
    if (script.items.size() != 2)
        return;
    const LevelScript::Item &lift = script.items[0];
    CHECK(lift.kind == "SECTOR" && lift.name == "LIFT" && lift.wall == -1);
    CHECK(lift.settings.size() == 1 && lift.settings[0].name == "FLAGS:" && lift.parts.size() == 2);
    CHECK(lift.parts.size() == 2 && lift.parts[0].kind == "ELEVATOR" && lift.parts[0].type == "MOVE_FLOOR");
    CHECK(lift.parts.size() == 2 && lift.parts[0].settings.size() == 2 && lift.parts[1].type.empty());
    CHECK(script.items[1].kind == "LINE" && script.items[1].wall == 4);

    CHECK(reads(parseScript, with(kScript, "ITEMS 3", "ITEMS 1"), script) && script.items.size() == 1);
    CHECK(!reads(parseScript, with(kScript, "INF 1.0", "INF 2.0"), script));
    CHECK(!reads(parseScript, with(kScript, "ITEMS 3\n", ""), script));
    CHECK(!reads(parseScript, with(kScript, "  seq\n", ""), script));
    checkDamaged(parseScript, kScript);
}

void testGoals(const std::filesystem::path &) {
    const std::string text = "GOL 1.0\n\nGOAL: 0 ITEM: 7\nGOAL: 1 TRIG: 3\nGOAL: 10 TRIG: 1\nGOAL: 2 THING: 1\n";
    std::vector<Goal> goals;
    CHECK(reads(parseGoals, text, goals) && goals.size() == 2);
    CHECK(goals.size() == 2 && goals[0].isItem && goals[0].value == 7 && !goals[1].isItem && goals[1].number == 1);
    CHECK(!reads(parseGoals, with(text, "GOL", "GOAL"), goals));
    checkDamaged(parseGoals, text);
}

const std::string kModel = "3DO 1.20\n"
                           "3DONAME made-up\n"
                           "OBJECTS 2\n"
                           "VERTICES 8\n"
                           "POLYGONS 2\n"
                           "PALETTE METAL.PAL\n"
                           "TEXTURES 1\n"
                           "TEXTURE: SIDE.BM\n"
                           "OBJECT \"side\"\n"
                           "TEXTURE 0\n"
                           "VERTICES 4\n"
                           "0: 0.0 0.0 0.0\n"
                           "1: 1.0 0.0 0.0\n"
                           "2: 1.0 1.5 0.0\n"
                           "3: 0.0 1.5 0.0\n"
                           "QUADS 1\n"
                           "0: 0 1 2 3 40 GOURTEX # lit\n"
                           "TEXTURE VERTICES 4\n"
                           "0: 0.0 0.0\n"
                           "1: 0.5 0.0\n"
                           "2: 1.0 1.0\n"
                           "3: -0.5 1.0\n"
                           "TEXTURE QUADS 1\n"
                           "0: 0 1 2 3\n"
                           "OBJECT \"dots\"\n"
                           "TEXTURE -1\n"
                           "VERTICES 3\n"
                           "0: 0.0 0.0 0.0\n"
                           "1: 1.0 0.0 0.0\n"
                           "2: 1.0 1.5 -2.0\n"
                           "TRIANGLES 1\n"
                           "0: 0 1 2 41 VERTEX\n";

void testModel(const std::filesystem::path &) {
    Model model;
    std::string why;
    CHECK(reads(parseModel, kModel, model, &why));
    CHECK(model.name == "made-up" && model.textures == std::vector<std::string>{"SIDE.BM"} && model.parts.size() == 2);
    if (model.parts.size() != 2 || model.parts[0].polygons.size() != 1 || model.parts[1].polygons.size() != 1)
        return fail("the made-up model's parts aren't read");
    const Model::Part &side = model.parts[0];
    const Model::Polygon &quad = side.polygons[0];
    CHECK(side.name == "\"side\"" && side.vertices.size() == 4 && side.vertices[2].y == 0x18000);
    CHECK(quad.corners == 4 && quad.color == 40 && quad.shading == Shading::kGouraudTexture && quad.textured);
    // Kept on the texture, whose far edge is just past the last place on it.
    CHECK(side.texturePoints.size() == 4 && side.texturePoints[1].u == 0x8000);
    CHECK(side.texturePoints.size() == 4 && side.texturePoints[2].u == 0xffff && side.texturePoints[3].u == 0);
    const Model::Part &dots = model.parts[1];
    CHECK(dots.texture == -1 && dots.polygons[0].corners == 3 && !dots.polygons[0].textured);
    CHECK(dots.polygons[0].shading == Shading::kVertices && dots.vertices[2].z == -(2 << 16));

    // Fewer parts than the count, as in _8X32.3DO, which ends in Ctrl+Z.
    CHECK(reads(parseModel, with(kModel, "OBJECTS 2", "OBJECTS 4") + "\x1a", model) && model.parts.size() == 2);
    CHECK(!reads(parseModel, with(kModel, "3DO 1.20", "3DO 1.1"), model));
    CHECK(!reads(parseModel, with(kModel, "VERTICES 8", "VERTICES 501"), model));
    CHECK(!reads(parseModel, with(kModel, "GOURTEX", "SHINY"), model, &why) && why == "line 17: not a shading");
    CHECK(!reads(parseModel, with(kModel, "0 1 2 3 40", "0 1 2 4 40"), model));
    CHECK(!reads(parseModel, with(kModel, "0: 0 1 2 3\n", "0: 0 1 2 4\n"), model));
    CHECK(!reads(parseModel, with(kModel, "TEXTURE 0", "TEXTURE 1"), model));
    checkDamaged(parseModel, kModel);
}

void testVue(const std::filesystem::path &) {
    const std::string text = "VERSION 1\nframe 0\ntransform \"ship\" 1 0 0 0 1 0 0 0 1 10.5 -20 30\n"
                             "camera 1 2 3 4 5 6 7 8.5\nframe 1\ntransform \"ship\" 1 0 0\n";
    Vue vue;
    CHECK(reads(parseVue, text, vue) && vue.transforms.size() == 1 && vue.cameras.size() == 1);
    CHECK(vue.transforms.size() == 1 && vue.transforms[0].name == "\"ship\"" && vue.transforms[0].turn[8] == 65536);
    CHECK(vue.transforms.size() == 1 && vue.transforms[0].place[0] == (10 << 16) + 0x8000);
    CHECK(vue.cameras.size() == 1 && vue.cameras[0][7] == 8.5f);
    CHECK(!reads(parseVue, "VERSION 1\nframe 0\n", vue));
    checkDamaged(parseVue, text);
}

void testMessages(const std::filesystem::path &) {
    const std::string text = "MSG 1.0\nMSGS 2\n5 0: \"Two\\nlines\"\n7 3: \"One; # and all\"\nEND\n";
    std::vector<Message> messages;
    CHECK(reads(parseMessages, text, messages) && messages.size() == 2);
    CHECK(messages.size() == 2 && messages[0].number == 5 && messages[0].text == "Two \nlines");
    CHECK(messages.size() == 2 && messages[1].priority == 3 && messages[1].text == "One; # and all");
    checkEveryLine(parseMessages, text);
    CHECK(!reads(parseMessages, with(text, "MSGS 2", "MSGS 1"), messages));
    checkDamaged(parseMessages, text);
}

void testLists(const std::filesystem::path &) {
    std::vector<LevelEntry> levels;
    const std::string levelList = "LEVELS 2\nThe First, FIRST, c:\\work\nThe Second,\tSECOND\n";
    CHECK(reads(parseLevelList, levelList, levels) && levels.size() == 2);
    CHECK(levels.size() == 2 && levels[0].title == "The First" && levels[0].file == "FIRST" &&
          levels[1].file == "SECOND");
    checkEveryLine(parseLevelList, levelList);
    checkDamaged(parseLevelList, levelList);

    std::vector<CutScene> scenes;
    const std::string cuts = "CUT 1.0\n# made up\nCUTS 2\n10: a.lfd one 10 20 0 1 100\n20: b.lfd two 8 0 30 0 90\n";
    CHECK(reads(parseCutScenes, cuts, scenes) && scenes.size() == 2);
    CHECK(scenes.size() == 2 && scenes[0].number == 10 && scenes[0].archive == "a.lfd" && scenes[0].film == "one");
    CHECK(scenes.size() == 2 && scenes[0].speed == 10 && scenes[0].next == 20 && scenes[0].music == 1);
    CHECK(scenes.size() == 2 && scenes[1].skip == 30 && scenes[1].volume == 90);
    checkEveryLine(parseCutScenes, with(cuts, "# made up\n", ""));
    checkDamaged(parseCutScenes, cuts);

    std::vector<Briefing> briefings;
    const std::string briefs = "BRF 1.0\nBRIEFS 1\nLEV: FIRST LFD: brief ANI: back PAL: colours\n";
    CHECK(reads(parseBriefings, briefs, briefings) && briefings.size() == 1);
    CHECK(briefings.size() == 1 && briefings[0].level == "FIRST" && briefings[0].palette == "colours");
    checkEveryLine(parseBriefings, briefs);
    checkDamaged(parseBriefings, briefs);

    std::vector<MusicSequence> music;
    const std::string cues = "// made up\nSEQUENCE: 1\nCUE: tune\nA 1 B 22\nCUE: tune\n0 0 0 0 // on\nSEQUENCE: 3\n";
    CHECK(reads(parseMusicSequences, cues, music) && music.size() == 2 && music[0].cues.size() == 2);
    if (music.size() == 2 && music[0].cues.size() == 2) {
        const MusicSequence::Cue &cue = music[0].cues[0];
        CHECK(cue.music == "tune" && cue.fromPart == 'A' && cue.from == 1 && cue.toPart == 'B' && cue.to == 22);
        CHECK(music[0].cues[1].fromPart == '0' && music[1].number == 3 && music[1].cues.empty());
    }
    CHECK(!reads(parseMusicSequences, with(cues, "SEQUENCE: 1", "SEQUENCE: 21"), music));
    CHECK(!reads(parseMusicSequences, with(cues, "A 1 B 22\n", ""), music));
    CHECK(!reads(parseMusicSequences, "CUE: tune\nA 1 B 2\n", music));
    checkDamaged(parseMusicSequences, cues);
}

} // namespace

static const test::Suite kSuite("jedi.unit.texts", {{"lines", testLines},
                                                    {"scan", testScan},
                                                    {"level", testLevel},
                                                    {"bad level", testBadLevel},
                                                    {"objects", testObjects},
                                                    {"script", testScript},
                                                    {"goals", testGoals},
                                                    {"model", testModel},
                                                    {"vue", testVue},
                                                    {"messages", testMessages},
                                                    {"lists", testLists}});
