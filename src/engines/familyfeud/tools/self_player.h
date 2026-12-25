// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/formats/player_files.h"
#include "engines/familyfeud/game_data.h"
#include "engines/familyfeud/ui/host.h"

#include <cstdint>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace reluva::familyfeud {

/**
 * A host that plays by itself, for games with nobody at them: what the
 * players press and what the clock says come from a seed, so that a run is
 * the same every time. It knows what's asked from the sets of questions that
 * get marked, and answers well or badly by turns. Each picture is printed as
 * a checksum, with how long it's shown.
 */
class SelfPlayer : public Host {
public:
    /** Both have to outlive it; `asked` is what the games mark as asked. */
    SelfPlayer(const GameData &data, const QuestionFlags &asked, uint32_t seed)
        : _data(data), _asked(asked), _seen(asked), _random(seed) {}

    /** What has been played so far. */
    ///@{
    int games() const { return _games; }
    int fastMoneys() const { return _fastMoneys; }
    int pictures() const { return _pictures; }
    ///@}
    /** Prints how long the last picture was shown. */
    void finish() { endPicture(); }

    bool left() const override { return false; }
    void wait(const Surface &picture, int sixteenths) override;
    Key key(const Surface &picture, Asked asked) override;
    std::optional<Key> pressed(const Surface &picture, Asked asked) override;
    void play(TuneId tune) override;
    void silence() override;
    void startClock() override {}
    void stopClock() override {}
    uint16_t ticks() const override;

private:
    int below(int n) const;
    void show(const Surface &picture);
    void endPicture();
    void say(const std::string &what);

    /** Looks which questions are asked now. */
    void noticeQuestions();
    void startRound();
    /** Decides what's typed next, key by key. */
    void planLine();
    std::string roundAnswer();
    std::string fastMoneyAnswer();
    /** One way to type an answer, now and then misspelt. */
    std::string spell(const Answer &answer);

    const GameData &_data;
    const QuestionFlags &_asked;
    QuestionFlags _seen; // as `_asked` was at the last look
    mutable std::mt19937 _random;

    std::vector<uint8_t> _picture;
    uint32_t _sum = 0;
    int _shownFor = 0; // sixteenths of a second
    int _pictures = 0;

    int _games = 0;
    int _fastMoneys = 0;
    int _skill = 0; // how many answers in a hundred are meant to be right
    QuestionSet _questions;
    bool _isFastMoney = false;
    int _round = -1;        // from 0; -1 till the first
    std::set<size_t> _said; // answers given in this round
    bool _ringing = false;
    int _looksToRing = 0;

    size_t _line = 0; // of Fast Money's: five for each of the two
    std::vector<std::optional<size_t>> _firstSaid;
    bool _repeated = false; // the first's answer was just given again

    bool _typing = false;
    std::vector<Key> _keys; // still to be typed, the last first
    int _looksPerKey = 1;
    int _looks = 0;
};

} // namespace reluva::familyfeud
