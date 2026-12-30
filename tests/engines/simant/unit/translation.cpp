// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimAnt's translation (T50): the lines a pack reads from its SHARED
// database, what fill writes back (Mac Roman, the speech bubbles' written
// line ends, the fonts' last letter), what the check tells, and a pack
// written into a layer.
//
//   reluva-tests simant.unit.translation

#include "engines/simant/database.h"
#include "engines/simant/translation.h"

#include "common/bytes.h"
#include "common/help_translation.h"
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

void writeGame(const stdfs::path &game, const std::vector<DatabaseRecord> &shared = records()) {
    Bytes index;
    Bytes data;
    writeDatabase(shared, index, data);
    write(game / "SHARED.NDX", index);
    write(game / "SHARED.DAT", data);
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
    // Mac Roman's é; the line end written as the game does; a letter past
    // the fonts' last, ÿ, is a '?'.
    CHECK(!adapter->fill(kSharedFile, english,
                         applied({{{kSharedFile, "list 100 1", ""}, "Jardin é"},
                                  {{kSharedFile, "list 100 3", ""}, "Astuce\nDeux"},
                                  {{kSharedFile, "text 5", ""}, "Bonjour\nŸ"}}),
                         out, &filled));
    CHECK(filled == 3);
    const std::vector<DatabaseRecord> written = shared(out);
    CHECK(written.size() == 3);
    if (written.size() == 3) {
        CHECK(written[0].data == list({"Jardin \x8e", "", "Astuce\\nDeux"}));
        CHECK(written[1].data == list({"Geneva"}));
        CHECK(written[2].data == bytes(std::string("Bonjour\r?\0\x01\x02", 12)));
        CHECK(written[0].flags == 1 && written[2].id == 5);
    }
    // Nothing applied: the same records.
    CHECK(!adapter->fill(kSharedFile, english, {}, out, &filled));
    CHECK(filled == 0 && shared(out) == records());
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
    CHECK(over.size() == 2);
    if (over.size() == 2) {
        CHECK(over[0].key.key == "list 100 1");
        CHECK(over[1].key.key == "text 5" && over[1].detail.find("Ÿ") != std::string::npos);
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
    // The game then reads SHARED over its own.
    Bytes over;
    CHECK(!textFiles(game, layers)->read(kSharedFile, over) && shared(over) == written);

    // A pack that changes nothing adds no layer.
    write(pack / "shared.tsv", "file\tkey\tcolumn\tenglish\ttranslation\nshared.dat\tlist 100 1\t\tYard\tYard\n");
    std::vector<ContentFolderLayer> same;
    CHECK(!translateFiles(game, same, nullptr, pack, folder, translated));
    CHECK(same.empty() && translated.program.empty() && translated.codePage);

    // Without a pack, nothing: no folder, no layer.
    std::vector<ContentFolderLayer> none;
    CHECK(!translateFiles(game, none, nullptr, {}, tmp / "unused", translated));
    CHECK(none.empty() && !stdfs::exists(tmp / "unused") && !translated.codePage);
}

const reluva::test::Suite kSuite("simant.unit.translation", {
                                                                {"text", testText},
                                                                {"fill", testFill},
                                                                {"overlong", testOverlong},
                                                                {"translate files", testTranslateFiles},
                                                            });

} // namespace
