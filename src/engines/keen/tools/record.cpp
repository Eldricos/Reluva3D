// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's `keen record`: plays Reluva's own game from a list of keys
// and writes down each step, as tools/keen-re's record.py does the
// original's. The two can then be compared.

#include "engines/keen/tools/record.h"

#include "devtools/tool.h"
#include "engines/keen/keyboard.h"
#include "engines/keen/tools/keys.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <ostream>
#include <sstream>
#include <utility>

namespace reluva::keen::tools {

int Command::number(size_t i) const {
    return i < arguments.size() ? std::atoi(arguments[i].c_str()) : 0;
}

// The computer.

void PlayedSystem::key(uint32_t key, bool down) {
    Event event;
    event.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    event.key = key;
    _events.push_back(event);
}

bool PlayedSystem::pollEvent(Event &event) {
    if (_events.empty())
        return false;
    event = _events.front();
    _events.pop_front();
    return true;
}

void PlayedSystem::answer(std::vector<uint32_t> keys) {
    _answers.assign(keys.begin(), keys.end());
    _nextAnswer = getMillis() + kAnswerMillis;
}

void PlayedSystem::delayMillis(uint32_t ms) {
    HeadlessSystem::delayMillis(ms);
    if (_answers.empty() && getMillis() - _stepped > kPatienceMillis)
        throw GameLeft{};
    if (_answers.empty() || getMillis() < _nextAnswer)
        return;
    key(_answers.front(), true);
    key(_answers.front(), false);
    _answers.pop_front();
    _nextAnswer = getMillis() + kAnswerMillis;
}

// The record.

Recorder::Recorder(const RecordOrder &order, PlayedSystem &system, std::ostream &out, int ticks)
    : _commands(order.commands), _sys(system), _out(out), _ticks(ticks) {
}

int Recorder::next() {
    _sys.stepped();
    write(_steps ? _ticks : 0);
    ++_steps;
    for (const uint32_t key : _toRelease)
        _sys.key(key, false);
    for (const std::string &name : _tapped)
        _held.erase(name);
    _toRelease.clear();
    _tapped.clear();
    while (_waits == 0) {
        if (_next == _commands.size())
            throw GameLeft{};
        obey(_commands[_next++]);
    }
    --_waits;
    return _ticks;
}

void Recorder::obey(const Command &command) {
    if (command.name == "ticks") {
        _ticks = command.number();
    } else if (command.name == "wait") {
        _waits = command.number();
    } else if (command.name == "finish") {
        _waits = std::numeric_limits<int>::max();
    } else if (command.name == "place") {
        place(command.number(0), command.number(1));
    } else if (command.name == "answer") {
        std::vector<uint32_t> keys;
        for (const std::string &name : command.arguments)
            keys.push_back(keyNamed(name));
        _sys.answer(keys);
        _waits = 1;
    } else {
        for (const std::string &name : command.arguments) {
            const uint32_t key = keyNamed(name);
            _sys.key(key, command.name != "release");
            if (command.name == "release")
                _held.erase(name);
            else
                _held.insert(name);
            if (command.name == "tap") {
                _toRelease.push_back(key);
                _tapped.push_back(name);
            }
        }
        if (command.name == "tap")
            _waits = 1;
    }
}

void Recorder::put(const std::string &name, const std::string &text) {
    std::string &last = _last[name];
    if (last == text)
        return;
    last = text;
    _out << "  " << name << ' ' << text << '\n';
}

bool Recorder::gone(const std::string &name) {
    if (!_last.erase(name))
        return false;
    _out << "  " << name << " gone\n";
    return true;
}

std::vector<std::string> Recorder::named(const std::string &start) const {
    std::vector<std::string> names;
    for (const auto &[name, text] : _last)
        if (name.starts_with(start))
            names.push_back(name);
    return names;
}

void Recorder::putPlane(int number, std::vector<uint16_t> &last, const std::vector<uint16_t> &now, int width) {
    for (size_t at = 0; at < std::min(last.size(), now.size()); ++at)
        if (last[at] != now[at])
            _out << "  map " << number << ' ' << at % size_t(width) << ' ' << at / size_t(width) << ' ' << now[at]
                 << '\n';
    last = now;
}

void Recorder::putStep(int ticks, const std::string &clock, int random) {
    std::string held;
    for (const std::string &name : _held)
        held += (held.empty() ? "" : "+") + name;
    _out << "step " << _steps << " ticks " << ticks << " clock " << clock << " random " << random << " keys "
         << (held.empty() ? "-" : held) << '\n';
}

std::string Recorder::hex(int value, int digits) {
    std::array<char, 16> text;
    std::snprintf(text.data(), text.size(), "%0*x", digits, unsigned(value));
    return text.data();
}

namespace {

std::vector<Command> readCommands(std::istream &in) {
    std::vector<Command> commands;
    for (std::string line; std::getline(in, line);) {
        std::istringstream words(line.substr(0, line.find('#')));
        Command command;
        words >> command.name;
        for (std::string word; words >> word;)
            command.arguments.push_back(word);
        if (!command.name.empty())
            commands.push_back(std::move(command));
    }
    return commands;
}

int cmdRecord(int argc, char **argv) {
    const std::string gameId = argc < 6 ? "" : argv[3];
    if (gameId != "keen1" && gameId != "keen2" && gameId != "keen3" && gameId != "keen4" && gameId != "keen5") {
        std::fprintf(stderr, "usage: reluva-tool keen record <game folder> <keen1 to 5> <keys file> <record> [seed]\n");
        return 2;
    }
    RecordOrder order;
    order.folder = argv[2];
    order.episode = gameId.back() - '0';
    order.seed = argc > 6 ? std::atoi(argv[6]) : 0;
    std::ifstream keys(argv[4]);
    order.commands = readCommands(keys);
    if (order.commands.empty()) {
        std::fprintf(stderr, "%s has no commands\n", argv[4]);
        return 1;
    }
    std::ofstream out(argv[5], std::ios::binary);
    out << gameId << " seed " << order.seed << '\n';
    if (const int code = order.episode <= 3 ? recordVorticons(order, out) : recordGalaxy(order, out))
        return code;
    return out ? 0 : 1;
}

const reluva::tool::Commands
    kCommands("keen", {{"record", "<game folder> <keen1 to 5> <keys file> <record> [seed]",
                        "play a level, or from the map on, from a list of keys, and write down each step", cmdRecord}});

} // namespace

} // namespace reluva::keen::tools
