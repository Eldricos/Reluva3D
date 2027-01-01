// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/pieces.h"

#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/text_file.h"

#include <algorithm>
#include <string_view>
#include <system_error>

namespace reluva::tilepuzzle {

namespace {

constexpr const char *kFolder = "pieces";
constexpr std::string_view kEnding = ".txt";
constexpr size_t kLongestPieceName = 60; // bytes

Direction placed(Direction d, const Placing &placing) {
    if (placing.mirrored && stepX(d) != 0)
        d = turned(d, 2);
    return turned(d, placing.quarters);
}

Ground placed(Ground ground, const Placing &placing) {
    if (const Direction d = rollerDirection(ground); d != Direction::kNone)
        return Ground(int(Ground::kRollerUp) + int(placed(d, placing)));
    if (const Direction d = oneWayDirection(ground); d != Direction::kNone)
        return Ground(int(Ground::kOneWayUp) + int(placed(d, placing)));
    if (const Direction d = pipeDirection(ground); d != Direction::kNone)
        return Ground(int(Ground::kPipeUp) + int(placed(d, placing)));
    if (const Direction d = makerDirection(ground); d != Direction::kNone)
        return Ground(int(Ground::kMakerUp) + int(placed(d, placing)));
    if (const Direction d = spearDirection(ground); d != Direction::kNone)
        return Ground(int(Ground::kSpearUp) + int(placed(d, placing)));
    if (const Direction d = lampDirection(ground); d != Direction::kNone)
        return Ground(int(Ground::kLampUp) + int(placed(d, placing)));
    if (const int corner = iceCorner(ground); corner >= 0)
        return Ground(int(Ground::kIceCornerUpLeft) +
                      (((placing.mirrored ? corner ^ 1 : corner) + placing.quarters) & 3));
    return ground;
}

Thing placed(Thing thing, const Placing &placing) {
    if (placing.mirrored && thing.kind == ThingKind::kSpider)
        thing.kind = ThingKind::kScorpion;
    else if (placing.mirrored && thing.kind == ThingKind::kScorpion)
        thing.kind = ThingKind::kSpider;
    if (isMirror(thing.kind) && placing.mirrored != ((placing.quarters & 1) != 0))
        thing = turnedThing(thing);
    thing.facing = placed(thing.facing, placing);
    thing.linkColor = uint8_t((thing.linkColor + placing.colorsOn) % kLinkColors);
    return thing;
}

std::string fileOf(const std::string &name) {
    return std::string(kFolder) + "/" + name + std::string(kEnding);
}

} // namespace

void Placing::mirror() {
    // Mirroring what's turned is turning what's mirrored the other way.
    mirrored = !mirrored;
    quarters = (4 - quarters) & 3;
}

Level arranged(const Level &piece, const Placing &placing) {
    const int w = piece.width();
    const int h = piece.height();
    const bool onItsSide = (placing.quarters & 1) != 0;
    Level out(onItsSide ? h : w, onItsSide ? w : h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int u = placing.mirrored ? w - 1 - x : x;
            const Cell to = placing.quarters == 0   ? Cell{u, y}
                            : placing.quarters == 1 ? Cell{h - 1 - y, u}
                            : placing.quarters == 2 ? Cell{w - 1 - u, h - 1 - y}
                                                    : Cell{y, w - 1 - u};
            out.setGround(to.x, to.y, placed(piece.ground(x, y), placing),
                          (piece.linkColor(x, y) + placing.colorsOn) % kLinkColors);
            out.setThing(to.x, to.y, placed(piece.thing(x, y), placing));
            uint8_t sides = 0;
            for (const Direction side : kDirections)
                if (piece.hasThinWall(x, y, side))
                    sides |= uint8_t(1 << int(placed(side, placing)));
            out.setThinWalls(to.x, to.y, sides);
            out.setMessage(to.x, to.y, piece.message(x, y));
            out.setDoor(to.x, to.y, piece.door(x, y));
            out.setGateGems(to.x, to.y, piece.ownGateGems(x, y));
            out.setLeverTurn(to.x, to.y, piece.leverTurn(x, y));
        }
    return out;
}

int firstLinkColor(const Level &piece) {
    for (int y = 0; y < piece.height(); ++y)
        for (int x = 0; x < piece.width(); ++x) {
            if (isLinked(piece.ground(x, y)))
                return piece.linkColor(x, y);
            if (const Thing t = piece.thing(x, y); isLinked(t.kind))
                return t.linkColor;
        }
    return -1;
}

std::string pieceNameProblem(const std::string &name) {
    if (name.empty())
        return "Give it a name.";
    if (name.size() > kLongestPieceName)
        return "That name is too long.";
    // A file of that name has to be possible on every system.
    if (name.find_first_of("/\\:*?\"<>|") != std::string::npos || name.front() == '.' || name.front() == ' ' ||
        name.back() == ' ' || !staysInFolder(fileOf(name)))
        return "A name has none of / \\ : * ? \" < > | in it, and no dot or space at its start.";
    return {};
}

std::vector<std::string> pieceNames(const std::filesystem::path &folder) {
    constexpr std::string_view kEndings[] = {kEnding};
    std::vector<std::string> names;
    for (const std::string &file : filesIn(pathOf(folder, kFolder), kEndings)) {
        const std::string name = file.substr(0, file.size() - kEnding.size());
        if (pieceNameProblem(name).empty())
            names.push_back(name);
    }
    return names;
}

bool hasPiece(const std::filesystem::path &folder, const std::string &name) {
    return isThere(folder, fileOf(name));
}

Error loadPiece(const std::filesystem::path &folder, const std::string &name, Level &out) {
    std::string text;
    if (Error err = readTextFile(pathOf(folder, fileOf(name)), text))
        return err;
    return parsePiece(text, out);
}

Error savePiece(const std::filesystem::path &folder, const std::string &name, const Level &piece) {
    return writeTextFile(pathOf(folder, fileOf(name)), writePiece(piece));
}

Error deletePiece(const std::filesystem::path &folder, const std::string &name) {
    std::error_code ec;
    std::filesystem::remove(pathOf(folder, fileOf(name)), ec);
    return ec ? Error::fail(name + " can't be deleted: " + ec.message()) : Error::success();
}

} // namespace reluva::tilepuzzle
