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
    /** @param year Today's. @param showAnswer Whether the test for a new rank shows its answer. */
    Investigation(Dashboard &dashboard, Case &theCase, Agency &agency, int year, bool showAnswer);

    Next run();

private:
    /** Goes on with the case the agent has saved, if they want to, or gives them a new one. */
    void start();
    /** Has the panel's texts say who and what the case is about. */
    void nameAll();
    /** Asks whether to go on with the saved case, and does; gives whether that has been done. */
    bool resume();
    /** Says what the case was, and takes the agent back to where they were. */
    void welcomeBack();
    /** Tells of the theft, and takes the agent to where it was. */
    void alert();
    /** A trip to the scene of the theft, back to where a case was saved, or on from there. */
    enum class Trip { kFirst, kBack, kNext };
    /** Takes the agent to a place. */
    void jump(int place, Trip trip);
    /** Counts from five to one. */
    void countDown();

    /** Shows what's behind a large button; gives the next that was pressed, or kNoButton. */
    int use(int button);
    int chooseTrip();
    int chooseSource();
    int chooseData();
    int chooseToStop();
    /** Saves the case, and goes home; gives whether it could be saved. */
    bool save();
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
    bool _showAnswer;
    std::optional<Next> _next; // once the case is over
    int _current = kSearch;    // the large button that the arrow keys start from

    std::string _description;          // of the place, as the panel shows it again and again
    int _bank = 0;                     // of the view's colours
    PictureBank _ray;                  // the scanner's
    std::optional<Canvas> _underChart; // while it's open
    Canvas _chart;
};

} // namespace reluva::carmen
