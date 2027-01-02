// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue's translation (T11): Reluva's own lines and what goes in them,
// dialogInfo.res's labels written over, the adapter's text and what it
// writes, a font's letters built of its own, and a pack written into a
// layer the game reads.

#include "common/text.h"
#include "engines/clue/formats/resi.h"
#include "engines/clue/game/play.h"
#include "engines/clue/game_data.h"
#include "engines/clue/own_text.h"
#include "engines/clue/translation.h"
#include "engines/clue/ui/ui.h"
#include "tests/engines/clue/support.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <tuple>

namespace reluva::clue::testing {

namespace {

// Files by name, as the game's are found.
class Files : public Archive {
public:
    explicit Files(std::map<std::string, Bytes> files) : _files(std::move(files)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, bytes] : _files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _files.count(std::string(name)) != 0; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto it = _files.find(std::string(name));
        if (it == _files.end())
            return Error::fail("no " + std::string(name));
        out = it->second;
        return Error::success();
    }
    std::string describe() const override { return "test files"; }

private:
    std::map<std::string, Bytes> _files;
};

Bytes bytesOf(std::string_view s) {
    return {s.begin(), s.end()};
}

std::string textOf(const Bytes &b) {
    return {b.begin(), b.end()};
}

Bytes readBytes(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

} // namespace

static void testOwnText() {
    CHECK(text::withArgs("is|%1", {"Ann"}) == "is|Ann");
    CHECK(text::withArgs("%2 then %1", {"a", "b"}) == "b then a");
    CHECK(text::withArgs("Game %1", {}) == "Game ");
    CHECK(text::withArgs("100% %x%", {"no"}) == "100% %x%");

    const auto found = argsOf("%1: %2/%3", "Den: 2/4");
    CHECK(found && found->size() == 3 && (*found)[0] == "Den" && (*found)[1] == "2" && (*found)[2] == "4");
    // What stands for a value runs to the pattern's last text, wherever it is.
    const auto colons = argsOf("%1: %2/%3", "a: b: 1/2");
    CHECK(colons && (*colons)[0] == "a" && (*colons)[1] == "b: 1");
    const auto joined = argsOf("%1 has joined.", "Ann has joined.");
    CHECK(joined && joined->size() == 1 && (*joined)[0] == "Ann");
    CHECK(!argsOf("%1 has joined.", "Ann has left."));
    // A value last in its pattern runs to the line's last of what follows.
    const auto dotted = argsOf("%1.", "Mr. X.");
    CHECK(dotted && dotted->size() == 1 && (*dotted)[0] == "Mr. X");
    CHECK(!argsOf("%1: %2/%3 playing", "Den: 2/4"));
    CHECK(!argsOf("Variant: Classic.", "Variant: Classic. "));
    CHECK(!argsOf("Variant: Classic.", "Variant: Class"));
    const auto exact = argsOf("Variant: Classic.", "Variant: Classic.");
    CHECK(exact && exact->empty());

    // Every line in the file, each ended as Windows ends them.
    const std::string file = ownTextFile();
    size_t lines = 0;
    for (size_t at = file.find("\r\n"); at != std::string::npos; at = file.find("\r\n", at + 2))
        ++lines;
    CHECK(lines == ownText().size());
    CHECK(file.rfind("Novice CPU\r\n", 0) == 0);
}

static void testResiTexts() {
    const Bytes original = resiFile();
    Bytes out;
    CHECK(!writeResiTexts(original, {}, out));
    CHECK(out == original);

    std::map<std::pair<int32_t, size_t>, std::string> texts;
    texts[{7, 0}] = "Voulez-vous vraiment|quitter Clue ?";
    texts[{7, 1}] = "";
    texts[{7, 2}] = std::string(300, 'n');
    texts[{7, 3}] = "x";
    texts[{8, 0}] = "nowhere";
    CHECK(!writeResiTexts(original, texts, out));
    Resi resi;
    CHECK(!parseResi(out, resi));
    const ResiDialog *d = resi.dialog(7);
    CHECK(d && d->controls.size() == 4);
    if (d && d->controls.size() == 4) {
        CHECK(d->controls[0].text == "Voulez-vous vraiment|quitter Clue ?");
        CHECK(d->controls[1].text.empty() && d->controls[1].animation == "menu:AexitYesBtn");
        CHECK(d->controls[2].text == std::string(kResiTextBytes, 'n'));
        CHECK(d->controls[2].animation == "menu:AexitNoBtn" && d->controls[2].group == 1);
        CHECK(d->controls[3].text == "x" && d->controls[3].items == std::vector<std::string>({"one", "two"}));
    }
    // A place a file hasn't got is one it can't be written.
    CHECK(writeResiTexts({'R', 'I', 'F', 'F'}, texts, out));
}

static void testAdapterText() {
    const auto adapter = translationAdapter();
    const Files files({{"tickerstrings.txt", bytesOf("One.\r\n\r\nTwo.\r\n")},
                       {"notepad.txt", bytesOf("// a note\r\nSuspects\r\nMiss Scarlet\r\n")},
                       {"setup.txt", bytesOf("Setup\n\xB7 a card")},
                       {"dialoginfo.res", resiFile()},
                       {"other.txt", bytesOf("not shown")},
                       {"reluva.txt", bytesOf(ownTextFile())}});
    const std::vector<TranslatableText> text = adapter->text(files);
    std::map<std::pair<std::string, std::string>, TranslatableText> byKey;
    for (const TranslatableText &line : text)
        byKey.emplace(std::make_pair(line.key.file, line.key.key), line);
    const auto at = [&](const std::string &file, const std::string &key) -> TranslatableText {
        const auto it = byKey.find({file, key});
        return it == byKey.end() ? TranslatableText{} : it->second;
    };
    CHECK(byKey.size() == 2 + 2 + 2 + 3 + ownText().size());
    CHECK(byKey.count({"tickerstrings.txt", "line 1"}) && byKey.count({"tickerstrings.txt", "line 3"}));
    CHECK(!byKey.count({"tickerstrings.txt", "line 2"}));
    CHECK(!byKey.count({"notepad.txt", "line 1"}) && byKey.count({"notepad.txt", "line 2"}));
    CHECK(at("setup.txt", "line 2").english == "\xC2\xB7 a card");
    CHECK(at("dialoginfo.res", "dialog 7 / control 0").english == "Are you sure you wish|to exit Clue?");
    CHECK(at("dialoginfo.res", "dialog 7 / control 0").font == "largeu");
    CHECK(byKey.count({"dialoginfo.res", "dialog 7 / control 2"}) &&
          !byKey.count({"dialoginfo.res", "dialog 7 / control 3"}));
    CHECK(at("reluva.txt", "Game %1").english == "Game %1");
    // The fonts' names as the check knows them: the ticker's sentences
    // apart, as they're drawn without line breaks.
    CHECK(at("tickerstrings.txt", "line 1").font == ", ticker line");
    CHECK(at("reluva.txt", "Game %1").font == ", Reluva's");

    CHECK(adapter->table("tickerstrings.txt") == "ticker.tsv");
    CHECK(adapter->table("notepad.txt") == "notepad.tsv");
    CHECK(adapter->table("making an accusation.txt") == "how-to-play.tsv");
    CHECK(adapter->table("eai_credits.txt") == "credits.tsv");
    CHECK(adapter->table("dialoginfo.res") == "dialogs.tsv");
    CHECK(adapter->table("reluva.txt") == "reluva.tsv");

    // A pack's font in the game's place, by its files' names; its text
    // files are its tables', never its own.
    const Files pack({{"largeu.a", {1}}, {"largeu.res", {2}}, {"tickerstrings.txt", {3}}, {"small.a", {4}}});
    const Files game({{"largeu.a", {5}}, {"dialoginfo.res", resiFile()}, {"tickerstrings.txt", {6}}, {"small.a", {7}}});
    CHECK(adapter->packFiles(pack, game) == std::vector<std::string>({"largeu.a"}));
}

static void testAdapterFill() {
    const auto adapter = translationAdapter();
    std::map<TranslationKey, std::string> applied;
    applied[{"tickerstrings.txt", "line 3", ""}] = "Deux\nlignes.";
    applied[{"tickerstrings.txt", "line 2", ""}] = "a blank line, never shown";
    Bytes out;
    size_t filled = 0;
    CHECK(!adapter->fill("tickerstrings.txt", bytesOf("One.\r\n\r\nTwo.\r\nThree."), applied, out, &filled));
    // Each line in its place, its line end kept: a sentence is found by it.
    CHECK(textOf(out) == "One.\r\n\r\nDeux lignes.\r\nThree.");
    CHECK(filled == 1);

    applied.clear();
    applied[{"notepad.txt", "line 1", ""}] = "a note to itself";
    applied[{"notepad.txt", "line 2", ""}] = "Suspects \xC3\xA9";
    CHECK(!adapter->fill("notepad.txt", bytesOf("// a note\nSuspects\n"), applied, out, &filled));
    CHECK(textOf(out) == "// a note\nSuspects \xE9\n" && filled == 1);

    applied.clear();
    applied[{"dialoginfo.res", "dialog 7 / control 1", ""}] = "Oui";
    applied[{"dialoginfo.res", "dialog 7 / control 3", ""}] = "a list";
    CHECK(!adapter->fill("dialoginfo.res", resiFile(), applied, out, &filled));
    Resi resi;
    CHECK(!parseResi(out, resi) && filled == 1);
    const ResiControl *yes = resi.dialog(7) ? resi.dialog(7)->control(10001) : nullptr;
    CHECK(yes && yes->text == "Oui");

    applied.clear();
    applied[{"reluva.txt", "Novice CPU", ""}] = "D\xC3\xA9"
                                                "butant";
    applied[{"reluva.txt", "Game %1", ""}] = "Partie %1";
    CHECK(!adapter->fill("reluva.txt", {}, applied, out, &filled));
    const std::string own = textOf(out);
    CHECK(own.rfind("Novice CPU\tD\xE9"
                    "butant\r\nNormal CPU\r\n",
                    0) == 0);
    CHECK(own.find("\r\nGame %1\tPartie %1\r\n") != std::string::npos && filled == 2);

    // A Cyrillic pack's notepad, in Windows-1251; é, which that hasn't got, a '?'.
    applied.clear();
    applied[{"notepad.txt", "line 2", ""}] = "Тест é";
    CHECK(!adapter->forScript(TranslationScript::kCyrillic)
               ->fill("notepad.txt", bytesOf("// a note\nSuspects\n"), applied, out, &filled));
    CHECK(textOf(out) == "// a note\n\xD2\xE5\xF1\xF2 ?\n" && filled == 1);
    applied[{"notepad.txt", "line 2", ""}] = "Τεστ";
    CHECK(!adapter->forScript(TranslationScript::kGreek)
               ->fill("notepad.txt", bytesOf("// a note\nSuspects\n"), applied, out, &filled));
    CHECK(textOf(out) == "// a note\n\xD4\xE5\xF3\xF4\n");
}

static void testSay() {
    auto files = std::make_shared<Files>(std::map<std::string, Bytes>{
        {"Data/Classic/Text/reluva.txt",
         bytesOf("Game %1\tPartie %1\r\nis|%1\test|%1\r\nHuman\r\n%1 has joined.\t%1 est l\xE0.\r\n")}});
    GameData data;
    CHECK(!data.open(files, Language::kUS));
    CHECK(data.say("Game %1", {"2"}) == "Partie 2");
    CHECK(data.say("is|%1", {data.say("Human")}) == "est|Human");
    CHECK(data.say("Expert CPU") == "Expert CPU");
    CHECK(data.sayLine("Ann has joined.") == "Ann est l\xE0.");
    CHECK(data.sayLine("Ann: has joined") == "Ann: has joined");

    GameData english;
    CHECK(!english.open(std::make_shared<Files>(std::map<std::string, Bytes>{}), Language::kUS));
    CHECK(english.sayLine("Ann has joined.") == "Ann has joined.");
    CHECK(english.say("Game %1", {"7"}) == "Game 7");
}

// A font of three glyphs: ' and E white bars, R three colours; É it lacks.
static Bytes fontAnimation() {
    Bytes r = {'A', 'N', 'I', 'M'};
    put16(r, 0x200);
    r.push_back(0); // no name
    r.insert(r.end(), {10, 0, 1});
    put16(r, 0x53); // frames: a character each, to R
    put16(r, 2);    // images
    put16(r, 9);    // its cell
    put16(r, 8);
    put32(r, 10);
    put32(r, 136);
    put32(r, 4 + 0x53 * 10);
    putText(r, "font:Ibar");
    putText(r, "font:Icolours");
    put32(r, 0);
    for (int c = 0; c < 0x53; ++c) {
        put16(r, c == 0x27 || c == 0x45 ? 0 : c == 0x52 ? 1 : Animation::kNoImage);
        r.insert(r.end(), 8, 0);
    }
    return r;
}

static void testFontLetters() {
    auto files = std::make_shared<Files>(
        std::map<std::string, Bytes>{{"font.a", pack(drive({{"Afont", fontAnimation()}}))},
                                     {"font.res", pack(drive({{"Ibar", image100()}, {"Icolours", image200()}}))}});
    GameData data;
    CHECK(!data.open(files, Language::kUS));
    const ResiFont font{0, "font:Afont", 1, 0};
    const FontLetters letters = fontLetters(data, font);
    CHECK(letters.letters != nullptr);
    if (!letters.letters)
        return;
    // Clear, then white, then the colours as the glyphs bring them.
    CHECK(letters.colours.size() == 5);
    CHECK(letters.colours[0][3] == 0 && letters.colours[1] == (std::array<uint8_t, 4>{255, 255, 255, 255}));
    const BitmapGlyph *e = letters.letters->glyph('E');
    CHECK(e && e->width == 5 && e->height == 8);
    if (e && e->width == 5 && e->height == 8)
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 5; ++x)
                CHECK(e->pixels[size_t(y * 5 + x)] == ((y == 3 && (x == 1 || x == 2)) ? 1 : 0));
    CHECK(!letters.letters->has('B'));
    CHECK(letters.letters->builds(0xC9)); // É: E and the apostrophe for its acute

    // The font draws it as a letter of its own: a cell's width and spacing,
    // where a letter it can't draw is a blank's (a third of the cell).
    const BitmapFont drawn(data, font, false);
    CHECK(drawn.width("E") == 6);
    CHECK(drawn.width("\xC9") == 6);
    CHECK(drawn.width("B") == 4);
    // È: no grave, nor anything like one; past the font's last frame, so
    // as the game draws it, it takes no room.
    CHECK(drawn.width("\xC8") == 0);

    // A font the game hasn't got has no letters.
    const FontLetters none = fontLetters(data, ResiFont{0, "font:Anone", 0, 0});
    CHECK(!none.letters && none.colours.empty());
}

// Three fonts, all the test font: a dialog of a box 20 by 8 (a line) with
// "EE" in it, a button with no picture, a box too small for its own "EE",
// one of a line with two, and a button with no text; and a dialog that
// scrolls, with the same box.
static Bytes measuredResi() {
    Bytes b = {'R', 'E', 'S', 'I', 2, 3};
    for (uint32_t id = 0; id < 3; ++id) {
        put32(b, id);
        putResiText(b, "font:Afont");
        put32(b, 1);
        put32(b, 0);
    }
    for (int i = 0; i < 9; ++i)
        put32(b, i == 0 ? 3 : 0);
    putResiText(b, "");
    b.push_back(5);
    putControl(b, 1, 1, 0, 0, 20, 8, 0, 0, 0, "EE", "");
    putControl(b, 3, 2, 0, 20, 0, 0, 1, 0, 0, "E", "");
    putControl(b, 1, 3, 0, 30, 10, 38, 0, 0, 0, "EE", "");    // its English over its box
    putControl(b, 1, 4, 0, 40, 20, 48, 0, 0, 0, "EE|EE", ""); // two lines in a box of one
    putControl(b, 3, 5, 0, 50, 0, 0, 1, 0, 0, "", "");        // set as the game goes
    // A dialog whose text scrolls: its box as tall as it needs.
    for (int i = 0; i < 9; ++i)
        put32(b, i == 0 ? 4 : 0);
    putResiText(b, "");
    b.push_back(2);
    putControl(b, 1, 1, 0, 0, 20, 8, 0, 0, 0, "EE", "");
    putControl(b, 8, 2, 30, 0, 40, 8, 0, 0, 0, "menu:Iknob", "");
    return b;
}

static void testOverlong() {
    const auto adapter = translationAdapter();
    const Files files({{"font.a", pack(drive({{"Afont", fontAnimation()}}))},
                       {"font.res", pack(drive({{"Ibar", image100()}, {"Icolours", image200()}}))},
                       {"dialoginfo.res", measuredResi()},
                       {"tickerstrings.txt", bytesOf("E\r\n" + std::string(300, 'E') + "\r\n")},
                       {"notepad.txt", bytesOf("EE\r\nE\r\n")},
                       {"setup.txt", bytesOf("E\r\n")}});
    const std::vector<TranslatableText> text = adapter->text(files);
    const auto overlong = [&](const std::string &file, const std::string &key, const std::string &written) {
        std::map<TranslationKey, std::string> applied;
        applied[{file, key, ""}] = written;
        const std::vector<TranslationOverflow> found = adapter->overlong(files, text, applied);
        return found.size() == 1 && found[0].key == TranslationKey{file, key, ""} ? found[0].detail
               : found.empty()                                                    ? std::string("fits")
                                                                                  : std::string("other");
    };
    // A box's width and lines; a word too wide for it is one line.
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 0", "EEE") == "fits");
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 0", "EEEE") == "24 pixels wide, the box holds 20");
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 0", "EE EE EE") == "3 lines, the box holds 1");
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 0", std::string(300, 'E')) == "300 bytes, a label holds 255");
    // A button with no picture has no box to be too wide for.
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 1", "EEEEEEEEEE") == "fits");
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 1", std::string(255, 'E')) == "fits");
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 1", std::string(256, 'E')) == "256 bytes, a label holds 255");
    // A box its English is over holds as much as the English.
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 2", "EE") == "fits");
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 2", "EEE") == "18 pixels wide, the box holds 12");
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 3", "EE|EE") == "fits");
    CHECK(overlong("dialoginfo.res", "dialog 3 / control 3", "EE|EE|EE") == "3 lines, the box holds 2");
    // A label the game leaves empty, to fill as it goes, isn't a line.
    CHECK(std::none_of(text.begin(), text.end(),
                       [](const TranslatableText &line) { return line.key.key == "dialog 3 / control 4"; }));
    // Text that scrolls has the lines it needs.
    CHECK(overlong("dialoginfo.res", "dialog 4 / control 0", "EE EE EE") == "fits");
    // The notepad's rows hold its widest English line, "EE".
    CHECK(overlong("notepad.txt", "line 2", "EE") == "fits");
    CHECK(overlong("notepad.txt", "line 2", "EEE") == "18 pixels wide, the line holds 12");
    // The ticker's strip, 558 pixels: its glyphs drawn packed, ink to ink.
    CHECK(overlong("tickerstrings.txt", "line 1", std::string(20, 'E')) == "fits");
    CHECK(overlong("tickerstrings.txt", "line 1", std::string(300, 'E')).find(", the line holds 558") !=
          std::string::npos);
    // Or its English's, if that is longer, as two of the game's own are.
    CHECK(overlong("tickerstrings.txt", "line 2", std::string(300, 'E')) == "fits");
    CHECK(overlong("tickerstrings.txt", "line 2", std::string(301, 'E')) != "fits");
    // How to Play scrolls.
    CHECK(overlong("setup.txt", "line 1", std::string(300, 'E')) == "fits");
}

// Labels whose room is what's around them (T70), in the test font, 8 rows
// a line: a title across the screen under a picture (5), and over one
// (6); a label of no bottom over another's (7), and over an alternative
// to it, both hidden at first (8).
static Bytes placedResi() {
    Bytes b = {'R', 'E', 'S', 'I', 4, 3};
    for (uint32_t id = 0; id < 3; ++id) {
        put32(b, id);
        putResiText(b, "font:Afont");
        put32(b, 1);
        put32(b, 0);
    }
    const auto dialog = [&](int id) {
        for (int i = 0; i < 9; ++i)
            put32(b, i == 0 ? id : 0);
        putResiText(b, "");
        b.push_back(2);
    };
    dialog(5);
    putControl(b, 0, 9999, 200, 0, 0, 0, 0, 0, 0, "font:Ibar", "");
    putControl(b, 1, 9999, 0, 20, -1, 28, 1, 0, 0, "E", "");
    dialog(6);
    putControl(b, 1, 9999, 0, 20, -1, 28, 1, 0, 0, "E", "");
    putControl(b, 0, 9999, 200, 40, 0, 0, 0, 0, 0, "font:Ibar", "");
    dialog(7);
    putControl(b, 1, 1, 0, 0, 20, 0, 1, 0, 0, "EE", "");
    putControl(b, 1, 2, 0, 9, 20, 17, 1, 0, 1, "E", "");
    dialog(8);
    putControl(b, 1, 1, 0, 0, 20, 0, 1, 0, 1, "EE", "");
    putControl(b, 1, 2, 0, 9, 20, 17, 1, 0, 1, "E", "");
    return b;
}

static void testOverlongPlaced() {
    const auto adapter = translationAdapter();
    const Files files({{"font.a", pack(drive({{"Afont", fontAnimation()}}))},
                       {"font.res", pack(drive({{"Ibar", image100()}, {"Icolours", image200()}}))},
                       {"dialoginfo.res", placedResi()}});
    const std::vector<TranslatableText> text = adapter->text(files);
    const auto overlong = [&](const std::string &key, const std::string &written) {
        std::map<TranslationKey, std::string> applied;
        applied[{"dialoginfo.res", key, ""}] = written;
        const std::vector<TranslationOverflow> found = adapter->overlong(files, text, applied);
        return found.size() == 1 && found[0].key.key == key ? found[0].detail
               : found.empty()                              ? std::string("fits")
                                                            : std::string("other");
    };
    // The plate is the picture's 3 pixels, held as wide as the English's 6.
    CHECK(overlong("dialog 5 / control 1", "E") == "fits");
    CHECK(overlong("dialog 5 / control 1", "EE") == "12 pixels wide, the plate it's drawn on holds 6");
    CHECK(overlong("dialog 6 / control 0", "EEEEEEEEEE") == "fits");
    // A line over the label under it; none under an alternative.
    CHECK(overlong("dialog 7 / control 0", "EEE") == "fits");
    CHECK(overlong("dialog 7 / control 0", "EE EE") == "2 lines, the room above the label below holds 1");
    CHECK(overlong("dialog 8 / control 0", "EE EE EE") == "fits");
}

// The dialogs Reluva's own lines are put in, their controls at their
// places, each box in the test font: the picker's seats, two lines of
// 200 pixels (17); Host Game's title, its label of a line 120 wide and
// its name's box 300 wide (11); Load Game's slots 100 wide (3) and Save
// Game's 50 (36); the lobby's chat, lines 240 wide (13).
static Bytes ownResi() {
    Bytes b = {'R', 'E', 'S', 'I', 5, 3};
    for (uint32_t id = 0; id < 3; ++id) {
        put32(b, id);
        putResiText(b, "font:Afont");
        put32(b, 1);
        put32(b, 0);
    }
    const auto dialog = [&](int id, size_t controls, const std::function<void(size_t)> &control) {
        for (int i = 0; i < 9; ++i)
            put32(b, i == 0 ? id : 0);
        putResiText(b, "");
        b.push_back(uint8_t(controls));
        for (size_t c = 0; c < controls; ++c)
            control(c);
    };
    const auto blank = [&] { putControl(b, 0, 9999, 0, 0, 0, 0, 0, 0, 0, "", ""); };
    dialog(17, 29, [&](size_t c) {
        if (c >= 23)
            putControl(b, 1, int(c), 0, 0, 200, 16, 1, 0, 1, "is", "");
        else
            blank();
    });
    dialog(11, 13, [&](size_t c) {
        if (c == 1)
            putControl(b, 1, 9999, 0, 0, 60, 8, 1, 0, 0, "Host Game", "");
        else if (c == 4)
            putControl(b, 1, 9999, 0, 10, 120, 18, 1, 0, 0, "Please Enter a Game Name", "");
        else if (c == 12)
            putControl(b, 5, 0, 0, 20, 300, 28, 0, 0, 0, "", "");
        else
            blank();
    });
    dialog(3, 10, [&](size_t c) {
        if (c >= 2)
            putControl(b, 3, int(c) - 2, 0, 0, 100, 8, 1, 0, 0, "", "");
        else
            blank();
    });
    dialog(36, 19, [&](size_t c) {
        if (c >= 4 && c % 2 == 0)
            putControl(b, 3, int(c / 2), 0, 0, 50, 8, 1, 0, 0, "", "");
        else
            blank();
    });
    dialog(13, 40, [&](size_t c) {
        if (c >= 37)
            putControl(b, 1, int(c) + 24, 0, 0, 240, 8, 0, 0, 0, "", "");
        else
            blank();
    });
    return b;
}

// Reluva's own lines held to the boxes they're put in (T69), what fills
// their %n at its longest: a name 32 of the font's widest letters, a slot
// its widest digit; the system's error as it's written.
static void testOverlongOwn() {
    const auto adapter = translationAdapter();
    const Files files({{"font.a", pack(drive({{"Afont", fontAnimation()}}))},
                       {"font.res", pack(drive({{"Ibar", image100()}, {"Icolours", image200()}}))},
                       {"dialoginfo.res", ownResi()},
                       {kOwnTextFile, bytesOf(ownTextFile())}});
    const std::vector<TranslatableText> text = adapter->text(files);
    const auto told = [&](const std::map<std::string, std::string> &written) {
        std::map<TranslationKey, std::string> applied;
        for (const auto &[english, line] : written)
            applied[{kOwnTextFile, english, ""}] = line;
        std::map<std::string, std::string> out;
        for (const TranslationOverflow &o : adapter->overlong(files, text, applied))
            out[o.key.key] = o.detail;
        return out;
    };
    const auto overlong = [&](const std::string &english, const std::string &written) {
        const auto found = told({{english, written}});
        return found.empty() ? std::string("fits") : found.size() == 1 ? found.begin()->second : std::string("other");
    };
    // A seat's two lines, its name 32 letters of 6 pixels.
    CHECK(overlong("is|%1", "is|%1E") == "fits");
    CHECK(overlong("is|%1", "is|%1EE") == "204 pixels wide, the box holds 200, in dialog 17's control 23");
    CHECK(overlong("is|%1", "is|%1|E") == "3 lines, the box holds 2, in dialog 17's control 23");
    // A computer's level is drawn in it, as the pack has it.
    CHECK(overlong("Novice CPU", std::string(33, 'E')) == "fits");
    CHECK(overlong("Novice CPU", std::string(34, 'E')) ==
          "204 pixels wide, the box holds 200, in dialog 17's control 23");
    CHECK(told({{"is|%1", "is|%1E"}, {"Human", std::string(32, 'E')}}).empty());
    CHECK((told({{"is|%1", "is|%1E"}, {"Human", std::string(33, 'E')}}) ==
           std::map<std::string, std::string>{
               {"Human", "204 pixels wide, the box holds 200, in dialog 17's control 23"}}));

    // The game's name in its box: the name, a blank's 4 pixels, then 17 letters.
    CHECK(overlong("%1 Game", "%1 " + std::string(17, 'E')) == "fits");
    CHECK(overlong("%1 Game", "%1 " + std::string(18, 'E')) ==
          "304 pixels wide, the box holds 300, in dialog 11's control 12");
    // The system's error, as it's written: %1 two blanks.
    CHECK(overlong("Cannot host: %1", std::string(18, 'E') + "%1") == "fits");
    CHECK(overlong("Cannot host: %1", std::string(19, 'E') + "%1") ==
          "122 pixels wide, the box holds 120, in dialog 11's control 4");
    CHECK(overlong("Join Game", std::string(10, 'E')) == "fits");
    CHECK(overlong("Join Game", std::string(11, 'E')) == "66 pixels wide, the box holds 60, in dialog 11's control 1");

    // A slot's name held to the smaller of its buttons, Save Game's; its
    // number a blank, the font having no digits.
    CHECK(overlong("Game %1", "EEEEEEE%1") == "fits");
    CHECK(overlong("Game %1", "EEEEEEEE%1") == "52 pixels wide, the box holds 50, in dialog 36's control 4");

    // The chat's line: a name and 8 letters, or the port's five blanks and 36.
    CHECK(overlong("%1 has joined.", "%1" + std::string(8, 'E')) == "fits");
    CHECK(overlong("%1 has joined.", "%1" + std::string(9, 'E')) ==
          "246 pixels wide, the box holds 240, in dialog 13's control 37");
    CHECK(overlong("Hosting on port %1.", "%1" + std::string(36, 'E')) == "fits");
    CHECK(overlong("Hosting on port %1.", "%1" + std::string(37, 'E')) ==
          "242 pixels wide, the box holds 240, in dialog 13's control 37");
    // A line whose dialog isn't there isn't held.
    CHECK(overlong("The game is full.", std::string(300, 'E')) == "fits");
}

// How to Play's boxes, the front end's 60 pixels wide and the game
// menu's 30, and the credits' 24, all in the test font.
static Bytes scrollingResi() {
    Bytes b = {'R', 'E', 'S', 'I', 3, 3};
    for (uint32_t id = 0; id < 3; ++id) {
        put32(b, id);
        putResiText(b, "font:Afont");
        put32(b, 1);
        put32(b, 0);
    }
    for (const auto &[dialog, control, width] : {std::tuple{5, 11, 60}, {39, 3, 30}, {14, 3, 24}}) {
        for (int i = 0; i < 9; ++i)
            put32(b, i == 0 ? dialog : 0);
        putResiText(b, "");
        b.push_back(1);
        putControl(b, 1, control, 0, 0, width, 80, 0, 2, 0, "", "");
    }
    return b;
}

// How to Play's topics and the credits scroll: only a word wider than a
// box they're shown in is told, a cell of the test font 6 pixels.
static void testOverlongScrolling() {
    const auto adapter = translationAdapter();
    const Files files({{"font.a", pack(drive({{"Afont", fontAnimation()}}))},
                       {"font.res", pack(drive({{"Ibar", image100()}, {"Icolours", image200()}}))},
                       {"dialoginfo.res", scrollingResi()},
                       {"setup.txt", bytesOf("E\r\n")},
                       {"eai_credits.txt", bytesOf("E\r\nEEEEEE\r\n")}});
    const std::vector<TranslatableText> text = adapter->text(files);
    const auto overlong = [&](const std::string &file, const std::string &key, const std::string &written) {
        std::map<TranslationKey, std::string> applied;
        applied[{file, key, ""}] = written;
        const std::vector<TranslationOverflow> found = adapter->overlong(files, text, applied);
        return found.size() == 1 && found[0].key == TranslationKey{file, key, ""} ? found[0].detail
               : found.empty()                                                    ? std::string("fits")
                                                                                  : std::string("other");
    };
    // Words wrap, however many rows they take; a word of 6 cells is past
    // the game menu's box, not the front end's.
    CHECK(overlong("setup.txt", "line 1", "EE EE EE EE EE EE EE EE") == "fits");
    CHECK(overlong("setup.txt", "line 1", "EE EEEEE") == "fits");
    CHECK(overlong("setup.txt", "line 1", "EE EEEEEE") == "a row 36 pixels wide, past its box's 30 in dialog 39");
    CHECK(overlong("setup.txt", "line 1", std::string(11, 'E')) ==
          "a row 66 pixels wide, past its box's 60 in dialog 5");
    CHECK(overlong("eai_credits.txt", "line 1", "EEEE EEEE") == "fits");
    CHECK(overlong("eai_credits.txt", "line 1", "EEEEE") == "a row 30 pixels wide, past its box's 24 in dialog 14");
    // Or its English's widest row, if that is wider.
    CHECK(overlong("eai_credits.txt", "line 2", "EEEEEE") == "fits");
    CHECK(overlong("eai_credits.txt", "line 2", "EEEEEEE") == "a row 42 pixels wide, past its box's 36 in dialog 14");
}

// A PCM WAV of `frames` silent 8-bit mono samples at `rate`.
static Bytes silentWav(uint32_t rate, uint32_t frames) {
    Bytes out;
    const auto text = [&](const char *s) { out.insert(out.end(), s, s + 4); };
    const auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; i++)
            out.push_back(uint8_t(v >> (8 * i)));
    };
    const auto u16 = [&](uint16_t v) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(v >> 8));
    };
    text("RIFF");
    u32(36 + frames);
    text("WAVE");
    text("fmt ");
    u32(16);
    u16(1);
    u16(1);
    u32(rate);
    u32(rate);
    u16(1);
    u16(8);
    text("data");
    u32(frames);
    out.insert(out.end(), frames, uint8_t(128));
    return out;
}

// T18: the butler's lines, whose words aren't on file, as the subtitles' places.
static void testButlerLines() {
    const std::vector<ButlerLine> lines = butlerLines();
    CHECK(lines.size() == 34);
    std::set<std::string> files;
    size_t ticker = 0;
    for (const ButlerLine &line : lines) {
        files.insert(line.file);
        ticker += line.onTicker;
        CHECK(line.onTicker == line.file.starts_with("turn_"));
    }
    CHECK(files.size() == 34 && ticker == 6);
    CHECK(files.count("roll die.WAV") && files.count("can disprove MS.WAV") && files.count("accuse incorrect PP.WAV"));

    // A second's sound at 11025 Hz, heard at 65/64 of its rate; a file missing or not a sound: no line.
    const Files game({{"roll die.WAV", silentWav(11025, 11025)},
                      {"turn_MS.WAV", silentWav(11025, 5513)},
                      {"accused correct MS.WAV", bytesOf("not a sound")}});
    const std::vector<SubtitleLine> said = translationAdapter()->subtitles(game);
    CHECK(said.size() == 2);
    if (said.size() == 2) {
        CHECK(said[0].sound == "turn_ms" && said[0].shownByGame && said[0].length == 492);
        CHECK(said[1].sound == "roll die" && !said[1].shownByGame && said[1].length == 984);
        CHECK(said[1].speaker == "Butler" && said[1].english.empty() && said[1].translation.empty());
    }
}

static void testTranslateFiles(const std::filesystem::path &tmp) {
    const auto game = tmp / "game";
    test::writeFile(game / "Data" / "Classic" / "Text" / "TickerStrings.txt", bytesOf("One.\r\nTwo.\r\n"));
    test::writeFile(game / "Data" / "Classic" / "Text" / "Notepad.txt", bytesOf("Suspects\r\n"));
    test::writeFile(game / "Data" / "Classic" / "UI" / "dialogInfo.res", resiFile());
    const auto pack = tmp / "pack";
    test::writeFile(pack / "reluva.mod.ini",
                    bytesOf("[mod]\nschema = 1\nid = clue-fr\nname = Clue (fr)\nversion = 1\ntype = translation\n\n"
                            "[compatibility]\nengine = clue\ngame = clue\n\n[translation]\nlanguage = fr\n"));
    test::writeFile(pack / "ticker.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\n"
                                                 "tickerstrings.txt\tline 2\t\tTwo.\tDeux.\n"));
    test::writeFile(pack / "reluva.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\n"
                                                 "reluva.txt\tHuman\t\tHuman\tHumain\n"));

    GameData data;
    CHECK(!data.open(game, Language::kUS));
    std::vector<ContentFolderLayer> layers;
    const auto folder = tmp / "translation";
    std::vector<std::string> told;
    CHECK(!translateFiles(data, nullptr, pack, folder, layers, &told));
    CHECK(layers.size() == 1 && layers[0].folder == folder);
    // Only what the pack changes: the notepad and the dialogs are the game's.
    CHECK(readBytes(folder / "tickerstrings.txt") == bytesOf("One.\r\nDeux.\r\n"));
    CHECK(std::filesystem::exists(folder / "reluva.txt"));
    CHECK(!std::filesystem::exists(folder / "notepad.txt") && !std::filesystem::exists(folder / "dialoginfo.res"));

    // The game then reads them over its own.
    CHECK(!data.open(game, Language::kUS, layers));
    const std::filesystem::path *ticker = data.find("tickerstrings.txt");
    CHECK(ticker && ticker->parent_path() == folder);
    CHECK(data.say("Human") == "Humain");

    // A pack that changes nothing adds no layer.
    test::writeFile(pack / "ticker.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\n"
                                                 "tickerstrings.txt\tline 2\t\tTwo.\tTwo.\n"));
    std::filesystem::remove(pack / "reluva.tsv");
    GameData game2;
    CHECK(!game2.open(game, Language::kUS));
    std::vector<ContentFolderLayer> same;
    CHECK(!translateFiles(game2, nullptr, pack, folder, same));
    CHECK(same.empty());

    // Without a pack, nothing: no folder, no layer.
    std::vector<ContentFolderLayer> none;
    CHECK(!translateFiles(data, nullptr, {}, tmp / "unused", none));
    CHECK(none.empty() && !std::filesystem::exists(tmp / "unused"));
}

static const reluva::test::Suite
    kSuite("clue.unit.translation",
           {{"own text", [](const std::filesystem::path &) { testOwnText(); }},
            {"dialog texts", [](const std::filesystem::path &) { testResiTexts(); }},
            {"adapter text", [](const std::filesystem::path &) { testAdapterText(); }},
            {"adapter fill", [](const std::filesystem::path &) { testAdapterFill(); }},
            {"say", [](const std::filesystem::path &) { testSay(); }},
            {"font letters", [](const std::filesystem::path &) { testFontLetters(); }},
            {"too long", [](const std::filesystem::path &) { testOverlong(); }},
            {"too wide to scroll", [](const std::filesystem::path &) { testOverlongScrolling(); }},
            {"too long for what's around", [](const std::filesystem::path &) { testOverlongPlaced(); }},
            {"own lines too long", [](const std::filesystem::path &) { testOverlongOwn(); }},
            {"translate files", [](const std::filesystem::path &tmp) { testTranslateFiles(tmp); }},
            {"butler's lines", [](const std::filesystem::path &) { testButlerLines(); }}});

} // namespace reluva::clue::testing
