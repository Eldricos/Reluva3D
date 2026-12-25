// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/game/story_progress.h"

#include "common/fs.h"

#include <algorithm>
#include <array>
#include <charconv>

namespace reluva::unreal {

namespace {

struct StoryLevel {
    Character character;
    int mission;
    const char *map;
};

// The levels as each character's story goes through them; a level's place
// here, from 1, is the `level` fact. Missions are numbered as the maps are.
constexpr auto kLevels = std::to_array<StoryLevel>({
    {Character::kSisko, 1, "m01_siskol1a"},  {Character::kSisko, 1, "m01_siskol1b"},
    {Character::kSisko, 3, "m03_siskol1a"},  {Character::kSisko, 3, "m03_siskol1b"},
    {Character::kSisko, 3, "m03_siskol2"},   {Character::kSisko, 4, "m04_siskol1"},
    {Character::kSisko, 5, "m05_siskol1a"},  {Character::kSisko, 5, "m05_siskol1b"},
    {Character::kSisko, 5, "m05_siskol2"},   {Character::kSisko, 6, "m06_siskol1a"},
    {Character::kSisko, 6, "m06_siskol1b"},  {Character::kSisko, 6, "m06_siskol1c"},
    {Character::kSisko, 7, "m07_siskol1a"},  {Character::kSisko, 7, "m07_siskol1b"},
    {Character::kSisko, 7, "m07_siskol2"},   {Character::kSisko, 7, "m07_siskol3a"},
    {Character::kSisko, 7, "m07_siskol3b"},  {Character::kSisko, 10, "m10_siskol1a"},
    {Character::kSisko, 10, "m10_siskol1b"}, {Character::kSisko, 10, "m10_siskol2"},
    {Character::kSisko, 11, "m11_siskol1a"}, {Character::kSisko, 11, "m11_siskol1b"},
    {Character::kKira, 1, "m01_kiral1a"},    {Character::kKira, 1, "m01_kiral1b"},
    {Character::kKira, 1, "m01_kiral2"},     {Character::kKira, 3, "m03_kiral1a"},
    {Character::kKira, 3, "m03_kiral1b"},    {Character::kKira, 3, "m03_kiral2"},
    {Character::kKira, 4, "m04_kiral1"},     {Character::kKira, 5, "m05_kiral1"},
    {Character::kKira, 7, "m07_kiral1"},     {Character::kKira, 7, "m07_kiral2"},
    {Character::kKira, 10, "m10_kiral1b"},   {Character::kKira, 10, "m10_kiral2"},
    {Character::kKira, 11, "m11_kiral1"},    {Character::kWorf, 1, "m01_worfl1"},
    {Character::kWorf, 3, "m03_worfl1"},     {Character::kWorf, 3, "m03_worfl2"},
    {Character::kWorf, 4, "m04_worfl1a"},    {Character::kWorf, 4, "m04_worfl1b"},
    {Character::kWorf, 5, "m05_worfl1"},     {Character::kWorf, 5, "m05_worfl2"},
    {Character::kWorf, 6, "m06_worfl1a"},    {Character::kWorf, 6, "m06_worfl1b"},
    {Character::kWorf, 6, "m06_worfl1c"},    {Character::kWorf, 7, "m07_worfl1"},
    {Character::kWorf, 7, "m07_worfl2a"},    {Character::kWorf, 7, "m07_worfl2b"},
    {Character::kWorf, 7, "m07_worfl3"},     {Character::kWorf, 10, "m10_worfl1a"},
    {Character::kWorf, 10, "m10_worfl1b"},   {Character::kWorf, 10, "m10_worfl2"},
    {Character::kWorf, 11, "m11_worfl1"},
});

struct SharedLevel {
    int mission;
    const char *map;
};

// Parts of a mission whose map isn't one character's own story level: the
// opening of Kira's tenth, the end of the tenth, and the last fight.
constexpr auto kShared =
    std::to_array<SharedLevel>({{10, "cm10_kiral1a"}, {10, "cm10_swk_l3"}, {11, "gcm11end_wraithobk"}});

struct MissionEnd {
    int mission;
    const char *url;
};

// Where each mission's last level's CTVE_EndLevel goes. The fifth's, for
// Sisko and Worf, goes straight on into the sixth.
constexpr auto kEnds = std::to_array<MissionEnd>({
    {1, "cm01b_sw/cm01_b_sisko01"},         {1, "cm_globalspace/cm01_b_kira01"},
    {1, "cm01b_sw/cm01_b_worf01"},          {3, "cm_globalspace/cm03_c_sisko01"},
    {3, "cm_globalspace/cm03_c_kira01"},    {3, "cm_globalspace/cm03_c_worf01"},
    {4, "cm_spacestation/cm04_b_sisko01"},  {4, "cm_spacestation/cm04_b_kira01"},
    {4, "cm_spacestation/cm04_b_worf01"},   {5, "cm_ardprison/cm07_a_kira01"},
    {6, "cm06_sw_capture/cm06_a_sisko01"},  {6, "cm06_sw_capture/cm06_a_worf01"},
    {7, "cm_ardprison/cm07_b_sisko01"},     {7, "cm_ardprison/cm07_b_kira01"},
    {7, "cm_ardprison/cm07_b_worf01"},      {10, "cm_globalspace/cm10_e_sisko01"},
    {10, "cm_globalspace/cm10_c_kira01"},   {10, "cm_globalspace/cm10_e_worf01"},
    {11, "ds9_ops/cmend_a_sisko01"},        {11, "ds9_promenade/cmend_a_kira01"},
    {11, "cm_worf_endgame/cmend_a_worf01"},
});

constexpr const char *kTraining = "trainingroom";
constexpr const char *kTrainingEnd = "cm_spacestation/intro";
constexpr int kObjectives = 14; // Level.MaxObjectives is 15, and the first isn't used
constexpr std::string_view kObjective = "objective-";

int missionOf(const std::string &map) {
    for (const StoryLevel &level : kLevels)
        if (map == level.map)
            return level.mission;
    for (const SharedLevel &level : kShared)
        if (map == level.map)
            return level.mission;
    return 0;
}

int levelNumber(const std::string &map) {
    for (size_t k = 0; k < kLevels.size(); ++k)
        if (map == kLevels[k].map)
            return int(k) + 1;
    return 0;
}

// The mission before one, as the character plays them: Kira has no sixth.
int missionBefore(int mission, Character character) {
    int before = 0;
    for (const StoryLevel &level : kLevels)
        if (level.character == character && level.mission < mission)
            before = std::max(before, level.mission);
    return before;
}

// "CM06_SW_Capture.dsm/CM06_A_Sisko01?Class=..." as kEnds has it.
std::string placeOf(const std::string &url) {
    std::string place = fs::toLower(url.substr(0, url.find('?')));
    std::replace(place.begin(), place.end(), '#', '/');
    if (const size_t dot = place.find(".dsm"); dot != std::string::npos)
        place.erase(dot, 4);
    return place;
}

} // namespace

const std::vector<std::string> &StoryProgress::facts() {
    static const std::vector<std::string> kFacts = [] {
        std::vector<std::string> names = {"character", "mission",         "level",      "unbroken",
                                          "training",  "objectives-done", "beacons-off"};
        for (int k = 1; k <= kObjectives; ++k)
            names.push_back(std::string(kObjective) + std::to_string(k));
        return names;
    }();
    return kFacts;
}

bool StoryProgress::begin(How how, const std::string &url, const Level &level) {
    const std::string map = fs::toLower(level.map);
    const std::string place = placeOf(url);
    const int mission = missionOf(map);
    const bool same = how == How::kTravel && level.character == _character;
    const bool ended = same && _playing && std::any_of(kEnds.begin(), kEnds.end(), [&](const MissionEnd &end) {
                           return end.mission == _playing && place == end.url;
                       });

    if (map == kTraining)
        _trained = false;
    else if (how == How::kTravel && _map == kTraining && place == kTrainingEnd)
        _trained = true;
    else
        _trained.reset();

    if (how != How::kTravel)
        _unbroken = false;
    else if (mission && (mission != _playing || !same))
        _unbroken = true;

    const std::optional<int> before = _finished;
    if (mission)
        _finished = missionBefore(mission, level.character);
    else if (ended)
        _finished = _playing;
    else if (!same)
        _finished.reset();
    // On with it: within a mission, from one straight into the next, and
    // through the scenes and the station between them.
    const bool on = same && before && _finished && *_finished >= *before;

    _playing = mission;
    _map = map;
    _character = level.character;
    return on || _trained == true;
}

std::optional<int64_t> StoryProgress::fact(const Level &level, std::string_view name) const {
    if (name == "character")
        return level.character == Character::kNone ? std::nullopt : std::optional<int64_t>(int64_t(level.character));
    if (name == "mission")
        return _finished;
    if (name == "unbroken")
        return _finished ? std::optional<int64_t>(_unbroken) : std::nullopt;
    if (name == "training")
        return _trained;
    const int number = levelNumber(_map);
    if (name == "level")
        return number ? std::optional<int64_t>(number) : std::nullopt;
    if (!number)
        return std::nullopt;
    if (name == "beacons-off")
        return missionOf(_map) == 5 ? std::optional<int64_t>(level.beaconsOff) : std::nullopt;
    if (name == "objectives-done")
        return std::count_if(level.objectives.begin(), level.objectives.end(),
                             [](const std::optional<int> &state) { return state && *state > 0; });
    if (name.rfind(kObjective, 0) != 0)
        return std::nullopt;
    size_t k = 0;
    const std::string_view digits = name.substr(kObjective.size());
    if (std::from_chars(digits.data(), digits.data() + digits.size(), k).ec != std::errc{} ||
        k >= level.objectives.size() || !level.objectives[k])
        return std::nullopt;
    return *level.objectives[k] > 0;
}

} // namespace reluva::unreal
