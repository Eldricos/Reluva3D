// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A translation pack over Orient Express's text (T3, awe/translation.h):
// the lines its tables hold, their Translation cells filled as the game
// reads them, above the profile's mods; And Then There Were None's (T9)
// written over its English.
//
//   reluva-tests awe.unit.translation

#include "engines/awe/content.h"
#include "engines/awe/formats/tables.h"
#include "engines/awe/games.h"
#include "engines/awe/translation.h"
#include "engines/registry.h"
#include "common/text.h"

#include "tests/support/content_fixture.h"
#include "tests/support/truetype_writer.h"

#include <algorithm>
#include <tuple>

using namespace reluva;
using namespace reluva::test;
using namespace reluva::awe;

namespace {

namespace stdfs = std::filesystem;

// A table as the game's are saved: UTF-16 with its mark, CRLF.
std::string utf16(const std::string &utf8) {
    std::string out = "\xff\xfe";
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t c = text::nextUtf8(utf8, i);
        out += char(c & 0xff);
        out += char(c >> 8);
    }
    return out;
}

std::string table(const std::vector<std::string> &rows) {
    std::string text;
    for (const auto &row : rows)
        text += row + "\r\n";
    return utf16(text);
}

const std::vector<std::string> kItems = {
    "Item Name\tIn-game Item Description\tTranslation\tExamine Description\tTranslation",
    "knife\tA knife.\t0\t\"Sharp, and clean.\"\t0",
    "rope\tA rope.\t0\t0\t0",
    "\t\t\t\t",
    "key\tA key.",
};

const std::vector<std::string> kDialogue = {
    "Name\tAct\tConver.\tThread\tNest\tSpeaker\tTarget\tLine\tLine Translation\tCondition",
    "dia_mary\t01a\ta\t1\t0\tmary\tpoirot\tGood evening.\t0\t0",
    "dia_mary\t01a\ta\t1\t0\tpoirot\tmary\tGood evening, mademoiselle.\t0\t0",
    "dia_mary\t01a\ta\t2\t0\tmary\tpoirot\tGoodbye.\t0\t0",
};

void writeGame(const stdfs::path &game) {
    writeFile(game / "Text" / "itemlist.txt", table(kItems));
    writeFile(game / "Text" / "Dialogue" / "Act01a.txt", table(kDialogue));
    writeFile(game / "Text" / "acts.txt", table({"Act\tEvent", "01a\tscene start"}));
    writeFile(game / "Sound" / "list.txt", table({"Tag\tText\tTranslation", "a\tNot text\t0"}));
}

TranslatableText find(const std::vector<TranslatableText> &lines, const std::string &key, const std::string &column) {
    for (const auto &line : lines)
        if (line.key.key == key && line.key.column == column)
            return line;
    return {};
}

// Every column of text, each row keyed by what names it.
void testText(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    DirectoryArchive files;
    CHECK(!files.open(tmp / "game"));
    const auto lines = translatableText(files);
    CHECK(lines.size() == 7);
    CHECK(find(lines, "knife", "In-game Item Description").english == "A knife.");
    CHECK(find(lines, "knife", "Examine Description").english == "Sharp, and clean.");
    CHECK(find(lines, "knife", "In-game Item Description").key.file == "text/itemlist.txt");
    CHECK(find(lines, "knife", "In-game Item Description").font == "inventory item descriptions");
    // "0" is no text; a row that stops short of its Translation is still one.
    CHECK(find(lines, "rope", "Examine Description").key.key.empty());
    CHECK(find(lines, "key", "In-game Item Description").english == "A key.");
    // Lines of one thread by their place in it.
    CHECK(find(lines, "dia_mary / a / 1 / 0", "Line").english == "Good evening.");
    CHECK(find(lines, "dia_mary / a / 1 / 0 #2", "Line").english == "Good evening, mademoiselle.");
    CHECK(find(lines, "dia_mary / a / 2 / 0", "Line").font == "dialogue");
}

// A print card's Flipped Description names the card it matches, which
// the magnifier compares: not a line. An item's name shown is.
void testPrints(const stdfs::path &tmp) {
    writeFile(tmp / "game" / "Text" / "itemlist.txt",
              table({"Item Name\tIn-game Item Description\tTranslation\tFlipped Description\tTranslation",
                     "printsill\tWindow Sill\t0\tprintFoscarelli\t0",
                     "printfoscarelli\tFoscarelli's print\t0\tIt is smudged.\t0", "gun\tGun\t0\tprintsill\t0",
                     "rope\tprintsill\t0\t0\t0"}));
    DirectoryArchive files;
    CHECK(!files.open(tmp / "game"));
    const auto lines = translatableText(files);
    CHECK(find(lines, "printsill", "Flipped Description").key.key.empty());
    CHECK(find(lines, "gun", "Flipped Description").key.key.empty());
    CHECK(find(lines, "printfoscarelli", "Flipped Description").english == "It is smudged.");
    CHECK(find(lines, "gun", "In-game Item Description").english == "Gun");
    // A name in another column is text.
    CHECK(find(lines, "rope", "In-game Item Description").english == "printsill");
    CHECK(lines.size() == 5);
}

// A clipping's photograph is named by its file: not a line.
void testClippingPhotographs(const stdfs::path &tmp) {
    writeFile(tmp / "clip" / "Text" / "Scrapbook" / "clippings.txt",
              table({"Name\tEntry\tTranslation", "Taylor\t1 February 1922\t0", "\tMurder!\t0", "\tA director shot\t0",
                     "\ttaylor.JPG\t0", "\tWilliam Taylor\t0"}));
    DirectoryArchive files;
    CHECK(!files.open(tmp / "clip"));
    const auto lines = translatableText(files);
    bool photograph = false;
    for (const auto &line : lines)
        photograph = photograph || line.english == "taylor.JPG";
    CHECK(!photograph);
    CHECK(lines.size() == 4);
}

std::map<TranslationKey, std::string> applied() {
    return {
        {{"text/itemlist.txt", "knife", "In-game Item Description"}, "Un couteau."},
        {{"text/itemlist.txt", "knife", "Examine Description"}, "Tranchant, et \"propre\".\nVraiment."},
        {{"text/itemlist.txt", "key", "In-game Item Description"}, "Une clé."},
        {{"text/dialogue/act01a.txt", "dia_mary / a / 1 / 0 #2", "Line"}, "Bonsoir, mademoiselle."},
    };
}

// The cells filled as the game reads them, the rest as they were.
void testFill(const stdfs::path &) {
    std::vector<uint8_t> out;
    size_t filled = 0;
    const std::string items = table(kItems);
    CHECK(succeeded(fillTranslations("text/itemlist.txt", {items.begin(), items.end()}, applied(), out, &filled)));
    CHECK(filled == 3);
    const Table t = parseTable(decodeText(out));
    CHECK(t.headings.size() == 5 && t.rows.size() == 3);
    CHECK(t.cell(0, 1) == "A knife." && t.cell(0, 2) == "Un couteau." && t.cell(0, 3) == "Sharp, and clean.");
    CHECK(t.cell(0, 4) == "Tranchant, et \"propre\".\nVraiment.");
    CHECK(t.cell(1, 2) == "0" && t.cell(2, 0) == "key" && t.cell(2, 2) == "Une clé.");
    // Nothing for the table: byte for byte as it was.
    const std::string acts = table({"Act\tEvent", "01a\tscene start"});
    CHECK(succeeded(fillTranslations("text/acts.txt", {acts.begin(), acts.end()}, applied(), out, &filled)));
    CHECK(filled == 0 && std::string(out.begin(), out.end()) == acts);
    const std::string dialogue = table(kDialogue);
    CHECK(succeeded(
        fillTranslations("text/dialogue/act01a.txt", {dialogue.begin(), dialogue.end()}, applied(), out, &filled)));
    const Table d = parseTable(decodeText(out));
    CHECK(filled == 1 && d.cell(0, 8) == "0" && d.cell(1, 8) == "Bonsoir, mademoiselle." && d.cell(1, 9) == "0");
    // Only those bytes changed.
    std::string expected;
    for (const auto &row : kDialogue)
        expected += row + "\r\n";
    const std::string was = "mademoiselle.\t0\t0";
    expected.replace(expected.find(was), was.size(), "mademoiselle.\t\"Bonsoir, mademoiselle.\"\t0");
    CHECK(std::string(out.begin(), out.end()) == utf16(expected));
}

// A profile's translation as Orient Express starts: over its mods, its
// out-of-date lines told.
void testSession(const stdfs::path &tmp) {
    ContentFixture fixture(tmp, "awe", "motoe", "Orient Express");
    writeGame(fixture.game);
    // A mod that changes the rope's description, and the key's.
    writeFile(fixture.mods / "beta" / "Text" / "itemlist.txt",
              table({kItems[0], kItems[1], "rope\tA long rope.\t0\t0\t0", "key\tA brass key."}));
    writeFile(fixture.mods / "french" / "reluva.mod.ini",
              "[mod]\nschema=1\nname=Français\ntype=translation\n[compatibility]\nengine=awe\ngame=motoe\n"
              "[translation]\nlanguage=fr\n");
    writeFile(fixture.mods / "french" / "items.tsv",
              "file\tkey\tcolumn\tenglish\ttranslation\n"
              "Text\\itemlist.txt\tknife\tIn-game Item Description\tA knife.\tUn couteau.\n"
              "Text\\itemlist.txt\tkey\tIn-game Item Description\tA key.\tUne clé.\n"
              "Text\\itemlist.txt\tlamp\tIn-game Item Description\tA lamp.\tUne lampe.\n");
    std::string french;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "french", french)));
    CHECK(succeeded(fixture.manager.setTranslation(fixture.profile, french)));
    const MetaEngine *meta = findEngine("awe");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "awe";
    target.gameId = "motoe";
    target.description = target.target = fixture.target;
    target.path = fixture.game;
    target.savePath = fixture.game.parent_path() / "saves";
    CHECK(meta->contentGame(target).support.translations);
    const auto session = fixture.startGame(meta->contentGame(target));
    CHECK(session && session->translation());
    if (!session)
        return;
    target.content = session;
    std::unique_ptr<Archive> files;
    std::vector<std::string> log;
    CHECK(succeeded(awe::openTargetFiles(awe::findGame("motoe"), target, files, &log)) && files);
    if (!files)
        return;
    std::vector<uint8_t> data;
    CHECK(succeeded(files->read("TEXT/ITEMLIST.TXT", data)));
    const Table t = parseTable(decodeText(data));
    CHECK(t.cell(0, 2) == "Un couteau." && t.cell(1, 1) == "A long rope." && t.cell(1, 2) == "0");
    // The mod changed the key's English since: shown as the mod has it.
    CHECK(t.cell(2, 1) == "A brass key." && t.cell(2, 2).empty());
    CHECK(std::count_if(log.begin(), log.end(), [](const std::string &line) {
              return line.find("Français (fr), 1 of the game's 7 lines shown") != std::string::npos;
          }) == 1);
    CHECK(std::count_if(log.begin(), log.end(), [](const std::string &line) {
              return line.find("1 lines out of date") != std::string::npos;
          }) == 1);
    CHECK(std::count_if(log.begin(), log.end(), [](const std::string &line) {
              return line.find("1 lines for text the game doesn't have") != std::string::npos;
          }) == 1);
    // A table it doesn't translate is the mods' own.
    CHECK(succeeded(files->read("text/acts.txt", data)) &&
          std::string(data.begin(), data.end()) == table({"Act\tEvent", "01a\tscene start"}));
}

// A pack brought up to the game: its own lines kept as they are, the
// game's others added untranslated, each in its table.
void testExport(const stdfs::path &) {
    const TranslationKey knife{"text/itemlist.txt", "knife", "Examine Description"};
    const TranslationKey line{"text/dialogue/act01a.txt", "dia_mary / a / 1 / 0", "Line"};
    const TranslationKey gone{"text/itemlist.txt", "lamp", "Examine Description"};
    const std::vector<TranslatableText> game = {
        {knife, "Sharp.", ""},
        {line, "Good evening.", "dialogue"},
        {{"text/movies/intro.txt", "intro / a / a / a", "Line"}, "Istanbul.", ""},
        {{"text/scrapbook/clues.txt", "c1", "Text"}, "A clue.", ""},
        {{"text/navigation.txt", "salon", "Text"}, "To Salon Car", ""},
        {{"text/interface.txt", "quit2", "Text"}, "Quit program?", ""},
        {{"text/other.txt", "x", "Text"}, "Other.", ""}};
    // Its knife made from older English, and a line for an item gone.
    const std::vector<TranslationLine> pack = {{knife, "Sharp!", "Tranchant !", "items.tsv", 2},
                                               {gone, "A lamp.", "Une lampe.", "items.tsv", 3}};
    const auto adapter = translationAdapter(*findGame("motoe"));
    const auto out = exportTranslation(*adapter, game, pack);
    CHECK(out.size() == 8);
    if (out.size() != 8)
        return;
    CHECK(out[0].english == "Sharp!" && out[0].translation == "Tranchant !");
    CHECK(out[1].key == gone && out[1].translation == "Une lampe.");
    CHECK(out[2].key == line && out[2].english == "Good evening." && out[2].translation.empty());
    const std::vector<std::string> tables = {"dialogue.tsv", "movies.tsv",    "journal.tsv",
                                             "exits.tsv",    "interface.tsv", "text.tsv"};
    for (size_t i = 0; i < tables.size(); i++)
        CHECK(out[i + 2].table == tables[i]);
    // Brought up again: nothing new.
    CHECK(exportTranslation(*adapter, game, out).size() == out.size());
}

// Too long for its place: more rows than the game's own lines take, or a
// label wider than its own.
void testLength(const stdfs::path &) {
    const auto key = [](const std::string &name, const std::string &file) {
        return TranslationKey{file, name, "Text"};
    };
    const std::vector<TranslatableText> game = {
        {key("a", "text/dialogue/a.txt"), "Two rows of words.", "dialogue"},
        {key("b", "text/dialogue/a.txt"), "One row.", "dialogue"},
        {key("c", "text/navigation.txt"), "To Salon Car", "location descriptions"},
        {key("d", "text/navigation.txt"), "Out", "location descriptions"},
        {key("e", "text/itemlist.txt"), "Knife", "inventory item descriptions"}};
    // A row for every ten letters; a pixel for each.
    TranslationMeasure measure;
    measure.dialogueRows = [](const std::string &text) { return int(text.size() + 9) / 10; };
    measure.exitWidth = [](const std::string &text) { return int(text.size()); };
    const std::map<TranslationKey, std::string> applied = {
        {key("a", "text/dialogue/a.txt"), "Deux rangs, ici."},               // 2 rows: as many as the game's
        {key("b", "text/dialogue/a.txt"), "Trois rangs de mots, ici."},      // 3
        {key("c", "text/navigation.txt"), "Vers le salon"},                  // 13 > 12
        {key("d", "text/navigation.txt"), "Sortie"},                         // 6, fits
        {key("e", "text/itemlist.txt"), "Un couteau bien plus long que ça"}, // not measured
    };
    const auto out = overlongTranslations(game, applied, measure);
    CHECK(out.size() == 2);
    if (out.size() == 2) {
        CHECK(out[0].key == key("b", "text/dialogue/a.txt") &&
              out[0].detail == "3 rows; the game's lines take at most 2");
        CHECK(out[1].key == key("c", "text/navigation.txt") &&
              out[1].detail == "13 pixels wide; the game's labels at most 12");
    }
    // A font the game hasn't got: nothing measured.
    CHECK(overlongTranslations(game, applied, {}).empty());
}

// A pack's font read in place of the game's of the same name, and only
// those: a font the game hasn't got is one no row of fonts.txt names.
void testFonts(const stdfs::path &tmp) {
    writeFile(tmp / "game" / "Interface" / "Fonts" / "calist.ttf", "the game's");
    writeFile(tmp / "game" / "Interface" / "Fonts" / "arial.ttf", "the game's");
    writeFile(tmp / "pack" / "reluva.mod.ini", "[mod]\nschema=1\n");
    writeFile(tmp / "pack" / "items.tsv", "file\tkey\tcolumn\tenglish\ttranslation\n");
    writeFile(tmp / "pack" / "Interface" / "Fonts" / "Calist.ttf", "the pack's");
    writeFile(tmp / "pack" / "Interface" / "Fonts" / "new.ttf", "the pack's");
    writeFile(tmp / "pack" / "calist.ttf", "the pack's");
    auto files = std::make_unique<DirectoryArchive>();
    CHECK(!files->open(tmp / "game"));
    TranslationPack pack;
    CHECK(succeeded(readTranslationFolder(tmp / "pack", pack)));
    if (!pack.files)
        return;
    CHECK((packFonts(*pack.files, *files) == std::vector<std::string>{"interface/fonts/calist.ttf"}));
    const auto translated = translatedFiles(std::move(files), translationAdapter(*findGame("motoe")), {}, pack.files);
    const auto read = [&](const std::string &name) {
        std::vector<uint8_t> data;
        CHECK(succeeded(translated->read(name, data)));
        return std::string(data.begin(), data.end());
    };
    CHECK(read("Interface/Fonts/CALIST.TTF") == "the pack's");
    CHECK(read("interface/fonts/arial.ttf") == "the game's");
    CHECK(!translated->has("interface/fonts/new.ttf"));
}

// A font of a box for each of the printable ASCII letters, space too.
std::string printableFont() {
    std::vector<uint32_t> codes;
    for (uint32_t c = ' '; c <= '~'; c++)
        codes.push_back(c);
    const std::vector<uint8_t> font = boxFont(codes);
    return {font.begin(), font.end()};
}

// Orient Express's places, in the box font: an item's descriptions in
// the bar 420 by 48, a scrapbook line's words on the page's 410.
void testExpressPlaces(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    writeGame(game);
    writeFile(game / "Interface" / "Fonts" / "calist.ttf", printableFont());
    std::vector<std::string> fonts = {"Font\tSize\tBold\tShadow\tUse"};
    for (int i = 0; i < 7; i++)
        fonts.push_back("Calisto MT\t12\tnormal\tnone\tstyle " + std::to_string(i));
    writeFile(game / "Text" / "fonts.txt", table(fonts));
    writeFile(game / "Text" / "Scrapbook" / "clues.txt", table({"Name\tText\tTranslation", "c1\tA clue.\t0"}));
    DirectoryArchive files;
    CHECK(!files.open(game));
    const auto adapter = translationAdapter(*findGame("motoe"));
    const auto lines = adapter->text(files);
    const TranslationKey knife{"text/itemlist.txt", "knife", "In-game Item Description"};
    const TranslationKey clue{"text/scrapbook/clues.txt", "c1", "Text"};
    const auto told = [&](const TranslationKey &key, const std::string &written) {
        const auto out = adapter->overlong(files, lines, {{key, written}});
        CHECK(out.size() <= 1 && (out.empty() || out[0].key == key));
        return out.empty() ? std::string() : out[0].detail;
    };
    std::string words;
    for (int i = 0; i < 40; i++)
        words += "mot ";
    CHECK(told(knife, "Un couteau.").empty());
    CHECK(told(knife, words + words + words) == "160 pixels high, the description bar holds 48");
    CHECK(told(clue, words + words + words).empty());
    CHECK(told(clue, std::string(60, 'x')) == "a word 469 pixels wide, past the page's 410");
}

// And Then There Were None's places, in the box font: an item's
// description one row of 265, a journal entry's words on the page's 230,
// a sub-heading's second row as a title and its one row in the contents.
void testAttwnPlaces(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "attwn";
    writeFile(game / "Text" / "itemlist.txt",
              table({"Item\tItem Name\tWhere\tActs\t2 Handed\tNotes\tIn-game Item Description\tExamine",
                     "1\trope\tboat\t1\t0\t\t\"A rope.\"\tgeneral"}));
    writeFile(game / "Text" / "journal" / "general.txt",
              table({"Sub-Heading\tCondition\tEntry", "The Island\t0\tSoldier Island, off Devon."}));
    for (const char *font : {"arial.ttf", "arialn.ttf", "rulyrrg_.ttf"})
        writeFile(game / "Interface" / "Fonts" / font, printableFont());
    DirectoryArchive files;
    CHECK(!files.open(game));
    const auto adapter = translationAdapter(*findGame("attwn"));
    const auto lines = adapter->text(files);
    const TranslationKey rope{"text/itemlist.txt", "rope", "In-game Item Description"};
    const TranslationKey heading{"text/journal/general.txt", "The Island", "Sub-Heading"};
    const TranslationKey entry{"text/journal/general.txt", "The Island", "Entry"};
    const auto told = [&](const TranslationKey &key, const std::string &written) {
        const auto out = adapter->overlong(files, lines, {{key, written}});
        CHECK(out.size() <= 1 && (out.empty() || out[0].key == key));
        return out.empty() ? std::string() : out[0].detail;
    };
    std::string words;
    for (int i = 0; i < 40; i++)
        words += "mot ";
    CHECK(told(rope, "Une corde.").empty());
    CHECK(told(rope, words) == "1042 pixels wide, the description's row holds 265");
    CHECK(told(entry, words + words).empty());
    CHECK(told(entry, std::string(40, 'x')) == "a word 365 pixels wide, past the page's 230");
    CHECK(told(heading, "L'ile").empty());
    // Cut at a space into two rows, the second not cut again: as a title
    // it fits, but not on the contents' one row.
    CHECK(told(heading, words.substr(0, 4 * 12)) == "438 pixels wide, the contents' row holds 241");
    CHECK(told(heading, words) == "a title's row 1240 pixels wide, past the page's 230");
    // The contents' row, 241 from its x + 115 to the paper's edge, or the
    // English's width where that's wider.
    const auto toldAs = [&](const std::string &english, const std::string &written) {
        const auto out = adapter->overlong(files, {{heading, english, "font 5"}}, {{heading, written}});
        return out.empty() ? std::string() : out[0].detail;
    };
    const std::string fits = std::string(13, 'x') + " " + std::string(12, 'x');
    const std::string over = fits + "x";
    CHECK(toldAs("The Island", fits).empty());
    CHECK(toldAs("The Island", over) == "247 pixels wide, the contents' row holds 241");
    CHECK(toldAs(over, over).empty());
}

// As the inventory takes a cell's quotes off after the table's (0x41b220).
std::string ends(std::string s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
        s = s.substr(1, s.size() - 2);
    return s;
}

// And Then There Were None's text: its lines written over the English, in
// the cells each of its readers reads, as they read them.
void testAttwn(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "attwn";
    writeFile(game / "Dialogue" / "acts" / "act01a.txt",
              table({"Name\tAct\tConver.\tThread\tNest\tSpeaker\tTone\tLine\tLine Translation\tCondition",
                     "dia_vera\t01a\ta\t1\t0\tvera\tn\tGood evening.\t0\t0",
                     "dia_vera\t01a\ta\t1\t0\tlombard\tn\tGood evening, Miss.\t0\t0"}));
    // A script, not lines, however many columns it has.
    writeFile(game / "Dialogue" / "acts" / "events" / "act01a.txt",
              table({"Name\tAct\tConver.\tThread\tNest\tSpeaker\tTone\tLine", "x\t01a\ta\t1\t0\tvera\tn\tset a"}));
    writeFile(game / "Text" / "itemlist.txt",
              table({"Item\tItem Name\tWhere\tActs\t2 Handed\tNotes\tIn-game Item Description\tExamine",
                     "1\trope\tboat\t1\t0\t\t\"A rope.\"\tgeneral",
                     // The table's quotes off, then the inventory's own.
                     "2\toar\tboat\t1\t0\t\t\"\"\"An oar.\"\"\"\tgeneral"}));
    writeFile(game / "Text" / "journal" / "general.txt",
              table({"Sub-Heading\tCondition\tEntry", "The Island\t0\t\"Soldier Island, off Devon.\"",
                     "The Island\t0\tA house on its top.", "short", "Ab\t0\tCd", "The Guests\t0\tTen of them."}));
    writeFile(game / "Text" / "interface.txt", table({"loading=LOADING", "wait=Please Wait  "}));
    DirectoryArchive files;
    CHECK(!files.open(game));
    const auto adapter = translationAdapter(*findGame("attwn"));
    const auto lines = adapter->text(files);
    // Rows under 10 letters, as "Ab\t0\tCd", the journal leaves out.
    CHECK(lines.size() == 11);
    const auto line = [&](const std::string &key, const std::string &column) {
        for (const auto &l : lines)
            if (l.key.key == key && l.key.column == column)
                return l;
        return TranslatableText{};
    };
    CHECK(line("dia_vera / a / 1 / 0 #2", "Line").english == "Good evening, Miss.");
    CHECK(line("dia_vera / a / 1 / 0", "Line").key.file == "dialogue/acts/act01a.txt");
    CHECK(line("rope", "In-game Item Description").english == "A rope.");
    CHECK(line("rope", "In-game Item Description").font == "font 6");
    CHECK(line("oar", "In-game Item Description").english == "An oar.");
    CHECK(line("The Island", "Sub-Heading").font == "font 5");
    CHECK(line("The Island #2", "Entry").english == "A house on its top.");
    CHECK(line("The Guests", "Entry").font == "font 4");
    CHECK(line("wait", "").english == "Please Wait");
    CHECK(adapter->table("text/journal/general.txt") == "journal.tsv");
    CHECK(adapter->table("dialogue/acts/act01a.txt") == "dialogue.tsv");
    // Its tables are UTF-16 and drawn by code point: no code page, a Greek
    // pack's letters as they are.
    CHECK(adapter->forScript(TranslationScript::kGreek)->codePage() == text::CodePage::kUnicode);
    std::vector<uint8_t> waitTable;
    std::vector<uint8_t> greek;
    CHECK(!files.read("text/interface.txt", waitTable) &&
          succeeded(adapter->forScript(TranslationScript::kGreek)
                        ->fill("text/interface.txt", waitTable, {{{"text/interface.txt", "wait", ""}, "Περιμένετε"}},
                               greek)));
    CHECK(decodeText(greek).find("Περιμένετε") != std::string::npos);

    const std::map<TranslationKey, std::string> fr = {
        {{"dialogue/acts/act01a.txt", "dia_vera / a / 1 / 0 #2", "Line"}, "Bonsoir, \"mademoiselle\"."},
        {{"text/itemlist.txt", "rope", "In-game Item Description"}, "Une corde."},
        {{"text/itemlist.txt", "oar", "In-game Item Description"}, "\"Une rame.\""},
        {{"text/journal/general.txt", "The Island", "Sub-Heading"}, "L'île"},
        {{"text/journal/general.txt", "The Island", "Entry"}, "L'île du Nègre,\tau large\ndu Devon."},
        {{"text/interface.txt", "wait", ""}, "Patientez"},
    };
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!files.read("dialogue/acts/act01a.txt", bytes));
    CHECK(succeeded(adapter->fill("dialogue/acts/act01a.txt", bytes, fr, out, &filled)));
    const Table d = parseTable(decodeText(out));
    CHECK(filled == 1 && d.cell(0, 7) == "Good evening." && d.cell(1, 7) == "Bonsoir, \"mademoiselle\".");
    CHECK(d.cell(1, 8) == "0" && d.cell(1, 9) == "0");
    CHECK(!files.read("text/itemlist.txt", bytes));
    CHECK(succeeded(adapter->fill("text/itemlist.txt", bytes, fr, out, &filled)));
    const Table items = parseTable(decodeText(out));
    CHECK(filled == 2 && items.cell(0, 6) == "Une corde." && items.cell(0, 7) == "general");
    // Its quotes kept through both readings.
    CHECK(ends(items.cell(1, 6)) == "\"Une rame.\"" && items.cell(1, 7) == "general");
    // The heading once, in both its rows; the entry's tab and line end
    // would split it.
    CHECK(!files.read("text/journal/general.txt", bytes));
    CHECK(succeeded(adapter->fill("text/journal/general.txt", bytes, fr, out, &filled)));
    CHECK(filled == 2);
    CHECK(decodeText(out) == "Sub-Heading\tCondition\tEntry\r\nL'île\t0\tL'île du Nègre, au large du Devon.\r\n"
                             "L'île\t0\tA house on its top.\r\nshort\r\nAb\t0\tCd\r\nThe Guests\t0\tTen of them.\r\n");
    CHECK(!files.read("text/interface.txt", bytes));
    CHECK(succeeded(adapter->fill("text/interface.txt", bytes, fr, out, &filled)));
    CHECK(filled == 1 && decodeText(out) == "loading=LOADING\r\nwait=Patientez  \r\n");

    const MetaEngine *meta = findEngine("awe");
    GameTarget target;
    target.engineId = "awe";
    target.gameId = "attwn";
    CHECK(meta && meta->contentGame(target).support.translations);
}

// The box font, but for '|', a pixel wide at 12 pixels: rows can be made
// as wide as a room to the pixel.
std::string barFont() {
    std::vector<uint32_t> codes;
    std::vector<TestGlyph> glyphs;
    for (uint32_t c = ' '; c <= '~'; c++) {
        codes.push_back(c);
        glyphs.push_back({{{50, 0}, {50, 700}, {450, 700}, {450, 0}}, {3}, {}, c == '|' ? 64 : 500});
    }
    const std::vector<uint8_t> font = testFont(glyphs, {}, {}, {}, codes, 800, -200);
    return {font.begin(), font.end()};
}

// `rows` rows of two words of bars, `bars` in each row.
std::string barRows(int rows, int bars) {
    std::string out;
    for (int i = 0; i < rows; i++)
        out += (i ? " " : "") + std::string(size_t(bars / 2), '|') + " " + std::string(size_t(bars - bars / 2), '|');
    return out;
}

// An uncompressed TGA `w` pixels wide and one high, as the game's pictures
// are read for their width.
std::string tga(int w) {
    std::string out(18, '\0');
    out[2] = 2;
    out[12] = char(w & 0xff);
    out[13] = char(w >> 8);
    out[14] = 1;
    out[16] = 32;
    out[17] = 8;
    return out + std::string(size_t(w) * 4, '\0');
}

// What the adapter tells of one line, its English given: "" for nothing.
std::string toldOf(const TranslationAdapter &adapter, const Archive &files, const TranslationKey &key,
                   const std::string &english, const std::string &written) {
    const auto out = adapter.overlong(files, {{key, english, ""}}, {{key, written}});
    CHECK(out.size() <= 1 && (out.empty() || out[0].key == key));
    return out.empty() ? std::string() : out[0].detail;
}

std::string repeated(const std::string &s, int n) {
    std::string out;
    for (int i = 0; i < n; i++)
        out += s;
    return out;
}

// Orient Express's other rooms, in the box font: combine's messages in
// the bar, the map's names, the placard's and the sliders' labels on
// their pictures, a fingerprint card's description, a clipping's parts;
// an English wider than its room is its room.
void testExpressRooms(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "rooms";
    writeGame(game);
    writeFile(game / "Interface" / "Fonts" / "calist.ttf", barFont());
    std::vector<std::string> fonts = {"Font\tSize\tBold\tShadow\tUse",
                                      "Calisto MT\t12\tnormal\tnone\tlocation descriptions"};
    for (int i = 1; i < 13; i++)
        fonts.push_back(std::string("Calisto MT\t") + (i == 10 ? "20" : "12") + "\tnormal\tnone\t" +
                        (i == 7 ? "save, load, and options screens" : "style " + std::to_string(i)));
    writeFile(game / "Text" / "fonts.txt", table(fonts));
    writeFile(game / "Interface" / "placard.tga", tga(270));
    writeFile(game / "Locations" / "Menu.Options" / "Cutouts" / "sliderbar.jpg", tga(256));
    DirectoryArchive files;
    CHECK(!files.open(game));
    const auto adapter = translationAdapter(*findGame("motoe"));
    const auto told = [&](const TranslationKey &key, const std::string &english, const std::string &written) {
        return toldOf(*adapter, files, key, english, written);
    };
    const auto tag = [](const std::string &t) { return TranslationKey{"text/interface.txt", t, "Text"}; };
    const auto clipping = [](const std::string &part) {
        return TranslationKey{"text/scrapbook/clippings.txt", "Crippen" + part, "Entry"};
    };
    const std::string x = "x";
    const std::string mot = "mot ";
    for (const auto &[key, english, fits, over, detail] :
         std::vector<std::tuple<TranslationKey, std::string, std::string, std::string, std::string>>{
             {tag("combine2"), "No.", repeated(mot, 39), repeated(mot, 40),
              "64 pixels high, the description bar holds 48"},
             {tag("map1"), "Car", repeated(x, 22), repeated(x, 23), "180 pixels wide, the map's section holds 175"},
             {tag("map2"), "Car", repeated(x, 22), repeated(x, 23), "180 pixels wide, the map's section holds 172"},
             {tag("map3"), "Car", repeated(x, 22), repeated(x, 23), "180 pixels wide, the map's section holds 173"},
             {tag("map4"), "Car", repeated(x, 22), repeated(x, 23), "180 pixels wide, the map's section holds 176"},
             {tag("map5"), "Car", repeated(x, 22), repeated(x, 23), "180 pixels wide, the map's section holds 179"},
             {tag("map6"), "Here", repeated(mot, 10), repeated(mot, 11), "48 pixels high, the car on the map holds 40"},
             {tag("ingamemenu2"), "Save", repeated(x, 34), repeated(x, 35), "274 pixels wide, the placard holds 270"},
             {tag("options1"), "Music", repeated(x, 32), repeated(x, 33),
              "258 pixels wide, the slider's bar holds 256"},
             {{"text/itemlist.txt", "printcount", "In-game Item Description"},
              "Count",
              repeated(mot, 24),
              repeated(mot, 25),
              "144 pixels high, the fingerprint card holds 136"},
             {clipping(""), "1910", repeated(mot, 11), repeated(mot, 12),
              "32 pixels high, the clipping's date holds 16"},
             {clipping(" #2"), "Hanged", repeated(mot, 24), repeated(mot, 25),
              "108 pixels high, the clipping's headline holds 56"},
             {clipping(" #3"), "Wife", repeated(mot, 12), repeated(mot, 13),
              "108 pixels high, the clipping's sub-headline holds 82"},
             {clipping(" #5"), "Cellar", repeated(mot, 8), repeated(mot, 9),
              "48 pixels high, the clipping's caption holds 40"},
         }) {
        CHECK(told(key, english, fits).empty());
        CHECK(told(key, english, over) == detail);
        // As wide or as high as an English that's over already: not told.
        CHECK(told(key, over, over).empty());
    }
    // Rows wrapped at the room's width to the pixel: as many rows as fit,
    // each as wide as the box, the word, row and space measured apart (the
    // space 8 pixels at 12 pixels, 14 at 20).
    for (const auto &[key, rows, bars] : std::vector<std::tuple<TranslationKey, int, int>>{
             {tag("map6"), 2, 164},
             {{"text/itemlist.txt", "printcount", "In-game Item Description"}, 8, 107},
             {clipping(""), 1, 344},
             {clipping(" #3"), 3, 111},
             {clipping(" #5"), 2, 128},
             // Two rows in font 9: not drawn in font 10.
             {clipping(" #2"), 2, 364},
         })
        CHECK(told(key, "", barRows(rows, bars)).empty());
    // Not held: the boxes' labels, a clipping's photograph and its name.
    CHECK(told(tag("options4"), "Text", repeated(x, 200)).empty());
    CHECK(told(clipping(" #4"), "crippen.jpg", repeated(x, 200)).empty());
    CHECK(told({"text/scrapbook/clippings.txt", "Crippen", "Sub-Heading"}, "Crippen", repeated(x, 200)).empty());
}

// And Then There Were None's other rooms, in the box font: the journal's
// tabs, and a tab's name as its contents' title; the sliders' labels; the
// quit question on its window.
void testAttwnRooms(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "attwn-rooms";
    for (const char *font : {"arial.ttf", "arialn.ttf", "rulyrrg_.ttf", "innswfte.ttf"})
        writeFile(game / "Interface" / "Fonts" / font, printableFont());
    writeFile(game / "Interface" / "mainmenuwin.tga", tga(360));
    DirectoryArchive files;
    CHECK(!files.open(game));
    const auto adapter = translationAdapter(*findGame("attwn"));
    const auto told = [&](const TranslationKey &key, const std::string &english, const std::string &written) {
        return toldOf(*adapter, files, key, english, written);
    };
    const auto tag = [](const std::string &t) { return TranslationKey{"text/interface.txt", t, ""}; };
    const std::string x = "x";
    for (const auto &[key, english, fits, over, detail] :
         std::vector<std::tuple<TranslationKey, std::string, std::string, std::string, std::string>>{
             {tag("tab1"), "General", repeated(x, 8), repeated(x, 9), "83 pixels wide, the journal's tab holds 76"},
             {tag("tab2"), "Guests", repeated(x, 7), repeated(x, 8), "73 pixels wide, the journal's tab holds 66"},
             {tag("tab3"), "Docs", repeated(x, 7), repeated(x, 8), "73 pixels wide, the journal's tab holds 64"},
             {tag("tab4"), "Books", repeated(x, 6), repeated(x, 7), "64 pixels wide, the journal's tab holds 61"},
             {tag("options2"), "Sound", repeated(x, 17), repeated(x, 18),
              "211 pixels wide, the slider's label holds 200"},
             {tag("quit2"), "Quit?", repeated(x, 23), repeated(x, 24), "375 pixels wide, the popup's window holds 360"},
         }) {
        CHECK(told(key, english, fits).empty());
        CHECK(told(key, english, over) == detail);
        CHECK(told(key, over, over).empty());
    }
    // A tab's name wider than its box already, as the contents' title: cut
    // at a space into two rows of 230 at most.
    const std::string wide = repeated(x, 20) + " " + repeated(x, 20);
    CHECK(told(tag("tab1"), wide, repeated("y", 20) + " " + repeated("y", 20)).empty());
    CHECK(told(tag("tab1"), wide, repeated("y", 41)) == "a title's row 374 pixels wide, past the page's 230");
    // A title's row as wide as the English's, which is over already.
    CHECK(told(tag("tab1"), repeated(x, 41), repeated("y", 41)).empty());
    CHECK(told(tag("options5"), "Shadows", repeated(x, 200)).empty());
    // No window in the game's files: nothing to hold the question to.
    std::filesystem::remove(game / "Interface" / "mainmenuwin.tga");
    DirectoryArchive bare;
    CHECK(!bare.open(game));
    CHECK(toldOf(*adapter, bare, tag("quit2"), "Quit?", repeated(x, 100)).empty());
}

} // namespace

static const reluva::test::Suite kSuite("awe.unit.translation", {
                                                                    {"text", testText},
                                                                    {"fill", testFill},
                                                                    {"session", testSession},
                                                                    {"export", testExport},
                                                                    {"length", testLength},
                                                                    {"fonts", testFonts},
                                                                    {"prints", testPrints},
                                                                    {"clipping photographs", testClippingPhotographs},
                                                                    {"attwn", testAttwn},
                                                                    {"orient express places", testExpressPlaces},
                                                                    {"attwn places", testAttwnPlaces},
                                                                    {"orient express rooms", testExpressRooms},
                                                                    {"attwn rooms", testAttwnRooms},
                                                                });
