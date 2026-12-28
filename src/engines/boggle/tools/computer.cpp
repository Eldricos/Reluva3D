// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/computer.h"
#include "engines/boggle/classic/cursor.h"
#include "engines/boggle/classic/options.h"
#include "engines/boggle/resources.h"
#include "common/md5.h"
#include "tools/tool.h"
#include <cstdio>
#include <algorithm>
#include "engines/boggle/classic/solver.h"
namespace {
int check(int argc,char** argv) {
    using namespace reluva;using namespace reluva::boggle;
    if(argc!=3){std::fprintf(stderr,"usage: reluva-tool boggle computer-check <game folder>\n");return 2;}
    auto fail=[](const Error& e){std::fprintf(stderr,"%s\n",e.message.c_str());return 1;};
    Resources resources;if(auto e=resources.open(argv[2]))return fail(e);
    Dictionary english,vocabulary;
    if(auto e=resources.dictionary("Dicts/English.dic",english))return fail(e);
    if(auto e=resources.dictionary("Dicts/AI.dic",vocabulary))return fail(e);
    Md5 digest;size_t plans=0,words=0,thinkingPhases=0,thinkingSamples=0,searchSamples=0;
    auto number=[&](uint32_t n){uint8_t bytes[4];for(int i=0;i<4;++i)bytes[i]=uint8_t(n>>(i*8));digest.update(bytes,4);};
    for(auto variant:{ClassicVariant::Original,ClassicVariant::Master})for(uint32_t seed:{0x1997u,0x1998u}) {
        ClassicOptions options;options.variant=variant;DiceSet dice;Board board;
        if(auto e=resources.diceSet(options.dice(),dice))return fail(e);
        if(auto e=Board::generate(dice,seed,board))return fail(e);
        for(size_t slot=0;slot<4;++slot)for(unsigned level=0;level<4;++level) {
            ComputerPlan plan;if(auto e=plan.build(board,vocabulary,english,ComputerLevel(level),seed,slot))return fail(e);
            if(usesCommonVocabulary(ComputerLevel(level))) {
                for(const auto& word:plan.words())
                    if(!vocabulary.contains(word.word) || word.word.size()-board.faces()[word.path.back()].size()>=9)
                        return fail(Error::fail("Common computer escaped its vocabulary/search boundary"));
            } else {
                if(!std::is_sorted(plan.words().begin(),plan.words().end(),[](const auto& a,const auto& b){return a.word.size()>b.word.size();}))
                    return fail(Error::fail("Mr. Boggle did not prioritize longest words"));
                std::vector<AcceptedWord> complete;
                if(auto error=findBoardWords(board,english,nullptr,complete))return fail(error);
                std::vector<std::string> expected,actual;
                for(const auto& word:complete)expected.push_back(word.word);
                for(const auto& word:plan.words())actual.push_back(word.word);
                std::sort(actual.begin(),actual.end());
                if(actual!=expected)return fail(Error::fail("Mr. Boggle did not retain the complete main-dictionary board vocabulary"));
            }
            ClassicRound round(english);if(auto e=round.board(board,0))return fail(e);
            if(auto e=round.start(0,0))return fail(e);
            number(uint32_t(board.side()));number(seed);number(uint32_t(slot));number(level);number(uint32_t(plan.words().size()));
            const auto geometry=defaultComputerGeometry(board.side());bool first=true;uint64_t last=0;
            while(!plan.exhausted()) {
                const auto* pending=plan.nextWord();const auto due=plan.due();
                const auto* motion=plan.nextMotion();
                if(!motion || motion->duration>due || motion->thinkingMillis()>due-motion->duration)
                    return fail(Error::fail("Invalid computer cursor phase boundaries"));
                number(uint32_t(motion->thinking.size()));
                if(!motion->thinking.empty()) {
                    ++thinkingPhases;
                    const auto start=due-motion->duration-motion->thinkingMillis();
                    for(size_t i=0;i<motion->thinking.size();++i) {
                        const auto frame=computerCursorFrame(*pending,geometry.centers,first?geometry.origin:geometry.submit,
                            start+i*50,due,geometry.submit,motion);
                        const auto point=motion->thinking[i];
                        if(!frame.active || frame.cubes || frame.pressed || frame.point.x!=point.x || frame.point.y!=point.y ||
                           plan.nextWord()!=pending || plan.due()!=due)
                            return fail(Error::fail("Computer thinking preview changed a plan, selected letters or missed its trajectory"));
                        number(uint32_t(point.x));number(uint32_t(point.y));++thinkingSamples;
                    }
                }
                const auto traced=computerCursorFrame(*pending,geometry.centers,first?geometry.origin:geometry.submit,due,due,geometry.submit,motion);
                if(!traced.active || traced.cubes!=pending->path.size() || plan.nextWord()!=pending || plan.due()!=due)
                    return fail(Error::fail("Computer cursor preview changed a plan or failed to finish its path"));
                if(!due || plan.take(due-1))return fail(Error::fail("Computer plan submitted before its thinking delay"));
                const auto* word=plan.take(due);
                if(!word || plan.take(due) || round.submit(word->word,due,word->path)!=Submission::Accepted)
                    return fail(Error::fail("Computer plan failed paced dictionary/path validation"));
                number(uint32_t(due));number(uint32_t(due>>32));
                number(uint32_t(motion->duration));
                for(size_t i=0;i<motion->presses.size();++i){number(uint32_t(motion->presses[i]));number(uint32_t(motion->releases[i]));}
                digest.update(word->word.data(),word->word.size()+1);number(uint32_t(word->points));
                for(size_t cell:word->path)number(uint32_t(cell));
                ++words;first=false;last=due;
            }
            auto replay=plan;
            for(uint64_t extra=0;extra<=20000;++extra) {
                ClassicPoint point,again;
                const bool active=plan.searchCursor(last+extra,point);
                if(active!=replay.searchCursor(last+extra,again) || (active && (point.x!=again.x || point.y!=again.y)) ||
                   !plan.exhausted() || plan.nextWord() || plan.due())
                    return fail(Error::fail("Final-search cursor sampling changed a plan or failed replay"));
                if(extra%50==0 && active){number(uint32_t(extra));number(uint32_t(point.x));number(uint32_t(point.y));++searchSamples;}
                if(plan.finished(last+extra)) {
                    if(active)return fail(Error::fail("Final-search cursor outlived retirement"));
                    break;
                }
                if(extra==20000)return fail(Error::fail("Computer exceeded the Classic final-search wait"));
            }
            ++plans;
        }
    }
    std::printf("Classic computer plans %zu, legal submissions %zu\n",plans,words);
    std::printf("Thinking phases %zu, sampled positions %zu\n",thinkingPhases,thinkingSamples);
    std::printf("Final-search sampled positions %zu\n",searchSamples);
    std::printf("decoded computers: %s\n",digest.hexDigest().c_str());return 0;
}
const reluva::tool::Commands commands("boggle",{{"computer-check","<game folder>","validate native computer plans against supplied dictionaries and boards; metadata only",check}});
}
