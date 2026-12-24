// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/clue/own_text.h"

namespace reluva::clue {

namespace {

// The fonts by dialogInfo.res's numbers: where each line is put.
constexpr int kSmall = 0;  // the players' seats, the network chat
constexpr int kTicker = 2; // labels and buttons of the menus
constexpr int k14pt = 3;   // the network's messages
constexpr int k18ptUp = 5; // Connection Options' buttons
constexpr int kLargeU = 6; // titles

} // namespace

// The ticker's font has no apostrophe, brackets or dash: its lines are
// written without them.
const std::vector<OwnText> &ownText() {
    static const std::vector<OwnText> kText = {
        {"Novice CPU", kSmall},
        {"Normal CPU", kSmall},
        {"Expert CPU", kSmall},
        {"Human", kSmall},
        {"is|%1", kSmall},
        {"Game %1", kTicker},
        {"Internet|by address", k18ptUp},
        {"Join Game", kLargeU},
        {"Please Enter the Address of the Host", kTicker},
        {"No such address. Please Enter the Address of the Host", kTicker},
        {"Cannot host: %1", kTicker},
        {"Cannot connect: %1", kTicker},
        {"%1 Game", kTicker},
        {"%1: %2/%3", kTicker},
        {"%1: %2/%3 playing", kTicker},
        {"Hosting on port %1.", kSmall},
        {"Connecting to %1 ...", kSmall},
        {"Variant: No Die Roll.", kSmall},
        {"Variant: Classic.", kSmall},
        {"%1 has joined.", kSmall},
        {"%1 has joined, with other files.", kSmall},
        {"A player has left.", kSmall},
        {"The host plays other files.", kSmall},
        {"The Game Session|Has Been Lost", k14pt},
        {"No game answered at|that address", k14pt},
        {"The game has already begun.", k14pt},
        {"The game is full.", k14pt},
        {"The host plays only with|the same files as its own.", k14pt},
    };
    return kText;
}

std::string ownTextFile() {
    std::string out;
    for (const OwnText &line : ownText())
        out += std::string(line.english) + "\r\n";
    return out;
}

std::string withArgs(std::string_view text, const std::vector<std::string> &args) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 1 < text.size() && text[i + 1] >= '1' && text[i + 1] <= '9') {
            const size_t n = size_t(text[i + 1] - '1');
            if (n < args.size())
                out += args[n];
            ++i;
        } else {
            out += text[i];
        }
    }
    return out;
}

std::optional<std::vector<std::string>> argsOf(std::string_view pattern, std::string_view line) {
    std::vector<std::string> args;
    size_t at = 0;
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == '%' && i + 1 < pattern.size() && pattern[i + 1] >= '1' && pattern[i + 1] <= '9') {
            const size_t n = size_t(pattern[i + 1] - '1');
            // What it stands for runs to the pattern's next text, or its end.
            size_t next = i + 2;
            while (next < pattern.size() && pattern[next] != '%')
                ++next;
            const std::string_view after = pattern.substr(i + 2, next - i - 2);
            size_t end = line.size();
            if (!after.empty()) {
                end = next == pattern.size() ? line.rfind(after) : line.find(after, at);
                if (end == std::string_view::npos || end < at)
                    return std::nullopt;
            }
            if (args.size() <= n)
                args.resize(n + 1);
            args[n] = std::string(line.substr(at, end - at));
            at = end;
            ++i;
        } else {
            if (at >= line.size() || line[at] != pattern[i])
                return std::nullopt;
            ++at;
        }
    }
    if (at != line.size())
        return std::nullopt;
    return args;
}

} // namespace reluva::clue
