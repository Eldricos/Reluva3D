// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Family Feud commands for its rules: what an answer counts
// as, and whole games played by a script. Both are for holding the rules
// against the original's (docs/engines/familyfeud/REVERSE_ENGINEERING.md).

#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/familyfeud/game/computer.h"
#include "engines/familyfeud/game/game.h"
#include "engines/familyfeud/game_data.h"
#include "engines/familyfeud/record_files.h"
#include "engines/familyfeud/tools/script.h"
#include "engines/familyfeud/tools/wordings.h"

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
using namespace reluva::familyfeud;

int usage(const char *rest) {
    std::fprintf(stderr, "usage: reluva-tool familyfeud %s\n", rest);
    return 2;
}

int failed(const reluva::Error &err) {
    std::fprintf(stderr, "%s\n", err.message.c_str());
    return 1;
}

/** An answer typed key by key: '\b' takes one back. */
TypedLine typed(const std::string &keys, size_t most) {
    TypedLine line(most);
    for (const char key : keys)
        if (key == '\b')
            line.takeBack();
        else
            line.type(key);
    line.finish();
    return line;
}

// Which answer each line of the standard input counts as, and how it's left spelt.
int cmdMatch(int argc, char **argv) {
    const std::string kind = argc == 6 ? argv[3] : "";
    const int number = argc == 6 ? std::atoi(argv[5]) : 0;
    if ((kind != "qs" && kind != "fq") || number < 1 || number > kSetsPerFile * kQuestionsPerSet)
        return usage("match <game folder> qs|fq <number> <question, 1-10>");
    GameData data;
    if (const reluva::Error err = data.open(argv[2]))
        return failed(err);
    QuestionFile file;
    if (const reluva::Error err = data.questions(kind == "fq", std::atoi(argv[4]), file))
        return failed(err);
    const size_t index = size_t(number - 1);
    const std::vector<Answer> &answers = file.sets[index / kQuestionsPerSet][index % kQuestionsPerSet].answers;
    const Matcher matcher(data.program().pairSwaps(), data.program().letterSwaps());
    for (std::string keys; std::getline(std::cin, keys);) {
        TypedLine line = typed(keys, kAnswerLength);
        const std::optional<size_t> found = matcher.find(answers, line);
        std::printf("%d %s\n", found ? int(*found) + 1 : 0, line.text().c_str());
    }
    return 0;
}

// Every answer there is as a player might type it, right and with each slip there can be.
int cmdAnswers(int argc, char **argv) {
    if (argc != 3)
        return usage("answers <game folder>");
    GameData data;
    if (const reluva::Error err = data.open(argv[2]))
        return failed(err);
    const Matcher matcher(data.program().pairSwaps(), data.program().letterSwaps());
    int count = 0;
    int meant = 0;
    int others = 0;
    const auto tryAll = [&](const std::vector<Answer> &answers, size_t place) {
        std::string found;
        uint32_t spelt = 0;
        for (const std::string &wording : wordings(answers[place].pattern)) {
            std::vector<std::string> ways = misspellings(wording);
            ways.insert(ways.begin(), wording);
            for (const std::string &way : ways) {
                TypedLine line = typed(way, kAnswerLength);
                const std::optional<size_t> counts = matcher.find(answers, line);
                spelt = reluva::crc32(reinterpret_cast<const uint8_t *>(line.text().data()), line.text().size(), spelt);
                found += " " + std::to_string(counts ? *counts + 1 : 0);
                ++count;
                meant += int(counts == place);
                others += int(counts && counts != place);
            }
        }
        std::printf("  %zu:%s, left as %08x\n", place + 1, found.c_str(), spelt);
    };
    for (const bool fastMoney : {false, true})
        for (int number = 1; number <= (fastMoney ? kFastMoneyFiles : kRoundFiles); ++number) {
            QuestionFile file;
            if (const reluva::Error err = data.questions(fastMoney, number, file))
                return failed(err);
            for (int i = 0; i < kSetsPerFile * kQuestionsPerSet; ++i) {
                std::printf("%s, question %d\n", questionFileName(fastMoney, number).c_str(), i + 1);
                const Question &question = file.sets[size_t(i / kQuestionsPerSet)][size_t(i % kQuestionsPerSet)];
                for (size_t place = 0; place < question.answers.size(); ++place)
                    tryAll(question.answers, place);
            }
        }
    std::printf("%d typed: %d count as the answer meant, %d as another, %d as none\n", count, meant, others,
                count - meant - others);
    return 0;
}

/** Plays games as a script says, printing what comes of each step. */
class ScriptedGame {
public:
    ScriptedGame(const GameData &data, Script &script, Records &records)
        : _script(script), _random([this] { return uint16_t(_script.needNumber("clock")); }), _computer(_random),
          _matcher(data.program().pairSwaps(), data.program().letterSwaps()),
          _game(
              [&data](bool fastMoney, int number, QuestionFile &out) { return data.questions(fastMoney, number, out); },
              data.program(), _random, records) {}

    /** One game, to its end. */
    void play() {
        check(_game.start());
        const int players = _script.needNumber("players");
        _game.setPlayers(players);
        for (int family = 0; family < players; ++family)
            name(family);
        std::printf("families %s, %s\n", _game.family(0).name.c_str(), _game.family(1).name.c_str());
        do
            playRound();
        while (_game.nextRound());

        check(_game.drawFastMoney());
        _game.startFastMoney();
        if (_game.family(_game.leader()).computer)
            std::printf("excuse %d\n", _game.excuse() + 1);
        else
            playFastMoney();
        const int32_t winnings = _game.winnings();
        if (const auto place = _game.finish())
            std::printf("won %d, champion %zu\n", winnings, *place + 1);
    }

private:
    static void check(const reluva::Error &err) {
        if (err)
            stop(err.message);
    }
    bool computersTurn(int family) const { return _game.family(family).computer; }
    void score(int32_t pot) const {
        std::printf("score %d %d %d\n", pot, _game.family(0).score, _game.family(1).score);
    }

    void name(int family) {
        bool named = false;
        while (!named) {
            if (const auto place = _script.take("champion"))
                named = _game.setChampion(family, size_t(std::atoi(place->c_str())) - 1);
            else
                named = _game.setName(family, typed(_script.need("name"), kChampionNameRoom).text());
        }
    }

    int ring() {
        if (!computersTurn(1))
            return _script.needNumber("ring") - 1;
        RingRace race(_random);
        while (true) {
            RingRace::Key key = RingRace::Key::kNone;
            if (const std::string pressed = _script.need("look"); pressed == "space")
                key = RingRace::Key::kRing;
            else if (!pressed.empty())
                key = RingRace::Key::kOther;
            if (const auto family = race.look(key))
                return *family;
        }
    }

    std::optional<size_t> answer(const Round &round) {
        if (computersTurn(round.family()))
            return _computer.knows() ? std::optional(_computer.pick(round)) : std::nullopt;
        if (_script.take("late"))
            return std::nullopt;
        TypedLine line = typed(_script.need("answer"), kAnswerLength);
        return _matcher.find(round.question().answers, line);
    }

    void playRound() {
        Round &round = _game.round();
        while (round.stage() != Round::Stage::kOver) {
            if (round.stage() == Round::Stage::kRing) {
                round.ring(ring());
                std::printf("round %d, %d rang\n", _game.roundNumber() + 1, round.family() + 1);
                continue;
            }
            if (round.stage() == Round::Stage::kChoice) {
                const bool play = computersTurn(round.family()) ? _computer.plays() : _script.needNumber("choice") == 1;
                round.choose(play);
                std::printf("family %d plays\n", (round.family() + 1));
                continue;
            }
            if (round.stage() == Round::Stage::kEither)
                std::printf("turn %d, all of them\n", round.family() + 1);
            else
                std::printf("turn %d, member %d\n", round.family() + 1, round.member() + 1);
            const int strikes = round.strikes();
            const std::optional<size_t> given = answer(round);
            const Verdict verdict = round.answer(given);
            if (verdict == Verdict::kRight) {
                open(round, *given);
                score(round.pot());
            } else if (verdict == Verdict::kUsed) {
                std::printf("used\n");
            } else if (round.strikes() > strikes) {
                std::printf("strike %d\n", round.strikes());
            } else {
                std::printf("wrong\n");
            }
        }
        _game.endRound();
        score(0);
        for (size_t i = 0; i < round.question().answers.size(); ++i)
            if (!round.isOpen(i))
                open(round, i);
    }
    static void open(const Round &round, size_t answer) {
        std::printf("open %zu %d\n", answer + 1, round.question().answers[answer].points);
    }

    void playFastMoney() {
        FastMoney &fastMoney = _game.fastMoney();
        std::printf("fast money: %d, %d\n", fastMoney.member(0) + 1, fastMoney.member(1) + 1);
        while (fastMoney.stage() != FastMoney::Stage::kOver) {
            if (fastMoney.stage() == FastMoney::Stage::kReveal) {
                const FastMoney::Shown shown = fastMoney.reveal();
                std::printf("shows %d %s\n", shown.points, shown.text.c_str());
                score(fastMoney.points());
                continue;
            }
            const auto late = _script.take("late");
            TypedLine line = typed(late ? *late : _script.need("answer"), kFastMoneyLength);
            if (late)
                line.drop();
            if (!fastMoney.answer(line))
                std::printf("used\n");
        }
    }

    Script &_script;
    Random _random;
    ComputerFamily _computer;
    Matcher _matcher;
    Game _game;
};

// Plays whole games by a script, from the champions and the questions asked in the folder, which it doesn't write.
int cmdPlay(int argc, char **argv) {
    if (argc != 4)
        return usage("play <game folder> <script>");
    GameData data;
    if (const reluva::Error err = data.open(argv[2]))
        return failed(err);
    Records records = RecordFiles(argv[2], {}).load();
    Script script(argv[3]);
    ScriptedGame game(data, script, records);
    while (!script.atEnd())
        game.play();
    printRecords(records);
    return 0;
}

const Commands kCommands("familyfeud",
                         {
                             {"match", "<game folder> qs|fq <number> <question, 1-10>",
                              "for each line of the standard input, print which of a question's answers it counts as",
                              cmdMatch},
                             {"answers", "<game folder>",
                              "type every answer to every question, right and with each letter left out, doubled or "
                              "changed over: which one each counts as",
                              cmdAnswers},
                             {"play", "<game folder> <script>",
                              "play whole games by a script of the players' answers and the clock", cmdPlay},
                         });

} // namespace
