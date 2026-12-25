// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/part3/teller.h"

#include <array>
#include <cstddef>

namespace reluva::paganitzu::part3 {

/**
 * The last of Part 3's ending, in the Skull Oracle's chamber
 * (docs/engines/paganitzu/systems/ending.md#part-3s). The scene must
 * outlive it.
 */
class Battle : private Teller {
public:
    explicit Battle(Scene &scene) : Teller(scene) {}

    void play();

private:
    void loadPictures();
    void theTwoArrive();
    void omigoshComes();
    void alStrikes();
    void omigoshInPain();
    void tearFalls();
    void spiritLeaves();
    void pitOpens();
    void spiritReturns();
    void devascoLeaps();
    void afterwards();
    void atSunset();

    /** Maria's face, in a window of its own while the pain goes on. */
    void showFace(int face);
    void pain(int seconds, bool mayFalter);

    /** The two fires burn for so many seconds. */
    void burn(int seconds);
    void flames();
    /** The same, with the god's spirit at `_spiritAt`. */
    void hover(int seconds) { hoverFor(stepsIn(seconds)); }
    void hoverFor(int steps);
    /** Moves the spirit, and lets it be there for a step. */
    void hoverTo(Point at);
    void takeSpiritAway();
    /** How many of the two ticks that a step takes make so many seconds. */
    static int stepsIn(int seconds) { return (Scene::ticksIn(seconds) + 1) / 2; }

    /** Says a message over a part of the picture, and puts that back; the spirit hovers meanwhile, or not. */
    ///@{
    void speak(int message, Rect box, int seconds);
    void speakOfSpirit(int message, Rect box, int seconds);
    ///@}

    void al(size_t picture);
    void devasco(size_t picture);
    void omigosh(size_t picture);

    std::array<Surface, 2> _fires;
    std::array<Surface, 8> _als;
    std::array<Surface, 5> _devascos;  // to the third, as he casts his spell; then as the pit opens
    std::array<Surface, 5> _leaps;     // Devasco's, with the spirit
    std::array<Surface, 12> _omigoshs; // Maria's pictures, the god in her or not
    std::array<Surface, 4> _faces;
    std::array<Surface, 2> _embraces;
    std::array<Surface, 2> _spirits;
    std::array<Surface, 2> _spiritMasks;
    Surface _behindSpirit;
    Point _spiritAt;
    size_t _phase = 0;
};

} // namespace reluva::paganitzu::part3
