// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: KotOR's order of search, on a made-up install built
// here, and the ini's aliases, the texture packs, a module's archives and
// the streams' paths, each as the program has them.

#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/kotor/aliases.h"
#include "engines/odyssey/kotor/game_folder.h"
#include "engines/odyssey/kotor/game_ini.h"
#include "engines/odyssey/kotor/resources.h"

#include "tests/engines/odyssey/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;
using namespace reluva::odyssey::kotor;
using namespace reluva::odyssey::testing;

namespace {

namespace stdfs = std::filesystem;

constexpr uint16_t kTGA = 3;
constexpr uint16_t kWAV = 4;
constexpr uint16_t kNCS = 2010;
constexpr uint16_t kUTC = 2027;
constexpr uint16_t kTwoDA = 2017;
constexpr uint16_t kTPC = 3007;
constexpr uint16_t kRIM = 3002;

// Rows 0 to 2 as the game's are, the world's pack smaller as the row goes
// down; every row's interface pack the same.
const char *const kTexPacks = "2DA V2.0\n\nTexture Gui\n0 tex_c gui\n1 tex_b gui\n2 tex_a gui\n";

// The ini as the game's installer writes it, CRLF and all, Texture Quality
// given.
std::string ini(const std::string &quality) {
    std::string text = "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\nMODULES=.\\Modules\r\n\r\n"
                       "[Graphics Options]\r\n";
    if (!quality.empty())
        text += "Texture Quality=" + quality + "\r\n";
    return text;
}

// An install of each kind of container, names in the cases the game's have:
// what each holds says which is asked before which.
void makeInstall(const stdfs::path &root) {
    const std::vector<Res> bif = {
        {"texpacks", kTwoDA, text(kTexPacks)},    {"shared", kNCS, text("key")},
        {"keyonly", kUTC, text("key")},           {"wall", kTPC, text("key")},
        {"averyveryverylon", kUTC, text("long")},
    };
    writeFile(root / "chitin.key", makeKey({{"data\\one.bif", bif}}));
    writeFile(root / "data" / "one.bif", makeBIF(bif, 0));
    writeFile(root / "rims" / "global.rim", makeRIM({{"shared", kNCS, text("global")},
                                                     {"flagone", kTPC, text("global")},
                                                     {"inmodule", kNCS, text("global")}}));
    writeFile(root / "TexturePacks" / "tex_a.erf",
              makeERF("ERF ", {{"wall", kTPC, text("tex_a")}, {"both", kTPC, text("tex_a")}}));
    writeFile(root / "TexturePacks" / "tex_b.erf",
              makeERF("ERF ", {{"wall", kTPC, text("tex_b")}, {"both", kTPC, text("tex_b")}}));
    writeFile(root / "TexturePacks" / "tex_c.erf", makeERF("ERF ", {{"wall", kTPC, text("tex_c")}}));
    writeFile(root / "TexturePacks" / "gui.erf",
              makeERF("ERF ", {{"button", kTPC, text("gui")}, {"both", kTPC, text("gui")}}));
    // Override's textures.erf is asked after the folders, before the RIMs.
    writeFile(root / "Override" / "textures.erf",
              makeERF("ERF ", {{"flagone", kTPC, text("textures")}, {"wall", kTPC, text("textures")}}));
    writeFile(root / "Override" / "wall.tpc", text("override"));
    writeFile(root / "streammusic" / "mus_theme.wav", text("music"));
    writeFile(root / "streamwaves" / "m03aa" / "bcdefg" / "nm03aabcdefgh001.wav", text("voice"));
    writeFile(root / "streamwaves" / "n_admsaulk_atk01.wav", text("voice"));
    writeFile(root / "streamsounds" / "door.wav", text("sound"));
    writeFile(root / "movies" / "Intro.bik", text("film"));
    writeFile(root / "dialog.tlk", text("TLK V3.0"));

    // A module of RIMs; one with a MOD and a RIM of each kind, the MOD
    // taken; one with an area's RIMs in rims/.
    writeFile(root / "modules" / "m01aa.rim", makeRIM({{"m01aa", 2012, text("ARE")}, {"module", 2014, text("IFO")}}));
    writeFile(root / "modules" / "m01aa_s.rim",
              makeRIM({{"inmodule", kNCS, text("m01aa_s")}, {"m01aa", 2012, text("_s")}}));
    writeFile(root / "lips" / "m01aa_loc.mod", makeERF("MOD ", {{"line", 3004, text("m01aa_loc")}}));
    writeFile(root / "lips" / "localization.mod",
              makeERF("MOD ", {{"line", 3004, text("localization")}, {"other", 3004, text("localization")}}));
    writeFile(root / "modules" / "m02aa.mod", makeERF("MOD ", {{"module", 2014, text("m02aa.mod")}}));
    writeFile(root / "modules" / "m02aa.rim", makeRIM({{"module", 2014, text("m02aa.rim")}}));
    writeFile(root / "modules" / "m02aa_s.rim", makeRIM({{"inmodule", kNCS, text("m02aa_s")}}));
    writeFile(root / "modules" / "m03aa.rim", makeRIM({{"module", 2014, text("m03aa")}}));
    writeFile(root / "rims" / "m03aa_a.rim", makeRIM({{"area", kNCS, text("_a")}}));
    writeFile(root / "rims" / "m03aa_adx.rim", makeRIM({{"area", kNCS, text("_adx")}}));
}

std::string readText(const Resources &r, const std::string &name) {
    Bytes data;
    if (Error err = r.read(name, data)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return {};
    }
    return {data.begin(), data.end()};
}

std::string from(const Resources &r, const std::string &name) {
    const Container *c = r.find(name);
    return c ? c->name() : "";
}

// A literal's bytes, the NULs in it too.
template<size_t N>
std::string withNuls(const char (&s)[N]) {
    return std::string(s, N - 1);
}

// Each container's name, in the order asked.
std::vector<std::string> order(const Resources &r) {
    std::vector<std::string> names;
    for (const Container *c : r.containers())
        names.push_back(c->name());
    return names;
}

// A container's place in the order asked, from 0; past the end if it isn't there.
size_t placeOf(const Resources &r, const std::string &name) {
    const std::vector<std::string> names = order(r);
    return size_t(std::find(names.begin(), names.end(), name) - names.begin());
}

void testIni() {
    // Section and key match with their case kept; the value is all after
    // the first '=', spaces kept; a line with no '=' is passed over.
    const GameIni ini("[alias]\r\nHD0=lower\r\n[Alias]\r\noverride=lower\r\nHD0\r\nHD0= a=b \r\n"
                      "TEMP=\r\n[Alias]\r\nLOGS=second\r\n");
    CHECK(ini.value("Alias", "HD0") == " a=b ");
    CHECK(!ini.value("Alias", "OVERRIDE"));
    CHECK(ini.value("Alias", "override") == "lower");
    CHECK(ini.value("Alias", "TEMP") == "");
    // Only the first [Alias] is searched.
    CHECK(!ini.value("Alias", "LOGS"));
    CHECK(!ini.value("Graphics Options", "Texture Quality"));
    // A section's name ends at its ']'.
    CHECK(GameIni("[Alias] x\nA=1\n").value("Alias", "A") == "1");
    // A junk line ahead of the section starts one with no lines in it, and
    // its name, after its first '[' or its first character, can be the
    // section's: whose keys are then never looked for.
    CHECK(!GameIni("x[Alias]\n[Alias]\nA=1\n").value("Alias", "A"));
    CHECK(!GameIni("xAlias]\n[Alias]\nA=1\n").value("Alias", "A"));
    CHECK(GameIni("x[Other]\n[Alias]\nA=1\n").value("Alias", "A") == "1");
    // A line starting ']' is cut to nothing, its name the rest of the line.
    CHECK(GameIni("]\n[Alias]\nA=1\n").value("Alias", "A") == "1");
    CHECK(!GameIni("]Alias").value("Alias", "A"));
    // A line over 511 characters comes as pieces, each read as a line.
    const std::string longLine = "A=" + std::string(509, 'x') + "B=2\n";
    CHECK(GameIni("[S]\n" + longLine).value("S", "B") == "2");
    CHECK(GameIni("[S]\n" + longLine).value("S", "A")->size() == 509);

    // A line ends at a NUL, its line feed with it.
    const std::string nul = withNuls("[Alias]\r\nOVERRIDE=.\\override\0 old\r\nX=1\r\n");
    CHECK(GameIni(nul).value("Alias", "OVERRIDE") == ".\\override");
    CHECK(GameIni(nul).value("Alias", "X") == "1");
    CHECK(Aliases(GameIni(nul)).find("OVERRIDE")->value == ".\\override\\");
    // One a NUL starts names no section, and the reading goes on.
    CHECK(GameIni(withNuls("\0x\n[A]\nX=1\n")).value("A", "X") == "1");
    // The reader goes back over a line starting '[' by its length to a NUL
    // and one more, and reads on from there: the line again when it ends
    // CRLF, and when it ends LF a line feed first, a section of no name.
    CHECK(GameIni("[A]\r\nX=1\r\n[B]\r\nY=2\r\n").value("B", "Y") == "2");
    CHECK(GameIni("[A]\nX=1\n[B]\nY=2\n").value("B", "Y") == "2");
    CHECK(GameIni("[A]\nX=1\n[B]\nY=2\n").value("A", "X") == "1");
    // With a NUL in it, the reader lands inside the line, and its section
    // is lost: "nk" and "Y=2" each start one of their own.
    const std::string cut = withNuls("[A]\r\nX=1\r\n[B]\0junk\r\nY=2\r\n");
    CHECK(GameIni(cut).value("A", "X") == "1");
    CHECK(!GameIni(cut).value("B", "Y"));
    // An LF line just after a piece, which has no line feed, lands on the
    // piece's last character, and reads "x[B]", a section of no lines.
    CHECK(!GameIni("[S]\n" + longLine.substr(0, 511) + "[B]\nY=2\n").value("B", "Y"));
    // A section's line that is itself a piece is gone back over one byte
    // more, as an LF line is, and read again.
    CHECK(GameIni("[A]\r\nX=1\r\n[B]" + std::string(508, 'y') + "rest\r\nY=2\r\n").value("B", "Y") == "2");
    CHECK(GameIni("[A]\nX=1\n[B]" + std::string(508, 'y') + "rest\nY=2\n").value("B", "Y") == "2");
    // One more, not just its own length: the line feed before it is read as
    // an empty line, the first section of no name, so `[]`'s isn't asked.
    CHECK(!GameIni("[A]\r\nX=1\r\n[B]" + std::string(508, 'y') + "rest\r\n[]\r\nZ=3\r\n").value("", "Z"));
    // A piece straight after a piece lands on that one's last character.
    CHECK(!GameIni("[S]\n" + std::string(511, 'x') + "[B]" + std::string(508, 'y') + "rest\nY=2\n").value("B", "Y"));
    // A CTRL+Z ends the file, as text mode reads it.
    CHECK(GameIni(std::string("[A]\r\nX=1\x1a") + "2\r\nY=3\r\n").value("A", "X") == "1");
    CHECK(!GameIni("[A]\r\nX=1\r\n\x1a\r\n[B]\r\nY=2\r\n").value("B", "Y"));
}

void testAliases() {
    // Missing keys take their defaults; an empty value sets nothing.
    const Aliases aliases(GameIni("[Alias]\r\nOVERRIDE=.\\Override\r\nTEMP=\r\nlogs=x\r\n"));
    CHECK(aliases.find("OVERRIDE")->value == ".\\Override\\");
    CHECK(aliases.find("MODULES")->value == ".\\modules\\");
    CHECK(aliases.find("LOGS")->value == ".\\logs\\");
    CHECK(aliases.find("CD0")->value == "d:\\");
    // With TEMP not stored, TEMP: is the first whose name starts so.
    CHECK(aliases.find("TEMP")->name == "TEMPCLIENT");
    CHECK(aliases.resolve("TEMP:x", kResourceTypeNone) == ".\\tempclient\\x");
    const Aliases defaults{GameIni("")};
    CHECK(defaults.find("TEMP")->name == "TEMP");
    CHECK(defaults.find("temp")->name == "TEMP");
    CHECK(defaults.find("HD")->name == "HD0");
    CHECK(!defaults.find("NOSUCH"));
    CHECK(defaults.list().size() == Aliases::defaults().size());
    for (size_t i = 1; i < defaults.list().size(); ++i)
        CHECK(!(defaults.list()[i].name < defaults.list()[i - 1].name));

    Aliases set;
    set.set("lower", "c:\\x");
    set.set("ENDS", "y\\");
    CHECK(set.list().size() == 2 && set.list()[0].name == "ENDS" && set.list()[1].name == "LOWER");
    CHECK(set.list()[1].value == "c:\\x\\" && set.list()[0].value == "y\\");
    set.set("NONE", "");
    CHECK(set.list().size() == 2);
    // A name set twice is kept twice, the first found.
    set.set("ENDS", "z");
    CHECK(set.list().size() == 3 && set.find("ENDS")->value == "y\\");

    // A '\' after the ':' is passed over; the type's extension added.
    CHECK(defaults.resolve("MODULES:\\end_m01aa", kRIM) == ".\\modules\\end_m01aa.rim");
    CHECK(defaults.resolve("HD0:CHITIN", 9999) == ".\\CHITIN.key");
    CHECK(defaults.resolve("OVERRIDE:", kResourceTypeNone) == ".\\override\\");
    CHECK(defaults.resolve("NOSUCH:x", kRIM).empty());
    CHECK(defaults.resolve(":x", kRIM).empty());
    CHECK(defaults.resolve("no colon", kRIM).empty());
}

void testPaths(const stdfs::path &tmp) {
    writeFile(tmp / "Override" / "Wall.TPC", text("x"));
    CHECK(Aliases::fileIn(tmp, ".\\override\\wall.tpc") == tmp / "Override" / "Wall.TPC");
    CHECK(Aliases::folderIn(tmp, ".\\OVERRIDE\\") == tmp / "Override");
    CHECK(Aliases::folderIn(tmp, ".\\") == tmp);
    CHECK(!Aliases::folderIn(tmp, "d:\\"));
    CHECK(!Aliases::folderIn(tmp, "\\override\\"));
    CHECK(!Aliases::folderIn(tmp, ".\\..\\override\\"));
    CHECK(!Aliases::fileIn(tmp, ".\\override\\none.tpc"));
    CHECK(!Aliases::folderIn(tmp, ".\\override\\wall.tpc"));
}

void testFolderNames(const stdfs::path &tmp) {
    std::string resref;
    uint16_t type = 0;
    CHECK(GameFolder::resourceOf("Wall.TPC", resref, type) && resref == "wall" && type == kTPC);
    CHECK(GameFolder::resourceOf("averyveryverylongname.tga", resref, type) && resref == "averyveryverylon");
    // Three characters after the first '.' make the type.
    CHECK(GameFolder::resourceOf("pic.tga.bak", resref, type) && resref == "pic" && type == kTGA);
    CHECK(GameFolder::resourceOf("pic.tgax", resref, type) && type == kTGA);
    CHECK(!GameFolder::resourceOf("two.dots.tga", resref, type));
    CHECK(!GameFolder::resourceOf("README", resref, type));
    CHECK(!GameFolder::resourceOf(".hidden.tga", resref, type));
    CHECK(!GameFolder::resourceOf("notes.xyz", resref, type));
    CHECK(!GameFolder::resourceOf("number.2017", resref, type));

    writeFile(tmp / "f" / "B.tga", text("upper"));
    writeFile(tmp / "f" / "a.tga", text("a"));
    writeFile(tmp / "f" / "b.tga.old", text("lower"));
    writeFile(tmp / "f" / "readme", text("x"));
    writeFile(tmp / "f" / "sub" / "inner.tga", text("x"));
    GameFolder folder;
    folder.open(tmp / "f");
    // In Windows' order, the first of a resref and type staying: B.tga's
    // name comes before b.tga.old's.
    CHECK(folder.list() == (std::vector<std::string>{"a.tga", "b.tga"}));
    Bytes data;
    CHECK(!folder.read("B.TGA", data) && std::string(data.begin(), data.end()) == "upper");
    CHECK(!folder.has("inner.tga"));
    GameFolder missing;
    missing.open(tmp / "none");
    CHECK(missing.list().empty());
}

void testOrder(const stdfs::path &tmp) {
    makeInstall(tmp);
    writeFile(tmp / "streammusic" / "mus_averyveryverylong.wav", text("music"));
    Resources r;
    CHECK(!r.open(tmp, ini("2")));
    CHECK(r.problems().empty());
    CHECK(order(r) ==
          (std::vector<std::string>{"HD0:STREAMMUSIC", "HD0:STREAMWAVES", "HD0:MOVIES", "PORTRAITS:", "SERVERVAULT:",
                                    "RIMS:", "ERRORTEX:", "OVERRIDE:", "TEMPCLIENT:", "OVERRIDE:textures",
                                    "RIMS:GLOBAL", "TEXTUREPACKS:gui", "TEXTUREPACKS:tex_a", "HD0:CHITIN"}));
    // Each kind before the next: Override's files, then its textures.erf
    // (flag 1), the RIMs, the packs (flag 2), the key.
    CHECK(from(r, "wall.tpc") == "OVERRIDE:" && readText(r, "wall.tpc") == "override");
    CHECK(from(r, "flagone.tpc") == "OVERRIDE:textures");
    CHECK(from(r, "shared.ncs") == "RIMS:GLOBAL" && readText(r, "shared.ncs") == "global");
    CHECK(from(r, "both.tpc") == "TEXTUREPACKS:gui");
    CHECK(from(r, "keyonly.utc") == "HD0:CHITIN" && readText(r, "KEYONLY.UTC") == "key");
    CHECK(r.has("shared", kNCS) && !r.has("nothere", kNCS) && !r.has("", kNCS));
    std::vector<std::string> with;
    for (const Container *c : r.containersWith("WALL", kTPC))
        with.push_back(c->name());
    CHECK(with == (std::vector<std::string>{"OVERRIDE:", "OVERRIDE:textures", "TEXTUREPACKS:tex_a", "HD0:CHITIN"}));
    // A missing folder is in its place, holding nothing.
    const Container *portraits = r.containers()[3];
    CHECK(portraits->kind() == ContainerKind::kFolder && portraits->file().empty() && portraits->resources().empty());
    // A resref ends at a NUL and is cut to 16, for the lookup and for each
    // container.
    CHECK(r.has(std::string("keyonly\0junk", 12), kUTC));
    CHECK(r.has("averyveryverylonXYZ", kUTC));
    CHECK(from(r, "averyveryverylonXYZ.utc") == "HD0:CHITIN" && readText(r, "averyveryverylonXYZ.utc") == "long");
    CHECK(r.containersWith("averyveryverylonXYZ", kUTC).size() == 1);
    const Container *key = r.find("averyveryverylonXYZ", kUTC);
    Bytes data;
    CHECK(key && key->has("averyveryverylonXYZ", kUTC) && !key->read("averyveryverylonXYZ", kUTC, data));
    CHECK(key && key->fileOf(std::string("keyonly\0junk", 12), kUTC) == tmp / "data" / "one.bif");
    // A loose file's name past 16 characters is a resref of 16.
    const Container *music = r.find("mus_averyveryverylong", kWAV);
    CHECK(music && music->name() == "HD0:STREAMMUSIC");
    CHECK(music && music->fileOf("mus_averyveryverylong", kWAV) == tmp / "streammusic" / "mus_averyveryverylong.wav");
    CHECK(r.find("shared", kNCS)->fileOf("shared", kNCS) == tmp / "rims" / "global.rim");
    CHECK(r.find("keyonly", kUTC)->fileOf("keyonly", kUTC) == tmp / "data" / "one.bif");
}

void testAdding(const stdfs::path &tmp) {
    makeInstall(tmp);
    writeFile(tmp / "rims" / "extra1.rim", makeRIM({{"shared", kNCS, text("extra1")}}));
    writeFile(tmp / "rims" / "extra2.rim", makeRIM({{"shared", kNCS, text("extra2")}}));
    Resources r;
    CHECK(!r.open(tmp, ini("2")));
    // The last added first.
    CHECK(!r.addRIM("RIMS:extra1"));
    CHECK(readText(r, "shared.ncs") == "extra1");
    CHECK(!r.addRIM("RIMS:extra2"));
    CHECK(readText(r, "shared.ncs") == "extra2");
    // One added again is read again where it is.
    writeFile(tmp / "rims" / "extra1.rim", makeRIM({{"shared", kNCS, text("again")}, {"new", kNCS, text("new")}}));
    CHECK(!r.addRIM("RIMS:extra1"));
    CHECK(readText(r, "shared.ncs") == "extra2" && readText(r, "new.ncs") == "new");
    // Names are compared exactly, so another case is another container.
    CHECK(!r.addRIM("RIMS:EXTRA1"));
    CHECK(readText(r, "shared.ncs") == "again");
    CHECK(r.removeRIM("RIMS:EXTRA1") && r.removeRIM("RIMS:extra2"));
    CHECK(readText(r, "shared.ncs") == "again");
    CHECK(!r.removeRIM("RIMS:extra2"));
    // An ERF added again keeps its flag.
    CHECK(!r.addERF("TEXTUREPACKS:gui", 1));
    CHECK(r.find("button", kTPC)->flag() == 2);
    // A file that isn't there adds nothing; one that doesn't read is told.
    CHECK(r.addRIM("RIMS:nothere"));
    writeFile(tmp / "rims" / "bad.rim", text("RIM V1.1"));
    CHECK(r.addRIM("RIMS:bad"));
    CHECK(r.problems().size() == 1);
    // An ERF's first file there is taken: a .nwm before a .mod, and its
    // signature has to be the MOD's.
    writeFile(tmp / "lips" / "x_loc.mod", makeERF("MOD ", {{"x", 3004, {}}}));
    CHECK(!r.addERF("LIPS:x_loc", 2));
    writeFile(tmp / "lips" / "x_loc.nwm", makeERF("ERF ", {{"x", 3004, {}}}));
    CHECK(r.removeERF("LIPS:x_loc") && r.addERF("LIPS:x_loc", 2));
    CHECK(!r.has("x", 3004) && r.problems().size() == 2);
    // A RIM's .rsv before its .rim.
    writeFile(tmp / "rims" / "both.rsv", makeRIM({{"which", kNCS, text("rsv")}}));
    writeFile(tmp / "rims" / "both.rim", makeRIM({{"which", kNCS, text("rim")}}));
    CHECK(!r.addRIM("RIMS:both") && readText(r, "which.ncs") == "rsv");
    // An archive of nothing isn't taken, and isn't a problem.
    writeFile(tmp / "rims" / "empty.rim", makeRIM({}));
    writeFile(tmp / "lips" / "empty.mod", makeERF("MOD ", {}));
    CHECK(r.addRIM("RIMS:empty") && r.addERF("LIPS:empty", 2));
    CHECK(r.problems().size() == 2);
    // One added again whose file no longer reads keeps its place, holding
    // nothing, and the add succeeds.
    const std::vector<std::string> before = order(r);
    writeFile(tmp / "rims" / "extra1.rim", text("RIM V1.1"));
    CHECK(!r.addRIM("RIMS:extra1"));
    CHECK(order(r) == before && r.problems().size() == 3);
    CHECK(from(r, "new.ncs").empty() && from(r, "shared.ncs") == "RIMS:GLOBAL");
    stdfs::remove(tmp / "rims" / "both.rsv");
    stdfs::remove(tmp / "rims" / "both.rim");
    CHECK(!r.addRIM("RIMS:both"));
    CHECK(order(r) == before && from(r, "which.ncs").empty() && from(r, "shared.ncs") == "RIMS:GLOBAL");

    // Without the key the game doesn't start, nor with one of nothing.
    writeFile(tmp / "chitin.key", makeKey({}));
    Resources empty;
    CHECK(empty.open(tmp, ""));
    stdfs::remove(tmp / "chitin.key");
    Resources none;
    CHECK(none.open(tmp, ""));
}

void testTextureQuality(const stdfs::path &tmp) {
    makeInstall(tmp);
    const auto world = [&](const std::string &quality) {
        Resources r;
        CHECK(!r.open(tmp, ini(quality)));
        return r.worldPack();
    };
    CHECK(world("2") == "TEXTUREPACKS:tex_a");
    // None, or 4 and over, take row 0; 3 is past the table's rows and adds
    // no pack; -254 is below 4, and its low byte is 2.
    CHECK(world("") == "TEXTUREPACKS:tex_c");
    CHECK(world("4") == "TEXTUREPACKS:tex_c");
    CHECK(world("3").empty());
    CHECK(world("-254") == "TEXTUREPACKS:tex_a");
    CHECK(world("1x") == "TEXTUREPACKS:tex_b");
    Resources noPack;
    CHECK(!noPack.open(tmp, ini("3")));
    CHECK(noPack.interfacePack().empty() && from(noPack, "wall.tpc") == "OVERRIDE:");

    // Changed later, the new world pack goes to the head of flag 2's ERFs;
    // the interface's, the same name, stays where it was.
    Resources r;
    CHECK(!r.open(tmp, ini("2")));
    r.setTextureQuality(1);
    CHECK(r.worldPack() == "TEXTUREPACKS:tex_b" && r.interfacePack() == "TEXTUREPACKS:gui");
    CHECK(from(r, "both.tpc") == "TEXTUREPACKS:tex_b");
    CHECK(r.containersWith("wall", kTPC).size() == 4);
    r.setTextureQuality(0x102);
    CHECK(r.worldPack() == "TEXTUREPACKS:tex_a" && from(r, "both.tpc") == "TEXTUREPACKS:tex_a");
    // A row past the table's leaves the packs as they are.
    r.setTextureQuality(3);
    CHECK(r.worldPack() == "TEXTUREPACKS:tex_a");
}

void testModules(const stdfs::path &tmp) {
    makeInstall(tmp);
    Resources r;
    CHECK(!r.open(tmp, ini("2")));
    const std::vector<std::string> startUp = order(r);

    CHECK(!r.loadModule("m01aa"));
    CHECK(r.module() == "m01aa");
    std::vector<std::string> added;
    for (const Container *c : r.moduleContainers())
        added.push_back(c->name());
    CHECK(added ==
          (std::vector<std::string>{"MODULES:m01aa", "MODULES:m01aa_s", "LIPS:localization", "LIPS:m01aa_loc"}));
    // The module's own RIM over its _s, the _s over global.rim; the
    // localization over the module's lips. MODULES: is no folder after.
    CHECK(readText(r, "m01aa.are") == "ARE" && readText(r, "inmodule.ncs") == "m01aa_s");
    CHECK(readText(r, "line.lip") == "localization");
    CHECK(!r.has("m01aa", kRIM));
    CHECK(r.find("module.ifo")->file() == tmp / "modules" / "m01aa.rim");
    r.unloadModule();
    CHECK(order(r) == startUp && r.module().empty());

    // A MOD is taken over the RIMs.
    CHECK(!r.loadModule("m02aa"));
    added.clear();
    for (const Container *c : r.moduleContainers())
        added.push_back(c->name());
    CHECK(added == (std::vector<std::string>{"MODULES:m02aa", "LIPS:localization"}));
    CHECK(readText(r, "module.ifo") == "m02aa.mod" && readText(r, "inmodule.ncs") == "global");
    CHECK(r.find("module.ifo")->kind() == ContainerKind::kERF && r.find("module.ifo")->flag() == 2);

    // Loading another takes the first's out; an area's RIMs come in.
    CHECK(!r.loadModule("m03aa"));
    added.clear();
    for (const Container *c : r.moduleContainers())
        added.push_back(c->name());
    CHECK(added == (std::vector<std::string>{"MODULES:m03aa", "RIMS:m03aa_adx", "RIMS:m03aa_a", "LIPS:localization"}));
    CHECK(readText(r, "area.ncs") == "_adx" && readText(r, "module.ifo") == "m03aa");

    // Loaded again, its archives are taken out and added again.
    CHECK(!r.loadModule("m03aa"));
    CHECK(r.moduleContainers().size() == 4);
    r.unloadModule();
    CHECK(order(r) == startUp);

    // A lip-sync MOD of nothing isn't taken, and the module still loads.
    writeFile(tmp / "lips" / "m03aa_loc.mod", makeERF("MOD ", {}));
    CHECK(!r.loadModule("m03aa"));
    CHECK(r.moduleContainers().size() == 4 && r.problems().empty());
    r.unloadModule();

    // One with no MOD and no RIM isn't a module, and adds nothing; nor
    // does one whose archive doesn't read.
    CHECK(r.loadModule("m09aa"));
    CHECK(order(r) == startUp && r.module().empty());
    writeFile(tmp / "modules" / "m04aa.rim", text("RIM V1.1"));
    const Error bad = r.loadModule("m04aa");
    CHECK(bad && bad.message.find("m04aa") != std::string::npos);
    CHECK(order(r) == startUp && r.problems().size() == 1);

    // So a module loaded again has its archives at the heads of their
    // kinds again: back before a world pack changed since.
    Resources again;
    CHECK(!again.open(tmp, ini("2")));
    CHECK(!again.loadModule("m01aa"));
    again.setTextureQuality(1);
    CHECK(placeOf(again, "TEXTUREPACKS:tex_b") < placeOf(again, "LIPS:localization"));
    CHECK(!again.loadModule("m01aa"));
    CHECK(placeOf(again, "LIPS:localization") < placeOf(again, "TEXTUREPACKS:tex_b"));
    CHECK(again.module() == "m01aa" && again.moduleContainers().size() == 4);
}

void testStreams(const stdfs::path &tmp) {
    using Stream = Resources::Stream;
    CHECK(Resources::streamPath(Stream::kVoice, "NM03AABCDEFGH001") ==
          "HD0:STREAMWAVES\\m03aa\\bcdefg\\nm03aabcdefgh001");
    CHECK(Resources::streamPath(Stream::kVoice, "n_admsaulk_atk01") == "HD0:STREAMWAVES\\n_admsaulk_atk01");
    CHECK(Resources::streamPath(Stream::kVoice, "nm03aabcdefgh00") == "HD0:STREAMWAVES\\nm03aabcdefgh00");
    CHECK(Resources::streamPath(Stream::kVoice, "nm03aabcdefgh001x") ==
          "HD0:STREAMWAVES\\m03aa\\bcdefg\\nm03aabcdefgh001");
    CHECK(Resources::streamPath(Stream::kMusic, "Mus_Theme") == "HD0:STREAMMUSIC\\mus_theme");
    CHECK(Resources::streamPath(Stream::kSound, "door") == "HD0:STREAMSOUNDS\\door");

    makeInstall(tmp);
    Resources r;
    CHECK(!r.open(tmp, ini("2")));
    CHECK(r.streamFile(Stream::kVoice, "nm03aabcdefgh001") ==
          tmp / "streamwaves" / "m03aa" / "bcdefg" / "nm03aabcdefgh001.wav");
    CHECK(r.streamFile(Stream::kVoice, "N_ADMSAULK_ATK01") == tmp / "streamwaves" / "n_admsaulk_atk01.wav");
    CHECK(r.streamFile(Stream::kMusic, "mus_theme", kWAV) == tmp / "streammusic" / "mus_theme.wav");
    CHECK(r.streamFile(Stream::kSound, "door") == tmp / "streamsounds" / "door.wav");
    CHECK(!r.streamFile(Stream::kSound, "none"));
    CHECK(r.movieFile("intro") == tmp / "movies" / "Intro.bik");
    CHECK(r.movieFile("HD0:movies\\intro") == tmp / "movies" / "Intro.bik");
    // A name with a '.' is a path from the game's folder, as it is.
    CHECK(r.movieFile("movies\\Intro.bik") == tmp / "movies" / "Intro.bik");
    CHECK(r.movieFile(".\\movies\\intro.BIK") == tmp / "movies" / "Intro.bik");
    CHECK(!r.movieFile("intro.bik") && !r.movieFile("MOVIES:intro.bik"));
    CHECK(r.talkTableFile() == tmp / "dialog.tlk");
    // The voices' nested folders aren't containers: the folder lists its top.
    CHECK(!r.has("nm03aabcdefgh001", kWAV) && r.has("n_admsaulk_atk01", kWAV));
}

} // namespace

static const reluva::test::Suite
    kSuite("odyssey.unit.resources",
           {
               {"ini", [](const std::filesystem::path &) { testIni(); }},
               {"aliases", [](const std::filesystem::path &) { testAliases(); }},
               {"paths", [](const std::filesystem::path &tmp) { testPaths(tmp); }},
               {"folder names", [](const std::filesystem::path &tmp) { testFolderNames(tmp); }},
               {"order", [](const std::filesystem::path &tmp) { testOrder(tmp); }},
               {"adding and taking out", [](const std::filesystem::path &tmp) { testAdding(tmp); }},
               {"texture quality", [](const std::filesystem::path &tmp) { testTextureQuality(tmp); }},
               {"modules", [](const std::filesystem::path &tmp) { testModules(tmp); }},
               {"streams", [](const std::filesystem::path &tmp) { testStreams(tmp); }},
           });
