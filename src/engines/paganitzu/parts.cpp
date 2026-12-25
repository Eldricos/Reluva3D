// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/parts.h"

#include "engines/paganitzu/part1/ending.h"
#include "engines/paganitzu/part1/rules.h"
#include "engines/paganitzu/part1/stage.h"
#include "engines/paganitzu/part1/state.h"
#include "engines/paganitzu/part2/ending.h"
#include "engines/paganitzu/part3/cga_ending.h"
#include "engines/paganitzu/part3/ending.h"
#include "engines/paganitzu/part2/middle_scene.h"
#include "engines/paganitzu/part2/rules.h"
#include "engines/paganitzu/part2/stage.h"
#include "engines/paganitzu/part2/state.h"
#include "engines/paganitzu/part3/rules.h"
#include "engines/paganitzu/part3/stage.h"
#include "engines/paganitzu/part3/state.h"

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
using Play2 = PlayOf<part2::State, part2::Rules, part2::Stage>;
using Play3 = PlayOf<part3::State, part3::Rules, part3::Stage>;

} // namespace

std::unique_ptr<PartState> makeState(int part) {
    if (part == 1)
        return std::make_unique<part1::State>();
    if (part == 2)
        return std::make_unique<part2::State>();
    return std::make_unique<part3::State>();
}

void playEnding(int part, Scene &scene) {
    if (part == 1)
        part1::Ending(scene).play();
    else if (part == 2)
        part2::Ending(scene).play();
    else if (scene.art().display == Display::kCga)
        part3::CgaEnding(scene).play();
    else
        part3::Ending(scene).play();
}

void playMiddleScene(int part, Scene &scene) {
    if (part == 2)
        part2::MiddleScene(scene).play();
}

std::unique_ptr<Play> makePlay(int part, Painter &painter, Console &console, uint32_t seed) {
    if (part == 1)
        return std::make_unique<Play1>(painter, console, seed);
    if (part == 2)
        return std::make_unique<Play2>(painter, console, seed);
    return std::make_unique<Play3>(painter, console, seed);
}

} // namespace reluva::paganitzu
