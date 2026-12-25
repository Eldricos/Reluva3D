// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/formats/scores.h"

#include "common/text.h"
#include "engines/testdrive/formats/text_file.h"

#include <charconv>
#include <cstddef>

namespace reluva::testdrive {

namespace {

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
    constexpr size_t kMost = 8;
    constexpr size_t kName = 20;
    const std::vector<std::string> lines = textLines(file);
    std::vector<Score> scores;
    for (size_t i = 0; i + 1 < lines.size() && scores.size() < kMost; i += 2) {
        const std::string &line = lines[i];
        unsigned sum = 0;
        Score score;
        // A wrong one's place goes to the next, for its checksum too (0x1425).
        if (line.size() > 2 * kName && readNumber(lines[i + 1], 16, sum) && sum == scoreChecksum(line, scores.size()) &&
            readNumber(line.substr(2 * kName), 10, score.points)) {
            score.driver = text::trim(line.substr(0, kName));
            score.car = text::trim(line.substr(kName, kName));
            scores.push_back(score);
        }
    }
    return scores;
}

} // namespace reluva::testdrive
