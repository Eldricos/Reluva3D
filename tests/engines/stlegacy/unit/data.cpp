// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's text-like data (docs/engines/stlegacy/formats/): db.pak,
// the object definitions, the C-like headers, the database's classes and
// tables, config.cfg, and where the program finds each file. Every input is
// written here.
//
//   reluva-tests stlegacy.unit.data

#include "engines/stlegacy/formats/c_header.h"
#include "engines/stlegacy/formats/config.h"
#include "engines/stlegacy/formats/database.h"
#include "engines/stlegacy/formats/key_map.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/formats/pak.h"
#include "engines/stlegacy/game_files.h"

#include "common/events.h"

#include "tests/support/test.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;

namespace {

void write(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void put32(std::vector<uint8_t> &out, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out[at + i] = uint8_t(v >> (8 * i));
}

void append32(std::vector<uint8_t> &out, uint32_t v) {
    out.resize(out.size() + 4);
    put32(out, out.size() - 4, v);
}

// A pak as the game's is made: each loose file read as the program reads
// one, its text and then, after every entry's text, its records and
// includes.
struct PakSource {
    std::string name;
    std::string text;
    std::vector<uint32_t> includes;
};

std::vector<uint8_t> makePak(const std::vector<PakSource> &sources) {
    std::vector<uint8_t> out(kPakHeaderSize + sources.size() * kPakEntrySize);
    put32(out, 0, kPakMagic);
    put32(out, 4, uint32_t(sources.size()));
    std::vector<OdfFile> files(sources.size());
    std::vector<uint8_t> blob;
    std::vector<uint32_t> textAt;
    for (size_t i = 0; i < sources.size(); ++i) {
        CHECK(!parseOdf(sources[i].text, files[i]));
        textAt.push_back(uint32_t(blob.size()));
        blob.insert(blob.end(), files[i].text.begin(), files[i].text.end());
    }
    for (size_t i = 0; i < sources.size(); ++i) {
        const size_t e = kPakHeaderSize + i * kPakEntrySize;
        std::copy(sources[i].name.begin(), sources[i].name.end(), out.begin() + long(e));
        put32(out, e + 100, textAt[i]);
        put32(out, e + 104, uint32_t(files[i].text.size()));
        put32(out, e + 108, uint32_t(blob.size()));
        put32(out, e + 112, uint32_t(files[i].offsets.size()));
        put32(out, e + 116, uint32_t(sources[i].includes.size()));
        for (const auto &[key, value] : files[i].offsets) {
            append32(blob, uint32_t(i));
            append32(blob, key);
            append32(blob, value);
        }
        for (const uint32_t inc : sources[i].includes)
            append32(blob, inc);
    }
    out.insert(out.end(), blob.begin(), blob.end());
    return out;
}

void testOdf() {
    OdfFile f;
    // Keys lose their blanks and their case; a value keeps all but its leading blanks.
    CHECK(!parseOdf("#include \"base.odf\"\r\nName\t =  \"one\"  // two\r\n[Section]\nSpeed=1.5\nnothing here\n", f));
    CHECK(f.includes.size() == 1 && f.includes[0] == "base.odf");
    CHECK(f.records.size() == 2);
    if (f.records.size() == 2) {
        CHECK(f.records[0].key == "name" && f.records[0].value == "\"one\"  // two\r");
        CHECK(f.records[1].key == "speed" && f.records[1].value == "1.5");
    }
    // A line starting with a blank goes on the line before; a second '=' is the value's.
    CHECK(!parseOdf("a = 1,\n  2\nb = x = y\n\tc = 3\n", f));
    CHECK(f.records.size() == 2 && f.records[0].value == "1,   2" && f.records[1].value == "x = y \tc = 3");
    // Only "#include" at a line's start, in any case; the name is the next quotes', even a line on.
    CHECK(!parseOdf("x = 1\n#INCLUDE\n\"next.odf\"\ny = 2 #include \"not.odf\"\n", f));
    CHECK(f.includes.size() == 1 && f.includes[0] == "next.odf" && f.records.size() == 2);
    CHECK(parseOdf("a = 1\n#include base.odf\n", f));
    // A NUL ends the file, as it ends the program's buffer.
    CHECK(!parseOdf(std::string("a = 1\n\0b = 2\n", 12), f) && f.records.size() == 1);
    CHECK(!parseOdf("", f) && f.records.empty() && f.text == std::string(1, '\0'));
    // The text and offsets are what the pak keeps.
    CHECK(!parseOdf("Ab = c\nd=e", f));
    CHECK(f.text == std::string("ab\0= c\0d\0e\0", 11));
    CHECK(f.offsets.size() == 2 && f.offsets[0] == std::make_pair(0u, 5u) && f.offsets[1] == std::make_pair(7u, 9u));

    OdfTable t;
    CHECK(t.add("Key", "1") && !t.add("KEY", "2") && t.add("other", "3"));
    CHECK(t.find("kEy") && *t.find("key") == "1" && !t.find("none") && t.records().size() == 2);
}

void testOdfValues() {
    CHECK(odfInteger(" 42abc") == 42 && odfInteger("-7") == -7 && odfInteger("x") == 0 && odfInteger("1.9") == 1);
    CHECK(odfInteger("4294967297") == 1); // wraps, as Visual C++ 7.1's atoi
    CHECK(odfReal(" 1.5e2x") == 150.0f && odfReal("+.25") == 0.25f && odfReal("e5") == 0.0f);
    CHECK(odfReal("1e") == 1.0f && odfReal("2.") == 2.0f && odfReal("-1e-999") == 0.0f);
    CHECK(std::isinf(odfReal("1e999")) && odfReal("-1e999") < 0);
    CHECK(odfBool("TRUE") && !odfBool("false") && odfBool("2") && !odfBool("true ") && !odfBool("yes"));
    CHECK(odfQuoted(" \"a b\" // c") == std::optional<std::string>("a b") && !odfQuoted("\"open"));
    CHECK(odfQuoted("x \"\" y") == std::optional<std::string>(""));
    float v[3] = {};
    CHECK(odfReals("1,2.5,-3", v, 3, true) == 3 && v[0] == 1 && v[1] == 2.5f && v[2] == -3);
    CHECK(odfReals("1, 2,3", v, 3, true) == 3 && odfReals("1 ,2,3", v, 3, true) == 1);
    CHECK(odfReals("4 5", v, 3, false) == 2 && v[1] == 5);
    int32_t n[2] = {};
    CHECK(odfIntegers("3 -4 x", n, 2) == 2 && n[1] == -4 && odfIntegers("x", n, 2) == 0);
}

void testPak() {
    Pak pak;
    const std::vector<uint8_t> data = makePak(
        {{"Base.odf", "Hull = 10\nName = \"base\"\n", {}}, {"ship.odf", "#include \"base.odf\"\nhull = 20\n", {0}}});
    CHECK(!pak.read(data));
    CHECK(pak.entries().size() == 2 && pak.find("BASE.ODF") == 0 && pak.find("ship.odf") == 1 && pak.find("x") < 0);
    if (pak.entries().size() != 2)
        return;
    const PakEntry &ship = pak.entries()[1];
    CHECK(ship.records.size() == 1 && ship.includes.size() == 1 && ship.includes[0] == 0);
    CHECK(pak.key(ship.records[0]) == "hull" && pak.value(ship.records[0]) == "20");
    CHECK(pak.key(pak.entries()[0].records[1]) == "name" && pak.value(pak.entries()[0].records[1]) == "\"base\"");

    // What the program would read past the end of, or never ends, is refused.
    auto broken = [&](size_t at, uint32_t v) {
        std::vector<uint8_t> d = data;
        put32(d, at, v);
        return bool(pak.read(d));
    };
    const size_t second = kPakHeaderSize + kPakEntrySize;
    CHECK(broken(0, 0x4b50444e));                     // magic
    CHECK(broken(4, 3));                              // more entries than there are
    CHECK(broken(4, 0x7fffffff));                     // far more
    CHECK(broken(second + 104, 2000));                // text past the end
    CHECK(broken(second + 112, 100));                 // records past the end
    CHECK(broken(second + 116, 0x40000000));          // includes past the end
    CHECK(broken(data.size() - 4, 2));                // an include of no entry
    CHECK(broken(data.size() - 16, 5));               // a record of no entry's
    CHECK(broken(data.size() - 8, 1000));             // a key past its text
    CHECK(!broken(second + 112, 0) && !broken(4, 1)); // fewer is fine
    CHECK(pak.read({}) && pak.read(std::vector<uint8_t>(7)));
    // A text that doesn't end in a NUL would be read on past it.
    std::vector<uint8_t> unended = makePak({{"plain.odf", "no records\n", {}}});
    CHECK(!pak.read(unended));
    put32(unended, kPakHeaderSize + 104, 5);
    CHECK(pak.read(unended));
}

void testHeaders() {
    std::vector<std::string> asked;
    const CIncludeReader include = [&](std::string_view name) -> std::optional<std::string> {
        asked.emplace_back(name);
        if (name == "Other.h")
            return std::string("int fromOther = 3;\n#define OTHER 2.5\n");
        return std::nullopt;
    };
    const char *const doc = "// made up\n"
                            "#ifndef GUARD\n#define GUARD\n#endif\n"
                            "#pragma once\n"
                            "#include \"Other.h\"\n"
                            "#include \"Gone.h\"\n"
                            "#define WIDE 4\n#define LABEL \"x\"\n"
                            "/* a block\n of lines */\n"
                            "int a = 7 / 2;\n"
                            "float b = 7 / 2.0f;\n"
                            "float c = (fromOther * WIDE) - 1;\n"
                            "int d = (int)2.9;\n"
                            "double e = -OTHER;\n"
                            "char f[8] = \"tag\";\n"
                            "struct Row { char name[16]; int n; char mark; float w; };\n"
                            "Row rows[2] = {\n  \"one\", 1, 'a', 0.5,\n  \"two\", (WIDE / 2), '-', -1.0,\n};\n"
                            "int g = UNDECLARED;\n";
    CDeclarations d;
    const Error err = parseCDeclarations(doc, include, d);
    CHECK(!err);
    if (err)
        std::fprintf(stderr, "  %s\n", err.message.c_str());
    CHECK(asked == std::vector<std::string>({"Other.h", "Gone.h"}));
    CHECK(d.includes.size() == 2 && d.missing == std::vector<std::string>({"Gone.h"}));
    auto value = [&](const char *name) -> const CValue * {
        const CVariable *v = d.find(name);
        return v && v->values.size() == 1 ? &v->values[0] : nullptr;
    };
    CHECK(value("a") && value("a")->type == CValue::Type::kInteger && value("a")->integer == 3);
    CHECK(value("b") && value("b")->type == CValue::Type::kReal && value("b")->real == 3.5);
    CHECK(value("c") && value("c")->real == 11 && value("d") && value("d")->integer == 2);
    CHECK(value("e") && value("e")->real == -2.5 && value("fromOther") && value("fromOther")->integer == 3);
    CHECK(value("f") && value("f")->string == "tag");
    // A name that isn't declared is -1, with a warning, as IParser has it.
    CHECK(value("g") && value("g")->integer == -1 && d.warnings.size() == 1);
    const CVariable *rows = d.find("rows");
    CHECK(rows && rows->count == 2 && rows->values.size() == 8);
    if (rows && rows->values.size() == 8) {
        CHECK(rows->values[0].string == "one" && rows->values[2].integer == 'a' && rows->values[4].string == "two");
        CHECK(rows->values[5].integer == 2 && rows->values[6].integer == '-' && rows->values[7].real == -1);
    }
    CHECK(d.structs.size() == 1 && d.structs[0].fields.size() == 4 && d.structs[0].fields[0].chars == 16);

    // What IParser can't read, or this reader doesn't, is an error.
    const char *const bad[] = {"int a = 1 / 0;",
                               "int a = \"s\" + 1;",
                               "char s[4] = \"abc;",
                               "/* open",
                               "#if X\n#endif",
                               "#ifdef X\n",
                               "#endif",
                               "#include <x.h>",
                               "int a[3] = {1,2,3};",
                               "Row r = {1};",
                               "int = 1;",
                               "int a = (1;",
                               "int a = 99999999999;"};
    for (const char *text : bad) {
        CDeclarations out;
        const Error e = parseCDeclarations(text, include, out);
        CHECK(e);
        if (!e)
            std::fprintf(stderr, "  read: %s\n", text);
    }
    // Includes that include themselves stop at a depth.
    const CIncludeReader loop = [](std::string_view) { return std::optional<std::string>("#include \"self.h\"\n"); };
    CDeclarations out;
    CHECK(parseCDeclarations("#include \"self.h\"\n", loop, out));
}

void testDatabase() {
    const char *const header = "#ifndef X_H\n#define X_H\n#pragma once\n#include \"macros.h\"\n"
                               "ENUM eKind { kKind_Low, kKind_High, };\n"
                               "DATACLASS(Thing)\n"
                               "  char *file;\n  float volume;\n  bool loop;\n  USER int handle;\n"
                               "  enum eKind kind;\n  int count;\n"
                               "ENDCLASS\n#endif\n";
    DbHeader h;
    CHECK(!parseDbHeader(header, h));
    CHECK(h.enums.size() == 1 && h.enums[0].values.size() == 2 && h.includes.size() == 1);
    CHECK(h.classes.size() == 1);
    if (h.classes.size() != 1)
        return;
    const DbClass &c = h.classes[0];
    CHECK(c.name == "Thing" && c.members.size() == 6 && c.members[3].user && c.columns() == 6);
    DbHeader bad;
    CHECK(parseDbHeader("DATACLASS(A)\n int x;\n", bad));
    CHECK(parseDbHeader("ENUM e { 1, };", bad) && parseDbHeader("int x;", bad));

    const DbTable t =
        parseDbTable("// name, file, ...\r\n\r\nfirst,a.wav,1.0,true,High,3\r\n  second , b.wav,0.5,0,Low,x\r\n");
    CHECK(t.rows.size() == 2);
    if (t.rows.size() != 2)
        return;
    CHECK(t.rows[0].name == "first" && t.rows[0].fields.size() == 5 && t.rows[0].line == 3);
    CHECK(t.rows[1].name == "second" && t.rows[1].fields[0] == "b.wav");
    std::vector<const DbMember *> columns;
    for (const DbMember &m : c.members)
        if (!m.user)
            columns.push_back(&m);
    // An enum's value by its whole name or by what follows the last '_'.
    CHECK(dbFieldFits("High", *columns[3], h.enums) && dbFieldFits("kKind_Low", *columns[3], h.enums));
    CHECK(!dbFieldFits("Medium", *columns[3], h.enums) && !dbFieldFits("Kind_Low", *columns[3], h.enums));
    CHECK(dbFieldFits("1.0", *columns[1], h.enums) && !dbFieldFits("loud", *columns[1], h.enums));
    CHECK(dbFieldFits("true", *columns[2], h.enums) && !dbFieldFits("maybe", *columns[2], h.enums));
    CHECK(dbFieldFits("3", *columns[4], h.enums) && !dbFieldFits("x", *columns[4], h.enums));
}

// A made-up key map: a comment, a word after a channel's name, a sign
// touching its device, an input by number, and blocks left out.
void testKeyMap() {
    const KeyMap m = parseKeyMap("# made up\r\n"
                                 "\r\n"
                                 "go_left extra {\r\n"
                                 "\t+ keyboard\tGreyLeftArrow # the arrow\r\n"
                                 "  -keyboard Control\r\n"
                                 "}\r\n"
                                 "go_right{\r\n"
                                 "+ keyboard 205\r\n"
                                 "}\r\n"
                                 "bad {\r\n"
                                 "+ keyboard\r\n"
                                 "}\r\n"
                                 "long {\r\n"
                                 "+ a 1\r\n+ a 2\r\n+ a 3\r\n+ a 4\r\n+ a 5\r\n+ a 6\r\n+ a 7\r\n+ a 8\r\n+ a 9\r\n"
                                 "}\r\n"
                                 "#}\r\n"
                                 "last {\r\n"
                                 "\t}\r\n"
                                 "- mouse LeftBtn\r\n"
                                 "}\r\n");
    CHECK(m.bindings.size() == 2);
    if (m.bindings.size() == 2) {
        const KeyBinding &left = m.bindings[0];
        CHECK(left.channel == "go_left" && left.line == 3 && left.inputs.size() == 2);
        if (left.inputs.size() == 2) {
            CHECK(left.inputs[0].held && left.inputs[0].device == "keyboard" &&
                  left.inputs[0].input == "GreyLeftArrow");
            CHECK(!left.inputs[1].held && left.inputs[1].input == "Control" && left.inputs[1].line == 5);
        }
        // Its `{` touching the name is the name's.
        CHECK(m.bindings[1].channel == "go_right{" && m.bindings[1].inputs.size() == 1);
        CHECK(m.bindings[1].inputs.size() == 1 && m.bindings[1].inputs[0].input == "205");
    }
    // Left out: a line short of its input, a ninth line, and a `}` after
    // white space, which isn't one; a `}` in a comment is passed over.
    std::vector<int> unread = {10, 11};
    for (int l = 13; l <= 22; ++l)
        unread.push_back(l);
    unread.insert(unread.end(), {25, 26, 27});
    CHECK(m.unread == unread);

    // The keyboard's names in any case, the grey arrows the cursor keys.
    CHECK(keyMapKey("w") == 'w' && keyMapKey("W") == 'w' && keyMapKey("greyuparrow") == key::kUp);
    CHECK(keyMapKey("UpArrow") == key::kKp0 + 8 && keyMapKey("Control") == key::kLCtrl);
    CHECK(keyMapKey("F12") == key::kF1 + 11 && keyMapKey("F13") == 0 && keyMapKey("Key110") == 0);
    CHECK(keyMapKey("One") == '1' && keyMapKey("") == 0);
}

void testConfig() {
    const ConfigFile c = parseConfig("// a comment\r\n"
                                     "g_Speed = 1.5 // fast\r\n"
                                     "G_SPEED = - 2\r\n"
                                     "g_Count = 3 ;\r\n"
                                     "g_Count += 1\r\n"
                                     "g_Count *= 2\r\n"
                                     "g_Name = \"text\"\r\n"
                                     "\r\n"
                                     "KEYS:\r\n"
                                     "g_Speed = 9\r\n"
                                     "not a line\r\n");
    CHECK(c.statements.size() == 8);
    CHECK(c.unread == std::vector<int>({11}));
    const ConfigStatement *speed = c.find("g_speed");
    CHECK(speed && speed->value == "-2" && speed->number && speed->integer && speed->line == 3);
    const ConfigStatement *count = c.find("g_Count");
    CHECK(count && count->value == "3" && count->integer);
    const ConfigStatement *name = c.find("g_Name");
    CHECK(name && !name->number && name->value == "text");
    if (c.statements.size() == 8) {
        CHECK(c.statements[3].kind == ConfigStatement::Kind::kAdd);
        CHECK(c.statements[4].kind == ConfigStatement::Kind::kMultiply);
        CHECK(c.statements[6].kind == ConfigStatement::Kind::kHandler && c.statements[6].name == "KEYS");
        CHECK(c.statements[7].handler == "KEYS" && c.statements[7].value == "9");
    }
    CHECK(c.statements.size() > 0 && c.statements[0].number && !c.statements[0].integer);

    // Numbers as the program makes them: each digit after the point its
    // value times 65536 over 10, 100 and on, cut: 0.3333 is 19660 + 1966
    // + 196 + 19 = 21841 65536ths, 0.9 58982, 2.25 2 and 13107 + 3276.
    CHECK(configNumber("1.5") == 1.5f && configNumber("-2") == -2 && configNumber("0.5") == 0.5f);
    CHECK(configNumber("0.3333") == 21841.0f / 65536 && configNumber("0.9") == 58982.0f / 65536);
    CHECK(configNumber("2.25") == 2 + 16383.0f / 65536 && configNumber("-0.9") == -58982.0f / 65536);
    // After a leading 0 in eights, after 0x in sixteens, neither with a fraction.
    CHECK(configNumber("010") == 8 && configNumber("0x1A") == 26 && configNumber("05.5") == 5);
}

void testGameFiles(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    // A name in two of the item cache's folders is the first folder's; the scan is a folder's files, then its folders'.
    write(game / "odf" / "ships" / "ship.odf", "#include \"base.odf\"\nhull = 30\nloose = 1\n");
    write(game / "odf" / "other" / "ship.odf", "hull = 40\n");
    write(game / "odf" / "other" / "base.odf", "hull = 5\nmass = 2\n#include \"ship.odf\"\n#include \"gone.odf\"\n");
    write(game / "addon" / "extra.odf", "x = 1\n");
    write(game / "Data" / "db.pak", "");
    write(game / "a" / "db.pak", "");
    const std::vector<uint8_t> pak =
        makePak({{"base.odf", "hull = 1\nmass = 3\n", {}}, {"SHIP.ODF", "#include \"base.odf\"\nhull = 20\n", {0}}});
    std::ofstream(game / "db.pak", std::ios::binary)
        .write(reinterpret_cast<const char *>(pak.data()), long(pak.size()));

    GameFiles files;
    CHECK(!files.open(game));
    CHECK(files.pak() && files.usesPak() && files.findByName("DB.PAK") == std::optional<std::string>("db.pak"));
    CHECK(files.findItem("SHIP.odf") == std::optional<std::string>("odf/ships/ship.odf"));
    CHECK(files.findItems("ship.odf").size() == 2 && files.findItems("db.pak").size() == 1 &&
          files.findItem("extra.odf"));
    CHECK(files.find("ODF\\Other\\Base.odf") == std::optional<std::string>("odf/other/base.odf"));
    CHECK(!files.files().empty() && files.files()[0] == "db.pak");

    OdfObject obj;
    CHECK(!files.readOdf("ship", obj) && obj.fromPak);
    CHECK(obj.table.find("hull") && *obj.table.find("hull") == "20" && *obj.table.find("mass") == "3");
    CHECK(obj.files == std::vector<std::string>({"SHIP.ODF", "base.odf"}));
    // A name not ending in "odf" is never the pak's.
    CHECK(!files.readOdf("extra.odf", obj) && !obj.fromPak && files.readOdf("extra.txt", obj));

    // With g_bUsePackFile 0 the loose files are read, their includes found by the item cache.
    write(game / "config.cfg", "g_bUsePackFile = 1\n");
    write(game / "Data" / "myconfig.cfg", "G_BUSEPACKFILE = 0\n");
    CHECK(!files.open(game) && files.pak() && !files.usesPak());
    CHECK(!files.readOdf("SHIP.ODF", obj) && !obj.fromPak);
    CHECK(*obj.table.find("hull") == "30" && *obj.table.find("mass") == "2" && *obj.table.find("loose") == "1");
    CHECK(obj.files == std::vector<std::string>({"odf/ships/ship.odf", "odf/other/base.odf"}));
    // base.odf includes ship.odf, which the cache gives as odf/ships/ship.odf: being read already.
    CHECK(obj.cycles == std::vector<std::string>({"ship.odf"}) &&
          obj.missing == std::vector<std::string>({"gone.odf"}));
    CHECK(!files.readOdf("base", obj) && obj.cycles == std::vector<std::string>({"base.odf"}));
    CHECK(obj.files == std::vector<std::string>({"odf/other/base.odf", "odf/ships/ship.odf"}));

    // A pak that isn't one is an error, not a pak passed over.
    write(game / "db.pak", "junk");
    CHECK(files.open(game));
    CHECK(files.open(tmp / "none"));
    CHECK(itemFolders().size() == 50 && itemFolders()[0] == "." && itemFolders()[20] == "sounds/voiceover/cineractive");
}

test::Case plain(const char *name, void (*fn)()) {
    return {name, [fn](const std::filesystem::path &) { fn(); }};
}

const test::Suite kSuite("stlegacy.unit.data", {
                                                   plain("odf", testOdf),
                                                   plain("odf values", testOdfValues),
                                                   plain("pak", testPak),
                                                   plain("headers", testHeaders),
                                                   plain("database", testDatabase),
                                                   plain("config", testConfig),
                                                   plain("key map", testKeyMap),
                                                   {"game files", testGameFiles},
                                               });

} // namespace
