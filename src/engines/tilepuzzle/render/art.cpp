// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/render/art.h"

#include "engines/tilepuzzle/render/pictures.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string_view>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr int kSheetColumns = 16;

// Which colours stand in for a picture's X, Y and Z.
struct Colors {
    uint8_t x = 0;
    uint8_t y = 0;
    uint8_t z = 0;
};

TilePixels read(std::string_view picture, Colors colors = {}) {
    TilePixels out;
    for (size_t i = 0; i < out.size(); ++i) {
        const char c = picture[i];
        out[i] = c == '.'   ? kClear
                 : c == 'X' ? colors.x
                 : c == 'Y' ? colors.y
                 : c == 'Z' ? colors.z
                 : c >= 'a' ? uint8_t(c - 'a' + 10)
                            : uint8_t(c - '0');
    }
    return out;
}

template<typename From>
TilePixels remapped(From from) {
    TilePixels out;
    for (int y = 0; y < kTileSize; ++y)
        for (int x = 0; x < kTileSize; ++x)
            out[size_t(y * kTileSize + x)] = from(x, y);
    return out;
}

// One picture over another.
TilePixels over(TilePixels under, const TilePixels &top) {
    for (size_t i = 0; i < under.size(); ++i)
        if (top[i] != kClear)
            under[i] = top[i];
    return under;
}

TilePixels readHalf(std::string_view half) {
    std::array<char, size_t(kTileSize) * size_t(kTileSize)> whole;
    for (int y = 0; y < kTileSize; ++y)
        for (int x = 0; x < kTileSize; ++x)
            whole[size_t(y * kTileSize + x)] = half[size_t(y * kTileSize / 2 + std::min(x, kTileSize - 1 - x))];
    return read({whole.data(), whole.size()});
}

// With a black edge, to stand out on ice, sand and flagstones.
TilePixels outlined(const TilePixels &p) {
    return remapped([&p](int x, int y) {
        const uint8_t own = p[size_t(y * kTileSize + x)];
        if (own != kClear)
            return own;
        for (Direction d : kDirections) {
            const int nx = x + stepX(d);
            const int ny = y + stepY(d);
            if (nx >= 0 && ny >= 0 && nx < kTileSize && ny < kTileSize && p[size_t(ny * kTileSize + nx)] != kClear)
                return ega::kBlack;
        }
        return kClear;
    });
}

} // namespace

const std::array<Color, 16> &palette() {
    static const std::array<Color, 16> kColors = {{{0x00, 0x00, 0x00},
                                                   {0x00, 0x00, 0xaa},
                                                   {0x00, 0xaa, 0x00},
                                                   {0x00, 0xaa, 0xaa},
                                                   {0xaa, 0x00, 0x00},
                                                   {0xaa, 0x00, 0xaa},
                                                   {0xaa, 0x55, 0x00},
                                                   {0xaa, 0xaa, 0xaa},
                                                   {0x55, 0x55, 0x55},
                                                   {0x55, 0x55, 0xff},
                                                   {0x55, 0xff, 0x55},
                                                   {0x55, 0xff, 0xff},
                                                   {0xff, 0x55, 0x55},
                                                   {0xff, 0x55, 0xff},
                                                   {0xff, 0xff, 0x55},
                                                   {0xff, 0xff, 0xff}}};
    return kColors;
}

uint8_t linkDark(int linkColor) {
    constexpr uint8_t kDark[kLinkColors] = {ega::kRed, ega::kBlue, ega::kGreen, ega::kBrown, ega::kMagenta, ega::kCyan};
    return kDark[linkColor];
}

uint8_t linkBright(int linkColor) {
    return uint8_t(linkDark(linkColor) + 8); // the palette's second half is its first, brighter
}

uint8_t nearestColor(uint8_t r, uint8_t g, uint8_t b) {
    const auto away = [=](const Color &c) {
        const int dr = c.r - r;
        const int dg = c.g - g;
        const int db = c.b - b;
        return dr * dr + dg * dg + db * db;
    };
    const auto &colors = palette();
    return uint8_t(std::min_element(colors.begin(), colors.end(),
                                    [&away](const Color &a, const Color &c) { return away(a) < away(c); }) -
                   colors.begin());
}

TilePixels rotated(const TilePixels &p) {
    return remapped([&p](int x, int y) { return p[size_t((kTileSize - 1 - x) * kTileSize + y)]; });
}

TilePixels mirrored(const TilePixels &p) {
    return remapped([&p](int x, int y) { return p[size_t(y * kTileSize + kTileSize - 1 - x)]; });
}

Error readSheet(const std::filesystem::path &file, image::Image &out) {
    const std::string name = file.filename().string();
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return Error::fail(name + " can't be read");
    const std::vector<uint8_t> data{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (Error err = image::decode(data, out))
        return Error::fail(name + ": " + err.message);
    if (out.w != kSheetColumns * kTileSize || out.h == 0 || out.h % kTileSize != 0)
        return Error::fail(name + " has to be " + std::to_string(kSheetColumns * kTileSize) +
                           " pixels wide, and a multiple of " + std::to_string(kTileSize) + " high");
    return Error::success();
}

void putOnSheet(image::Image &sheet, Tile tile, const TilePixels &picture) {
    const int left = int(tile) % kSheetColumns * kTileSize;
    const int top = int(tile) / kSheetColumns * kTileSize;
    sheet.w = kSheetColumns * kTileSize;
    sheet.h = std::max(sheet.h, top + kTileSize);
    sheet.rgba.resize(size_t(sheet.w) * size_t(sheet.h) * 4);
    for (int y = 0; y < kTileSize; ++y)
        for (int x = 0; x < kTileSize; ++x) {
            const uint8_t c = picture[size_t(y * kTileSize + x)];
            const Color rgb = c == kClear ? Color{} : palette()[c];
            uint8_t *p = sheet.pixel(left + x, top + y);
            p[0] = rgb.r;
            p[1] = rgb.g;
            p[2] = rgb.b;
            p[3] = c == kClear ? 0 : 255;
        }
}

Art::Art() {
    namespace pic = pictures;
    const auto set = [this](Tile tile, const TilePixels &p) { _tiles[size_t(tile)] = p; };
    set(Tile::kFloor, read(pic::kFloor));
    set(Tile::kFlagstones, read(pic::kFlagstones));
    set(Tile::kWall, read(pic::kWall));
    set(Tile::kBrick, read(pic::kBrick));
    set(Tile::kIdol, readHalf(pic::kIdolHalf));
    set(Tile::kTorch1, read(pic::kTorch1));
    set(Tile::kTorch2, read(pic::kTorch2));
    set(Tile::kWater1, read(pic::kWater1));
    set(Tile::kWater2, read(pic::kWater2));
    set(Tile::kFire1, read(pic::kFire1));
    set(Tile::kFire2, read(pic::kFire2));
    set(Tile::kSteppingStone, read(pic::kSteppingStone));
    set(Tile::kSand, read(pic::kSand));
    set(Tile::kIce, read(pic::kIce));
    TilePixels corner = over(read(pic::kIce), read(pic::kIceCorner));
    for (int c = 0; c < 4; ++c) {
        set(Tile(int(Tile::kIceCornerUpLeft) + c), corner);
        corner = rotated(corner);
    }

    const TilePixels right = read(pic::kRollerRight);
    set(Tile::kRollerRight, right);
    set(Tile::kRollerDown, rotated(right));
    set(Tile::kRollerLeft, mirrored(right));
    set(Tile::kRollerUp, rotated(mirrored(right)));

    constexpr Colors kDoors[kKeyColors] = {{ega::kRed}, {ega::kBlue}, {ega::kGreen}, {ega::kBrown}};
    constexpr Colors kKeys[kKeyColors] = {{ega::kLightRed, ega::kRed, ega::kRed},
                                          {ega::kLightBlue, ega::kBlue, ega::kBlue},
                                          {ega::kLightGreen, ega::kGreen, ega::kGreen},
                                          {ega::kYellow, ega::kBrown, ega::kBrown}};
    for (int c = 0; c < kKeyColors; ++c) {
        set(Tile(int(Tile::kDoorRed) + c), read(pic::kDoor, kDoors[c]));
        set(Tile(int(Tile::kKeyRed) + c), read(pic::kKey, kKeys[c]));
    }
    set(Tile::kGemGateShut, readHalf(pic::kGemGateShutHalf));
    set(Tile::kGemGateOpen, readHalf(pic::kGemGateOpenHalf));
    const TilePixels brazier = readHalf(pic::kBrazierHalf);
    set(Tile::kBrazier, over(brazier, read(pic::kEmbers)));
    set(Tile::kBrazierLit1, over(brazier, read(pic::kBrazierFlames1)));
    set(Tile::kBrazierLit2, over(brazier, read(pic::kBrazierFlames2)));
    set(Tile::kTreasure1, read(pic::kTreasure1));
    set(Tile::kTreasure2, read(pic::kTreasure2));
    set(Tile::kLantern, readHalf(pic::kLanternHalf));
    set(Tile::kGateShut, readHalf(pic::kGateShutHalf));
    set(Tile::kGateOpen, readHalf(pic::kGateOpenHalf));
    const TilePixels jets = readHalf(pic::kJetsHalf);
    set(Tile::kJetsOff, jets);
    set(Tile::kJetsOn1, over(jets, read(pic::kFlames1)));
    set(Tile::kJetsOn2, over(jets, read(pic::kFlames2)));
    set(Tile::kMine1, readHalf(pic::kMineHalf));
    set(Tile::kMine2, over(readHalf(pic::kMineHalf), readHalf(pic::kMineLitHalf)));
    set(Tile::kTrapSet, readHalf(pic::kTrapSetHalf));
    set(Tile::kTrapOpen, readHalf(pic::kTrapOpenHalf));
    set(Tile::kSwitch, readHalf(pic::kSwitchHalf));
    set(Tile::kPlate, readHalf(pic::kPlateHalf));
    set(Tile::kPlateDown, readHalf(pic::kPlateDownHalf));
    set(Tile::kSign, read(pic::kSign));
    set(Tile::kGoal, readHalf(pic::kGoalHalf));
    set(Tile::kThief, read(pic::kThief));
    const TilePixels lever = read(pic::kLever);
    set(Tile::kLever, lever);
    set(Tile::kLeverPulled, mirrored(lever));
    set(Tile::kCrystal, readHalf(pic::kCrystalHalf));
    set(Tile::kCrystalLit, readHalf(pic::kCrystalLitHalf));
    set(Tile::kPipeBroken, read(pic::kPipeBroken));
    for (const auto &[first, half] : {std::pair(Tile::kPipeUp, pic::kPipeUpHalf),
                                      {Tile::kFlowUp, pic::kFlowUpHalf},
                                      {Tile::kLampUp, pic::kLampUpHalf},
                                      {Tile::kBeamUp, pic::kBeamUpHalf},
                                      {Tile::kMakerUp, pic::kMakerUpHalf},
                                      {Tile::kSpearHoleUp, pic::kSpearHoleUpHalf},
                                      {Tile::kSpearTipUp, pic::kSpearTipUpHalf}}) {
        TilePixels turning = readHalf(half);
        for (int d = 0; d < 4; ++d) {
            set(Tile(int(first) + d), turning);
            turning = rotated(turning);
        }
    }
    const TilePixels thin = readHalf(pic::kThinUprightHalf);
    set(Tile::kThinUpright, thin);
    set(Tile::kThinLevel, rotated(thin));
    const TilePixels shaft = readHalf(pic::kSpearUprightHalf);
    set(Tile::kSpearUpright, shaft);
    set(Tile::kSpearLevel, rotated(shaft));
    const TilePixels mirror = read(pic::kMirrorRising);
    set(Tile::kMirrorRising, mirror);
    set(Tile::kMirrorFalling, mirrored(mirror));
    set(Tile::kExitShut, readHalf(pic::kExitShutHalf));
    set(Tile::kExitOpen, readHalf(pic::kExitOpenHalf));
    set(Tile::kGem1, read(pic::kGem1));
    set(Tile::kGem2, read(pic::kGem2));
    set(Tile::kBoulder, read(pic::kBoulder));
    TilePixels boulder = read(pic::kBoulder);
    std::replace(boulder.begin(), boulder.end(), ega::kGrey, ega::kLightGreen);
    std::replace(boulder.begin(), boulder.end(), ega::kDarkGrey, ega::kGreen);
    set(Tile::kBoulderPlaced, boulder);
    set(Tile::kVenom, read(pic::kVenom));

    // Seen from the front or behind, the other foot forward is the mirror image.
    const TilePixels down = read(pic::kPlayerDown);
    const TilePixels up = read(pic::kPlayerUp);
    set(Tile::kPlayerDown1, down);
    set(Tile::kPlayerDown2, mirrored(down));
    set(Tile::kPlayerUp1, up);
    set(Tile::kPlayerUp2, mirrored(up));
    const TilePixels right1 = read(pic::kPlayerRight1);
    const TilePixels right2 = read(pic::kPlayerRight2);
    set(Tile::kPlayerRight1, right1);
    set(Tile::kPlayerRight2, right2);
    set(Tile::kPlayerLeft1, mirrored(right1));
    set(Tile::kPlayerLeft2, mirrored(right2));
    set(Tile::kPlayerDead, read(pic::kPlayerDead));

    set(Tile::kSpider1, read(pic::kSpider1));
    set(Tile::kSpider2, read(pic::kSpider2));
    TilePixels scorpion = readHalf(pic::kScorpionUpHalf);
    TilePixels beetle = readHalf(pic::kBeetleUpHalf);
    for (int d = 0; d < 4; ++d) {
        set(Tile(int(Tile::kScorpionUp) + d), scorpion);
        set(Tile(int(Tile::kBeetleUp) + d), beetle);
        scorpion = rotated(scorpion);
        beetle = rotated(beetle);
    }
    const TilePixels snake = read(pic::kSnakeRight);
    set(Tile::kSnakeRight, snake);
    set(Tile::kSnakeLeft, mirrored(snake));
    set(Tile::kSnakeUp, readHalf(pic::kSnakeUpHalf));
    set(Tile::kSnakeDown, readHalf(pic::kSnakeDownHalf));
    const TilePixels statue = read(pic::kStatueRight);
    set(Tile::kStatueUp, readHalf(pic::kStatueUpHalf));
    set(Tile::kStatueRight, statue);
    set(Tile::kStatueDown, readHalf(pic::kStatueDownHalf));
    set(Tile::kStatueLeft, mirrored(statue));
    const TilePixels dart = read(pic::kDartRight);
    set(Tile::kDartUp, rotated(mirrored(dart)));
    set(Tile::kDartRight, dart);
    set(Tile::kDartDown, rotated(dart));
    set(Tile::kDartLeft, mirrored(dart));
    const TilePixels mummy = read(pic::kMummy1);
    set(Tile::kMummy1, mummy);
    set(Tile::kMummy2, mirrored(mummy));

    set(Tile::kDirt, read(pic::kDirt));
    set(Tile::kSecretDoor, over(read(pic::kWall), readHalf(pic::kSecretMarkHalf)));
    set(Tile::kInvisibleWall, over(read(pic::kFloor), readHalf(pic::kInvisibleMarkHalf)));
    set(Tile::kFakeWall, over(read(pic::kWall), readHalf(pic::kFakeMarkHalf)));
    set(Tile::kCrackedWall, over(read(pic::kWall), read(pic::kCracks)));
    set(Tile::kCrumbling, read(pic::kCrumbling));
    set(Tile::kPit, read(pic::kPit));
    const TilePixels oneWay = read(pic::kOneWayRight);
    set(Tile::kOneWayRight, oneWay);
    set(Tile::kOneWayDown, rotated(oneWay));
    set(Tile::kOneWayLeft, mirrored(oneWay));
    set(Tile::kOneWayUp, rotated(mirrored(oneWay)));
    set(Tile::kTeleporter1, readHalf(pic::kTeleporter1Half));
    set(Tile::kTeleporter2, readHalf(pic::kTeleporter2Half));
    set(Tile::kSpikedBoots, read(pic::kSpikedBoots));
    set(Tile::kFlippers, read(pic::kFlippers));
    set(Tile::kHeavyBoots, read(pic::kHeavyBoots));
    set(Tile::kFireproofBoots, read(pic::kFireproofBoots));
    const TilePixels keg = readHalf(pic::kKegHalf);
    set(Tile::kKeg, over(keg, read(pic::kFuse)));
    set(Tile::kKegLit1, over(keg, read(pic::kFuseLit1)));
    set(Tile::kKegLit2, over(keg, read(pic::kFuseLit2)));
    set(Tile::kBlast1, readHalf(pic::kBlast1Half));
    set(Tile::kBlast2, readHalf(pic::kBlast2Half));

    set(Tile::kBurrowOpen, readHalf(pic::kBurrowOpenHalf));
    set(Tile::kBurrowShut, readHalf(pic::kBurrowShutHalf));
    set(Tile::kLevelDoor, readHalf(pic::kLevelDoorHalf));
    set(Tile::kLevelDoorShut, readHalf(pic::kLevelDoorShutHalf));
    set(Tile::kLevelDoorBeaten, readHalf(pic::kLevelDoorBeatenHalf));
    const TilePixels golem = read(pic::kGolemRight);
    set(Tile::kGolemUp, readHalf(pic::kGolemUpHalf));
    set(Tile::kGolemRight, golem);
    set(Tile::kGolemDown, readHalf(pic::kGolemDownHalf));
    set(Tile::kGolemLeft, mirrored(golem));
    // Its lights out: the eyes, and the stone in its chest.
    for (int d = 0; d < 4; ++d) {
        TilePixels rest = _tiles[size_t(Tile::kGolemUp) + size_t(d)];
        std::replace(rest.begin(), rest.end(), ega::kYellow, ega::kBlack);
        std::replace(rest.begin(), rest.end(), ega::kPink, ega::kMagenta);
        set(Tile(int(Tile::kGolemRestUp) + d), rest);
    }

    const auto outline = [this](Tile first, Tile last) {
        for (int t = int(first); t <= int(last); ++t)
            _tiles[size_t(t)] = outlined(_tiles[size_t(t)]);
    };
    outline(Tile::kGem1, Tile::kMummy2);
    outline(Tile::kSpikedBoots, Tile::kKegLit2);
    outline(Tile::kFireproofBoots, Tile::kFireproofBoots);
    outline(Tile::kTreasure1, Tile::kLantern);
    outline(Tile::kGolemUp, Tile::kGolemRestLeft);
    outline(Tile::kSnakeUp, Tile::kDartLeft);
    outline(Tile::kBoulderPlaced, Tile::kBoulderPlaced);
    outline(Tile::kMirrorRising, Tile::kMirrorFalling);
}

Error Art::loadSheet(const std::filesystem::path &file) {
    image::Image img;
    if (Error err = readSheet(file, img))
        return err;
    for (int t = 0; t < std::min(int(Tile::kCount), img.h / kTileSize * kSheetColumns); ++t) {
        const TilePixels own = remapped([&img, t](int x, int y) {
            const uint8_t *p = img.pixel(t % kSheetColumns * kTileSize + x, t / kSheetColumns * kTileSize + y);
            return p[3] < 128 ? kClear : nearestColor(p[0], p[1], p[2]);
        });
        if (std::any_of(own.begin(), own.end(), [](uint8_t c) { return c != kClear; }))
            _tiles[size_t(t)] = own;
    }
    return Error::success();
}

image::Image Art::sheet() const {
    image::Image img;
    for (int t = 0; t < int(Tile::kCount); ++t)
        putOnSheet(img, Tile(t), _tiles[size_t(t)]);
    return img;
}

void Art::draw(Surface &out, Tile tile, int x, int y) const {
    const TilePixels &p = _tiles[size_t(tile)];
    for (int v = std::max(0, -y); v < std::min(kTileSize, out.h - y); ++v)
        for (int u = std::max(0, -x); u < std::min(kTileSize, out.w - x); ++u)
            if (const uint8_t c = p[size_t(v * kTileSize + u)]; c != kClear)
                out.row(y + v)[x + u] = c;
}

void Art::drawSunk(Surface &out, Tile tile, int rows, int x, int y) const {
    const TilePixels &p = _tiles[size_t(tile)];
    y += kTileSize - rows;
    for (int v = std::max(0, -y); v < std::min(rows, out.h - y); ++v)
        for (int u = std::max(0, -x); u < std::min(kTileSize, out.w - x); ++u)
            if (const uint8_t c = p[size_t(v * kTileSize + u)]; c != kClear)
                out.row(y + v)[x + u] = c;
}

void Art::drawGhost(Surface &out, Tile tile, int x, int y) const {
    const TilePixels &p = _tiles[size_t(tile)];
    for (int v = std::max(0, -y); v < std::min(kTileSize, out.h - y); ++v)
        for (int u = std::max(0, -x); u < std::min(kTileSize, out.w - x); ++u)
            if (const uint8_t c = p[size_t(v * kTileSize + u)]; c != kClear && (u + v) % 2 == 0)
                out.row(y + v)[x + u] = c == ega::kBlack ? ega::kDarkGrey : c < 8 ? ega::kCyan : ega::kWhite;
}

void Art::drawLinked(Surface &out, Tile tile, int linkColor, int x, int y) const {
    const TilePixels &p = _tiles[size_t(tile)];
    for (int v = std::max(0, -y); v < std::min(kTileSize, out.h - y); ++v)
        for (int u = std::max(0, -x); u < std::min(kTileSize, out.w - x); ++u) {
            const uint8_t c = p[size_t(v * kTileSize + u)];
            if (c != kClear)
                out.row(y + v)[x + u] = c == ega::kMagenta ? linkDark(linkColor)
                                        : c == ega::kPink  ? linkBright(linkColor)
                                                           : c;
        }
    drawSymbol(out, linkColor, x, y);
}

void Art::drawKeyed(Surface &out, Tile tile, int color, int x, int y) const {
    draw(out, tile, x, y);
    drawSymbol(out, color, x, y);
}

void Art::drawSymbol(Surface &out, int color, int x, int y) const {
    if (_symbols)
        drawColorSymbol(out, color, x + kTileSize - kColorSymbolSize, y);
}

void Art::drawRolling(Surface &out, Tile up, Direction way, int shift, int x, int y) const {
    const TilePixels &p = _tiles[size_t(up) + size_t(way)];
    for (int v = std::max(0, -y); v < std::min(kTileSize, out.h - y); ++v)
        for (int u = std::max(0, -x); u < std::min(kTileSize, out.w - x); ++u) {
            const int fromX = (u - stepX(way) * shift) & (kTileSize - 1);
            const int fromY = (v - stepY(way) * shift) & (kTileSize - 1);
            if (const uint8_t c = p[size_t(fromY * kTileSize + fromX)]; c != kClear)
                out.row(y + v)[x + u] = c;
        }
}

void Art::drawGround(Surface &out, Ground ground, int linkColor, int x, int y) const {
    if (isLinked(ground))
        drawLinked(out, groundTile(ground), linkColor, x, y);
    else if (doorColor(ground) >= 0)
        drawKeyed(out, groundTile(ground), doorColor(ground), x, y);
    else
        draw(out, groundTile(ground), x, y);
}

void Art::drawThing(Surface &out, Thing thing, int x, int y) const {
    if (isLinked(thing.kind))
        drawLinked(out, thingTile(thing), thing.linkColor, x, y);
    else if (keyColor(thing.kind) >= 0)
        drawKeyed(out, thingTile(thing), keyColor(thing.kind), x, y);
    else
        draw(out, thingTile(thing), x, y);
}

void Art::drawThinWalls(Surface &out, uint8_t sides, int x, int y) const {
    for (const Direction side : kDirections)
        if ((sides >> int(side) & 1) != 0)
            draw(out, stepX(side) != 0 ? Tile::kThinUpright : Tile::kThinLevel, x + stepX(side) * kTileSize / 2,
                 y + stepY(side) * kTileSize / 2);
}

Tile Art::thingTile(Thing thing) {
    const int facing = thing.facing == Direction::kNone ? 0 : int(thing.facing);
    switch (thing.kind) {
    case ThingKind::kGem:
        return Tile::kGem1;
    case ThingKind::kKeyRed:
    case ThingKind::kKeyBlue:
    case ThingKind::kKeyGreen:
    case ThingKind::kKeyYellow:
        return Tile(int(Tile::kKeyRed) + keyColor(thing.kind));
    case ThingKind::kSpikedBoots:
        return Tile::kSpikedBoots;
    case ThingKind::kFlippers:
        return Tile::kFlippers;
    case ThingKind::kHeavyBoots:
        return Tile::kHeavyBoots;
    case ThingKind::kFireproofBoots:
        return Tile::kFireproofBoots;
    case ThingKind::kTreasure:
        return Tile::kTreasure1;
    case ThingKind::kLantern:
        return Tile::kLantern;
    case ThingKind::kBoulder:
        return Tile::kBoulder;
    case ThingKind::kKeg:
        return Tile::kKeg;
    case ThingKind::kMirrorRising:
        return Tile::kMirrorRising;
    case ThingKind::kMirrorFalling:
        return Tile::kMirrorFalling;
    case ThingKind::kSpider:
        return Tile::kSpider1;
    case ThingKind::kScorpion:
        return Tile(int(Tile::kScorpionUp) + facing);
    case ThingKind::kBeetle:
        return Tile(int(Tile::kBeetleUp) + facing);
    case ThingKind::kSnake:
        return stepY(thing.facing) != 0           ? (thing.facing == Direction::kUp ? Tile::kSnakeUp : Tile::kSnakeDown)
               : thing.facing == Direction::kLeft ? Tile::kSnakeLeft
                                                  : Tile::kSnakeRight;
    case ThingKind::kStatue:
        return Tile(int(Tile::kStatueUp) + facing);
    case ThingKind::kMummy:
        return Tile::kMummy1;
    case ThingKind::kGolem:
        return Tile(int(Tile::kGolemRestUp) + facing);
    default:
        return Tile::kPlayerDown1;
    }
}

Tile Art::groundTile(Ground ground) {
    // In Ground's order.
    constexpr Tile kTiles[] = {
        Tile::kFloor,
        Tile::kFlagstones,
        Tile::kWall,
        Tile::kBrick,
        Tile::kIdol,
        Tile::kTorch1,
        Tile::kCrackedWall,
        Tile::kSecretDoor,
        Tile::kInvisibleWall,
        Tile::kFakeWall,
        Tile::kDirt,
        Tile::kWater1,
        Tile::kFire1,
        Tile::kMine1,
        Tile::kSteppingStone,
        Tile::kBrazier,
        Tile::kGoal,
        Tile::kSand,
        Tile::kIce,
        Tile::kIceCornerUpLeft,
        Tile::kIceCornerUpRight,
        Tile::kIceCornerDownRight,
        Tile::kIceCornerDownLeft,
        Tile::kCrumbling,
        Tile::kPit,
        Tile::kRollerUp,
        Tile::kRollerRight,
        Tile::kRollerDown,
        Tile::kRollerLeft,
        Tile::kOneWayUp,
        Tile::kOneWayRight,
        Tile::kOneWayDown,
        Tile::kOneWayLeft,
        Tile::kDoorRed,
        Tile::kDoorBlue,
        Tile::kDoorGreen,
        Tile::kDoorYellow,
        Tile::kGemGateShut,
        Tile::kGateShut,
        Tile::kGateOpen,
        Tile::kSwitch,
        Tile::kPlate,
        Tile::kTeleporter1,
        Tile::kBurrowShut,
        Tile::kBurrowOpen,
        Tile::kJetsOff,
        Tile::kJetsOn1,
        Tile::kTrapSet,
        Tile::kTrapOpen,
        Tile::kLever,
        Tile::kCrystal,
        Tile::kMakerUp,
        Tile::kMakerRight,
        Tile::kMakerDown,
        Tile::kMakerLeft,
        Tile::kSpearHoleUp,
        Tile::kSpearHoleRight,
        Tile::kSpearHoleDown,
        Tile::kSpearHoleLeft,
        Tile::kPipeUp,
        Tile::kPipeRight,
        Tile::kPipeDown,
        Tile::kPipeLeft,
        Tile::kPipeBroken,
        Tile::kLampUp,
        Tile::kLampRight,
        Tile::kLampDown,
        Tile::kLampLeft,
        Tile::kSign,
        Tile::kThief,
        Tile::kExitShut,
        Tile::kLevelDoor,
    };
    static_assert(std::size(kTiles) == size_t(Ground::kCount));
    return kTiles[size_t(ground)];
}

void drawColorSymbol(Surface &out, int linkColor, int x, int y) {
    const char *symbol = pictures::kColorSymbols[linkColor];
    for (int v = std::max(0, -y); v < std::min(kColorSymbolSize, out.h - y); ++v)
        for (int u = std::max(0, -x); u < std::min(kColorSymbolSize, out.w - x); ++u)
            out.row(y + v)[x + u] = symbol[v * kColorSymbolSize + u] == 'f' ? ega::kWhite : ega::kBlack;
}

void drawSmallNumber(Surface &out, int number, int x, int y, uint8_t color) {
    constexpr int kWidth = 3;
    constexpr int kHeight = 5;
    const std::string digits = std::to_string(std::clamp(number, 0, 999));
    const int left = x - (int(digits.size()) * (kWidth + 1) - 1) / 2;
    const int top = y - kHeight / 2;
    for (int v = -1; v <= kHeight; ++v)
        for (int u = -1; u < int(digits.size()) * (kWidth + 1); ++u) {
            if (left + u < 0 || left + u >= out.w || top + v < 0 || top + v >= out.h)
                continue;
            const bool within = v >= 0 && v < kHeight && u >= 0 && u % (kWidth + 1) < kWidth;
            const bool lit =
                within &&
                pictures::kSmallDigits[digits[size_t(u / (kWidth + 1))] - '0'][v * kWidth + u % (kWidth + 1)] == 'f';
            out.row(top + v)[left + u] = lit ? color : ega::kBlack;
        }
}

void drawMedal(Surface &out, Medal medal, int x, int y) {
    if (medal == Medal::kNone)
        return;
    const Colors colors = medal == Medal::kGold     ? Colors{ega::kYellow, ega::kBrown}
                          : medal == Medal::kSilver ? Colors{ega::kWhite, ega::kDarkGrey}
                                                    : Colors{ega::kBrown, ega::kRed};
    for (int v = std::max(0, -y); v < std::min(kMedalSize, out.h - y); ++v)
        for (int u = std::max(0, -x); u < std::min(kMedalSize, out.w - x); ++u)
            if (const char c = pictures::kMedal[v * kMedalSize + u]; c != '.')
                out.row(y + v)[x + u] = c == 'X' ? colors.x : c == 'Y' ? colors.y : ega::kBlack;
}

} // namespace reluva::tilepuzzle
