// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/values.h"

#include "common/text.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace reluva::tgb {

namespace {

// Windows's own C library, which the program has, says these so.
std::string unusualText(double value) {
    if (std::isinf(value))
        return value < 0 ? "-1.#INF" : "1.#INF";
    return std::signbit(value) ? "-1.#IND" : "1.#QNAN";
}

// A number's first digits and its power of ten. It has only 17 digits before
// it's rounded, and a half goes away from 0: other libraries go to the even.
struct Digits {
    std::string digits;
    int exponent;
};

Digits roundedDigits(double value, int count) {
    constexpr int kExact = 17;
    const std::string all = text::format("%.*e", kExact - 1, std::fabs(value));
    Digits out{all.substr(0, 1) + all.substr(2, kExact - 1), std::atoi(all.c_str() + all.find('e') + 1)};
    if (count >= kExact)
        return out;
    if (count < 0) {
        out.digits.clear();
        return out;
    }
    const bool up = out.digits[size_t(count)] >= '5';
    out.digits.resize(size_t(count));
    if (!up)
        return out;
    int at = count - 1;
    while (at >= 0 && out.digits[size_t(at)] == '9')
        out.digits[size_t(at--)] = '0';
    if (at >= 0) {
        out.digits[size_t(at)]++;
    } else {
        out.digits.insert(out.digits.begin(), '1');
        out.exponent++;
    }
    return out;
}

bool isSpace(char c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

// The part of a text that Windows's library reads as a number: std::strtod
// also takes "0x10", "inf" and "nan".
std::string numberStart(std::string_view text) {
    size_t at = 0;
    while (at < text.size() && isSpace(text[at]))
        at++;
    std::string out;
    if (at < text.size() && (text[at] == '-' || text[at] == '+'))
        out += text[at++];
    bool any = false;
    for (int part = 0; part < 2; part++) {
        for (; at < text.size() && isDigit(text[at]); at++, any = true)
            out += text[at];
        if (part == 0 && at < text.size() && text[at] == '.')
            out += text[at++];
        else
            break;
    }
    if (!any)
        return {};
    constexpr std::string_view kExponents = "eEdD";
    if (at < text.size() && kExponents.find(text[at]) != std::string_view::npos) {
        std::string exponent = "e";
        at++;
        if (at < text.size() && (text[at] == '-' || text[at] == '+'))
            exponent += text[at++];
        if (at < text.size() && isDigit(text[at])) {
            for (; at < text.size() && isDigit(text[at]); at++)
                exponent += text[at];
            out += exponent;
        }
    }
    return out;
}

} // namespace

std::string numberText(double value) {
    if (!std::isfinite(value))
        return unusualText(value);
    const std::string sign = std::signbit(value) ? "-" : "";
    if (value == 0)
        return sign + "0";
    constexpr int kDigits = 6;
    auto [digits, exponent] = roundedDigits(value, kDigits);
    digits.resize(size_t(kDigits));
    digits.erase(digits.find_last_not_of('0') + 1);
    constexpr int kLeast = -4; // a lower power of ten is written out
    if (exponent < kLeast || exponent >= kDigits) {
        if (digits.size() > 1)
            digits.insert(1, ".");
        return sign + digits + text::format("e%c%03d", exponent < 0 ? '-' : '+', std::abs(exponent));
    }
    if (exponent < 0)
        return sign + "0." + std::string(size_t(-exponent - 1), '0') + digits;
    const auto whole = size_t(exponent) + 1;
    if (digits.size() <= whole)
        return sign + digits + std::string(whole - digits.size(), '0');
    return sign + digits.insert(whole, ".");
}

std::string fixedText(double value, int digits) {
    if (!std::isfinite(value))
        return unusualText(value);
    const std::string sign = std::signbit(value) ? "-" : "";
    std::string all = "0";
    int whole = 1; // how many of the digits are before the point
    if (value != 0) {
        const int exponent = roundedDigits(value, std::numeric_limits<int>::max()).exponent;
        const Digits rounded = roundedDigits(value, exponent + 1 + digits);
        all = rounded.digits;
        whole = rounded.exponent + 1;
        if (all.empty())
            whole = 0;
    }
    if (whole < 1) {
        all.insert(0, size_t(1 - whole), '0');
        whole = 1;
    }
    all.resize(size_t(whole + digits), '0');
    return sign + (digits ? all.insert(size_t(whole), ".") : all);
}

std::string integerText(int64_t value) {
    return std::to_string(int32_t(uint32_t(uint64_t(value))));
}

float textNumber(std::string_view text) {
    const double value = std::strtod(numberStart(text).c_str(), nullptr);
    if (std::fabs(value) > double(std::numeric_limits<float>::max()))
        return value < 0 ? -std::numeric_limits<float>::infinity() : std::numeric_limits<float>::infinity();
    return float(value);
}

int32_t textInteger(std::string_view text) {
    size_t at = 0;
    while (at < text.size() && isSpace(text[at]))
        at++;
    const bool negative = at < text.size() && text[at] == '-';
    if (at < text.size() && (text[at] == '-' || text[at] == '+'))
        at++;
    int64_t value = 0;
    constexpr int64_t kLowest = std::numeric_limits<int32_t>::min();
    for (; at < text.size() && isDigit(text[at]) && value <= -kLowest; at++)
        value = value * 10 + (text[at] - '0');
    return int32_t(std::clamp<int64_t>(negative ? -value : value, kLowest, std::numeric_limits<int32_t>::max()));
}

float writtenNumber(std::string_view text) {
    const float value = text::equalsIgnoreCase(text, "true") ? 1.0F : textNumber(text);
    return value == 0 ? 0 : value; // "-0" isn't -0 here
}

int64_t wholeNumber(double value) {
    constexpr double kLimit = 9223372036854775808.0;
    return value >= -kLimit && value < kLimit ? int64_t(value) : std::numeric_limits<int64_t>::min();
}

} // namespace reluva::tgb
