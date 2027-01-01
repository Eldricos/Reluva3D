// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimAnt's translation (T50): the lines a pack reads from its SHARED
// database, what fill writes back (the pack's code page, the English too,
// the speech bubbles' written line ends), what the check tells, and a
// pack written into a layer with the fonts, and the program's file names
// made always to have '_' for a byte past ASCII.
//
//   reluva-tests simant.unit.translation

#include "engines/simant/database.h"
#include "engines/simant/fonts.h"
#include "engines/simant/translation.h"

#include "common/bytes.h"
#include "common/help_translation.h"
#include "common/ne.h"
#include "common/text.h"
#include "emulation/x86/win16_gdi.h"
#include "tests/support/ne_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace reluva;
using namespace reluva::simant;

namespace {

namespace stdfs = std::filesystem;
using Bytes = std::vector<uint8_t>;

void write(const stdfs::path &file, const std::string &text) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void write(const stdfs::path &file, const Bytes &bytes) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

Bytes read(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A list of the game's: a big-endian count, then Pascal strings.
Bytes list(const std::vector<std::string> &strings) {
    Bytes out = {0, uint8_t(strings.size())};
    for (const std::string &s : strings) {
        out.push_back(uint8_t(s.size()));
        out.insert(out.end(), s.begin(), s.end());
    }
    return out;
}

Bytes bytes(std::string_view s) {
    return {s.begin(), s.end()};
}

// The game's SHARED: a list, the Mac fonts' names, which aren't words, and
// a text with bytes after its end, as some of the game's have.
std::vector<DatabaseRecord> records() {
    return {{100, kStringList, 1, list({"Yard", "", "Tip\\nTwo"})},
            {2100, kStringList, 0, list({"Geneva"})},
            {5, kText, 1, bytes(std::string("Hello\rWorld\0\x01\x02", 14))}};
}

// A font of a bar for A to `last`, ASCII's capitals only.
Bytes font(int last = 'Z') {
    MacFont out;
    out.type = 0x9000;
    out.first = 0x41;
    out.last = last;
    out.widMax = 3;
    out.rectWidth = 2;
    out.height = 3;
    for (int c = out.first; c <= out.last + 1; ++c)
        out.glyphs.push_back({true, 0, 3, 2, Bytes(6, 1)});
    return writeMacFont(out);
}

void writeGame(const stdfs::path &game, const std::vector<DatabaseRecord> &shared = records()) {
    Bytes index;
    Bytes data;
    writeDatabase(shared, index, data);
    write(game / "SHARED.NDX", index);
    write(game / "SHARED.DAT", data);
    for (const char *name : {"FONT1", "FONT2", "FONT3"})
        write(game / name, font());
    // One font without Z, which the game's words can't then have.
    write(game / "FONT4", font('Y'));
}

std::map<TranslationKey, std::string> applied(const std::vector<std::pair<TranslationKey, std::string>> &lines) {
    return {lines.begin(), lines.end()};
}

// The database a filled kSharedFile holds.
std::vector<DatabaseRecord> shared(const Bytes &file) {
    std::vector<DatabaseRecord> out;
    if (file.size() < 4 || readLE32(file.data()) > file.size() - 4)
        return out;
    const auto split = file.begin() + 4 + std::ptrdiff_t(readLE32(file.data()));
    CHECK(!readDatabase({file.begin() + 4, split}, {split, file.end()}, out));
    return out;
}

void testText(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    const std::unique_ptr<Archive> files = textFiles(tmp / "game", {});
    CHECK(files->has(kSharedFile) && !files->has(kHelpTextFile));
    const auto adapter = translationAdapter();
    std::vector<std::string> keys;
    for (const TranslatableText &line : adapter->text(*files))
        keys.push_back(line.key.file + ": " + line.key.key + ": " + line.english);
    // The empty string holds its place; a speech bubble's written line end
    // and a text's CR are each a line end; the font names aren't there.
    CHECK((keys == std::vector<std::string>{"shared.dat: list 100 1: Yard", "shared.dat: list 100 3: Tip\nTwo",
                                            "shared.dat: text 5: Hello\nWorld"}));
    CHECK(adapter->table(kSharedFile) == "shared.tsv");
    CHECK(adapter->table(kHelpTextFile) == "help.tsv");
    CHECK(adapter->table("simantw.exe") == "program.tsv");
}

void testFill(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    const std::unique_ptr<Archive> files = textFiles(tmp / "game", {});
    Bytes english;
    CHECK(!files->read(kSharedFile, english));
    const auto adapter = translationAdapter();
    Bytes out;
    size_t filled = 0;
    // In the pack's code page, as the fonts are written: Windows-1252's é
    // and Ÿ; the line end written as the game does.
    CHECK(!adapter->fill(kSharedFile, english,
                         applied({{{kSharedFile, "list 100 1", ""}, "Jardin é"},
                                  {{kSharedFile, "list 100 3", ""}, "Astuce\nDeux"},
                                  {{kSharedFile, "text 5", ""}, "Bonjour\nŸ"}}),
                         out, &filled));
    CHECK(filled == 3);
    const std::vector<DatabaseRecord> written = shared(out);
    CHECK(written.size() == 3);
    if (written.size() == 3) {
        CHECK(written[0].data == list({"Jardin \xe9", "", "Astuce\\nDeux"}));
        CHECK(written[1].data == list({"Geneva"}));
        CHECK(written[2].data == bytes(std::string("Bonjour\r\x9f\0\x01\x02", 12)));
        CHECK(written[0].flags == 1 && written[2].id == 5);
    }
    // Nothing applied: the same records.
    CHECK(!adapter->fill(kSharedFile, english, {}, out, &filled));
    CHECK(filled == 0 && shared(out) == records());
    // A line left in English is in the pack's code page too: Mac Roman's é as Windows-1250's.
    const auto ce = adapter->forLanguage("cs");
    std::vector<DatabaseRecord> cafe = records();
    cafe[0].data = list({"Caf\x8e"});
    Bytes index;
    Bytes data;
    writeDatabase(cafe, index, data);
    Bytes file(4);
    writeLE32(file.data(), uint32_t(index.size()));
    file.insert(file.end(), index.begin(), index.end());
    file.insert(file.end(), data.begin(), data.end());
    CHECK(!ce->fill(kSharedFile, file, {}, out, &filled));
    CHECK(filled == 0 && shared(out).size() == 3 && shared(out)[0].data == list({"Caf\xe9"}));
}

void testOverlong(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    const std::unique_ptr<Archive> files = textFiles(tmp / "game", {});
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> lines = adapter->text(*files);
    std::vector<TranslationOverflow> over =
        adapter->overlong(*files, lines,
                          applied({{{kSharedFile, "list 100 1", ""}, std::string(256, 'x')},
                                   {{kSharedFile, "text 5", ""}, "Ÿ and €"},
                                   {{kSharedFile, "list 100 3", ""}, "Fine"}}));
    // Letters the fonts lack are the check's, by the lines' font.
    CHECK(over.size() == 1 && over[0].key.key == "list 100 1");
    TranslationFonts fonts;
    CHECK(!adapter->letters(*files, false, fonts));
    CHECK(fonts.size() == 2);
    if (const auto game = fonts.find(lines[0].font); game != fonts.end()) {
        // Á has no acute to be built of: none of ´ or ' in these fonts.
        CHECK(game->second('A') && !game->second('Z') && !game->second('a') && !game->second(0xc1));
        // What Windows draws, Reluva's font draws past ASCII: Á of its own, Ж only of a pack's font.ttf.
        const auto windows =
            std::find_if(fonts.begin(), fonts.end(), [&](const auto &f) { return f.first != game->first; });
        CHECK(windows != fonts.end() && windows->second(0xc1) && !windows->second(0x416));
    } else {
        CHECK(false);
    }
}

void testTranslateFiles(const stdfs::path &tmp) {
    const auto game = tmp / "game";
    writeGame(game);
    const auto pack = tmp / "pack";
    write(pack / "reluva.mod.ini",
          "[mod]\nschema = 1\nid = simant-fr\nname = SimAnt (fr)\nversion = 1\ntype = translation\n\n"
          "[compatibility]\nengine = simant\ngame = simant\n\n[translation]\nlanguage = fr\n");
    write(pack / "shared.tsv", "file\tkey\tcolumn\tenglish\ttranslation\nshared.dat\tlist 100 1\t\tYard\tJardin\n");

    std::vector<ContentFolderLayer> layers;
    Translated translated;
    const auto folder = tmp / "translation";
    CHECK(!translateFiles(game, layers, nullptr, pack, folder, translated));
    CHECK(layers.size() == 1 && layers[0].folder == folder);
    CHECK(translated.program.empty() && translated.help.empty());
    CHECK(translated.codePage == text::CodePage::kWindows1252);
    std::vector<DatabaseRecord> written;
    CHECK(!readDatabase(read(folder / "SHARED.NDX"), read(folder / "SHARED.DAT"), written));
    CHECK(written.size() == 3 && written[0].data == list({"Jardin", "", "Tip\\nTwo"}));
    // The fonts written to byte 255, their own letters as they were.
    MacFont written3;
    CHECK(!readMacFont(read(folder / "FONT3"), written3));
    CHECK((written3.last == 255 && written3.glyphs[0] == MacGlyph{true, 0, 3, 2, Bytes(6, 1)}));
    // The game then reads SHARED over its own.
    Bytes over;
    CHECK(!textFiles(game, layers)->read(kSharedFile, over) && shared(over) == written);

    // A pack that changes nothing writes the fonts only.
    write(pack / "shared.tsv", "file\tkey\tcolumn\tenglish\ttranslation\nshared.dat\tlist 100 1\t\tYard\tYard\n");
    std::vector<ContentFolderLayer> same;
    CHECK(!translateFiles(game, same, nullptr, pack, folder, translated));
    CHECK(same.size() == 1 && translated.program.empty() && translated.codePage);
    CHECK(!stdfs::exists(folder / "SHARED.NDX") && stdfs::exists(folder / "FONT1"));

    // Without a pack, nothing: no folder, no layer.
    std::vector<ContentFolderLayer> none;
    CHECK(!translateFiles(game, none, nullptr, {}, tmp / "unused", translated));
    CHECK(none.empty() && !stdfs::exists(tmp / "unused") && !translated.codePage);
}

// A program of three code segments, the third with 1.34's name loop at 3:9b1a.
Bytes programWithNameLoop(uint8_t signExtend) {
    test::TestModule m;
    m.name = "SIMANTW";
    m.flags = 2;
    Bytes third(0x9b30, 0xcc);
    const Bytes loop = {0x8a, 0x04, signExtend, 0x8b, 0xd8, 0x36, 0xf6, 0x87, 0x33, 0xad, 0x07};
    std::copy(loop.begin(), loop.end(), third.begin() + 0x9b1a);
    m.segments = {{.data = Bytes(16, 0x90)}, {.data = Bytes(16, 0x90)}, {.data = third}};
    return test::buildNe(m);
}

void testNames(const stdfs::path &) {
    const auto adapter = translationAdapter();
    const Bytes program = programWithNameLoop(0x98);
    NeImage image;
    CHECK(!parseNe(program, image) && image.segments.size() == 3);
    const size_t cbw = image.segments.size() == 3 ? image.segments[2].offset + 0x9b1c : 0;
    Bytes out;
    CHECK(!adapter->fill("simantw.exe", program, {}, out));
    // Only the cbw is changed, to a nop.
    CHECK(out.size() == program.size() && cbw < out.size() && out[cbw] == 0x90);
    if (out.size() == program.size() && cbw < out.size()) {
        out[cbw] = 0x98;
        CHECK(out == program);
    }
    // Another release's bytes there are left as they are.
    const Bytes other = programWithNameLoop(0x99);
    CHECK(!adapter->fill("simantw.exe", other, {}, out) && out == other);
}

// A program with one dialog (T63), 200 units wide and of `style`: a static
// of one row, a push button, a static of two rows, each 40 dialog units
// wide, 80 pixels.
Bytes programWithDialog(uint32_t style = 0x80000000) {
    Bytes dialog = {uint8_t(style),
                    uint8_t(style >> 8),
                    uint8_t(style >> 16),
                    uint8_t(style >> 24),
                    3,
                    0,
                    0,
                    0,
                    0,
                    200,
                    0,
                    100,
                    0,
                    0,
                    0};
    const auto text = [&](std::string_view words) {
        dialog.insert(dialog.end(), words.begin(), words.end());
        dialog.push_back(0);
    };
    const auto control = [&](uint16_t y, uint16_t height, uint8_t id, uint8_t kind, uint8_t className,
                             std::string_view words) {
        dialog.insert(dialog.end(),
                      {0, 0, uint8_t(y), 0, 40, 0, uint8_t(height), 0, id, 0, 0, 0, kind, 0x50, className});
        text(words);
        dialog.push_back(0);
    };
    text("Box");
    control(0, 8, 1, 0, 0x82, "Name");
    control(10, 14, 2, 1, 0x80, "&OK");
    control(30, 16, 3, 0, 0x82, "Two words");
    test::TestModule m;
    m.name = "SIMANTW";
    m.segments = {{.data = Bytes(16, 0x90)}};
    m.resources = {{.type = 5, .id = 1, .data = dialog}};
    return test::buildNe(m);
}

// The dialogs' words against their controls, in Reluva's system font.
void testDialogsFit(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    write(tmp / "game" / "SIMANTW.EXE", programWithDialog());
    const std::unique_ptr<Archive> files = textFiles(tmp / "game", {});
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> lines = adapter->text(*files);
    const auto key = [](std::string_view place) { return TranslationKey{"simantw.exe", std::string(place), ""}; };
    CHECK(std::count_if(lines.begin(), lines.end(),
                        [](const TranslatableText &line) { return line.key.key.starts_with("dialog 1."); }) == 4);
    // The English fits; the button's '&' isn't drawn.
    CHECK(adapter->overlong(*files, lines, applied({{key("dialog 1.1"), "Name"}, {key("dialog 1.2"), "&OK"}})).empty());
    const std::vector<TranslationOverflow> over = adapter->overlong(*files, lines,
                                                                    applied({{key("dialog 1.1"), "Name of the hill"},
                                                                             {key("dialog 1.2"), "&Abbrechen jetzt"},
                                                                             {key("dialog 1.3"), "Zwei Worte"}}));
    CHECK(over.size() == 2);
    if (over.size() == 2) {
        // The static wraps to rows its height doesn't hold; the button is one line, cut.
        CHECK(over[0].key.key == "dialog 1.1" && over[0].detail == "2 lines, the control holds 1");
        CHECK(over[1].key.key == "dialog 1.2" &&
              over[1].detail.ends_with(" pixels wide, the control holds 80: cut at its edge"));
    }
    // A caption only where the dialog has a caption bar: there, 400 pixels
    // less the system menu's 18 and the 2 after it.
    std::string caption;
    while (x86::Win16Gdi::systemFontWidth(caption + "W", text::CodePage::kWindows1252) <= 380)
        caption += "W";
    CHECK(adapter->overlong(*files, lines, applied({{key("dialog 1.0"), caption + caption}})).empty());
    write(tmp / "game" / "SIMANTW.EXE", programWithDialog(0x80c80000));
    const std::unique_ptr<Archive> captioned = textFiles(tmp / "game", {});
    CHECK(adapter->overlong(*captioned, lines, applied({{key("dialog 1.0"), caption}})).empty());
    const std::vector<TranslationOverflow> past =
        adapter->overlong(*captioned, lines, applied({{key("dialog 1.0"), caption + "W"}}));
    CHECK(past.size() == 1 && past[0].detail.ends_with(" pixels wide in the dialog's caption, which holds 380: "
                                                       "cut at its end"));
}

const reluva::test::Suite kSuite("simant.unit.translation", {
                                                                {"text", testText},
                                                                {"fill", testFill},
                                                                {"overlong", testOverlong},
                                                                {"translate files", testTranslateFiles},
                                                                {"names", testNames},
                                                                {"dialogs fit", testDialogsFit},
                                                            });

} // namespace
