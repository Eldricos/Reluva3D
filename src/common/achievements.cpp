// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/achievements.h"
#include "common/config.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <set>
#include <utility>

namespace reluva::achievements {

namespace {

constexpr std::array<std::pair<std::string_view, Test>, 8> kTests = {{{"=", Test::kEqual},
                                                                      {"!=", Test::kNotEqual},
                                                                      {"<", Test::kLess},
                                                                      {"<=", Test::kLessOrEqual},
                                                                      {">", Test::kGreater},
                                                                      {">=", Test::kGreaterOrEqual},
                                                                      {"becomes", Test::kBecomes},
                                                                      {"reaches", Test::kReaches}}};

// Ids and facts are typed in files and kept in others: a small alphabet
// keeps them clear of both files' own punctuation.
bool validName(std::string_view name, std::string_view punctuation) {
    return !name.empty() && std::all_of(name.begin(), name.end(), [&](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || punctuation.find(c) != std::string_view::npos;
    });
}

template<typename Number>
bool parseNumber(std::string_view text, Number &out) {
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    return error == std::errc() && end == text.data() + text.size();
}

std::vector<std::string> words(std::string_view text) {
    std::vector<std::string> out;
    for (std::string &word : text::split(text, ' '))
        if (!word.empty())
            out.push_back(std::move(word));
    return out;
}

std::string parseWhen(std::string_view text, std::vector<std::string> &facts, std::vector<Condition> &out) {
    const std::vector<std::string> parts = words(text);
    // "<fact> <test> <number>", with an "and" between one and the next.
    for (size_t i = 0; i < parts.size(); i += 4) {
        if (parts.size() - i < 3)
            return "a condition is \"<fact> <test> <number>\"";
        Condition condition;
        if (!validName(parts[i], ".-"))
            return "\"" + parts[i] + "\" isn't a fact's name";
        const auto test =
            std::find_if(kTests.begin(), kTests.end(), [&](const auto &entry) { return entry.first == parts[i + 1]; });
        if (test == kTests.end())
            return "\"" + parts[i + 1] + "\" isn't a test";
        condition.test = test->second;
        if (!parseNumber(parts[i + 2], condition.number))
            return "\"" + parts[i + 2] + "\" isn't a whole number";
        if (parts.size() - i > 3 && (parts[i + 3] != "and" || parts.size() - i == 4))
            return "conditions are joined by \"and\"";
        const auto known = std::find(facts.begin(), facts.end(), parts[i]);
        condition.fact = size_t(known - facts.begin());
        if (known == facts.end())
            facts.push_back(parts[i]);
        out.push_back(condition);
    }
    // Without one, a game that starts out with the conditions met (a
    // finished save) would earn it for nothing.
    if (std::none_of(out.begin(), out.end(), [](const Condition &condition) {
            return condition.test == Test::kBecomes || condition.test == Test::kReaches;
        }))
        return "one condition has to be a \"becomes\" or a \"reaches\"";
    return {};
}

std::string unlockKey(const std::string &id, Play play) {
    return id + (play == Play::kFair ? ".fair" : ".casual");
}

} // namespace

Error parseSet(std::string_view text, AchievementSet &out) {
    AchievementSet set;
    std::set<std::string> ids;
    std::set<std::string> keys; // the current achievement's so far
    int lineNumber = 0;
    int sectionLine = 0;
    const auto fail = [](int line, const std::string &message) {
        return Error::fail("Line " + std::to_string(line) + ": " + message);
    };
    const auto missing = [&]() -> std::string {
        if (!set.achievements.empty())
            for (const char *key : {"title", "description", "points", "when"})
                if (!keys.count(key))
                    return set.achievements.back().id + " has no " + key;
        return {};
    };

    for (const std::string &raw : text::split(text, '\n')) {
        ++lineNumber;
        const std::string line = text::trim(raw);
        if (line.empty() || line[0] == '#')
            continue;
        if (line.front() == '[') {
            if (const std::string problem = missing(); !problem.empty())
                return fail(sectionLine, problem);
            const std::string id = line.back() == ']' ? line.substr(1, line.size() - 2) : std::string();
            if (!validName(id, "-"))
                return fail(lineNumber, "an id is lower-case letters, digits and hyphens, in brackets");
            if (!ids.insert(id).second)
                return fail(lineNumber, "there are two achievements called " + id);
            set.achievements.emplace_back().id = id;
            keys.clear();
            sectionLine = lineNumber;
            continue;
        }
        const size_t equals = line.find('=');
        if (equals == std::string::npos || set.achievements.empty())
            return fail(lineNumber, "expected \"[id]\", or \"key=value\" under one");
        const std::string key = text::trim(line.substr(0, equals));
        const std::string value = text::trim(line.substr(equals + 1));
        if (value.empty())
            return fail(lineNumber, key + " is empty");
        if (!keys.insert(key).second)
            return fail(lineNumber, key + " is given twice");
        Achievement &achievement = set.achievements.back();
        if (key == "title") {
            achievement.title = value;
        } else if (key == "description") {
            achievement.description = value;
        } else if (key == "points") {
            if (!parseNumber(value, achievement.points) || achievement.points < 0)
                return fail(lineNumber, "points are a whole number, 0 or more");
        } else if (key == "hidden") {
            if (value != "0" && value != "1")
                return fail(lineNumber, "hidden is 0 or 1");
            achievement.hidden = value == "1";
        } else if (key == "when") {
            if (const std::string problem = parseWhen(value, set.facts, achievement.when); !problem.empty())
                return fail(lineNumber, problem);
        } else {
            return fail(lineNumber, "there's no key \"" + key + "\"");
        }
    }
    if (const std::string problem = missing(); !problem.empty())
        return fail(sectionLine, problem);
    out = std::move(set);
    return Error::success();
}

Error UnlockStore::load(const std::filesystem::path &path) {
    Config file;
    if (Error err = file.load(path))
        return err;
    _path = path;
    _unlocks.clear();
    _unsaved.clear();
    for (const std::string &game : file.targets())
        _unlocks[game] = file.values(game);
    return Error::success();
}

std::optional<int64_t> UnlockStore::earned(const std::string &game, const std::string &id, Play play) const {
    const auto unlocks = _unlocks.find(game);
    if (unlocks == _unlocks.end())
        return std::nullopt;
    const auto unlock = unlocks->second.find(unlockKey(id, play));
    if (unlock == unlocks->second.end())
        return std::nullopt;
    int64_t when = 0;
    // A time that doesn't read doesn't take the achievement away.
    return parseNumber(unlock->second, when) ? when : 0;
}

Error UnlockStore::add(const std::string &game, const std::string &id, Play play, int64_t when) {
    const std::string key = unlockKey(id, play);
    if (_unlocks[game].emplace(key, std::to_string(when)).second)
        _unsaved[game].emplace(key, std::to_string(when));
    return save();
}

Error UnlockStore::save() {
    if (_unsaved.empty())
        return Error::success();
    if (_path.empty())
        return Error::fail("The achievements earned have no file to go in");
    Error result;
    // Another copy of Reluva saving between the load and the save makes
    // the save fail: read its unlocks and go again.
    for (int attempt = 0; attempt < 3; ++attempt) {
        Config file;
        if (Error err = file.load(_path))
            return err;
        for (const auto &[game, unlocks] : _unsaved)
            for (const auto &[key, when] : unlocks)
                if (!file.has(game, key))
                    file.set(game, key, when);
        result = file.save();
        if (result)
            continue;
        for (const std::string &game : file.targets())
            _unlocks[game] = file.values(game);
        _unsaved.clear();
        break;
    }
    return result;
}

Session::Session(std::string game, AchievementSet set, Play play, UnlockStore &store, FactReader reader,
                 Listener listener, Clock clock)
    : _game(std::move(game)), _set(std::move(set)), _play(play), _store(store), _reader(std::move(reader)),
      _listener(std::move(listener)), _clock(std::move(clock)), _now(_set.facts.size()), _before(_set.facts.size()) {
}

// One earned casually can still be earned in fair play, not the reverse.
bool Session::open(const Achievement &achievement) const {
    return !_store.earned(_game, achievement.id, Play::kFair) &&
           (_play == Play::kFair || !_store.earned(_game, achievement.id, Play::kCasual));
}

bool Session::holds(const Condition &condition) const {
    const std::optional<int64_t> &now = _now[condition.fact];
    const std::optional<int64_t> &before = _before[condition.fact];
    if (!now)
        return false;
    switch (condition.test) {
    case Test::kEqual:
        return *now == condition.number;
    case Test::kNotEqual:
        return *now != condition.number;
    case Test::kLess:
        return *now < condition.number;
    case Test::kLessOrEqual:
        return *now <= condition.number;
    case Test::kGreater:
        return *now > condition.number;
    case Test::kGreaterOrEqual:
        return *now >= condition.number;
    case Test::kBecomes:
        return before && *before != condition.number && *now == condition.number;
    case Test::kReaches:
        return before && *before < condition.number && *now >= condition.number;
    }
    return false;
}

void Session::tick() {
    for (size_t i = 0; i < _now.size(); ++i)
        _now[i] = _reader(_set.facts[i]);
    for (const Achievement &achievement : _set.achievements) {
        if (!open(achievement) || !std::all_of(achievement.when.begin(), achievement.when.end(),
                                               [this](const Condition &condition) { return holds(condition); }))
            continue;
        Event event;
        event.achievement = &achievement;
        event.play = _play;
        event.saved = _store.add(_game, achievement.id, _play, _clock());
        _listener(event);
    }
    std::swap(_before, _now);
}

void Session::interrupt() {
    std::fill(_before.begin(), _before.end(), std::nullopt);
}

void Session::becomeCasual(const std::string &reason) {
    if (_play == Play::kCasual)
        return;
    _play = Play::kCasual;
    Event event;
    event.kind = Event::Kind::kBecameCasual;
    event.reason = reason;
    _listener(event);
}

} // namespace reluva::achievements
