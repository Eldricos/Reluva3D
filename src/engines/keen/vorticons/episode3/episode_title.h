// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/title.h"

namespace reluva::keen::vorticons::episode3 {

/** Episode 3's title. */
class EpisodeTitle : public Title {
public:
    using Title::Title;

protected:
    Page scoresPage() override;
    Page orderingPage() const override;
    void startFigure() override;
    void moveFigure(const Page &page, int step) override;
    void showPreviews() override;
    int helpKeyColumn() const override { return 19; }

private:
    void startle(const Page &page);

    // The Foob that comes along on the page about ordering, sees Keen and
    // runs: where it is, from the page's left, and how far it goes a step;
    // for how many steps still; and how many until the next one comes.
    int32_t _foobX = 0;
    int32_t _speed = 0;
    int _steps = 0;
    int _waiting = 0;
};

} // namespace reluva::keen::vorticons::episode3
