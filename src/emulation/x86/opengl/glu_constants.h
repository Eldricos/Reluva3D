// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GLU's numbers, from the Windows SDK's glu.h.

#pragma once

#include <cstdint>

namespace reluva::x86::glu {

constexpr const char *kDll = "glu32.dll";

constexpr uint32_t kInvalidEnum = 100900;
constexpr uint32_t kInvalidValue = 100901;
constexpr uint32_t kOutOfMemory = 100902;
constexpr uint32_t kIncompatibleVersion = 100903;
constexpr uint32_t kVersion = 100800;
constexpr uint32_t kExtensions = 100801;

constexpr uint32_t kSmooth = 100000;
constexpr uint32_t kFlat = 100001;
constexpr uint32_t kNone = 100002;
constexpr uint32_t kPoint = 100010;
constexpr uint32_t kLine = 100011;
constexpr uint32_t kFill = 100012;
constexpr uint32_t kSilhouette = 100013;
constexpr uint32_t kOutside = 100020;
constexpr uint32_t kInside = 100021;

// The tessellator's callbacks: with the polygon's data they're
// kWithData further on.
constexpr uint32_t kBegin = 100100;
constexpr uint32_t kVertex = 100101;
constexpr uint32_t kEnd = 100102;
constexpr uint32_t kError = 100103;
constexpr uint32_t kEdgeFlag = 100104;
constexpr uint32_t kCombine = 100105;
constexpr uint32_t kCombineData = 100111;
constexpr uint32_t kWithData = 6;

constexpr uint32_t kWindingOdd = 100130;
constexpr uint32_t kWindingNonzero = 100131;
constexpr uint32_t kWindingPositive = 100132;
constexpr uint32_t kWindingNegative = 100133;
constexpr uint32_t kWindingAbsGeqTwo = 100134;
constexpr uint32_t kWindingRule = 100140;
constexpr uint32_t kBoundaryOnly = 100141;
constexpr uint32_t kTolerance = 100142;

constexpr uint32_t kMissingBeginPolygon = 100151;
constexpr uint32_t kMissingBeginContour = 100152;
constexpr uint32_t kMissingEndPolygon = 100153;
constexpr uint32_t kMissingEndContour = 100154;
constexpr uint32_t kCoordTooLarge = 100155;
constexpr uint32_t kNeedCombineCallback = 100156;

} // namespace reluva::x86::glu
