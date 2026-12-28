// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/ai_motion.h"
#include <algorithm>
#include <cmath>
namespace reluva::boggle {
namespace {
bool valid(ClassicPoint point){return point.x>=-10000 && point.x<=10000 && point.y>=-10000 && point.y<=10000;}
}
Error makeComputerThinking(const ComputerGeometry& geometry,ClassicPoint origin,std::optional<size_t> firstCube,
                          uint64_t remaining,const std::function<uint32_t()>& random,
                          std::vector<ClassicPoint>& out,size_t work,uint32_t eligible,const std::vector<size_t>& velocityResets) {
    out.clear();
    if((geometry.centers.size()!=16 && geometry.centers.size()!=25) || (firstCube && *firstCube>=geometry.centers.size()) ||
       !valid(origin) || geometry.scale<100 || geometry.scale>4000 || work>maximumThinkingSteps)
        return Error::fail("Invalid Classic thinking-cursor geometry");
    for(auto point:geometry.centers)if(!valid(point))return Error::fail("Invalid Classic thinking-cursor destination");
    const auto steps=remaining/50+bool(remaining%50);
    if(steps>work)return Error::fail("Classic thinking-cursor work limit exceeded");
    if(!std::is_sorted(velocityResets.begin(),velocityResets.end()) ||
       std::adjacent_find(velocityResets.begin(),velocityResets.end())!=velocityResets.end() ||
       (!velocityResets.empty() && velocityResets.back()>=steps))return Error::fail("Invalid Classic thinking-cursor velocity resets");
    if(!remaining)return Error::success();
    std::vector<ClassicPoint> points;points.reserve(size_t(steps)+1);points.push_back(origin);
    const size_t count=geometry.centers.size();size_t target=count;
    const float scale=float(geometry.scale)/1000.f,step=5.f*scale,limit=.5f*scale;
    float velocityX=0,velocityY=0;ClassicPoint point=origin;
    auto reset=velocityResets.begin();
    for(uint64_t left=remaining;left;left=left>50?left-50:0){
        if(reset!=velocityResets.end() && *reset==points.size()-1){velocityX=velocityY=0;++reset;}
        if(target==count){
            if(left<1600 && firstCube)target=*firstCube;
            else{
                if(!random)return Error::fail("Missing Classic thinking-cursor random source");
                const auto start=size_t(random()%count);
                for(size_t i=0;i<count;++i){const auto candidate=(start+i)%count;if(eligible&(1u<<candidate)){target=candidate;break;}}
                if(target==count){points.push_back(point);break;}
            }
        }
        const auto to=geometry.centers[target];const int64_t dx=int64_t(to.x)-point.x,dy=int64_t(to.y)-point.y;
        const double squared=double(dx*dx+dy*dy);
        // Thinking retires a nearby target without snapping, and retains its
        // velocity for the next target (0x401fde..0x402008, 0x4039e0).
        if(double(step)*step>squared)target=count;
        else{
            const double distance=std::sqrt(squared);
            const float requestedX=float(double(dx)/distance)*step,requestedY=float(double(dy)/distance)*step;
            velocityX=std::clamp(requestedX,velocityX-limit,velocityX+limit);
            velocityY=std::clamp(requestedY,velocityY-limit,velocityY+limit);
            point={int(double(point.x)+velocityX),int(double(point.y)+velocityY)};
            if(!valid(point))return Error::fail("Classic thinking cursor escaped supported coordinates");
        }
        points.push_back(point);
    }
    out=std::move(points);return Error::success();
}
} // namespace reluva::boggle
