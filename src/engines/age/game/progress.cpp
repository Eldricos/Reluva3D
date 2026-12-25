// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/game/progress.h"

#include <algorithm>
#include <cmath>

namespace reluva::age {

namespace {

constexpr float kMph = 2.23694f; // in a metre a second
constexpr int kLessons = 13;
constexpr int kFinalLesson = 12;
constexpr const char *kCities[2] = {"sf", "london"};
constexpr RaceKind kRaceKinds[3] = {RaceKind::kBlitz, RaceKind::kCircuit, RaceKind::kCheckpoint};
constexpr const char *kRaceWords[3] = {"blitz", "circuit", "checkpoint"};

// race.car's numbers, from 1: never reordered, as the set uses them.
constexpr const char *kCars[] = {"vpbug", "vpmustang99", "vpford", "vpcaddie",  "vpbullet",  "vpcab",    "vpcoop",
                                 "vpcop", "vppanoz",     "vpbus",  "vpddbus",   "vpcentury", "vpauditt", "vpcoop2k",
                                 "vp4x4", "vpdb7",       "vpdune", "vppanozgt", "vpsemi",    "vpvwcup"};

constexpr const char *kRaceFacts[] = {
    "race.kind",     "race.london",    "race.professional", "race.weather",   "race.traffic", "race.opponents",
    "race.car",      "race.finished",  "race.place",        "race.time-left", "race.touches", "race.damage",
    "race.put-back", "race.top-speed", "race.longest-jump", "race.short-of",  "chase.state",  "chase.cars"};

} // namespace

std::vector<std::string> DriverProgress::facts() {
    std::vector<std::string> names;
    for (const std::string city : kCities) {
        for (const std::string kind : kRaceWords)
            names.push_back(city + "." + kind);
        for (const char *what : {".professional", ".lessons", ".final"})
            names.push_back(city + what);
    }
    for (const char *name : {"lessons", "garage.cars", "garage.paint-jobs"})
        names.emplace_back(name);
    names.insert(names.end(), std::begin(kRaceFacts), std::end(kRaceFacts));
    return names;
}

int DriverProgress::carNumber(const std::string &base) {
    const auto at = std::find(std::begin(kCars), std::end(kCars), base);
    return at == std::end(kCars) ? 0 : int(at - std::begin(kCars)) + 1;
}

void DriverProgress::setRecord(const PlayerRecord &record, const RaceCount &raceCount) {
    for (size_t c = 0; c < _cities.size(); ++c) {
        CityRecord &city = _cities[c];
        city.professional = 0;
        for (size_t k = 0; k < std::size(kRaceKinds); ++k) {
            city.won[k] = record.placedIn(kCities[c], kRaceKinds[k], false, 1);
            city.professional += record.placedIn(kCities[c], kRaceKinds[k], true, 1);
        }
        city.lessons = 0;
        for (int i = 0; i < kLessons; ++i)
            city.lessons += record.hasPassed(kCities[c], i);
        city.final = record.hasPassed(kCities[c], kFinalLesson);
    }
    _cars = _paintJobs = 0;
    for (const UnlockRule &rule : unlockRules())
        if (unlocked(record, rule.car, rule.paintJob, false, raceCount))
            ++(rule.paintJob < 0 ? _cars : _paintJobs);
}

void DriverProgress::start() {
    _driven = false;
    _now = {};
    _topSpeed = _airFor = _longestJump = 0;
    _chase = kNoChase;
    _chaseCars = 0;
}

void DriverProgress::step(const RaceStanding &now, float dt) {
    _driven = true;
    // A jump counts once landed: not a fall into the water, nor a car put
    // back, which drops onto the road.
    if (now.putBack != _now.putBack) {
        _airFor = 0;
    } else if (now.airborne) {
        _airFor += dt;
    } else {
        if (now.grounded)
            _longestJump = std::max(_longestJump, _airFor);
        _airFor = 0;
    }
    _topSpeed = std::max(_topSpeed, now.speed);
    if (now.chasing > 0 && (_chase == kNoChase || _chase == kLostThem)) {
        _chase = kChased;
        _chaseCars = 0;
        _chasePutBack = now.putBack;
    }
    _chaseCars = std::max(_chaseCars, now.chasing);
    // Sunk, the car's put back far off, where the police give up: not the
    // driver's doing, so that chase is over as one they won.
    if (_chase == kChased && (now.busted || now.wrecked || now.putBack != _chasePutBack))
        _chase = kCaught;
    if (now.chasing == 0)
        _chase = _chase == kChased ? kLostThem : _chase == kCaught ? kNoChase : _chase;
    _now = now;
}

std::optional<int64_t> DriverProgress::recordFact(const std::string &name) const {
    for (size_t c = 0; c < _cities.size(); ++c) {
        const std::string prefix = std::string(kCities[c]) + ".";
        if (name.compare(0, prefix.size(), prefix) != 0)
            continue;
        const std::string rest = name.substr(prefix.size());
        const CityRecord &city = _cities[c];
        if (rest == "professional")
            return city.professional;
        if (rest == "lessons")
            return city.lessons;
        if (rest == "final")
            return city.final;
        for (size_t k = 0; k < std::size(kRaceWords); ++k)
            if (rest == kRaceWords[k])
                return city.won[k];
    }
    if (name == "lessons")
        return _cities[0].lessons + _cities[1].lessons;
    if (name == "garage.cars")
        return _cars;
    if (name == "garage.paint-jobs")
        return _paintJobs;
    return std::nullopt;
}

std::optional<int64_t> DriverProgress::fact(const std::string &name) const {
    if (const auto value = recordFact(name))
        return value;
    if (!_driven)
        return std::nullopt;
    if (name == "race.kind")
        return _now.stunt ? int64_t(RaceKind::kCruise) + 1 : int64_t(_now.kind);
    if (name == "race.london")
        return _now.london;
    if (name == "race.professional")
        return _now.professional;
    if (name == "race.weather")
        return _now.weather;
    if (name == "race.traffic")
        return std::lround(_now.traffic * 100);
    if (name == "race.opponents")
        return _now.opponents;
    if (name == "race.car")
        return carNumber(_now.car);
    if (name == "race.finished")
        return _now.finished;
    if (name == "race.place")
        return _now.place;
    if (name == "race.time-left" && _now.timeLeft >= 0)
        return int64_t(_now.timeLeft);
    if (name == "race.touches")
        return _now.touches;
    if (name == "race.damage")
        return int64_t(std::ceil(_now.damage * 100)); // any at all is 1 or more
    if (name == "race.put-back")
        return _now.putBack;
    if (name == "race.top-speed")
        return int64_t(_topSpeed * kMph);
    if (name == "race.longest-jump")
        return int64_t(_longestJump * 1000);
    if (name == "race.short-of" && _now.stunt)
        return int64_t(std::ceil(_now.shortOf));
    if (name == "chase.state")
        return _chase;
    if (name == "chase.cars")
        return _chaseCars;
    return std::nullopt;
}

} // namespace reluva::age
