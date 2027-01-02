// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/translation.h"

#include "common/stream.h"
#include "common/text.h"
#include "engines/phoenixvr/game/folder.h"
#include "engines/phoenixvr/game/messages.h"
#include "engines/phoenixvr/game/panels.h"
#include "engines/phoenixvr/render/colour.h"
#include "graphics/bitmap_letters.h"
#include "graphics/text_letters.h"
#include "image/image.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <system_error>
#include <utility>

namespace reluva::phoenixvr {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *kItemsFile = "data/en/items.txt";
constexpr const char *kQuestionsFile = "data/en/winmsgs.txt";
// The game's folder's, read as the main menu's level (empty in the release).
constexpr const char *kTopMessagesFile = "data/en/msgs.txt";
constexpr const char *kFontFile = "data/courier8_14.tga";
// What the text is drawn into, read to measure it.
constexpr const char *kFrameFile = "data/animframe/frame0010transpsmall.tga";
constexpr const char *kBoxFile = "data/window1.tga";
constexpr const char *kFontName = "Courier8_14";
constexpr int kLevels = 5;

// The font's cells (messages.md): 8 x 14, from '!', 4 across.
constexpr int kCellWidth = 8;
constexpr int kCellHeight = 14;
constexpr int kFirst = 33;
// 0x7F to 0x9F are one box in the release's font, the cells of no letter.
constexpr int kBoxFirst = 0x7f;
constexpr int kBoxLast = 0x9f;

// Where each is drawn (messages.cpp, panels.cpp): the frame's text from
// (24, 42), the boxes' questions from (50, 40), the thing in the hand in a
// label 400 x 60 from its top left.
constexpr int kFrameLeft = 24;
constexpr int kFrameTop = 42;
constexpr int kBoxLeft = 50;
constexpr int kBoxTop = 40;
constexpr int kLabelWidth = 400;
constexpr int kLabelHeight = 60;
// A box is drawn by its middle at the screen's, and its OK and Cancel over
// it (0x42bc00), by their middles at y 267 (0x42b680), pictures 27 high: a
// row from their top down is hidden by them, but for a cell's bottom row,
// which is blank in the font.
constexpr int kScreenWidth = 640;
constexpr int kScreenHeight = 480;
constexpr int kBoxButtonsTop = 267 - 13;

enum class Kind { kNone, kItems, kQuestions, kMessages, kTips };

std::string levelMessagesFile(int level) {
    return "level" + std::to_string(level) + "/data/en/msgs.txt";
}

Kind kindOf(std::string_view file) {
    if (file == kItemsFile)
        return Kind::kItems;
    if (file == kQuestionsFile)
        return Kind::kQuestions;
    if (file == kTipsFile)
        return Kind::kTips;
    if (file == kTopMessagesFile)
        return Kind::kMessages;
    for (int level = 1; level <= kLevels; level++)
        if (file == levelMessagesFile(level))
            return Kind::kMessages;
    return Kind::kNone;
}

// A line of a list as the game splits them (parseTextList): its bytes, and
// what ends it, kept to write the file back.
struct RawLine {
    std::string text;
    std::string end;
};

std::vector<RawLine> rawLines(std::string_view data) {
    std::vector<RawLine> out;
    size_t at = 0;
    while (at < data.size()) {
        RawLine line;
        while (at < data.size()) {
            const char c = data[at++];
            if (c == '\r') {
                // The game takes the byte after a CR as its LF, whatever it is.
                line.end = c;
                if (at < data.size())
                    line.end += data[at++];
                break;
            }
            if (c == '\n') {
                line.end = c;
                break;
            }
            line.text += c;
        }
        out.push_back(std::move(line));
    }
    return out;
}

// Whether the game makes an entry of a line, as parseTextList: not one of '&'s alone, nor a comment.
bool isEntry(std::string_view line) {
    if (line.empty())
        return true;
    const size_t first = line.find_first_not_of('&');
    return first != std::string_view::npos && line.compare(first, 2, "//") != 0;
}

// Where a line's shown text is: a message's first part, as strtok gives it
// (parseMessages), a list's whole line.
std::pair<size_t, size_t> textSpan(std::string_view line, Kind kind) {
    if (kind != Kind::kMessages)
        return {0, line.size()};
    const size_t start = line.find_first_not_of('&');
    if (start == std::string_view::npos)
        return {line.size(), line.size()};
    const size_t end = line.find('&', start);
    return {start, end == std::string_view::npos ? line.size() : end};
}

std::string entryKey(Kind kind, size_t n) {
    switch (kind) {
    case Kind::kItems:
        return "item " + std::to_string(n);
    case Kind::kQuestions:
        return "question " + std::to_string(n);
    default:
        return "message " + std::to_string(n);
    }
}

// What a line shows, in the game's code page: no line's end, nor a tab or
// NUL; a message's '&' would end its text there, so it is shown as '+'. A
// line the game would read as a comment, or as none, starts with a space.
std::string shown(std::string_view utf8, text::CodePage codePage, Kind kind) {
    std::string s = text::toCodePage(utf8, codePage);
    for (char &c : s) {
        if (c == '\r' || c == '\n' || c == '\t' || c == '\0')
            c = ' ';
        if (c == '&' && kind == Kind::kMessages)
            c = '+';
    }
    if (!s.empty() && !isEntry(s))
        s.insert(s.begin(), ' ');
    return s;
}

std::string linesFile(const std::vector<std::string> &lines) {
    std::string out;
    for (const std::string &line : lines)
        out += line + "\r\n";
    return out;
}

std::vector<std::string> tipLines(std::string_view data) {
    std::vector<std::string> out;
    for (std::string line : text::split(data, '\n')) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t tab = line.find('\t');
        if (tab != std::string::npos)
            line.resize(tab);
        if (!line.empty())
            out.push_back(line);
    }
    return out;
}

// The font's cells as glyphs, by byte: each pixel its grey, which is its
// alpha too; the release's box for no letter left out.
struct FontCells {
    image::Image picture;
    std::shared_ptr<std::map<uint8_t, BitmapGlyph>> own = std::make_shared<std::map<uint8_t, BitmapGlyph>>();
};

int cells(const image::Image &picture) {
    return (picture.w / kCellWidth) * (picture.h / kCellHeight);
}

Error readFont(const std::vector<uint8_t> &bytes, FontCells &out) {
    if (Error e = decodePicture(bytes, out.picture, ColourDepth::kTrue))
        return e;
    const int columns = out.picture.w / kCellWidth;
    if (columns <= 0 || cells(out.picture) < 255 - kFirst + 1)
        return Error::fail("not a font of 8 x 14 cells from ! to 255");
    // A space has no cell: the game moves on a cell's width (0x4057e0).
    out.own->emplace(uint8_t(' '),
                     BitmapGlyph{kCellWidth, kCellHeight, std::vector<uint8_t>(size_t(kCellWidth) * kCellHeight)});
    for (int c = kFirst; c <= 255; c++) {
        if (c >= kBoxFirst && c <= kBoxLast)
            continue;
        const int cell = c - kFirst;
        BitmapGlyph glyph{kCellWidth, kCellHeight, std::vector<uint8_t>(size_t(kCellWidth) * kCellHeight)};
        for (int y = 0; y < kCellHeight; y++)
            for (int x = 0; x < kCellWidth; x++)
                glyph.pixels[size_t(y) * kCellWidth + size_t(x)] =
                    out.picture.pixel(cell % columns * kCellWidth + x, cell / columns * kCellHeight + y)[2];
        out.own->emplace(uint8_t(c), std::move(glyph));
    }
    return Error::success();
}

// The font's letters, read as `lettering` says its file's bytes are.
std::shared_ptr<BitmapLetters> fontLetters(const FontCells &font, const FontLettering &lettering) {
    return std::make_shared<BitmapLetters>(lettering.glyphs([own = font.own](uint8_t byte) -> const BitmapGlyph * {
        const auto it = own->find(byte);
        return it == own->end() ? nullptr : &it->second;
    }));
}

// The font with each byte past ASCII the pack's code page's letter, as its
// own, built or made (TextLetters); a byte with none gets the release's box,
// since its cell is another code page's letter (a Czech ł would show as ³).
image::Image writeFont(const FontCells &font, const TextLetters &letters) {
    image::Image picture = font.picture;
    const int columns = picture.w / kCellWidth;
    const int boxCell = kBoxFirst - kFirst;
    for (int c = 0x80; c <= 255; c++) {
        const BitmapGlyph *glyph = letters.glyph(uint8_t(c));
        const int cell = c - kFirst;
        const int left = cell % columns * kCellWidth;
        const int top = cell / columns * kCellHeight;
        if (!glyph) {
            for (int y = 0; y < kCellHeight; y++)
                for (int x = 0; x < kCellWidth; x++)
                    std::copy_n(
                        font.picture.pixel(boxCell % columns * kCellWidth + x, boxCell / columns * kCellHeight + y), 4,
                        picture.pixel(left + x, top + y));
            continue;
        }
        // A made letter narrower or wider than a cell sits in its middle.
        const int offset = (kCellWidth - glyph->width) / 2;
        for (int y = 0; y < kCellHeight; y++)
            for (int x = 0; x < kCellWidth; x++) {
                const int gx = x - offset;
                const uint8_t v = gx >= 0 && gx < glyph->width && y < glyph->height
                                      ? glyph->pixels[size_t(y) * size_t(glyph->width) + size_t(gx)]
                                      : 0;
                std::fill_n(picture.pixel(left + x, top + y), 4, v);
            }
    }
    return picture;
}

// The lines a text takes from `top`, in a picture `width` wide from `left`, as the game wraps it.
int linesTaken(const Font &font, std::string_view text, int width, int left, int top) {
    image::Image page{width, kCellHeight * 64, std::vector<uint8_t>(size_t(width) * kCellHeight * 64 * 4)};
    return drawText(page, font, text, 0xffffff, left, top) - top / kCellHeight;
}

// Each list, the font, the pictures text is drawn into, and the tips, as the game's folder has them.
class TextView : public Archive {
public:
    explicit TextView(Folder files) : _files(std::move(files)) {
        std::vector<std::string> names = {kItemsFile, kQuestionsFile, kTopMessagesFile};
        for (int level = 1; level <= kLevels; level++)
            names.push_back(levelMessagesFile(level));
        names.insert(names.end(), {kFontFile, kFrameFile, kBoxFile});
        for (const std::string &name : names)
            if (_files.find(name))
                _names.push_back(name);
        _tips = linesFile(Panels::tipTexts());
    }

    std::vector<std::string> list() const override {
        std::vector<std::string> out = _names;
        out.emplace_back(kTipsFile);
        return out;
    }
    bool has(std::string_view name) const override {
        const std::string n = normalizeArchiveName(name);
        return n == kTipsFile || std::find(_names.begin(), _names.end(), n) != _names.end();
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const std::string n = normalizeArchiveName(name);
        if (n == kTipsFile) {
            out.assign(_tips.begin(), _tips.end());
            return Error::success();
        }
        if (std::find(_names.begin(), _names.end(), n) == _names.end())
            return Error::fail("No " + std::string(name) + " in the game's text");
        const auto file = _files.find(n);
        if (!file || !readFile(*file, out))
            return Error::fail("Can't read " + std::string(name));
        return Error::success();
    }
    std::string describe() const override { return "the game's text"; }

private:
    Folder _files;
    std::vector<std::string> _names; // normalized, those the game has
    std::string _tips;
};

class Adapter : public TranslationAdapter {
public:
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        for (const std::string &file : files.list()) {
            const std::string name = normalizeArchiveName(file);
            const Kind kind = kindOf(name);
            if (kind == Kind::kNone)
                continue;
            std::vector<uint8_t> bytes;
            if (files.read(file, bytes))
                continue;
            const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            if (kind == Kind::kTips) {
                for (const std::string &line : tipLines(data))
                    out.push_back({{name, line, ""}, line, kFontName});
                continue;
            }
            size_t n = 0;
            for (const RawLine &line : rawLines(data)) {
                if (!isEntry(line.text))
                    continue;
                ++n;
                const auto [start, end] = textSpan(line.text, kind);
                const std::string shownText = line.text.substr(start, end - start);
                // A line of spaces holds a number's place, with nothing to translate.
                if (shownText.find_first_not_of(' ') != std::string::npos)
                    out.push_back({{name, entryKey(kind, n), ""}, text::windows1252ToUtf8(shownText), kFontName});
            }
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        switch (kindOf(file)) {
        case Kind::kItems:
            return "items.tsv";
        case Kind::kQuestions:
            return "questions.tsv";
        case Kind::kTips:
            return "tips.tsv";
        case Kind::kMessages:
            return file == kTopMessagesFile ? "messages.tsv" : std::string(file.substr(0, file.find('/'))) + ".tsv";
        default:
            return "other.tsv";
        }
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        const std::string name(file);
        const Kind kind = kindOf(name);
        const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        size_t count = 0;
        std::string written;
        if (kind == Kind::kTips) {
            // Each tip's English, then after a tab what's shown in its place.
            for (const std::string &line : tipLines(data)) {
                written += line;
                if (const auto found = applied.find({name, line, ""}); found != applied.end()) {
                    written += "\t" + shown(found->second, codePage(), kind);
                    ++count;
                }
                written += "\r\n";
            }
        } else if (kind != Kind::kNone) {
            // Each entry's text in place, what's around it kept: a message's times, the line's end.
            size_t n = 0;
            for (const RawLine &line : rawLines(data)) {
                std::string text = line.text;
                if (isEntry(line.text)) {
                    ++n;
                    const auto [start, end] = textSpan(line.text, kind);
                    const auto found = applied.find({name, entryKey(kind, n), ""});
                    if (found != applied.end() && end > start) {
                        text =
                            line.text.substr(0, start) + shown(found->second, codePage(), kind) + line.text.substr(end);
                        ++count;
                    }
                }
                written += text + line.end;
            }
        } else {
            written = data;
        }
        out.assign(written.begin(), written.end());
        if (filled)
            *filled = count;
        return Error::success();
    }

    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        std::vector<std::string> out;
        for (const std::string &name : pack.list())
            if (normalizeArchiveName(name) == kFontFile && game.has(kFontFile))
                out.emplace_back(kFontFile);
        return out;
    }

    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        std::vector<uint8_t> bytes;
        FontCells font;
        if (Error e = files.read(kFontFile, bytes))
            return e;
        if (Error e = readFont(bytes, font))
            return Error::fail(std::string(kFontFile) + ": " + e.message);
        const FontLettering lettering{codePage(), fontCodePage(kFontFile), made};
        out.emplace(kFontName, translationFontLetters(*this, fontLetters(font, lettering), made));
        return Error::success();
    }

    Error bitmapFonts(const Archive &files, TranslationBitmapFonts &out) const override {
        out.clear();
        std::vector<uint8_t> bytes;
        FontCells font;
        if (Error e = files.read(kFontFile, bytes))
            return e;
        if (Error e = readFont(bytes, font))
            return Error::fail(std::string(kFontFile) + ": " + e.message);
        // A pixel's grey is its alpha too: drawn white, as seen through.
        std::vector<std::array<uint8_t, 4>> colours;
        for (int v = 0; v < 256; v++)
            colours.push_back({uint8_t(v), uint8_t(v), uint8_t(v), uint8_t(v)});
        const FontLettering lettering{codePage(), fontCodePage(kFontFile), nullptr};
        out.emplace(kFontName, TranslationBitmapFont{fontLetters(font, lettering), std::move(colours)});
        return Error::success();
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        // Every byte from '!' has a cell, the pack's letters' too, so the game's font measures them.
        Font font;
        font.cellWidth = kCellWidth;
        font.cellHeight = kCellHeight;
        std::vector<uint8_t> bytes;
        if (files.read(kFontFile, bytes) || decodePicture(bytes, font.picture, ColourDepth::kTrue))
            return out;
        // Unread, a picture is empty, and nothing is measured in it.
        const auto picture = [&](const char *file) {
            image::Image read;
            std::vector<uint8_t> data;
            if (files.read(file, data) || decodePicture(data, read, ColourDepth::kTrue))
                return image::Image{};
            return read;
        };
        const image::Image frame = picture(kFrameFile);
        const image::Image box = picture(kBoxFile);
        for (const TranslatableText &line : text) {
            const auto found = applied.find(line.key);
            if (found == applied.end())
                continue;
            const Kind kind = kindOf(line.key.file);
            const std::string written = shown(found->second, codePage(), kind);
            if (kind == Kind::kMessages && found->second.find('&') != std::string::npos)
                out.push_back({line.key, "an & would end the message's text there: it is shown as +"});
            // A tip is one row, a cell a byte, centred on the pointer (0x413a6b):
            // wider than the screen's 640 it's cut wherever the pointer is, and
            // with the pointer at the middle of a button near an edge, past twice
            // the way to that edge. The English's own width is room too.
            if (kind == Kind::kTips) {
                const int width = int(written.size()) * font.cellWidth + 2;
                const int english = int(line.english.size()) * font.cellWidth + 2;
                if (width > kScreenWidth) {
                    out.push_back({line.key, std::to_string(width) + " pixels wide, past the screen's " +
                                                 std::to_string(kScreenWidth)});
                    continue;
                }
                for (const auto &[tip, x] : Panels::tipPlaces()) {
                    const int room = std::max(english, 2 * std::min(x, kScreenWidth - x));
                    if (tip == line.key.key && width > room) {
                        out.push_back({line.key, std::to_string(width) + " pixels wide, centred on a button at x " +
                                                     std::to_string(x) + ": past the screen's edge beyond " +
                                                     std::to_string(room)});
                        break;
                    }
                }
                continue;
            }
            int room = 0;
            int lines = 0;
            if (kind == Kind::kMessages && frame.w > 0) {
                room = frame.h / kCellHeight - kFrameTop / kCellHeight;
                lines = linesTaken(font, written, frame.w, kFrameLeft, kFrameTop);
            } else if (kind == Kind::kQuestions && box.w > 0) {
                const int buttonsTop = kBoxButtonsTop - (kScreenHeight / 2 - box.h / 2);
                room = std::min(box.h, buttonsTop + 1) / kCellHeight - kBoxTop / kCellHeight;
                lines = linesTaken(font, written, box.w, kBoxLeft, kBoxTop);
            } else if (kind == Kind::kItems) {
                room = kLabelHeight / kCellHeight;
                lines = linesTaken(font, written, kLabelWidth, 0, 0);
            }
            if (lines > room)
                out.push_back({line.key, std::to_string(lines) + " lines, " +
                                             std::string(kind == Kind::kMessages    ? "the frame"
                                                         : kind == Kind::kQuestions ? "the box"
                                                                                    : "the label") +
                                             " holds " + std::to_string(room) +
                                             (kind == Kind::kQuestions ? " above its buttons" : "")});
        }
        return out;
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

std::unique_ptr<Archive> textFiles(const Folder &files) {
    return std::make_unique<TextView>(files);
}

Error releaseFiles(const stdfs::path &release, const std::vector<stdfs::path> &over, std::unique_ptr<Archive> &out) {
    std::vector<ContentFolderLayer> layers;
    for (const stdfs::path &folder : over) {
        std::error_code ec;
        if (!stdfs::is_directory(folder, ec))
            return Error::fail("No folder " + folder.string());
        layers.push_back({folder, {}});
    }
    out = textFiles(Folder(release, std::move(layers)));
    return Error::success();
}

Error translateFiles(const stdfs::path &release, std::vector<ContentFolderLayer> &layers, const ContentSession *session,
                     const stdfs::path &packFolder, const stdfs::path &folder, std::map<std::string, std::string> &tips,
                     std::vector<std::string> *log) {
    tips.clear();
    const Folder files(release, layers);
    std::unique_ptr<Archive> translated = textFiles(files);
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
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    const std::unique_ptr<Archive> game = textFiles(files);
    bool any = false;
    for (const std::string &name : game->list()) {
        const Kind kind = kindOf(name);
        if (kind == Kind::kNone || kind == Kind::kTips)
            continue;
        std::vector<uint8_t> bytes;
        std::vector<uint8_t> original;
        if (translated->read(name, bytes) || (!game->read(name, original) && original == bytes))
            continue;
        if (Error e = writeFile(folder / name, bytes))
            return e;
        any = true;
    }
    std::vector<uint8_t> tipsBytes;
    if (!translated->read(kTipsFile, tipsBytes))
        tips = readShownTips(std::string_view(reinterpret_cast<const char *>(tipsBytes.data()), tipsBytes.size()));
    // The font, the pack's own or the game's, with the pack's letters at its code page's bytes.
    if (lettering.adapter) {
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*lettering.adapter, made))
            return e;
        std::vector<uint8_t> bytes;
        FontCells font;
        if (!translated->read(kFontFile, bytes) && !readFont(bytes, font)) {
            const FontLettering fontLetteringFor = fontLettering(lettering, made, kFontFile);
            const image::Image written =
                writeFont(font, fontLetteringFor.textLetters(fontLetters(font, fontLetteringFor)));
            // Unchanged where the font is the game's and the pack's letters its own, as the English's are.
            std::vector<uint8_t> original;
            if (written.rgba != font.picture.rgba || game->read(kFontFile, original) || original != bytes) {
                if (Error e = writeFile(folder / kFontFile, image::encodeTga(written, true)))
                    return e;
                any = true;
            }
        }
    }
    if (any)
        layers.push_back({folder, {}});
    return Error::success();
}

std::map<std::string, std::string> readShownTips(std::string_view file) {
    std::map<std::string, std::string> out;
    for (std::string line : text::split(file, '\n')) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t tab = line.find('\t');
        if (tab != std::string::npos)
            out[line.substr(0, tab)] = line.substr(tab + 1);
    }
    return out;
}

} // namespace reluva::phoenixvr
