// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/formats/frame_comparison.h"
#include <algorithm>
#include <cmath>
namespace reluva::boggle {
namespace {
bool valid(const image::Image& image,FrameRegion region) {
    return image.w>0 && image.h>0 && image.w<=4096 && image.h<=4096 &&
        image.rgba.size()==size_t(image.w)*image.h*4 && region.x>=0 && region.y>=0 && region.w>0 && region.h>0 &&
        int64_t(region.x)+region.w<=image.w && int64_t(region.y)+region.h<=image.h;
}
}
Error compareFrameRegions(const image::Image& a,const image::Image& b,FrameRegion source,FrameRegion target,FrameComparison& out){
    out={};
    if(!valid(a,source) || !valid(b,target))
        return Error::fail("Frames must have bounded RGBA dimensions and valid comparison regions");
    uint64_t sum=0,squared=0;FrameComparison next;next.pixels=uint64_t(target.w)*target.h;
    for(int row=0;row<target.h;++row) {
        const int y=source.y+int((int64_t(row)*2+1)*source.h/(int64_t(target.h)*2));
        for(int col=0;col<target.w;++col){
            const int x=source.x+int((int64_t(col)*2+1)*source.w/(int64_t(target.w)*2));
            const auto* reference=a.pixel(x,y);const auto* actual=b.pixel(target.x+col,target.y+row);
            bool changed=false;for(int channel=0;channel<3;++channel){
                const auto delta=unsigned(std::abs(int(reference[channel])-int(actual[channel])));
                changed|=delta!=0;next.maxDelta=std::max(next.maxDelta,delta);sum+=delta;squared+=delta*delta;
            }
            next.changed+=changed;
        }
    }
    next.meanAbsolute=double(sum)/double(next.pixels*3);next.rmse=std::sqrt(double(squared)/double(next.pixels*3));out=next;return Error::success();
}
Error compareFrames(const image::Image& a,const image::Image& b,int x,int y,int w,int h,FrameComparison& out){
    out={};
    if(b.w!=a.w || b.h!=a.h)return Error::fail("Frames must have matching bounded RGBA dimensions and a valid comparison region");
    return compareFrameRegions(a,b,{x,y,w,h},{x,y,w,h},out);
}
}
