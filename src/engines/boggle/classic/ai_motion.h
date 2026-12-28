// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
#include "engines/boggle/classic/projection.h"
#include "engines/boggle/classic/round.h"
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
};
ComputerGeometry defaultComputerGeometry(size_t side);
// Sample the same integer 50 ms movement used for plan deadlines, without
// retaining state or advancing a plan. Invalid/stalled movement returns false.
bool computerTravelPoint(ClassicPoint from,ClassicPoint to,uint64_t elapsed,
                         unsigned speed,unsigned scale,ClassicPoint& out);
Error makeComputerMotion(const AcceptedWord& word,const ComputerGeometry& geometry,ClassicPoint origin,
                         unsigned cubeSpeed,unsigned submitSpeed,const std::vector<uint64_t>& holds,ComputerMotion& out);
} // namespace reluva::boggle
