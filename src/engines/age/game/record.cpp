// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/game/record.h"

#include "common/text.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace reluva::age {

namespace {

const char *kindWord(RaceKind k) {
    switch (k) {
    case RaceKind::kBlitz:
        return "blitz";
    case RaceKind::kCircuit:
        return "circuit";
    case RaceKind::kCheckpoint:
        return "checkpoint";
    case RaceKind::kCrashCourse:
        return "crash";
    case RaceKind::kCruise:
        return "cruise";
    }
    return "?";
}

std::string raceKey(const std::string &city, RaceKind kind, int index, bool professional) {
    return city + " " + kindWord(kind) + " " + std::to_string(index) + (professional ? " p" : " a");
}

std::string cityName(const std::string &city) {
    return city == "london" ? "London" : "San Francisco";
}

const char *kindPlural(RaceKind k) {
    switch (k) {
    case RaceKind::kBlitz:
        return "Blitz Races";
    case RaceKind::kCircuit:
        return "Circuit Races";
    case RaceKind::kCheckpoint:
        return "Checkpoint Races";
    case RaceKind::kCrashCourse:
        return "Crash Course";
    case RaceKind::kCruise:
        return "Cruise";
    }
    return "";
}

} // namespace

Error PlayerRecord::load(const std::filesystem::path &folder, const std::string &file) {
    _places.clear();
    _lessons.clear();
    _times.clear();
    _last.clear();
    _path = folder.empty() ? std::filesystem::path() : folder / file;
    if (_path.empty())
        return Error::success();
    std::ifstream in(_path, std::ios::binary);
    if (!in)
        return Error::success(); // none yet
    std::stringstream text;
    text << in.rdbuf();
    return parse(text.str());
}

Error PlayerRecord::save() const {
    if (_path.empty())
        return Error::fail("No save folder");
    std::error_code ec;
    std::filesystem::create_directories(_path.parent_path(), ec);
    std::ofstream out(_path, std::ios::binary);
    if (!out)
        return Error::fail("Can't write " + _path.string());
    out << text();
    return out ? Error::success() : Error::fail("Can't write " + _path.string());
}

Error PlayerRecord::parse(const std::string &text) {
    // Lines: "race <city> <kind> <index> <a|p> <place>", "time <city>
    // <kind> <index> <a|p> <seconds>", "lesson <city> <index>" and "last
    // <city> <kind> <index>"; '#' starts a comment.
    _places.clear();
    _lessons.clear();
    _times.clear();
    _last.clear();
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        std::istringstream words(line);
        std::string what;
        if (!(words >> what) || what[0] == '#')
            continue;
        if (what == "race") {
            std::string city;
            std::string kind;
            std::string level;
            int index = 0;
            int place = 0;
            if (words >> city >> kind >> index >> level >> place && place > 0) {
                int &best = _places[city + " " + kind + " " + std::to_string(index) + " " + level];
                if (best == 0 || place < best)
                    best = place;
            }
        } else if (what == "time") {
            std::string city;
            std::string kind;
            std::string level;
            int index = 0;
            float seconds = -1;
            if (words >> city >> kind >> index >> level >> seconds && seconds > 0) {
                const std::string key = city + " " + kind + " " + std::to_string(index) + " " + level;
                auto it = _times.find(key);
                if (it == _times.end() || seconds < it->second)
                    _times[key] = seconds;
            }
        } else if (what == "last") {
            std::string city;
            std::string kind;
            int index = 0;
            if (words >> city >> kind >> index)
                _last = city + " " + kind + " " + std::to_string(index);
        } else if (what == "lesson") {
            std::string city;
            int index = 0;
            if (words >> city >> index)
                _lessons[city + " " + std::to_string(index)] = true;
        }
    }
    return Error::success();
}

std::string PlayerRecord::text() const {
    std::string out = "# Reluva's record of a Midtown Madness 2 player\n";
    for (const auto &[key, place] : _places)
        out += "race " + key + " " + std::to_string(place) + "\n";
    for (const auto &[key, seconds] : _times) {
        char buf[32];
        std::snprintf(buf, sizeof buf, " %.2f", double(seconds));
        out += "time " + key + buf + "\n";
    }
    for (const auto &[key, done] : _lessons)
        if (done)
            out += "lesson " + key + "\n";
    if (!_last.empty())
        out += "last " + _last + "\n";
    return out;
}

void PlayerRecord::raced(const std::string &city, RaceKind kind, int index, bool professional, int place, float time) {
    if (time > 0) {
        const std::string key = raceKey(city, kind, index, professional);
        auto it = _times.find(key);
        if (it == _times.end() || time < it->second)
            _times[key] = time;
    }
    if (place <= 0)
        return;
    int &best = _places[raceKey(city, kind, index, professional)];
    if (best == 0 || place < best)
        best = place;
}

float PlayerRecord::bestTime(const std::string &city, RaceKind kind, int index, bool professional) const {
    auto it = _times.find(raceKey(city, kind, index, professional));
    return it == _times.end() ? -1 : it->second;
}

void PlayerRecord::setLastRace(const std::string &city, RaceKind kind, int index) {
    _last = city + " " + kindWord(kind) + " " + std::to_string(index);
}

bool PlayerRecord::lastRace(std::string &city, RaceKind &kind, int &index) const {
    std::istringstream words(_last);
    std::string k;
    if (!(words >> city >> k >> index))
        return false;
    for (RaceKind r :
         {RaceKind::kBlitz, RaceKind::kCircuit, RaceKind::kCheckpoint, RaceKind::kCrashCourse, RaceKind::kCruise})
        if (k == kindWord(r)) {
            kind = r;
            return true;
        }
    return false;
}

int PlayerRecord::bestPlace(const std::string &city, RaceKind kind, int index, bool professional) const {
    auto it = _places.find(raceKey(city, kind, index, professional));
    return it == _places.end() ? 0 : it->second;
}

int PlayerRecord::placedIn(const std::string &city, RaceKind kind, bool professional, int place) const {
    int n = 0;
    for (int i = 0; i < 64; ++i) {
        int best = bestPlace(city, kind, i, true);
        if (!professional) {
            const int amateur = bestPlace(city, kind, i, false);
            if (amateur > 0 && (best == 0 || amateur < best))
                best = amateur;
        }
        n += best > 0 && best <= place;
    }
    return n;
}

void PlayerRecord::passed(const std::string &city, int lesson) {
    _lessons[city + " " + std::to_string(lesson)] = true;
}

bool PlayerRecord::hasPassed(const std::string &city, int lesson) const {
    return _lessons.count(city + " " + std::to_string(lesson)) > 0;
}

const std::vector<UnlockRule> &unlockRules() {
    // From the pictures: "To unlock this vehicle, place 1st, 2nd, or 3rd
    // in six San Francisco Checkpoint Races" (vpauditt_lck), "... finish
    // first in ..." (_lck_p), "... pass London Crash Course Midterm Exam
    // Two" (vpcab_lck1)... The midterms are lessons 3, 7 and 11, the
    // final (completing the course) 12.
    using K = RaceKind;
    static const std::vector<UnlockRule> kRules{
        {"vp4x4", -1, "sf", K::kCrashCourse, 0, 12},
        {"vpauditt", -1, "sf", K::kCheckpoint, 6, -1},
        {"vpauditt", 4, "sf", K::kCheckpoint, 0, -1},
        {"vpbullet", 4, "sf", K::kCrashCourse, 0, 11},
        {"vpcab", 1, "london", K::kCrashCourse, 0, 7},
        {"vpcoop2k", -1, "london", K::kBlitz, 5, -1},
        {"vpcoop2k", 4, "london", K::kBlitz, 0, -1},
        {"vpcoop", 4, "london", K::kCrashCourse, 0, 11},
        {"vpdb7", -1, "london", K::kCrashCourse, 0, 12},
        {"vpddbus", 3, "sf", K::kCrashCourse, 0, 7},
        {"vpdune", -1, "sf", K::kCircuit, 5, -1},
        {"vpdune", 4, "sf", K::kCircuit, 0, -1},
        {"vppanozgt", -1, "london", K::kCheckpoint, 6, -1},
        {"vppanozgt", 4, "london", K::kCheckpoint, 0, -1},
        {"vpsemi", -1, "sf", K::kBlitz, 5, -1},
        {"vpsemi", 4, "sf", K::kBlitz, 0, -1},
        {"vpvwcup", -1, "london", K::kCircuit, 5, -1},
        {"vpvwcup", 4, "london", K::kCircuit, 0, -1},
        {"vpvwcup", 5, "sf", K::kCrashCourse, 0, 3},
        {"vpvwcup", 6, "london", K::kCrashCourse, 0, 3},
    };
    return kRules;
}

bool unlocked(const PlayerRecord &record, const std::string &car, int paintJob, bool professional,
              const RaceCount &raceCount) {
    for (const UnlockRule &r : unlockRules()) {
        if (r.car != car || r.paintJob != paintJob)
            continue;
        if (r.kind == RaceKind::kCrashCourse)
            return record.hasPassed(r.city, r.lesson);
        const int need = r.count > 0 ? r.count : raceCount ? raceCount(r.city, r.kind) : 0;
        return need > 0 && record.placedIn(r.city, r.kind, professional, professional ? 1 : 3) >= need;
    }
    return true; // no rule: open from the start
}

std::vector<Reward> parseRewards(const std::string &text) {
    std::vector<Reward> out;
    std::istringstream in(text);
    std::string line;
    bool header = true;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ',' || line.back() == ' '))
            line.pop_back();
        if (header || line.empty()) {
            header = false;
            continue;
        }
        // Four fields, then the message (which could hold a comma).
        Reward r;
        std::string *fields[3] = {&r.kind, &r.which, &r.car};
        size_t at = 0;
        bool ok = true;
        for (int f = 0; f < 4 && ok; ++f) {
            const size_t comma = line.find(',', at);
            if (comma == std::string::npos) {
                ok = false;
                break;
            }
            const std::string field = line.substr(at, comma - at);
            if (f < 3)
                *fields[f] = field;
            else
                r.paintJob = std::atoi(field.c_str());
            at = comma + 1;
        }
        if (!ok)
            continue;
        r.message = line.substr(at);
        out.push_back(std::move(r));
    }
    return out;
}

std::string unlockText(const UnlockRule &rule, bool professional) {
    const std::string what = rule.paintJob < 0 ? "this vehicle" : "this custom paint job";
    if (rule.kind == RaceKind::kCrashCourse) {
        static const char *const kExams[] = {"Midterm Exam One", "Midterm Exam Two", "Midterm Exam Three"};
        if (rule.lesson == 12)
            return "To unlock " + what + ", successfully complete the " + cityName(rule.city) + " Crash Course";
        const int exam = rule.lesson / 4; // 3, 7, 11
        return "To unlock " + what + ", pass " + cityName(rule.city) + " Crash Course " + kExams[exam < 3 ? exam : 2];
    }
    static const char *const kNumbers[] = {"", "one", "two", "three", "four", "five", "six", "seven", "eight"};
    const std::string how = professional ? "finish first in " : "place 1st, 2nd, or 3rd in ";
    const std::string many = rule.count > 0 && rule.count < 9 ? kNumbers[rule.count] : "all";
    return "To unlock " + what + ", " + how + many + " " + cityName(rule.city) + " " + kindPlural(rule.kind);
}

bool raceOpen(const PlayerRecord &record, const std::string &city, RaceKind kind, int index, bool professional,
              int group, int mustPlace) {
    if (kind == RaceKind::kCrashCourse) {
        // "You can select lessons in any order" (the game's help); the
        // Final once the three Midterms (lessons 3, 7 and 11) are passed:
        // "You've passed all three Midterms and it's time for the Final
        // Exam" (its description).
        if (index != 12)
            return true;
        return record.hasPassed(city, 3) && record.hasPassed(city, 7) && record.hasPassed(city, 11);
    }
    if (kind == RaceKind::kCruise) // the cruise and the stunt: always open
        return true;
    if (group <= 0 || index < group)
        return true;
    const int before = index / group * group; // every race before this one's group
    for (int i = 0; i < before; ++i) {
        int best = record.bestPlace(city, kind, i, professional);
        if (!professional) {
            const int p = record.bestPlace(city, kind, i, true);
            if (p > 0 && (best == 0 || p < best))
                best = p;
        }
        if (best == 0 || best > mustPlace)
            return false;
    }
    return true;
}

Error DriverRoster::load(const std::filesystem::path &folder) {
    _folder = folder;
    _drivers.clear();
    _current = 0;
    std::ifstream in(folder / kFileName, std::ios::binary);
    for (std::string line; in && std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
            line.pop_back();
        if (line.rfind("current ", 0) == 0) {
            _current = std::atoi(line.c_str() + 8);
            continue;
        }
        // <file> TAB <a|p> TAB <name>
        const size_t a = line.find('\t');
        const size_t b = a == std::string::npos ? a : line.find('\t', a + 1);
        if (b == std::string::npos || line[0] == '#')
            continue;
        // Written and deleted by this name: only ever one in the folder.
        if (line.find_first_of("/\\:") < a || line[0] == '.')
            continue;
        _drivers.push_back({line.substr(b + 1), line.substr(a + 1, b - a - 1) == "p", line.substr(0, a)});
    }
    if (_drivers.empty())
        _drivers.push_back({"Player", false, PlayerRecord::kFileName}); // before there were drivers
    _current = std::clamp(_current, 0, int(_drivers.size()) - 1);
    return Error::success();
}

Error DriverRoster::save() const {
    if (_folder.empty())
        return Error::fail("No save folder");
    std::error_code ec;
    std::filesystem::create_directories(_folder, ec);
    std::ofstream out(_folder / kFileName, std::ios::binary);
    out << "# Reluva's Midtown Madness 2 drivers: record file, a or p, name\n";
    for (const DriverEntry &d : _drivers)
        out << d.file << '\t' << (d.professional ? 'p' : 'a') << '\t' << d.name << '\n';
    out << "current " << _current << '\n';
    return out ? Error::success() : Error::fail("Can't write " + (_folder / kFileName).string());
}

void DriverRoster::setCurrent(int index) {
    if (!_drivers.empty())
        _current = std::clamp(index, 0, int(_drivers.size()) - 1);
}

bool DriverRoster::has(const std::string &name) const {
    // Names are UTF-8: Šárka and šárka are one driver.
    const std::string lower = text::toLowerLettersUtf8(name);
    for (const DriverEntry &d : _drivers)
        if (text::toLowerLettersUtf8(d.name) == lower)
            return true;
    return false;
}

Error DriverRoster::add(const std::string &name, bool professional) {
    if (name.empty() || has(name))
        return Error::fail("That driver name already exists");
    // record-<n>.txt: the first number not taken.
    std::string file;
    for (int n = 1;; ++n) {
        file = "record-" + std::to_string(n) + ".txt";
        bool taken = false;
        for (const DriverEntry &d : _drivers)
            taken = taken || d.file == file;
        std::error_code ec;
        if (!taken && !std::filesystem::exists(_folder / file, ec))
            break;
    }
    _drivers.push_back({name, professional, file});
    _current = int(_drivers.size()) - 1;
    return Error::success();
}

Error DriverRoster::remove(int index) {
    if (_drivers.size() <= 1)
        return Error::fail("You cannot delete your only driver");
    if (index < 0 || size_t(index) >= _drivers.size())
        return Error::fail("No such driver");
    std::error_code ec;
    if (!_folder.empty())
        std::filesystem::remove(_folder / _drivers[size_t(index)].file, ec);
    _drivers.erase(_drivers.begin() + index);
    _current = std::clamp(_current > index ? _current - 1 : _current, 0, int(_drivers.size()) - 1);
    return Error::success();
}

} // namespace reluva::age
