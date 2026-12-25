// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/animation.h"

#include "common/bytes.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

constexpr size_t kHeader = 10;
constexpr size_t kStep = 4;
constexpr uint8_t kSeeThrough = 2;

} // namespace

Error readAnimation(std::span<const uint8_t> data, Animation &out) {
    const Error cut = Error::fail("The animation is cut short");
    if (data.size() < kHeader)
        return cut;
    const auto edge = [&](size_t i) { return int(int16_t(readLE16(&data[i * 2]))); };
    Animation animation;
    animation.area = {edge(1), edge(0), edge(3), edge(2)};
    animation.seeThrough = data[8] == kSeeThrough;
    animation.background = data[9];
    for (size_t at = kHeader;; at += kStep) {
        if (at >= data.size())
            return cut;
        const uint8_t op = data[at];
        if (op == uint8_t(Animation::Op::kEnd))
            break;
        if (op > uint8_t(Animation::Op::kMode))
            return Error::fail("The animation is damaged");
        if (data.size() - at < kStep)
            return cut;
        Animation::Step &step = animation.steps.emplace_back();
        step.op = Animation::Op(op);
        std::ranges::copy(data.subspan(at + 1, step.args.size()), step.args.begin());
    }
    out = std::move(animation);
    return Error::success();
}

} // namespace reluva::carmen
