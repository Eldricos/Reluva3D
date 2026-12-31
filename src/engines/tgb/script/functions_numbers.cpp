// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/maths.h"
#include "common/text.h"
#include "engines/tgb/script/machine.h"
#include "engines/tgb/script/values.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// The program's functions for numbers.

namespace reluva::tgb {

namespace {

constexpr double kDegrees = 180.0 / 3.14159265358979323846;

// A result that isn't a number is negative, as the program's processor makes it.
float result(double value) {
    return std::isnan(value) ? std::copysign(std::numeric_limits<float>::quiet_NaN(), -1.0F) : float(value);
}

void add(Machine &machine, std::string_view name, double (*work)(double)) {
    machine.addFunction(name, 1, 1,
                        [work](Machine &, const Arguments &a) -> Answer { return result(work(textNumber(a[0]))); });
}

// A whole number of 32 bits; what doesn't fit is the lowest there is.
int32_t whole(double value) {
    constexpr double kLowest = std::numeric_limits<int32_t>::min();
    return value >= kLowest && value < -kLowest ? int32_t(value) : std::numeric_limits<int32_t>::min();
}

// One number is the highest of a range from 0, two are both its ends, and
// none is for a part of 1. Each makes one random number, whatever it gives.
Answer getRandom(Machine &machine, const Arguments &a) {
    const int32_t random = machine.nextRandom();
    if (a.empty())
        return result(random / double(std::numeric_limits<int32_t>::max()));
    int32_t low = a.size() > 1 ? textInteger(a[0]) : 0;
    int32_t high = textInteger(a.back());
    if (a.size() == 1 && high <= 0)
        return 0;
    if (low > high)
        std::swap(low, high);
    // A range of all there are would be counted as 0.
    const uint32_t count = std::max(uint32_t(high) - uint32_t(low) + 1, 1U);
    return float(int32_t(uint32_t(low) + uint32_t(random) % count));
}

std::vector<float> numbersOf(const std::string &text) {
    std::vector<float> numbers;
    std::istringstream words(text);
    for (std::string word; words >> word;)
        numbers.push_back(textNumber(word));
    return numbers;
}

void addVectorFunction(Machine &machine, const std::string &name, float sign) {
    machine.addFunction(name, 2, 2, [name, sign](Machine &m, const Arguments &a) -> Answer {
        const std::vector<float> x = numbersOf(a[0]);
        const std::vector<float> y = numbersOf(a[1]);
        if (x.size() < 2 || y.size() < 2) {
            m.log(Machine::Tone::kWarning, name + "() - Invalid number of parameters!");
            return {};
        }
        return fixedText(x[0] + sign * y[0], 6) + " " + fixedText(x[1] + sign * y[1], 6);
    });
}

} // namespace

void addNumberFunctions(Machine &machine) {
    add(machine, "mAbs", [](double x) { return std::fabs(x); });
    add(machine, "mSqrt", [](double x) { return std::sqrt(x); });
    add(machine, "mLog", [](double x) { return maths::log(x); });
    add(machine, "mSin", [](double x) { return maths::sin(x); });
    add(machine, "mCos", [](double x) { return maths::cos(x); });
    add(machine, "mTan", [](double x) { return maths::tan(x); });
    add(machine, "mAsin", [](double x) { return maths::asin(x); });
    add(machine, "mAcos", [](double x) { return maths::acos(x); });
    add(machine, "mRadToDeg", [](double x) { return x * kDegrees; });
    add(machine, "mDegToRad", [](double x) { return x / kDegrees; });
    machine.addFunction("mAtan", 2, 2, [](Machine &, const Arguments &a) -> Answer {
        return result(maths::atan2(double(textNumber(a[0])), double(textNumber(a[1]))));
    });
    machine.addFunction("mPow", 2, 2, [](Machine &, const Arguments &a) -> Answer {
        return result(maths::pow(double(textNumber(a[0])), double(textNumber(a[1]))));
    });
    machine.addFunction("mFloor", 1, 1,
                        [](Machine &, const Arguments &a) -> Answer { return whole(std::floor(textNumber(a[0]))); });
    machine.addFunction("mCeil", 1, 1,
                        [](Machine &, const Arguments &a) -> Answer { return whole(std::ceil(textNumber(a[0]))); });
    machine.addFunction("mFloatLength", 2, 2, [](Machine &, const Arguments &a) -> Answer {
        constexpr int32_t kMostDigits = 9;
        return fixedText(textNumber(a[0]), std::clamp(textInteger(a[1]), 0, kMostDigits));
    });
    machine.addFunction("getRandom", 0, 2, getRandom);
    machine.addFunction("getRandomSeed", 0, 0, [](Machine &m, const Arguments &) -> Answer { return m.randomSeed(); });
    machine.addFunction("setRandomSeed", 0, 1, [](Machine &m, const Arguments &a) -> Answer {
        if (!a.empty())
            m.setRandomSeed(textInteger(a[0]));
        else if (m.host().newSeed)
            m.setRandomSeed(m.host().newSeed());
        return {};
    });
    addVectorFunction(machine, "t2dVectorAdd", 1);
    addVectorFunction(machine, "t2dVectorSub", -1);
}

} // namespace reluva::tgb
