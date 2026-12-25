// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/settings.h"

#include "common/fs.h"

#include <cstdlib>

namespace reluva::zero {

float number(const std::string &value) {
    return std::strtof(value.c_str(), nullptr);
}

int whole(const std::string &value) {
    return int(number(value));
}

float degrees(const std::string &value) {
    return number(value) * kDegree;
}

bool truth(const std::string &value) {
    return whole(value) != 0;
}

std::vector<float> numbers(const std::string &value) {
    std::vector<float> out;
    const char *at = value.c_str();
    char *end = nullptr;
    for (float v = std::strtof(at, &end); end != at; v = std::strtof(at, &end)) {
        out.push_back(v);
        at = end;
    }
    return out;
}

gfx::Vec3 vector(const std::string &value) {
    std::vector<float> all = numbers(value);
    all.resize(3);
    return {all[0], all[1], all[2]};
}

std::array<float, 4> color(const std::string &value) {
    std::vector<float> all = numbers(value);
    if (all.size() == 3)
        all.push_back(255);
    all.resize(4);
    return {all[0] / 255, all[1] / 255, all[2] / 255, all[3] / 255};
}

std::string firstWord(const std::string &value) {
    return value.substr(0, value.find(' '));
}

std::vector<std::string> words(const std::string &value) {
    std::vector<std::string> out;
    for (size_t at = 0; (at = value.find_first_not_of(' ', at)) != std::string::npos;) {
        const size_t end = std::min(value.find(' ', at), value.size());
        out.push_back(value.substr(at, end - at));
        at = end;
    }
    return out;
}

HealthType healthTypeOf(const std::string &value) {
    static constexpr const char *kNames[kHealthTypes] = {"person", "animal", "droid", "vehicle", "building"};
    for (size_t i = 0; i < kHealthTypes; ++i)
        if (fs::toLower(value) == kNames[i])
            return HealthType(i);
    return HealthType::kPerson;
}

} // namespace reluva::zero
