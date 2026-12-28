// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/computer.h"
#include "engines/boggle/classic/ai_policy.h"
#include "engines/boggle/classic/solver.h"
#include <algorithm>
#include <limits>
namespace reluva::boggle {
namespace {
uint64_t addTime(uint64_t start,uint64_t delay) {
    return start>std::numeric_limits<uint64_t>::max()-delay?std::numeric_limits<uint64_t>::max():start+delay;
}
}
bool validComputerLevel(ComputerLevel level) { return int(level)>=-1 && int(level)<=3; }
bool usesCommonVocabulary(ComputerLevel level) { return int(level)>=0 && int(level)<=2; }
std::string computerName(ComputerLevel level) {
    switch(level) {
    case ComputerLevel::Beginner:return "CPU Beginner";
    case ComputerLevel::Intermediate:return "CPU Intermediate";
    case ComputerLevel::Advanced:return "CPU Advanced";
    case ComputerLevel::MrBoggle:return "CPU Mr. Boggle";
    default:return "";
    }
}
Error ComputerPlan::build(const Board& board,const Dictionary& commonVocabulary,const Dictionary& english,
                          ComputerLevel level,uint32_t seed,size_t slot,size_t visits,const ComputerGeometry* suppliedGeometry) {
    words_.clear();delays_.clear();motions_.clear();search_.clear();searchResets_.clear();geometry_={};searchBudget_=searchSeed_=0;at_=0;due_=lastSubmitted_=finishAt_=finishDelay_=searchAt_=searchDelay_=0;
    if(!validComputerLevel(level) || level==ComputerLevel::Human || slot>=4)
        return Error::fail("Invalid computer participant");
    const bool common=usesCommonVocabulary(level);std::vector<AcceptedWord> pool;
    if(auto error=findBoardWords(board,common?commonVocabulary:english,nullptr,pool,visits,common?9:64))return error;
    pool.erase(std::remove_if(pool.begin(),pool.end(),[&](const auto& word){return !english.contains(word.word);}),pool.end());
    // Board DFS discovers paths in cube-index order; prefix words precede extensions.
    std::sort(pool.begin(),pool.end(),[](const auto& a,const auto& b){return a.path!=b.path?a.path<b.path:a.word<b.word;});
    uint32_t state=seed^(uint32_t(slot+1)*0x9e3779b9u);
    auto draw=[&](){state=state*1664525u+1013904223u;return (state>>16)&32767u;};
    uint32_t thinkingState=seed^(uint32_t(slot+1)*0x85ebca6bu)^0x49444c45u;
    auto thinkingDraw=[&](){thinkingState=thinkingState*1664525u+1013904223u;return (thinkingState>>16)&32767u;};
    std::vector<AiChoice> choices;if(auto error=chooseComputerWords(pool,level,draw,choices))return error;
    const auto& profile=aiDifficulty(level);uint64_t minimum=profile.minimum,span=profile.span;
    const auto geometry=suppliedGeometry?*suppliedGeometry:defaultComputerGeometry(board.side());
    std::vector<AcceptedWord> words;std::vector<uint64_t> delays;std::vector<ComputerMotion> motions;
    ClassicPoint origin=geometry.origin;size_t thinkingWork=maximumThinkingSteps;
    for(size_t i=0;i<choices.size();++i) {
        const auto& choice=choices[i];uint64_t thinking=0,gap=0;
        if(i) {
            gap=common?uint64_t(int64_t(profile.gap)*1000+(int(draw()%2000)-1000)*100)/1000:profile.gap;
            if(common && !choice.followup) {
                if(choice.credit) {
                    const uint64_t available=minimum+draw()%1500,rebate=profile.rebate*choice.credit;
                    thinking=available>rebate?available-rebate:0;
                } else {
                    thinking=minimum+draw()%span;
                    if(choice.remaining<profile.scarcity)thinking+=(profile.scarcity-choice.remaining)*profile.penalty;
                    span+=profile.spanStep;
                }
                minimum+=profile.minimumStep;
            }
        }
        std::vector<uint64_t> holds;
        for(size_t cell:pool[choice.word].path){(void)cell;holds.push_back(common?uint64_t(int64_t(profile.hold)*1000+(int(draw()%2000)-1000)*40)/1000:profile.hold);}
        const auto thinkingSeed=thinkingState;
        std::vector<ClassicPoint> thinkingPoints;
        if(auto error=makeComputerThinking(geometry,origin,pool[choice.word].path.front(),thinking,thinkingDraw,thinkingPoints,thinkingWork))return error;
        const size_t used=thinkingPoints.empty()?0:thinkingPoints.size()-1;thinkingWork-=used;
        const auto wordOrigin=thinkingPoints.empty()?origin:thinkingPoints.back();
        ComputerMotion motion;
        if(auto error=makeComputerMotion(pool[choice.word],geometry,wordOrigin,profile.cubeSpeed,profile.submitSpeed,holds,motion))return error;
        motion.thinking=std::move(thinkingPoints);motion.thinkingBudget=thinking;motion.thinkingSeed=thinkingSeed;
        delays.push_back(((gap+thinking+49)/50)*50+motion.duration);motions.push_back(std::move(motion));words.push_back(pool[choice.word]);origin=geometry.submit;
    }
    std::vector<ClassicPoint> search;
    if(!words.empty() && common) {
        // Sequence random draws explicitly for consistent Windows/Linux replay.
        const auto gapSample=draw()%2000;
        const auto searchSample=draw()%7000;
        const uint64_t thinking=10000+searchSample;
        searchSeed_=thinkingState;searchBudget_=thinking;
        const auto wait=uint64_t(int64_t(profile.gap)*1000+(int(gapSample)-1000)*100)/1000+thinking;
        if(auto error=makeComputerThinking(geometry,geometry.submit,std::nullopt,thinking,thinkingDraw,search,thinkingWork))return error;
        finishDelay_=((wait+49)/50)*50+50;
        // The next service retires the player after the search budget expires.
        searchDelay_=finishDelay_-50-uint64_t(search.size()-1)*50;
    }
    words_=std::move(words);delays_=std::move(delays);motions_=std::move(motions);search_=std::move(search);geometry_=geometry;
    if(!delays_.empty())due_=delays_.front();
    return Error::success();
}
const AcceptedWord* ComputerPlan::take(uint64_t elapsed) {
    if(exhausted() || elapsed<due_ || (at_ && elapsed<=lastSubmitted_))return nullptr;
    const auto* word=&words_[at_++];lastSubmitted_=elapsed;
    if(exhausted()){due_=0;finishAt_=addTime(elapsed,finishDelay_);searchAt_=addTime(elapsed,searchDelay_);}
    else due_=addTime(elapsed,delays_[at_]);
    return word;
}
Error ComputerPlan::resumeCursor(uint64_t previousService,uint64_t delay) {
    auto rebuild=[&](const std::vector<ClassicPoint>& points,uint64_t budget,uint32_t seed,
                     const std::vector<size_t>& resets,size_t index,std::optional<size_t> first,
                     std::vector<ClassicPoint>& out,std::vector<size_t>& changed)->Error {
        changed=resets;const auto at=std::lower_bound(changed.begin(),changed.end(),index);
        if(at==changed.end() || *at!=index)changed.insert(at,index);
        auto draw=[&](){seed=seed*1664525u+1013904223u;return (seed>>16)&32767u;};
        return makeComputerThinking(geometry_,points.front(),first,budget,draw,out,maximumThinkingSteps,~0u,changed);
    };
    if(!delay || finished(previousService))return Error::success();
    if(!exhausted()) {
        auto& current=motions_[at_];const auto wordStart=due_-current.duration;
        const auto start=wordStart-current.thinkingMillis();
        if(!current.thinking.empty() && previousService>=start && previousService<wordStart) {
            const size_t index=size_t((previousService-start)/50);std::vector<ClassicPoint> points;std::vector<size_t> resets;
            if(auto error=rebuild(current.thinking,current.thinkingBudget,current.thinkingSeed,current.thinkingResets,index,
                                  words_[at_].path.front(),points,resets))return error;
            std::vector<uint64_t> holds;
            for(size_t i=0;i<current.presses.size();++i)holds.push_back(current.releases[i]-current.presses[i]-50);
            ComputerMotion updated;
            if(auto error=makeComputerMotion(words_[at_],geometry_,points.back(),current.cubeSpeed,current.submitSpeed,holds,updated))return error;
            updated.thinking=std::move(points);updated.thinkingBudget=current.thinkingBudget;
            updated.thinkingSeed=current.thinkingSeed;updated.thinkingResets=std::move(resets);
            delays_[at_]=delays_[at_]-current.duration+updated.duration;
            due_=addTime(wordStart,updated.duration);current=std::move(updated);
        }
        due_=addTime(due_,delay);
    } else {
        if(!search_.empty() && previousService>=searchAt_ && previousService-searchAt_<uint64_t(search_.size()-1)*50) {
            std::vector<ClassicPoint> points;std::vector<size_t> resets;
            if(auto error=rebuild(search_,searchBudget_,searchSeed_,searchResets_,size_t((previousService-searchAt_)/50),
                                  std::nullopt,points,resets))return error;
            search_=std::move(points);searchResets_=std::move(resets);
        }
        searchAt_=addTime(searchAt_,delay);finishAt_=addTime(finishAt_,delay);
    }
    return Error::success();
}
bool ComputerPlan::searchCursor(uint64_t elapsed,ClassicPoint& point) const {
    point={};
    if(!exhausted() || search_.empty() || elapsed<searchAt_ || finished(elapsed))return false;
    point=search_[size_t(std::min<uint64_t>((elapsed-searchAt_)/50,search_.size()-1))];
    return true;
}
const AcceptedWord* ComputerPlan::takeScheduled(uint64_t elapsed,uint64_t& submittedAt) {
    if(exhausted() || elapsed<due_)return nullptr;
    const auto scheduled=due_;const auto* word=take(scheduled);
    if(word)submittedAt=scheduled;
    return word;
}
} // namespace reluva::boggle
