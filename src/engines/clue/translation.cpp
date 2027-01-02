// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/clue/translation.h"

#include "audio/decode.h"
#include "common/fs.h"
#include "common/text.h"
#include "engines/clue/formats/resi.h"
#include "engines/clue/game/netplay.h"
#include "engines/clue/game/play.h"
#include "engines/clue/own_text.h"
#include "engines/clue/ui/ui.h"
#include "graphics/bitmap_letters.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <span>

namespace reluva::clue {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *kTicker = "tickerstrings.txt";
constexpr const char *kNotepad = "notepad.txt";
constexpr const char *kDialogs = "dialoginfo.res";
// How to Play's topics (FrontEnd's kRulesFile), and the two credits.
constexpr const char *kRules[] = {"setup.txt",
                                  "character movement.txt",
                                  "entering or leaving a room.txt",
                                  "making a suggestion.txt",
                                  "disproving a suggestion.txt",
                                  "making an accusation.txt",
                                  "game variants.txt"};
constexpr const char *kCredits[] = {"clue credits.txt", "eai_credits.txt"};

// The fonts by dialogInfo.res's numbers, as each text file is drawn: the
// ticker's and the topics' (dialog 5's text, control 15) in font 2, the
// notepad's in font 1, the credits (dialog 14's, control 7) in font 0.
constexpr int kTickerFont = 2;
constexpr int kNotepadFont = 1;
constexpr int kRulesFont = 2;
constexpr int kCreditsFont = 0;

// Where a font's name in a pack's tables is told apart by how its lines are
// drawn: the ticker's sentences without a break at |, which only labels and
// text boxes have (splitLines); Reluva's own with %1 to %9 for what goes in.
constexpr const char *kTickerLine = ", ticker line";
constexpr const char *kOwnFont = ", Reluva's";

// The kinds of file a pack's line is written into.
enum class Kind { kNone, kTicker, kNotepad, kRules, kCredits, kDialogs, kOwn };

Kind kindOf(std::string_view file) {
    if (file == kTicker)
        return Kind::kTicker;
    if (file == kNotepad)
        return Kind::kNotepad;
    if (file == kDialogs)
        return Kind::kDialogs;
    if (file == kOwnTextFile)
        return Kind::kOwn;
    for (const char *rules : kRules)
        if (file == rules)
            return Kind::kRules;
    for (const char *credits : kCredits)
        if (file == credits)
            return Kind::kCredits;
    return Kind::kNone;
}

// A font's name in a pack's tables: its drive's, "small" for small:Asmall.
std::string fontName(const Resi &resi, int id) {
    const ResiFont *font = resi.font(uint32_t(id));
    if (!font)
        return {};
    return font->animation.substr(0, font->animation.find(':'));
}

std::string utf8(std::string_view cp1252) {
    return text::windows1252ToUtf8(cp1252);
}

// A translation as the game draws it, a byte a letter: a tab is a space.
// In a text file's line or a label a line end would be another line, so
// it's a space there too; a label's | still breaks it.
std::string shown(std::string_view translation, text::CodePage codePage) {
    std::string flat(translation);
    std::replace_if(flat.begin(), flat.end(), [](char c) { return c == '\n' || c == '\r' || c == '\t'; }, ' ');
    return text::toCodePage(flat, codePage);
}

std::string lineKey(size_t n) {
    return "line " + std::to_string(n);
}

std::string dialogKey(int32_t dialog, size_t control) {
    return "dialog " + std::to_string(dialog) + " / control " + std::to_string(control);
}

// A text file's lines, each without its line end, with where it starts and ends.
struct Line {
    size_t start;
    size_t end;
};

std::vector<Line> linesOf(std::string_view data) {
    std::vector<Line> out;
    size_t at = 0;
    while (at < data.size()) {
        size_t end = data.find('\n', at);
        const size_t next = end == std::string_view::npos ? data.size() : end + 1;
        if (end == std::string_view::npos)
            end = data.size();
        if (end > at && data[end - 1] == '\r')
            --end;
        out.push_back({at, end});
        at = next;
    }
    return out;
}

std::string_view lineText(std::string_view data, const Line &line) {
    return data.substr(line.start, line.end - line.start);
}

// Whether a text file's line is one the game shows: the notepad's "//"
// lines are its notes to itself, and a blank line is nothing.
bool shownLine(Kind kind, std::string_view line) {
    if (line.empty())
        return false;
    return kind != Kind::kNotepad || line.rfind("//", 0) != 0;
}

int fontOf(Kind kind) {
    switch (kind) {
    case Kind::kTicker:
        return kTickerFont;
    case Kind::kNotepad:
        return kNotepadFont;
    case Kind::kRules:
        return kRulesFont;
    default:
        return kCreditsFont;
    }
}

bool isTextControl(const ResiControl &c) {
    return (c.type == ResiControl::kText || c.type == ResiControl::kTextButton) && !c.text.empty();
}

Error readResi(const Archive &files, Resi &out) {
    std::vector<uint8_t> bytes;
    if (Error e = files.read(kDialogs, bytes))
        return e;
    return parseResi(bytes, out);
}

// The game's files read by their names alone, as GameData finds them.
class GameFiles : public Archive {
public:
    explicit GameFiles(std::shared_ptr<const GameData> data) : _data(std::move(data)) {}

    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, path] : _data->files())
            out.push_back(name);
        if (!_data->find(kOwnTextFile))
            out.push_back(kOwnTextFile);
        return out;
    }
    bool has(std::string_view name) const override {
        return _data->find(name) || normalizeArchiveName(name) == kOwnTextFile;
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        if (const stdfs::path *path = _data->find(normalizeArchiveName(name))) {
            std::ifstream in(*path, std::ios::binary);
            if (!in)
                return Error::fail(path->string() + " can't be read");
            out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            return Error::success();
        }
        if (normalizeArchiveName(name) == kOwnTextFile) {
            const std::string own = ownTextFile();
            out.assign(own.begin(), own.end());
            return Error::success();
        }
        return Error::fail("No " + std::string(name) + " in the game's files");
    }
    std::string describe() const override { return "the game's files"; }

private:
    std::shared_ptr<const GameData> _data;
};

// The files a translation can change: those with its text, and the fonts'.
std::vector<std::string> changeable(const Archive &files) {
    std::set<std::string> out = {kTicker, kNotepad, kDialogs, kOwnTextFile};
    out.insert(std::begin(kRules), std::end(kRules));
    out.insert(std::begin(kCredits), std::end(kCredits));
    Resi resi;
    if (!readResi(files, resi))
        for (const ResiFont &font : resi.fonts) {
            const std::string drive = fs::toLower(font.animation.substr(0, font.animation.find(':')));
            out.insert(drive + ".res");
            out.insert(drive + ".a");
        }
    return {out.begin(), out.end()};
}

// What fills a %n of a line of Reluva's own at its longest: `shape`, each
// # in it the widest of the letters `from`, or of any the font has.
struct FillIn {
    std::string_view shape;
    std::string_view from;
};

// A name as it's typed: the boxes for it in dialogInfo.res (Host Game's,
// Join Game's, a suspect's set-up's) take 32 letters, their maxLength.
constexpr FillIn kName{"################################", ""};
// A game's name from a Reluva host: a name, or "%1 Game" with one in it.
constexpr FillIn kGameName{"#####################################", ""};
// What the system says went wrong, of no known length: measured as it's written.
constexpr FillIn kAsWritten{"%1", ""};

// Where a line of Reluva's own is drawn: the controls, by their place in
// the dialog, that FrontEnd puts it in. A computer player's level and
// "Human" are drawn in the seats' "is|%1".
struct OwnPlace {
    std::string_view english;
    int32_t dialog;
    std::vector<size_t> controls;
    std::vector<FillIn> args;
    bool inSeat = false;
};

const std::vector<OwnPlace> &ownPlaces() {
    static_assert(netplay::kDefaultPort == 23398);
    static const std::vector<OwnPlace> kPlaces = [] {
        // The seats of the players' picker (dialog 17) and of the network's (13).
        const std::vector<size_t> picker = {23, 24, 25, 26, 27, 28};
        const std::vector<size_t> lobby = {22, 23, 24, 25, 26, 27};
        // The network's lobby's three lines of chat.
        const std::vector<size_t> chat = {37, 38, 39};
        // Host Game's label over its name's box, which Join Game by address also shows.
        const std::vector<size_t> label = {4};
        return std::vector<OwnPlace>{
            {"Novice CPU", 17, picker, {}, true},
            {"Novice CPU", 13, lobby, {}, true},
            {"Normal CPU", 17, picker, {}, true},
            {"Normal CPU", 13, lobby, {}, true},
            {"Expert CPU", 17, picker, {}, true},
            {"Expert CPU", 13, lobby, {}, true},
            {"Human", 17, picker, {}, true},
            {"is|%1", 17, picker, {kName}},
            {"is|%1", 13, lobby, {kName}},
            // An empty slot's name in Load Game (dialog 3) and in the game's Save Game (36).
            {"Game %1", 3, {2, 3, 4, 5, 6, 7, 8, 9}, {{"#", "12345678"}}},
            {"Game %1", 36, {4, 6, 8, 10, 12, 14, 16, 18}, {{"#", "12345678"}}},
            {"Internet|by address", 9, {2}, {}},
            {"Join Game", 11, {1}, {}},
            {"Please Enter the Address of the Host", 11, label, {}},
            {"No such address. Please Enter the Address of the Host", 11, label, {}},
            {"Cannot host: %1", 11, label, {kAsWritten}},
            {"Cannot connect: %1", 11, label, {kAsWritten}},
            {"%1 Game", 11, {12}, {kName}},
            // Join Game's games: how many play, of the most that may (2 to 6).
            {"%1: %2/%3", 12, {6, 7, 8, 9, 10}, {kGameName, {"#", "123456"}, {"#", "23456"}}},
            {"%1: %2/%3 playing", 12, {6, 7, 8, 9, 10}, {kGameName, {"#", "123456"}, {"#", "23456"}}},
            {"Hosting on port %1.", 13, chat, {{"23398", ""}}},
            {"Connecting to %1 ...", 13, chat, {{"###.###.###.###:#####", "0123456789"}}},
            {"Variant: No Die Roll.", 13, chat, {}},
            {"Variant: Classic.", 13, chat, {}},
            {"%1 has joined.", 13, chat, {kName}},
            {"%1 has joined, with other files.", 13, chat, {kName}},
            {"A player has left.", 13, chat, {}},
            {"The host plays other files.", 13, chat, {}},
            {"The Game Session|Has Been Lost", 27, {1}, {}},
            {"No game answered at|that address", 27, {1}, {}},
            {"The game has already begun.", 27, {1}, {}},
            {"The game is full.", 27, {1}, {}},
            {"The host plays only with|the same files as its own.", 27, {1}, {}},
        };
    }();
    return kPlaces;
}

// A %n's fill-in at its longest in `font`.
std::string longest(const BitmapFont &font, const FillIn &fill) {
    std::string from(fill.from);
    if (from.empty())
        for (int c = 0x21; c <= 0xff; ++c)
            from.push_back(char(c));
    char widest = 0;
    int most = -1;
    for (const char c : from)
        if (const int width = font.width(std::string(1, c)); width > most) {
            most = width;
            widest = c;
        }
    std::string out(fill.shape);
    std::replace(out.begin(), out.end(), '#', widest);
    return out;
}

// Where a translated line is measured against: the box it's drawn in.
struct Room {
    int width = 0;  // pixels; 0: not known
    int height = 0; // lines; 0: not known
};

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {
            "the player's name, saves, the notes, the network's names and chat: the pack's letters, in its code page; names and chat go to other players as those bytes, read in their own code page"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        Resi resi;
        const bool haveResi = !readResi(files, resi);
        for (const std::string &file : files.list()) {
            const std::string name = normalizeArchiveName(file);
            const Kind kind = kindOf(name);
            if (kind == Kind::kNone)
                continue;
            std::vector<uint8_t> bytes;
            if (files.read(file, bytes))
                continue;
            const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            if (kind == Kind::kDialogs) {
                for (const ResiDialog &dialog : resi.dialogs)
                    for (size_t c = 0; c < dialog.controls.size(); ++c)
                        if (isTextControl(dialog.controls[c]))
                            out.push_back({{name, dialogKey(dialog.id, c), ""},
                                           utf8(dialog.controls[c].text),
                                           fontName(resi, dialog.controls[c].font)});
                continue;
            }
            if (kind == Kind::kOwn) {
                for (const OwnText &own : ownText())
                    out.push_back({{name, utf8(own.english), ""},
                                   utf8(own.english),
                                   haveResi ? fontName(resi, own.font) + kOwnFont : std::string()});
                continue;
            }
            const std::vector<Line> lines = linesOf(data);
            for (size_t i = 0; i < lines.size(); ++i) {
                const std::string_view line = lineText(data, lines[i]);
                if (shownLine(kind, line))
                    out.push_back({{name, lineKey(i + 1), ""},
                                   utf8(line),
                                   haveResi ? fontName(resi, fontOf(kind)) + (kind == Kind::kTicker ? kTickerLine : "")
                                            : std::string()});
            }
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        switch (kindOf(file)) {
        case Kind::kTicker:
            return "ticker.tsv";
        case Kind::kNotepad:
            return "notepad.tsv";
        case Kind::kRules:
            return "how-to-play.tsv";
        case Kind::kCredits:
            return "credits.tsv";
        case Kind::kDialogs:
            return "dialogs.tsv";
        case Kind::kOwn:
            return "reluva.tsv";
        default:
            return "other.tsv";
        }
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        const std::string name(file);
        const Kind kind = kindOf(name);
        size_t count = 0;
        if (kind == Kind::kDialogs) {
            Resi resi;
            if (Error e = parseResi(bytes, resi))
                return e;
            std::map<std::pair<int32_t, size_t>, std::string> texts;
            for (const ResiDialog &dialog : resi.dialogs)
                for (size_t c = 0; c < dialog.controls.size(); ++c) {
                    const auto found = applied.find({name, dialogKey(dialog.id, c), ""});
                    if (found != applied.end() && isTextControl(dialog.controls[c])) {
                        texts[{dialog.id, c}] = shown(found->second, codePage());
                        ++count;
                    }
                }
            if (Error e = writeResiTexts(bytes, texts, out))
                return e;
        } else if (kind == Kind::kOwn) {
            // Each line its English, then after a tab what's shown in its place.
            std::string own;
            for (const OwnText &line : ownText()) {
                own += line.english;
                const auto found = applied.find({name, utf8(line.english), ""});
                if (found != applied.end()) {
                    own += "\t" + shown(found->second, codePage());
                    ++count;
                }
                own += "\r\n";
            }
            out.assign(own.begin(), own.end());
        } else {
            const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            const std::vector<Line> lines = linesOf(data);
            std::string written;
            size_t at = 0;
            for (size_t i = 0; i < lines.size(); ++i) {
                const auto found = applied.find({name, lineKey(i + 1), ""});
                if (found == applied.end() || !shownLine(kind, lineText(data, lines[i])))
                    continue;
                written += data.substr(at, lines[i].start - at);
                written += shown(found->second, codePage());
                at = lines[i].end;
                ++count;
            }
            written += data.substr(at);
            out.assign(written.begin(), written.end());
        }
        if (filled)
            *filled = count;
        return Error::success();
    }

    // The butler's: none of their words are on file, so a pack's are those of someone who listened (T18).
    std::vector<SubtitleLine> subtitles(const Archive &files) const override {
        std::vector<SubtitleLine> out;
        for (const ButlerLine &said : butlerLines()) {
            std::vector<uint8_t> bytes;
            audio::Sound sound;
            if (files.read(said.file, bytes) || audio::decodeSound(bytes, sound))
                continue; // nor does the game play it
            playAsClueExe(sound);
            SubtitleLine line;
            line.sound = subtitleSoundName(said.file);
            line.speaker = "Butler";
            line.length = sound.rate > 0 ? uint32_t(sound.frames() * 1000 / size_t(sound.rate)) : 0;
            line.shownByGame = said.onTicker;
            out.push_back(std::move(line));
        }
        return out;
    }
    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        std::vector<std::string> out;
        for (const std::string &file : changeable(game)) {
            const Kind kind = kindOf(file);
            if (kind == Kind::kNone && pack.has(file) && game.has(file))
                out.push_back(file);
        }
        return out;
    }

    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        Resi resi;
        if (Error e = readResi(files, resi))
            return e;
        GameData data;
        if (Error e = data.open(std::shared_ptr<const Archive>(&files, [](const Archive *) {}), Language::kUS))
            return e;
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        for (const ResiFont &font : resi.fonts) {
            const std::string name = fontName(resi, int(font.id));
            const FontLetters letters = fontLetters(data, font, lettering(font, nullptr));
            if (!letters.letters)
                return Error::fail("The font " + name + " can't be read: " + data.lastError());
            const auto has = translationFontLetters(*this, letters.letters, made);
            out.emplace(name + kTickerLine, has);
            out.emplace(name, [has](uint32_t c) { return c == '|' || has(c); });
            out.emplace(name + kOwnFont, [has](uint32_t c) { return c == '|' || c == '%' || has(c); });
        }
        return Error::success();
    }

    Error bitmapFonts(const Archive &files, TranslationBitmapFonts &out) const override {
        out.clear();
        Resi resi;
        if (Error e = readResi(files, resi))
            return e;
        GameData data;
        if (Error e = data.open(std::shared_ptr<const Archive>(&files, [](const Archive *) {}), Language::kUS))
            return e;
        for (const ResiFont &font : resi.fonts) {
            const std::string name = fontName(resi, int(font.id));
            FontLetters letters = fontLetters(data, font, lettering(font, nullptr));
            if (!letters.letters)
                return Error::fail("The font " + name + " can't be read: " + data.lastError());
            out.emplace(name, TranslationBitmapFont{std::move(letters.letters), std::move(letters.colours)});
        }
        return Error::success();
    }

    // What `font` needs to be read for the pack's text, `made` its font.ttf.
    FontLettering lettering(const ResiFont &font, std::shared_ptr<ttf::Font> made) const {
        return {codePage(), fontCodePage(fontFile(font)), std::move(made)};
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        Resi resi;
        GameData data;
        if (readResi(files, resi) ||
            data.open(std::shared_ptr<const Archive>(&files, [](const Archive *) {}), Language::kUS))
            return out;
        std::shared_ptr<ttf::Font> made;
        (void)lettersFont(*this, made); // unreadable, it's measured without: the check says so
        const Fonts fonts(data, resi, TranslationLettering{copy()}, made);
        const ResiFont *tickerFont = resi.font(kTickerFont);
        std::unique_ptr<BitmapFont> ticker =
            tickerFont ? std::make_unique<BitmapFont>(data, *tickerFont, true, fonts.lettering(*tickerFont)) : nullptr;
        // The notepad's rows hold what the game's widest card or heading is.
        int notepadRoom = 0;
        const BitmapFont *notepad = fonts.get(kNotepadFont);
        for (const TranslatableText &line : text)
            if (notepad && kindOf(line.key.file) == Kind::kNotepad)
                notepadRoom =
                    std::max(notepadRoom, notepad->width(text::toCodePage(line.english, text::CodePage::kWindows1252)));
        for (const TranslatableText &line : text) {
            const auto found = applied.find(line.key);
            if (found == applied.end())
                continue;
            const std::string written = shown(found->second, codePage());
            const std::string english = text::toCodePage(line.english, text::CodePage::kWindows1252);
            switch (kindOf(line.key.file)) {
            case Kind::kTicker: {
                // Two of the game's own sentences are a little over.
                const int room = ticker ? std::max(kTickerRight - kTickerLeft, ticker->width(english)) : 0;
                if (ticker && ticker->width(written) > room)
                    out.push_back({line.key, pixels(ticker->width(written), room)});
                break;
            }
            case Kind::kNotepad:
                if (notepad && notepad->width(written) > notepadRoom)
                    out.push_back({line.key, pixels(notepad->width(written), notepadRoom)});
                break;
            case Kind::kDialogs:
                if (written.size() > kResiTextBytes) {
                    out.push_back({line.key, std::to_string(written.size()) + " bytes, a label holds " +
                                                 std::to_string(kResiTextBytes)});
                    break;
                }
                if (const auto detail = tooLongInDialog(data, fonts, resi, line.key.key, english, written))
                    out.push_back({line.key, *detail});
                break;
            case Kind::kRules:
            case Kind::kCredits:
                if (const auto detail =
                        tooWideInBoxes(data, fonts, resi, kindOf(line.key.file) == Kind::kRules, english, written))
                    out.push_back({line.key, *detail});
                break;
            case Kind::kOwn: {
                const auto seat = applied.find({line.key.file, "is|%1", ""});
                const std::string seatLine = seat == applied.end() ? "is|%1" : shown(seat->second, codePage());
                if (const auto detail = ownTooLong(data, fonts, resi, line.english, english, written, seatLine))
                    out.push_back({line.key, *detail});
                break;
            }
            default:
                break;
            }
        }
        return out;
    }

private:
    static std::string pixels(int width, int room) {
        return std::to_string(width) + " pixels wide, the line holds " + std::to_string(room);
    }

    // A label too long for its box, and for the English, which some of the
    // game's own are a little over ("Please wait for the Host|to start this
    // game"): its widest line, or its lines wrapped where its box wraps them.
    static std::optional<std::string> tooLongInDialog(const GameData &data, const Fonts &fonts, const Resi &resi,
                                                      const std::string &key, const std::string &english,
                                                      const std::string &written) {
        int32_t dialogId = 0;
        size_t index = 0;
        if (std::sscanf(key.c_str(), "dialog %d / control %zu", &dialogId, &index) != 2)
            return std::nullopt;
        const ResiDialog *dialog = resi.dialog(dialogId);
        if (!dialog || index >= dialog->controls.size())
            return std::nullopt;
        const ResiControl &control = dialog->controls[index];
        const BitmapFont *font = fonts.get(control.font);
        if (!font)
            return std::nullopt;
        DialogView view(data, fonts, *dialog);
        const UiRect box = view.rectOf(control);
        const auto measure = [&](const std::string &text, int &width, int &lines) {
            const std::vector<std::string> wrapped =
                control.type == ResiControl::kText ? view.wrap(control, text) : splitLines(text);
            width = 0;
            for (const std::string &l : wrapped)
                width = std::max(width, font->width(l));
            lines = int(wrapped.size());
        };
        int englishWidth = 0;
        int englishLines = 0;
        int width = 0;
        int lines = 0;
        measure(english, englishWidth, englishLines);
        measure(written, width, lines);
        const int plate = plateUnder(view, *dialog, control, box);
        const int room = plate > 0   ? plate
                         : box.w > 0 ? box.w
                                     : roomRightOf(view, *dialog, control, box, font->lineHeight() * lines);
        const int roomWidth = std::max(room, englishWidth);
        if (room > 0 && width > roomWidth)
            return std::to_string(width) + " pixels wide, the " + (plate > 0 ? "plate it's drawn on" : "box") +
                   " holds " + std::to_string(roomWidth);
        const bool scrolls = std::any_of(dialog->controls.begin(), dialog->controls.end(),
                                         [](const ResiControl &k) { return k.type == ResiControl::kScrollKnob; });
        if (control.type != ResiControl::kText || scrolls)
            return std::nullopt;
        const int height = box.h > 0 ? box.h : roomBelow(view, *dialog, control, box);
        const int roomLines = std::max(height / std::max(1, font->lineHeight()), englishLines);
        if (height > 0 && lines > roomLines)
            return std::to_string(lines) + " lines, the " + (box.h > 0 ? "box" : "room above the label below") +
                   " holds " + std::to_string(roomLines);
        return std::nullopt;
    }

    // A title across the screen under a picture is drawn centred on the
    // plate the background has under it, as wide as the picture: the
    // menus' titles under the logo, 201 pixels from 219, where dialogs 9
    // and 11 give their own titles boxes (seen in T70's shot of dialog
    // 10). 0 for none.
    static int plateUnder(const DialogView &view, const ResiDialog &dialog, const ResiControl &label,
                          const UiRect &at) {
        if (label.type != ResiControl::kText || label.left != 0 || label.right != -1 || label.centreX == 0)
            return 0;
        int bottom = -1;
        int width = 0;
        for (const ResiControl &other : dialog.controls) {
            const UiRect r = other.type == ResiControl::kImage ? view.rectOf(other) : UiRect{};
            if (r.w > 0 && r.h > 0 && r.y + r.h <= at.y && r.y + r.h > bottom) {
                bottom = r.y + r.h;
                width = r.w;
            }
        }
        return width;
    }

    // A label with no bottom is drawn whole, row under row: the picker's
    // names, two rows, run into the seats' labels under them (seen in
    // T70's shots). Its room ends at the first label below it across its
    // columns shown with it (two hidden at first are each other's
    // alternatives), 0 for none. A row that reaches a button's picture
    // is left: in the shots the rows' ink ends above the pictures' own.
    static int roomBelow(const DialogView &view, const ResiDialog &dialog, const ResiControl &label, const UiRect &at) {
        int bottom = 0;
        for (const ResiControl &other : dialog.controls) {
            if (&other == &label || other.type != ResiControl::kText || (other.group != 0 && label.group != 0))
                continue;
            const UiRect r = view.rectOf(other);
            if (r.y > at.y && r.x < at.x + at.w && r.x + std::max(r.w, 1) > at.x && (bottom == 0 || r.y < bottom))
                bottom = r.y;
        }
        return bottom > 0 ? bottom - at.y : 0;
    }

    // A line of Reluva's own too long for a box it's drawn in, with what
    // fills its %n at its longest, as the game's own labels are held: the
    // first box it's over.
    static std::optional<std::string> ownTooLong(const GameData &data, const Fonts &fonts, const Resi &resi,
                                                 std::string_view key, const std::string &english,
                                                 const std::string &written, const std::string &seatLine) {
        for (const OwnPlace &place : ownPlaces()) {
            const ResiDialog *dialog = place.english == key ? resi.dialog(place.dialog) : nullptr;
            if (!dialog)
                continue;
            for (const size_t c : place.controls) {
                const BitmapFont *font = c < dialog->controls.size() ? fonts.get(dialog->controls[c].font) : nullptr;
                if (!font)
                    continue;
                std::vector<std::string> args;
                for (const FillIn &fill : place.args)
                    args.push_back(longest(*font, fill));
                std::string englishLine = text::withArgs(english, args);
                std::string writtenLine = text::withArgs(written, args);
                if (place.inSeat) {
                    englishLine = text::withArgs("is|%1", {englishLine});
                    writtenLine = text::withArgs(seatLine, {writtenLine});
                }
                if (const auto detail =
                        tooLongInDialog(data, fonts, resi, dialogKey(place.dialog, c), englishLine, writtenLine))
                    return *detail + ", in dialog " + std::to_string(place.dialog) + "'s control " + std::to_string(c);
            }
        }
        return std::nullopt;
    }

    // A label with no box of its own is drawn from its point on, under
    // what lies across its row: "You now have enough players to begin"
    // runs under Start Game. Its room ends at the first button or field
    // there, else at the screen's edge; a centred one isn't known.
    static int roomRightOf(const DialogView &view, const ResiDialog &dialog, const ResiControl &label, const UiRect &at,
                           int height) {
        if (label.type != ResiControl::kText || label.centreX != 0)
            return 0;
        int right = kScreenW;
        for (const ResiControl &other : dialog.controls) {
            if (other.type != ResiControl::kImageButton && other.type != ResiControl::kTextButton &&
                other.type != ResiControl::kEdit && other.type != ResiControl::kSlider)
                continue;
            const UiRect r = view.rectOf(other);
            if (r.w > 0 && r.h > 0 && r.x > at.x && r.y < at.y + height && r.y + r.h > at.y)
                right = std::min(right, r.x);
        }
        return right - at.x;
    }

    // How to Play's topics (the front end's and the game menu's) and the
    // credits wrap at spaces and scroll, and are never cut: only a row left
    // wider than its box, a word too long, runs past its edge.
    static std::optional<std::string> tooWideInBoxes(const GameData &data, const Fonts &fonts, const Resi &resi,
                                                     bool rules, const std::string &english,
                                                     const std::string &written) {
        struct Box {
            int dialog;
            int control;
        };
        static constexpr Box kRulesBoxes[] = {{5, 11}, {39, 3}};
        static constexpr Box kCreditsBox[] = {{14, 3}};
        const auto boxes = rules ? std::span<const Box>(kRulesBoxes) : std::span<const Box>(kCreditsBox);
        for (const Box &at : boxes) {
            const ResiDialog *dialog = resi.dialog(at.dialog);
            const ResiControl *control = dialog ? dialog->control(at.control) : nullptr;
            const BitmapFont *font = control ? fonts.get(control->font) : nullptr;
            if (!font)
                continue;
            const DialogView view(data, fonts, *dialog);
            const auto widest = [&](const std::string &text) {
                int width = 0;
                for (const std::string &row : view.wrap(*control, text))
                    width = std::max(width, font->width(row));
                return width;
            };
            const int room = std::max(view.rectOf(*control).w, widest(english));
            if (const int width = widest(written); room > 0 && width > room)
                return "a row " + std::to_string(width) + " pixels wide, past its box's " + std::to_string(room) +
                       " in dialog " + std::to_string(at.dialog);
        }
        return std::nullopt;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

std::unique_ptr<Archive> gameFiles(std::shared_ptr<const GameData> data) {
    return std::make_unique<GameFiles>(std::move(data));
}

Error releaseFiles(const stdfs::path &gameDir, Language language, const std::vector<stdfs::path> &over,
                   std::unique_ptr<Archive> &out) {
    std::vector<ContentFolderLayer> layers;
    for (const stdfs::path &folder : over) {
        std::error_code ec;
        if (!stdfs::is_directory(folder, ec))
            return Error::fail("No folder " + folder.string());
        layers.push_back({folder, {}});
    }
    auto data = std::make_shared<GameData>();
    if (Error e = data->open(gameDir, language, layers))
        return e;
    out = gameFiles(std::move(data));
    return Error::success();
}

Error translateFiles(const GameData &data, const ContentSession *session, const stdfs::path &packFolder,
                     const stdfs::path &folder, std::vector<ContentFolderLayer> &layers, std::vector<std::string> *log,
                     TranslationLettering *lettering) {
    const std::shared_ptr<const GameData> shared(&data, [](const GameData *) {});
    std::unique_ptr<Archive> files = gameFiles(shared);
    if (session) {
        if (Error e = applyTranslation(translationAdapter(), *session, files, log, lettering))
            return e;
    } else if (!packFolder.empty()) {
        if (Error e = applyTranslationFolder(translationAdapter(), packFolder, packFolder.filename().string(), files,
                                             log, lettering))
            return e;
    } else {
        return Error::success();
    }
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    const std::unique_ptr<Archive> game = gameFiles(shared);
    bool any = false;
    for (const std::string &name : changeable(*game)) {
        std::vector<uint8_t> translated;
        std::vector<uint8_t> original;
        if (files->read(name, translated))
            continue;
        if (!game->read(name, original) && original == translated)
            continue;
        std::ofstream file(folder / name, std::ios::binary);
        file.write(reinterpret_cast<const char *>(translated.data()), std::streamsize(translated.size()));
        if (!file)
            return Error::fail("Can't write " + (folder / name).string());
        any = true;
    }
    if (any)
        layers.push_back({folder, {}});
    return Error::success();
}

} // namespace reluva::clue
