// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Family Feud commands for its rules: what an answer counts
// as, and whole games played by a script. Both are for holding the rules
// against the original's (docs/engines/familyfeud/REVERSE_ENGINEERING.md).

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/familyfeud/game/computer.h"
#include "engines/familyfeud/game/game.h"
#include "engines/familyfeud/game_data.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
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

/** Ends the command: a script that doesn't fit the game says nothing of the rules. */
[[noreturn]] void stop(const std::string &why) {
    std::fprintf(stderr, "%s\n", why.c_str());
    std::exit(1);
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

/** What the players do and the clock says, a line each: a word, and what goes with it. */
class Script {
public:
    explicit Script(const std::string &path) : _file(path) {
        if (!_file)
            stop(path + " can't be read");
        advance();
    }

    bool atEnd() const { return _word.empty(); }
    /** The next line, if it's that word: what comes after it. */
    std::optional<std::string> take(const std::string &word) {
        if (_word != word)
            return std::nullopt;
        std::string rest = _rest;
        advance();
        return rest;
    }
    /** The same, where nothing else will do. */
    std::string need(const std::string &word) {
        if (const auto rest = take(word))
            return *rest;
        stop("line " + std::to_string(_line) + " is \"" + _word + "\", where the game wants \"" + word + "\"");
    }
    int needNumber(const std::string &word) { return std::atoi(need(word).c_str()); }

private:
    void advance() {
        std::string line;
        std::getline(_file, line);
        ++_line;
        const size_t space = line.find(' ');
        _word = line.substr(0, space);
        _rest = space == std::string::npos ? "" : line.substr(space + 1);
    }

    std::ifstream _file;
    std::string _word;
    std::string _rest;
    int _line = 0;
};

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

        check(_game.startFastMoney());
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
    Records records;
    std::vector<uint8_t> bytes;
    if (const auto path = reluva::fs::findFile(argv[2], "champs.lst"); path && reluva::readFile(*path, bytes))
        records.champions = readChampions(bytes);
    if (const auto path = reluva::fs::findFile(argv[2], "flags.ff"); path && reluva::readFile(*path, bytes))
        records.asked = readQuestionFlags(bytes);
    Script script(argv[3]);
    ScriptedGame game(data, script, records);
    while (!script.atEnd())
        game.play();
    for (const Champion &champion : records.champions)
        std::printf("champion %d %s\n", champion.winnings, champion.name.c_str());
    const std::vector<uint8_t> asked = writeQuestionFlags(records.asked);
    std::printf("asked %s\n", std::string(asked.begin(), asked.end()).c_str());
    return 0;
}

const Commands kCommands("familyfeud",
                         {
                             {"match", "<game folder> qs|fq <number> <question, 1-10>",
                              "for each line of the standard input, print which of a question's answers it counts as",
                              cmdMatch},
                             {"play", "<game folder> <script>",
                              "play whole games by a script of the players' answers and the clock", cmdPlay},
                         });

} // namespace
