// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests for translations: string tables written back,
// the mission lists' titles, the adapter's lines and fills, a pack's
// tables written over the game's as a layer, the scripts' lines, and
// letters added to a font.
//
//   reluva-tests newworlds.unit.translation

#include "common/archive.h"
#include "common/own_text.h"
#include "common/translation.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game_files.h"
#include "engines/newworlds/translation.h"
#include "engines/newworlds/ui/game_folder.h"
#include "graphics/truetype.h"

#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/test.h"
#include "tests/support/truetype_writer.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;

namespace {

namespace stdfs = std::filesystem;

void write(const stdfs::path &file, const std::string &text) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

std::string text(const std::vector<uint8_t> &bytes) {
    return {bytes.begin(), bytes.end()};
}

std::string readFile(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void testStringTable(const stdfs::path & /*dir*/) {
    const std::vector<uint8_t> bytes = makeTable({{1, "~TITLE~Power"}, {24, "Stardate"}, {2, ""}});
    StringTable table;
    CHECK(!table.parse(bytes));
    // Unchanged, it's written as it was read.
    CHECK(table.write() == bytes);
    CHECK(table.setText(24, "Sternzeit \xc3\xa9 \xf0\x9f\x96\x96") && !table.setText(3, "none"));
    StringTable again;
    CHECK(!again.parse(table.write()));
    CHECK(again.strings().size() == 3 && again.strings()[1].id == 24);
    // A letter past U+FFFF as a surrogate pair, read back as itself.
    CHECK(*again.find(24) == "Sternzeit \xc3\xa9 \xf0\x9f\x96\x96" && *again.find(1) == "~TITLE~Power");
}

// A game folder: an archive with a mission's table and a font, and the
// two lists.
stdfs::path makeGame(const stdfs::path &dir) {
    const stdfs::path game = dir / "game";
    const std::vector<uint8_t> table = makeTable({{1, " 'Power Corrupts.'"}, {16, "Build a power generator."}});
    Builder b;
    b.add({file(std::string(kPrefix) + "str\\eng\\miss\\fed01.stb", cattag::kStrings,
                std::string(table.begin(), table.end())),
           file(std::string(kPrefix) + "str\\eng\\frend.stb", cattag::kStrings, "not shown")});
    writeArchive(game, b.build());
    write(game / "level.dat", "// comment\r\nF1,2,Power Corrupts\r\n// C9,1,Bonus, with a comma\r\n");
    write(game / "kapla.rse", "F1,2,Power Corrupts\r\nD1,2,Head to Head\r\n");
    return game;
}

void testAdapter(const stdfs::path &dir) {
    const stdfs::path game = makeGame(dir);
    const GameFiles files(game);
    std::unique_ptr<Archive> view;
    CHECK(!textFiles(files, view));
    const std::vector<std::string> names = view->list();
    // The tables of the missions the lists name, not the front end's.
    CHECK(std::count(names.begin(), names.end(), "str/eng/miss/fed01.stb") == 1);
    CHECK(std::none_of(names.begin(), names.end(), [](const std::string &n) { return n == "str/eng/frend.stb"; }));
    CHECK(view->has("level.dat") && view->has("KAPLA.RSE") && view->has(kOwnTextFile));

    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> lines = adapter->text(*view);
    std::map<TranslationKey, std::string> english;
    for (const TranslatableText &line : lines)
        english[line.key] = line.english;
    // A title once, under the first list that has it.
    CHECK(english.at({"level.dat", "F1", ""}) == "Power Corrupts");
    CHECK(english.at({"level.dat", "C9", ""}) == "Bonus, with a comma");
    CHECK(english.at({"kapla.rse", "D1", ""}) == "Head to Head" && !english.count({"kapla.rse", "F1", ""}));
    CHECK(english.at({"str/eng/miss/fed01.stb", "16", ""}) == "Build a power generator.");
    CHECK(english.count({std::string(kOwnTextFile), "Intelligence", ""}) == 1);
    CHECK(adapter->table("str/eng/miss/fed01.stb") == "strings.tsv" && adapter->table("level.dat") == "missions.tsv" &&
          adapter->table(kOwnTextFile) == kOwnTextTable);
    CHECK(adapter->forLanguage("ru")->codePage() == text::CodePage::kUnicode);
    // A made-up page keeps its ~HEADING~ where the game reads it.
    CHECK(madeUpTranslation("~HEAD~text", "fr", adapter->madeUpMarks()).starts_with("~"));

    // Filled: a title in place, line ends and comments kept; one with a
    // line end left out.
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!view->read("level.dat", bytes));
    CHECK(!adapter->fill("level.dat", bytes,
                         {{{"level.dat", "F1", ""}, "Le pouvoir corrompt"}, {{"level.dat", "C9", ""}, "two\nlines"}},
                         out, &filled));
    CHECK(text(out) == "// comment\r\nF1,2,Le pouvoir corrompt\r\n// C9,1,Bonus, with a comma\r\n" && filled == 1);
    CHECK(!view->read("str/eng/miss/fed01.stb", bytes));
    CHECK(!adapter->fill("str/eng/miss/fed01.stb", bytes, {{{"str/eng/miss/fed01.stb", "16", ""}, "Bâtir"}}, out,
                         &filled));
    StringTable table;
    CHECK(!table.parse(out) && *table.find(16) == "Bâtir" && *table.find(1) == " 'Power Corrupts.'" && filled == 1);
}

void testTranslateFiles(const stdfs::path &dir) {
    const stdfs::path game = makeGame(dir);
    const stdfs::path pack = dir / "pack";
    write(pack / "reluva.mod.ini", "[mod]\nschema = 1\nid = newworlds-fr\nname = New Worlds (fr)\nversion = 1\n"
                                   "type = translation\n\n[compatibility]\nengine = newworlds\ngame = newworlds\n\n"
                                   "[translation]\nlanguage = fr\n");
    write(pack / "missions.tsv", "file\tkey\tcolumn\tenglish\ttranslation\n"
                                 "level.dat\tF1\t\tPower Corrupts\tLe pouvoir corrompt\n"
                                 "kapla.rse\tD1\t\tHead to Head\tFace \xc3\xa0 face\n");
    write(pack / "strings.tsv", "file\tkey\tcolumn\tenglish\ttranslation\n"
                                "str/eng/miss/fed01.stb\t16\t\tBuild a power generator.\tB\xc3\xa2tir un g\xc3\xa9n\xc3"
                                "\xa9rateur.\n");
    write(pack / "reluva.tsv", "file\tkey\tcolumn\tenglish\ttranslation\n"
                               "reluva.txt\tIntelligence\t\tIntelligence\tRenseignement\n");

    GameFiles files(game);
    TranslatedText translated;
    std::vector<std::string> told;
    const stdfs::path folder = dir / "translation";
    CHECK(!translateFiles(files, nullptr, pack, folder, translated, &told));
    CHECK(translated.translated && !told.empty());
    // The pack's letters past ASCII, for the fonts.
    const std::set<uint32_t> letters = {0xe0, 0xe2, 0xe9};
    CHECK(translated.letters == letters);
    // Written as a layer over the game's: both lists, the table by its
    // name in the archive.
    CHECK(files.layers().size() == 1 && files.layers()[0].folder == folder);
    CHECK(readFile(folder / "level.dat").find("F1,2,Le pouvoir corrompt\r\n") != std::string::npos);
    CHECK(readFile(folder / "kapla.rse") == "F1,2,Le pouvoir corrompt\r\nD1,2,Face \xc3\xa0 face\r\n");
    Archives archives;
    CHECK(!openArchives(files, archives));
    std::vector<uint8_t> bytes;
    CHECK(!archives[0]->read(*archives[0]->find("str/eng/miss/fed01.stb"), bytes));
    StringTable table;
    CHECK(!table.parse(bytes) && *table.find(16) == "B\xc3\xa2tir un g\xc3\xa9n\xc3\xa9rateur.");
    CHECK(readLevels(files).at(0).title == "Le pouvoir corrompt");

    // The scripts' lines, as a run says them.
    const MissionScript *f1 = findMissionScript("F1", 'F');
    CHECK(f1 != nullptr);
    MissionRun run(*f1, findMissionScript("generic", 'F'));
    bool said = false;
    std::vector<MissionRun::Output> out = run.fire({"start", {}});
    for (int t = 0; t < 30 && !said; ++t) {
        for (const MissionRun::Output &o : out)
            said = said || (o.kind == MissionRun::Output::kMessage && o.sender == "Renseignement");
        out = run.advance(1);
    }
    CHECK(said);
    setScriptWords({});

    // Without a pack, nothing.
    GameFiles plain(game);
    TranslatedText none;
    CHECK(!translateFiles(plain, nullptr, {}, dir / "none", none) && !none.translated && plain.layers().empty());
}

void testFontLetters(const stdfs::path & /*dir*/) {
    // Two glyphs, ' ' and '!', each 2x4, in a 4x4 image.
    std::vector<uint8_t> b(std::begin("FONTPROP"), std::end("FONTPROP") - 1);
    put16(b, 32);
    put16(b, 2);
    put32(b, 2);
    put32(b, 4);
    put32(b, 0);
    for (uint32_t v : {0u, 0u, 2u, 4u, 2u, 0u, 2u, 4u})
        put32(b, v);
    GameFont font;
    CHECK(!parseFif(b, font) && !setFontImage(textureBytes(4, 4), font));
    // Cells mostly 1 where nothing is drawn, as fe5pt's are: that's its clear.
    std::fill(font.coverage.begin(), font.coverage.end(), uint8_t(1));
    font.coverage[2] = font.coverage[6] = 255;
    const auto own = font.letters();
    CHECK(own->glyph('!') && own->glyph('!')->width == 2 && !own->glyph('a'));
    CHECK(own->clear() == 1);

    BitmapGlyph wide{3, 4, std::vector<uint8_t>(12, 200)};
    font.addLetters({{0x416, wide}, {'!', wide}});
    // Its own glyph kept, the new one in a row below the image, as wide
    // as it was.
    CHECK(font.added.size() == 1 && font.glyph('!')->width == 2);
    const GameFont::Glyph *zhe = font.glyph(0x416);
    CHECK(zhe && zhe->width == 3 && zhe->y == 4 && font.imageWidth == 4 && font.imageHeight == 8);
    CHECK(font.coverage[size_t(zhe->y) * 4 + size_t(zhe->x)] == 200);
    CHECK(font.textWidth("\xd0\x96!") == 5);
}

// A font of every glyph from ' ' to 'z', each a 2x4 cell: 'a' to 'z' the
// capitals' one, as fe5pt's are, or a blank one of their own.
GameFont caseFont(bool ownSmall) {
    std::vector<uint8_t> b(std::begin("FONTPROP"), std::end("FONTPROP") - 1);
    put16(b, 32);
    put16(b, 'z' - 32 + 1);
    put32(b, 2);
    put32(b, 4);
    put32(b, 0);
    for (uint32_t c = 32; c <= 'z'; c++)
        for (uint32_t v : {ownSmall && c >= 'a' ? 2u : 0u, 0u, 2u, 4u})
            put32(b, v);
    GameFont font;
    CHECK(!parseFif(b, font) && !setFontImage(textureBytes(6, 4), font));
    // The capitals' cell an I three rows high, the rest clear (1, as fe5pt's).
    for (size_t i = 0; i < font.coverage.size(); i++)
        font.coverage[i] = i % 6 == 0 && i / 6 < 3 ? 255 : 1;
    return font;
}

// A letter made of the pack's font.ttf for a font whose small letters are
// its capitals is made as its capital: ж as Ж, which the TrueType draws
// taller.
void testMadeCapitals(const stdfs::path & /*dir*/) {
    std::vector<test::TestGlyph> glyphs;
    std::vector<uint32_t> codes = test::asciiLetters();
    codes.push_back(0x416);
    codes.push_back(0x436);
    for (const uint32_t c : codes) {
        const int top = c == 0x436 ? 350 : 700;
        glyphs.push_back({{{50, 0}, {50, top}, {450, top}, {450, 0}}, {3}, {}, 500});
    }
    auto ttf = std::make_shared<ttf::Font>();
    CHECK(!ttf->load(test::testFont(glyphs, {}, {}, {}, codes, 800, -200)));
    const TranslatedText text{true, ttf, {0x416, 0x436}};
    for (const bool ownSmall : {false, true}) {
        GameFont font = caseFont(ownSmall);
        addPackLetters(font, text);
        const auto pixels = [&font](uint32_t letter) {
            std::vector<uint8_t> out;
            if (const GameFont::Glyph *g = font.glyph(letter))
                for (int y = 0; y < g->height; ++y)
                    for (int x = 0; x < g->width; ++x)
                        out.push_back(font.coverage[size_t(g->y + y) * size_t(font.imageWidth) + size_t(g->x + x)]);
            return out;
        };
        const std::vector<uint8_t> capital = pixels(0x416);
        CHECK(!capital.empty() && (capital == pixels(0x436)) == !ownSmall);
    }
}

// `n` words of four letters, a space apart: 10n - 2 pixels in overlongFont.
std::string words(int n) {
    std::string out;
    for (int i = 0; i < n; i++)
        out += i ? " AAAA" : "AAAA";
    return out;
}

// fe5pt as two-pixel glyphs from ' ' to 'z' in lines 12 high: a briefing
// page holds 9 lines, a message 2 under its sender, an objective's row 3.
std::vector<uint8_t> overlongFont() {
    std::vector<uint8_t> b(std::begin("FONTPROP"), std::end("FONTPROP") - 1);
    put16(b, 32);
    put16(b, 'z' - 32 + 1);
    put32(b, 10);
    put32(b, 12);
    put32(b, 0);
    for (uint32_t c = 32; c <= 'z'; c++)
        for (uint32_t v : {0u, 0u, 2u, 4u})
            put32(b, v);
    return b;
}

// Each line held to the room the game gives it: a briefing page's heading
// and text where a step shows it, an objective's row, a message and its
// sender; the English, and a page no step shows, not told.
void testOverlong(const stdfs::path &dir) {
    const std::vector<BriefingStep> steps = briefingScript("F1", 'F', StringTable{}, {});
    std::vector<uint32_t> shown;
    for (const BriefingStep &st : steps)
        if (st.page && std::find(shown.begin(), shown.end(), st.page) == shown.end())
            shown.push_back(st.page);
    CHECK(shown.size() >= 2);
    if (shown.size() < 2)
        return;
    const std::string first = std::to_string(shown[0]);
    const std::string second = std::to_string(shown[1]);
    const std::vector<uint8_t> table = makeTable({{1, "Power Corrupts"},
                                                  {shown[0], "~HEADING~Text."},
                                                  {shown[1], "~OTHER~Text."},
                                                  {16, "Build a power generator."},
                                                  {99, "~MISSION FAIL~Not shown."}});
    const std::vector<uint8_t> fif = overlongFont();
    const std::vector<uint8_t> fbp = textureBytes(2, 4);
    const stdfs::path game = dir / "game";
    Builder b;
    b.add({file(std::string(kPrefix) + "str\\eng\\miss\\fed01.stb", cattag::kStrings,
                std::string(table.begin(), table.end())),
           container(cattag::kFontSet,
                     {container(cattag::kFontPart, {file(std::string(kPrefix) + "fnt\\fe5pt.fif", cattag::kFif,
                                                         std::string(fif.begin(), fif.end())),
                                                    file(std::string(kPrefix) + "fnt\\fe5pt.fbp", cattag::kTexture,
                                                         std::string(fbp.begin(), fbp.end()))})})});
    writeArchive(game, b.build());
    write(game / "level.dat", "F1,2,Power Corrupts\r\n//C9,2,(Bonus Federation Mission) \"Slaver's Run\"\r\n");
    const GameFiles files(game);
    std::unique_ptr<Archive> view;
    CHECK(!textFiles(files, view));
    const auto adapter = translationAdapter();
    const ScriptMessage said = scriptMessages().front();
    const std::string own(kOwnTextFile);
    auto told = [&](const std::map<TranslationKey, std::string> &applied) {
        std::map<TranslationKey, std::string> out;
        for (const TranslationOverflow &o : adapter->overlong(*view, {}, applied))
            out[o.key] = o.detail;
        return out;
    };

    // One line too many, or a pixel too wide, against what just fits.
    const std::map<TranslationKey, std::string> fits = {
        {{"str/eng/miss/fed01.stb", first, ""}, "~" + std::string(80, 'A') + "~" + words(9 * 16)},
        {{"str/eng/miss/fed01.stb", "16", ""}, "Build"},
        {{own, said.sender, ""}, std::string(115, 'A')},
        {{own, said.text, ""}, words(2 * 23)},
        {{"str/eng/miss/fed01.stb", "99", ""}, "~MISSION FAIL~" + words(300)}};
    CHECK(told(fits).empty());
    const std::map<TranslationKey, std::string> over = {
        {{"str/eng/miss/fed01.stb", first, ""}, "~" + std::string(81, 'A') + "~Text."},
        {{"str/eng/miss/fed01.stb", second, ""}, "~OTHER~" + words(9 * 16 + 1)},
        {{"str/eng/miss/fed01.stb", "16", ""}, words(100)},
        {{own, said.sender, ""}, std::string(116, 'A')},
        {{own, said.text, ""}, words(2 * 23 + 1)}};
    const std::map<TranslationKey, std::string> found = told(over);
    CHECK(found.size() == 5);
    CHECK(found.count({"str/eng/miss/fed01.stb", first, ""}) &&
          found.at({"str/eng/miss/fed01.stb", first, ""}).starts_with("162 pixels wide in a briefing page's heading"));
    CHECK(found.count({"str/eng/miss/fed01.stb", second, ""}) &&
          found.at({"str/eng/miss/fed01.stb", second, ""}).ends_with("takes 10 lines, which hold 9"));
    CHECK(found.count({"str/eng/miss/fed01.stb", "16", ""}) &&
          found.at({"str/eng/miss/fed01.stb", "16", ""}).ends_with("row on COMMAND, which holds 3"));
    CHECK(found.count({own, said.sender, ""}) &&
          found.at({own, said.sender, ""}).starts_with("234 pixels wide as a message's sender"));
    CHECK(found.count({own, said.text, ""}) &&
          found.at({own, said.text, ""}) == "3 lines in a message on COMMUNICATIONS, which holds 2");
    // A fill-in as wide as it's said: three digits for a position, where
    // the line before it is 226 pixels and the room 232.
    std::string withPosition;
    for (const ScriptMessage &m : scriptMessages())
        if (m.text.find("{a}") != std::string::npos)
            withPosition = m.text;
    CHECK(!withPosition.empty());
    CHECK(told({{{own, withPosition, ""}, words(45) + " AAA {a}"}}).size() == 1);
    CHECK(told({{{own, withPosition, ""}, words(45) + " AAA {b"}}).empty());

    // {1} as the names its event gives it: 21 words on the second line
    // leave 24 pixels, which "{1}" fits but "Construction yard advanced"
    // doesn't.
    CHECK(fillInNames("hub-destroyed") == (std::vector<std::string>{"Federation", "Klingon", "Romulan", "Rival"}));
    const std::vector<std::string> built = fillInNames("built");
    CHECK(std::find(built.begin(), built.end(), "Construction yard advanced") != built.end() &&
          std::find(built.begin(), built.end(), "Advanced photon artillery") != built.end());
    CHECK(fillInNames("power-low").empty());
    std::string withName;
    for (const ScriptMessage &m : scriptMessages())
        if (m.event == "built" && m.text.find("{1}") != std::string::npos)
            withName = m.text;
    CHECK(!withName.empty());
    const std::map<TranslationKey, std::string> named = told({{{own, withName, ""}, words(44) + " {1}"}});
    CHECK(named.size() == 1 && named.begin()->second.starts_with("3 lines in a message on COMMUNICATIONS, which "
                                                                 "holds 2, with {1} as "));
    CHECK(told({{{own, withName, ""}, words(44) + " AAA"}}).empty());

    // A scripted mission's title in capitals on COMMAND: 265 pixels from
    // x + 55. (No STNW.exe here, so no list to hold it to.)
    CHECK(findMissionScript("F1", 'F'));
    CHECK(told({{{"level.dat", "F1", ""}, std::string(132, 'a')}}).empty());
    const std::map<TranslationKey, std::string> title = told({{{"level.dat", "F1", ""}, std::string(133, 'a')}});
    CHECK(title.size() == 1 &&
          title.begin()->second == "266 pixels wide as the mission's title on COMMAND, which has 265");
    // A mission left out with "//" is in no list and can't be played, though it has a script.
    CHECK(findMissionScript("C9", 'F'));
    CHECK(told({{{"level.dat", "C9", ""}, std::string(133, 'a')}}).empty());
}

} // namespace

static const reluva::test::Suite kSuite("newworlds.unit.translation", {{"string table", testStringTable},
                                                                       {"adapter", testAdapter},
                                                                       {"translate files", testTranslateFiles},
                                                                       {"font letters", testFontLetters},
                                                                       {"made capitals", testMadeCapitals},
                                                                       {"too long", testOverlong}});
