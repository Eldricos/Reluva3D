// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simant/translation.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/ne.h"
#include "common/resource_text.h"
#include "common/help_translation.h"
#include "common/text.h"
#include "emulation/x86/win16_gdi.h"
#include "graphics/font_letters.h"
#include "graphics/text_letters.h"
#include "engines/simant/database.h"
#include "engines/simant/fonts.h"
#include "engines/simant/host.h"

#include <algorithm>
#include <fstream>
#include <functional>
#include <iterator>
#include <system_error>
#include <utility>

namespace reluva::simant {

namespace stdfs = std::filesystem;

namespace {

constexpr const char *kSharedIndex = "SHARED.NDX";
constexpr const char *kSharedData = "SHARED.DAT";
constexpr const char *kHelp = "SIMANT.HLP";
constexpr const char *kTable = "shared.tsv";
constexpr const char *kProgramFile = "simantw.exe";
constexpr const char *kProgramTable = "program.tsv";
// The program's variables, and the words it keeps among them.
constexpr uint16_t kDataSegment = 10;

// The words of the program's own that it shows, in its data segment: where,
// and how many bytes, which a translation can't pass; the rest are names,
// files and messages for its makers. Windows shows most, in its code page;
// the game's own font draws the ribbon bar's messages.
struct ProgramWords {
    uint16_t offset;
    uint16_t bytes;
    bool gameFont = false;
};
constexpr ProgramWords kProgramWords[] = {
    {0x0049, 127},      {0x00fe, 33},       {0x014b, 20, true}, {0x0160, 22, true}, {0x0177, 20, true},
    {0x018c, 21, true}, {0x01a2, 25, true}, {0x01bc, 29, true}, {0x0612, 19},       {0x06b2, 51},
    {0x074a, 17},       {0x0897, 36},       {0x08bc, 53},       {0x0900, 16},       {0x0911, 14},
    {0x1541, 21},       {0x1650, 11},       {0x165c, 41},       {0x16cf, 22},       {0x16e6, 22},
    {0x1715, 19},       {0x1745, 13},       {0x1763, 16},       {0x17a0, 24},       {0x17b9, 20},
    {0x17ce, 14},       {0x17dd, 13},       {0x17eb, 11},       {0x17f7, 41},       {0x1821, 30},
    {0x1840, 18},       {0x1853, 14},       {0x1862, 35},       {0x1d97, 18},       {0x1daa, 26},
    {0x1dcd, 18},       {0x1de0, 25},       {0x1e22, 18},       {0x1e35, 25},       {0xb1fa, 23},
    {0xb4e4, 133},      {0xb980, 7},        {0xb998, 7},        {0xb9c5, 16},       {0xb9d6, 40},
    {0xb9ff, 7},        {0xba69, 7},        {0xba71, 13},       {0xba7f, 11},
};

// The Macintosh's fonts' names, which the program asks its own fonts by.
constexpr uint16_t kFontNames = 2100;
// A line between a menu's items.
constexpr std::string_view kMenuLine = "---";
// The game's own fonts, which draw its words but the menus, the dialogs
// and the program's other words: Windows draws those. Which draws what
// isn't known, so a letter is checked against all four.
constexpr const char *kFonts[] = {"FONT1", "FONT2", "FONT3", "FONT4"};
constexpr const char *kGameFonts = "the game's fonts";
// What Windows draws: its own fonts past ASCII only in Windows-1252, else Reluva's (Win16Gdi).
constexpr const char *kWindowsFonts = "Windows' fonts";

bool readBytes(const stdfs::path &path, std::vector<uint8_t> &out) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

// kSharedFile's bytes, from its index and records, and back.
std::vector<uint8_t> sharedFile(const std::vector<uint8_t> &index, const std::vector<uint8_t> &data) {
    std::vector<uint8_t> out(4);
    writeLE32(out.data(), uint32_t(index.size()));
    out.insert(out.end(), index.begin(), index.end());
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

Error readShared(const std::vector<uint8_t> &file, std::vector<DatabaseRecord> &out) {
    if (file.size() < 4 || readLE32(file.data()) > file.size() - 4)
        return Error::fail("not SHARED's index and records");
    const auto split = file.begin() + 4 + std::ptrdiff_t(readLE32(file.data()));
    return readDatabase({file.begin() + 4, split}, {split, file.end()}, out);
}

// The game's words, which it keeps as the Macintosh did, as a pack has
// them: the speech bubbles' lines end with "\n" written out, and a
// text's with a CR. The menus are Windows', in its code page.
std::string englishOf(std::string_view bytes, uint8_t kind) {
    std::string out =
        text::codePageToUtf8(bytes, kind == kMenus ? text::CodePage::kWindows1252 : text::CodePage::kMacRoman);
    if (kind == kText) {
        for (char &c : out)
            if (c == '\r')
                c = '\n';
        return out;
    }
    std::string lines;
    for (size_t i = 0; i < out.size(); ++i) {
        if (out[i] == '\\' && i + 1 < out.size() && out[i + 1] == 'n') {
            lines += '\n';
            ++i;
        } else {
            lines += out[i];
        }
    }
    return lines;
}

std::string gameWords(std::string_view utf8, uint8_t kind, text::CodePage codePage) {
    std::string out;
    for (char c : utf8) {
        if (c == '\n')
            out += kind == kText ? "\r" : "\\n";
        else
            out += c;
    }
    return text::toCodePage(out, codePage);
}

// The game's own Mac Roman words in `codePage`, for its fonts written in it.
std::string recoded(std::string_view macRoman, text::CodePage codePage) {
    return text::toCodePage(text::codePageToUtf8(macRoman, text::CodePage::kMacRoman), codePage);
}

std::string listKey(uint16_t id, size_t n) {
    return "list " + std::to_string(id) + " " + std::to_string(n + 1);
}

std::string textKey(uint16_t id) {
    return "text " + std::to_string(id);
}

std::string menuKey(size_t n) {
    return "menu " + std::to_string(n + 1);
}

bool isMenus(const DatabaseRecord &record) {
    return record.kind == kMenus && record.id == 0;
}

// One of kProgramWords where `program` has it: its place in the file and its English.
struct ProgramLine {
    ProgramWords words;
    size_t at = 0;
    std::string english;
};

// Where the program makes a file name DOS's (3:9b1a): each byte that the C runtime's table (ds:0xad33) calls no
// letter or digit, and isn't '.', ':' or '\', becomes '_'. It sign-extends the byte first, so one past 0x7F reads
// the program's data before the table, and is kept or not as that data happens to be when it saves: a typed ж became
// '_', a typed λ was kept. Without the cbw, AH is still 0 from 3:9af2, and every such byte reads the table's zeros.
constexpr uint16_t kNameSegment = 3;
constexpr uint16_t kNameLoop = 0x9b1a;
constexpr uint8_t kNameLoopBytes[] = {0x8a, 0x04, 0x98, 0x8b, 0xd8, 0x36, 0xf6, 0x87, 0x33, 0xad, 0x07};
constexpr uint8_t kNoOperation = 0x90;

// The program with every byte past 0x7F in a file name made '_', always; as it was, where this isn't 1.34's loop.
void namesPastAsciiAsUnderscores(std::vector<uint8_t> &program) {
    NeImage image;
    if (parseNe(program, image) || image.segments.size() < kNameSegment)
        return;
    const NeImage::Segment &code = image.segments[kNameSegment - 1];
    const size_t at = size_t(code.offset) + kNameLoop;
    if (code.offset == 0 || kNameLoop + sizeof(kNameLoopBytes) > code.size ||
        at + sizeof(kNameLoopBytes) > program.size() ||
        !std::equal(std::begin(kNameLoopBytes), std::end(kNameLoopBytes), program.begin() + std::ptrdiff_t(at)))
        return;
    program[at + 2] = kNoOperation;
}

std::vector<ProgramLine> programLines(const std::vector<uint8_t> &program) {
    std::vector<ProgramLine> out;
    NeImage image;
    if (parseNe(program, image) || image.segments.size() < kDataSegment)
        return out;
    const NeImage::Segment &data = image.segments[kDataSegment - 1];
    for (const ProgramWords &words : kProgramWords) {
        const size_t at = size_t(data.offset) + words.offset;
        // Another release's, where its words aren't there as this one's are.
        if (data.offset == 0 || words.offset + words.bytes >= data.size || at + words.bytes >= program.size() ||
            program[at + words.bytes] != 0)
            continue;
        const std::string english(program.begin() + std::ptrdiff_t(at),
                                  program.begin() + std::ptrdiff_t(at + words.bytes));
        if (english.find('\0') == std::string::npos)
            out.push_back({words, at, english});
    }
    return out;
}

constexpr uint16_t kDialogResource = 5;

// "dialog SAVEAS.2": the Save As dialog's third text, as Yahtzee's keys
// go; its dialogs are named, not numbered.
std::string dialogKey(const NeImage::Id &dialog, size_t place) {
    return "dialog " + (dialog.name.empty() ? std::to_string(dialog.number) : dialog.name) + "." +
           std::to_string(place);
}

std::string programKey(const ProgramWords &words) {
    return text::format("%u:%04x", unsigned(kDataSegment), unsigned(words.offset));
}

// What the program fills in where its words have a %, in order.
std::string conversions(std::string_view words) {
    std::string out;
    for (size_t i = 0; i < words.size(); ++i) {
        if (words[i] != '%')
            continue;
        size_t end = i + 1;
        while (end < words.size() && std::string_view("-+ #0123456789.lh").find(words[end]) != std::string_view::npos)
            ++end;
        if (end < words.size())
            out += std::string(words.substr(i, end - i + 1)) + " ";
        i = end;
    }
    return out;
}

Error readFont(const Archive &files, std::string_view name, MacFont &out) {
    std::vector<uint8_t> bytes;
    if (Error e = files.read(name, bytes))
        return e;
    if (Error e = readMacFont(bytes, out))
        return Error::fail(std::string(name) + ": " + e.message);
    return Error::success();
}

// The game's files a translation reads, with SHARED and the help's words
// as one file each.
class TextView : public Archive {
public:
    TextView(stdfs::path release, std::vector<ContentFolderLayer> layers)
        : _release(std::move(release)), _layers(std::move(layers)) {}

    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        if (find(kSharedIndex) && find(kSharedData))
            out.emplace_back(kSharedFile);
        if (find(kHelp))
            out.emplace_back(kHelpTextFile);
        if (program())
            out.emplace_back(kProgramFile);
        for (const char *font : kFonts)
            if (find(font))
                out.push_back(normalizeArchiveName(font));
        return out;
    }
    bool has(std::string_view name) const override {
        const std::string file = normalizeArchiveName(name);
        return (file == kSharedFile && find(kSharedIndex) && find(kSharedData)) ||
               (file == kHelpTextFile && find(kHelp)) || (file == kProgramFile && program()) ||
               (isFont(file) && find(file));
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const std::string file = normalizeArchiveName(name);
        if (file == kSharedFile) {
            std::vector<uint8_t> index;
            std::vector<uint8_t> data;
            const auto indexPath = find(kSharedIndex);
            const auto dataPath = find(kSharedData);
            if (!indexPath || !dataPath || !readBytes(*indexPath, index) || !readBytes(*dataPath, data))
                return Error::fail("Can't read SHARED.NDX and SHARED.DAT");
            out = sharedFile(index, data);
            return Error::success();
        }
        if (file == kHelpTextFile) {
            std::vector<uint8_t> help;
            const auto path = find(kHelp);
            if (!path || !readBytes(*path, help))
                return Error::fail(std::string("Can't read ") + kHelp);
            const std::string words = helpTextFile(help);
            if (words.empty())
                return Error::fail(std::string(kHelp) + " can't be read as a help");
            out.assign(words.begin(), words.end());
            return Error::success();
        }
        if (file == kProgramFile) {
            const auto path = program();
            if (!path || !readBytes(*path, out))
                return Error::fail(std::string("Can't read ") + kProgram);
            return Error::success();
        }
        if (isFont(file)) {
            const auto path = find(file);
            if (!path || !readBytes(*path, out))
                return Error::fail("Can't read " + file);
            return Error::success();
        }
        return Error::fail("No " + file + " in the game's text");
    }
    std::string describe() const override { return "the game's text"; }

private:
    static bool isFont(std::string_view file) {
        return std::any_of(std::begin(kFonts), std::end(kFonts),
                           [&](const char *font) { return normalizeArchiveName(font) == file; });
    }
    std::optional<stdfs::path> find(std::string_view name) const { return findLayeredPath(_release, _layers, name); }
    // Always the release's, as the host loads it.
    std::optional<stdfs::path> program() const { return fs::findFile(_release, kProgram); }

    stdfs::path _release;
    std::vector<ContentFolderLayer> _layers;
};

class Adapter : public TranslationAdapter {
public:
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        std::vector<uint8_t> bytes;
        std::vector<DatabaseRecord> records;
        if (!files.read(kSharedFile, bytes) && !readShared(bytes, records)) {
            for (const DatabaseRecord &record : records) {
                std::vector<std::string> words;
                if (isMenus(record) && !readMenus(record.data, words)) {
                    for (size_t n = 0; n < words.size(); ++n)
                        if (words[n] != kMenuLine)
                            out.push_back({{kSharedFile, menuKey(n), ""}, englishOf(words[n], kMenus), kWindowsFonts});
                } else if (record.kind == kStringList && record.id != kFontNames &&
                           !readStringList(record.data, words)) {
                    for (size_t n = 0; n < words.size(); ++n)
                        if (!words[n].empty())
                            out.push_back({{kSharedFile, listKey(record.id, n), ""},
                                           englishOf(words[n], kStringList),
                                           kGameFonts});
                } else if (record.kind == kText) {
                    const std::string words = readText(record.data);
                    if (!words.empty())
                        out.push_back({{kSharedFile, textKey(record.id), ""}, englishOf(words, kText), kGameFonts});
                }
            }
        }
        if (!files.read(kProgramFile, bytes)) {
            for (const ProgramLine &line : programLines(bytes))
                out.push_back({{kProgramFile, programKey(line.words), ""},
                               text::codePageToUtf8(line.english, line.words.gameFont ? text::CodePage::kMacRoman
                                                                                      : text::CodePage::kWindows1252),
                               line.words.gameFont ? kGameFonts : kWindowsFonts});
            NeImage image;
            if (!parseNe(bytes, image))
                for (const NeImage::Resource &dialog : image.resources) {
                    std::vector<std::string> words;
                    if (!dialog.type.is(kDialogResource) ||
                        readWin3DialogText({bytes.begin() + std::ptrdiff_t(dialog.offset),
                                            bytes.begin() + std::ptrdiff_t(dialog.offset + dialog.size)},
                                           words))
                        continue;
                    for (size_t i = 0; i < words.size(); ++i)
                        if (!words[i].empty())
                            out.push_back({{kProgramFile, dialogKey(dialog.id, i), ""},
                                           text::codePageToUtf8(words[i], text::CodePage::kWindows1252),
                                           kWindowsFonts});
                }
        }
        if (!files.read(kHelpTextFile, bytes))
            for (const auto &[key, english] :
                 readHelpWords(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size())))
                out.push_back({{std::string(kHelpTextFile), key, ""}, english, ""});
        return out;
    }

    std::string table(std::string_view file) const override {
        if (file == kHelpTextFile)
            return std::string(kHelpTable);
        return file == kProgramFile ? kProgramTable : kTable;
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        if (filled)
            *filled = 0;
        if (file == kHelpTextFile) {
            const std::string words = writeHelpWords(
                std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), applied, filled);
            out.assign(words.begin(), words.end());
            return Error::success();
        }
        if (file == kProgramFile) {
            out = bytes;
            namesPastAsciiAsUnderscores(out);
            size_t count = 0;
            for (const ProgramLine &line : programLines(bytes)) {
                const auto found = applied.find({kProgramFile, programKey(line.words), ""});
                // An untranslated line is kept: the program's English is ASCII, the same in every code page.
                if (found == applied.end() || !programWordsFit(line, found->second))
                    continue;
                // In place: cut to the English's bytes, the rest spaces, as a NUL would end a list early.
                std::string words = shownProgramWords(line, found->second);
                words.resize(line.words.bytes, ' ');
                std::copy(words.begin(), words.end(), out.begin() + std::ptrdiff_t(line.at));
                ++count;
            }
            NeImage image;
            if (parseNe(bytes, image))
                return Error::fail(std::string(kProgram) + " can't be read");
            for (const NeImage::Resource &dialog : image.resources) {
                if (!dialog.type.is(kDialogResource))
                    continue;
                const std::vector<uint8_t> english(bytes.begin() + std::ptrdiff_t(dialog.offset),
                                                   bytes.begin() + std::ptrdiff_t(dialog.offset + dialog.size));
                std::vector<std::string> words;
                if (readWin3DialogText(english, words))
                    continue;
                size_t changed = 0;
                for (size_t i = 0; i < words.size(); ++i)
                    if (const auto found = applied.find({kProgramFile, dialogKey(dialog.id, i), ""});
                        !words[i].empty() && found != applied.end()) {
                        words[i] = text::toCodePage(found->second, packCodePage());
                        ++changed;
                    }
                std::vector<uint8_t> dialogBytes;
                if (changed == 0)
                    continue;
                if (Error e = writeWin3DialogText(english, words, dialogBytes))
                    return e;
                if (Error e = replaceNeResource(out, image, dialog, dialogBytes))
                    return e;
                count += changed;
            }
            if (filled)
                *filled = count;
            return Error::success();
        }
        if (file != kSharedFile) {
            out = bytes;
            return Error::success();
        }
        std::vector<DatabaseRecord> records;
        if (Error e = readShared(bytes, records))
            return Error::fail(std::string(kSharedFile) + ": " + e.message);
        size_t count = 0;
        // A line left in English is written in the pack's code page too, as the fonts and Windows draw it.
        const auto translated = [&](const std::string &key, std::string &words, uint8_t kind, text::CodePage page) {
            const auto found = applied.find({kSharedFile, key, ""});
            if (found == applied.end()) {
                words = kind == kMenus
                            ? text::toCodePage(text::codePageToUtf8(words, text::CodePage::kWindows1252), page)
                            : recoded(words, page);
                return;
            }
            words = gameWords(found->second, kind, page);
            ++count;
        };
        for (DatabaseRecord &record : records) {
            std::vector<std::string> words;
            std::vector<uint8_t> written;
            if (isMenus(record) && !readMenus(record.data, words)) {
                // Windows draws the menus, in its own code page.
                for (size_t n = 0; n < words.size(); ++n)
                    if (words[n] != kMenuLine)
                        translated(menuKey(n), words[n], kMenus, packCodePage());
                if (Error e = writeMenus(record.data, words, written))
                    return e;
                record.data = std::move(written);
            } else if (record.kind == kStringList && record.id != kFontNames && !readStringList(record.data, words)) {
                for (size_t n = 0; n < words.size(); ++n)
                    if (!words[n].empty())
                        translated(listKey(record.id, n), words[n], kStringList, codePage());
                // A string past 255 bytes is cut: overlong says so.
                for (std::string &s : words)
                    s.resize(std::min<size_t>(s.size(), 255));
                if (Error e = writeStringList(record.data, words, written))
                    return e;
                record.data = std::move(written);
            } else if (record.kind == kText) {
                std::string own = readText(record.data);
                if (own.empty())
                    continue;
                translated(textKey(record.id), own, kText, codePage());
                record.data = writeText(record.data, own);
            }
        }
        std::vector<uint8_t> index;
        std::vector<uint8_t> data;
        writeDatabase(records, index, data);
        out = sharedFile(index, data);
        if (filled)
            *filled = count;
        return Error::success();
    }

    // A letter of the pack's drawn by all four fonts, as translateFiles writes them.
    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        std::vector<std::function<bool(uint32_t)>> each;
        for (const char *name : kFonts) {
            MacFont font;
            if (Error e = readFont(files, name, font))
                return e;
            each.push_back(translationFontLetters(*this, macFontLetters(font), made));
        }
        out.emplace(kGameFonts, [each](uint32_t c) {
            return std::all_of(each.begin(), each.end(), [c](const auto &has) { return has(c); });
        });
        out.emplace(kWindowsFonts, [extra = font::translationLetters(std::move(made))](uint32_t c) {
            return font::drawsLetter(c, extra);
        });
        return Error::success();
    }

    Error bitmapFonts(const Archive &files, TranslationBitmapFonts &out) const override {
        out.clear();
        for (const char *name : kFonts) {
            MacFont font;
            if (Error e = readFont(files, name, font))
                return e;
            out.emplace(name, TranslationBitmapFont{macFontLetters(font), {{255, 255, 255, 255}, {0, 0, 0, 255}}});
        }
        return Error::success();
    }

    // A letter past ASCII typed in a file's name the program makes '_' (seen, not traced).
    std::vector<std::string> typing() const override {
        return {"the file dialogs' names: typed in the pack's code page, but the program saves and opens a letter "
                "past ASCII as '_'; the help's search: any letter of it"};
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        std::map<std::string, ProgramLine> program;
        if (std::vector<uint8_t> bytes; !files.read(kProgramFile, bytes)) {
            for (ProgramLine &own : programLines(bytes))
                program.emplace(programKey(own.words), std::move(own));
            out = unfitDialogWords(bytes, applied);
        }
        for (const TranslatableText &line : text) {
            const auto found = applied.find(line.key);
            if (found == applied.end())
                continue;
            if (line.key.file == kHelpTextFile) {
                if (!helpWordsFit(line.english, found->second))
                    out.push_back({line.key, "a help's line keeps its pictures and links ({picture N}, "
                                             "{link N}...{/link}), each link closed: shown in English"});
                continue;
            }
            if (line.key.file == kProgramFile) {
                const auto own = program.find(line.key.key);
                if (own == program.end())
                    continue;
                if (!programWordsFit(own->second, found->second))
                    out.push_back({line.key, "the program fills in its " + conversions(own->second.english) +
                                                 "which a translation has to keep in order: shown in English"});
                else if (const size_t size = shownProgramWords(own->second, found->second).size();
                         size > own->second.words.bytes)
                    out.push_back({line.key, std::to_string(size) + " bytes, the program holds " +
                                                 std::to_string(own->second.words.bytes) + ": the rest is cut"});
                continue;
            }
            if (line.key.key.starts_with("list ") && gameWords(found->second, kStringList, codePage()).size() > 255)
                out.push_back({line.key, "a line of a list holds 255 bytes: the rest is cut"});
        }
        return out;
    }

private:
    // The dialogs' words in the controls Reluva's Win16 draws them in, in
    // its system font (it takes no other: win16_dialog.cpp), a dialog unit
    // 2 pixels across and down: a static text wrapped at spaces, a push
    // button's one line, each cut at the control's edge.
    std::vector<TranslationOverflow> unfitDialogWords(const std::vector<uint8_t> &program,
                                                      const std::map<TranslationKey, std::string> &applied) const {
        constexpr uint32_t kNoPrefix = 0x80;
        constexpr int kUnitPixels = 2;
        std::vector<TranslationOverflow> out;
        NeImage image;
        if (parseNe(program, image))
            return out;
        const auto width = [this](const std::string &words) {
            return x86::Win16Gdi::systemFontWidth(words, packCodePage());
        };
        for (const NeImage::Resource &dialog : image.resources) {
            if (!dialog.type.is(kDialogResource))
                continue;
            const std::vector<uint8_t> bytes(program.begin() + std::ptrdiff_t(dialog.offset),
                                             program.begin() + std::ptrdiff_t(dialog.offset + dialog.size));
            DialogLayout layout;
            std::vector<std::string> english;
            if (readWin3DialogLayout(bytes, layout) || readWin3DialogText(bytes, english) ||
                english.size() != layout.controls.size() + 1)
                continue;
            // Its caption, centred and cut where it would run into the
            // system menu's box and the 2 after it (Win16User::drawCaption),
            // its ampersands drawn as they are.
            constexpr uint32_t kCaption = 0xc00000;
            if (const auto caption = applied.find({kProgramFile, dialogKey(dialog.id, 0), ""});
                caption != applied.end() && (layout.style & kCaption) == kCaption) {
                constexpr uint32_t kSystemMenu = 0x80000;
                constexpr int kSystemMenuBox = 18;
                const int room = layout.box.width * kUnitPixels - 2 - (layout.style & kSystemMenu ? kSystemMenuBox : 0);
                const int englishWidth = width(english[0]);
                if (const int w = width(text::toCodePage(caption->second, packCodePage()));
                    w > std::max(room, englishWidth))
                    out.push_back({caption->first, std::to_string(w) +
                                                       " pixels wide in the dialog's caption, which "
                                                       "holds " +
                                                       std::to_string(std::max(room, englishWidth)) +
                                                       ": cut at its end"});
            }
            for (size_t i = 0; i < layout.controls.size(); ++i) {
                const DialogLayout::Control &control = layout.controls[i];
                const TranslationKey key{kProgramFile, dialogKey(dialog.id, i + 1), ""};
                const auto found = applied.find(key);
                const bool isStatic = control.className == "static" && (control.style & 0x1f) <= 2;
                const bool isPush = control.className == "button" && (control.style & 0xf) <= 1;
                if (found == applied.end() || (!isStatic && !isPush))
                    continue;
                const int box = control.box.width * kUnitPixels;
                // Its rows and the widest, in the pack's bytes or the game's English.
                const auto measure = [&](std::string words, int &widest) {
                    if (!(isStatic && (control.style & kNoPrefix)))
                        words = withoutAmpersands(words);
                    std::vector<std::string> rows =
                        isStatic ? wrappedAsStatic(words, box, width) : std::vector<std::string>{words};
                    widest = 0;
                    for (const std::string &row : rows)
                        widest = std::max(widest, width(row));
                    return rows;
                };
                // Some of the game's own words are a little over in Reluva's font.
                int room = 0;
                const size_t englishRows = measure(english[i + 1], room).size();
                room = std::max(room, box);
                int widest = 0;
                const std::vector<std::string> rows = measure(text::toCodePage(found->second, packCodePage()), widest);
                const int rowsRoom =
                    std::max<int>(int(englishRows), control.box.height * kUnitPixels / x86::Win16Gdi::kSystemHeight);
                if (widest > room)
                    out.push_back({key, std::to_string(widest) + " pixels wide, the control holds " +
                                            std::to_string(room) + ": cut at its edge"});
                else if (isStatic && int(rows.size()) > std::max(rowsRoom, 1))
                    out.push_back({key, std::to_string(rows.size()) + " lines, the control holds " +
                                            std::to_string(std::max(rowsRoom, 1))});
            }
        }
        return out;
    }
    // "&File" shown as "File", "&&" as "&" (Win16User::withoutMnemonic).
    static std::string withoutAmpersands(const std::string &words) {
        std::string out;
        for (size_t i = 0; i < words.size(); ++i) {
            if (words[i] == '&' && i + 1 < words.size())
                ++i;
            out += words[i];
        }
        return out;
    }
    // As a static text's paint breaks its words (Win16User::staticProcedure).
    static std::vector<std::string> wrappedAsStatic(const std::string &words, int room,
                                                    const std::function<int(const std::string &)> &width) {
        std::vector<std::string> lines;
        for (const std::string &line : text::split(words, '\n')) {
            std::string row;
            for (const std::string &next : text::split(line, ' ')) {
                const std::string longer = row.empty() ? next : row + ' ' + next;
                if (!row.empty() && width(longer) > room) {
                    lines.push_back(std::exchange(row, next));
                    continue;
                }
                row = longer;
            }
            lines.push_back(row);
        }
        return lines;
    }

    bool programWordsFit(const ProgramLine &line, const std::string &translation) const {
        return conversions(line.english) == conversions(translation);
    }
    std::string shownProgramWords(const ProgramLine &line, const std::string &translation) const {
        return text::toCodePage(translation, line.words.gameFont ? codePage() : packCodePage());
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

Error writeFile(const stdfs::path &to, const std::vector<uint8_t> &bytes) {
    std::error_code ec;
    stdfs::create_directories(to.parent_path(), ec);
    std::ofstream file(to, std::ios::binary);
    file.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    if (!file)
        return Error::fail("Can't write " + to.string());
    return Error::success();
}

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

std::unique_ptr<Archive> textFiles(const stdfs::path &release, std::vector<ContentFolderLayer> layers) {
    return std::make_unique<TextView>(release, std::move(layers));
}

Error releaseFiles(const stdfs::path &release, const std::vector<stdfs::path> &over, std::unique_ptr<Archive> &out) {
    std::vector<ContentFolderLayer> layers;
    for (const stdfs::path &folder : over) {
        std::error_code ec;
        if (!stdfs::is_directory(folder, ec))
            return Error::fail("No folder " + folder.string());
        layers.push_back({folder, {}});
    }
    out = textFiles(release, std::move(layers));
    return Error::success();
}

Error translateFiles(const stdfs::path &release, std::vector<ContentFolderLayer> &layers, const ContentSession *session,
                     const stdfs::path &packFolder, const stdfs::path &folder, Translated &out,
                     std::vector<std::string> *log) {
    out = {};
    std::unique_ptr<Archive> translated = textFiles(release, layers);
    const Archive *untranslated = translated.get();
    TranslationLettering lettering;
    if (session) {
        if (Error e = applyTranslation(translationAdapter(), *session, translated, log, &lettering))
            return e;
    } else if (!packFolder.empty()) {
        if (Error e = applyTranslationFolder(translationAdapter(), packFolder, packFolder.filename().string(),
                                             translated, log, &lettering))
            return e;
    }
    // A profile with no translation: the files as they are.
    if (translated.get() == untranslated)
        return Error::success();
    out.codePage = lettering.adapter ? lettering.adapter->packCodePage() : text::CodePage::kWindows1252;
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    const std::unique_ptr<Archive> game = textFiles(release, layers);
    const TranslationAdapter &adapter = lettering.adapter ? *lettering.adapter : *translationAdapter();
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> original;
    // A file the pack changes nothing in is written all the same, its English in the pack's code page.
    const auto written = [&](const char *file) {
        if (translated->read(file, bytes) || game->read(file, original))
            return false;
        if (bytes == original && adapter.fill(file, original, {}, bytes))
            return false;
        return bytes != original;
    };
    bool any = false;
    if (written(kSharedFile)) {
        if (bytes.size() < 4 || readLE32(bytes.data()) > bytes.size() - 4)
            return Error::fail("SHARED, translated, can't be written");
        const auto split = bytes.begin() + 4 + std::ptrdiff_t(readLE32(bytes.data()));
        if (Error e = writeFile(folder / kSharedIndex, {bytes.begin() + 4, split}))
            return e;
        if (Error e = writeFile(folder / kSharedData, {split, bytes.end()}))
            return e;
        any = true;
    }
    if (written(kProgramFile))
        out.program = std::move(bytes);
    // The fonts with the pack's letters at its code page's bytes, own, built or made of its font.ttf.
    std::shared_ptr<ttf::Font> made;
    if (Error e = lettersFont(adapter, made))
        return e;
    for (const char *name : kFonts) {
        MacFont font;
        if (Error e = readFont(*game, name, font))
            return e;
        const FontLettering forFont{adapter.codePage(), text::CodePage::kMacRoman, made};
        if (Error e =
                writeFile(folder / name, writeMacFont(macFontForText(font, forFont.textLetters(macFontLetters(font))))))
            return e;
        any = true;
    }
    out.letters = font::translationLetters(made);
    if (any)
        layers.push_back({folder, {}});
    if (!translated->read(kHelpTextFile, bytes)) {
        const std::string_view words(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        if (helpTranslated(words))
            out.help = readHelpWords(words);
    }
    return Error::success();
}

} // namespace reluva::simant
