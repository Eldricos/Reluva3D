// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/game/agency.h"
#include "engines/carmen/game/capture_robot.h"
#include "engines/carmen/game/case.h"
#include "engines/carmen/game/dashboard.h"

#include <optional>
#include <string>

namespace reluva::carmen {

/** What an agent does after a case. */
enum class Next { kCase, kHome };

/** A case as an agent works on it in the Chronoskimmer, from the Chief's alert to what the Chief says at its end. */
class Investigation {
public:
    /** @param year Today's. */
    Investigation(Dashboard &dashboard, Case &theCase, Agency &agency, int year);

    Next run();

private:
    /** Tells of the theft, and takes the agent to where it was. */
    void start();
    /** Has the panel say something till the player goes on. */
    void tell(const std::string &words);
    /** Takes the agent to a place. @param first Whether that's to where the theft was, with more ado. */
    void jump(int place, bool first);
    /** Counts from five to one. */
    void countDown();

    /** Shows what's behind a large button; gives the next that was pressed, or kNoButton. */
    int use(int button);
    int chooseTrip();
    int chooseSource();
    int chooseData();
    int chooseToStop();
    /** Goes back to what the panel says of the place. */
    int goBack(int button);

    void drawChart();
    void openChart();
    void closeChart();
    /** @param at How far down from its place it is at each step. */
    void slideChart(int (*at)(int step));

    /** Leaves for nowhere, where another case comes. */
    void drift();
    /** Goes back to Acme's. */
    void goHome();
    /** Ends the case. @param caught Whether the thief has been found. */
    void end(bool caught);
    void congratulate(CaptureRobot &robot);
    /** @param robot None if the thief hasn't been found. */
    void commiserate(std::optional<CaptureRobot> &robot);

    Dashboard &_dashboard;
    Case &_case;
    Agency &_agency;
    int _year;
    std::optional<Next> _next; // once the case is over
    int _current = kSearch;    // the large button that the arrow keys start from

    std::string _description;          // of the place, as the panel shows it again and again
    int _bank = 0;                     // of the view's colours
    PictureBank _ray;                  // the scanner's
    std::optional<Canvas> _underChart; // while it's open
    Canvas _chart;
};

} // namespace reluva::carmen
