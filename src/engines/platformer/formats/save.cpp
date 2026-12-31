// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/save.h"

#include "common/text.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/text_file.h"
#include "graphics/font.h"

#include <charconv>

namespace reluva::platformer {

namespace {

bool parseBig(std::string_view text, int64_t &out) {
    const char *end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, out);
    return ec == std::errc() && ptr == end && !text.empty() && out >= 0 && out < (int64_t(1) << 50);
}

// A name or place, as kept: its first 40 characters, cut between characters.
std::string kept(std::string_view text) {
    return std::string(text.substr(0, text::utf8PrefixBytes(text, 40)));
}

bool parseFlag(std::string_view text, bool &out) {
    out = text == "1";
    return text == "0" || text == "1";
}

// Whether it's "<level>#<x>,<y>": a goal item, by its level's file and its tile.
bool goalItem(std::string_view name) {
    const size_t hash = name.find('#');
    const size_t comma = name.find(',', hash);
    int x = 0;
    int y = 0;
    return comma != std::string_view::npos && plainFileName(name.substr(0, hash)) &&
           parseNumber(name.substr(hash + 1, comma - hash - 1), x, 0, kMaxLevelSize - 1) &&
           parseNumber(name.substr(comma + 1), y, 0, kMaxLevelSize - 1);
}

// Names between `separator`s, each one that `valid` takes.
std::set<std::string> parseList(const std::string &value, char separator, bool (*valid)(std::string_view), bool &good) {
    std::set<std::string> out;
    for (const std::string &item : text::split(value, separator)) {
        const std::string name = text::trim(item);
        if (name.empty())
            continue;
        good = good && valid(name);
        out.insert(name);
    }
    return out;
}

// "<name>:<count>" between commas: the weapons had and their shots, or the items carried and how many.
bool parseCounts(const std::string &value, std::map<std::string, int> &out) {
    out.clear();
    for (const std::string &item : text::split(value, ',')) {
        const std::string entry = text::trim(item);
        if (entry.empty())
            continue;
        const size_t colon = entry.find(':');
        int shots = 0;
        if (colon == std::string::npos || !enemyTypeName(entry.substr(0, colon)) ||
            !parseNumber(entry.substr(colon + 1), shots, 0, 99))
            return false;
        out[entry.substr(0, colon)] = shots;
    }
    return true;
}

std::string writeList(const std::set<std::string> &items, char separator) {
    std::string out;
    for (const std::string &item : items) {
        if (!out.empty())
            out += separator;
        out += item;
    }
    return out;
}

} // namespace

Error parseProgress(std::string_view text, Progress &out) {
    out = Progress();
    std::vector<TextSection> sections;
    if (Error err = splitSections(text, sections, kMaxSaveBytes))
        return err;
    if (sections.empty() || sections[0].name != "saved game")
        return Error::fail("it isn't a saved game");
    Progress p;
    const TextSection &s = sections[0];
    for (size_t i = 0; i < s.lines.size(); ++i) {
        std::string key;
        std::string value;
        if (!keyValue(s.lines[i], key, value))
            return Error::fail(text::format("line %d: a value is key=value", s.lineNumbers[i]));
        bool good = true;
        if (key == "name")
            p.name = kept(value);
        else if (key == "episode")
            good = (p.episode = value).empty() || enemyTypeName(value);
        else if (key == "skill")
            good = parseNumber(value, p.skill, 0, 2);
        else if (key == "players")
            good = parseNumber(value, p.players, 1, 2);
        else if (key == "score")
            good = parseBig(value, p.score);
        else if (key == "next_life")
            good = parseBig(value, p.nextLife);
        else if (key == "lives")
            good = parseNumber(value, p.lives, 0, 99);
        else if (key == "ammo")
            good = parseNumber(value, p.ammo, 0, 99);
        else if (key == "drops")
            good = parseNumber(value, p.drops, 0, 100000);
        else if (key == "goals")
            good = parseNumber(value, p.goals, 0, 100000);
        else if (key == "abilities")
            good = parseAbilities(value, p.abilities);
        else if (key == "health_ups")
            good = parseNumber(value, p.healthUps, 0, 99);
        else if (key == "weapons")
            good = parseCounts(value, p.weapons);
        else if (key == "weapon" || key == "weapon2")
            good = enemyTypeName(p.weapon[key == "weapon" ? 0 : 1] = value);
        else if (key == "items")
            good = parseCounts(value, p.items);
        else if (key == "item" || key == "item2")
            good = enemyTypeName(p.item[key == "item" ? 0 : 1] = value);
        else if (key == "map")
            good = (p.map = value).empty() || plainFileName(value);
        else if (key == "map_x")
            good = parseNumber(value, p.mapX, 0, 1 << 20);
        else if (key == "map_y")
            good = parseNumber(value, p.mapY, 0, 1 << 20);
        else if (key == "level")
            good = (p.level = value).empty() || plainFileName(value);
        else if (key == "place")
            p.place = kept(value);
        else if (key == "assisted")
            good = parseFlag(value, p.assisted);
        else if (key == "cheated")
            good = parseFlag(value, p.cheated);
        else if (key == "done")
            p.done = parseList(value, ',', plainFileName, good);
        else if (key == "taken")
            p.taken = parseList(value, ' ', goalItem, good);
        else if (key == "saved")
            good = parseBig(value, p.saved);
        if (!good)
            return Error::fail(
                text::format("line %d: %s can't be \"%s\"", s.lineNumbers[i], key.c_str(), value.c_str()));
    }
    if (p.map.empty() && p.level.empty())
        return Error::fail("it says neither the map nor the level it was saved in");
    // Whether a state can be used is the world's to say, as it reads it.
    for (const TextSection &section : sections) {
        if (section.name == "level state" && !p.level.empty())
            p.levelState = section.lines;
        else if (section.name == "checkpoint state" && !p.level.empty())
            p.checkpointState = section.lines;
        else if (section.name == "map state" && p.level.empty())
            p.mapState = section.lines;
    }
    out = std::move(p);
    return Error::success();
}

std::string writeProgress(const Progress &p) {
    std::string out = "# A saved game of a Reluva platformer game (docs/engines/platformer/formats/sav.md).\n"
                      "[saved game]\n";
    out += "name=" + kept(p.name) + "\n";
    // Written only in a game of episodes: one without has no word of them.
    if (!p.episode.empty())
        out += "episode=" + p.episode + "\n";
    out += text::format("skill=%d\nscore=%lld\nnext_life=%lld\nlives=%d\nammo=%d\ndrops=%d\ngoals=%d\n", p.skill,
                        static_cast<long long>(p.score), static_cast<long long>(p.nextLife), p.lives, p.ammo, p.drops,
                        p.goals);
    // Written for two alone: a one-player game's file has no word of it; and the same for abilities found.
    if (p.players == 2)
        out += "players=2\n";
    if (p.abilities != 0)
        out += "abilities=" + abilityNames(p.abilities) + "\n";
    // Only in a game with Health Ups and weapons, and only once one is had.
    if (p.healthUps != 0)
        out += text::format("health_ups=%d\n", p.healthUps);
    if (!p.weapons.empty()) {
        std::string list;
        for (const auto &[name, shots] : p.weapons)
            list += (list.empty() ? "" : ",") + text::format("%s:%d", name.c_str(), shots);
        out += "weapons=" + list + "\n";
    }
    for (int i = 0; i < 2; ++i)
        if (!p.weapon[size_t(i)].empty())
            out += (i == 0 ? "weapon=" : "weapon2=") + p.weapon[size_t(i)] + "\n";
    // Only in a game with items, and only once one is carried.
    if (!p.items.empty()) {
        std::string list;
        for (const auto &[name, count] : p.items)
            list += (list.empty() ? "" : ",") + text::format("%s:%d", name.c_str(), count);
        out += "items=" + list + "\n";
    }
    for (int i = 0; i < 2; ++i)
        if (!p.item[size_t(i)].empty())
            out += (i == 0 ? "item=" : "item2=") + p.item[size_t(i)] + "\n";
    if (!p.map.empty())
        out += text::format("map=%s\nmap_x=%d\nmap_y=%d\n", p.map.c_str(), p.mapX, p.mapY);
    if (!p.level.empty())
        out += "level=" + p.level + "\n";
    if (!p.place.empty())
        out += "place=" + kept(p.place) + "\n";
    out += "done=" + writeList(p.done, ',') + "\n";
    out += "taken=" + writeList(p.taken, ' ') + "\n";
    out += text::format("assisted=%d\n", int(p.assisted));
    // Written only when it was: a game played without has no word of cheats.
    if (p.cheated)
        out += "cheated=1\n";
    out += text::format("saved=%lld\n", static_cast<long long>(p.saved));
    for (const auto &[name, lines] :
         {std::pair{"level state", &p.levelState}, {"checkpoint state", &p.checkpointState}}) {
        if (p.level.empty() || lines->empty())
            continue;
        out += std::string("\n[") + name + "]\n";
        for (const std::string &line : *lines)
            out += line + "\n";
    }
    if (p.level.empty() && !p.mapState.empty()) {
        out += "\n[map state]\n";
        for (const std::string &line : p.mapState)
            out += line + "\n";
    }
    return out;
}

const char *skillName(int skill) {
    return skill == 0 ? "Easy" : skill == 2 ? "Hard" : "Normal";
}

std::string skillWord(int skill, const Words &words) {
    return words.say(skill == 0 ? "skill.easy" : skill == 2 ? "skill.hard" : "skill.normal");
}

std::string progressSummary(const Progress &p, size_t characters, const Words &words, const std::string &episode) {
    std::string place = !p.place.empty() ? p.place : !p.level.empty() ? p.level : p.map;
    const char *key = p.players == 2 ? "save.summary_two" : "save.summary";
    const auto said = [&](const std::string &where) {
        const std::string summary = words.say(
            key, {{"place", where}, {"difficulty", skillWord(p.skill, words)}, {"score", std::to_string(p.score)}});
        return episode.empty() ? summary : words.say("save.in_episode", {{"episode", episode}, {"summary", summary}});
    };
    // The place gives way, so that the score, which tells the slots apart, still shows.
    const size_t rest = font::length(said(""));
    const size_t room = characters > rest + 3 ? characters - rest : 3;
    if (characters > 0 && text::utf8PrefixBytes(place, room) < place.size())
        place = place.substr(0, text::utf8PrefixBytes(place, room - 3)) + "...";
    return said(place);
}

std::filesystem::path saveFile(const std::filesystem::path &savePath, int slot) {
    return savePath / "saves" / ("slot" + std::to_string(slot) + ".sav");
}

std::filesystem::path episodeFile(const std::filesystem::path &savePath, const std::string &name,
                                  const std::string &episode) {
    return savePath / (name + (episode.empty() ? std::string() : "-" + episode) + ".txt");
}

std::set<std::string> parseFinished(std::string_view text) {
    // A line at a time, not splitSections, which refuses the whole file for one bad line: what it loses would be
    // written over, and the episodes it names locked again, the next time one is finished.
    std::set<std::string> out;
    bool finished = false;
    if (text.starts_with("\xEF\xBB\xBF"))
        text.remove_prefix(3);
    for (const std::string &part : text::split(text.substr(0, std::min<size_t>(text.size(), 1u << 16)), '\n')) {
        const std::string line = text::trim(part);
        if (line.starts_with("["))
            finished = line == "[finished]";
        else if (finished && enemyTypeName(line))
            out.insert(line);
    }
    return out;
}

std::string writeFinished(const std::set<std::string> &episodes) {
    std::string out = "# The episodes of a Reluva platformer game finished, by their ids.\n[finished]\n";
    for (const std::string &id : episodes)
        out += id + "\n";
    return out;
}

std::vector<HighScore> parseHighScores(std::string_view text) {
    std::vector<HighScore> out;
    std::vector<TextSection> sections;
    if (splitSections(text, sections, 1u << 16))
        return out;
    for (const TextSection &s : sections) {
        if (s.name != "scores")
            continue;
        for (const std::string &line : s.lines) {
            // <score> <goals> <name...>
            std::vector<std::string> words;
            HighScore h;
            if (!splitWords(line, words) || words.size() != 3 || !parseBig(words[0], h.score) ||
                !parseNumber(words[1], h.goals, 0, 100000))
                continue;
            h.name = words[2].substr(0, 24);
            if (int(out.size()) < kHighScores)
                out.push_back(h);
        }
    }
    return out;
}

std::string writeHighScores(const std::vector<HighScore> &scores) {
    std::string out = "# The best scores of a Reluva platformer game: <score> <goals> <name>.\n[scores]\n";
    for (const HighScore &h : scores)
        out += text::format("%lld %d %s\n", static_cast<long long>(h.score), h.goals, quoteWord(h.name).c_str());
    return out;
}

int highScorePlace(const std::vector<HighScore> &scores, int64_t score) {
    if (score <= 0)
        return -1;
    for (size_t i = 0; i < scores.size(); ++i)
        if (score > scores[i].score)
            return int(i);
    return int(scores.size()) < kHighScores ? int(scores.size()) : -1;
}

} // namespace reluva::platformer
