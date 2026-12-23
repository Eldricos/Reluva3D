// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Animations and sets of them.

#include "emulation/x86/directx/retained.h"

#include <algorithm>

namespace reluva::x86::rm {

namespace {

// D3DRMANIMATION_
constexpr uint32_t kClosed = 0x2;
constexpr uint32_t kSplinePosition = 0x8;
constexpr uint32_t kScaleAndRotation = 0x10;
constexpr uint32_t kPosition = 0x20;

// The keys' times that count, and how often they come round (0: they
// don't): in a closed animation, whose last key repeats its first, not
// those at its end.
struct Timing {
    std::vector<float> times;
    float period;
};
Timing timingOf(const std::vector<float> &times, float start, float end, bool closed) {
    Timing t{times, 0};
    if (!closed || end <= start)
        return t;
    if (t.times.size() > 1 && t.times.back() == end)
        t.times.pop_back();
    t.period = end - start;
    return t;
}

Vector blended(const std::vector<Vector> &values, const KeyWeights &w) {
    Vector sum{};
    for (size_t i = 0; i < 4; ++i)
        for (size_t k = 0; k < 3; ++k)
            sum[k] += values[w.key[i]][k] * w.weight[i];
    return sum;
}

} // namespace

template<class Value>
void Animation::Keys<Value>::add(float time, const Value &value) {
    const auto at = std::lower_bound(times.begin(), times.end(), time) - times.begin();
    if (size_t(at) < times.size() && times[size_t(at)] == time) {
        values[size_t(at)] = value;
        return;
    }
    times.insert(times.begin() + at, time);
    values.insert(values.begin() + at, value);
}

template<class Value>
bool Animation::Keys<Value>::remove(float time) {
    const auto at = std::find(times.begin(), times.end(), time) - times.begin();
    if (size_t(at) == times.size())
        return false;
    times.erase(times.begin() + at);
    values.erase(values.begin() + at);
    return true;
}

template struct Animation::Keys<Vector>;
template struct Animation::Keys<Quaternion>;

const ComInterface *Animation::query(const std::string &iid) {
    return iid == s->interfaces.animation.iid || iid == kIidObject ? &s->interfaces.animation : nullptr;
}

void Animation::setTime(float time) const {
    if (!frame)
        return;
    float start = 0;
    float end = 0;
    bool any = false;
    for (const std::vector<float> *times : {&positions.times, &scales.times, &rotations.times}) {
        if (times->empty())
            continue;
        start = any ? std::min(start, times->front()) : times->front();
        end = any ? std::max(end, times->back()) : times->back();
        any = true;
    }
    auto weigh = [&](const std::vector<float> &times, KeyBlend how) {
        const Timing t = timingOf(times, start, end, (options & kClosed) != 0);
        return weighKeys(t.times, time, how, t.period);
    };
    Matrix &m = frame->transform;
    if (!scales.times.empty() || !rotations.times.empty() || (options & kScaleAndRotation)) {
        Matrix turned = identity();
        if (!rotations.times.empty()) {
            const KeyWeights w = weigh(rotations.times, KeyBlend::kLinear);
            turned = matrixOf(slerp(rotations.values[w.key[1]], rotations.values[w.key[2]], w.weight[2]));
        }
        const Vector scale =
            scales.times.empty() ? Vector{1, 1, 1} : blended(scales.values, weigh(scales.times, KeyBlend::kLinear));
        for (size_t row = 0; row < 3; ++row)
            for (size_t k = 0; k < 3; ++k)
                m[row * 4 + k] = turned[row * 4 + k] * scale[row];
    }
    if (!positions.times.empty() || (options & kPosition)) {
        const KeyBlend how = (options & kSplinePosition) ? KeyBlend::kSpline : KeyBlend::kLinear;
        const Vector p = positions.times.empty() ? Vector{} : blended(positions.values, weigh(positions.times, how));
        std::copy(p.begin(), p.end(), m.begin() + 12);
    }
}

std::optional<uint32_t> Animation::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "SetOptions") {
        options = c.arg(1);
        return kRmOk;
    }
    if (m == "GetOptions")
        return options;
    if (m == "AddRotateKey") { // (time, quaternion)
        if (!c.valid(c.arg(2), 16))
            return kRmErrBadValue;
        rotations.add(asFloat(c.arg(1)), readQuaternion(c, c.arg(2)));
        return kRmOk;
    }
    if (m == "AddPositionKey" || m == "AddScaleKey") { // (time, x, y, z)
        (m == "AddScaleKey" ? scales : positions)
            .add(asFloat(c.arg(1)), {asFloat(c.arg(2)), asFloat(c.arg(3)), asFloat(c.arg(4))});
        return kRmOk;
    }
    if (m == "DeleteKey") { // every key at the time
        const float time = asFloat(c.arg(1));
        const bool found[] = {positions.remove(time), scales.remove(time), rotations.remove(time)};
        return found[0] || found[1] || found[2] ? kRmOk : kRmErrNotFound;
    }
    if (m == "SetFrame") {
        frame = s->com.shared<Frame>(c.arg(1));
        return frame || !c.arg(1) ? kRmOk : kRmErrBadObject;
    }
    if (m == "SetTime") {
        setTime(asFloat(c.arg(1)));
        return kRmOk;
    }
    return std::nullopt;
}

const ComInterface *AnimationSet::query(const std::string &iid) {
    return iid == s->interfaces.animationSet.iid || iid == kIidObject ? &s->interfaces.animationSet : nullptr;
}

std::optional<uint32_t> AnimationSet::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "AddAnimation" || m == "DeleteAnimation") {
        const auto animation = s->com.shared<Animation>(c.arg(1));
        if (!animation)
            return kRmErrBadObject;
        const auto at = std::find(animations.begin(), animations.end(), animation);
        if (m == "DeleteAnimation") {
            if (at == animations.end())
                return kRmErrNotFound;
            animations.erase(at);
        } else if (at == animations.end()) {
            animations.push_back(animation);
        }
        return kRmOk;
    }
    if (m == "Load") // (source, what of it, options, textures' function, argument, parent)
        return loadAnimations({c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), s->com.shared<Frame>(c.arg(6))}, *this,
                              *s);
    if (m == "SetTime") {
        for (const auto &animation : animations)
            animation->setTime(asFloat(c.arg(1)));
        return kRmOk;
    }
    return std::nullopt;
}

} // namespace reluva::x86::rm
