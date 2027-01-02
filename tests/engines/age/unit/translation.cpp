// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Midtown Madness 2's text for a translation pack (T28): mmlang.dll's
// strings, the cities' and races' names and the cars' names and colours
// it finds and writes in, and the letters Reluva's font draws for them;
// and (T42) what a race opens, and Reluva's own lines.
//
//   reluva-tests age.unit.translation

#include "common/archive.h"
#include "common/pe.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/age/formats/lang.h"
#include "engines/age/own_text.h"
#include "engines/age/translation.h"
#include "graphics/font.h"
#include "tests/engines/age/support.h"
#include "graphics/font_letters.h"
#include "graphics/truetype.h"
#include "tests/support/program_writer.h"
#include "tests/support/test.h"
#include "tests/support/truetype_writer.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::age;

namespace {

std::vector<uint8_t> bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

// A city's tune file as the game's are: CRLF lines, a race list longer
// than its count, a name with spaces after it.
const std::string kCity = "[City]\r\nLocalizedName=London\r\nBlitzCount=1\r\nBlitzNames=Blitz One  |Blitz Two\r\n"
                          "CircuitCount=0\r\nCircuitNames=Lap\r\nMapName=london\r\n";
const std::string kCar = "Description=Beetle\r\nColors=Red|Blue\r\nBaseName=vpbug\r\n";

// mmlang.dll's first table: words, a font's name, and nothing.
std::vector<uint8_t> stringsDll() {
    std::array<std::u16string, 16> strings;
    strings[1] = u"Hello";
    strings[2] = u"Gill Sans MT, 10, 16, 0, 400";
    strings[3] = u"Player";
    return test::stringTableProgram(1, strings);
}

// A rewards file as the game's: a heading (here of five fields), rows with
// a comma after the message or not, one with a comma in it, a blank line.
const std::string kRewards = "RaceType,RaceNum,CarName,VariantNum,Message\r\n"
                             "blitz,half,vpbug,0,Congratulations! A car,\r\n"
                             "blitz,all,vpbug,4,A paint job, for it!\r\n\r\n";

void writeGame(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir / "tune" / "old");
    std::filesystem::create_directories(dir / "race" / "london");
    CHECK(writeFile(dir / "race" / "london" / "london_rewards.csv", bytesOf(kRewards)));
    CHECK(writeFile(dir / "mmlang.dll", stringsDll()));
    CHECK(writeFile(dir / "tune" / "london.cinfo", bytesOf(kCity)));
    CHECK(writeFile(dir / "tune" / "vpbug.info", bytesOf(kCar)));
    // Not tune files: below tune/, or elsewhere.
    CHECK(writeFile(dir / "tune" / "old" / "vpold.info", bytesOf(kCar)));
    CHECK(writeFile(dir / "race" / "vpbug.info", bytesOf(kCar)));
}

void testFontNames(const std::filesystem::path &) {
    CHECK(fontSpecification("Gill Sans MT, 10, 16, 0, 400"));
    CHECK(fontSpecification("Arial Bold,20,40,0,400"));
    CHECK(!fontSpecification("Hello"));
    CHECK(!fontSpecification("Opp.%d"));
    CHECK(!fontSpecification("Laps, 1, 2, 3"));
    CHECK(!fontSpecification("Laps, 1, 2, 3, 4, 5"));
    CHECK(!fontSpecification(", 1, 2, 3, 4"));
    CHECK(!fontSpecification("Time, 1, 2, 3, x"));
    CHECK(!fontSpecification("Time, 1, 2, , 4"));
}

void testText(const std::filesystem::path &tmp) {
    writeGame(tmp / "game");
    DirectoryArchive files;
    CHECK(!files.open(tmp / "game"));
    const auto adapter = translationAdapter();
    std::map<std::string, std::string> found;
    for (const TranslatableText &line : adapter->text(files)) {
        CHECK(line.font == kTranslationFont && line.key.column.empty());
        found[line.key.file + "|" + line.key.key] = line.english;
    }
    const std::map<std::string, std::string> expected = {
        {"mmlang.dll|1", "Hello"},
        {"mmlang.dll|3", "Player"},
        {"tune/london.cinfo|LocalizedName", "London"},
        {"tune/london.cinfo|BlitzNames 1", "Blitz One"},
        {"tune/vpbug.info|Description", "Beetle"},
        {"tune/vpbug.info|Colors 1", "Red"},
        {"tune/vpbug.info|Colors 2", "Blue"},
        {"race/london/london_rewards.csv|row 1", "Congratulations! A car"},
        {"race/london/london_rewards.csv|row 2", "A paint job, for it!"},
    };
    CHECK(found == expected);
    CHECK(adapter->table("race/london/london_rewards.csv") == "rewards.tsv");
    CHECK(adapter->table("race/london/london.csv") == "strings.tsv");
    CHECK(adapter->table("mmlang.dll") == "strings.tsv");
    CHECK(adapter->table("tune/london.cinfo") == "cities.tsv");
    CHECK(adapter->table("tune/vpbug.info") == "cars.tsv");
}

void testFillTune(const std::filesystem::path &) {
    const auto adapter = translationAdapter();
    const std::map<TranslationKey, std::string> applied = {
        {{"tune/london.cinfo", "LocalizedName", ""}, "\xd0\x9b\xd0\xbe\xd0\xbd\xd0\xb4\xd0\xbe\xd0\xbd"},
        {{"tune/london.cinfo", "BlitzNames 2", ""}, "Two|Three"}, // a list's mark: not written
        {{"tune/london.cinfo", "BlitzNames 1", ""}, "Eins"},
        {{"tune/vpbug.info", "Colors 2", ""}, "Blau"},
    };
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill("tune/london.cinfo", bytesOf(kCity), applied, out, &filled));
    CHECK(filled == 2);
    CHECK(std::string(out.begin(), out.end()) ==
          "[City]\r\nLocalizedName=\xd0\x9b\xd0\xbe\xd0\xbd\xd0\xb4\xd0\xbe\xd0\xbd\r\nBlitzCount=1\r\n"
          "BlitzNames=Eins|Blitz Two\r\nCircuitCount=0\r\nCircuitNames=Lap\r\nMapName=london\r\n");
    CHECK(!adapter->fill("tune/vpbug.info", bytesOf(kCar), applied, out, &filled));
    CHECK(filled == 1 &&
          std::string(out.begin(), out.end()) == "Description=Beetle\r\nColors=Red|Blau\r\nBaseName=vpbug\r\n");
    // Another file passes as it is.
    CHECK(!adapter->fill("race/vpbug.info", bytesOf(kCar), applied, out, &filled));
    CHECK(filled == 0 && out == bytesOf(kCar));

    // What can't be written is told: a list's '|', a line's end anywhere.
    const std::vector<TranslatableText> text = {
        {{"tune/london.cinfo", "BlitzNames 2", ""}, "Blitz Two", std::string(kTranslationFont)},
        {{"tune/london.cinfo", "LocalizedName", ""}, "London", std::string(kTranslationFont)},
        {{"tune/vpbug.info", "Description", ""}, "Beetle", std::string(kTranslationFont)},
        {{"mmlang.dll", "1", ""}, "Hello", std::string(kTranslationFont)},
    };
    const std::map<TranslationKey, std::string> bad = {
        {{"tune/london.cinfo", "BlitzNames 2", ""}, "Two|Three"},
        {{"tune/london.cinfo", "LocalizedName", ""}, "Lon|don"},
        {{"tune/vpbug.info", "Description", ""}, "Bee\ntle"},
        {{"mmlang.dll", "1", ""}, "Hal\nlo"},
    };
    DirectoryArchive none;
    std::vector<std::string> told;
    for (const TranslationOverflow &o : adapter->overlong(none, text, bad))
        told.push_back(o.key.file + "|" + o.key.key);
    CHECK((told == std::vector<std::string>{"tune/london.cinfo|BlitzNames 2", "tune/vpbug.info|Description"}));
}

// The cuts Reluva's own screens make (T63): a race's name in the records'
// table by letters, not bytes; what a race opened, wrapped into its box.
void testCuts(const std::filesystem::path &) {
    const auto adapter = translationAdapter();
    const std::string cyrillic24 = [] {
        std::string out;
        for (int i = 0; i < 24; ++i)
            out += "\xd0\x96";
        return out;
    }();
    const std::vector<TranslatableText> text = {
        {{"tune/london.cinfo", "BlitzNames 1", ""}, "Blitz One", std::string(kTranslationFont)},
        {{"tune/london.cinfo", "BlitzNames 2", ""}, "Blitz Two", std::string(kTranslationFont)},
        {{"tune/london.cinfo", "LocalizedName", ""}, "London", std::string(kTranslationFont)},
        {{"race/london/london_rewards.csv", "row 1", ""}, "A car", std::string(kTranslationFont)},
        {{"race/london/london_rewards.csv", "row 2", ""}, "A paint job", std::string(kTranslationFont)},
        {{"race/london/london_rewards.csv", "row 3", ""}, "A race", std::string(kTranslationFont)},
    };
    std::string longMessage;
    for (int i = 0; i < 80; ++i)
        longMessage += i ? " word" : "word";
    const std::map<TranslationKey, std::string> applied = {
        {{"tune/london.cinfo", "BlitzNames 1", ""}, cyrillic24},
        {{"tune/london.cinfo", "BlitzNames 2", ""}, cyrillic24 + "x"},
        {{"tune/london.cinfo", "LocalizedName", ""}, std::string(40, 'L')},
        {{"race/london/london_rewards.csv", "row 1", ""}, "Ein Auto, und noch eins"},
        {{"race/london/london_rewards.csv", "row 2", ""}, std::string(45, 'x')},
        {{"race/london/london_rewards.csv", "row 3", ""}, longMessage},
    };
    std::vector<std::string> told;
    for (const TranslationOverflow &o : adapter->overlong(DirectoryArchive(), text, applied))
        told.push_back(o.key.key + ": " + o.detail);
    CHECK((told == std::vector<std::string>{
                       "BlitzNames 2: 25 letters, the records' table shows 24: the rest is cut",
                       "row 2: a word of 45 letters, past the row's 44",
                       "row 3: 9 rows, the screen shows 6",
                   }));
}

// The lobby's players list (T70): a car's name cut at 19 letters (with
// teams), a team's at 9; where the English is longer, its length.
void testLobbyColumns(const std::filesystem::path &) {
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> text = {
        {{"tune/vpbug.info", "Description", ""}, "Beetle", std::string(kTranslationFont)},
        {{"tune/vpfire.info", "Description", ""}, "American LaFrance Fire Truck", std::string(kTranslationFont)},
        {{"tune/vpcab.info", "Description", ""}, "London Cab", std::string(kTranslationFont)},
        {{"mmlang.dll", "123", ""}, "ROBBERS", std::string(kTranslationFont)},
        {{"mmlang.dll", "122", ""}, "COPS", std::string(kTranslationFont)},
        {{"mmlang.dll", "126", ""}, "Other", std::string(kTranslationFont)},
    };
    const std::string cyrillic19 = [] {
        std::string out;
        for (int i = 0; i < 19; ++i)
            out += "\xd0\x96";
        return out;
    }();
    auto told = [&](const std::map<TranslationKey, std::string> &applied) {
        std::vector<std::string> out;
        for (const TranslationOverflow &o : adapter->overlong(DirectoryArchive(), text, applied))
            out.push_back(o.key.file + " " + o.key.key + ": " + o.detail);
        return out;
    };
    // Just fitting: 19 letters (by letter, not byte), the English's 28, 9.
    CHECK(told({
                   {{"tune/vpbug.info", "Description", ""}, cyrillic19},
                   {{"tune/vpfire.info", "Description", ""}, std::string(28, 'x')},
                   {{"tune/vpcab.info", "Description", ""}, "London Cab"},
                   {{"mmlang.dll", "123", ""}, std::string(9, 'x')},
                   {{"mmlang.dll", "122", ""}, "COPS"},
                   {{"mmlang.dll", "126", ""}, std::string(40, 'x')},
               })
              .empty());
    // One more.
    CHECK((told({
               {{"tune/vpbug.info", "Description", ""}, cyrillic19 + "x"},
               {{"tune/vpfire.info", "Description", ""}, std::string(29, 'x')},
               {{"mmlang.dll", "123", ""}, std::string(10, 'x')},
           }) == std::vector<std::string>{
                     "tune/vpbug.info Description: 20 letters, the lobby's car column, with teams, shows 19: the "
                     "rest is cut",
                     "tune/vpfire.info Description: 29 letters, the lobby's car column, with teams, shows 19: the "
                     "rest is cut (the English's 28)",
                     "mmlang.dll 123: 10 letters, the lobby's team column shows 9: the rest is cut",
                 }));
}

// Reluva's own lines held where they're drawn (T69): each just fitting,
// and one letter, pixel or row more.
void testOwnRooms(const std::filesystem::path &tmp) {
    const auto adapter = translationAdapter();
    auto toldOf = [&](const Archive &files, const std::map<std::string, std::string> &words) {
        std::vector<TranslatableText> text;
        std::map<TranslationKey, std::string> applied;
        for (const auto &[english, translation] : words) {
            text.push_back({{"reluva.txt", english, ""}, english, std::string(kTranslationFont)});
            applied[{"reluva.txt", english, ""}] = translation;
        }
        std::vector<std::string> out;
        for (const TranslationOverflow &o : adapter->overlong(files, text, applied))
            out.push_back(o.key.key);
        return out;
    };
    const DirectoryArchive none;
    auto told = [&](const std::map<std::string, std::string> &words) { return toldOf(none, words); };
    auto repeat = [](std::string_view s, size_t n) {
        std::string out;
        for (size_t i = 0; i < n; ++i)
            out += s;
        return out;
    };
    // From x 432 to the screen's edge: 34 letters.
    CHECK(told({{"Enter: change it", std::string(34, 'x')}}).empty());
    CHECK(told({{"Enter: change it", std::string(35, 'x')}}) == std::vector<std::string>{"Enter: change it"});
    // At scale 2 from x 4: 53.
    CHECK(told({{"POLICE CHASING", std::string(53, 'x')}}).empty());
    CHECK(told({{"POLICE CHASING", std::string(54, 'x')}}).size() == 1);
    // A driver's name of 20 in the main menu's list, 42 to its buttons.
    CHECK(told({{"%1 (Pro)", "%1" + std::string(22, 'x')}}).empty());
    CHECK(told({{"%1 (Pro)", "%1" + std::string(23, 'x')}}).size() == 1);
    // In "%1, %2" with the longest weather, in the lobby's 36.
    CHECK(told({{"Morning", std::string(28, 'x')}}).empty());
    CHECK(told({{"Morning", std::string(29, 'x')}}).size() == 1);
    CHECK(told({{"Morning", std::string(20, 'x')}, {"Cloudy", std::string(14, 'y')}}).empty());
    CHECK(told({{"Morning", std::string(20, 'x')}, {"Cloudy", std::string(15, 'y')}}).size() == 2);
    // The cruise's, centred at scale 4 by bytes: 26 of them.
    CHECK(told({{"Busted!", std::string(26, 'x')}}).empty());
    CHECK(told({{"Busted!", std::string(27, 'x')}}).size() == 1);
    CHECK(told({{"Busted!", repeat("\xc3\xa9", 13)}}).empty());
    CHECK(told({{"Busted!", repeat("\xc3\xa9", 14)}}).size() == 1);
    // The message box: rows of 38, four of them.
    CHECK(told({{"The network is not available", std::string(38, 'x')}}).empty());
    CHECK(told({{"The network is not available", std::string(39, 'x')}}).size() == 1);
    const std::string row(38, 'x');
    CHECK(told({{"The network is not available", row + " " + row + " " + row + " " + row}}).empty());
    CHECK(told({{"The network is not available", row + " " + row + " " + row + " " + row + " x"}}).size() == 1);
    // A heading's words inside their columns, and the whole in the lobby's 58.
    const std::string players = "Player          Car                 Team      Ready  Ping";
    const std::string rest = players.substr(16);
    CHECK(told({{players, std::string(15, 'x') + " " + rest}}).empty());
    CHECK(told({{players, std::string(16, 'x') + rest}}) == std::vector<std::string>{players});
    CHECK(told({{players, players + "x"}}).empty());
    CHECK(told({{players, players + "xx"}}).size() == 1);
    // Already past the first key's column in English: held to its 12.
    CHECK(told({{"Keypad Enter", std::string(12, 'x')}}).empty());
    CHECK(told({{"Keypad Enter", std::string(13, 'x')}}).size() == 1);
    CHECK(told({{"Keypad Enter", "Keypad Enter"}, {"Press a key", std::string(11, 'x')}}).empty());
    CHECK(told({{"Press a key", std::string(12, 'x')}}).size() == 1);
    // A help's button, centred: 80 wide.
    CHECK(told({{"Back", std::string(13, 'x')}}).empty());
    CHECK(told({{"Back", std::string(14, 'x')}}).size() == 1);
    // Never drawn in MM2.
    CHECK(told({{"Contents", std::string(200, 'x')}}).empty());

    // A widget.csv box's width less 6, only where the game's files have it.
    std::filesystem::create_directories(tmp / "game" / "tune");
    CHECK(writeFile(tmp / "game" / "tune" / "widget.csv", bytesOf("MENU NAME,ID,WIDGET NAME,ID,X,Y,W,H,DESC\r\n"
                                                                  "Garage Menu,8,TRANSMISSION,14,404,348,123,21,\r\n"
                                                                  "Garage Menu,8,CAR COLOR,2,404,315,205,19,\r\n"
                                                                  "Main Menu,1,DRIVER NAME,4,177,128,205,24,\r\n"
                                                                  "Single Race Menu,7,RACE NAME,4,404,66,205,24,\r\n"
                                                                  "Crash Course,39,CRASH NAME,1,404,150,205,24,\r\n"
                                                                  "Audio Options,3,DEVICE,7,404,66,205,29,\r\n"
                                                                  "Graphics Options,4,DISPLAY,7,404,66,205,24,\r\n"
                                                                  "AboutMenu Menu,34,PID Label,2,130,180,300,18,\r\n"
                                                                  "Host Race Menu,11,LIMIT VALUE,16,526,171,81,19,\r\n"
                                                                  "Host Race Menu,11,TIME,25,404,314,123,24,\r\n"
                                                                  "Host Race Menu,11,WEATHER,28,404,347,123,21,\r\n")));
    DirectoryArchive game;
    CHECK(!game.open(tmp / "game"));
    CHECK(toldOf(game, {{"Manual", std::string(19, 'x')}}).empty());
    CHECK(toldOf(game, {{"Manual", std::string(20, 'x')}}).size() == 1);
    CHECK(told({{"Manual", std::string(20, 'x')}}).empty());

    // Every line of Reluva's own is held somewhere, or is one MM2 never draws.
    std::vector<std::string> all;
    for (const std::string_view line : ownLines())
        all.emplace_back(line);
    std::map<std::string, std::string> each;
    for (const std::string &line : all)
        each[line] = line + std::string(120, 'x') + " " + std::string(120, 'x');
    const auto everyOne = toldOf(game, each);
    CHECK(everyOne.size() == all.size() - 12);
    for (const std::string &line : all)
        if (std::find(everyOne.begin(), everyOne.end(), line) == everyOne.end())
            CHECK(line == "Contents" || line == "Index" || line == "Find" || line == "Type a keyword" ||
                  line == "Search help text" || line == "No matching topics" || line == "Save for Print" ||
                  line == "Tab/Enter: follow link" || line == "Saved for print" || line == "Couldn't save for print" ||
                  line == "Open this HTML file in a browser and choose Print." || line == "Done");
}

void testFillStrings(const std::filesystem::path &) {
    const auto adapter = translationAdapter();
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill(
        "mmlang.dll", stringsDll(),
        {{{"mmlang.dll", "3", ""}, "\xd0\x98\xd0\xb3\xd1\x80\xd0\xbe\xd0\xba"}, {{"other.dll", "1", ""}, "Not this"}},
        out, &filled));
    CHECK(filled == 1);
    PeImage pe;
    std::map<uint32_t, std::string> strings;
    CHECK(!parsePe(out, pe) && !readPeStrings(out, pe, strings));
    CHECK(strings[1] == "Hello" && strings[3] == "\xd0\x98\xd0\xb3\xd1\x80\xd0\xbe\xd0\xba" &&
          strings[2] == "Gill Sans MT, 10, 16, 0, 400");
    // A string the file hasn't a table for: the file isn't written.
    CHECK(adapter->fill("mmlang.dll", stringsDll(), {{{"mmlang.dll", "40", ""}, "x"}}, out, &filled));
}

// The ink of a letter as Reluva's font draws it, by its pixels.
std::vector<uint8_t> drawn(uint32_t letter) {
    Surface s;
    s.create(16, 16, PixelFormat::kRGBA32);
    std::string utf8;
    if (letter < 0x80) {
        utf8 = char(letter);
    } else {
        utf8 += char(0xc0 | (letter >> 6));
        utf8 += char(0x80 | (letter & 0x3f));
    }
    font::drawText(s, 0, 0, utf8, {255, 255, 255});
    return s.pixels;
}

void testLetters(const std::filesystem::path &) {
    constexpr uint32_t kZhe = 0x416; // Ж: not a Latin letter's shape
    CHECK(font::fontGlyph('A').has_value());
    CHECK(!font::fontGlyph(kZhe).has_value());
    CHECK(!font::drawsLetter(kZhe, nullptr));

    // Of the font's own parts alone: no Ж; and none for a letter it has.
    const font::ExtraLetters built = font::translationLetters(nullptr);
    CHECK(!built('A').has_value() && !built(kZhe).has_value());

    // Made of a pack's font, sized by its H: a box, fitted to the cell,
    // with ink in it.
    std::vector<uint32_t> codes = test::asciiLetters();
    codes.push_back(kZhe);
    auto made = std::make_shared<ttf::Font>();
    CHECK(!made->load(test::boxFont(codes)));
    const font::ExtraLetters extra = font::translationLetters(made);
    const std::optional<font::Glyph> zhe = extra(kZhe);
    CHECK(zhe.has_value());
    if (zhe) {
        CHECK(std::any_of(zhe->begin(), zhe->end(), [](uint8_t row) { return row != 0; }));
        CHECK(std::all_of(zhe->begin(), zhe->end(), [](uint8_t row) { return row < (1u << font::kGlyphColumns); }));
    }
    CHECK(!extra('A').has_value()); // the font's own, kept

    // A letter wider than the cell: its columns squeezed in, both edges
    // kept (a bar at each, far apart).
    std::vector<test::TestGlyph> glyphs;
    for (size_t i = 0; i < codes.size(); ++i)
        glyphs.push_back({{{50, 0}, {50, 700}, {450, 700}, {450, 0}}, {3}, {}, 500});
    glyphs.back() = {
        {{0, 0}, {0, 700}, {150, 700}, {150, 0}, {1850, 0}, {1850, 700}, {2000, 700}, {2000, 0}}, {3, 7}, {}, 2000};
    auto wide = std::make_shared<ttf::Font>();
    CHECK(!wide->load(test::testFont(glyphs, {}, {}, {}, codes, 800, -200)));
    const std::optional<font::Glyph> squeezed = font::translationLetters(wide)(kZhe);
    CHECK(squeezed && std::any_of(squeezed->begin(), squeezed->end(), [](uint8_t row) { return row == 0x11; }));
    CHECK(font::drawsLetter(kZhe, extra));

    // Drawn everywhere once given, and as before once taken back.
    const std::vector<uint8_t> standIn = drawn(kZhe);
    font::setExtraLetters(extra);
    const std::vector<uint8_t> withPack = drawn(kZhe);
    const std::vector<uint8_t> a = drawn('A');
    font::setExtraLetters(nullptr);
    CHECK(withPack != standIn);
    CHECK(a == drawn('A'));
    CHECK(drawn(kZhe) == standIn);

    // The adapter's one font: Reluva's, by the same test.
    DirectoryArchive none;
    TranslationFonts fonts;
    CHECK(!translationAdapter()->letters(none, false, fonts));
    CHECK(fonts.size() == 1 && fonts.count(std::string(kTranslationFont)));
    if (fonts.size() == 1) {
        const auto &draws = fonts.begin()->second;
        CHECK(draws('A') && !draws(kZhe));
    }
}

void testColumns(const std::filesystem::path &) {
    CHECK(font::column("Abc", 5) == "Abc  ");
    CHECK(font::column("Abcdef", 3) == "Abc");
    CHECK(font::column("Abcdef", 3, false) == "Abcdef");
    // By letter: Лондон is twelve bytes and six letters.
    const std::string london = "\xd0\x9b\xd0\xbe\xd0\xbd\xd0\xb4\xd0\xbe\xd0\xbd";
    CHECK(font::column(london, 3) == "\xd0\x9b\xd0\xbe\xd0\xbd");
    CHECK(font::column(london, 8) == london + "  ");
    CHECK(font::length(font::column(london, 8)) == 8);
}

// Reluva's own table: each line once, and what ownTextFile gives is its
// English a line each.
void testOwnTable(const std::filesystem::path &) {
    // Each line once: a line twice would be two of the table's rows for one key.
    std::vector<std::string_view> lines = ownLines();
    std::stable_sort(lines.begin(), lines.end());
    CHECK(std::adjacent_find(lines.begin(), lines.end()) == lines.end());
    for (const std::string_view line : kOwnText)
        CHECK(!line.empty() && line.find_first_of("\t\r\n") == std::string_view::npos);
    const std::string file = ownTextFile(ownLines());
    CHECK(file.rfind(std::string(kOwnText.front()) + "\r\n", 0) == 0);
    CHECK(std::count(file.begin(), file.end(), '\n') == std::ptrdiff_t(ownLines().size()));
    constexpr OwnLine kLine("%1 laps");
    CHECK(kLine.english() == "%1 laps");
}

// An install releaseFiles mounts: an .ar archive beside writeGame's folders.
void writeInstall(const std::filesystem::path &dir) {
    writeGame(dir);
    const auto ar = test_support::buildAr({{"tune/core.txt", bytesOf("core"), {}}});
    CHECK(writeFile(dir / "mm2core.ar", ar));
}

// The game's files as the adapter has them: with reluva.txt, Reluva's
// own lines, whose English the adapter lists.
void testOwnText(const std::filesystem::path &tmp) {
    writeInstall(tmp / "game");
    std::unique_ptr<Archive> files;
    CHECK(!releaseFiles(tmp / "game", {}, files));
    if (!files)
        return;
    CHECK(files->has("reluva.txt") && files->has("RELUVA.TXT"));
    const std::vector<std::string> names = files->list();
    CHECK(std::count(names.begin(), names.end(), "reluva.txt") == 1);
    std::vector<uint8_t> bytes;
    CHECK(!files->read("reluva.txt", bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == ownTextFile(ownLines()));
    const auto adapter = translationAdapter();
    size_t own = 0;
    for (const TranslatableText &line : adapter->text(*files))
        if (line.key.file == "reluva.txt") {
            CHECK(line.key.key == line.english && line.font == kTranslationFont);
            ++own;
        }
    CHECK(own == ownLines().size());
    CHECK(adapter->table("reluva.txt") == "reluva.tsv");
    CHECK(adapter->table("reluva-help.txt") == "help.tsv");
    // The help's words only where the game has its help, and one it can read.
    CHECK(!files->has("reluva-help.txt"));
    CHECK(writeFile(tmp / "game" / "MM2HELP.HLP", bytesOf("not a help")));
    std::unique_ptr<Archive> withHelp;
    CHECK(!releaseFiles(tmp / "game", {}, withHelp));
    if (!withHelp)
        return;
    CHECK(withHelp->has("reluva-help.txt") && withHelp->read("reluva-help.txt", bytes));
    for (const TranslatableText &line : adapter->text(*withHelp))
        CHECK(line.key.file != "reluva-help.txt");
    std::filesystem::remove(tmp / "game" / "MM2HELP.HLP");
    // A mod's reluva.txt is listed once, and is the one read.
    std::filesystem::create_directories(tmp / "mod");
    CHECK(writeFile(tmp / "mod" / "reluva.txt", bytesOf("Fog\tNebel\r\n")));
    std::unique_ptr<Archive> modded;
    CHECK(!releaseFiles(tmp / "game", {tmp / "mod"}, modded));
    if (!modded)
        return;
    const std::vector<std::string> moddedNames = modded->list();
    CHECK(std::count_if(moddedNames.begin(), moddedNames.end(),
                        [](const std::string &name) { return normalizeArchiveName(name) == "reluva.txt"; }) == 1);
    CHECK(!modded->read("reluva.txt", bytes) && std::string(bytes.begin(), bytes.end()) == "Fog\tNebel\r\n");
}

void testFillOwnText(const std::filesystem::path &) {
    const auto adapter = translationAdapter();
    const std::map<TranslationKey, std::string> applied = {
        {{"reluva.txt", "%1 laps", ""}, "%1 \xd0\xba\xd1\x80\xd1\x83\xd0\xb3\xd0\xb0"},
        {{"reluva.txt", "No limit", ""}, "Sans\tlimite"}, // a tab: kept English
        {{"reluva.txt", "Fog", ""}, "Brouillard\r\n"},    // a line's end, too
        {{"reluva.txt", "Rain", ""}, "Pluie"},
    };
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill("reluva.txt", bytesOf(ownTextFile(ownLines())), applied, out, &filled));
    CHECK(filled == 2);
    const std::string text(out.begin(), out.end());
    CHECK(text.find("\r\n%1 laps\t%1 \xd0\xba\xd1\x80\xd1\x83\xd0\xb3\xd0\xb0\r\n") != std::string::npos);
    CHECK(text.find("\r\nRain\tPluie\r\n") != std::string::npos);
    CHECK(text.find("\r\nNo limit\r\n") != std::string::npos && text.find("\r\nFog\r\n") != std::string::npos);
    std::vector<TranslatableText> lines;
    for (const auto &[key, translation] : applied)
        lines.push_back({key, key.key, std::string(kTranslationFont)});
    const auto refused = adapter->overlong(DirectoryArchive(), lines, applied);
    CHECK(refused.size() == 2);
    for (const auto &line : refused)
        CHECK(line.key.key == "No limit" || line.key.key == "Fog");
}

// The help's words: those that keep their marks filled, under the heading the viewer takes them by.
void testFillHelp(const std::filesystem::path &) {
    const auto adapter = translationAdapter();
    const std::vector<uint8_t> english =
        bytesOf("# english\ntopic 1 title\tRules\ntopic 1 paragraph 1\tSee {link 2}Scoring{/link}.\n");
    const std::map<TranslationKey, std::string> applied = {
        {{"reluva-help.txt", "topic 1 title", ""}, "Regeln"},
        {{"reluva-help.txt", "topic 1 paragraph 1", ""}, "Punkte sehen."},
    };
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill("reluva-help.txt", english, applied, out, &filled));
    CHECK(filled == 1);
    CHECK(std::string(out.begin(), out.end()) == "# translation\ntopic 1 title\tRegeln\n");
    const std::vector<TranslatableText> lines = {
        {{"reluva-help.txt", "topic 1 title", ""}, "Rules", std::string(kTranslationFont)},
        {{"reluva-help.txt", "topic 1 paragraph 1", ""}, "See {link 2}Scoring{/link}.", std::string(kTranslationFont)},
    };
    const auto refused = adapter->overlong(DirectoryArchive(), lines, applied);
    CHECK(refused.size() == 1 && refused.front().key.key == "topic 1 paragraph 1");
}

void testFillRewards(const std::filesystem::path &) {
    const auto adapter = translationAdapter();
    const std::string file = "race/london/london_rewards.csv";
    const std::map<TranslationKey, std::string> applied = {
        {{file, "row 2", ""}, "Une peinture, pour elle !"},
        {{file, "row 1", ""}, "Bravo,"}, // a comma at its end: parseRewards would cut it
    };
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill(file, bytesOf(kRewards), applied, out, &filled));
    CHECK(filled == 1);
    CHECK(std::string(out.begin(), out.end()) == "RaceType,RaceNum,CarName,VariantNum,Message\r\n"
                                                 "blitz,half,vpbug,0,Congratulations! A car,\r\n"
                                                 "blitz,all,vpbug,4,Une peinture, pour elle !\r\n\r\n");
    // Both, the first shorter than its English.
    const std::map<TranslationKey, std::string> both = {{{file, "row 1", ""}, "Bravo"},
                                                        {{file, "row 2", ""}, "Une peinture, pour elle !"}};
    CHECK(!adapter->fill(file, bytesOf(kRewards), both, out, &filled));
    CHECK(filled == 2 && std::string(out.begin(), out.end()) == "RaceType,RaceNum,CarName,VariantNum,Message\r\n"
                                                                "blitz,half,vpbug,0,Bravo,\r\n"
                                                                "blitz,all,vpbug,4,Une peinture, pour elle !\r\n\r\n");
    std::vector<TranslatableText> lines;
    for (const auto &[key, translation] : applied)
        lines.push_back({key, "", std::string(kTranslationFont)});
    const auto refused = adapter->overlong(DirectoryArchive(), lines, applied);
    CHECK(refused.size() == 1 && refused.front().key.key == "row 1");
}

// A pack's reluva.tsv through to what the game's strings say.
void testSay(const std::filesystem::path &tmp) {
    writeInstall(tmp / "game");
    const std::filesystem::path pack = tmp / "pack";
    std::filesystem::create_directories(pack);
    CHECK(writeFile(pack / "reluva.mod.ini", bytesOf("[mod]\nschema = 1\nid = mm2-fr\ntype = translation\n\n"
                                                     "[compatibility]\nengine = age\ngame = mm2\n\n"
                                                     "[translation]\nlanguage = fr\n")));
    CHECK(writeFile(pack / "reluva.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\n"
                                                 "reluva.txt\t%1 laps\t\t%1 laps\t%1 tours\n"
                                                 "reluva.txt\t%1, %2\t\t%1, %2\t%2 : %1\n")));
    std::unique_ptr<Archive> all;
    CHECK(!releaseFiles(tmp / "game", {}, all));
    SearchSet files;
    files.add(std::move(all), 0);
    std::vector<std::string> log;
    font::ExtraLetters letters;
    CHECK(!translateFiles(files, nullptr, pack, log, letters));
    GameStrings strings;
    CHECK(!strings.load(files));
    CHECK(strings.get(1) == "Hello");
    CHECK(strings.say("%1 laps", {"3"}) == "3 tours");
    CHECK(strings.say("%1, %2", {"Blitz", "London"}) == "London : Blitz");
    CHECK(strings.say("No limit") == "No limit");
    // Without a pack, the English, though the strings had the pack's before.
    std::unique_ptr<Archive> plain;
    CHECK(!releaseFiles(tmp / "game", {}, plain));
    SearchSet plainFiles;
    plainFiles.add(std::move(plain), 0);
    CHECK(!strings.load(plainFiles));
    CHECK(strings.say("%1 laps", {"3"}) == "3 laps");
    GameStrings english;
    CHECK(english.say("%1 laps", {"3"}) == "3 laps");
    CHECK(text::withArgs("%1%% %2 %3", {"a", "b"}) == "a%% b ");
}

} // namespace

static const reluva::test::Suite kSuite("age.unit.translation", {
                                                                    {"font names", testFontNames},
                                                                    {"text", testText},
                                                                    {"fill tune files", testFillTune},
                                                                    {"fill strings", testFillStrings},
                                                                    {"letters", testLetters},
                                                                    {"columns", testColumns},
                                                                    {"own table", testOwnTable},
                                                                    {"own text", testOwnText},
                                                                    {"fill own text", testFillOwnText},
                                                                    {"fill help", testFillHelp},
                                                                    {"fill rewards", testFillRewards},
                                                                    {"cuts", testCuts},
                                                                    {"lobby columns", testLobbyColumns},
                                                                    {"own rooms", testOwnRooms},
                                                                    {"say", testSay},
                                                                });
