// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/words.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/platformer/formats/text_file.h"
#include "graphics/font.h"

#include <algorithm>
#include <map>
#include <set>

namespace reluva::platformer {

namespace {

// The key of a language's name for itself.
constexpr const char *kLanguageKey = "language";

// Rooms on the 320-pixel screen, in characters: a menu's panel and a window take 48 at most, a menu's item 45 after
// its pointer, a line across the screen 53. Where a placeholder's value is long (a level's name), its room is less.
constexpr WordSpec kWords[] = {
    {kLanguageKey, "English", 16},

    {"title.by", "by {author}", 20},
    {"title.press_key", "Press a Key", 53},
    {"title.demo", "Demo", 53},

    {"menu.main", "Main Menu", 48},
    {"menu.resume", "Return to Game", 45},
    {"menu.new_game", "New Game", 45},
    {"menu.load", "Load Game", 45},
    {"menu.save", "Save Game", 45},
    {"menu.options", "Options", 45},
    {"menu.controls", "Controls", 45},
    {"menu.story", "Story", 45},
    {"menu.scores", "High Scores", 45},
    {"menu.editor", "Level Editor", 45},
    {"menu.end_game", "End Game", 45},
    {"menu.quit", "Quit", 45},
    {"menu.players", "How Many Players?", 48},
    {"menu.one_player", "One Player", 45},
    {"menu.two_players", "Two Players", 45},
    {"menu.difficulty", "Choose a Difficulty", 48},
    {"menu.episode", "Choose an Episode", 48},
    {"episode.finished", "Finished", 12},
    {"episode.locked", "Locked", 12},
    {"episode.needs", "Finish {episode} first.", 0},
    {"menu.no", "No", 45},
    {"menu.yes", "Yes", 45},
    {"confirm.end", "End This Game?", 48},
    {"confirm.quit", "Quit the Game?", 48},
    {"confirm.load_over", "Load It and End This Game?", 48},
    {"confirm.save_over", "Save Over This Saved Game?", 48},
    {"died.title", "You didn't make it past {level}", 30},
    {"died.try_again", "Try Again", 45},
    {"died.to_map", "Back to the Map", 45},

    // A saved game's date takes 16 of its line, and the name typed is 16 at most.
    {"slots.empty", "Empty", 27},
    {"slots.saved_game", "Saved Game", 16},
    {"save.summary", "{place}, {difficulty}, score {score}", 25},
    {"save.summary_two", "{place}, {difficulty}, 2 players, score {score}", 25},
    {"save.in_episode", "{episode}, {summary}", 4},

    {"skill.easy", "Easy", 12},
    {"skill.normal", "Normal", 12},
    {"skill.hard", "Hard", 12},

    // Options' items are "name: value", the longest value a language's name.
    {"options.item", "{name}: {value}", 4},
    {"options.sound", "Sound", 25},
    {"options.music", "Music", 25},
    {"options.sound_effects", "Sound Effects", 25},
    {"options.score_box", "Score Box", 25},
    {"options.speed", "Game Speed", 25},
    {"options.endless", "Lives Never Run Out", 25},
    {"options.key_symbols", "Key Symbols", 25},
    {"options.fades", "Screen Fades", 25},
    {"options.shake", "Screen Shake", 25},
    {"options.timer", "Level Timer", 25},
    {"options.effects", "Weather and Dark", 25},
    {"options.language", "Language", 25},
    {"options.on", "On", 16},
    {"options.off", "Off", 16},
    {"options.reduced", "Reduced", 16},
    {"options.sound_card", "Sound Card", 16},
    {"options.pc_speaker", "PC Speaker", 16},
    {"options.percent", "{percent}%", 12},

    {"message.more", "({page} of {pages}: a key reads on)", 40},
    {"message.cant_load", "That saved game can't be loaded.", 0},
    {"message.saved", "Game saved.", 0},
    {"message.not_saved", "The game couldn't be saved.", 0},
    {"message.in_wall", "The game can't be saved with a player inside a wall: they would be stuck there.", 0},
    {"message.first_level", "This game's first level, {level}, can't be read.", 0},
    {"message.no_level", "The level {level} can't be read.", 0},
    {"message.no_map", "The map {map} can't be read.", 0},
    {"message.changed", "This level has been changed since the game was saved, so it starts again from its beginning.",
     0},
    {"message.assisted_won",
     "Well done! Lives Never Run Out kept this game going, so its score of {score} isn't put in the high scores.", 0},
    {"message.assisted_lost",
     "Game over. Lives Never Run Out kept this game going, so its score of {score} isn't put in the high scores.", 0},
    {"message.cheated_won",
     "Well done! Cheats were used in this game, so its score of {score} isn't put in the high scores.", 0},
    {"message.cheated_lost",
     "Game over. Cheats were used in this game, so its score of {score} isn't put in the high scores.", 0},
    {"message.game_over", "Game Over", 0},

    {"cheat.supplies", "Cheat: full shots and a key of each colour", 53},
    {"cheat.lives", "Cheat: {lives} more lives", 53},
    {"cheat.skip", "Cheat: level skipped", 53},
    {"debug.god", "God Mode: {value}", 53},
    {"debug.no_clip", "No-Clip: {value}", 53},
    {"debug.no_clip_wall", "No-Clip stays on inside a wall", 53},
    {"debug.boxes", "Collision Boxes: {value}", 53},
    {"debug.give", "Every key, full shots and every ability", 53},
    {"debug.levels", "Go to a Level", 48},

    {"prompt.save_name", "Name the saved game:", 48},
    {"prompt.score_won", "Well done! Your name for the high scores:", 48},
    {"prompt.score_lost", "Game over. Your name for the high scores:", 48},
    {"prompt.scores_won", "Well done! Your names for the high scores:", 48},
    {"prompt.scores_lost", "Game over. Your names for the high scores:", 48},
    {"name.player", "Player", 16},
    {"scores.episode", "High Scores: {episode}", 30},
    {"scores.episodes", "(left and right: the other episodes)", 40},

    {"ending.title", "The End", 48},
    {"ending.done", "Well done: you have finished {title}!", 0},
    {"text.pages_more", "(page {page} of {pages}, up and down to read on)", 40},
    {"text.pages", "(page {page} of {pages})", 40},
    {"text.pages_short", "({page} of {pages})", 14},
    {"text.lines_more", "({line} of {lines}: up and down to read on)", 40},

    {"card.entering", "Entering", 48},
    {"card.back_in", "Back in", 48},
    {"entrance.done", "Done", 12},

    // The status window's and Level Done's labels make a column as wide as the widest; their values follow.
    {"status.title", "Status", 48},
    {"status.in", "In {level}", 30},
    {"status.on_map", "On the map: {level}", 30},
    {"label.score", "Score", 16},
    {"label.extra_life", "Extra life", 16},
    {"label.lives", "Lives", 16},
    {"label.shots", "Shots", 16},
    {"label.drops", "Drops", 16},
    {"label.keys", "Keys", 16},
    {"label.abilities", "Abilities", 16},
    {"label.secrets", "Secrets", 16},
    {"label.time", "Time", 16},
    {"label.best", "Best", 16},
    {"label.difficulty", "Difficulty", 16},
    {"label.player", "Player {player}", 15},
    {"label.players", "Players", 16},
    {"label.items", "Items", 16},
    {"label.bonus", "Bonus", 16},
    {"value.of", "{count} of {total}", 14},
    // A game's with health, weapons or boosts alone.
    {"label.health", "Health", 16},
    {"label.health_of", "Health {player}", 16},
    {"label.boost", "Boost", 16},
    {"value.unlimited", "Unlimited", 14},
    {"value.boost", "{boost}, {seconds} s", 30},
    {"boost.invincible", "invincible", 14},
    {"boost.jump", "high jump", 14},
    {"boost.speed", "speed", 14},
    {"boost.points", "double points", 14},
    // A level's with a Bonus Word alone: its letters taken, each to take a '_'.
    {"label.letters", "Letters", 16},
    {"value.letters_broken", "{letters}, out of order", 30},
    {"value.letters_spelt", "{letters}, spelt", 30},
    {"status.playing", "Playing", 30},
    {"status.out_checkpoint", "Out, back at a checkpoint", 30},
    {"status.out_life", "Out, back with a life", 30},
    {"status.two", "Two", 30},
    {"colour.red", "red", 6},
    {"colour.blue", "blue", 6},
    {"colour.green", "green", 6},
    {"colour.yellow", "yellow", 6},
    // The status window's abilities had, all three between commas after the labels' column: 19 together.
    {"ability.swim", "swim", 5},
    {"ability.pogo", "pogo", 5},
    {"ability.shoot", "shoot", 5},
    {"ability.none", "none", 19},
    {"tally.title", "Level Done", 48},
    {"tally.new_best", "New Best", 16},

    {"hud.player1", "1UP", 6},
    {"hud.player2", "2UP", 6},

    // The Controls page: a column of the actions, then what each is bound to, 48 across.
    {"controls.playing", "Playing", 48},
    {"controls.player2", "Player 2, in a Two-Player Game", 48},
    {"controls.menus", "In the Menus", 48},
    {"controls.not_bound", "Not Bound", 24},
    {"control.left", "Walk Left", 20},
    {"control.right", "Walk Right", 20},
    {"control.up", "Look Up and Use", 20},
    {"control.down", "Look Down", 20},
    {"control.jump", "Jump", 20},
    {"control.pogo", "Pogo Stick", 20},
    {"control.shoot", "Shoot", 20},
    {"control.weapon", "Next Weapon", 20},
    {"control.item", "Use Item", 20},
    {"control.next_item", "Next Item", 20},
    {"control.status", "Status Window", 20},
    {"control.menu", "Main Menu", 20},
    {"control.menu_up", "Up", 20},
    {"control.menu_down", "Down", 20},
    {"control.menu_left", "Left", 20},
    {"control.menu_right", "Right", 20},
    {"control.accept", "Choose", 20},
    {"control.back", "Back", 20},
};

const std::map<std::string_view, size_t> &wordIndex() {
    static const std::map<std::string_view, size_t> kIndex = [] {
        std::map<std::string_view, size_t> index;
        for (size_t i = 0; i < std::size(kWords); ++i)
            index.emplace(kWords[i].key, i);
        return index;
    }();
    return kIndex;
}

bool nameLetter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

// The text with its placeholders left out, as Check measures it against its room.
std::string withoutPlaceholders(std::string_view text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '{') {
            size_t end = i + 1;
            while (end < text.size() && nameLetter(text[end]))
                ++end;
            if (end > i + 1 && end < text.size() && text[end] == '}') {
                i = end;
                continue;
            }
        }
        out += text[i];
    }
    return out;
}

bool languageCode(std::string_view code) {
    return !code.empty() && code.size() <= 16 &&
           std::ranges::all_of(code, [](char c) { return nameLetter(c) || c == '-'; });
}

// The game's lang/ files that name a language, by code, each once, ordered by code; and the names of those that
// don't, for Check.
std::map<std::string, std::filesystem::path> langFiles(const std::filesystem::path &gameDir,
                                                       std::vector<std::string> *unused = nullptr) {
    std::map<std::string, std::filesystem::path> files;
    const auto dir = fs::findDirectory(gameDir, kLangFolder);
    if (!dir)
        return files;
    std::error_code ec;
    std::vector<std::filesystem::path> entries;
    for (const auto &entry : std::filesystem::directory_iterator(*dir, ec))
        if (entry.is_regular_file(ec))
            entries.push_back(entry.path());
    std::stable_sort(entries.begin(), entries.end());
    for (const std::filesystem::path &path : entries) {
        const std::string code = text::toLower(path.stem().string());
        if (text::toLower(path.extension().string()) != ".txt" || !languageCode(code)) {
            if (unused)
                unused->push_back(path.filename().string());
        } else if (!files.emplace(code, path).second && unused) {
            unused->push_back(path.filename().string());
        }
    }
    return files;
}

std::string langFileName(const std::filesystem::path &path) {
    return std::string(kLangFolder) + "/" + path.filename().string();
}

// A line's description in a problem: the file's name and the line's number.
std::string fileLine(const std::string &file, int line) {
    return file + " line " + std::to_string(line);
}

} // namespace

std::span<const WordSpec> wordSpecs() {
    return kWords;
}

std::vector<std::string> placeholders(std::string_view text) {
    std::vector<std::string> names;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '{')
            continue;
        size_t end = i + 1;
        while (end < text.size() && nameLetter(text[end]))
            ++end;
        if (end > i + 1 && end < text.size() && text[end] == '}') {
            names.emplace_back(text.substr(i + 1, end - i - 1));
            i = end;
        }
    }
    return names;
}

std::span<const BuiltInLanguage> engineLanguages() {
    return {};
}

Words::Words() {
    _texts.reserve(std::size(kWords));
    for (const WordSpec &spec : kWords)
        _texts.emplace_back(spec.english);
}

const Words &Words::english() {
    static const Words kEnglishWords;
    return kEnglishWords;
}

std::string Words::name() const {
    return say(kLanguageKey);
}

std::string Words::say(std::string_view key) const {
    const auto it = wordIndex().find(key);
    // A key the engine hasn't is the engine's own mistake: shown as it is, it's seen.
    return it != wordIndex().end() ? _texts[it->second] : std::string(key);
}

std::string Words::say(std::string_view key,
                       std::initializer_list<std::pair<std::string_view, std::string>> values) const {
    const std::string text = say(key);
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '{') {
            size_t end = i + 1;
            while (end < text.size() && nameLetter(text[end]))
                ++end;
            const std::string_view name = std::string_view(text).substr(i + 1, end - i - 1);
            const auto value = std::ranges::find_if(values, [&](const auto &v) { return v.first == name; });
            if (end < text.size() && text[end] == '}' && value != values.end()) {
                out += value->second;
                i = end;
                continue;
            }
        }
        out += text[i];
    }
    return out;
}

std::vector<std::string> Words::read(std::string_view text, const std::string &file, const std::string &code) {
    std::vector<std::string> problems;
    std::vector<TextSection> sections;
    if (const Error e = splitSections(text, sections, 1u << 20)) {
        problems.push_back(file + " can't be read, so it's left out: " + e.message);
        return problems;
    }
    _code = code;
    std::vector<std::string> keys;
    for (const WordSpec &spec : kWords)
        keys.emplace_back(spec.key);
    std::set<std::string> given;
    for (const TextSection &section : sections) {
        if (section.name != "words") {
            problems.push_back(fileLine(file, section.line) + ": the section [" + section.name +
                               "] isn't one the engine reads; its words are in [words]");
            continue;
        }
        for (size_t i = 0; i < section.lines.size(); ++i) {
            const int line = section.lineNumbers[i];
            std::string key;
            std::string words;
            if (!keyValue(section.lines[i], key, words)) {
                problems.push_back(fileLine(file, line) + ": not a \"key = words\" line");
                continue;
            }
            const auto it = wordIndex().find(key);
            if (it == wordIndex().end()) {
                const std::string near = nearestName(key, keys);
                problems.push_back(fileLine(file, line) + ": " + key + " isn't one of the engine's words" +
                                   (near.empty() ? "" : "; did you mean " + near + "?"));
                continue;
            }
            const WordSpec &spec = kWords[it->second];
            // The same names, each as often as it is in English, in any order.
            std::vector<std::string> want = placeholders(spec.english);
            std::vector<std::string> have = placeholders(words);
            std::ranges::stable_sort(want);
            std::ranges::stable_sort(have);
            if (want != have) {
                std::string names;
                for (const std::string &name : placeholders(spec.english))
                    names += (names.empty() ? "" : ", ") + ("{" + name + "}");
                problems.push_back(fileLine(file, line) + ": " + key + " has to have " +
                                   (names.empty() ? std::string("no placeholders") : names) +
                                   ", as its English has; English is shown");
                continue;
            }
            if (words.empty()) {
                problems.push_back(fileLine(file, line) + ": " + key + " has no words; English is shown");
                continue;
            }
            if (!given.insert(key).second)
                problems.push_back(fileLine(file, line) + ": " + key + " is given again; this one is used");
            _texts[it->second] = words;
        }
    }
    return problems;
}

std::vector<Language> gameLanguages(const std::filesystem::path &gameDir, std::span<const BuiltInLanguage> builtIn) {
    std::set<std::string> codes;
    for (const BuiltInLanguage &language : builtIn)
        codes.insert(language.code);
    // A game's file that can't be split into sections offers nothing.
    for (const auto &[code, path] : langFiles(gameDir)) {
        std::string text;
        std::vector<TextSection> sections;
        if (readText(path, text, 1u << 20) && !splitSections(text, sections, 1u << 20))
            codes.insert(code);
    }
    codes.erase(kEnglish);
    std::vector<Language> out = {{kEnglish, loadWords(gameDir, kEnglish, builtIn).name()}};
    for (const std::string &code : codes)
        out.push_back({code, loadWords(gameDir, code, builtIn).name()});
    return out;
}

Words loadWords(const std::filesystem::path &gameDir, const std::string &code, std::span<const BuiltInLanguage> builtIn,
                std::vector<std::string> *problems) {
    Words words;
    const auto files = langFiles(gameDir);
    const auto readFile = [&](const std::string &as) {
        const auto file = files.find(as);
        if (file == files.end())
            return;
        std::string text;
        std::vector<std::string> found;
        if (!readText(file->second, text, 1u << 20))
            found.push_back(langFileName(file->second) + " can't be read, so it's left out");
        else
            found = words.read(text, langFileName(file->second), as);
        if (problems)
            problems->insert(problems->end(), found.begin(), found.end());
    };
    readFile(kEnglish);
    if (code == kEnglish)
        return words;
    const auto engine = std::ranges::find_if(builtIn, [&](const BuiltInLanguage &l) { return code == l.code; });
    if (engine == builtIn.end() && !files.contains(code))
        return words;
    // The language's own name isn't English's, even where the game's en.txt renames English.
    words.read(std::string("[words]\nlanguage=") + code + "\n", "", code);
    if (engine != builtIn.end()) {
        const std::vector<std::string> found = words.read(engine->text, engine->code, code);
        if (problems)
            problems->insert(problems->end(), found.begin(), found.end());
    }
    readFile(code);
    return words;
}

std::vector<std::string> languageProblems(const std::filesystem::path &gameDir) {
    std::vector<std::string> problems;
    std::vector<std::string> unused;
    const auto files = langFiles(gameDir, &unused);
    for (const std::string &name : unused)
        problems.push_back(std::string(kLangFolder) + "/" + name +
                           " isn't used: a language's file is named by its code, up to 16 letters, digits, - and _, "
                           "then .txt, each code once");
    for (const auto &[code, path] : files) {
        const std::string file = langFileName(path);
        std::string text;
        if (!readText(path, text, 1u << 20)) {
            problems.push_back(file + " can't be read, so it's left out");
            continue;
        }
        Words words;
        for (std::string &problem : words.read(text, file, code))
            problems.push_back(std::move(problem));
        std::vector<TextSection> sections;
        if (splitSections(text, sections, 1u << 20))
            continue;
        // Each line's words as read, now that the bad ones are left out: what they'd look like, and whether they fit.
        for (const TextSection &section : sections) {
            if (section.name != "words")
                continue;
            for (size_t i = 0; i < section.lines.size(); ++i) {
                std::string key;
                std::string value;
                const auto it = keyValue(section.lines[i], key, value) ? wordIndex().find(key) : wordIndex().end();
                if (it == wordIndex().end() || words.say(key) != value)
                    continue;
                const WordSpec &spec = kWords[it->second];
                const std::string where = fileLine(file, section.lineNumbers[i]) + ": " + key;
                std::string unlike;
                std::set<uint32_t> seen;
                for (size_t c = 0; c < value.size();) {
                    const uint32_t cp = text::nextUtf8(value, c);
                    const uint32_t drawn = font::drawnAs(cp);
                    if (drawn == cp || !seen.insert(cp).second)
                        continue;
                    std::string shown;
                    shown += char(drawn);
                    unlike += (unlike.empty() ? "" : ", ") + text::format("U+%04X as '%s'", cp, shown.c_str());
                }
                if (!unlike.empty())
                    problems.push_back(where + " has characters the engine's font hasn't, drawn otherwise: " + unlike);
                const size_t length = font::length(withoutPlaceholders(value));
                if (spec.room > 0 && length > size_t(spec.room))
                    problems.push_back(where + " is too long for its place: " + std::to_string(length) +
                                       " characters, without its placeholders, where " + std::to_string(spec.room) +
                                       " fit");
            }
        }
    }
    return problems;
}

std::string englishWordsFile() {
    std::string out = "# The engine's own words in English, to translate: a game's lang/<code>.txt\n"
                      "# (docs/engines/platformer/formats/lang.md). Keep each {placeholder}; \"room\"\n"
                      "# is the most characters that fit, placeholders left out, 0 for words that wrap.\n"
                      "[words]\n";
    for (const WordSpec &spec : kWords)
        out += text::format("# room %d\n%s = %s\n", spec.room, spec.key, spec.english);
    return out;
}

} // namespace reluva::platformer
