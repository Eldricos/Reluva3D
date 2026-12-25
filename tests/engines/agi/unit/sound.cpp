// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: reading a sound's four parts.

#include "engines/agi/formats/sound.h"

#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::agi;

namespace {

/** A sound of one tone, two silent parts that are the same bytes, and one burst of noise. */
test::Bytes madeUpSound() {
    test::Bytes out;
    test::addLE16(out, 8);
    test::addLE16(out, 18);
    test::addLE16(out, 18);
    test::addLE16(out, 20);
    out.insert(out.end(), {0x2c, 1, 0x0f, 0x8e, 0x93}); // 300 ticks, divisor 254
    out.insert(out.end(), {10, 0, 0, 0x80, 0x9f});
    out.insert(out.end(), {0xff, 0xff});
    out.insert(out.end(), {5, 0, 0, 0xe6, 0xf0});
    out.insert(out.end(), {0xff, 0xff});
    return out;
}

void testNotes() {
    const test::Bytes bytes = madeUpSound();
    Sound sound;
    CHECK(!parseSound(bytes, sound));
    CHECK(sound.size == bytes.size());
    CHECK(sound.duration() == 310);
    CHECK(sound.parts[0].size() == 2 && sound.parts[1].empty() && sound.parts[2].empty());
    CHECK(sound.parts[kNoisePart].size() == 1);
    if (sound.parts[0].size() != 2 || sound.parts[kNoisePart].size() != 1)
        return;
    const Note &tone = sound.parts[0][0];
    CHECK(tone.duration == 300 && tone.pitch == 254 && tone.attenuation == 3);
    CHECK(std::abs(tone.frequency() - 440.4) < 0.05);
    const Note &rest = sound.parts[0][1];
    CHECK(rest.attenuation == kSilent && rest.frequency() == 0);
    const Note &noise = sound.parts[kNoisePart][0];
    CHECK(noise.duration == 5 && noise.pitch == 6 && noise.attenuation == 0);
}

void testDamaged() {
    const test::Bytes whole = madeUpSound();
    Sound sound;
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(parseSound(std::span(whole).first(size), sound));
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.sound",
                                        {
                                            {"notes", [](const std::filesystem::path &) { testNotes(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
