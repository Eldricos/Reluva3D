// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/case.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

// The lists of phrases in CAR4.DAT.
constexpr uint16_t kTold = 8010; // four for each trait but the first
constexpr uint16_t kJobs = 8030;
constexpr uint16_t kNothing = 8032; // one for each source, as the warnings are
constexpr uint16_t kDangers = 8035;
constexpr uint16_t kWarnings = 8036;
constexpr uint16_t kPronouns = 8040;
constexpr uint16_t kFinds = 8045;
constexpr uint16_t kEvidence = 9000;

// Those who are always the same: the leader, whom only the highest rank before the last can meet, and their last case.
constexpr int kLeader = 0;
constexpr int kLeadersRank = 5;
constexpr int kCasesBeforeLeader = 49;

constexpr int kExtraMoves = 3; // of the thief's, besides one for each rank
constexpr int kFewestClues = 4;

constexpr int kAccomplices = 6;
constexpr int kVoices = 4;
constexpr int kHenchmen = 7;
constexpr int kCries = 5;

// The first year of each era, and how many it has after that (0822:022b).
constexpr std::array<std::pair<int, int>, 4> kEraYears = {{{400, 899}, {1300, 399}, {1700, 199}, {1900, 59}}};

// Begins a sentence about the thief: their pronoun, with a capital.
constexpr std::string_view kTheThief("\xff\x01");
constexpr char kQuote = '"'; // a phrase that ends in one has its full stop already

const std::string &nth(const std::vector<std::string> &strings, int n) {
    return strings[std::min(size_t(n), strings.size() - 1)];
}

} // namespace

// By 0166:17ea.
int Variety::pick(Chance &chance, int count, int but) {
    const auto bit = [](int which) { return 1U << which; };
    const unsigned spared = but < 0 || count < 2 ? 0 : bit(but);
    unsigned picked = _picked | spared;
    const int first = chance.upTo(count - 1);
    int which = first;
    while (picked & bit(which)) {
        which = (which + 1) % count;
        if (which == first)
            picked = spared;
    }
    _picked = uint16_t(picked | bit(which));
    return which;
}

Case::Case(const GameData &data, Places &places, Chance &chance, Varieties &varieties)
    : _data(data), _places(places), _chance(chance), _varieties(varieties) {
}

Error Case::open() {
    std::vector<std::pair<int, TextList *>> lists = {
        {kJobs, &_phrases.jobs}, {kDangers, &_phrases.dangers}, {kFinds, &_phrases.finds}};
    const auto add = [&](int first, auto &all) {
        for (TextList &list : all)
            lists.emplace_back(first++, &list);
    };
    add(kNothing, _phrases.nothing);
    add(kWarnings, _phrases.warnings);
    add(kPronouns, _phrases.pronouns);
    add(kEvidence, _phrases.evidence);
    int first = kTold;
    for (auto &trait : _phrases.told) {
        add(first, trait);
        first += int(trait.size());
    }
    for (const auto &[id, list] : lists) {
        if (Error err = _data.loadTexts(uint16_t(id), *list))
            return err;
        if (list->count < 1 || list->strings.empty())
            return Error::fail("CAR4.DAT: the texts " + std::to_string(id) + " are missing");
    }
    for (const TextList &warnings : _phrases.warnings)
        if (warnings.count > Variety::kMost)
            return Error::fail("CAR4.DAT: there are more warnings than can take turns");
    return Error::success();
}

// By 0857:0480, for a string of any place.
std::string Case::any(const TextList &list) {
    return nth(list.strings, _chance.upTo(list.count - 1));
}

// By 0560:12f9 and 02fb:0008.
Error Case::begin(int rank, int solved) {
    _here = _scene = _hideout = (_chance.upTo(kPlaces - 1) + 1) % kPlaces;
    _last = -1;
    Place scene;
    if (Error err = readPlace(_data.file(DataFile::kPlaces), _scene, scene))
        return err;
    const int treasure = _chance.upTo(int(scene.treasures.size()) - 1);
    _moves = rank + kExtraMoves;
    _moved = 0;
    _warrant.reset();
    _evidence.fill(0);
    _told.clear();
    if (rank == kLeadersRank && solved >= kCasesBeforeLeader)
        _thief = kLeader;
    else
        _thief = _varieties.thieves.pick(_chance, kSuspects, rank == kLeadersRank ? -1 : kLeader);
    setStart(rank, scene, treasure);
    _year = _tripYear = _theftYear;
    return Error::success();
}

void Case::setStart(int rank, const Place &scene, int treasure) {
    _rank = rank;
    _treasure = treasure;
    _theftYear = scene.treasures.at(size_t(treasure)).year;
    const TextList &pronouns = _phrases.pronouns[size_t(suspect(_thief).traits[0] - 1) % 2];
    for (int i = 0; i < kThiefPronouns; ++i)
        _names[uint8_t(kThiefPronoun + i)] = nth(pronouns.strings, i);
    const Program &program = _data.program();
    _names[kThiefName] = program.text(TextGroup::kSuspects, _thief);
    _names[kSceneName] = program.withArticle(scene.country);
    _names[kTreasureName] = scene.treasures.at(size_t(treasure)).words;
}

// By 0560:1327.
Error Case::resume(int rank, const SavedCase &saved) {
    Place scene;
    if (Error err = readPlace(_data.file(DataFile::kPlaces), saved.scene, scene))
        return err;
    if (size_t(saved.treasure) >= scene.treasures.size())
        return Error::fail("The saved case has a treasure there isn't");
    for (size_t i = 0; i < saved.evidence.size(); ++i)
        if (saved.evidence[i] > _phrases.evidence[i].count)
            return Error::fail("The saved case has evidence that there can't be");

    _hours = saved.hours;
    _thief = saved.thief;
    _varieties.thieves.take(_thief);
    _warrant = saved.warrant ? std::optional(saved.warrant - 1) : std::nullopt;
    _evidence = saved.evidence;
    _told.setPicked(saved.told);
    _moves = saved.moves;
    _moved = saved.moved;
    _here = saved.here;
    _scene = saved.scene;
    _hideout = saved.hideout;
    _last = saved.last;
    _henchmanComes = onTrail() && _moved > 1;
    _places.rejoin(saved.joins);
    setStart(rank, scene, saved.treasure);
    // The original forgets which year the thief went to, and takes the agent's, till something points there again.
    _year = _tripYear = saved.year;
    return Error::success();
}

// By 0349:07cb.
SavedCase Case::save() const {
    return {.hours = _hours,
            .thief = _thief,
            .moves = _moves,
            .moved = _moved,
            .warrant = _warrant ? *_warrant + 1 : 0,
            .treasure = _treasure,
            .year = _tripYear,
            .evidence = _evidence,
            .told = _told.picked(),
            .here = _here,
            .scene = _scene,
            .hideout = _hideout,
            .last = _last,
            .joins = _places.joins()};
}

// By 0560:1568.
void Case::allotHours() {
    const Hours &hours = _data.program().hours(_rank);
    _hours = hours.middle - hours.spread + _chance.upTo(2 * hours.spread);
}

// By 0560:167d.
int Case::yearAt(int place) {
    if (place == _hideout) {
        _tripYear = _year;
    } else {
        const auto [first, more] = kEraYears.at(size_t(_places[place].era));
        _tripYear = first + _chance.upTo(more);
    }
    return _tripYear;
}

int Case::tripHours() {
    return _chance.upTo(2) + 2;
}

// By 02fb:01a0.
void Case::arrive(int place) {
    _here = place;
    _firstSearch = true;
    if (!cornered() || _moved >= _moves)
        return;
    _henchmanComes = _moved > 0;
    ++_moved;
    const std::vector<int> &ways = _places.from(_hideout);
    int next = _last;
    while (next == _last) // there are always two ways or more, whatever the seed
        next = ways.at(size_t(_chance.upTo(int(ways.size()) - 1)));
    _last = std::exchange(_hideout, next);
}

// By 0166:12fb.
Error Case::findClues() {
    Warned last;
    _hiding = Source(_chance.upTo(kSources - 1));
    if (onTrail())
        if (Error err = readPlace(_data.file(DataFile::kPlaces), _hideout, _next))
            return err;
    for (int i = 0; i < kSources; ++i) {
        const auto source = Source(i);
        Clue &clue = _clues[size_t(i)] = {};
        if (onTrail()) {
            if (Error err = pointOn(source, clue))
                return err;
        } else if (!cornered()) {
            clue.words = any(_phrases.nothing[size_t(i)]);
        } else if (source != _hiding) {
            warn(source, clue, last);
        }
    }
    if (henchman()) {
        _henchman = _varieties.henchmen.pick(_chance, kHenchmen);
        _cry = _varieties.cries.pick(_chance, kCries);
    }
    return Error::success();
}

// By 0166:14b4 and 0166:1625.
Error Case::pointOn(Source source, Clue &clue) {
    const int which = _chance.upTo(std::max(_rank + 2, kFewestClues - 1));
    const auto say = [&](const std::string &start, const std::string &words) {
        clue.words = start + words;
        if (!clue.words.ends_with(kQuote))
            clue.words += '.';
    };
    const auto year = [&](int of) { _years[source] = _year = of; };
    const auto dated = [&](const std::vector<Dated> &all, int n) {
        year(all[std::min(size_t(n), all.size() - 1)].year);
        return all[std::min(size_t(n), all.size() - 1)].words;
    };
    if (source == kScanner) {
        if (which == 0) {
            clue.pictured = true;
            year(_next.shown.year);
        } else {
            const std::string words = dated(_next.objects, which - 1);
            say(any(_phrases.finds), words);
        }
        return Error::success();
    }
    const std::vector<Dated> &clues = _next.clues[source];
    if (clues.empty())
        return Error::fail("COUNTRY.DAT: a place has no clues");
    const std::string words = dated(clues, which);
    say(any(_phrases.jobs) + ":\r" + std::string(kTheThief), words);
    if (_chance.upTo(1) == 0) {
        const int trait = _told.pick(_chance, kTraits - 1);
        const int value = suspect(_thief).traits[size_t(trait) + 1];
        clue.more = std::string(kTheThief) + any(_phrases.told[size_t(trait)][size_t(value - 1)]);
    }
    return Error::success();
}

// By 0166:1343.
void Case::warn(Source source, Clue &clue, Warned &last) {
    const TextList &warnings = _phrases.warnings[source];
    last.warning = _varieties.warnings.pick(_chance, warnings.count, last.warning);
    clue.words =
        nth(warnings.strings, 2 * last.warning) + any(_phrases.dangers) + nth(warnings.strings, 2 * last.warning + 1);
    last.accomplice = _varieties.accomplices.pick(_chance, kAccomplices, last.accomplice);
    clue.accomplice = last.accomplice;
    last.voice = _varieties.voices.pick(_chance, kVoices, last.voice);
    clue.voice = last.voice;
}

// By 0166:0051.
bool Case::finds(Source source) {
    if (!cornered() || source != _hiding)
        return false;
    if (!_firstSearch)
        return true;
    while (_hiding == source)
        _hiding = Source(_chance.upTo(kSources - 1));
    _clues[source] = std::exchange(_clues[_hiding], {});
    return false;
}

const Clue &Case::search(Source source) {
    _year = _years[source];
    return _clues[source];
}

void Case::endSearch(Source source) {
    _firstSearch = false;
    _clues[source].accomplice = -1;
}

std::optional<int> Case::henchman() const {
    return _henchmanComes && onTrail() ? std::optional(_henchman) : std::nullopt;
}

// By 0560:1ba7.
void Case::changeEvidence(int trait) {
    int &value = _evidence[size_t(trait)];
    if (++value > _phrases.evidence[size_t(trait)].count)
        value = 0;
}

std::string Case::evidenceWords(int trait) const {
    const int value = evidence(trait);
    return value ? nth(_phrases.evidence[size_t(trait)].strings, value - 1) : std::string();
}

bool Case::anyEvidence() const {
    return std::ranges::any_of(_evidence, [](int value) { return value != 0; });
}

std::vector<int> Case::matches() const {
    std::vector<int> all;
    for (int i = 0; i < kSuspects; ++i) {
        const auto &traits = suspect(i).traits;
        if (std::ranges::equal(_evidence, traits, [](int entered, int is) { return !entered || entered == is; }))
            all.push_back(i);
    }
    return all;
}

} // namespace reluva::carmen
