// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/translation.h"

#include "common/archive.h"
#include "common/content_search.h"
#include "engines/age/filesystem.h"
#include "common/help_translation.h"
#include "engines/age/own_text.h"
#include "common/pe.h"
#include "common/text.h"
#include "graphics/font.h"
#include "graphics/font_letters.h"
#include "graphics/text_letters.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace reluva::age {

namespace {

constexpr std::string_view kStrings = "mmlang.dll";
// The game's help, which the front end's ? opens (RaceScreen::menuEvent).
constexpr std::string_view kHelp = "MM2HELP.HLP";

// The keys of a .cinfo or .info file whose value is shown: one text, or a
// list of them split by '|' (the first Count of them, for a race list).
struct ShownKey {
    std::string_view name;
    bool list;
    std::string_view count; // for a list: the key saying how many are used; empty: all
};

constexpr ShownKey kCityKeys[] = {
    {"LocalizedName", false, {}},
    {"BlitzNames", true, "BlitzCount"},
    {"CircuitNames", true, "CircuitCount"},
    {"CheckpointNames", true, "CheckpointCount"},
};
constexpr ShownKey kCarKeys[] = {
    {"Description", false, {}},
    {"Colors", true, {}},
};

bool endsWith(std::string_view s, std::string_view end) {
    return s.size() >= end.size() && s.substr(s.size() - end.size()) == end;
}

// Which of the tune files a name is: a city's, a car's, or neither.
std::span<const ShownKey> shownKeys(std::string_view file) {
    if (file.rfind("tune/", 0) != 0 || file.find('/', 5) != std::string_view::npos)
        return {};
    if (endsWith(file, ".cinfo"))
        return kCityKeys;
    if (endsWith(file, ".info"))
        return kCarKeys;
    return {};
}

// A line of a tune file: its key, its value, and where the value is.
struct IniLine {
    std::string_view key;
    std::string_view value; // without the line's end, nor the spaces before it
    size_t at = 0;          // the value's offset in the file
};

std::vector<IniLine> iniLines(std::string_view text) {
    std::vector<IniLine> out;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        std::string_view line = text.substr(at, end - at);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.remove_suffix(1);
        if (const size_t eq = line.find('='); eq != std::string_view::npos)
            out.push_back({line.substr(0, eq), line.substr(eq + 1), at + eq + 1});
        at = end + 1;
    }
    return out;
}

// A list's items as the game reads them: trailing spaces cut.
std::vector<std::string> listItems(std::string_view value) {
    std::vector<std::string> out;
    for (size_t at = 0;;) {
        const size_t bar = value.find('|', at);
        std::string item(value.substr(at, bar == std::string_view::npos ? std::string_view::npos : bar - at));
        while (!item.empty() && item.back() == ' ')
            item.pop_back();
        out.push_back(std::move(item));
        if (bar == std::string_view::npos)
            return out;
        at = bar + 1;
    }
}

std::string itemKey(std::string_view key, size_t index) {
    return std::string(key) + " " + std::to_string(index + 1);
}

// The lines of a tune file the game shows, by key.
std::vector<std::pair<std::string, std::string>> tuneText(std::span<const ShownKey> keys, std::string_view text) {
    const std::vector<IniLine> lines = iniLines(text);
    auto valueOf = [&](std::string_view key) -> std::optional<std::string_view> {
        for (const IniLine &line : lines)
            if (line.key == key)
                return line.value;
        return std::nullopt;
    };
    std::vector<std::pair<std::string, std::string>> out;
    for (const ShownKey &key : keys) {
        const auto value = valueOf(key.name);
        if (!value)
            continue;
        if (!key.list) {
            if (!value->empty())
                out.emplace_back(std::string(key.name), std::string(*value));
            continue;
        }
        std::vector<std::string> items = listItems(*value);
        if (!key.count.empty())
            items.resize(std::min(
                items.size(), size_t(std::max(0, std::atoi(std::string(valueOf(key.count).value_or("0")).c_str())))));
        for (size_t i = 0; i < items.size(); ++i)
            if (!items[i].empty())
                out.emplace_back(itemKey(key.name, i), items[i]);
    }
    return out;
}

// A translation can't hold what ends a tune file's line, nor a list's '|'.
bool fitsTune(std::string_view text, bool list) {
    return text.find_first_of(list ? "\r\n|" : "\r\n") == std::string_view::npos;
}

Error fillTune(std::string_view file, std::span<const ShownKey> keys, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out, size_t *filled) {
    const std::string text(bytes.begin(), bytes.end());
    auto translation = [&](const std::string &key) -> const std::string * {
        const auto it = applied.find({std::string(file), key, ""});
        return it == applied.end() ? nullptr : &it->second;
    };
    // Each shown value written again, last first so earlier offsets hold.
    std::vector<std::pair<IniLine, std::string>> changes;
    for (const IniLine &line : iniLines(text))
        for (const ShownKey &key : keys) {
            if (line.key != key.name)
                continue;
            if (!key.list) {
                if (const std::string *t = translation(std::string(key.name)); t && fitsTune(*t, false))
                    changes.emplace_back(line, *t);
                continue;
            }
            std::vector<std::string> items = listItems(line.value);
            bool changed = false;
            for (size_t i = 0; i < items.size(); ++i)
                if (const std::string *t = translation(itemKey(key.name, i)); t && fitsTune(*t, true)) {
                    items[i] = *t;
                    changed = true;
                }
            if (!changed)
                continue;
            std::string value;
            for (size_t i = 0; i < items.size(); ++i)
                value += (i ? "|" : "") + items[i];
            changes.emplace_back(line, value);
        }
    std::string result = text;
    size_t count = 0;
    for (auto it = changes.rbegin(); it != changes.rend(); ++it) {
        result.replace(it->first.at, it->first.value.size(), it->second);
        ++count;
    }
    out.assign(result.begin(), result.end());
    if (filled)
        *filled = count;
    return Error::success();
}

// race/<city>/<city>_rewards.csv: what a race opens, said on its results.
bool rewardsFile(std::string_view file) {
    return file.rfind("race/", 0) == 0 && endsWith(file, "_rewards.csv");
}

// A rewards row's message: after four fields, to its end without what
// parseRewards cuts (record.cpp). Its offset and size, or none for the
// heading, an empty line or one of fewer fields.
std::optional<std::pair<size_t, size_t>> rewardMessage(std::string_view line) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ',' || line.back() == ' '))
        line.remove_suffix(1);
    size_t at = 0;
    for (int f = 0; f < 4; ++f) {
        const size_t comma = line.find(',', at);
        if (comma == std::string_view::npos)
            return std::nullopt;
        at = comma + 1;
    }
    return std::pair{at, line.size() - at};
}

// The rewards' rows after the heading, each with its line's place in the
// file; keyed "row N", N counting the messages.
std::vector<std::pair<std::string, std::pair<size_t, size_t>>> rewardRows(std::string_view text) {
    std::vector<std::pair<std::string, std::pair<size_t, size_t>>> out;
    bool heading = true;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        const std::string_view line = text.substr(at, end - at);
        if (heading)
            heading = false;
        else if (const auto message = rewardMessage(line))
            out.push_back({"row " + std::to_string(out.size() + 1), {at + message->first, message->second}});
        at = end + 1;
    }
    return out;
}

// What parseRewards would cut from a message's end, or a line's end, can't be in one.
bool fitsReward(std::string_view text) {
    return fitsTune(text, false) && !text.empty() && text.back() != ',' && text.back() != ' ';
}

Error fillRewards(std::string_view file, const std::vector<uint8_t> &bytes,
                  const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out, size_t *filled) {
    std::string text(bytes.begin(), bytes.end());
    const auto rows = rewardRows(text);
    size_t count = 0;
    // Last first, so earlier offsets hold.
    for (auto it = rows.rbegin(); it != rows.rend(); ++it) {
        const auto found = applied.find({std::string(file), it->first, ""});
        if (found == applied.end() || !fitsReward(found->second))
            continue;
        text.replace(it->second.first, it->second.second, found->second);
        ++count;
    }
    out.assign(text.begin(), text.end());
    if (filled)
        *filled = count;
    return Error::success();
}

// Each line of Reluva's own its English, then after a tab what's shown in its place.
Error fillOwn(const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out, size_t *filled) {
    const std::string own = fillOwnText(ownLines(), applied, filled);
    out.assign(own.begin(), own.end());
    return Error::success();
}

// A race's name in a city's lists, which the records' table cuts.
bool isRaceName(std::string_view key) {
    return key.starts_with("BlitzNames ") || key.starts_with("CircuitNames ") || key.starts_with("CheckpointNames ");
}

// What a race opened, as the results screen wraps it (RaceMenus): a word
// longer than a row runs past it, and rows past the screen's foot aren't
// seen. Several opened at once are joined into one, so a message alone is
// the least it takes.
std::optional<std::string> pastUnlockBox(const std::string &message) {
    size_t rows = 0;
    size_t row = 0;
    size_t longest = 0;
    std::istringstream words(message);
    for (std::string word; words >> word;) {
        const size_t letters = font::length(word);
        longest = std::max(longest, letters);
        if (row && row + 1 + letters > kUnlockLetters)
            ++rows, row = 0;
        row += (row ? 1 : 0) + letters;
    }
    rows += row ? 1 : 0;
    if (longest > kUnlockLetters)
        return "a word of " + std::to_string(longest) + " letters, past the row's " + std::to_string(kUnlockLetters);
    if (rows > kUnlockRows)
        return std::to_string(rows) + " rows, the screen shows " + std::to_string(kUnlockRows);
    return std::nullopt;
}

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {
            "a driver's and a replay's name, the network's fields and chat: any letter, kept as UTF-8, their lengths in letters"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        std::vector<uint8_t> bytes;
        PeImage image;
        std::map<uint32_t, std::string> strings;
        if (!files.read(kStrings, bytes) && !parsePe(bytes, image) && !readPeStrings(bytes, image, strings))
            for (const auto &[id, english] : strings)
                if (!fontSpecification(english))
                    out.push_back(
                        {{std::string(kStrings), std::to_string(id), ""}, english, std::string(kTranslationFont)});
        if (files.has(kOwnTextFile))
            for (const std::string_view line : ownLines())
                out.push_back({{std::string(kOwnTextFile), std::string(line), ""},
                               std::string(line),
                               std::string(kTranslationFont)});
        if (!files.read(kHelpTextFile, bytes))
            for (const auto &[key, english] :
                 readHelpWords(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size())))
                out.push_back({{std::string(kHelpTextFile), key, ""}, english, std::string(kTranslationFont)});
        for (const std::string &name : files.list()) {
            const std::string file = normalizeArchiveName(name);
            const auto keys = shownKeys(file);
            if (keys.empty() || files.read(name, bytes))
                continue;
            for (auto &[key, english] :
                 tuneText(keys, std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size())))
                out.push_back({{file, key, ""}, english, std::string(kTranslationFont)});
        }
        for (const std::string &name : files.list()) {
            const std::string file = normalizeArchiveName(name);
            if (!rewardsFile(file) || files.read(name, bytes))
                continue;
            const std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            for (const auto &[key, place] : rewardRows(text))
                out.push_back({{file, key, ""},
                               std::string(text.substr(place.first, place.second)),
                               std::string(kTranslationFont)});
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        if (endsWith(file, ".cinfo"))
            return "cities.tsv";
        if (endsWith(file, ".info"))
            return "cars.tsv";
        if (file == kOwnTextFile)
            return std::string(kOwnTextTable);
        if (file == kHelpTextFile)
            return std::string(kHelpTable);
        if (rewardsFile(file))
            return "rewards.tsv";
        return "strings.tsv";
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        if (const auto keys = shownKeys(file); !keys.empty())
            return fillTune(file, keys, bytes, applied, out, filled);
        if (file == kOwnTextFile)
            return fillOwn(applied, out, filled);
        if (file == kHelpTextFile) {
            const std::string words = writeHelpWords(
                std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), applied, filled);
            out.assign(words.begin(), words.end());
            return Error::success();
        }
        if (rewardsFile(file))
            return fillRewards(file, bytes, applied, out, filled);
        if (file != kStrings) {
            out = bytes;
            if (filled)
                *filled = 0;
            return Error::success();
        }
        std::map<uint32_t, std::string> strings;
        for (const auto &[key, translation] : applied)
            if (key.file == file)
                strings[uint32_t(std::strtoul(key.key.c_str(), nullptr, 10))] = translation;
        if (Error e = replacePeStrings(bytes, strings, out))
            return Error::fail(std::string(kStrings) + ": " + e.message);
        if (filled)
            *filled = strings.size();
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
            if (line.key.file == kOwnTextFile) {
                if (!ownTextFits(it->second))
                    out.push_back({line.key, "a line here can't hold a line's end or a tab: shown in English"});
                continue;
            }
            if (line.key.file == kHelpTextFile) {
                if (!helpWordsFit(line.english, it->second))
                    out.push_back({line.key, "a help's line keeps its pictures and links ({picture N}, "
                                             "{link N}...{/link}), each link closed: shown in English"});
                continue;
            }
            if (rewardsFile(line.key.file)) {
                if (!fitsReward(it->second))
                    out.push_back({line.key, "a message here can't hold a line's end, nor end with a comma or a space: "
                                             "shown in English"});
                else if (auto detail = pastUnlockBox(it->second))
                    out.push_back({line.key, std::move(*detail)});
                continue;
            }
            if (shownKeys(line.key.file).empty())
                continue;
            const bool list = line.key.key.find(' ') != std::string::npos;
            if (!fitsTune(it->second, list))
                out.push_back(
                    {line.key, list ? "a name here can't hold a line's end or a '|', the list's mark: shown in English"
                                    : "a name here can't hold a line's end: shown in English"});
            else if (isRaceName(line.key.key) && font::length(it->second) > kRaceNameLetters)
                out.push_back({line.key, std::to_string(font::length(it->second)) +
                                             " letters, the records' table shows " + std::to_string(kRaceNameLetters) +
                                             ": the rest is cut"});
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
    text::CodePage gameCodePage(text::CodePage /*pack*/) const override { return text::CodePage::kUnicode; }
};

// A search set's files as one archive, as the adapter's are read.
class SetFiles : public Archive {
public:
    explicit SetFiles(SearchSet set) : _set(std::move(set)) {}
    // With Reluva's own for a translation to fill in, where no mod has
    // them: reluva.txt, its own lines, and reluva-help.txt, the help's
    // words, where the game has its help.
    std::vector<std::string> list() const override {
        std::vector<std::string> out = _set.list();
        for (const std::string_view name : {kOwnTextFile, kHelpTextFile})
            if (!_set.has(name) && own(name))
                out.emplace_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _set.has(name) || own(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        if (!_set.has(name) && own(name)) {
            std::string text;
            if (normalizeArchiveName(name) == kOwnTextFile) {
                text = ownTextFile(ownLines());
            } else {
                std::vector<uint8_t> help;
                if (Error e = _set.read(kHelp, help))
                    return e;
                text = helpTextFile(help);
                if (text.empty())
                    return Error::fail(std::string(kHelp) + " can't be read as a help");
            }
            out.assign(text.begin(), text.end());
            return Error::success();
        }
        return _set.read(name, out);
    }
    std::string describe() const override { return "the game's files"; }

private:
    bool own(std::string_view name) const {
        const std::string file = normalizeArchiveName(name);
        return file == kOwnTextFile || (file == kHelpTextFile && _set.has(kHelp));
    }
    SearchSet _set;
};

} // namespace

bool fontSpecification(std::string_view text) {
    size_t parts = 0;
    for (size_t at = 0;; ++parts) {
        const size_t comma = text.find(',', at);
        const std::string_view part =
            text.substr(at, comma == std::string_view::npos ? std::string_view::npos : comma - at);
        if (parts > 0) {
            std::string_view digits = part;
            while (!digits.empty() && digits.front() == ' ')
                digits.remove_prefix(1);
            if (digits.empty() || digits.find_first_not_of("0123456789") != std::string_view::npos)
                return false;
        } else if (part.empty()) {
            return false;
        }
        if (comma == std::string_view::npos)
            return parts + 1 == 5;
        at = comma + 1;
    }
}

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    return std::make_shared<Adapter>();
}

Error releaseFiles(const std::filesystem::path &install, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out) {
    SearchSet set;
    std::vector<std::string> warnings;
    if (Error e = mountGame(set, install, warnings))
        return e;
    for (size_t i = 0; i < over.size(); ++i) {
        std::vector<ContentLayerArchive> archives;
        if (Error e = openGameFolder(over[i], true, warnings, archives))
            return e;
        for (ContentLayerArchive &archive : archives)
            set.add(std::move(archive.archive), int(i + 1) * kPrioritiesPerFolder + archive.rank);
    }
    out = std::make_unique<SetFiles>(std::move(set));
    return Error::success();
}

Error loadHelp(HelpViewer &help, const SearchSet &files, const GameStrings &strings) {
    help.setSay([&strings](std::string_view english) { return strings.own(english); });
    if (std::vector<uint8_t> words; !files.read(kHelpTextFile, words)) {
        const std::string_view text(reinterpret_cast<const char *>(words.data()), words.size());
        if (helpTranslated(text))
            help.setWords(readHelpWords(text));
    }
    std::vector<uint8_t> file;
    if (Error err = files.read(kHelp, file))
        return err;
    if (Error err = help.load(std::move(file), "Midtown Madness 2 Help"))
        return Error::fail(std::string(kHelp) + ": " + err.message);
    return Error::success();
}

Error translateFiles(SearchSet &files, const ContentSession *session, const std::filesystem::path &pack,
                     std::vector<std::string> &log, font::ExtraLetters &letters) {
    letters = nullptr;
    if (!session && pack.empty())
        return Error::success();
    std::unique_ptr<Archive> all = std::make_unique<SetFiles>(std::move(files));
    files.clear();
    TranslationLettering lettering;
    const Error err = session
                          ? applyTranslation(translationAdapter(), *session, all, &log, &lettering)
                          : applyTranslationFolder(translationAdapter(), pack, pack.string(), all, &log, &lettering);
    files.add(std::move(all), 0);
    if (err || !lettering.adapter)
        return err;
    std::shared_ptr<ttf::Font> made;
    if (Error e = lettersFont(*lettering.adapter, made))
        return e;
    letters = font::translationLetters(std::move(made));
    return Error::success();
}

} // namespace reluva::age
