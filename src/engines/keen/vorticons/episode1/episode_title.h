// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/title.h"

namespace reluva::keen::vorticons::episode1 {

/** Episode 1's title. */
class EpisodeTitle : public Title {
public:
    using Title::Title;

protected:
    Page scoresPage() override;
    Page orderingPage() const override;
    void startFigure() override;
    void moveFigure(const Page &page, int step) override;
    void showPreviews() override;

private:
    // The creature on the page about ordering: which of its places it's at, for how long, and its picture.
    size_t _place = 0;
    int _stepsHere = 0;
    int _picture = 0;
};

} // namespace reluva::keen::vorticons::episode1
