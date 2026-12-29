// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/formats/frame_comparison.h"
#include "tests/support/test.h"
#include <array>
#include <cmath>
#include <limits>
using namespace reluva;
using namespace reluva::boggle;
namespace {
image::Image canvas(int w,int h) {image::Image result;result.w=w;result.h=h;result.rgba.resize(size_t(w)*h*4);return result;}
void paint(image::Image& image,int x,int y,unsigned value) {
    auto* p=image.pixel(x,y);p[0]=uint8_t(value);p[1]=uint8_t(value*3);p[2]=uint8_t(value*7);p[3]=uint8_t(value*11);
}
void centres() {
    auto reference=canvas(2,2),native=canvas(3,3);
    paint(reference,0,0,1);paint(reference,1,0,2);paint(reference,0,1,3);paint(reference,1,1,4);
    const std::array<unsigned,9> values={1,2,2,3,4,4,3,4,4};
    for(int y=0;y<3;++y)for(int x=0;x<3;++x)paint(native,x,y,values[size_t(y*3+x)]);
    FrameComparison result;
    CHECK(!compareFrameRegions(reference,native,{0,0,2,2},{0,0,3,3},result));
    CHECK(result.pixels==9 && !result.changed && !result.maxDelta && !result.meanAbsolute && !result.rmse);
    CHECK(bool(compareFrames(reference,native,0,0,2,2,result)) && !result.pixels);
    auto down=canvas(2,2);for(int y=0;y<2;++y)for(int x=0;x<2;++x)paint(down,x,y,values[size_t(y*6+x*2)]);
    CHECK(!compareFrameRegions(native,down,{0,0,3,3},{0,0,2,2},result) && !result.changed && result.pixels==4);
    auto single=canvas(1,1);paint(single,0,0,4);
    CHECK(!compareFrameRegions(native,single,{0,0,3,3},{0,0,1,1},result) && !result.changed);
    for(auto& byte:native.rgba)byte=0;
    for(int y=0;y<3;++y)for(int x=0;x<3;++x)paint(native,x,y,4);
    CHECK(!compareFrameRegions(single,native,{0,0,1,1},{0,0,3,3},result) && !result.changed);
}
void cropAndMetrics() {
    auto a=canvas(8,7),b=canvas(9,8);
    for(int y=0;y<a.h;++y)for(int x=0;x<a.w;++x)paint(a,x,y,31);
    for(int y=0;y<b.h;++y)for(int x=0;x<b.w;++x)paint(b,x,y,255);
    paint(a,2,3,1);paint(a,3,3,2);paint(b,4,5,1);paint(b,5,5,2);paint(b,6,5,2);
    FrameComparison r;CHECK(!compareFrameRegions(a,b,{2,3,2,1},{4,5,3,1},r) && !r.changed && r.pixels==3);
    b.pixel(4,5)[3]^=255;CHECK(!compareFrameRegions(a,b,{2,3,2,1},{4,5,3,1},r) && !r.changed);
    b.pixel(5,5)[0]+=3;b.pixel(5,5)[1]+=4;
    CHECK(!compareFrameRegions(a,b,{2,3,2,1},{4,5,3,1},r));
    CHECK(r.changed==1 && r.maxDelta==4 && std::abs(r.meanAbsolute-7./9)<1e-12 && std::abs(r.rmse-5./3)<1e-12);
    auto same=a;FrameComparison strict,regions;
    same.pixel(2,3)[0]+=7;
    CHECK(!compareFrames(a,same,2,3,2,1,strict) && !compareFrameRegions(a,same,{2,3,2,1},{2,3,2,1},regions));
    CHECK(strict.pixels==regions.pixels && strict.changed==regions.changed && strict.maxDelta==regions.maxDelta && strict.meanAbsolute==regions.meanAbsolute && strict.rmse==regions.rmse);
}
void classicScale() {
    auto a=canvas(640,480),b=canvas(800,600);
    for(int y=0;y<a.h;++y)for(int x=0;x<a.w;++x)paint(a,x,y,unsigned(x+y*5));
    // Independently specified four-source-to-five-output nearest-centre pattern.
    constexpr std::array<int,5> sample={0,1,2,2,3};
    for(int y=0;y<b.h;++y)for(int x=0;x<b.w;++x) {
        const int sx=x/5*4+sample[size_t(x%5)],sy=y/5*4+sample[size_t(y%5)];
        paint(b,x,y,unsigned(sx+sy*5));
    }
    FrameComparison r;CHECK(!compareFrameRegions(a,b,{0,0,640,480},{0,0,800,600},r) && r.pixels==480000 && !r.changed);
    b.pixel(799,599)[0]^=255;
    CHECK(!compareFrameRegions(a,b,{0,0,640,480},{0,0,800,600},r) && r.changed==1);
}
void invalid() {
    auto a=canvas(2,2),b=a;FrameComparison r;
    const auto limit=std::numeric_limits<int>::max();
    for(auto region:std::array<FrameRegion,10>{{{-1,0,1,1},{0,-1,1,1},{0,0,0,1},{0,0,1,0},{0,0,-1,1},
        {0,0,1,-1},{1,0,2,1},{0,1,1,2},{limit,0,limit,1},{0,limit,1,limit}}}) {
        r={1,1,1,1,1};CHECK(bool(compareFrameRegions(a,b,region,{0,0,2,2},r)) && !r.pixels && !r.changed && !r.maxDelta && !r.meanAbsolute && !r.rmse);
        r={1,1,1,1,1};CHECK(bool(compareFrameRegions(a,b,{0,0,2,2},region,r)) && !r.pixels && !r.changed);
    }
    for(int dimension:{0,-1,4097}) {
        auto bad=a;bad.w=dimension;CHECK(bool(compareFrameRegions(bad,b,{0,0,1,1},{0,0,1,1},r)) && !r.pixels);
        bad=a;bad.h=dimension;CHECK(bool(compareFrameRegions(a,bad,{0,0,1,1},{0,0,1,1},r)) && !r.pixels);
    }
    for(int size:{0,15,17}) {
        auto bad=a;bad.rgba.resize(size_t(size));CHECK(bool(compareFrameRegions(a,bad,{0,0,1,1},{0,0,1,1},r)) && !r.pixels);
        CHECK(bool(compareFrameRegions(bad,b,{0,0,1,1},{0,0,1,1},r)) && !r.pixels);
    }
    auto wide=canvas(4096,1),tall=canvas(1,4096);
    CHECK(!compareFrameRegions(wide,tall,{0,0,4096,1},{0,0,1,4096},r) && r.pixels==4096 && !r.changed);
}
}
static const test::Suite suite("boggle.unit.frame_comparison",{
    {"pixel-centre nearest sampling handles upscaling, downscaling and single pixels",[](const auto&){centres();}},
    {"independent crops isolate padding and preserve analytic RGB metrics and strict results",[](const auto&){cropAndMetrics();}},
    {"640x480 to 800x600 matches an independently expanded 5/4 pattern",[](const auto&){classicScale();}},
    {"malformed images, regions, integer limits and stale results fail safely",[](const auto&){invalid();}}
});
