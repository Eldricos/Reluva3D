// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/ai_motion.h"
#include "engines/boggle/classic/cursor.h"
#include "engines/boggle/classic/computer.h"
#include "engines/boggle/classic/turn_clock.h"
#include "tests/engines/boggle/fixtures.h"
#include "tests/support/test.h"
#include <limits>
using namespace reluva;using namespace reluva::boggle;
namespace {
ComputerGeometry geometry(size_t side=4){
    ComputerGeometry g;g.centers.assign(side*side,{400,100});g.origin={100,100};g.submit={550,220};return g;
}
bool same(ClassicPoint a,ClassicPoint b){return a.x==b.x && a.y==b.y;}
void acceleration(){
    auto g=geometry();std::vector<ClassicPoint> points;size_t draws=0;
    CHECK(!makeComputerThinking(g,g.origin,0,500,[&](){++draws;return 0u;},points));
    const int expected[]={100,100,101,102,104,106,109,112,116,120,125};
    CHECK(points.size()==11 && !draws);
    if(points.size()==11)for(size_t i=0;i<11;++i)CHECK(points[i].x==expected[i] && points[i].y==100);
    g.origin={-100,-30};g.centers.assign(16,{400,-30});
    CHECK(!makeComputerThinking(g,g.origin,0,100,{},points));CHECK(points.size()==3 && points[1].x==-99 && points[2].x==-98);
    g=geometry();g.scale=1250;
    CHECK(!makeComputerThinking(g,g.origin,0,100,{},points));CHECK(points[1].x==100 && points[2].x==101);
    g=geometry();g.origin={398,100};
    CHECK(!makeComputerThinking(g,g.origin,0,100,{},points));
    CHECK(points.size()==3 && points[1].x==398 && points[2].x==398); // retirement does not snap to 400
}
void targets(){
    for(size_t side:{4u,5u}){
        auto g=geometry(side);g.centers[3]={100,400};g.centers[7]={0,100};
        std::vector<ClassicPoint> points;size_t draws=0;
        auto random=[&](){++draws;return 7u;};
        CHECK(!makeComputerThinking(g,g.origin,3,1599,random,points));CHECK(!draws && points[1].x==100 && points[1].y==100 && points[2].y==101);
        CHECK(!makeComputerThinking(g,g.origin,3,1600,random,points));CHECK(draws && points[1].x==99 && points[1].y==100);
        // A random start at seven scans forward and wraps to the only eligible cube.
        CHECK(!makeComputerThinking(g,g.origin,3,1600,random,points,maximumThinkingSteps,1u<<3));CHECK(points[2].x==100 && points[2].y==101);
        CHECK(!makeComputerThinking(g,g.origin,3,5000,random,points,maximumThinkingSteps,0));CHECK(points.size()==2 && same(points[0],points[1]));
        CHECK(!makeComputerThinking(g,g.origin,3,100,random,points,maximumThinkingSteps,0));CHECK(points.size()==3 && points[2].y==101); // lookahead follows the pending path
    }
}
void invalid(){
    auto g=geometry();std::vector<ClassicPoint> points{{1,2}};
    CHECK(!makeComputerThinking(g,g.origin,0,0,{},points) && points.empty());
    CHECK(bool(makeComputerThinking(g,g.origin,0,1600,{},points)) && points.empty());
    CHECK(bool(makeComputerThinking(g,g.origin,16,100,{},points)) && points.empty());
    CHECK(bool(makeComputerThinking(g,g.origin,0,UINT64_MAX,[]{return 0u;},points)) && points.empty());
    CHECK(bool(makeComputerThinking(g,g.origin,0,51,{},points,1)) && points.empty());
    CHECK(bool(makeComputerThinking(g,g.origin,0,50,{},points,maximumThinkingSteps+1)) && points.empty());
    g.centers[0]={10001,0};CHECK(bool(makeComputerThinking(g,g.origin,0,50,{},points)) && points.empty());
    g=geometry();g.scale=99;CHECK(bool(makeComputerThinking(g,g.origin,0,50,{},points)) && points.empty());
}
void phases(){
    auto g=geometry();g.centers[0]={200,100};AcceptedWord word{"AAA",1,{0,1,2}};
    std::vector<ClassicPoint> points;CHECK(!makeComputerThinking(g,g.origin,0,1000,{},points));
    ComputerMotion motion;CHECK(!makeComputerMotion(word,g,points.back(),400,600,{50,50,50},motion));motion.thinking=points;
    ComputerMotion old;CHECK(!makeComputerMotion(word,g,g.origin,400,600,{50,50,50},old));
    CHECK(motion.duration<old.duration);
    const uint64_t start=200,wordStart=start+motion.thinkingMillis(),due=wordStart+motion.duration;
    auto sample=[&](uint64_t now){return computerCursorFrame(word,g.centers,g.origin,now,due,g.submit,&motion);};
    CHECK(!sample(start-1).active);
    for(uint64_t tick=0;tick<motion.thinkingMillis();tick+=50){const auto f=sample(start+tick);CHECK(f.active && !f.cubes && !f.pressed && same(f.point,points[size_t(tick/50)]));}
    CHECK(same(sample(wordStart).point,points.back()) && !sample(wordStart).cubes);
    CHECK(sample(wordStart+motion.presses[0]).cubes==1 && sample(wordStart+motion.presses[0]).pressed);
    CHECK(same(sample(due).point,g.submit) && sample(due).cubes==3);
    CHECK(same(sample(UINT64_MAX).point,g.submit));CHECK(same(sample(start+100).point,points[2]));
    ClassicClock clock;clock.now(0);const auto before=sample(clock.now(start+300));clock.focus(false,start+300);
    CHECK(same(sample(clock.now(100000)).point,before.point));clock.focus(true,100001);
    CHECK(same(sample(clock.now(100001)).point,before.point));
    PlayerClocks players;CHECK(!players.reset(2));CHECK(!players.activate(0,0));
    const auto paused=sample(players.elapsed(0,start+400));CHECK(!players.activate(1,start+400));
    CHECK(same(sample(players.elapsed(0,20000)).point,paused.point));
    CHECK(!players.activate(0,20000));CHECK(same(sample(players.elapsed(0,20000)).point,paused.point));
    motion.thinking={{0,0}};CHECK(!sample(start).active);
}
Dictionary vocabulary(){
    std::vector<uint8_t> bytes(12);test::fixtures::put32(bytes,4,1);
    for(const std::string word:{"AAA","AAAA","AAAAA","AAAAAA"}){bytes.insert(bytes.end(),word.begin(),word.end());bytes.push_back(0);}
    bytes.push_back(0);test::fixtures::put32(bytes,8,uint32_t(bytes.size()-12));Dictionary result;CHECK(!result.read(bytes));return result;
}
void plans(){
    const auto words=vocabulary();bool sawThinking=false,sawDifferentOrigin=false;
    for(size_t side:{4u,5u})for(unsigned level=0;level<4;++level)for(uint32_t seed=0;seed<8;++seed){
        Board board;CHECK(!board.set(side,std::vector<std::string>(side*side,"A")));
        auto g=defaultComputerGeometry(side),other=g;other.origin={600,500};other.submit={600,500};
        for(auto& point:other.centers){point.x+=100;point.y+=30;}
        ComputerPlan a,b,replay;CHECK(!a.build(board,words,words,ComputerLevel(level),seed,0,500000,&g));
        CHECK(!b.build(board,words,words,ComputerLevel(level),seed,0,500000,&other));CHECK(!replay.build(board,words,words,ComputerLevel(level),seed,0,500000,&g));
        CHECK(a.words().size()==b.words().size() && a.words().size()==replay.words().size());
        while(!a.exhausted()){
            const auto* ma=a.nextMotion();const auto* mb=b.nextMotion();const auto* mr=replay.nextMotion();
            if(!ma || !mb || !mr){CHECK(false);return;}
            CHECK(ma->thinking.size()==mr->thinking.size());
            for(size_t i=0;i<ma->thinking.size();++i)CHECK(same(ma->thinking[i],mr->thinking[i]));
            sawThinking|=!ma->thinking.empty();if(!ma->thinking.empty())sawDifferentOrigin|=!same(ma->thinking.back(),g.submit);
            if(ma->presses.size()!=mb->presses.size()){CHECK(false);return;}
            for(size_t i=0;i<ma->presses.size();++i)CHECK(ma->releases[i]-ma->presses[i]==mb->releases[i]-mb->presses[i]);
            CHECK(a.due()==replay.due());const auto da=a.due(),db=b.due();const auto* wa=a.take(da);const auto* wb=b.take(db);const auto* wr=replay.take(da);
            CHECK(wa && wb && wr && wa->word==wb->word && wa->path==wb->path && wa->word==wr->word);
        }
        CHECK(b.exhausted() && replay.exhausted());
    }
    CHECK(sawThinking && sawDifferentOrigin);
}
}
static const test::Suite suite("boggle.unit.thinking",{
    {"acceleration, scaled motion, negative coordinates and arrival without snapping",[](const auto&){acceleration();}},
    {"1600 ms lookahead, random selection, eligibility scan and empty-board exit",[](const auto&){targets();}},
    {"bounded work and invalid input leave no partial trajectory",[](const auto&){invalid();}},
    {"thinking has no letters/clicks, joins the actual word origin and respects clocks",[](const auto&){phases();}},
    {"independent target randomness preserves words/holds and deterministic replay",[](const auto&){plans();}}
});
