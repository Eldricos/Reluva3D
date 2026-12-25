// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/formats/scores.h"

#include "common/text.h"
#include "engines/testdrive/formats/text_file.h"

#include <algorithm>
#include <charconv>
#include <cstddef>

namespace reluva::testdrive {

namespace {

constexpr size_t kName = 20; ///< Letters a name has in the file.

std::string withoutSpacesAfter(const std::string &name) {
    return name.substr(0, name.find_last_not_of(' ') + 1);
}

// False if there's no number, or something after it.
template<typename Number>
bool readNumber(const std::string &text, int base, Number &out) {
    const std::string trimmed = text::trim(text);
    const char *end = trimmed.data() + trimmed.size();
    const auto [stop, error] = std::from_chars(trimmed.data(), end, out, base);
    return error == std::errc() && stop == end;
}

} // namespace

uint8_t scoreChecksum(const std::string &line, size_t place) {
    constexpr uint8_t kPolynomial = 0xb8;
    auto sum = uint8_t(place);
    for (const char c : line + '\n') {
        sum ^= uint8_t(c);
        for (int bit = 0; bit < 8; ++bit)
            sum = uint8_t(sum & 1 ? sum >> 1 ^ kPolynomial : sum >> 1);
    }
    return sum;
}

std::vector<Score> readScores(std::span<const uint8_t> file) {
    const std::vector<std::string> lines = textLines(file);
    std::vector<Score> scores;
    for (size_t i = 0; i + 1 < lines.size() && scores.size() < kMostScores; i += 2) {
        const std::string &line = lines[i];
        unsigned sum = 0;
        Score score;
        // A wrong one's place goes to the next, for its checksum too (0x1425).
        if (line.size() > 2 * kName && readNumber(lines[i + 1], 16, sum) && sum == scoreChecksum(line, scores.size()) &&
            readNumber(line.substr(2 * kName), 10, score.points)) {
            score.driver = withoutSpacesAfter(line.substr(0, kName));
            score.car = withoutSpacesAfter(line.substr(kName, kName));
            scores.push_back(score);
        }
    }
    return scores;
}

// By 0x162e.
std::vector<uint8_t> writeScores(const std::vector<Score> &scores) {
    std::string out;
    for (size_t place = 0; place < kMostScores; ++place) {
        const Score score = place < scores.size() ? scores[place] : Score{};
        std::string line = score.driver.substr(0, kName);
        line.resize(kName, ' ');
        line += score.car.substr(0, kName);
        line.resize(2 * kName, ' ');
        line += std::to_string(score.points);
        std::string sum(2, ' ');
        sum.resize(size_t(std::to_chars(sum.data(), sum.data() + sum.size(), scoreChecksum(line, place), 16).ptr -
                          sum.data()));
        out += line + "\r\n" + sum + "\r\n";
    }
    return {out.begin(), out.end()};
}

bool isBestScore(const std::vector<Score> &scores, int32_t points) {
    return points > (scores.size() < kMostScores ? 0 : scores[kMostScores - 1].points);
}

// By 0x1559.
void addScore(std::vector<Score> &scores, const Score &score) {
    const auto place = std::ranges::find_if(scores, [&](const Score &other) { return other.points < score.points; });
    scores.insert(place, score);
    if (scores.size() > kMostScores)
        scores.pop_back();
}

} // namespace reluva::testdrive
