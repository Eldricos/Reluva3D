// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
#include "engines/boggle/classic/round.h"
#include "engines/boggle/classic/projection.h"
#include "engines/boggle/classic/ai_motion.h"
#include "engines/boggle/formats/cursor_image.h"
namespace reluva::boggle {
struct ComputerCursorFrame {
    bool active=false,pressed=false;
    size_t cubes=0;
    ClassicPoint point;
};
// Read-only presentation of the plan's integer 50 ms movement and press/release
// timeline. Standalone timelines without speeds retain their legacy preview.
ComputerCursorFrame computerCursorFrame(const AcceptedWord& word,const std::vector<ClassicPoint>& centers,
                                        ClassicPoint origin,uint64_t elapsed,uint64_t due,ClassicPoint submitPoint,const ComputerMotion* motion=nullptr);
struct ComputerYield {
    bool held=false,resumed=false;
    uint64_t previousService=0,delay=0;
    std::optional<ClassicPoint> pointer;
};
// A mouse displacement yields at a 50 ms service, then samples again after
// 350 active ms. A stationary pointer restores the computer's saved service.
class ComputerPointerYield {
public:
    void moved(ClassicPoint point);
    ComputerYield update(uint64_t now,ClassicPoint computer,bool pressed,
                         std::optional<uint64_t> previousPreview={});
    void cancel() {held_=false;mouse_.reset();}
    void reset(uint64_t now=0);
private:
    uint64_t last_=0,next_=50,seen_=0,previous_=0;
    bool held_=false;
    ClassicPoint observed_;
    std::optional<ClassicPoint> mouse_;
};
class ClassicCursorArtwork {
public:
    Error read(const std::vector<PeResource>& resources);
    bool active() const {return up_.depth!=0;}
    void draw(Surface& screen,ClassicPoint point,bool pressed) const;
private:
    CursorImage up_,down_;
};
void drawComputerCursor(Surface& screen,ClassicPoint point);
} // namespace reluva::boggle
