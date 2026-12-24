// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: class files, missions, settings,
// catalogs and fonts.

#include "engines/starfighter/formats/block_text.h"
#include "engines/starfighter/formats/class_file.h"
#include "engines/starfighter/formats/tables.h"

#include "tests/engines/starfighter/install.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::starfighter;

namespace {

void testClasses() {
    test::Bytes out;
    out.nul("LucasArts Class File").dword(0x0100041a).nul("CTank").nul("CGroundUnit").nul("tank.pmdl");
    out.byte(1).nul("cgroundunit").byte(4);
    out.nul("ai").word(3).byte(1).nul("tank.ai");
    out.nul("speed").word(2).byte(10).number(2.5f);
    out.nul("small").word(4).byte(3).byte(1);
    out.nul("points").word(1).byte(8).dword(80);
    out.byte(1).nul("lasers").byte(1).nul("main").nul("WLaser").nul("e_laser").byte(0);
    const std::vector<uint8_t> whole = out.bytes();
    ClassFile c;
    CHECK(!readClassFile(whole, c) && !c.weapon && c.name == "CTank" && c.parent == "CGroundUnit");
    CHECK(c.model == "tank.pmdl" && c.levels.size() == 1 && c.levels[0].settings.size() == 4);
    std::string all;
    for (const ClassFile::Setting &setting : c.levels[0].settings)
        all += setting.shown() + " ";
    CHECK(all == "tank.ai 2.5 true 80 ");
    CHECK(c.weapons.size() == 1 && c.weapons[0].group == "lasers" && c.weapons[0].mount == "e_laser");
    for (size_t n = 0; n < whole.size(); ++n)
        CHECK(readClassFile(std::span(whole).first(n), c));

    test::Bytes weapon;
    weapon.nul("LucasArts Class File").dword(0x0200041a).nul("WLaser").nul("WBase").byte(0);
    weapon.byte(1).nul("damage").word(2).byte(10).number(7);
    CHECK(!readClassFile(weapon.bytes(), c) && c.weapon && c.levels[1].settings[0].shown() == "7");
    weapon.byte(0);
    CHECK(readClassFile(weapon.bytes(), c));
}

void testBlocks() {
    std::vector<Block> blocks;
    CHECK(!readBlocks("# a comment\r\nLoadScene { filename \"A.scene\" }\r\n"
                      "CreateInstance {\n  position [ 1 -2.5 3e1 ] // where\n  Name \"say \\\"hi\\\"\"\n}\n"
                      "OnEvent { actions [ ScriptAction { script \"a\" \"b\" } Other { } ]\n  When { x 1 } }",
                      blocks));
    CHECK(blocks.size() == 3 && blocks[0].word("filename") == "A.scene");
    CHECK(blocks[1].numbers("position") == std::vector<float>({1, -2.5f, 30}));
    CHECK(blocks[1].word("name") == "say \"hi\"" && blocks[1].word("none").empty() && !blocks[1].field("none"));
    const Block::Field *actions = blocks[2].field("actions");
    CHECK(actions && actions->blocks.size() == 2 && actions->blocks[0].field("script")->words.size() == 2);
    CHECK(blocks[2].field("when")->blocks[0].word("x") == "1");
    for (const char *bad : {"A {", "A { b [ 1 }", "A { b }", "A b", "}", "A { b \"c }", "A { b ] }", "[ ]"})
        CHECK(readBlocks(bad, blocks) && blocks.empty());
    CHECK(readBlocks("A { }\n\nB", blocks).message.starts_with("line 3"));
    // Deeper than any stack should follow.
    std::string deep = "A {";
    for (int i = 0; i < 100000; ++i)
        deep += " b [";
    CHECK(readBlocks(deep, blocks));
    CHECK(!readBlocks("", blocks));
}

void testTables() {
    Settings settings;
    CHECK(!readSettings("// one\r\nSky = a b.pmdl // two\r\nfog=1\r\nFog = 2\r\nNone =\r\n", settings));
    CHECK(settings.values.size() == 4 && settings.value("sky") == "a b.pmdl" && settings.value("FOG") == "2");
    CHECK(readSettings("a = 1\r\nb\r\n", settings).message.starts_with("line 2") && settings.values.empty());

    std::vector<CatalogItem> items;
    const std::string head = "\"ItemID\",\"Text\"\r\n";
    CHECK(!readCatalog(head + "HI,\"Well, hello\",hi01,1,2,1,100,0,-5,TRUE,1,2.5\r\n\r\n", items) && items.size() == 1);
    CHECK(items[0].text == "Well, hello" && items[0].sound == "hi01" && items[0].balance == -5);
    CHECK(items[0].pausable && items[0].priority == 2 && items[0].queued && items[0].timeout == 2.5f);
    CHECK(!readCatalog("LOOP,,loop,0,0,0,100,0,0,0,0,0\r\n", items) && items.size() == 1 && items[0].loops == 0);
    CHECK(readCatalog(head + "HI,hello\r\n", items) && items.empty() && !readCatalog("", items));

    Font font;
    const std::string made = "FileType = font\r\nHeight = 12\r\nNumTextures = 1\r\nTexture1 = a.tga\r\n";
    CHECK(!readFont(made + "Char65 = 0,1,7,-1,0.0,0.25,0.5,0.75\r\n", font) && font.height == 12);
    CHECK(font.letters.size() == 1 && font.letters[0].code == 65 && font.letters[0].width == 7);
    CHECK(font.letters[0].after == -1 && font.letters[0].bottom == 0.75f);
    CHECK(readFont(made + "Char65 = 1,1,7,-1,0,0,1,1\r\n", font) && readFont(made + "Char65 = 0,1\r\n", font));
    CHECK(readFont("a = b\r\n", font));
}

} // namespace

static const reluva::test::Suite kSuite("starfighter.unit.texts",
                                        {
                                            {"classes", [](const std::filesystem::path &) { testClasses(); }},
                                            {"blocks", [](const std::filesystem::path &) { testBlocks(); }},
                                            {"tables", [](const std::filesystem::path &) { testTables(); }},
                                        });
