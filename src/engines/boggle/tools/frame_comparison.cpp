// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/formats/frame_comparison.h"
#include "tools/tool.h"
#include <charconv>
#include <cstdio>
#include <fstream>
#include <utility>
namespace {
reluva::Error load(const char* path,reluva::image::Image& out){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in || in.tellg()<0 || in.tellg()>32*1024*1024)return reluva::Error::fail("Cannot read frame, or encoded frame exceeds 32 MiB");
    std::vector<uint8_t> bytes(size_t(in.tellg()));in.seekg(0);in.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size()));
    if(!in)return reluva::Error::fail("Cannot read complete frame");
    return reluva::image::decode(bytes,out);
}
int compare(int argc,char**argv){
    const bool scaled=(argc==5 || argc==13) && std::string_view(argv[4])=="--scaled";
    if(!scaled && argc!=4 && argc!=8){
        std::fprintf(stderr,"usage: reluva-tool boggle frame-compare <reference> <native> [x y width height]\n"
                            "       reluva-tool boggle frame-compare <reference> <native> --scaled [rx ry rw rh nx ny nw nh]\n");return 2;
    }
    reluva::image::Image a,b;for(const auto& item:{std::pair{argv[2],&a},std::pair{argv[3],&b}})if(auto e=load(item.first,*item.second)){std::fprintf(stderr,"%s\n",e.message.c_str());return 1;}
    int region[]={0,0,a.w,a.h,0,0,b.w,b.h};
    const size_t count=scaled?(argc==13?8:0):(argc==8?4:0),first=scaled?5:4;
    for(size_t i=0;i<count;++i){const std::string_view s=argv[first+i];const auto p=std::from_chars(s.data(),s.data()+s.size(),region[i]);if(p.ec!=std::errc{} || p.ptr!=s.data()+s.size())return 2;}
    reluva::boggle::FrameComparison result;
    const auto error=scaled?reluva::boggle::compareFrameRegions(a,b,{region[0],region[1],region[2],region[3]},
        {region[4],region[5],region[6],region[7]},result):reluva::boggle::compareFrames(a,b,region[0],region[1],region[2],region[3],result);
    if(error){std::fprintf(stderr,"%s\n",error.message.c_str());return 1;}
    if(scaled)std::printf("Reference region %d %d %d %d -> native region %d %d %d %d; pixel-centre nearest-neighbour sampling\n",
        region[0],region[1],region[2],region[3],region[4],region[5],region[6],region[7]);
    std::printf("Compared RGB pixels %llu, changed %llu, maximum delta %u\nMean absolute %.6f, RMS %.6f\n",(unsigned long long)result.pixels,(unsigned long long)result.changed,result.maxDelta,result.meanAbsolute,result.rmse);return 0;
}
const reluva::tool::Commands commands("boggle",{{"frame-compare","<reference> <native> [x y width height | --scaled [rx ry rw rh nx ny nw nh]]","compare supplied screenshots by region, with explicit optional scaling; report RGB differences without exporting pixels",compare}});
}
