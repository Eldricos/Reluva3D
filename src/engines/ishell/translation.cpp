// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/translation.h"

#include "common/content_folders.h"
#include "common/fs.h"
#include "common/stream.h"
#include "engines/ishell/formats/document.h"
#include "engines/ishell/formats/media_db.h"
#include "engines/ishell/game/fields.h"
#include "graphics/standard_fonts.h"
#include "graphics/text_letters.h"
#include "graphics/truetype.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <system_error>
#include <utility>

namespace reluva::ishell {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *kContent = "content/";
// What a free slot of the save and restore pages shows: their scripts and
// the saved games' table (saves.cpp) test for it, so it stays as it is.
constexpr const char *kFreeSlot = "<Empty>";

// A string a field shows, where it is in its document's text.
struct Shown {
    size_t at = 0;
    size_t size = 0;                     // its quotes included
    std::string text;                    // as the document has it, in Windows-1252
    std::shared_ptr<const Object> field; // where it's shown, to measure it; null if not known
    int height = 0;                      // of the field, down to where a field drawn after it covers it
    std::string under;                   // that field's name; empty if none covers it
};

bool hasLetter(std::string_view text) {
    return std::any_of(text.begin(), text.end(),
                       [](char c) { return std::isalpha(uint8_t(c)) != 0 || uint8_t(c) >= 0x80; });
}

// A field's Text, and each cFieldTextCommand's Value, the field it names
// the one it's shown in: what the title's scripts show (documents.md).
void shownIn(const Object &object, const Document &document, const std::shared_ptr<const Object> &self,
             std::vector<Shown> &out) {
    for (const auto &[name, value] : object.properties) {
        const auto take = [&](const std::shared_ptr<const Object> &field) {
            if (value.kind == Value::Kind::kString && value.text != kFreeSlot && hasLetter(value.text))
                out.push_back({value.at, value.size, value.text, field});
        };
        if (object.type == "cField" && name == "Text")
            take(self);
        else if (object.type == "cFieldTextCommand" && name == "Value")
            take(document.find(object.text("Target")));
        const std::function<void(const Value &)> walk = [&](const Value &v) {
            if (v.kind == Value::Kind::kObject && v.object)
                shownIn(*v.object, document, nullptr, out);
            for (const Value &item : v.list)
                walk(item);
        };
        walk(value);
    }
}

// How much of each field's height is seen: a later element of the same
// parent is drawn over it, and an opaque field (Transparent is false)
// paints its box white, as the restore and save dialogs' name box does over
// the prompt above it (draw.cpp). Other elements drawn over aren't held,
// as whether a picture covers a field depends on its pixels.
std::map<const Object *, std::pair<int, std::string>> seenHeights(const Document &document) {
    std::map<const Object *, std::pair<int, std::string>> out;
    for (const std::shared_ptr<Object> &parent : document.objects) {
        std::vector<std::shared_ptr<const Object>> children;
        for (const Value &child : parent->get("Elements").list)
            if (auto its = child.object ? std::shared_ptr<const Object>(child.object) : document.find(child.text))
                children.push_back(std::move(its));
        for (size_t i = 0; i < children.size(); i++) {
            const Object &field = *children[i];
            if (field.type != "cField")
                continue;
            const int x = field.number("X");
            const int y = field.number("Y");
            int height = field.number("Height");
            std::string under;
            for (size_t j = i + 1; j < children.size(); j++) {
                const Object &over = *children[j];
                if (over.type != "cField" || over.flag("Transparent", true) || !over.flag("Shown", true))
                    continue;
                const int overX = over.number("X");
                const int overY = over.number("Y");
                if (overY > y && overY < y + height && overX < x + field.number("Width") &&
                    overX + over.number("Width") > x) {
                    height = overY - y;
                    under = over.name;
                }
            }
            out[&field] = {height, under};
        }
    }
    return out;
}

// What `text`'s fields show, in the order the text has them; none if it can't be read.
std::vector<Shown> shownText(std::string_view text) {
    Document document;
    std::vector<Shown> out;
    if (parseDocument(text, document))
        return out;
    for (const std::shared_ptr<Object> &object : document.objects)
        shownIn(*object, document, object, out);
    const std::map<const Object *, std::pair<int, std::string>> heights = seenHeights(document);
    for (Shown &s : out)
        if (s.field) {
            const auto found = heights.find(s.field.get());
            s.height = found == heights.end() ? s.field->number("Height") : found->second.first;
            if (found != heights.end())
                s.under = found->second.second;
        }
    std::stable_sort(out.begin(), out.end(), [](const Shown &a, const Shown &b) { return a.at < b.at; });
    return out;
}

// A line of kFieldsFile: a backslash before a backslash, and line ends and tabs as \r, \n and \t.
std::string escaped(std::string_view text) {
    std::string out;
    for (const char c : text) {
        switch (c) {
        case '\\':
            out += "\\\\";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            out += c;
        }
    }
    return out;
}

std::string unescaped(std::string_view line) {
    std::string out;
    for (size_t i = 0; i < line.size(); i++) {
        if (line[i] != '\\' || i + 1 == line.size()) {
            out += line[i];
            continue;
        }
        const char c = line[++i];
        out += c == 'r' ? '\r' : c == 'n' ? '\n' : c == 't' ? '\t' : c;
    }
    return out;
}

std::vector<std::string> fileLines(std::string_view file) {
    std::vector<std::string> out;
    for (std::string line : text::split(file, '\n')) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!line.empty())
            out.push_back(line);
    }
    return out;
}

// `bytes` as a document's string: a quote and a backslash after a
// backslash, and every byte that isn't printable ASCII as \$ and its hex.
std::string documentString(std::string_view bytes) {
    static const char kHex[] = "0123456789ABCDEF";
    std::string out = "\"";
    for (const char c : bytes) {
        const auto b = uint8_t(c);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (b < 0x20 || b >= 0x7f) {
            out += "\\$";
            out += kHex[b >> 4];
            out += kHex[b & 15];
        } else {
            out += c;
        }
    }
    return out + "\"";
}

// The font name a field's text is checked in, by its face.
std::string faceName(ttf::StandardFont face) {
    switch (face) {
    case ttf::StandardFont::kArialBold:
        return "Arial Bold";
    case ttf::StandardFont::kTimesNewRoman:
        return "Times New Roman";
    default:
        return "Arial";
    }
}

constexpr ttf::StandardFont kFaces[] = {ttf::StandardFont::kArial, ttf::StandardFont::kArialBold,
                                        ttf::StandardFont::kTimesNewRoman};

// A face as the runtime draws a translation's letters in it (Runtime::font).
std::shared_ptr<ttf::Font> loadFace(ttf::StandardFont face, const std::shared_ptr<ttf::Font> &fallback) {
    auto font = std::make_shared<ttf::Font>();
    (void)ttf::loadStandardFont(face, *font); // built in, so it loads
    font->setComposedLetters(true);
    font->setFallback(fallback.get());
    return font;
}

// Each document, by "content/<name>" (normalized), as the runtime reads it.
class TextView : public Archive {
public:
    TextView(std::map<std::string, std::string> documents) : _documents(std::move(documents)) {
        std::set<std::string> seen;
        for (const auto &[name, text] : _documents)
            for (const Shown &s : shownText(text))
                if (seen.insert(s.text).second)
                    _fields += escaped(text::windows1252ToUtf8(s.text)) + "\r\n";
    }

    std::vector<std::string> list() const override {
        std::vector<std::string> out{kFieldsFile};
        for (const auto &[name, text] : _documents)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override {
        const std::string n = normalizeArchiveName(name);
        return n == kFieldsFile || _documents.count(n);
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const std::string n = normalizeArchiveName(name);
        const auto found = _documents.find(n);
        if (n != kFieldsFile && found == _documents.end())
            return Error::fail("No " + std::string(name) + " in the game's text");
        const std::string &text = n == kFieldsFile ? _fields : found->second;
        out.assign(text.begin(), text.end());
        return Error::success();
    }
    std::string describe() const override { return "the game's documents"; }

private:
    std::map<std::string, std::string> _documents;
    std::string _fields;
};

class Adapter : public TranslationAdapter {
public:
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<uint8_t> bytes;
        std::vector<TranslatableText> out;
        if (files.read(kFieldsFile, bytes))
            return out;
        // The font of the first field to show each.
        std::map<std::string, std::string> fonts;
        for (const Place &place : places(files))
            if (place.field && !fonts.count(place.english))
                fonts.emplace(place.english, faceName(fieldTypeface(*place.field)));
        for (const std::string &line :
             fileLines(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()))) {
            const std::string english = unescaped(line);
            const auto font = fonts.find(english);
            out.push_back({{kFieldsFile, english, ""}, english, font == fonts.end() ? "Arial" : font->second});
        }
        return out;
    }

    std::string table(std::string_view /*file*/) const override { return "fields.tsv"; }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        const std::string name(file);
        const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        size_t count = 0;
        std::string written;
        if (name == kFieldsFile) {
            // Each text's English, then after a tab what's shown in its place.
            for (const std::string &line : fileLines(data)) {
                written += line;
                if (const auto found = applied.find({name, unescaped(line), ""}); found != applied.end()) {
                    written += "\t" + escaped(found->second);
                    ++count;
                }
                written += "\r\n";
            }
        } else {
            written = data;
        }
        out.assign(written.begin(), written.end());
        if (filled)
            *filled = count;
        return Error::success();
    }

    Error letters(const Archive & /*files*/, bool borrowed, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        for (const ttf::StandardFont face : kFaces) {
            std::shared_ptr<const ttf::Font> font = loadFace(face, made);
            out.emplace(faceName(face), [font, made, borrowed](uint32_t c) {
                return font->hasLetter(c) || font->composes(c) || (borrowed && font->fromFallback(c));
            });
        }
        return Error::success();
    }

    std::string borrowedFrom() const override { return "the pack's font.ttf"; }

    std::vector<std::string> typing() const override {
        return {"a saved game's name, on the save page: the pack's letters, as Windows typed them in its code page"};
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> & /*text*/,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        std::shared_ptr<ttf::Font> made;
        if (lettersFont(*this, made))
            return out;
        std::map<ttf::StandardFont, std::shared_ptr<ttf::Font>> faces;
        for (const ttf::StandardFont face : kFaces)
            faces.emplace(face, loadFace(face, made));
        std::set<TranslationKey> told;
        for (const Place &place : places(files)) {
            const std::string &english = place.english;
            const std::shared_ptr<const Object> &field = place.field;
            const TranslationKey key{kFieldsFile, english, ""};
            const auto found = applied.find(key);
            if (!field || found == applied.end() || told.count(key))
                continue;
            // As the runtime draws it: in the code page, then back as letters.
            const std::string shown = text::codePageToUtf8(text::toCodePage(found->second, codePage()), codePage());
            ttf::Font &font = *faces.at(fieldTypeface(*field));
            const FieldSize size = fieldSize(*field, font);
            const int width = field->number("Width");
            const std::vector<std::string> rows = ishell::fieldLines(font, size.size, width, shown);
            const int lines = int(rows.size());
            const int room = size.lineHeight > 0 ? place.height / size.lineHeight : 0;
            // A word wider than the field is a line of its own, cut at the field's edge (drawText's clip).
            const auto widest = [&](const std::vector<std::string> &of) {
                int most = 0;
                for (const std::string &row : of)
                    most = std::max(most, font.width(text::trim(row), size.size));
                return most;
            };
            const int rowRoom = std::max(width, widest(ishell::fieldLines(font, size.size, width, english)));
            if (lines > std::max(room, 1)) {
                out.push_back({key, std::to_string(lines) + " lines, " + field->name + " holds " +
                                        std::to_string(std::max(room, 1)) +
                                        (place.under.empty() ? "" : " above " + place.under)});
                told.insert(key);
            } else if (const int most = widest(rows); width > 0 && most > rowRoom) {
                out.push_back({key, "a word " + std::to_string(most) + " pixels wide, cut at " + field->name + "'s " +
                                        std::to_string(rowRoom)});
                told.insert(key);
            }
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }

private:
    // A text a document's field shows (its English), the field, and how much of its height is seen.
    struct Place {
        std::string english;
        std::shared_ptr<const Object> field;
        int height = 0;
        std::string under;
    };

    // Each text's place, in the documents' order.
    static std::vector<Place> places(const Archive &files) {
        std::vector<Place> out;
        for (const std::string &name : files.list()) {
            std::vector<uint8_t> bytes;
            if (!normalizeArchiveName(name).starts_with(kContent) || files.read(name, bytes))
                continue;
            for (Shown &s : shownText(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size())))
                out.push_back({text::windows1252ToUtf8(s.text), std::move(s.field), s.height, std::move(s.under)});
        }
        return out;
    }
};

// The documents as the runtime reads them (Runtime::readDocument), by "content/<name>".
Error readDocuments(const stdfs::path &release, const std::vector<ContentFolderLayer> &layers,
                    std::map<std::string, std::string> &out) {
    out.clear();
    MediaDb db;
    if (Error e = db.open(release / "Content"))
        return e;
    std::set<std::string> names;
    for (const MediaDb::Entry &entry : db.entries())
        if (entry.name.ends_with(".K"))
            names.insert(entry.name);
    // A mod's own documents, loose in its Content.
    for (const ContentFolderLayer &layer : layers)
        if (const auto content = fs::findFile(layer.folder, "Content")) {
            std::error_code ec;
            for (stdfs::directory_iterator it(*content, ec), end; !ec && it != end; it.increment(ec)) {
                std::string name = it->path().filename().string();
                std::transform(name.begin(), name.end(), name.begin(),
                               [](char c) { return char(std::toupper(uint8_t(c))); });
                if (name.ends_with(".K") && it->is_regular_file(ec))
                    names.insert(name);
            }
        }
    for (const std::string &name : names) {
        std::string text;
        if (const auto loose = findLayeredPath(release, layers, "Content/" + name)) {
            std::vector<uint8_t> bytes;
            if (!readFile(*loose, bytes))
                return Error::fail("Can't read " + loose->string());
            text.assign(bytes.begin(), bytes.end());
        } else if (!db.read(name, text)) {
            continue;
        }
        out.emplace(kContent + fs::toLower(name), std::move(text));
    }
    return Error::success();
}

// `text` with each string its fields show that `shown` has (by its English) written in `codePage`.
std::string translatedDocument(const std::string &text, const std::map<std::string, std::string> &shown,
                               text::CodePage codePage) {
    std::vector<Shown> strings = shownText(text);
    std::string out = text;
    // From the end, so each place before it stays where it was.
    for (auto it = strings.rbegin(); it != strings.rend(); ++it) {
        const auto found = shown.find(text::windows1252ToUtf8(it->text));
        if (found != shown.end())
            out.replace(it->at, it->size, documentString(text::toCodePage(found->second, codePage)));
    }
    return out;
}

Error writeFile(const stdfs::path &to, const std::string &bytes) {
    std::error_code ec;
    stdfs::create_directories(to.parent_path(), ec);
    std::ofstream file(to, std::ios::binary);
    file.write(bytes.data(), std::streamsize(bytes.size()));
    if (!file)
        return Error::fail("Can't write " + to.string());
    return Error::success();
}

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

Error textFiles(const stdfs::path &release, const std::vector<ContentFolderLayer> &layers,
                std::unique_ptr<Archive> &out) {
    std::map<std::string, std::string> documents;
    if (Error e = readDocuments(release, layers, documents))
        return e;
    out = std::make_unique<TextView>(std::move(documents));
    return Error::success();
}

Error releaseFiles(const stdfs::path &release, const std::vector<stdfs::path> &over, std::unique_ptr<Archive> &out) {
    std::vector<ContentFolderLayer> layers;
    for (const stdfs::path &folder : over) {
        std::error_code ec;
        if (!stdfs::is_directory(folder, ec))
            return Error::fail("No folder " + folder.string());
        layers.push_back({folder, {}});
    }
    return textFiles(release, layers, out);
}

Error translateFiles(const stdfs::path &release, std::vector<ContentFolderLayer> &layers, const ContentSession *session,
                     const stdfs::path &packFolder, const stdfs::path &folder, TranslatedLetters &letters,
                     std::vector<std::string> *log) {
    letters = {};
    std::map<std::string, std::string> documents;
    if (Error e = readDocuments(release, layers, documents))
        return e;
    std::unique_ptr<Archive> translated = std::make_unique<TextView>(documents);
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
    // A profile with no translation: the documents as they are.
    if (translated.get() == untranslated)
        return Error::success();
    letters.codePage = lettering.codePage();
    if (lettering.adapter)
        if (Error e = lettersFont(*lettering.adapter, letters.font))
            return e;
    std::vector<uint8_t> bytes;
    if (Error e = translated->read(kFieldsFile, bytes))
        return e;
    std::map<std::string, std::string> shown;
    for (const std::string &line :
         fileLines(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()))) {
        const size_t tab = line.find('\t');
        if (tab != std::string::npos)
            shown[unescaped(line.substr(0, tab))] = unescaped(line.substr(tab + 1));
    }
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    bool any = false;
    for (const auto &[name, text] : documents) {
        const std::string written = translatedDocument(text, shown, letters.codePage);
        if (written == text)
            continue;
        std::string file = name.substr(std::string_view(kContent).size());
        std::transform(file.begin(), file.end(), file.begin(), [](char c) { return char(std::toupper(uint8_t(c))); });
        if (Error e = writeFile(folder / "Content" / file, written))
            return e;
        any = true;
    }
    if (any)
        layers.push_back({folder, {}});
    return Error::success();
}

} // namespace reluva::ishell
