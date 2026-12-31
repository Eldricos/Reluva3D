// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/formats/trigger.h"

#include "common/bytes.h"

#include <algorithm>
#include <iterator>

namespace reluva::starcraft {

namespace {

constexpr size_t kTriggerSize = 2400;
constexpr size_t kConditions = 16;
constexpr size_t kConditionSize = 20;
constexpr size_t kActions = 64;
constexpr size_t kActionSize = 32;

constexpr const char *kConditionNames[] = {
    "none",          "countdown",    "commands",        "brings",        "accumulates",    "kills",
    "commands most", "most at",      "most kills",      "highest score", "most resources", "switch",
    "elapsed time",  "briefing",     "opponents",       "deaths",        "commands least", "least at",
    "least kills",   "lowest score", "least resources", "score",         "always",         "never",
};

constexpr const char *kActionNames[] = {
    "none",
    "victory",
    "defeat",
    "keep trigger",
    "wait",
    "pause",
    "unpause",
    "transmission",
    "play sound",
    "show text",
    "centre view",
    "create units with settings",
    "set objectives",
    "set switch",
    "set countdown",
    "run script",
    "run script at",
    "board: units",
    "board: units at",
    "board: resources",
    "board: kills",
    "board: score",
    "kill units",
    "kill units at",
    "remove units",
    "remove units at",
    "set resources",
    "set score",
    "ping minimap",
    "show portrait",
    "mute units",
    "unmute units",
    "board: computer players",
    "goal: units",
    "goal: units at",
    "goal: resources",
    "goal: kills",
    "goal: score",
    "move location",
    "move units",
    "board: greed",
    "next scenario",
    "set doodad",
    "set invincible",
    "create units",
    "set deaths",
    "order units",
    "comment",
    "give units",
    "set hit points",
    "set energy",
    "set shields",
    "set resources left",
    "set hangar",
    "pause countdown",
    "unpause countdown",
    "draw",
    "set alliance",
    "disable debug mode",
    "enable debug mode",
};

constexpr const char *kBriefingNames[] = {
    "none",          "wait",          "play sound", "show text",    "objectives",
    "show portrait", "hide portrait", "talk",       "transmission", "allow skipping",
};

template<size_t N>
std::string nameIn(const char *const (&names)[N], uint8_t kind) {
    return kind < N ? names[kind] : "?";
}

} // namespace

Error readTriggers(std::span<const uint8_t> data, bool briefing, std::vector<Trigger> &out) {
    out.clear();
    if (data.size() % kTriggerSize != 0)
        return Error::fail("its size isn't a number of triggers'");
    for (size_t at = 0; at < data.size(); at += kTriggerSize) {
        Trigger trigger;
        for (size_t i = 0; i < kConditions; ++i) {
            const uint8_t *p = &data[at + i * kConditionSize];
            const Trigger::Condition read = {readLE32(p), readLE32(p + 4), readLE32(p + 8), readLE16(p + 12),
                                             p[14],       p[15],           p[16],           p[17]};
            if (read.kind >= std::size(kConditionNames))
                return Error::fail("a trigger has a condition of an unknown kind");
            if (read.kind != 0)
                trigger.conditions.push_back(read);
        }
        for (size_t i = 0; i < kActions; ++i) {
            const uint8_t *p = &data[at + kConditions * kConditionSize + i * kActionSize];
            const Trigger::Action read = {readLE32(p),
                                          readLE32(p + 4),
                                          readLE32(p + 8),
                                          readLE32(p + 12),
                                          readLE32(p + 16),
                                          readLE32(p + 20),
                                          readLE16(p + 24),
                                          p[26],
                                          p[27],
                                          p[28]};
            if (read.kind >= (briefing ? std::size(kBriefingNames) : std::size(kActionNames)))
                return Error::fail("a trigger has an action of an unknown kind");
            if (read.kind != 0)
                trigger.actions.push_back(read);
        }
        const std::span<const uint8_t> players = data.subspan(at + kTriggerSize - trigger.players.size());
        std::copy_n(players.begin(), trigger.players.size(), trigger.players.begin());
        out.push_back(std::move(trigger));
    }
    return Error::success();
}

std::string conditionName(uint8_t kind) {
    return nameIn(kConditionNames, kind);
}

std::string actionName(uint8_t kind, bool briefing) {
    return briefing ? nameIn(kBriefingNames, kind) : nameIn(kActionNames, kind);
}

Error GameKind::open(std::span<const uint8_t> data) {
    // The game takes no other size or version, nor larger numbers (0x448b80).
    if (data.size() != 97 || data[0] != 3)
        return Error::fail("it isn't a kind of game");
    const auto text = [&](size_t at) {
        const std::span<const uint8_t> field = data.subspan(at, 32);
        return std::string(field.begin(), std::ranges::find(field, uint8_t{0}));
    };
    name = text(1);
    choice = text(33);
    kind = readLE16(&data[65]);
    variant = readLE16(&data[67]);
    value = readLE32(&data[69]);
    if (kind >= 32 || variant >= 8)
        return Error::fail("its number is too large");
    return Error::success();
}

} // namespace reluva::starcraft
