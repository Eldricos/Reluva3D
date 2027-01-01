// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/frame_pacer.h"

#include <numeric>

namespace reluva {

namespace {

constexpr uint64_t kSecond = 1000000000;

} // namespace

FrameRate FrameRate::parse(const std::string &text) {
    uint64_t numerator = 0;
    uint64_t denominator = 1;
    bool point = false;
    bool digits = false;
    for (const char c : text) {
        if (c == '.' && !point) {
            point = true;
            continue;
        }
        if (c < '0' || c > '9' || (point && denominator == 1000) || numerator > 1000000)
            return {};
        numerator = numerator * 10 + uint64_t(c - '0');
        digits = true;
        if (point)
            denominator *= 10;
    }
    if (!digits || numerator == 0)
        return {};
    const uint64_t common = std::gcd(numerator, denominator);
    return {uint32_t(numerator / common), uint32_t(denominator / common)};
}

FrameRate rateWithin(FrameRate rate, int lowest, int highest) {
    if (!rate || lowest < 1 || highest < lowest || uint64_t(rate.numerator) < uint64_t(lowest) * rate.denominator)
        return {};
    if (uint64_t(rate.numerator) > uint64_t(highest) * rate.denominator)
        return FrameRate::whole(highest);
    return rate;
}

bool FramePacer::paced(FrameRate rate) {
    return rate && uint64_t(rate.numerator) >= 15ULL * rate.denominator &&
           uint64_t(rate.numerator) <= 360ULL * rate.denominator;
}

uint64_t FramePacer::next(FrameRate rate, uint64_t *fraction) const {
    const uint64_t span = kSecond * rate.denominator;
    // A fraction of another rate's, as a cap changes, is kept below this one's.
    const uint64_t carried = _fraction % rate.numerator + span % rate.numerator;
    *fraction = carried % rate.numerator;
    return _due + span / rate.numerator + carried / rate.numerator;
}

uint64_t FramePacer::wait(uint64_t now, FrameRate rate) const {
    if (!_valid || !paced(rate) || now < _due)
        return 0;
    uint64_t fraction = 0;
    const uint64_t due = next(rate, &fraction);
    return now < due ? due - now : 0;
}

void FramePacer::submitted(uint64_t now, FrameRate rate) {
    if (_valid && paced(rate)) {
        uint64_t fraction = 0;
        const uint64_t due = next(rate, &fraction);
        // Woken a little after the boundary, as a wait ends: keep to the grid.
        if (now >= due && now - due <= kSecond * rate.denominator / rate.numerator / 4) {
            _due = due;
            _fraction = fraction;
            return;
        }
    }
    _due = now;
    _fraction = 0;
    _valid = true;
}

} // namespace reluva
