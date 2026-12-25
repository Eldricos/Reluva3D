// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/parts.h"

#include "engines/paganitzu/part1/ending.h"
#include "engines/paganitzu/part1/rules.h"
#include "engines/paganitzu/part1/stage.h"
#include "engines/paganitzu/part1/state.h"

#include <type_traits>

namespace reluva::paganitzu {

namespace {

template<typename State, typename Rules, typename Stage>
class PlayOf : public Play {
public:
    PlayOf(Painter &painter, Console &console, uint32_t seed)
        : _stage(painter, console, _state, seed), _rules(makeRules(painter.art().rooms, seed)) {}

    PartState &state() override { return _state; }
    PartRules &rules() override { return _rules; }
    PartStage &stage() override { return _stage; }

private:
    Rules makeRules(const Rooms &rooms, uint32_t seed) {
        if constexpr (std::is_constructible_v<Rules, State &, const Rooms &, Stage &, uint32_t>)
            return Rules(_state, rooms, _stage, seed + 1);
        else
            return Rules(_state, rooms, _stage); // nothing in them is random
    }

    State _state;
    Stage _stage;
    Rules _rules;
};

using Play1 = PlayOf<part1::State, part1::Rules, part1::Stage>;

} // namespace

bool isPlayed(int part) {
    return part == 1;
}

std::unique_ptr<PartState> makeState(int /*part*/) {
    return std::make_unique<part1::State>();
}

void playEnding(int /*part*/, Scene &scene) {
    part1::Ending(scene).play();
}

void playMiddleScene(int /*part*/, Scene & /*scene*/) {
}

std::unique_ptr<Play> makePlay(int /*part*/, Painter &painter, Console &console, uint32_t seed) {
    return std::make_unique<Play1>(painter, console, seed);
}

} // namespace reluva::paganitzu
