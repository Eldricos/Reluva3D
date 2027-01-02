// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Mystery of the Mummy's translation (T47): the numbered lines a pack
// reads by number, what fill writes in their place (a message's times and
// each line's place kept), the tips, the frame's five lines measured, and
// a pack written into a layer with the font.

#include "engines/phoenixvr/game/folder.h"
#include "engines/phoenixvr/game/panels.h"
#include "engines/phoenixvr/render/colour.h"
#include "engines/phoenixvr/translation.h"
#include "image/image.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

namespace stdfs = std::filesystem;

void write(const stdfs::path &file, const std::string &text) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void write(const stdfs::path &file, const std::vector<uint8_t> &bytes) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

std::string read(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string text(const std::vector<uint8_t> &bytes) {
    return {bytes.begin(), bytes.end()};
}

// A picture of `w` x `h`, every pixel `v` in each channel.
image::Image picture(int w, int h, uint8_t v) {
    return image::Image{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, v)};
}

// A game folder: its lists, a font every cell of which is inked, the frame and the box.
void writeGame(const stdfs::path &game) {
    write(game / "data" / "EN" / "items.txt", "Key\r\n// a comment\r\n\r\nLamp \r\n");
    write(game / "data" / "EN" / "winmsgs.txt", "Leave the game?\r\n");
    write(game / "level1" / "data" / "EN" / "msgs.txt", "Loading...\r\n \r\nA door.&2\r\n&&\r\nA hall.\n");
    write(game / "data" / "Courier8_14.tga", image::encodeTga(picture(32, 1024, 255), true));
    write(game / "data" / "AnimFrame" / "Frame0010TranspSmall.tga", image::encodeTga(picture(327, 122, 0), true));
    write(game / "data" / "window1.tga", image::encodeTga(picture(263, 139, 0), true));
}

std::map<TranslationKey, std::string> applied(const std::vector<std::pair<TranslationKey, std::string>> &lines) {
    return {lines.begin(), lines.end()};
}

void testText(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    const std::unique_ptr<Archive> files = textFiles(Folder(tmp / "game"));
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> lines = adapter->text(*files);
    std::vector<std::string> keys;
    for (const TranslatableText &line : lines)
        keys.push_back(line.key.file + ": " + line.key.key + ": " + line.english);
    // A comment holds no place and an empty line does; a message's times aren't its text; spaces alone
    // and '&'s alone are none.
    for (const char *want :
         {"data/en/items.txt: item 1: Key", "data/en/items.txt: item 3: Lamp ",
          "data/en/winmsgs.txt: question 1: Leave the game?", "level1/data/en/msgs.txt: message 1: Loading...",
          "level1/data/en/msgs.txt: message 3: A door.", "level1/data/en/msgs.txt: message 4: A hall.",
          "reluva/tips.txt: Start New Game: Start New Game", "reluva/tips.txt: Filtering: Filtering"})
        CHECK(std::find(keys.begin(), keys.end(), want) != keys.end());
    CHECK(keys.size() == 6 + Panels::tipTexts().size());
    CHECK(adapter->table("level1/data/en/msgs.txt") == "level1.tsv");
    CHECK(adapter->table("data/en/items.txt") == "items.tsv");
    CHECK(adapter->table("reluva/tips.txt") == "tips.tsv");
    // Each tip once, as the program has them.
    const std::vector<std::string> tips = Panels::tipTexts();
    CHECK(tips.size() == 13 && tips.front() == "Start New Game");
}

void testFill(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    const auto adapter = translationAdapter();
    std::vector<uint8_t> out;
    size_t filled = 0;
    const std::string messages = read(tmp / "game" / "level1" / "data" / "EN" / "msgs.txt");
    const std::vector<uint8_t> bytes(messages.begin(), messages.end());
    const std::string file = "level1/data/en/msgs.txt";
    // The times after the text stay; an '&' in the text would end it, so is '+'; the place of each line
    // and its end are kept, the LF alone too.
    CHECK(!adapter->fill(file, bytes,
                         applied({{{file, "message 3", ""}, "Une porte & un mur."}, {{file, "message 4", ""}, "Été"}}),
                         out, &filled));
    CHECK(filled == 2);
    CHECK(text(out) == "Loading...\r\n \r\nUne porte + un mur.&2\r\n&&\r\n\xc9t\xe9\n");
    // A line the game would take for a comment, or for none, starts with a space.
    CHECK(!adapter->fill(file, bytes, applied({{{file, "message 1", ""}, "// non"}, {{file, "message 4", ""}, "&&"}}),
                         out, &filled));
    CHECK(text(out) == " // non\r\n \r\nA door.&2\r\n&&\r\n++\n");

    // A CR takes the byte after it, whatever it is, and keeps it.
    const std::string odd = "One\rXTwo\r\n";
    CHECK(!adapter->fill(file, std::vector<uint8_t>(odd.begin(), odd.end()),
                         applied({{{file, "message 2", ""}, "Deux"}}), out, &filled));
    CHECK(text(out) == "One\rXDeux\r\n");

    // The tips: each one's English, then what's shown in its place.
    std::vector<uint8_t> tips;
    CHECK(!textFiles(Folder(tmp / "game"))->read(kTipsFile, tips));
    CHECK(!adapter->fill(kTipsFile, tips, applied({{{kTipsFile, "Options", ""}, "Réglages"}}), out, &filled));
    CHECK(filled == 1);
    const std::map<std::string, std::string> shown = readShownTips(text(out));
    CHECK(shown.size() == 1 && shown.at("Options") == "R\xe9glages");
}

void testOverlong(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    const std::unique_ptr<Archive> files = textFiles(Folder(tmp / "game"));
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> lines = adapter->text(*files);
    // A word of 30 letters to a line: the frame's 34 cells take one, and five lines are all it shows.
    const std::string word(30, 'x');
    std::string six;
    for (int n = 0; n < 6; n++)
        six += word + " ";
    const std::string file = "level1/data/en/msgs.txt";
    std::vector<TranslationOverflow> over = adapter->overlong(
        *files, lines, applied({{{file, "message 3", ""}, six}, {{file, "message 4", ""}, six.substr(0, 31 * 5)}}));
    CHECK(over.size() == 1);
    if (over.size() == 1) {
        CHECK(over[0].key.key == "message 3");
        CHECK(over[0].detail == "6 lines, the frame holds 5");
    }
    // An '&' is told, and a thing's name is measured in its label.
    over = adapter->overlong(
        *files, lines,
        applied({{{file, "message 1", ""}, "A & B"}, {{"data/en/items.txt", "item 1", ""}, std::string(51 * 5, 'k')}}));
    CHECK(over.size() == 2);
}

// A box's question, from the box's third line, a word of 20 letters to a line in its 263 from 50: OK and
// Cancel are drawn over its sixth line and on, so four are seen of the seven it has room for.
void testOverlongQuestion(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    const std::unique_ptr<Archive> files = textFiles(Folder(tmp / "game"));
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> lines = adapter->text(*files);
    const std::string word(20, 'q');
    const std::string four = word + " " + word + " " + word + " " + word;
    const TranslationKey key{"data/en/winmsgs.txt", "question 1", ""};
    CHECK(adapter->overlong(*files, lines, applied({{key, four}})).empty());
    const std::vector<TranslationOverflow> over = adapter->overlong(*files, lines, applied({{key, four + " q"}}));
    CHECK(over.size() == 1);
    if (over.size() == 1)
        CHECK(over[0].detail == "5 lines, the box holds 4 above its buttons");
}

// A tip is one row of 8-pixel cells and 2 more, centred on the pointer: 80 letters are past the screen's
// 640 wherever it is, and Back, over the loading menu's button at x 561, has 2 x 79 = 158: 19 letters fit,
// 20 don't.
void testOverlongTips(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    const std::unique_ptr<Archive> files = textFiles(Folder(tmp / "game"));
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> lines = adapter->text(*files);
    std::vector<TranslationOverflow> over = adapter->overlong(
        *files, lines,
        applied({{{kTipsFile, "Back", ""}, std::string(19, 'b')}, {{kTipsFile, "Quit", ""}, std::string(80, 'q')}}));
    CHECK(over.size() == 1);
    if (over.size() == 1) {
        CHECK(over[0].key.key == "Quit");
        CHECK(over[0].detail == "642 pixels wide, past the screen's 640");
    }
    over = adapter->overlong(*files, lines, applied({{{kTipsFile, "Back", ""}, std::string(20, 'b')}}));
    CHECK(over.size() == 1);
    if (over.size() == 1)
        CHECK(over[0].detail == "162 pixels wide, centred on a button at x 561: past the screen's edge beyond 158");
}

void testTranslateFiles(const stdfs::path &tmp) {
    const auto game = tmp / "game";
    writeGame(game);
    const auto pack = tmp / "pack";
    write(pack / "reluva.mod.ini",
          "[mod]\nschema = 1\nid = shmummy-fr\nname = Mummy (fr)\nversion = 1\ntype = translation\n\n"
          "[compatibility]\nengine = phoenixvr\ngame = shmummy\n\n[translation]\nlanguage = fr\n");
    write(pack / "items.tsv", "file\tkey\tcolumn\tenglish\ttranslation\ndata/en/items.txt\titem 3\t\tLamp \tLampe\n");
    write(pack / "tips.tsv", "file\tkey\tcolumn\tenglish\ttranslation\nreluva/tips.txt\tQuit\t\tQuit\tQuitter\n");

    std::vector<ContentFolderLayer> layers;
    std::map<std::string, std::string> tips;
    const auto folder = tmp / "translation";
    CHECK(!translateFiles(game, layers, nullptr, pack, folder, tips));
    CHECK(layers.size() == 1 && layers[0].folder == folder);
    CHECK(read(folder / "data" / "en" / "items.txt") == "Key\r\n// a comment\r\n\r\nLampe\r\n");
    // Only what the pack changes: the questions and messages are the game's.
    CHECK(!stdfs::exists(folder / "data" / "en" / "winmsgs.txt"));
    CHECK(!stdfs::exists(folder / "level1"));
    CHECK(tips.size() == 1 && tips["Quit"] == "Quitter");
    // The game then reads the list over its own.
    const auto items = Folder(game, layers).find("data/EN/items.txt");
    CHECK(items && items->parent_path().parent_path().parent_path() == folder);

    // A pack that changes nothing adds no layer.
    write(pack / "items.tsv", "file\tkey\tcolumn\tenglish\ttranslation\ndata/en/items.txt\titem 3\t\tLamp \tLamp \n");
    stdfs::remove(pack / "tips.tsv");
    std::vector<ContentFolderLayer> same;
    CHECK(!translateFiles(game, same, nullptr, pack, folder, tips));
    CHECK(same.empty() && tips.empty());

    // Without a pack, nothing: no folder, no layer, no tips.
    std::vector<ContentFolderLayer> none;
    CHECK(!translateFiles(game, none, nullptr, {}, tmp / "unused", tips));
    CHECK(none.empty() && tips.empty() && !stdfs::exists(tmp / "unused"));
}

// The font's cell for `byte`, each pixel's grey.
std::vector<uint8_t> cell(const image::Image &font, int byte) {
    std::vector<uint8_t> out;
    const int n = byte - '!';
    for (int y = 0; y < 14; y++)
        for (int x = 0; x < 8; x++)
            out.push_back(font.pixel(n % 4 * 8 + x, n / 4 * 14 + y)[0]);
    return out;
}

// Inks a bar across the cell for `byte`, at row `y`, from `x0` to `x1`.
void bar(image::Image &font, int byte, int y, int x0 = 1, int x1 = 7) {
    const int n = byte - '!';
    for (int x = x0; x < x1; x++)
        std::fill_n(font.pixel(n % 4 * 8 + x, n / 4 * 14 + y), 4, 255);
}

void testFont(const stdfs::path &tmp) {
    const auto game = tmp / "game";
    writeGame(game);
    // A font of three letters: U and A as bars, and Å, an A with a ring above it.
    image::Image font = picture(32, 1024, 0);
    bar(font, 'U', 6);
    bar(font, 'A', 6);
    bar(font, 0xc5, 6);
    bar(font, 0xc5, 2, 3, 5);
    // The release's box for a byte of no letter, which isn't a letter.
    bar(font, 0x7f, 6);
    bar(font, 0x80, 6);
    // Latin-1's ³ at 0xB3, which is Windows-1250's ł.
    bar(font, 0xb3, 9);
    write(game / "data" / "Courier8_14.tga", image::encodeTga(font, true));
    const auto pack = tmp / "pack";
    write(pack / "reluva.mod.ini",
          "[mod]\nschema = 1\nid = shmummy-cs\nname = Mummy (cs)\nversion = 1\ntype = translation\n\n"
          "[compatibility]\nengine = phoenixvr\ngame = shmummy\n\n[translation]\nlanguage = cs\n");
    write(pack / "items.tsv", "file\tkey\tcolumn\tenglish\ttranslation\ndata/en/items.txt\titem 1\t\tKey\t\u016e\n");

    std::vector<ContentFolderLayer> layers;
    std::map<std::string, std::string> tips;
    const auto folder = tmp / "translation";
    CHECK(!translateFiles(game, layers, nullptr, pack, folder, tips));
    // The list in Windows-1250, and the font with its Ů, built of the U and the Å's ring, at 0xD9.
    CHECK(read(folder / "data" / "en" / "items.txt").substr(0, 3) == "\xd9\r\n");
    image::Image written;
    const std::string bytes = read(folder / "data" / "courier8_14.tga");
    CHECK(!decodePicture(std::vector<uint8_t>(bytes.begin(), bytes.end()), written, ColourDepth::kTrue));
    CHECK(written.w == 32 && written.h == 1024);
    if (written.w == 32 && written.h == 1024) {
        std::vector<uint8_t> want = cell(font, 'U');
        for (int x = 3; x < 5; x++)
            want[size_t(2 * 8 + x)] = 255;
        CHECK(cell(written, 0xd9) == want);
        CHECK(cell(written, 'U') == cell(font, 'U'));
        // The ł it can't build is the box, not the ³ of its cell.
        CHECK(cell(written, 0xb3) == cell(font, 0x7f));
        // Every pixel its grey and its alpha, as the game's font has them.
        const int u = 'U' - '!';
        const uint8_t *p = written.pixel(u % 4 * 8 + 3, u / 4 * 14 + 6);
        CHECK(p[0] == 255 && p[1] == 255 && p[2] == 255 && p[3] == 255);
    }
    // The font's letters for the check: the Ů is drawn, and a letter it can't build isn't.
    std::unique_ptr<Archive> files;
    CHECK(!releaseFiles(game, {}, files));
    TranslationPack read;
    CHECK(!readTranslationFolder(pack, read));
    const auto adapter = translationAdapter()->forPack(read, *files);
    TranslationFonts letters;
    CHECK(adapter && !adapter->letters(*files, false, letters));
    CHECK(letters.size() == 1 && letters.count("Courier8_14"));
    if (letters.count("Courier8_14")) {
        CHECK(letters["Courier8_14"](0x16e));
        CHECK(letters["Courier8_14"](' '));
        CHECK(!letters["Courier8_14"](0x10c));
        CHECK(!letters["Courier8_14"](0x20ac));
    }
}

const reluva::test::Suite kSuite("phoenixvr.unit.translation", {
                                                                   {"text", testText},
                                                                   {"fill", testFill},
                                                                   {"overlong", testOverlong},
                                                                   {"overlong question", testOverlongQuestion},
                                                                   {"overlong tips", testOverlongTips},
                                                                   {"translate files", testTranslateFiles},
                                                                   {"font", testFont},
                                                               });

} // namespace
