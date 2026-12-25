// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/formats/player_files.h"

#include <algorithm>
#include <optional>

namespace reluva::familyfeud {

namespace {

constexpr size_t kNameField = 16; // the winnings follow it, so a longer name runs into them

/** Text read as C's fscanf and fgetc do, with DOS's line ends as '\n'. */
class TextFile {
public:
    explicit TextFile(std::span<const uint8_t> file) {
        for (const uint8_t c : file)
            if (c != '\r')
                _text += char(c);
    }

    bool atEnd() const { return _at >= _text.size(); }
    /** The rest of the line; nothing if the file ends before the line does. */
    std::optional<std::string> line() {
        const size_t end = _text.find('\n', _at);
        if (end == std::string::npos) {
            _at = _text.size();
            return std::nullopt;
        }
        std::string text = _text.substr(_at, end - _at);
        _at = end + 1;
        return text;
    }
    /** A number after any spaces, wrapped to 32 bits; nothing if there's none. */
    std::optional<int32_t> number() {
        while (!atEnd() && (_text[_at] == ' ' || (_text[_at] >= '\t' && _text[_at] <= '\r')))
            ++_at;
        const bool negative = !atEnd() && _text[_at] == '-';
        if (!atEnd() && (_text[_at] == '-' || _text[_at] == '+'))
            ++_at;
        const size_t from = _at;
        uint32_t value = 0;
        for (; !atEnd() && _text[_at] >= '0' && _text[_at] <= '9'; ++_at)
            value = value * 10 + uint32_t(_text[_at] - '0');
        if (_at == from)
            return std::nullopt;
        return int32_t(negative ? 0 - value : value);
    }

private:
    std::string _text;
    size_t _at = 0;
};

std::vector<uint8_t> bytesOf(const std::string &text) {
    return {text.begin(), text.end()};
}

} // namespace

// By the game's own reading (0x47d2).
std::vector<Champion> readChampions(std::span<const uint8_t> file) {
    TextFile text(file);
    std::vector<Champion> champions;
    while (champions.size() < kMaxChampions) {
        const std::optional<std::string> line = text.line();
        if (!line)
            break;
        // The space parting it from the winnings before.
        const bool spaced = line->starts_with(' ');
        Champion champion{spaced ? line->substr(1, kChampionNameRoom) : line->substr(0, kNameField)};
        champion.winnings = text.number().value_or(0);
        // A name of nothing ends the list, for all that uses it.
        if (champion.name.empty())
            break;
        champions.push_back(std::move(champion));
    }
    return champions;
}

std::vector<uint8_t> writeChampions(std::span<const Champion> champions) {
    std::string text;
    for (const Champion &champion : champions.first(std::min(champions.size(), kMaxChampions)))
        text += champion.name + "\r\n" + std::to_string(champion.winnings) + " ";
    return bytesOf(text);
}

QuestionFlags readQuestionFlags(std::span<const uint8_t> file) {
    TextFile text(file);
    QuestionFlags flags;
    for (int i = 0; i < kRoundFiles; ++i)
        for (auto *sets : {&flags.rounds[i], &flags.fastMoney[i]})
            for (int &flag : *sets) {
                const std::optional<int32_t> number = text.number();
                if (!number)
                    return {};
                flag = int16_t(*number); // C's int, in the original
            }
    return flags;
}

std::vector<uint8_t> writeQuestionFlags(const QuestionFlags &flags) {
    std::string text;
    for (int i = 0; i < kRoundFiles; ++i)
        for (const auto &sets : {flags.rounds[i], flags.fastMoney[i]})
            for (const int flag : sets)
                text += std::to_string(flag) + " ";
    return bytesOf(text);
}

} // namespace reluva::familyfeud
