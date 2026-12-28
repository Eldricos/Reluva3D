// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
#include "engines/boggle/classic/projection.h"
#include "engines/boggle/classic/round.h"
#include <functional>
#include <optional>
namespace reluva::boggle {
struct ComputerGeometry {
    std::vector<ClassicPoint> centers;
    ClassicPoint origin,submit;
    unsigned scale=1000;
};
struct ComputerMotion {
    std::vector<uint64_t> presses,releases;
    uint64_t duration=0;
    // Zero speeds preserve independently supplied legacy preview timelines.
    unsigned cubeSpeed=0,submitSpeed=0,scale=1000;
    std::vector<ClassicPoint> thinking={};
    uint64_t thinkingBudget=0;uint32_t thinkingSeed=0;
    std::vector<size_t> thinkingResets={};
    uint64_t thinkingMillis() const {return thinking.empty()?0:uint64_t(thinking.size()-1)*50;}
};
inline constexpr size_t maximumThinkingSteps=1000000;
// Thinking uses a separate random source so cursor targets cannot change word
// selection. No first cube means an empty search, which keeps choosing random
// targets even below 1600 ms. Samples include the initial point and each active 50 ms service.
Error makeComputerThinking(const ComputerGeometry& geometry,ClassicPoint origin,std::optional<size_t> firstCube,
                          uint64_t remaining,const std::function<uint32_t()>& random,
                          std::vector<ClassicPoint>& out,size_t work=maximumThinkingSteps,uint32_t eligible=~0u,
                          const std::vector<size_t>& velocityResets={});
ComputerGeometry defaultComputerGeometry(size_t side);
// Sample the same integer 50 ms movement used for plan deadlines, without
// retaining state or advancing a plan. Invalid/stalled movement returns false.
bool computerTravelPoint(ClassicPoint from,ClassicPoint to,uint64_t elapsed,
                         unsigned speed,unsigned scale,ClassicPoint& out);
Error makeComputerMotion(const AcceptedWord& word,const ComputerGeometry& geometry,ClassicPoint origin,
                         unsigned cubeSpeed,unsigned submitSpeed,const std::vector<uint64_t>& holds,ComputerMotion& out);
} // namespace reluva::boggle
