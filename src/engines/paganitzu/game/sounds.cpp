// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/game/sounds.h"

#include "audio/basic_sound.h"
#include "audio/pc_speaker.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

namespace reluva::paganitzu {

namespace {

/** What a SOUND statement is given: a frequency in Hz, and ticks of the clock. */
struct Beep {
    int frequency;
    float ticks;
};

/** Either a PLAY statement's string, or SOUND statements. */
struct Effect {
    std::string_view play;
    std::array<Beep, 3> beeps{};
};

constexpr Effect beeps(Beep first, Beep second = {}, Beep third = {}) {
    return {{}, {{first, second, third}}};
}
constexpr Effect play(std::string_view tune) {
    return {tune, {}};
}

constexpr Effect kNone{};
constexpr Effect kFanfare = play("mfo4l20t150cdefgmb");
constexpr Effect kFourNotes = play("mbl64t255o2fgo1fg");
constexpr Effect kRising = beeps({1100, 1}, {1200, 1}, {1300, 1});
constexpr Effect kFalling = beeps({600, .5f}, {400, .5f}, {200, .5f});
constexpr Effect kSilence = beeps({0, .5f});

// By number, from each part's one routine for sounds: 0986:2ac0 in paga1.002, 0cee:1ec9 in paga2.002 and 0bc7:1e92 in
// paga3.002 (the latter two wait as well: a 3 asks for a sound).
constexpr std::array<Effect, 18> kPart1{{
    beeps({4000, .5f}, {6000, .5f}),
    beeps({1000, .05f}),
    beeps({40, .05f}),
    kFanfare,
    kFourNotes,
    kFourNotes,
    beeps({4000, .05f}, {1000, .05f}),
    play("mbt255l64o3acego4acego5aceg"),
    kRising,
    kRising,
    kFalling,
    beeps({5000, .05f}),
    kSilence,
    beeps({200, .05f}),
    beeps({200, .05f}),
    beeps({400, .05f}),
    beeps({100, .5f}, {1000, .5f}),
    beeps({40, .05f}, {140, .05f}),
}};
constexpr std::array<Effect, 19> kPart2{{
    beeps({4000, .5f}, {6000, .1f}),
    beeps({1000, .05f}),
    beeps({40, .05f}),
    kFanfare,
    beeps({100, .2f}, {50, .2f}),
    kFourNotes,
    beeps({4000, .05f}, {1000, .05f}),
    play("mbt255l64o3acego2acego1aceg"),
    beeps({1000, .5f}, {1900, .5f}),
    kRising,
    kFalling,
    beeps({5000, .05f}),
    kSilence,
    beeps({1000, .05f}, {1900, .05f}),
    beeps({200, .05f}),
    beeps({400, .05f}),
    beeps({100, .5f}, {1000, .5f}),
    beeps({40, .05f}, {140, .05f}),
    kNone,
}};
constexpr std::array<Effect, 19> kPart3{{
    beeps({4000, .5f}, {6000, .1f}),
    beeps({1000, .05f}),
    beeps({40, .05f}),
    kFanfare,
    beeps({100, .2f}, {50, .2f}),
    kFourNotes,
    play("mbt255l64o4ceo3ce"),
    kNone,
    kNone,
    kRising,
    kFalling,
    beeps({5000, .05f}),
    kSilence,
    beeps({100, .5f}, {1000, .5f}),
    beeps({200, .05f}),
    beeps({400, .05f}),
    beeps({100, .5f}, {1000, .5f}),
    beeps({40, .05f}, {140, .05f}),
    kNone,
}};

std::span<const Effect> effects(int part) {
    if (part == 1)
        return kPart1;
    if (part == 2)
        return kPart2;
    return part == 3 ? std::span<const Effect>(kPart3) : std::span<const Effect>();
}

} // namespace

int soundCount(int part) {
    return int(effects(part).size());
}

Notes makeNotes(int part, int number) {
    Notes made;
    if (number < 1 || number > soundCount(part))
        return made;
    const Effect &effect = effects(part)[size_t(number - 1)];
    audio::BasicSound basic;
    if (!effect.play.empty()) {
        basic.play(effect.play, made.notes);
        made.isTune = true;
    }
    for (const Beep &beep : effect.beeps)
        if (beep.ticks > 0)
            basic.sound(beep.frequency, beep.ticks, made.notes);
    return made;
}

audio::Sound makeSound(int part, int number) {
    const Notes made = makeNotes(part, number);
    return made.notes.empty() ? audio::Sound() : audio::renderSpeaker(made.notes);
}

} // namespace reluva::paganitzu
