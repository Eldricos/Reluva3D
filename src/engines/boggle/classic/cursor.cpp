// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/cursor.h"
#include <algorithm>
#include <limits>
namespace reluva::boggle {
ComputerCursorFrame computerCursorFrame(const AcceptedWord& word,const std::vector<ClassicPoint>& centers,
                                        ClassicPoint origin,uint64_t elapsed,uint64_t due,ClassicPoint submitPoint,const ComputerMotion* timeline) {
    ComputerCursorFrame frame;
    if(!due || word.path.empty() || word.path.size()>25 || (centers.size()!=16 && centers.size()!=25))return frame;
    for(size_t cube:word.path)if(cube>=centers.size())return frame;
    if(timeline) {
        const bool stepped=timeline->cubeSpeed || timeline->submitSpeed;
        if(timeline->presses.size()!=word.path.size() || timeline->releases.size()!=word.path.size() ||
           !timeline->duration || timeline->duration>due ||
           (stepped && (!timeline->cubeSpeed || !timeline->submitSpeed || timeline->cubeSpeed>1000 ||
                        timeline->submitSpeed>1000 || timeline->scale<100 || timeline->scale>4000)))return frame;
        uint64_t previous=0;
        for(size_t i=0;i<word.path.size();++i) {
            if(timeline->presses[i]<=previous || timeline->releases[i]<timeline->presses[i])return frame;
            previous=timeline->releases[i];
        }
        if(previous>=timeline->duration || timeline->thinking.size()>maximumThinkingSteps+1 || timeline->thinking.size()==1)return frame;
        const auto wordStart=due-timeline->duration,thinking=timeline->thinkingMillis();
        if(thinking>wordStart || elapsed<wordStart-thinking)return frame;
        if(elapsed<wordStart){
            frame.active=true;frame.point=timeline->thinking[size_t((elapsed-(wordStart-thinking))/50)];return frame;
        }
        const uint64_t time=std::min(elapsed-(due-timeline->duration),timeline->duration);
        frame.active=true;ClassicPoint from=timeline->thinking.empty()?origin:timeline->thinking.back();uint64_t start=0;
        auto move=[&](ClassicPoint to,uint64_t end,unsigned speed) {
            const uint64_t progress=std::min(time-start,end-start),span=end-start;
            if(stepped)return computerTravelPoint(from,to,progress,speed,timeline->scale,frame.point);
            frame.point={int(from.x+(int64_t(to.x)-from.x)*int64_t(progress)/int64_t(span)),
                int(from.y+(int64_t(to.y)-from.y)*int64_t(progress)/int64_t(span))};
            return true;
        };
        for(size_t i=0;i<word.path.size();++i) {
            const auto to=centers[word.path[i]];
            if(time<timeline->presses[i]){
                if(!move(to,timeline->presses[i],timeline->cubeSpeed))return {};
                return frame;
            }
            frame.cubes=i+1;
            if(time<timeline->releases[i]){frame.point=to;frame.pressed=true;return frame;}
            from=to;start=timeline->releases[i];
        }
        if(!move(submitPoint,timeline->duration,timeline->submitSpeed))return {};
        return frame;
    }
    const uint64_t span=std::min<uint64_t>(due,1000),start=due-span;
    if(elapsed<start)return frame;
    const uint64_t motion=std::max<uint64_t>(1,span*3/4);
    const uint64_t progress=std::min(elapsed-start,motion)*word.path.size();
    frame.active=true;frame.cubes=std::min(word.path.size(),size_t(progress/motion));
    if(frame.cubes==word.path.size()) {
        if(elapsed>=due){frame.point=submitPoint;return frame;}
        const auto from=centers[word.path.back()];
        const uint64_t travel=std::max<uint64_t>(1,span-motion);
        const uint64_t progress=std::min(elapsed-start-motion,travel);
        frame.point={int(from.x+(int64_t(submitPoint.x)-from.x)*int64_t(progress)/int64_t(travel)),
                     int(from.y+(int64_t(submitPoint.y)-from.y)*int64_t(progress)/int64_t(travel))};
        return frame;
    }
    const auto from=frame.cubes?centers[word.path[frame.cubes-1]]:origin;
    const auto to=centers[word.path[frame.cubes]];
    const int64_t fraction=int64_t(progress%motion);
    frame.point={int(from.x+(int64_t(to.x)-from.x)*fraction/int64_t(motion)),
                 int(from.y+(int64_t(to.y)-from.y)*fraction/int64_t(motion))};
    return frame;
}
namespace {
uint64_t cursorAfter(uint64_t time,uint64_t delay){return time>UINT64_MAX-delay?UINT64_MAX:time+delay;}
bool samePoint(ClassicPoint a,ClassicPoint b){return a.x==b.x && a.y==b.y;}
}
void ComputerPointerYield::reset(uint64_t now) {
    cancel();last_=seen_=now;next_=cursorAfter(now,50);previous_=0;
}
void ComputerPointerYield::moved(ClassicPoint point) {
    if(point.x>=-10000 && point.x<=10000 && point.y>=-10000 && point.y<=10000)mouse_=point;
}
ComputerYield ComputerPointerYield::update(uint64_t now,ClassicPoint computer,bool pressed,std::optional<uint64_t> previousPreview) {
    now=seen_=std::max(now,seen_);ComputerYield result;
    if(held_) {
        result.held=true;result.previousService=previous_;result.pointer=mouse_.value_or(observed_);
        if(now<next_)return result;
        if(!samePoint(*result.pointer,observed_)) {
            observed_=*result.pointer;mouse_.reset();next_=cursorAfter(now,350);return result;
        }
        held_=false;mouse_.reset();result.held=false;result.resumed=true;result.pointer.reset();
        result.delay=now-previous_>=50?now-previous_-50:0;last_=now;next_=cursorAfter(now,50);return result;
    }
    if(now<next_)return result;
    const auto previous=last_;last_=now;next_=cursorAfter(now,50);
    if(mouse_ && !pressed && computer.x!=-1 && computer.y!=-1 && !samePoint(*mouse_,computer)) {
        held_=true;previous_=std::min(previousPreview.value_or(previous),now);observed_=*mouse_;mouse_.reset();next_=cursorAfter(now,350);
        result.held=true;result.previousService=previous_;result.pointer=observed_;
    } else mouse_.reset();
    return result;
}
Error ClassicCursorArtwork::read(const std::vector<PeResource>& resources) {
    up_={};down_={};
    const bool up=findPeResource(resources,12,5201,1033)!=nullptr,down=findPeResource(resources,12,5200,1033)!=nullptr;
    if(!up && !down)return Error::success(); // synthetic/minimal language bundles retain the native arrow
    if(!up || !down)return Error::fail("Incomplete Classic cursor artwork");
    CursorImage normal,pressed;
    if(auto error=readCursorGroup(resources,5201,1033,normal))return error;
    if(auto error=readCursorGroup(resources,5200,1033,pressed))return error;
    up_=std::move(normal);down_=std::move(pressed);return Error::success();
}
void ClassicCursorArtwork::draw(Surface& screen,ClassicPoint point,bool pressed) const {
    if(active())(pressed?down_:up_).draw(screen,point.x,point.y);
    else drawComputerCursor(screen,point);
}
void drawComputerCursor(Surface& screen,ClassicPoint point) {
    // An independently drawn native arrow. No original cursor bitmap is used.
    static constexpr const char* rows[]={"#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#",
        "#.......#", "#....#####", "#..#..#", "#.# #..#", "##   #..#", "#     ##"};
    if(screen.format!=PixelFormat::RGBA32 || point.x>=screen.w || point.y>=screen.h || point.x < -10 || point.y < -14)return;
    for(int y=0;y<14;++y)for(int x=0;rows[y][x];++x) {
        const char pixel=rows[y][x];const int px=point.x+x,py=point.y+y;
        if(pixel==' ' || px<0 || py<0 || px>=screen.w || py>=screen.h)continue;
        auto* out=screen.row(py)+px*4;out[0]=out[1]=out[2]=pixel=='#'?12:255;out[3]=255;
    }
}
} // namespace reluva::boggle
