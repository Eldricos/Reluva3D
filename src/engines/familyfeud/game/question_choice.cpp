// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/game/question_choice.h"

namespace reluva::familyfeud {

// (0x2dae)
Error drawQuestions(const QuestionSource &source, bool fastMoney, Random &random, QuestionFlags &flags,
                    QuestionSet &out) {
    const int files = fastMoney ? kFastMoneyFiles : kRoundFiles;
    auto &asked = fastMoney ? flags.fastMoney : flags.rounds;
    const auto usedUp = [&](int file) { return asked[size_t(file)][0] != 0 && asked[size_t(file)][1] != 0; };

    // The search starts after the file drawn, which so comes last.
    const int drawn = random.byClock(files);
    int file = (drawn + 1) % files;
    while (file != drawn && usedUp(file))
        file = (file + 1) % files;
    if (usedUp(file))
        for (int i = 0; i < files; ++i)
            asked[size_t(i)] = {};
    const size_t set = asked[size_t(file)][0] ? 1 : 0;
    asked[size_t(file)][set] = 1;

    // The next file's same half stands in for one that's missing, whose mark stays.
    QuestionFile questions;
    Error err = source(fastMoney, file + 1, questions);
    for (int tried = 1; err && tried < files; ++tried) {
        file = (file + 1) % files;
        if (!source(fastMoney, file + 1, questions))
            err = Error::success();
    }
    if (err)
        return err;
    out = questions.sets[set];
    if (!fastMoney && random.byClock(3) == 1)
        out[0] = out[4];
    return Error::success();
}

} // namespace reluva::familyfeud
