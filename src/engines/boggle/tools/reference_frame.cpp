// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/reference_frame.h"
#include "engines/boggle/formats/frame_comparison.h"
#include "tools/tool.h"
#include <charconv>
#include <cstdio>
#include <fstream>
namespace {
int compareBoard(int argc,char** argv) {
    if(argc!=9 && argc!=17) {
        std::fprintf(stderr,"usage: reluva-tool boggle classic-board-compare <game folder> <board file> <reference image> <original|master> <rounded|angular> <high|low> <on|off> [rx ry rw rh nx ny nw nh]\n");return 2;
    }
    using namespace reluva;using namespace reluva::boggle;
    auto failed=[](const Error& error,int code){std::fprintf(stderr,"%s\n",error.message.c_str());return code;};
    const std::string_view lighting=argv[8];
    if(lighting!="on" && lighting!="off")return failed(Error::fail("Lighting must be on or off"),2);
    if(std::string_view(argv[6])!="rounded" && std::string_view(argv[6])!="angular")return failed(Error::fail("Choose rounded or angular explicitly"),2);
    ClassicOptions options;
    if(auto error=readClassicOptions({{"classic_variant",argv[5]},{"classic_cube_style",argv[6]},
        {"classic_render_quality",argv[7]},{"classic_lighting",lighting=="on"?"1":"0"}},options))return failed(error,2);
    int regions[]={0,0,0,0,0,0,800,600};
    if(argc==17)for(size_t i=0;i<8;++i) {
        const std::string_view value=argv[9+i];const auto parsed=std::from_chars(value.data(),value.data()+value.size(),regions[i]);
        if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size())return failed(Error::fail("Invalid comparison rectangle number"),2);
    }
    std::ifstream boardFile(argv[3],std::ios::binary|std::ios::ate);
    if(!boardFile || boardFile.tellg()<0 || boardFile.tellg()>65536)return failed(Error::fail("Cannot read reference board, or it exceeds 64 KiB"),2);
    std::string text(size_t(boardFile.tellg()),'\0');boardFile.seekg(0);
    if(!boardFile.read(text.data(),std::streamsize(text.size())))return failed(Error::fail("Cannot read complete reference board"),2);
    Board board;if(auto error=readClassicReferenceBoard(text,options.side(),board))return failed(error,2);
    std::ifstream imageFile(argv[4],std::ios::binary|std::ios::ate);
    if(!imageFile || imageFile.tellg()<0 || imageFile.tellg()>32*1024*1024)return failed(Error::fail("Cannot read reference image, or it exceeds 32 MiB"),1);
    std::vector<uint8_t> bytes(size_t(imageFile.tellg()));imageFile.seekg(0);
    if(!imageFile.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size())))return failed(Error::fail("Cannot read complete reference image"),1);
    image::Image reference,native;if(auto error=image::decode(bytes,reference))return failed(error,1);
    if(reference.w<=0 || reference.h<=0 || reference.w>4096 || reference.h>4096)return failed(Error::fail("Unsupported reference image dimensions"),1);
    if(argc==9){regions[2]=reference.w;regions[3]=reference.h;}
    // Validate image regions before reading game resources or rendering.
    auto validRegion=[](int w,int h,const int* region){return region[0]>=0 && region[1]>=0 && region[2]>0 && region[3]>0 &&
        int64_t(region[0])+region[2]<=w && int64_t(region[1])+region[3]<=h;};
    if(!validRegion(reference.w,reference.h,regions) || !validRegion(800,600,regions+4))
        return failed(Error::fail("Invalid comparison rectangle"),1);
    FrameComparison result;
    Resources resources;if(auto error=resources.open(argv[2]))return failed(error,1);
    if(auto error=renderClassicReferenceFrame(resources,argv[2],board,options,native))return failed(error,1);
    if(auto error=compareFrameRegions(reference,native,{regions[0],regions[1],regions[2],regions[3]},
        {regions[4],regions[5],regions[6],regions[7]},result))return failed(error,1);
    std::printf("Static native artwork: %s, %s cubes, %s rendering, lighting %s; upright observed top faces\n",argv[5],argv[6],argv[7],argv[8]);
    std::printf("Round start, zero score, 180 seconds; unseen die sides and gameplay overlays are not reconstructed\n");
    std::printf("Reference region %d %d %d %d -> native region %d %d %d %d; pixel-centre nearest-neighbour sampling\n",
        regions[0],regions[1],regions[2],regions[3],regions[4],regions[5],regions[6],regions[7]);
    std::printf("Compared RGB pixels %llu, changed %llu, maximum delta %u\nMean absolute %.6f, RMS %.6f\n",
        (unsigned long long)result.pixels,(unsigned long long)result.changed,result.maxDelta,result.meanAbsolute,result.rmse);return 0;
}
const reluva::tool::Commands commands("boggle",{{"classic-board-compare",
    "<game folder> <board file> <reference image> <original|master> <rounded|angular> <high|low> <on|off> [rx ry rw rh nx ny nw nh]",
    "render an observed board in memory and compare a capture; report metrics without exporting pixels",compareBoard}});
}
