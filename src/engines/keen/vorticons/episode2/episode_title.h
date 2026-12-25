// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/title.h"

namespace reluva::keen::vorticons::episode2 {

/** Episode 2's title. */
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
    // The scrub that goes round the page about ordering: its place in the view, and which way it goes.
    int32_t _x = 0;
    int32_t _y = 0;
    size_t _way = 0;
};

} // namespace reluva::keen::vorticons::episode2
