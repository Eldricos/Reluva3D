// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "engines/boggle/classic/reference_frame.h"
#include "engines/boggle/classic/layout.h"
#include <sstream>
namespace reluva::boggle {
Error readClassicReferenceBoard(std::string_view text,size_t side,Board& out) {
    out={};
    if(text.size()>65536 || (side!=4 && side!=5))return Error::fail("Reference board needs 4 or 5 rows and at most 64 KiB");
    if(text.starts_with("\xef\xbb\xbf"))text.remove_prefix(3);
    std::istringstream lines{std::string(text)};std::string line;std::vector<std::string> faces;size_t rows=0,number=0;
    while(std::getline(lines,line)) {
        ++number;
        auto invalid=[&]{return Error::fail("Invalid reference board at line "+std::to_string(number));};
        if(line.size()>256 || line.find('\0')!=std::string::npos)return invalid();
        std::istringstream fields(line);std::string face,normalized;
        if(!(fields>>face) || face.starts_with('#'))continue;
        if(rows>=side)return invalid();
        for(size_t col=0;col<side;++col) {
            if(col && !(fields>>face))return invalid();
            if(!englishWord(face,normalized) || (normalized.size()!=1 && normalized!="QU"))return invalid();
            faces.push_back(normalized);
        }
        if(fields>>face)return invalid();
        ++rows;
    }
    if(rows!=side)return Error::fail("Reference board has the wrong row count");
    Board next;if(auto error=next.set(side,faces))return error;out=std::move(next);return Error::success();
}
Error renderClassicReferenceFrame(const Resources& resources,const std::filesystem::path& root,
                                 const Board& board,const ClassicOptions& options,image::Image& out) {
    out={};
    if((options.variant!=ClassicVariant::Original && options.variant!=ClassicVariant::Master) ||
       (options.renderQuality!=ClassicRenderingQuality::High && options.renderQuality!=ClassicRenderingQuality::Low) || options.duration!=180000 ||
       board.side()!=options.side() || board.faces().size()!=options.side()*options.side() || !board.rolledDice().empty() ||
       !options.autoOrient || !options.artwork || (options.cubeStyle!=ClassicCubeStyle::Rounded && options.cubeStyle!=ClassicCubeStyle::Angular))
        return Error::fail("Reference frame requires an observed board, upright letters, installed artwork and an explicit cube style");
    for(const auto& face:board.faces())if((face.size()!=1 || face[0]<'A' || face[0]>'Z') && face!="QU")
        return Error::fail("Reference frame needs English letter/Qu faces");
    ClassicArtwork artwork;if(auto error=artwork.open(resources,root,options,{}))return error;
    if(!artwork.active() || !artwork.usesCubeMesh())return Error::fail("Reference frame requires complete Classic artwork and the selected cube mesh");
    image::Image letters,qu;Dictionary dictionary;
    if(auto error=resources.image("Textures/Letters.bmp",letters))return error;
    if(auto error=resources.image("Textures/LettersQu.bmp",qu))return error;
    if(letters.w!=512 || letters.h!=512 || qu.w!=512 || qu.h!=512)return Error::fail("Unsupported Classic letter atlas");
    if(auto error=resources.dictionary("Dicts/English.dic",dictionary))return error;
    ClassicRound round(dictionary);
    if(auto error=round.board(board,options.duration))return error;
    if(auto error=round.start(0,options.duration))return error;
    Surface screen;screen.create(800,600,PixelFormat::RGBA32);
    artwork.draw(screen,round,0,options.duration,letters,qu,{},0);
    out.w=screen.w;out.h=screen.h;out.rgba=std::move(screen.pixels);return Error::success();
}
}
