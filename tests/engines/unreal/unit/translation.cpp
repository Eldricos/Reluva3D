// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Fallen's translation (T12): the .int files' and dialogue tables'
// text, what the adapter writes over them, the game's Windows-1252 read as
// the scripts' UTF-8 and the string natives that count its letters, a
// font's letters built of its own and a pack's font in place of the
// game's, and a pack written into a layer the game reads.
//
//   reluva-tests unreal.unit.translation

#include "common/text.h"
#include "engines/registry.h"
#include "engines/unreal/formats/font.h"
#include "engines/unreal/formats/game_files.h"
#include "engines/unreal/translation.h"
#include "engines/unreal/vm/vm.h"
#include "tests/engines/unreal/support.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>

using namespace reluva;
using namespace reluva::unreal;
using namespace reluva::unreal::test_data;

namespace {

namespace stdfs = std::filesystem;

using ByteList = std::vector<uint8_t>;

// Files by name, as the game's are found.
class Files : public Archive {
public:
    explicit Files(std::map<std::string, ByteList> files) : _files(std::move(files)) {}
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
    std::map<std::string, ByteList> _files;
};

ByteList bytesOf(std::string_view s) {
    return {s.begin(), s.end()};
}

std::string textOf(const ByteList &b) {
    return {b.begin(), b.end()};
}

void writeFile(const stdfs::path &path, std::string_view text) {
    stdfs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string readFile(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A map level's text, as the game's are: a row of stars first, CRLF, a
// section written twice, keys that set how it looks, figures, quotes.
const char *const kLevelInt = "*****\r\n"
                              "[SaveGameString]\r\n"
                              "Title=DS9 - Ops\r\n"
                              "[Objective_1]\r\n"
                              "Title= HEAD TO TURBOLIFT \r\n"
                              "Text=\"FIND THE \x93ORB\x94\"\r\n"
                              "Text=SECOND LINE\r\n"
                              "Color=255,0,0\r\n"
                              "bCritical=True\r\n"
                              "MissionLevel=3\r\n"
                              "[OBJECTIVE_1]\r\n"
                              "Text=THIRD LINE\r\n"
                              "Text=\r\n";

// A dialogue table: its header and lists, then lines by speaker and number,
// the eighth column the line.
const char *const kDialogue = "REC ID\tNUM\tMission\tType\tFace\tSound\tAnim\tLINE\r\n"
                              "Speakers\tSIS\t\t\t\t\t\tSisko\r\n"
                              "SIS\t001\tM01\t1\t1\tsis001\tx\tWe go now\x85\r\n"
                              "SIS\t002\tM01\t1\t1\tsis002\tx\t\"He said \"\"no\"\"\"\r\n"
                              "SIS\t001\tM02\t1\t1\tsis001b\tx\tAgain\r\n"
                              "SIS\t003\tM01\t1\t1\tsis003\tx\t[SCREAMS]\r\n";

const TranslatableText *find(const std::vector<TranslatableText> &text, const std::string &file,
                             const std::string &key) {
    const auto it = std::find_if(text.begin(), text.end(),
                                 [&](const TranslatableText &t) { return t.key.file == file && t.key.key == key; });
    return it == text.end() ? nullptr : &*it;
}

bool hasKey(const std::vector<TranslatableText> &text, const std::string &file, const std::string &key) {
    return find(text, file, key) != nullptr;
}

std::string englishOf(const std::vector<TranslatableText> &text, const std::string &file, const std::string &key) {
    const TranslatableText *t = find(text, file, key);
    return t ? t->english : "(none)";
}

std::string fontOf(const std::vector<TranslatableText> &text, const std::string &file, const std::string &key) {
    const TranslatableText *t = find(text, file, key);
    return t ? t->font : "(none)";
}

std::string filled(const std::string &file, const std::string &data,
                   const std::map<TranslationKey, std::string> &applied, size_t *count = nullptr) {
    ByteList out;
    if (translationAdapter()->fill(file, bytesOf(data), applied, out, count))
        return "(failed)";
    return textOf(out);
}

void testText() {
    const auto adapter = translationAdapter();
    const Files files(
        {{"int/m01_ops.int", bytesOf(kLevelInt)},
         {"int/document.int", bytesOf("[Doc1]\r\nTitle=Log\r\nIMAGE=Pic\r\nText=Day one\r\n")},
         {"int/classes.int", bytesOf("[Medkit]\r\nItemName=Medical Kit\r\nBadImage=x\r\n")},
         {"int/gen_dialogue.txt", bytesOf(kDialogue)},
         {"system/ds9.int", bytesOf("[Public]\r\nObject=(Name=DS9.Thing)\r\nDescription=A thing\r\n[Menu]\r\n"
                                    "Quit=Quit\r\nCount=12\r\nbShown=False\r\nScale=-0.5\r\n")},
         {"int/notes.txt", bytesOf("not text")}});
    const std::vector<TranslatableText> text = adapter->text(files);
    const std::string level = "int/m01_ops.int";
    CHECK(englishOf(text, level, "SaveGameString / Title") == "DS9 - Ops");
    // Its spaces taken off, as the game reads the value.
    CHECK(englishOf(text, level, "Objective_1 / Title") == "HEAD TO TURBOLIFT");
    // Quotes taken off, the Windows-1252 as UTF-8.
    CHECK(englishOf(text, level, "Objective_1 / Text") == "FIND THE \u201cORB\u201d");
    CHECK(englishOf(text, level, "Objective_1 / Text #2") == "SECOND LINE");
    // A section written again, in other letters, goes on counting its keys.
    CHECK(englishOf(text, level, "Objective_1 / Text #3") == "THIRD LINE");
    CHECK(!hasKey(text, level, "Objective_1 / Text #4"));
    CHECK(!hasKey(text, level, "Objective_1 / Color") && !hasKey(text, level, "Objective_1 / bCritical"));
    CHECK(!hasKey(text, level, "Objective_1 / MissionLevel"));
    CHECK(englishOf(text, "int/document.int", "Doc1 / Text") == "Day one");
    CHECK(!hasKey(text, "int/document.int", "Doc1 / IMAGE"));
    CHECK(englishOf(text, "int/classes.int", "Medkit / ItemName") == "Medical Kit");
    CHECK(!hasKey(text, "int/classes.int", "Medkit / BadImage"));
    // System's text, its [Public] list of classes left out.
    CHECK(englishOf(text, "system/ds9.int", "Menu / Quit") == "Quit");
    CHECK(!hasKey(text, "system/ds9.int", "Public / Object") &&
          !hasKey(text, "system/ds9.int", "Public / Description"));
    // A number or a truth isn't words.
    CHECK(!hasKey(text, "system/ds9.int", "Menu / Count") && !hasKey(text, "system/ds9.int", "Menu / bShown"));
    CHECK(!hasKey(text, "system/ds9.int", "Menu / Scale"));

    const std::string dialogue = "int/gen_dialogue.txt";
    CHECK(englishOf(text, dialogue, "SIS001") == "We go now\u2026");
    CHECK(englishOf(text, dialogue, "SIS002") == "He said \"no\"");
    CHECK(englishOf(text, dialogue, "SIS001 #2") == "Again");
    // A note of what's heard, and the header and lists, aren't text.
    CHECK(!hasKey(text, dialogue, "SIS003") && !hasKey(text, dialogue, "REC IDNUM"));
    CHECK(!hasKey(text, dialogue, "SpeakersSIS"));
    CHECK(text.size() == 12);

    // Which fonts draw each: a document's and an objective's lines in the
    // documents' colours, the rest of the int folder's in the blue ones,
    // System's not known.
    CHECK(fontOf(text, level, "Objective_1 / Text") == "the documents' fonts");
    CHECK(fontOf(text, "int/document.int", "Doc1 / Title") == "the documents' fonts");
    CHECK(fontOf(text, level, "SaveGameString / Title") == "the HUD's blue fonts");
    CHECK(fontOf(text, dialogue, "SIS001") == "the HUD's blue fonts");
    CHECK(fontOf(text, "system/ds9.int", "Menu / Quit").empty());

    CHECK(adapter->table(dialogue) == "dialogue.tsv" && adapter->table("int/document.int") == "documents.tsv");
    CHECK(adapter->table("int/classes.int") == "items.tsv" && adapter->table(level) == "maps.tsv");
    CHECK(adapter->table("system/ds9.int") == "interface.tsv");
}

// A pack in another script (T24): its files written whole as UTF-8, marked
// so, the game's own text in them too; read as the scripts get them.
void testUtf8Files() {
    const auto cyrillic = translationAdapter()->forScript(TranslationScript::kCyrillic);
    const std::string level = "int/m01_ops.int";
    ByteList out;
    size_t count = 0;
    CHECK(!cyrillic->fill(level, bytesOf(kLevelInt), {{{level, "Objective_1 / Title", ""}, "Тест"}}, out, &count));
    const std::string text = textOf(out);
    CHECK(count == 1 && utf8File(text) && !utf8File(kLevelInt));
    CHECK(text.find("Title= Тест \r\n") != std::string::npos);
    CHECK(text.find("Text=\"FIND THE \u201cORB\u201d\"\r\n") != std::string::npos);
    CHECK(gameFileText(text).find("Text=\"FIND THE \"ORB\"\"") != std::string::npos);
    CHECK(!gameFileText(text).starts_with("\xEF\xBB\xBF") && gameFileText(text).starts_with("*****"));
    // A file with no line of the pack's is left as it is.
    CHECK(!cyrillic->fill(level, bytesOf(kLevelInt), {}, out, &count));
    CHECK(count == 0 && textOf(out) == kLevelInt);
    // The game's own is read as Windows-1252, as before.
    CHECK(gameFileText("\x93\xE9\x94") == "\"\u00e9\"");

    // Read as the game reads them: a table's line and an .int file's value.
    std::vector<DialogLine> lines;
    std::string table = kDialogue;
    const size_t english = table.find("We go now\x85");
    CHECK(english != std::string::npos);
    table.replace(english, std::string("We go now\x85").size(), "Вот\u2026");
    parseDialogTable("\xEF\xBB\xBF" + table, "Gen_Dialogue", lines);
    CHECK(std::any_of(lines.begin(), lines.end(), [](const DialogLine &l) { return l.text == "Вот..."; }));

    // The HUD's capitals (Caps) of Greek's and Cyrillic's letters.
    CHECK(text::toUpperLettersUtf8("вот ёж ґ σοφός ά ΐ") == "ВОТ ЁЖ Ґ ΣΟΦΌΣ Ά ΐ");
    CHECK(text::toUpperLettersUtf8("café") == text::toUpperWesternUtf8("café"));
}

void testFill() {
    // A Western European pack's files are Windows-1252, as the game's are;
    // another code page's are UTF-8, below: a Central European pack's too.
    CHECK(translationAdapter()->codePage() == text::CodePage::kWindows1252);
    CHECK(translationAdapter()->forLanguage("fr")->codePage() == text::CodePage::kWindows1252);
    CHECK(translationAdapter()->forScript(TranslationScript::kCyrillic)->codePage() == text::CodePage::kUnicode);
    CHECK(translationAdapter()->forLanguage("pl")->codePage() == text::CodePage::kUnicode);
    const std::string level = "int/m01_ops.int";
    size_t count = 0;
    const std::string out = filled(level, kLevelInt,
                                   {{{level, "Objective_1 / Title", ""}, "ALLER AU TURBOLIFT"},
                                    {{level, "Objective_1 / Text", ""}, "TROUVER L\u2019ORBE"},
                                    {{level, "Objective_1 / Text #3", ""}, "\"CITÉ\"\tET\n\"FIN\""},
                                    {{level, "Nothing / Here", ""}, "unused"}},
                                   &count);
    CHECK(count == 3);
    // Each value written in place, as Windows-1252: its quotes kept where
    // it had them, added where reading it back would take them off, tabs
    // and line breaks as spaces; the rest of the file as it was.
    CHECK(out == "*****\r\n"
                 "[SaveGameString]\r\n"
                 "Title=DS9 - Ops\r\n"
                 "[Objective_1]\r\n"
                 "Title= ALLER AU TURBOLIFT \r\n"
                 "Text=\"TROUVER L\x92ORBE\"\r\n"
                 "Text=SECOND LINE\r\n"
                 "Color=255,0,0\r\n"
                 "bCritical=True\r\n"
                 "MissionLevel=3\r\n"
                 "[OBJECTIVE_1]\r\n"
                 "Text=\"\"CIT\xc9\" ET \"FIN\"\"\r\n"
                 "Text=\r\n");
    // Nothing applied: the same bytes.
    CHECK(filled(level, kLevelInt, {}) == kLevelInt);

    const std::string dialogue = "int/gen_dialogue.txt";
    const std::string lines = filled(dialogue, kDialogue,
                                     {{{dialogue, "SIS001", ""}, "Allons-y\u2026"},
                                      {{dialogue, "SIS002", ""}, "Il a dit \u00ab non \u00bb, \"non\""},
                                      {{dialogue, "SIS001 #2", ""}, "Encore"}});
    CHECK(lines == "REC ID\tNUM\tMission\tType\tFace\tSound\tAnim\tLINE\r\n"
                   "Speakers\tSIS\t\t\t\t\t\tSisko\r\n"
                   "SIS\t001\tM01\t1\t1\tsis001\tx\tAllons-y\x85\r\n"
                   "SIS\t002\tM01\t1\t1\tsis002\tx\t\"Il a dit \xab non \xbb, \"\"non\"\"\"\r\n"
                   "SIS\t001\tM02\t1\t1\tsis001b\tx\tEncore\r\n"
                   "SIS\t003\tM01\t1\t1\tsis003\tx\t[SCREAMS]\r\n");
    // Read back as the adapter reads the game's.
    const std::vector<TranslatableText> back = translationAdapter()->text(Files({{dialogue, bytesOf(lines)}}));
    CHECK(englishOf(back, dialogue, "SIS002") == "Il a dit \u00ab non \u00bb, \"non\"");
    CHECK(englishOf(back, dialogue, "SIS001") == "Allons-y\u2026");

    // A spoken line begun with '[' would be a note, which the game hides.
    const std::vector<TranslatableText> text = translationAdapter()->text(Files({{dialogue, bytesOf(kDialogue)}}));
    const std::map<TranslationKey, std::string> applied{{{dialogue, "SIS001", ""}, "[Allons]"},
                                                        {{dialogue, "SIS002", ""}, "Dit [non]"}};
    const auto overflow = translationAdapter()->overlong(Files({}), text, applied);
    CHECK(overflow.size() == 1 && overflow.front().key.key == "SIS001");
}

void testGameText() {
    // The scripts' text, from the files' Windows-1252: its quotes and dashes
    // as the fonts' ASCII ones, the rest as UTF-8, its five unassigned bytes
    // dropped.
    CHECK(gameText("\x93Hi\x94 \x91x\x92 a\x96"
                   "b\x97"
                   "c\x85") == "\"Hi\" 'x' a-b-c...");
    CHECK(gameText("caf\xe9 \x80 \x8c") == "caf\u00e9 \u20ac \u0152");
    CHECK(gameText("a\x81"
                   "b\x8d\x8f\x90\x9d"
                   "c") == "abc");
    CHECK(gameText("plain") == "plain");

    CHECK(text::toUpperWestern('a') == 'A' && text::toUpperWestern(0xe9) == 0xc9);
    CHECK(text::toUpperWestern(0x153) == 0x152 && text::toUpperWestern(0xff) == 0x178);
    CHECK(text::toUpperWestern(0xdf) == 0xdf && text::toUpperWestern(0xf7) == 0xf7 && text::toUpperWestern('1') == '1');
    CHECK(text::utf8Of(0xe9) == "\u00e9" && text::utf8Of(0x20ac) == "\u20ac" && text::utf8Of('A') == "A");
}

// The string natives as the scripts call them.
Value callString(Vm &vm, const char *name, std::vector<Value> args) {
    const NativeFn *fn = vm.findNative(std::string("Object.") + name);
    CHECK(fn != nullptr);
    if (!fn)
        return {};
    const std::vector<bool> given(args.size(), true);
    NativeCall call{vm, nullptr, nullptr, std::move(args), given, {}, -1, {}, {}};
    (*fn)(call);
    return call.result;
}

Value str(const std::string &s) {
    return Value::stringValue(s);
}

Value num(int32_t v) {
    return Value::intValue(v);
}

void testStringNatives() {
    PackageSet set;
    Vm vm(set);
    // Letters counted, not bytes: a translation's are UTF-8.
    CHECK(callString(vm, "Len", {str("été")}).asInt() == 3);
    CHECK(callString(vm, "InStr", {str("çà et là"), str("là")}).asInt() == 6);
    CHECK(callString(vm, "InStr", {str("abc"), str("x")}).asInt() == -1);
    CHECK(callString(vm, "Mid", {str("éléphant"), num(1), num(3)}).s.str() == "lép");
    CHECK(callString(vm, "Mid", {str("éléphant"), num(5)}).s.str() == "ant");
    CHECK(callString(vm, "Mid", {str("abc"), num(9), num(1)}).s.str().empty());
    CHECK(callString(vm, "Left", {str("ñandú"), num(2)}).s.str() == "ña");
    CHECK(callString(vm, "Right", {str("ñandú"), num(2)}).s.str() == "dú");
    CHECK(callString(vm, "Right", {str("ab"), num(5)}).s.str() == "ab");
    CHECK(callString(vm, "Caps", {str("tricordeur à œil")}).s.str() == "TRICORDEUR À ŒIL");
    CHECK(callString(vm, "Chr", {num(0xe9)}).s.str() == "é" && callString(vm, "Chr", {num(65)}).s.str() == "A");
    CHECK(callString(vm, "Asc", {str("éa")}).asInt() == 0xe9 && callString(vm, "Asc", {str("")}).asInt() == 0);
}

// A package of one texture, Page, of 16 by 6 texels: 'A' a box at 0..2
// below two clear rows, '`' two texels at 3..4 in the top rows, 'E' a box
// at 6..8 in its own colour; and fonts of it, by the names given, each with
// the letters `letters` has.
ByteList fontPackage(const std::vector<std::string> &names, const std::string &letters, int pages = 1) {
    PackageWriter w;
    const int32_t engine = w.addImport("Core", "Package", 0, "Engine");
    const int32_t texClass = w.addImport("Core", "Class", engine, "Texture");
    const int32_t palClass = w.addImport("Core", "Class", engine, "Palette");
    const int32_t fontClass = w.addImport("Core", "Class", engine, "Font");
    Bytes pal;
    endProps(pal, w);
    pal.index(256);
    for (int i = 0; i < 256; ++i)
        pal.u8(i), pal.u8(i), pal.u8(i), pal.u8(0);
    const int32_t palRef = w.addExport(palClass, 0, "PagePal", pal.b);
    constexpr int kW = 16;
    constexpr int kH = 6;
    std::vector<uint8_t> texels(size_t(kW * kH), 0);
    for (int y = 2; y < kH; ++y)
        for (int x = 0; x < 3; ++x)
            texels[size_t(y * kW + x)] = 9;
    texels[size_t(0 * kW + 3)] = 9;
    texels[size_t(1 * kW + 4)] = 9;
    for (int y = 2; y < kH; ++y)
        for (int x = 6; x < 9; ++x)
            texels[size_t(y * kW + x)] = 20;
    Bytes tex;
    tag(tex, w, "Palette", PropertyType::kObject, 1);
    tex.index(palRef);
    tag(tex, w, "USize", PropertyType::kInt, 4);
    tex.i32(kW);
    tag(tex, w, "VSize", PropertyType::kInt, 4);
    tex.i32(kH);
    endProps(tex, w);
    tex.index(1);
    tex.i32(0);
    tex.index(int32_t(texels.size()));
    tex.bytes(texels);
    tex.i32(kW), tex.i32(kH), tex.u8(4), tex.u8(3);
    const int32_t page = w.addExport(texClass, 0, "Page", tex.b);
    for (const std::string &name : names) {
        Bytes font;
        endProps(font, w);
        font.index(pages);
        for (int p = 0; p < pages; ++p) { // each page the same letters
            font.index(page);
            font.index(256);
            for (int c = 0; c < 256; ++c) {
                const bool has = letters.find(char(c)) != std::string::npos;
                const int u = c == 'A' ? 0 : c == '`' ? 3 : c == 'E' ? 6 : 0;
                const int width = c == '`' ? 2 : 3;
                font.i32(u), font.i32(0), font.i32(has ? width : 0), font.i32(has ? kH : 0);
            }
        }
        font.i32(256);
        w.addExport(fontClass, 0, name, font.b);
    }
    return w.build();
}

const std::vector<std::string> kBlue{"Hud_Font_Tiny_Light_Blue", "Hud_Font_Tiny_Dark_Blue", "Hud_Font_Small_Light_Blue",
                                     "Hud_Font_Small_Dark_Blue", "Hud_Font_Med_Light_Blue", "Hud_Font_Med_Dark_Blue"};
const std::vector<std::string> kDocuments{"Hud_Font_Tiny_Orange1",  "Hud_Font_Tiny_Orange2",  "Hud_Font_Tiny_Gold1",
                                          "Hud_Font_Tiny_Gold2",    "Hud_Font_Tiny_Purple1",  "Hud_Font_Tiny_Purple2",
                                          "Hud_Font_Small_Orange1", "Hud_Font_Small_Orange2", "Hud_Font_Small_Gold1",
                                          "Hud_Font_Small_Gold2",   "Hud_Font_Small_Purple1", "Hud_Font_Small_Purple2",
                                          "Hud_Font_Med_Orange1",   "Hud_Font_Med_Orange2",   "Hud_Font_Med_Gold1",
                                          "Hud_Font_Med_Gold2",     "Hud_Font_Med_Purple1",   "Hud_Font_Med_Purple2"};

std::vector<std::string> importNames(const std::vector<std::string> &names) {
    std::vector<std::string> out;
    for (const std::string &n : names)
        out.push_back(n + "_Import");
    return out;
}

// A pack's font with a second page (T24): its letters U+0100 to U+01FF,
// as a Greek or Cyrillic font's would be on its fourth or fifth.
void testFontPages() {
    PackageSet set;
    set.addMemory("Fonts", ".utx", fontPackage({"Plain"}, "A", 2));
    const Package *p = set.get("Fonts");
    CHECK(p != nullptr);
    if (!p)
        return;
    Font font;
    CHECK(!readFont(set, *p, p->findExport("Plain", "Font"), font));
    CHECK(font.pages.size() == 2 && font.charactersPerPage == 256);
    const FontLetters letters = fontLetters(set, font);
    CHECK(letters.letters && letters.letters->has('A') && letters.letters->has(0x141) &&
          !letters.letters->builds(0x141) && !letters.letters->has(0x142));
}

void testFontLetters() {
    PackageSet set;
    set.addMemory("Fonts", ".utx", fontPackage({"Plain"}, "A`"));
    const Package *p = set.get("Fonts");
    CHECK(p != nullptr);
    if (!p)
        return;
    Font font;
    CHECK(!readFont(set, *p, p->findExport("Plain", "Font"), font));
    const FontLetters letters = fontLetters(set, font);
    CHECK(letters.letters != nullptr);
    if (!letters.letters)
        return;
    // Three clear rows above the font's six: room for an accent.
    CHECK(letters.raised == 3);
    const BitmapGlyph *a = letters.letters->glyph('A');
    CHECK(a && a->height == 9 && a->pixels[size_t(4 * a->width)] == 0 && a->pixels[size_t(5 * a->width)] != 0);
    // Its own, a clear texel 0 and one colour more.
    CHECK(letters.colours.size() == 2 && letters.colours[0][3] == 0 && letters.colours[1][0] == 9);
    CHECK(letters.letters->has('A') && !letters.letters->builds('A') && !letters.letters->has('E'));
    // Built: À, of A and the grave it has.
    CHECK(letters.letters->builds(0xc0));
    CHECK(!letters.letters->has(0xc9));
    const BitmapGlyph *built = letters.letters->glyph(0xc0);
    CHECK(built != nullptr);
    if (!built)
        return;
    const image::Image img = glyphImage(letters, *built);
    CHECK(img.w == built->width && img.h == built->height);
    int ink = 0;
    for (size_t i = 0; i + 3 < img.rgba.size(); i += 4)
        if (img.rgba[i + 3]) {
            CHECK(img.rgba[i] == 9);
            ++ink;
        }
    // A's twelve texels, and the grave's two.
    CHECK(ink == 14);
}

void testFontsChecked() {
    // The game's fonts: A and its grave, so À and à (drawn in capitals).
    const std::vector<std::string> all = [] {
        std::vector<std::string> v = importNames(kBlue);
        const auto docs = importNames(kDocuments);
        v.insert(v.end(), docs.begin(), docs.end());
        return v;
    }();
    const auto adapter = translationAdapter();
    TranslationFonts fonts;
    CHECK(!adapter->letters(Files({{"system/engine.u", fontPackage(all, "A`")}}), false, fonts));
    CHECK(fonts.size() == 2);
    const auto blue = fonts.find("the HUD's blue fonts");
    CHECK(blue != fonts.end() && fonts.count("the documents' fonts"));
    if (blue == fonts.end())
        return;
    CHECK(blue->second('A') && blue->second('a') && blue->second(0xe0) && blue->second(0xc0) && blue->second(' '));
    CHECK(!blue->second('E') && !blue->second(0xe9));
    // A dash as the scripts get it ('-'), which these fonts haven't got.
    CHECK(!blue->second(0x2014));
    // Not in the files' code page.
    CHECK(!blue->second(0x101));

    // One font without the grave: À isn't drawn in all of them.
    std::vector<std::string> oneLess = all;
    oneLess.erase(oneLess.begin());
    ByteList engine = fontPackage(oneLess, "A`");
    TranslationFonts partial;
    CHECK(adapter->letters(Files({{"system/engine.u", engine}}), false, partial));
    const Files mixed(
        {{"system/engine.u", engine}, {"textures/translationfonts.utx", fontPackage({importNames(kBlue)[0]}, "A")}});
    CHECK(!adapter->letters(mixed, false, partial));
    CHECK(!partial["the HUD's blue fonts"](0xc0) && partial["the HUD's blue fonts"]('A'));

    // A pack's font of the same name drawn in place of the game's: one that
    // has E.
    const Files packed({{"system/engine.u", fontPackage(all, "A`")},
                        {"textures/translationfonts.utx", fontPackage(importNames(kBlue), "A`E")}});
    TranslationFonts withPack;
    CHECK(!adapter->letters(packed, false, withPack));
    CHECK(withPack["the HUD's blue fonts"]('E') && withPack["the HUD's blue fonts"](0xc8));
    CHECK(!withPack["the HUD's blue fonts"](0xc9));
    CHECK(!withPack["the documents' fonts"]('E'));
    CHECK(adapter->packFiles(Files({{"textures/translationfonts.utx", {}}}), Files({})) ==
          std::vector<std::string>{"textures/translationfonts.utx"});
    CHECK(adapter->packFiles(Files({{"maps.tsv", {}}}), Files({})).empty());
    TranslationFonts noEngine;
    CHECK(adapter->letters(Files({}), false, noEngine));
}

void testTranslateFiles(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    writeFile(game / "int" / "M01_Ops.int", kLevelInt);
    writeFile(game / "int" / "Gen_Dialogue.txt", kDialogue);
    writeFile(game / "int" / "Readme.txt", "not a table");
    writeFile(game / "System" / "DS9.int", "[Menu]\r\nQuit=Quit\r\n");
    writeFile(game / "System" / "DS9.u", "package");
    writeFile(game / "System" / "Editor.int", "[Menu]\r\nBuild=Build\r\n");
    writeFile(game / "System" / "Editor.u", "package");
    writeFile(game / "System" / "Setup.int", "[Menu]\r\nNext=Next\r\n");

    std::unique_ptr<Archive> files;
    CHECK(!releaseFiles(game, {}, files));
    if (!files)
        return;
    std::vector<std::string> names = files->list();
    std::sort(names.begin(), names.end());
    // System's text of a script package, not UnrealEd's or the setup's.
    CHECK((names == std::vector<std::string>{"int/gen_dialogue.txt", "int/m01_ops.int", "system/ds9.int"}));
    CHECK(releaseFiles(game, {tmp / "missing"}, files));

    const stdfs::path pack = tmp / "pack";
    writeFile(pack / "reluva.mod.ini",
              "[mod]\nschema = 1\nid = fallen.fr\nname = Fran\u00e7ais\ntype = translation\n"
              "[compatibility]\nengine = unreal\ngame = ds9fallen\n[translation]\nlanguage = fr\n");
    writeFile(pack / "maps.tsv", "file\tkey\tcolumn\tenglish\ttranslation\n"
                                 "int/m01_ops.int\tObjective_1 / Text #2\t\tSECOND LINE\tDEUXI\u00c8ME LIGNE\n");
    const stdfs::path folder = tmp / "translated";
    writeFile(folder / "stale.txt", "old");
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> log;
    CHECK(!translateFiles(GameFiles(game), nullptr, pack, folder, layers, &log));
    CHECK(layers.size() == 1 && layers.front().folder == folder);
    CHECK(!stdfs::exists(folder / "stale.txt"));
    // Only what it changes, in the game's own spelling of its folder.
    CHECK(stdfs::exists(folder / "int" / "m01_ops.int") && !stdfs::exists(folder / "int" / "gen_dialogue.txt"));
    CHECK(readFile(folder / "int" / "m01_ops.int").find("Text=DEUXI\xc8ME LIGNE\r\n") != std::string::npos);
    // As the game reads it, over its own.
    const GameFiles translated(game, layers);
    const auto found = translated.find("int/M01_Ops.int");
    CHECK(found && readFile(*found).find("DEUXI\xc8ME") != std::string::npos);

    // A pack's font package goes with it, into Textures.
    writeFile(pack / "Textures" / "TranslationFonts.utx", "fonts");
    std::vector<ContentFolderLayer> withFonts;
    CHECK(!translateFiles(GameFiles(game), nullptr, pack, folder, withFonts, nullptr));
    CHECK(readFile(folder / "Textures" / "translationfonts.utx") == "fonts");

    // A pack whose lines are the English: no file changes, no layer.
    const stdfs::path same = tmp / "same";
    writeFile(same / "reluva.mod.ini",
              "[mod]\nschema = 1\nid = fallen.en\nname = English\ntype = translation\n"
              "[compatibility]\nengine = unreal\ngame = ds9fallen\n[translation]\nlanguage = en\n");
    writeFile(same / "maps.tsv", "file\tkey\tcolumn\tenglish\ttranslation\n"
                                 "int/m01_ops.int\tObjective_1 / Text #2\t\tSECOND LINE\tSECOND LINE\n");
    std::vector<ContentFolderLayer> unchanged;
    CHECK(!translateFiles(GameFiles(game), nullptr, same, tmp / "same-files", unchanged, nullptr));
    CHECK(unchanged.empty());

    // No translation: nothing.
    std::vector<ContentFolderLayer> untouched;
    CHECK(!translateFiles(GameFiles(game), nullptr, {}, tmp / "none", untouched, nullptr));
    CHECK(untouched.empty() && !stdfs::exists(tmp / "none"));
}

void testEngineFiles(const stdfs::path &tmp) {
    // The translator's tools: The Fallen's text and adapter from the engine;
    // its other games', not yet.
    writeFile(tmp / "game" / "int" / "M01_Ops.int", kLevelInt);
    const MetaEngine *meta = findEngine("unreal");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    GameTarget target;
    target.path = tmp / "game";
    target.gameId = "ds9fallen";
    std::unique_ptr<Archive> files;
    std::shared_ptr<const TranslationAdapter> adapter;
    CHECK(!meta->translationFiles(target, {}, files, adapter));
    CHECK(files && adapter == translationAdapter() && files->has("int/m01_ops.int"));
    target.gameId = "otherunrealgame";
    CHECK(meta->translationFiles(target, {}, files, adapter));
}

void testVmReadsTranslated(const stdfs::path &tmp) {
    // The VM's own .int lookups, of the bytes a translation wrote.
    const stdfs::path game = tmp / "vm";
    writeFile(game / "System" / "Default.ini", "[Engine.Engine]\r\n");
    writeFile(game / "System" / "Title.int", "[Sec]\r\nKey=\x93"
                                             "caf\xe9\x94\r\n");
    const ByteList package = texturePackage();
    writeFile(game / "System" / "Title.u", std::string(package.begin(), package.end()));
    PackageSet set;
    std::vector<std::string> warnings;
    CHECK(!set.open(GameFiles(game), "Default.ini", &warnings));
    Vm vm(set);
    CHECK(vm.localized("Title", "Sec", "Key", false) == "\"caf\u00e9\"");

    // A pack's file in another script: UTF-8, by its mark (T24).
    writeFile(game / "System" / "Title.int", "\xEF\xBB\xBF[Sec]\r\nKey=\u201c\u0422\u0435\u0441\u0442\u201d\r\n");
    Vm utf8(set);
    CHECK(utf8.localized("Title", "Sec", "Key", false) == "\"\u0422\u0435\u0441\u0442\"");
}

} // namespace

static const reluva::test::Suite kSuite("unreal.unit.translation",
                                        {{"text", [](const stdfs::path &) { testText(); }},
                                         {"fill", [](const stdfs::path &) { testFill(); }},
                                         {"UTF-8 files", [](const stdfs::path &) { testUtf8Files(); }},
                                         {"game text", [](const stdfs::path &) { testGameText(); }},
                                         {"string natives", [](const stdfs::path &) { testStringNatives(); }},
                                         {"font letters", [](const stdfs::path &) { testFontLetters(); }},
                                         {"font pages", [](const stdfs::path &) { testFontPages(); }},
                                         {"fonts checked", [](const stdfs::path &) { testFontsChecked(); }},
                                         {"translate files", testTranslateFiles},
                                         {"engine files", testEngineFiles},
                                         {"vm reads translated", testVmReadsTranslated}});
