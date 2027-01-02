// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stharbinger/translation.h"

#include "common/bytes.h"
#include "common/mod_directory_archive.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/stharbinger/formats/archive.h"
#include "engines/stharbinger/formats/dialogue.h"
#include "engines/stharbinger/formats/font.h"
#include "engines/stharbinger/formats/resources.h"
#include "engines/stharbinger/formats/script.h"
#include "engines/stharbinger/harbinger.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <utility>

namespace reluva::stharbinger {

namespace {

namespace stdfs = std::filesystem;

constexpr std::string_view kLabelsPrefix = "ccr.all/";
// A dialogue's spoken lines and their clips' names, read for subtitles only.
constexpr std::string_view kLinesPrefix = "ccq.all/";
constexpr std::string_view kClipsPrefix = "ccf.all/";
// Each scene slot's script and its dialogues' and hotspots' names, by the
// slot's number, read for where a dialogue's reply menu is drawn only.
constexpr std::string_view kScriptsPrefix = "cc.all/";
constexpr std::string_view kDialogueNamesPrefix = "cd.all/";
constexpr std::string_view kHotspotNamesPrefix = "ch.all/";
constexpr const char *kMenuFont = "SHORT.FNT";
constexpr const char *kCreditsFont = "HAN.FNT";
constexpr const char *kMenuFontFile = "art/short.fnt";
constexpr const char *kCreditsFontFile = "art/han.fnt";

// Where a line is drawn, in pixels from its left to its box's right: the
// confirmation's (x 162 in its box of 120 to 520) and the description
// bar's (x 301, the bar to 626) (game_menu.cpp); the credits centred in
// their window, 380 wide (game_extras.cpp). A glyph's width holds the gap
// after it, so a line's last ink is a pixel short of its width: in the
// box, on its frame's column; in the bar, which has no frame, on its last.
constexpr int kConfirmRoom = 520 - 162;
constexpr int kBarRoom = 626 - 301 + 1;
constexpr int kCreditsRoom = 638 - 258;
// The reply menu's gap from its hotspot; it goes right of the hotspot while
// hx + hw + its widest label + twice this < the screen's width, else left
// (Game::layoutMenu).
constexpr int kMenuGap = 10;

enum class Kind { kNone, kLabels, kMenu, kCredits, kOwn };

Kind kindOf(std::string_view file) {
    if (file.starts_with(kLabelsPrefix))
        return Kind::kLabels;
    if (file == normalizeArchiveName(kMenuTextFile))
        return Kind::kMenu;
    if (file == normalizeArchiveName(kCreditsTextFile))
        return Kind::kCredits;
    if (file == normalizeArchiveName(kOwnTextFile))
        return Kind::kOwn;
    return Kind::kNone;
}

std::vector<std::string> menuText() {
    return {kNewGameText,  kLoadGameText, kDeleteGameText, kNameSaveText, kHoloSaveText,
            kAdr2SaveText, kPlanSaveText, kCannSaveText,   kDefiSaveText};
}

std::vector<std::string> ownText() {
    return {kQuitText, kYesNoText};
}

// The credits' lines, each once, a heading's without its * (the game's mark
// for its colour), blank lines left out.
std::vector<std::string> creditsText(const std::vector<std::string> &lines) {
    std::vector<std::string> out;
    std::set<std::string> seen;
    for (const std::string &line : lines) {
        const std::string t = text::trim(line.starts_with('*') ? line.substr(1) : line);
        if (!t.empty() && seen.insert(t).second)
            out.push_back(t);
    }
    return out;
}

std::string linesFile(const std::vector<std::string> &lines) {
    std::string out;
    for (const std::string &line : lines)
        out += line + "\r\n";
    return out;
}

// The English of one of the text files the game's text is shown as.
std::vector<std::string> englishLines(std::string_view data) {
    std::vector<std::string> out;
    for (std::string line : text::split(data, '\n')) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!line.empty())
            out.push_back(line);
    }
    return out;
}

// A dialogue's labels, each ended by a NUL; the last kept if not.
std::vector<std::string> labelsOf(std::string_view data, bool &ended) {
    std::vector<std::string> out = text::split(data, '\0');
    ended = !data.empty() && data.back() == '\0';
    if (ended || (!out.empty() && out.back().empty()))
        out.pop_back();
    return out;
}

// What a line shows, in the game's code page: no line breaks, tabs or
// NULs, which would end its line or its label.
std::string shown(std::string_view utf8, text::CodePage codePage) {
    std::string s = text::toCodePage(utf8, codePage);
    std::erase(s, '\0');
    for (char &c : s)
        if (c == '\r' || c == '\n' || c == '\t')
            c = ' ';
    return s;
}

std::string labelKey(size_t choice) {
    return "choice " + std::to_string(choice);
}

// Read for `adapter`'s pack's text, `made` its font.ttf, for letters made of it.
Error loadFont(const TranslationAdapter &adapter, const Archive &files, std::string_view file,
               std::string_view otherShapes, Font &out, std::shared_ptr<ttf::Font> made = nullptr) {
    std::vector<uint8_t> bytes;
    if (Error e = files.read(file, bytes))
        return e;
    MemoryReadStream stream(std::move(bytes));
    if (!out.load(stream, otherShapes, {adapter.codePage(), adapter.fontCodePage(file), std::move(made)}))
        return Error::fail(std::string(file) + " isn't a font");
    return Error::success();
}

// Where a dialogue's reply menu is drawn: the least room it has, beside
// which of the scenes' hotspots.
struct MenuPlace {
    int room = 0;
    std::string scene;
    std::string hotspot;
};

// The menu's room beside a hotspot at x, w wide: to the screen's right
// edge, where the menu goes while its widest label is in that, else to the
// hotspot's left, less the gap.
int menuRoom(int x, int w) {
    return std::max(kScreenWidth - 2 * kMenuGap - 1 - x - w, x - kMenuGap);
}

std::vector<NameEntry> namesOf(const Archive &files, std::string_view prefix, const std::string &slot) {
    std::vector<uint8_t> bytes;
    if (files.read(std::string(prefix) + slot, bytes))
        return {};
    return readNameList(bytes.data(), uint32_t(bytes.size()));
}

// A scene's name as Resources::loadScenes gives it, the .CCG file most of
// its names come from, of these lists only.
std::string sceneName(const std::vector<std::vector<NameEntry>> &lists, const std::string &slot) {
    std::map<std::string, int> sources;
    for (const auto &list : lists)
        for (const NameEntry &n : list)
            if (const std::string src = text::toUpper(n.source); src.size() > 4 && src.ends_with(".CCG"))
                sources[src.substr(0, src.size() - 4)]++;
    const auto best = std::max_element(sources.begin(), sources.end(),
                                       [](const auto &a, const auto &b) { return a.second < b.second; });
    return best != sources.end() ? best->first : "SCENE" + std::string(slot.size() < 2 ? "0" : "") + slot;
}

// Each dialogue's place, by its labels' member, of every CONVERSE of the
// scene scripts: its hotspot where a HOTSPOT or SETRECT gives its x and
// width as constants. A hotspot placed only by variables is left out.
std::map<std::string, MenuPlace> menuPlaces(const Archive &files) {
    std::map<std::string, MenuPlace> out;
    for (const std::string &member : files.list()) {
        const std::string name = normalizeArchiveName(member);
        if (!name.starts_with(kScriptsPrefix))
            continue;
        const std::string slot = name.substr(kScriptsPrefix.size());
        std::vector<uint8_t> bytes;
        DirectiveList script;
        uint32_t pos = 0;
        if (files.read(member, bytes) || !readDirectiveList(bytes.data(), uint32_t(bytes.size()), pos, script))
            continue;
        const std::vector<NameEntry> dialogues = namesOf(files, kDialogueNamesPrefix, slot);
        const std::vector<NameEntry> hotspots = namesOf(files, kHotspotNamesPrefix, slot);
        const std::string scene = sceneName({dialogues, hotspots}, slot);
        // Each hotspot's x and width; HOTSPOT takes a slot without data as 0,
        // SETRECT as 0xFFFF (Game::getValue), which is no place.
        std::map<uint32_t, std::vector<std::pair<int, int>>> rects;
        std::set<uint32_t> moved;
        for (const Directive &d : script) {
            const Argument *hotspot = d.getArg(0);
            if (!hotspot || (d.command != kCmdHotspot && d.command != kCmdSetRect))
                continue;
            const Argument *x = d.getArg(1);
            const Argument *w = d.getArg(3);
            const auto constant = [&](const Argument *a) {
                return a ? a->type != kArgSymbol : d.command == kCmdHotspot;
            };
            if (constant(x) && constant(w))
                rects[hotspot->value].emplace_back(x ? int(x->value) : 0, w ? int(w->value) : 0);
            else
                moved.insert(hotspot->value);
        }
        for (const Directive &d : script) {
            const Argument *dialogue = d.getArg(0);
            const Argument *hotspot = d.getArg(1);
            if (d.command != kCmdConverse || !dialogue || dialogue->value >= dialogues.size())
                continue;
            const int index = findDialogue(dialogues[dialogue->value].name);
            if (index < 0)
                continue;
            // No hotspot, or one never placed, is at 0 (Game::layoutMenu).
            std::vector<std::pair<int, int>> at = {{0, 0}};
            std::string held = "no hotspot";
            if (hotspot && hotspot->value < hotspots.size()) {
                held = "hotspot " + hotspots[hotspot->value].name;
                if (const auto it = rects.find(hotspot->value); it != rects.end())
                    at = it->second;
                else if (moved.contains(hotspot->value))
                    at.clear();
            }
            const std::string labels = normalizeArchiveName(std::string(kLabelsPrefix) + getDialogueName(index));
            for (const auto &[x, w] : at) {
                const int room = menuRoom(x, w);
                const auto found = out.find(labels);
                if (found == out.end() || room < found->second.room)
                    out[labels] = {room, scene, held};
            }
        }
    }
    return out;
}

// Each dialogue's labels as a member of its own, the text files Reluva
// holds, and the fonts, over the game's files.
class TextView : public Archive {
public:
    explicit TextView(const Resources &resources) : _search(resources.getSearchSet()) {
        for (const auto &[archive, prefix] :
             {std::pair{"CCR", kLabelsPrefix}, std::pair{"CCQ", kLinesPrefix}, std::pair{"CCF", kClipsPrefix}}) {
            auto opened = LstArchive::open(_search, archive);
            if (!opened)
                continue;
            for (uint32_t i = 0; i < opened->size() && i < uint32_t(kNumDialogues); i++)
                _files[normalizeArchiveName(std::string(prefix) + getDialogueName(int(i)))] = {opened.get(), i};
            _archives.push_back(std::move(opened));
        }
        const auto scripts = LstArchive::open(_search, "CC");
        const std::pair<std::shared_ptr<LstArchive>, std::string_view> lists[] = {
            {LstArchive::open(_search, getListArchiveName(kListDialogues)), kDialogueNamesPrefix},
            {LstArchive::open(_search, getListArchiveName(kListHotspots)), kHotspotNamesPrefix}};
        for (uint32_t slot = 0; scripts && slot < scripts->size(); slot++) {
            if (!scripts->getEntry(slot)->size())
                continue;
            const std::string number = std::to_string(slot);
            _files[std::string(kScriptsPrefix) + number] = {scripts.get(), slot};
            for (const auto &[names, prefix] : lists)
                if (names && slot < names->size())
                    _files[std::string(prefix) + number] = {names.get(), slot};
        }
        for (const auto &archive : {scripts, lists[0].first, lists[1].first})
            if (archive)
                _archives.push_back(archive);
        _text[normalizeArchiveName(kMenuTextFile)] = linesFile(menuText());
        _text[normalizeArchiveName(kOwnTextFile)] = linesFile(ownText());
        const std::vector<std::string> credits = creditsText(resources.loadCredits());
        if (!credits.empty())
            _text[normalizeArchiveName(kCreditsTextFile)] = linesFile(credits);
    }

    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, index] : _files)
            out.push_back(name);
        for (const auto &[name, data] : _text)
            out.push_back(name);
        for (const char *font : {kMenuFontFile, kCreditsFontFile})
            if (_search.has(font))
                out.emplace_back(font);
        return out;
    }
    bool has(std::string_view name) const override {
        const std::string n = normalizeArchiveName(name);
        return _files.contains(n) || _text.contains(n) ||
               ((n == kMenuFontFile || n == kCreditsFontFile) && _search.has(n));
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const std::string n = normalizeArchiveName(name);
        if (const auto it = _files.find(n); it != _files.end()) {
            const auto entry = it->second.first->getEntry(it->second.second);
            out.assign(entry->data(), entry->data() + entry->size());
            return Error::success();
        }
        if (const auto it = _text.find(n); it != _text.end()) {
            out.assign(it->second.begin(), it->second.end());
            return Error::success();
        }
        if (n == kMenuFontFile || n == kCreditsFontFile)
            return _search.read(n, out);
        return Error::fail("No " + std::string(name) + " in the game's text");
    }
    std::string describe() const override { return "the game's text"; }

private:
    const SearchSet &_search;
    std::vector<std::shared_ptr<LstArchive>> _archives;
    std::map<std::string, std::pair<const LstArchive *, uint32_t>> _files; // an archive's entry, by its member

    std::map<std::string, std::string> _text;
};

// A view that keeps the Resources it reads from.
class OwningView : public Archive {
public:
    OwningView(std::unique_ptr<Resources> resources)
        : _resources(std::move(resources)), _view(std::make_unique<TextView>(*_resources)) {}
    std::vector<std::string> list() const override { return _view->list(); }
    bool has(std::string_view name) const override { return _view->has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override { return _view->read(name, out); }
    std::string describe() const override { return _view->describe(); }

private:
    std::unique_ptr<Resources> _resources;
    std::unique_ptr<TextView> _view;
};

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {"a save's name: the pack's letters, kept in the save as its code page's bytes"};
    }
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
            if (kind == Kind::kLabels) {
                bool ended = false;
                const std::vector<std::string> labels = labelsOf(data, ended);
                for (size_t i = 0; i < labels.size(); i++)
                    if (!labels[i].empty())
                        out.push_back({{name, labelKey(i), ""}, text::windows1252ToUtf8(labels[i]), kMenuFont});
                continue;
            }
            for (const std::string &line : englishLines(data)) {
                const std::string english = text::windows1252ToUtf8(line);
                out.push_back({{name, english, ""}, english, kind == Kind::kCredits ? kCreditsFont : kMenuFont});
            }
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        switch (kindOf(file)) {
        case Kind::kLabels:
            return "labels.tsv";
        case Kind::kMenu:
            return "menu.tsv";
        case Kind::kCredits:
            return "credits.tsv";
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
        const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        size_t count = 0;
        std::string written;
        if (kindOf(name) == Kind::kLabels) {
            bool ended = false;
            const std::vector<std::string> labels = labelsOf(data, ended);
            for (size_t i = 0; i < labels.size(); i++) {
                const auto found = applied.find({name, labelKey(i), ""});
                if (found != applied.end() && !labels[i].empty()) {
                    written += shown(found->second, codePage());
                    ++count;
                } else {
                    written += labels[i];
                }
                if (ended || i + 1 < labels.size())
                    written += '\0';
            }
        } else if (kindOf(name) != Kind::kNone) {
            // Each line its English, then after a tab what's shown in its
            // place: none where that's the English, so the file is the game's.
            for (const std::string &line : englishLines(data)) {
                written += line;
                const auto found = applied.find({name, text::windows1252ToUtf8(line), ""});
                if (found != applied.end()) {
                    if (const std::string s = shown(found->second, codePage()); s != line)
                        written += "\t" + s;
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

    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        std::vector<std::string> out;
        for (const std::string &name : pack.list()) {
            const std::string file = normalizeArchiveName(name);
            if ((file == kMenuFontFile || file == kCreditsFontFile) && game.has(file))
                out.push_back(file);
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        TranslationFonts fonts;
        std::set<std::string> used;
        for (const TranslatableText &line : text(files))
            used.insert(line.font);
        for (const std::string &font : used) {
            Font loaded;
            const bool credits = font == kCreditsFont;
            if (Error e = loadFont(*this, files, credits ? kCreditsFontFile : kMenuFontFile,
                                   credits ? kCreditsOtherShapes : std::string_view(), loaded))
                return e;
            fonts.emplace(font, translationFontLetters(*this, loaded.letters(), made));
        }
        out = std::move(fonts);
        return Error::success();
    }

    Error bitmapFonts(const Archive &files, TranslationBitmapFonts &out) const override {
        out.clear();
        std::set<std::string> used;
        for (const TranslatableText &line : text(files))
            used.insert(line.font);
        for (const std::string &font : used) {
            Font loaded;
            const bool credits = font == kCreditsFont;
            if (Error e = loadFont(*this, files, credits ? kCreditsFontFile : kMenuFontFile,
                                   credits ? kCreditsOtherShapes : std::string_view(), loaded))
                return e;
            // Its pixels are 1 for ink, 0 clear: drawn white on black.
            out.emplace(font, TranslationBitmapFont{loaded.letters(), {{0, 0, 0, 255}, {255, 255, 255, 255}}});
        }
        return Error::success();
    }

    std::vector<SubtitleLine> subtitles(const Archive &files) const override {
        std::vector<SubtitleLine> out;
        for (int d = 0; d < kNumDialogues; d++) {
            const std::string name = normalizeArchiveName(getDialogueName(d));
            std::vector<uint8_t> lines;
            std::vector<uint8_t> clips;
            if (files.read(std::string(kLinesPrefix) + name, lines))
                continue;
            Dialogue dialogue;
            dialogue.text = splitStrings(lines.data(), uint32_t(lines.size()), '\0');
            if (!files.read(std::string(kClipsPrefix) + name, clips))
                dialogue.clips = splitStrings(clips.data(), uint32_t(clips.size()), '\n');
            for (int i = 0; i < int(dialogue.text.size()); i++) {
                // A line of only a [label] or {notes} says nothing there is words for.
                const std::string spoken = dialogue.getSpokenText(i);
                if (spoken.empty())
                    continue;
                SubtitleLine line;
                line.sound = subtitleSound(d, i);
                line.english = text::windows1252ToUtf8(spoken);
                if (i < int(dialogue.clips.size()))
                    line.speaker = speakerName(dialogue.clips[size_t(i)]);
                out.push_back(std::move(line));
            }
        }
        return out;
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        Font menu;
        Font credits;
        std::shared_ptr<ttf::Font> made;
        (void)lettersFont(*this, made); // unreadable, it's measured without: the check says so
        const bool haveMenu = !loadFont(*this, files, kMenuFontFile, {}, menu, made);
        const bool haveCredits = !loadFont(*this, files, kCreditsFontFile, kCreditsOtherShapes, credits, made);
        const std::map<std::string, MenuPlace> places =
            haveMenu ? menuPlaces(files) : std::map<std::string, MenuPlace>();
        // Each dialogue's widest English label, as shown: no translation is
        // held to less room than the game's own takes.
        std::map<std::string, int> englishWidest;
        if (haveMenu)
            for (const TranslatableText &line : text)
                if (kindOf(line.key.file) == Kind::kLabels) {
                    const std::string english =
                        text::toCodePage(line.english, text::CodePage::kWindows1252).substr(0, kLabelBytes);
                    int &widest = englishWidest[line.key.file];
                    widest = std::max(widest, menu.getStringWidth(english));
                }
        for (const TranslatableText &line : text) {
            const auto found = applied.find(line.key);
            if (found == applied.end())
                continue;
            const std::string written = shown(found->second, codePage());
            const Kind kind = kindOf(line.key.file);
            if (kind == Kind::kLabels) {
                if (written.size() > kLabelBytes) {
                    out.push_back({line.key, std::to_string(written.size()) + " letters, the menu shows " +
                                                 std::to_string(kLabelBytes)});
                    continue;
                }
                const auto place = places.find(line.key.file);
                if (place == places.end())
                    continue;
                // The widest label puts the menu where it fits: one wider than
                // both sides runs off the screen's left, over the hotspot.
                const int room = std::max(place->second.room, englishWidest[line.key.file]);
                const int width = menu.getStringWidth(written);
                if (width > room)
                    out.push_back({line.key, std::to_string(width) + " pixels wide, the menu holds " +
                                                 std::to_string(room) + " beside " + place->second.hotspot + " in " +
                                                 place->second.scene});
                continue;
            }
            // The name prompt and the automatic saves' names are in the bar.
            const bool bar = kind == Kind::kMenu && line.english != kNewGameText && line.english != kLoadGameText &&
                             line.english != kDeleteGameText;
            const Font *font =
                kind == Kind::kCredits ? (haveCredits ? &credits : nullptr) : (haveMenu ? &menu : nullptr);
            if (!font)
                continue;
            const int room = kind == Kind::kCredits ? kCreditsRoom : bar ? kBarRoom : kConfirmRoom;
            const int width = font->getStringWidth(written);
            if (width > room)
                out.push_back(
                    {line.key, std::to_string(width) + " pixels wide, the line holds " + std::to_string(room)});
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

std::string subtitleSound(int dialogue, int line) {
    return text::toLower(getDialogueName(dialogue)) + "/" + std::to_string(line);
}

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    return std::make_shared<Adapter>();
}

std::unique_ptr<Archive> textFiles(const Resources &resources) {
    return std::make_unique<TextView>(resources);
}

Error releaseFiles(const std::vector<std::string> &paths, const std::vector<stdfs::path> &over,
                   std::unique_ptr<Archive> &out) {
    auto resources = std::make_unique<Resources>();
    for (const std::string &path : paths)
        resources->addGamePath(path);
    for (const stdfs::path &folder : over)
        resources->addTopFolder(folder);
    out = std::make_unique<OwningView>(std::move(resources));
    return Error::success();
}

Error translateFiles(Resources &resources, const ContentSession *session, const stdfs::path &packFolder,
                     const stdfs::path &folder, std::vector<std::string> *log) {
    std::unique_ptr<Archive> translated = textFiles(resources);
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
    if (lettering.adapter) {
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*lettering.adapter, made))
            return e;
        resources.useLettering(std::move(lettering), std::move(made));
    }
    // A profile with no translation: the files as they are.
    if (translated.get() == untranslated)
        return Error::success();
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    const std::unique_ptr<Archive> game = textFiles(resources);
    bool any = false;
    // The labels: CCR.ALL made again of each dialogue's, CCR.LST of where
    // each starts, and the end.
    std::vector<uint8_t> all;
    std::vector<uint8_t> lst;
    bool labelsChanged = false;
    if (const auto ccr = LstArchive::open(resources.getSearchSet(), "CCR")) {
        for (uint32_t i = 0; i < ccr->size(); i++) {
            const uint32_t at = uint32_t(all.size());
            lst.insert(lst.end(), {uint8_t(at), uint8_t(at >> 8), uint8_t(at >> 16), uint8_t(at >> 24)});
            const auto entry = ccr->getEntry(i);
            std::vector<uint8_t> bytes(entry->data(), entry->data() + entry->size());
            if (i < uint32_t(kNumDialogues)) {
                std::vector<uint8_t> shownBytes;
                const std::string member = normalizeArchiveName(std::string(kLabelsPrefix) + getDialogueName(int(i)));
                if (!translated->read(member, shownBytes) && shownBytes != bytes) {
                    bytes = std::move(shownBytes);
                    labelsChanged = true;
                }
            }
            all.insert(all.end(), bytes.begin(), bytes.end());
        }
        const uint32_t end = uint32_t(all.size());
        lst.insert(lst.end(), {uint8_t(end), uint8_t(end >> 8), uint8_t(end >> 16), uint8_t(end >> 24)});
    }
    if (labelsChanged) {
        if (Error e = writeFile(folder / "CCR.ALL", all))
            return e;
        if (Error e = writeFile(folder / "CCR.LST", lst))
            return e;
        any = true;
    }
    // The text files and the fonts, under the names the game reads them by.
    for (const std::string &name : game->list()) {
        if (name.starts_with(kLabelsPrefix) || name.starts_with(kLinesPrefix) || name.starts_with(kClipsPrefix) ||
            name.starts_with(kScriptsPrefix) || name.starts_with(kDialogueNamesPrefix) ||
            name.starts_with(kHotspotNamesPrefix))
            continue;
        std::vector<uint8_t> bytes;
        std::vector<uint8_t> original;
        if (translated->read(name, bytes) || (!game->read(name, original) && original == bytes))
            continue;
        if (Error e = writeFile(folder / stdfs::path(text::toUpper(name)), bytes))
            return e;
        any = true;
    }
    if (any)
        resources.addTopFolder(folder);
    return Error::success();
}

void readShownLines(std::string_view file, std::map<std::string, std::string> &out) {
    for (std::string line : text::split(file, '\n')) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t tab = line.find('\t');
        if (tab != std::string::npos)
            out[line.substr(0, tab)] = line.substr(tab + 1);
    }
}

} // namespace reluva::stharbinger
