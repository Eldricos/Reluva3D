// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
#include "common/image.h"
namespace reluva::boggle {
struct FrameComparison {uint64_t pixels=0,changed=0;unsigned maxDelta=0;double meanAbsolute=0,rmse=0;};
struct FrameRegion {int x=0,y=0,w=0,h=0;};
// Sample the reference region at native pixel centres with nearest neighbours.
// Regions may differ in size and origin; metrics count native-region RGB pixels.
Error compareFrameRegions(const image::Image& reference,const image::Image& actual,
                          FrameRegion referenceRegion,FrameRegion actualRegion,FrameComparison& out);
// Strict equal-canvas comparison; no implicit scaling or alignment.
Error compareFrames(const image::Image& reference,const image::Image& actual,int x,int y,int w,int h,FrameComparison& out);
}
