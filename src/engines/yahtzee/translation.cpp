// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/translation.h"

#include "common/fs.h"
#include "common/pe.h"
#include "common/resource_text.h"
#include "common/stream.h"
#include "graphics/font_letters.h"
#include "graphics/text_letters.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <utility>

namespace reluva::yahtzee {

namespace {

constexpr uint32_t kMenu = 4;
constexpr uint32_t kDialog = 5;
constexpr uint32_t kDialogInit = 240;

// The words before a resource's number in a key: "menu 158.4".
std::string_view kindName(uint32_t type) {
    switch (type) {
    case kMenu:
        return "menu";
    case kDialog:
        return "dialog";
    default:
        return "combo";
    }
}

std::string itemKey(uint32_t type, uint32_t name, size_t index) {
    return std::string(kindName(type)) + " " + std::to_string(name) + "." + std::to_string(index);
}

// A key's resource and place: "dialog 376.7" is dialog 376's eighth text.
struct ItemPlace {
    uint32_t type = 0;
    uint32_t name = 0;
    size_t index = 0;
};

std::optional<ItemPlace> itemPlace(std::string_view key) {
    for (const uint32_t type : {kMenu, kDialog, kDialogInit}) {
        const std::string prefix = std::string(kindName(type)) + " ";
        if (key.substr(0, prefix.size()) != prefix)
            continue;
        const std::string rest(key.substr(prefix.size()));
        char *end = nullptr;
        const unsigned long name = std::strtoul(rest.c_str(), &end, 10);
        if (*end != '.')
            return std::nullopt;
        const char *index = end + 1;
        const unsigned long at = std::strtoul(index, &end, 10);
        if (*end || end == index)
            return std::nullopt;
        return ItemPlace{type, uint32_t(name), size_t(at)};
    }
    return std::nullopt;
}

// A string that names one of the game's files ("english\clstop.bmp"),
// which it opens by it: no words to translate.
bool fileName(std::string_view text) {
    const size_t dot = text.rfind('.');
    return text.find(' ') == std::string_view::npos && dot != std::string_view::npos && dot > 0 &&
           text.size() - dot == 4;
}

// What the program fills into a line, which a translation has to keep in
// order: printf's conversions ("%d", "%-5.2f") and MFC's numbered places
// ("%1").
std::string conversions(std::string_view text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '%')
            continue;
        // printf's: flags, width, precision, size, then its letter.
        size_t end = i + 1;
        const auto skip = [&](std::string_view of) {
            while (end < text.size() && of.find(text[end]) != std::string_view::npos)
                ++end;
        };
        skip("-+ #0");
        skip("0123456789");
        if (end < text.size() && text[end] == '.') {
            ++end;
            skip("0123456789");
        }
        skip("hlL");
        if (end >= text.size() || std::string_view("%cdiouxXsSeEfgGpn").find(text[end]) == std::string_view::npos) {
            // MFC's: a number alone. Anything else is a plain '%'.
            end = i + 1;
            skip("0123456789");
            if (end == i + 1)
                continue;
            out += text.substr(i, end - i);
            i = end - 1;
            continue;
        }
        if (text[end] != '%') // "%%" is a '%', nothing filled in
            out += text.substr(i, end - i + 1);
        i = end;
    }
    return out;
}

// One resource's texts as the adapter reads them, for text() and fill().
Error resourceText(uint32_t type, const std::vector<uint8_t> &data, std::vector<std::string> &out) {
    if (type == kMenu)
        return readMenuText(data, out);
    if (type == kDialog)
        return readDialogText(data, out);
    std::vector<DialogInitEntry> entries;
    if (Error e = readDialogInit(data, entries))
        return e;
    out.clear();
    // The program's English edition is in Windows-1252.
    for (const DialogInitEntry &entry : entries)
        out.push_back(text::windows1252ToUtf8(entry.data));
    return Error::success();
}

// The program builds its menus itself, from the template, keeping each
// UTF-16 unit's low byte as its letter, up to 99 of them and stopping at a
// 0 (0x40aebb). So a menu's text is written as its bytes in the code page,
// each as the unit U+00XX, which that gives back.
constexpr size_t kMenuLetters = 99;

std::string menuUnits(std::string_view utf8, text::CodePage codePage) {
    std::string out;
    for (const char byte : text::toCodePage(utf8, codePage)) {
        const auto b = uint8_t(byte);
        if (b < 0x80) {
            out.push_back(char(b));
        } else {
            out.push_back(char(0xc0 | b >> 6));
            out.push_back(char(0x80 | (b & 0x3f)));
        }
    }
    return out;
}

Error writeResourceText(uint32_t type, const std::vector<uint8_t> &data, const std::vector<std::string> &textIn,
                        text::CodePage codePage, std::vector<uint8_t> &out) {
    if (type == kMenu) {
        std::vector<std::string> units;
        for (const std::string &line : textIn)
            units.push_back(menuUnits(line, codePage));
        return writeMenuText(data, units, out);
    }
    if (type == kDialog)
        return writeDialogText(data, textIn, out);
    std::vector<DialogInitEntry> entries;
    if (Error e = readDialogInit(data, entries))
        return e;
    for (size_t i = 0; i < entries.size() && i < textIn.size(); ++i)
        entries[i].data = text::toCodePage(textIn[i], codePage);
    out = writeDialogInit(entries);
    return Error::success();
}

// A pack's table keeps no CR: a line the English ends with CR LF has
// them back.
std::string withLineEnds(std::string_view translation, std::string_view english) {
    if (english.find("\r\n") == std::string_view::npos)
        return std::string(translation);
    std::string out;
    for (const char c : translation) {
        if (c == '\n')
            out.push_back('\r');
        out.push_back(c);
    }
    return out;
}

bool translatable(uint32_t type) {
    return type == kMenu || type == kDialog || type == kDialogInit;
}

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {
            "the players' names and the Save and Load dialog's name: in the pack's code page; a save's file is named with its bytes"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        for (const std::string_view file : {kProgram, kMfc}) {
            std::vector<uint8_t> bytes;
            PeImage image;
            std::map<uint32_t, std::string> strings;
            std::map<PeResourceId, std::vector<uint8_t>> resources;
            if (files.read(file, bytes) || parsePe(bytes, image) || readPeResources(bytes, image, resources))
                continue;
            if (!readPeStrings(bytes, image, strings))
                for (const auto &[id, english] : strings)
                    if (!english.empty() && !fileName(english))
                        out.push_back(
                            {{std::string(file), std::to_string(id), ""}, english, std::string(kTranslationFont)});
            for (const auto &[id, data] : resources) {
                std::vector<std::string> items;
                if (!translatable(id.first) || resourceText(id.first, data, items))
                    continue;
                for (size_t i = 0; i < items.size(); ++i)
                    if (!items[i].empty())
                        out.push_back({{std::string(file), itemKey(id.first, id.second, i), ""},
                                       items[i],
                                       std::string(kTranslationFont)});
            }
        }
        return out;
    }

    std::string table(std::string_view file) const override { return file == kMfc ? "mfc40.tsv" : "yahtzee.tsv"; }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        if (filled)
            *filled = 0;
        if (file != kProgram && file != kMfc) {
            out = bytes;
            return Error::success();
        }
        PeImage image;
        std::map<PeResourceId, std::vector<uint8_t>> resources;
        if (Error e = parsePe(bytes, image); e || (e = readPeResources(bytes, image, resources)))
            return Error::fail(std::string(file) + ": " + e.message);
        std::map<uint32_t, std::string> english;
        readPeStrings(bytes, image, english);
        std::map<uint32_t, std::string> strings;
        std::map<PeResourceId, std::vector<std::string>> items;
        size_t count = 0;
        for (const auto &[key, translation] : applied) {
            if (key.file != file)
                continue;
            if (const auto place = itemPlace(key.key)) {
                const auto resource = resources.find({place->type, place->name});
                if (resource == resources.end())
                    continue;
                auto [it, fresh] = items.try_emplace(resource->first);
                if (fresh && resourceText(place->type, resource->second, it->second))
                    return Error::fail(std::string(file) + ": resource " + std::to_string(place->name) +
                                       " can't be read");
                if (place->index >= it->second.size() || it->second[place->index].empty())
                    continue;
                it->second[place->index] = translation;
                ++count;
                continue;
            }
            const auto id = uint32_t(std::strtoul(key.key.c_str(), nullptr, 10));
            if (const auto line = english.find(id);
                line != english.end() && conversions(line->second) == conversions(translation)) {
                strings[id] = withLineEnds(translation, line->second);
                ++count;
            }
        }
        std::map<PeResourceId, std::vector<uint8_t>> changed;
        if (Error e = peStringTables(bytes, image, strings, changed))
            return Error::fail(std::string(file) + ": " + e.message);
        for (const auto &[id, texts] : items)
            if (Error e = writeResourceText(id.first, resources.at(id), texts, codePage(), changed[id]))
                return Error::fail(std::string(file) + ": resource " + std::to_string(id.second) + ": " + e.message);
        if (changed.empty()) {
            out = bytes;
            return Error::success();
        }
        if (Error e = replacePeResources(bytes, changed, out))
            return Error::fail(std::string(file) + ": " + e.message);
        if (filled)
            *filled = count;
        return Error::success();
    }

    Error letters(const Archive & /*files*/, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        out.emplace(std::string(kTranslationFont), [extra = font::translationLetters(std::move(made))](
                                                       uint32_t letter) { return font::drawsLetter(letter, extra); });
        return Error::success();
    }

    std::vector<TranslationOverflow> overlong(const Archive & /*files*/, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        for (const TranslatableText &line : text) {
            const auto it = applied.find(line.key);
            if (it == applied.end())
                continue;
            const auto place = itemPlace(line.key.key);
            if (!place && conversions(line.english) != conversions(it->second))
                out.push_back({line.key, "the program fills in its " + conversions(line.english) +
                                             ", which a translation has to keep in order: shown in English"});
            if (place && place->type == kMenu && text::toCodePage(it->second, codePage()).size() > kMenuLetters)
                out.push_back({line.key, "the program reads a menu's first " + std::to_string(kMenuLetters) +
                                             " letters: the rest is cut"});
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

// The programs from the game's folder, by the adapter's names.
class ProgramFiles : public Archive {
public:
    explicit ProgramFiles(std::filesystem::path game) : _game(std::move(game)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const std::string_view name : {kProgram, kMfc})
            if (fs::findFile(_game, name))
                out.emplace_back(name);
        return out;
    }
    bool has(std::string_view name) const override {
        return (name == kProgram || name == kMfc) && fs::findFile(_game, name);
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto file = has(name) ? fs::findFile(_game, name) : std::nullopt;
        if (!file || !readFile(*file, out))
            return Error::fail("Couldn't read " + std::string(name) + " in " + _game.string());
        return Error::success();
    }
    std::string describe() const override { return "Ultimate Yahtzee's programs"; }

private:
    std::filesystem::path _game;
};

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    return std::make_shared<Adapter>();
}

std::unique_ptr<Archive> programFiles(const std::filesystem::path &game) {
    return std::make_unique<ProgramFiles>(game);
}

Error translatePrograms(const std::filesystem::path &game, const ContentSession *session,
                        const std::filesystem::path &pack, std::vector<std::string> &log, TranslatedPrograms &out) {
    out = TranslatedPrograms{};
    if (!session && pack.empty())
        return Error::success();
    std::unique_ptr<Archive> files = programFiles(game);
    TranslationLettering lettering;
    if (Error e = session ? applyTranslation(translationAdapter(), *session, files, &log, &lettering)
                          : applyTranslationFolder(translationAdapter(), pack, pack.string(), files, &log, &lettering))
        return e;
    if (!lettering.adapter)
        return Error::success();
    if (!files->has(kProgram))
        return Error::fail("A translation is shown over the English edition, whose YAHTZEE.EXE isn't in " +
                           game.string());
    for (const std::string_view name : {kProgram, kMfc}) {
        std::vector<uint8_t> bytes;
        if (files->has(name) && !files->read(name, bytes))
            out.images.emplace(std::string(name), std::move(bytes));
    }
    out.codePage = lettering.codePage();
    std::shared_ptr<ttf::Font> made;
    if (Error e = lettersFont(*lettering.adapter, made))
        return e;
    out.letters = font::translationLetters(std::move(made));
    return Error::success();
}

} // namespace reluva::yahtzee
