// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/reference_frame.h"
#include "engines/boggle/classic/layout.h"
#include "engines/boggle/formats/frame_comparison.h"
#include "tests/engines/boggle/fixtures.h"
#include "tests/support/test.h"
#include <algorithm>
#include <limits>
using namespace reluva;
using namespace reluva::boggle;
namespace {
std::string boardText(size_t side) {
    std::string text;
    for(size_t y=0;y<side;++y)for(size_t x=0;x<side;++x)text+=(x?" ":"")+std::string(x==0 && y==0?"Qu":std::string(1,char('A'+(y*side+x)%26)))+(x+1==side?"\n":"");
    return text;
}
void parsing() {
    for(size_t side:{4u,5u}) {
        const auto plain=boardText(side);Board a,b;
        CHECK(!readClassicReferenceBoard(plain,side,a) && a.side()==side && a.faces().front()=="QU" && a.rolledDice().empty());
        std::string windows="\xef\xbb\xbf# invented reference board\r\n\r\n";
        for(char c:plain)windows+=c=='\n'?"\r\n":std::string(1,c);
        windows+="  # trailing comment\r\n";
        CHECK(!readClassicReferenceBoard(windows,side,b) && a.faces()==b.faces() && b.rolledDice().empty());
        auto lower=plain;for(auto& c:lower)if(c>='A' && c<='Z')c=char(c-'A'+'a');
        CHECK(!readClassicReferenceBoard(lower,side,b) && a.faces()==b.faces());
        auto changed=plain;changed[3]='Z';CHECK(!readClassicReferenceBoard(changed,side,b) && a.faces()!=b.faces());
    }
}
void badBoards() {
    const auto valid=boardText(4);Board b;CHECK(!readClassicReferenceBoard(valid,4,b));
    for(auto text:std::vector<std::string>{"",valid+"0 AAA\n",valid+valid,"A B C D\n", "A B C\n"+valid.substr(valid.find('\n')+1),
        "A B C D E\n"+valid.substr(valid.find('\n')+1),"AB B C D\n"+valid.substr(valid.find('\n')+1),
        "A B C D # inline\n"+valid.substr(valid.find('\n')+1),std::string(257,' ')+'\n'+valid,std::string(65537,' '),
        std::string("A B C ")+char(0xe9)+'\n'+valid.substr(valid.find('\n')+1),std::string("A B C ")+char(0)+'\n'+valid.substr(valid.find('\n')+1)}) {
        CHECK(!readClassicReferenceBoard(valid,4,b));const auto error=readClassicReferenceBoard(text,4,b);
        CHECK(bool(error) && !b.side() && b.faces().empty() && b.rolledDice().empty());
        CHECK(error.message.find("AAA")==std::string::npos && error.message.find("inline")==std::string::npos);
    }
    for(size_t side:std::array<size_t,4>{0,3,6,std::numeric_limits<size_t>::max()})CHECK(bool(readClassicReferenceBoard(valid,side,b)) && !b.side());
    CHECK(bool(readClassicReferenceBoard(valid,5,b)) && !b.side());
}
void render(const std::filesystem::path& tmp) {
    fixtures::artworkInstall(tmp);fixtures::write(tmp/"Scripts/Rounded.x",fixtures::varyingNormalsCubeMesh());fixtures::write(tmp/"Scripts/Die.x",fixtures::varyingNormalsCubeMesh());
    // An invented Qu atlas different from ordinary letters.
    auto qu=fixtures::atlas();std::fill(qu.begin()+54,qu.end(),uint8_t(25));fixtures::write(tmp/"Textures/LettersQu.bmp",qu);
    Resources resources;CHECK(!resources.open(tmp));
    for(bool master:{false,true})for(bool rounded:{false,true}) {
        ClassicOptions options;options.variant=master?ClassicVariant::Master:ClassicVariant::Original;options.cubeStyle=rounded?ClassicCubeStyle::Rounded:ClassicCubeStyle::Angular;
        Board board;CHECK(!readClassicReferenceBoard(boardText(options.side()),options.side(),board));const auto original=board.faces();
        image::Image unlit;
        for(bool lighting:{false,true}) {
            image::Image high;
            for(bool gouraud:{true,false}) {
                options.lighting=lighting;options.renderQuality=gouraud?ClassicRenderingQuality::High:ClassicRenderingQuality::Low;
                image::Image frame,again;CHECK(!renderClassicReferenceFrame(resources,tmp,board,options,frame));
                CHECK(!renderClassicReferenceFrame(resources,tmp,board,options,again) && frame.rgba==again.rgba);
                CHECK(frame.w==800 && frame.h==600 && frame.rgba.size()==800*600*4 && board.faces()==original && board.rolledDice().empty());
                if(gouraud)high=frame;else CHECK((frame.rgba!=high.rgba)==lighting);
                if(!lighting)unlit=frame;else CHECK(frame.rgba!=unlit.rgba);
                // Independently invoke the existing artwork/round pipeline.
                Dictionary dictionary;CHECK(!resources.dictionary("Dicts/English.dic",dictionary));ClassicRound round(dictionary);
                CHECK(!round.board(board) && !round.start(0));ClassicArtwork art;CHECK(!art.open(resources,tmp,options,{}));
                image::Image letters,quImage;CHECK(!resources.image("Textures/Letters.bmp",letters));CHECK(!resources.image("Textures/LettersQu.bmp",quImage));
                Surface expected;expected.create(800,600,PixelFormat::RGBA32);art.draw(expected,round,0,180000,letters,quImage,{},0);
                CHECK(frame.rgba==expected.pixels);
                FrameComparison comparison;CHECK(!compareFrameRegions(frame,again,{0,0,800,600},{0,0,800,600},comparison) && !comparison.changed && comparison.pixels==480000);
            }
        }
        image::Image baseline,changed;CHECK(!renderClassicReferenceFrame(resources,tmp,board,options,baseline));
        auto faces=board.faces();faces[0]="A";Board replacement;CHECK(!replacement.set(options.side(),faces));
        CHECK(!renderClassicReferenceFrame(resources,tmp,replacement,options,changed) && baseline.rgba!=changed.rgba);
    }
}
void errors(const std::filesystem::path& tmp) {
    fixtures::artworkInstall(tmp);fixtures::write(tmp/"Scripts/Die.x",fixtures::cubeMesh());Resources resources;CHECK(!resources.open(tmp));
    ClassicOptions options;options.cubeStyle=ClassicCubeStyle::Angular;Board board;CHECK(!readClassicReferenceBoard(boardText(4),4,board));
    auto fails=[&](const Board& b,const ClassicOptions& o){image::Image stale;stale.w=stale.h=1;stale.rgba={1,2,3,4};CHECK(bool(renderClassicReferenceFrame(resources,tmp,b,o,stale)) && !stale.w && !stale.h && stale.rgba.empty());};
    auto invalid=options;invalid.autoOrient=false;fails(board,invalid);invalid=options;invalid.artwork=false;fails(board,invalid);
    invalid=options;invalid.cubeStyle=ClassicCubeStyle::Automatic;fails(board,invalid);invalid=options;invalid.variant=ClassicVariant::Master;fails(board,invalid);
    invalid=options;invalid.duration=0;fails(board,invalid);invalid=options;invalid.variant=ClassicVariant(99);fails(board,invalid);
    invalid=options;invalid.renderQuality=ClassicRenderingQuality(99);fails(board,invalid);
    Board missing;fails(missing,options);Board longFace;CHECK(!longFace.set(4,std::vector<std::string>(16,"AB")));fails(longFace,options);
    DiceSet dice;dice.side=4;dice.dice.resize(16,{"A","B","C","D","E","F"});Board generated;CHECK(!Board::generate(dice,1,generated));fails(generated,options);
    invalid=options;invalid.cubeStyle=ClassicCubeStyle::Rounded;fails(board,invalid);
    std::filesystem::remove(tmp/"Scripts/Die.x");fails(board,options);fixtures::write(tmp/"Scripts/Die.x",fixtures::cubeMesh());
    std::filesystem::remove(tmp/"Textures/Letters.bmp");fails(board,options);fixtures::write(tmp/"Textures/Letters.bmp",fixtures::bitmap());fails(board,options);
    fixtures::write(tmp/"Textures/Letters.bmp",fixtures::atlas());std::filesystem::remove(tmp/"Dicts/English.dic");fails(board,options);
}
}
static const test::Suite suite("boggle.unit.reference_frame",{
    {"observed English/Qu boards accept BOM, CRLF, comments and case without physical sides",[](const auto&){parsing();}},
    {"invalid dimensions, rows, faces, bytes and bounds clear stale boards without echoing input",[](const auto&){badBoards();}},
    {"both boards/styles/qualities/lighting reuse the native artwork and retain read-only deterministic inputs",render},
    {"unsupported states and missing resources fail with no stale frame",errors}
});
