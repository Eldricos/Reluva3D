// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/render/view.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/platformer/audio/sound.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/story.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/formats/times.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "image/image.h"

#include <algorithm>
#include <optional>
#include <set>

namespace reluva::platformer {

namespace {

bool readImage(const std::filesystem::path &dir, const std::string &name, image::Image &out, std::string &problem) {
    const auto path = fs::findFile(dir, name);
    if (!path)
        return false;
    std::vector<uint8_t> data;
    if (!readFile(*path, data)) {
        problem = name + " can't be read";
        return false;
    }
    if (const Error e = image::decode(data, out)) {
        problem = name + ": " + e.message;
        return false;
    }
    return true;
}

// Pixels, from the world's units, rounding down.
int pixels(int units) {
    return units >> 4;
}

int floorDiv(int a, int b) {
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

// Whether a timed switch or plate shows off for now: blinking while its time runs, quicker in its last second.
bool blinkedOff(int timer) {
    return timer > 0 && timer / (timer <= kTicksPerSecond ? 4 : 15) % 2 == 1;
}

// The farthest the frames' pixels go from their handles, any way, flipped or not.
int frameReach(const SpriteFrames &frames) {
    int reach = 0;
    for (const auto &[name, f] : frames)
        reach = std::max(
            {reach, std::abs(f.handleX), std::abs(f.w - f.handleX), std::abs(f.handleY), std::abs(f.h - f.handleY)});
    return reach;
}

// A step of an eased move: an eighth of the way, from 1 to `most` pixels.
int ease(int value, int target, int most) {
    const int step = std::clamp(std::abs(target - value) / 8, 1, most);
    return value < target ? std::min(value + step, target) : std::max(value - step, target);
}

} // namespace

Art::Art() : _tiles(builtinTiles()), _reach(frameReach(builtinSprites().frames)) {
}

std::vector<std::string> Art::load(const std::filesystem::path &gameDir) {
    std::vector<std::string> problems;
    _dir = gameDir;
    _tiles = builtinTiles();
    _ownTiles = false;
    _tilesProblem.clear();
    _sprites = {};
    _reach = frameReach(builtinSprites().frames);
    _backdrops.clear();
    std::string problem;
    image::Image tiles;
    if (readImage(gameDir, "tiles.png", tiles, problem)) {
        const int count = tilesInImage(tiles.w, tiles.h);
        if (count < 2) {
            _tilesProblem = "tiles.png is too small to hold a tile";
        } else {
            TileSet own;
            own.image = std::move(tiles);
            own.info.assign(size_t(count), TileInfo{});
            std::string text;
            if (const auto ini = fs::findFile(gameDir, "tiles.ini"); ini && readText(*ini, text)) {
                if (const Error e = parseTileInfo(text, own.info, &own.groups))
                    _tilesProblem = "tiles.ini: " + e.message;
            }
            _tiles = std::move(own);
            _ownTiles = true;
        }
    } else {
        _tilesProblem = problem;
    }
    if (!_tilesProblem.empty())
        problems.push_back(_tilesProblem);
    problem.clear();
    _spritesProblem.clear();
    image::Image sprites;
    if (readImage(gameDir, "sprites.png", sprites, problem)) {
        std::string text;
        const auto ini = fs::findFile(gameDir, "sprites.ini");
        if (!ini || !readText(*ini, text)) {
            _spritesProblem = "sprites.png has no sprites.ini to say where its frames are";
        } else if (const Error e = parseSpriteFrames(text, sprites.w, sprites.h, _sprites.frames)) {
            _spritesProblem = "sprites.ini: " + e.message;
            _sprites.frames.clear();
        } else {
            _sprites.image = std::move(sprites);
            _reach = std::max(_reach, frameReach(_sprites.frames));
        }
    } else {
        _spritesProblem = problem;
    }
    if (!_spritesProblem.empty())
        problems.push_back(_spritesProblem);
    return problems;
}

void Art::setOwnSprites(SpriteSheet sprites) {
    _sprites = std::move(sprites);
    _reach = std::max(frameReach(builtinSprites().frames), frameReach(_sprites.frames));
}

std::vector<std::string> Art::unknownFrames() const {
    std::vector<std::string> unknown;
    const auto ofAType = [&](const std::string &name) {
        return std::any_of(_enemies.begin(), _enemies.end(), [&](const EnemyType &t) {
            const std::string &s = t.spriteName();
            return name == s + "0" || name == s + "1" || name == s + ".stun";
        });
    };
    // A second player's frame is one of the first's, "player2." for "player.".
    const auto secondPlayer = [](const std::string &name) {
        return name.rfind("player2.", 0) == 0 && builtinSprites().find("player." + name.substr(8));
    };
    for (const auto &[name, f] : _sprites.frames)
        if (!builtinSprites().find(name) && !ofAType(name) && !secondPlayer(name))
            unknown.push_back(name);
    return unknown;
}

std::vector<std::string> Art::enemyFrameProblems() const {
    std::vector<std::string> problems;
    for (const EnemyType &t : _enemies) {
        const std::string &s = t.spriteName();
        // Without a sprite named, a type drawn as one of the engine's enemies is as its maker meant.
        if (!ownFrame(s + "0") && !t.sprite.empty())
            problems.push_back("The enemy type " + t.name + " names its sprite " + s + ", but sprites.ini has no " + s +
                               "0, so it's drawn as a " + kEnemyLookNames[std::clamp(t.looks, 0, kEnemyLooks - 1)]);
        else if (ownFrame(s + "0") && t.shots > 0 && !ownFrame(s + ".stun"))
            problems.push_back("The enemy type " + t.name + " has no frame " + s + ".stun in sprites.ini, so it's " +
                               "shown stunned as " + s + "0");
    }
    return problems;
}

std::vector<std::string> Art::frameProblems() const {
    std::vector<std::string> names;
    for (const auto &[name, f] : builtinSprites().frames)
        names.push_back(name);
    std::vector<std::string> problems;
    for (const std::string &name : unknownFrames()) {
        const std::string near = nearestName(name, names);
        problems.push_back("sprites.ini's frame " + name + " isn't one the engine draws, so it's never shown" +
                           (near.empty() ? std::string() : " (" + near + "?)"));
    }
    return problems;
}

std::vector<std::string> storyProblems(const std::filesystem::path &gameDir, const Art &art, const std::string &text) {
    std::vector<std::string> lines;
    std::vector<int> starts;
    const std::vector<StoryPage> pages = parseStory(text, &lines, &starts);
    for (size_t i = 0; i < pages.size(); ++i) {
        if (!pages[i].picture.empty() && !art.backdrop(pages[i].picture))
            lines.push_back(
                text::format("line %d: the picture ", starts[i]) + pages[i].picture +
                (fs::findFile(gameDir, pages[i].picture) ? " can't be read" : " isn't in the game's folder"));
        for (const StoryCue &cue : pages[i].cues) {
            const std::string at = text::format("line %d: ", cue.line);
            const image::Image *image = nullptr;
            for (const std::string &frame : cue.frames)
                if (!art.frame(frame, &image))
                    lines.push_back(at + "the sprite frame " + frame + " isn't one the game has, so it isn't drawn");
            bool sound = false;
            for (int s = 0; s < int(Sfx::kCount); ++s)
                sound = sound || cue.name == sfxName(Sfx(s));
            if (cue.kind == CueKind::kSound && !sound)
                lines.push_back(at + "the game has no sound " + cue.name);
            if (cue.kind == CueKind::kMusic && !cue.name.empty() &&
                !fs::findFile(gameDir, std::string(kMusicFolder) + "/" + cue.name))
                lines.push_back(at + "the music " + cue.name + " isn't in the game's music folder");
        }
    }
    return lines;
}

std::vector<std::string> mediaProblems(const std::filesystem::path &gameDir, const Art &art,
                                       const std::map<std::string, std::string> *texts, const Project *project) {
    std::vector<std::string> problems = art.frameProblems();
    for (std::string &problem : art.enemyFrameProblems())
        problems.push_back(std::move(problem));
    for (std::string &problem : tileGroupProblems(art.tiles().groups))
        problems.push_back(std::move(problem));
    for (std::string &problem : soundFileProblems(gameDir))
        problems.push_back(std::move(problem));
    for (std::string &problem : speakerFileProblems(gameDir))
        problems.push_back(std::move(problem));
    for (const char *name : {"story.txt", "ending.txt"}) {
        std::string text;
        if (texts) {
            const auto it = texts->find(name);
            if (it == texts->end())
                continue;
            text = it->second;
        } else {
            const auto file = fs::findFile(gameDir, name);
            if (!file || !readText(*file, text, 1u << 20))
                continue;
        }
        for (const std::string &line : storyProblems(gameDir, art, text))
            problems.push_back(std::string(name) + ": " + line);
    }
    // The episodes' own, each once, from their files.
    std::set<std::string> seen = {"story.txt", "ending.txt"};
    for (size_t i = 0; project && i < project->episodes.size(); ++i)
        for (const std::string *name : {&project->episodes[i].story, &project->episodes[i].ending}) {
            std::string text;
            const auto file = name->empty() ? std::nullopt : fs::findFile(gameDir, *name);
            if (!seen.insert(text::toLower(*name)).second || !file || !readText(*file, text, 1u << 20))
                continue;
            for (const std::string &line : storyProblems(gameDir, art, text))
                problems.push_back(*name + ": " + line);
        }
    return problems;
}

const SpriteFrame *Art::frame(std::string_view name, const image::Image **image) const {
    if (const SpriteFrame *own = _sprites.find(name)) {
        *image = &_sprites.image;
        return own;
    }
    const SpriteSheet &builtin = builtinSprites();
    *image = &builtin.image;
    return builtin.find(name);
}

const image::Image *Art::backdrop(const std::string &file) const {
    if (file.empty() || _dir.empty())
        return nullptr;
    auto it = _backdrops.find(file);
    if (it == _backdrops.end()) {
        image::Image img;
        std::string problem;
        if (!plainFileName(file) || !readImage(_dir, file, img, problem))
            img = {};
        it = _backdrops.emplace(file, std::move(img)).first;
    }
    return it->second.w > 0 ? &it->second : nullptr;
}

uint16_t animatedTile(const TileSet &tiles, uint16_t tile, uint64_t ticks) {
    // Round its loop: where in it the ticks are, each tile its own while.
    uint64_t period = 0;
    int t = tile;
    for (int i = 0; i < 16; ++i) {
        const TileInfo &info = tiles.at(t);
        if (info.animNext < 0 || info.animTicks <= 0)
            return tile;
        period += uint64_t(info.animTicks);
        t = info.animNext;
        if (t == tile)
            break;
    }
    if (t != tile || period == 0)
        return tile;
    uint64_t at = ticks % period;
    t = tile;
    for (;;) {
        const TileInfo &info = tiles.at(t);
        if (at < uint64_t(info.animTicks))
            return uint16_t(t);
        at -= uint64_t(info.animTicks);
        t = info.animNext;
    }
}

void drawTile(Surface &s, const TileSet &tiles, uint16_t tile, int x, int y, int scale, int shrink) {
    if (tile == 0 || tile >= tiles.count())
        return;
    const int across = std::max(1, tiles.image.w / kTileSize);
    canvas::picture(s, tiles.image, (tile % across) * kTileSize, (tile / across) * kTileSize, kTileSize, kTileSize, x,
                    y, false, scale, shrink);
}

Color secondPlayerColor(Color c) {
    return c.g > c.r && c.b > c.r ? Color{c.g, c.r, c.b} : c;
}

std::string secondPlayerFrame(std::string_view frame) {
    constexpr std::string_view kFirst = "player.";
    return frame.substr(0, kFirst.size()) == kFirst ? "player2." + std::string(frame.substr(kFirst.size()))
                                                    : std::string(frame);
}

bool drawSecondPlayer(Surface &s, const Art &art, std::string_view frame, int x, int y, bool flip) {
    const std::string own = secondPlayerFrame(frame);
    if (art.ownFrame(own))
        return drawSprite(s, art, own, x, y, flip);
    const image::Image *image = nullptr;
    const SpriteFrame *f = art.frame(frame, &image);
    if (!f)
        return false;
    const int hx = flip ? f->w - f->handleX : f->handleX;
    canvas::picture(s, *image, f->x, f->y, f->w, f->h, x - hx, y - f->handleY, flip, 1, 1, secondPlayerColor);
    return true;
}

bool drawSprite(Surface &s, const Art &art, std::string_view name, int x, int y, bool flip, int scale, int shrink) {
    const image::Image *image = nullptr;
    const SpriteFrame *f = art.frame(name, &image);
    if (!f)
        return false;
    const int hx = flip ? f->w - f->handleX : f->handleX;
    canvas::picture(s, *image, f->x, f->y, f->w, f->h, x - hx * scale / shrink, y - f->handleY * scale / shrink, flip,
                    scale, shrink);
    return true;
}

void Camera::follow(const World &world, int viewW, int viewH, bool snap) {
    // Moved by a teleporter while the view is dark, the view goes with them at once.
    snap = snap || world.warpedNow();
    const int wasX = x;
    const int wasY = y;
    if (world.players() == 2)
        followTwo(world, viewW, viewH, snap);
    else
        followOne(world, world.player(), viewW, viewH, snap);
    Box held;
    bool across = false;
    if (world.isMap() || !world.scrollView(held, across))
        return;
    // Its way, centred on what an auto-scroll keeps the players in: eased there as it begins, then going with it.
    const int want = across ? pixels(held.left) + (pixels(held.right - held.left) - viewW) / 2
                            : pixels(held.top) + (pixels(held.bottom - held.top) - viewH) / 2;
    int &along = across ? x : y;
    const int from = across ? wasX : wasY;
    along = snap || std::abs(want - from) <= 8 ? want : from + (want - from) / 4;
    if (across)
        lead = 0;
    keepIn(world.level(), viewW, viewH);
}

void shakeOffset(const World &world, int &dx, int &dy) {
    // A round of six places, a step every 2 ticks, so that it reads as a shudder rather than a blur.
    static constexpr int kRound[6][2] = {{1, 0}, {-1, 1}, {0, -1}, {1, 1}, {-1, -1}, {0, 1}};
    const int strength = world.shake();
    const int *at = kRound[world.ticks() / 2 % 6];
    dx = at[0] * strength;
    dy = at[1] * strength;
}

void Camera::followTwo(const World &world, int viewW, int viewH, bool snap) {
    const Player &a = world.player(0);
    const Player &b = world.player(1);
    if (!world.standing(0) || !world.standing(1)) {
        followOne(world, world.player(world.leader()), viewW, viewH, snap);
        return;
    }
    const int ax = pixels(a.x);
    const int bx = pixels(b.x);
    const int half = pixels(kPlayerHalfWidth);
    const int height = pixels(kPlayerHeight);
    const int settle = std::max(1, world.project().view.settle);
    const auto approach = [&](int &value, int target, int slowness) {
        const int step = std::max(1, std::abs(target - value) / slowness);
        value = value < target ? std::min(value + step, target) : std::max(value - step, target);
    };
    if (std::abs(a.x - b.x) > kApartX || std::abs(a.y - b.y) > kApartY) {
        // Too far apart for one view: it goes, not jumps, to where it would be for the first alone.
        Camera alone = *this;
        alone.followOne(world, a, viewW, viewH, snap);
        if (snap) {
            *this = alone;
            return;
        }
        lead = alone.lead;
        leadDir = alone.leadDir;
        turned = alone.turned;
        fall = alone.fall;
        approach(x, alone.x, 4);
        approach(y, alone.y, 4);
        x = std::clamp(x, ax + half - viewW, ax - half);
        y = std::clamp(y, pixels(a.y) - viewH, pixels(a.y) - height);
        keepIn(world.level(), viewW, viewH);
        return;
    }
    // Together, the view is on the middle of them, both kept a margin inside it.
    constexpr int kMargin = 8;
    const int standAt = viewH * world.project().view.standAt / 100;
    const int wantX = (ax + bx) / 2 - viewW / 2;
    const int wantY = (pixels(a.y) + pixels(b.y)) / 2 - standAt;
    if (snap) {
        x = wantX;
        y = wantY;
    } else {
        approach(x, wantX, 4);
        approach(y, wantY, settle);
    }
    const auto keep = [](int &value, int low, int high) {
        value = low <= high ? std::clamp(value, low, high) : (low + high) / 2;
    };
    keep(x, std::max(ax, bx) + half + kMargin - viewW, std::min(ax, bx) - half - kMargin);
    keep(y, std::max(pixels(a.y), pixels(b.y)) + kMargin - viewH,
         std::min(pixels(a.y), pixels(b.y)) - height - kMargin);
    lead = 0;
    leadDir = a.dir;
    turned = 0;
    fall = 0;
    keepIn(world.level(), viewW, viewH);
}

void Camera::followOne(const World &world, const Player &p, int viewW, int viewH, bool snap) {
    const Level &level = world.level();
    const ViewTuning &v = world.project().view;
    const int px = pixels(p.x);
    const int py = pixels(p.y);
    if (p.state == PlayerState::kDead && !snap)
        return;
    if (world.isMap()) {
        x = px - viewW / 2;
        y = py - viewH / 2;
    } else {
        // Across, a point ahead of the player stays in the middle; up and
        // down, the view settles on them once they stand, and only a big
        // jump or fall moves it before.
        const int left = viewW * (100 - v.zone) / 200;
        const int right = viewW * (100 + v.zone) / 200;
        const int standAt = viewH * v.standAt / 100;
        const int top = viewH * v.top / 100;
        const int bottom = viewH * (100 - v.bottom) / 100;
        const int head = py - pixels(kPlayerHeight);
        // Turning back and forth quicker than leadTurn leaves the lead where it is.
        if (snap || p.dir == leadDir) {
            turned = 0;
        } else if (++turned >= v.leadTurn) {
            leadDir = p.dir;
            turned = 0;
        }
        lead = ease(lead, leadDir * v.lead, v.leadSpeed);
        const bool fast = (p.state == PlayerState::kAir || p.state == PlayerState::kPogo) && p.vy >= v.fastFall;
        // Leading down stops with the head at the top's margin.
        const int fallTo =
            std::clamp(bottom - (viewH - v.fallShows), 0, std::max(0, bottom - top - pixels(kPlayerHeight)));
        fall = ease(fall, fast ? fallTo : 0, v.leadSpeed);
        if (snap) {
            leadDir = p.dir;
            lead = leadDir * v.lead;
            fall = 0;
            x = px + lead - viewW / 2;
            y = py - standAt + p.look;
        }
        const int ahead = px + lead;
        if (ahead < x + left)
            x = ahead - left;
        if (ahead > x + right)
            x = ahead - right;
        // However far ahead it looks, with however wide a middle, the player stays in it.
        x = std::clamp(x, px + pixels(kPlayerHalfWidth) - viewW, px - pixels(kPlayerHalfWidth));
        const bool standing = p.state == PlayerState::kGround || p.state == PlayerState::kPole ||
                              p.state == PlayerState::kLadder || p.state == PlayerState::kHang ||
                              p.state == PlayerState::kClimb;
        if (standing) {
            const int target = py - standAt + p.look;
            const int step = std::max(1, std::abs(target - y) / v.settle);
            y = y < target ? std::min(y + step, target) : std::max(y - step, target);
        }
        if (head < y + top)
            y = head - top;
        if (py > y + bottom - fall)
            y = py - (bottom - fall);
    }
    keepIn(level, viewW, viewH);
}

void Camera::keepIn(const Level &level, int viewW, int viewH) {
    const int levelW = level.width * kTileSize;
    const int levelH = level.height * kTileSize;
    x = levelW <= viewW ? (levelW - viewW) / 2 : std::clamp(x, 0, levelW - viewW);
    y = levelH <= viewH ? (levelH - viewH) / 2 : std::clamp(y, 0, levelH - viewH);
}

namespace {

// Frames that take turns, by their number.
using Two = std::array<std::string_view, 2>;
constexpr Two kDropFrames = {"item.drop0", "item.drop1"};
constexpr Two kGoalFrames = {"item.goal0", "item.goal1"};
constexpr Two kShotFrames = {"shot0", "shot1"};
constexpr Two kDartFrames = {"dart0", "dart1"};
constexpr Two kDartDownFrames = {"dart.v0", "dart.v1"};
constexpr Two kWalkerFrames = {"walker0", "walker1"};
constexpr Two kFlyerFrames = {"flyer0", "flyer1"};
constexpr Two kChargerFrames = {"charger0", "charger1"};
constexpr Two kChargingFrames = {"charger.run0", "charger.run1"};
constexpr Two kGuardFrames = {"guard0", "guard1"};
constexpr Two kTeleportFrames = {"teleport0", "teleport1"};
constexpr Two kWandererFrames = {"wanderer0", "wanderer1"};
constexpr Two kChallengerFrames = {"wanderer.level0", "wanderer.level1"};
constexpr std::string_view kStarFrames[] = {"stars0", "stars1", "stars2"};

// A frame for each key colour, as "<base><colour>".
using ByColour = std::array<std::string, kKeyColors>;
ByColour framesByColour(const char *base) {
    ByColour out;
    for (int c = 0; c < kKeyColors; ++c)
        out[size_t(c)] = std::string(base) + kKeyColorNames[c];
    return out;
}
const ByColour kKeyFrames = framesByColour("item.key.");
const ByColour kHolderFrames = framesByColour("holder.");
const ByColour kEmptyHolderFrames = framesByColour("holder.empty.");

std::string_view pointsFrame(int value) {
    switch (value) {
    case 100:
        return "item.100";
    case 200:
        return "item.200";
    case 500:
        return "item.500";
    case 1000:
        return "item.1000";
    case 2000:
        return "item.2000";
    case 5000:
        return "item.5000";
    default:
        return {};
    }
}

} // namespace

std::string_view boostFrame(int boost) {
    static const std::array<std::string, kBoosts> kFrames = [] {
        std::array<std::string, kBoosts> out;
        for (int i = 0; i < kBoosts; ++i)
            out[size_t(i)] = std::string("item.boost.") + kBoostNames[i];
        return out;
    }();
    return boost > kBoostNone && boost <= kBoosts ? std::string_view(kFrames[size_t(boost - 1)]) : std::string_view();
}

std::string weaponFrame(const Weapon &weapon, bool item, uint64_t ticks) {
    const std::string look = kWeaponLookNames[std::clamp(weapon.looks, 0, kWeaponLooks - 1)];
    if (item)
        return "item.weapon." + look;
    // The blaster's look is the blaster's own shot.
    const std::string base = weapon.looks == 0 ? "shot" : "shot." + look;
    return base + std::to_string(ticks / 4 % 2);
}

std::string_view itemFrame(ItemUse use) {
    static const std::array<std::string, kItemUses> kFrames = [] {
        std::array<std::string, kItemUses> out;
        for (int i = 0; i < kItemUses; ++i)
            out[size_t(i)] = std::string("item.carry.") + kItemUseNames[i];
        return out;
    }();
    return kFrames[size_t(std::clamp(int(use), 0, kItemUses - 1))];
}

std::string_view actorFrame(const Actor &a, uint64_t ticks) {
    const auto two = [&](const Two &frames, int every) { return frames[size_t(ticks / uint64_t(every) % 2)]; };
    const auto colour = [](int c) { return size_t(std::clamp(c, 0, kKeyColors - 1)); };
    switch (a.type) {
    case ActorType::kItem:
        switch (ItemKind(a.kind)) {
        case ItemKind::kPoints:
            return pointsFrame(a.value);
        case ItemKind::kDrop:
            return two(kDropFrames, 12);
        case ItemKind::kLife:
            return "item.life";
        case ItemKind::kAmmo:
            return "item.ammo";
        case ItemKind::kKey:
            return kKeyFrames[colour(a.value)];
        case ItemKind::kGoal:
            return two(kGoalFrames, 15);
        case ItemKind::kAbility:
            return a.value == kAbilityPogo    ? "item.ability.pogo"
                   : a.value == kAbilityShoot ? "item.ability.shoot"
                                              : "item.ability.swim";
        case ItemKind::kHealth:
            return "item.health";
        case ItemKind::kHealthUp:
            return "item.health_up";
        case ItemKind::kWeapon:
            return "item.weapon.blaster";
        case ItemKind::kBoost:
            return boostFrame(a.value);
        case ItemKind::kCarried:
            return itemFrame(ItemUse::kBomb);
        case ItemKind::kLetter:
            return "item.letter";
        }
        return {};
    case ActorType::kCrate:
        return "crate";
    case ActorType::kBox:
        // Opened and gone, its pieces are drawn over the tiles.
        return a.on ? "box" : a.value == 1 ? "box.empty" : "";
    case ActorType::kBomb:
        // Its spark blinks quicker in its last second.
        return a.timer > kTicksPerSecond ? two({"bomb0", "bomb1"}, 15) : two({"bomb0", "bomb1"}, 4);
    case ActorType::kShot:
        return two(kShotFrames, 4);
    case ActorType::kDart:
        return a.dy != 0 ? two(kDartDownFrames, 6) : two(kDartFrames, 6);
    case ActorType::kZap:
        return a.timer > 5 ? "zap0" : "zap1";
    case ActorType::kWalker:
        return a.state == kStunned ? "walker.stun" : two(kWalkerFrames, 8);
    case ActorType::kHopper:
        return a.state == kStunned ? "hopper.stun" : a.ground ? "hopper0" : "hopper1";
    case ActorType::kFlyer:
        return a.state == kStunned ? "flyer.stun" : two(kFlyerFrames, 6);
    case ActorType::kCharger:
        return a.state == kStunned    ? "charger.stun"
               : a.state == kCharging ? two(kChargingFrames, 4)
                                      : two(kChargerFrames, 8);
    case ActorType::kDropper:
        return a.state == kStunned                         ? "dropper.stun"
               : a.state == kHanging || a.state == kRising ? "dropper0"
                                                           : "dropper1";
    case ActorType::kGuard:
        return a.state == kPaused ? "guard0" : two(kGuardFrames, 8);
    case ActorType::kShooter:
        return a.dy < 0 ? "shooter.up" : a.dy > 0 ? "shooter.down" : "shooter";
    case ActorType::kPlatform:
        return "platform";
    case ActorType::kFallPlatform:
        return "fallplat";
    case ActorType::kSwitch:
        return a.on && !blinkedOff(a.timer) ? "switch.on" : "switch.off";
    case ActorType::kPlate:
        return a.on || (a.timer > 0 && !blinkedOff(a.timer)) ? "plate.down" : "plate.up";
    case ActorType::kHolder:
        return a.on ? kHolderFrames[colour(a.kind)] : kEmptyHolderFrames[colour(a.kind)];
    case ActorType::kCheckpoint:
        return a.on ? "checkpoint.on" : "checkpoint.off";
    case ActorType::kSign:
        return "sign";
    case ActorType::kExit:
        return a.on ? "" : "exit";
    case ActorType::kEntrance:
        return a.on ? "entrance" : "entrance.done";
    case ActorType::kTeleport:
        return two(kTeleportFrames, 10);
    case ActorType::kWanderer: {
        const bool level = !a.text.empty();
        const size_t step = a.speed > 0 && (a.dx != 0 || a.dy != 0) ? size_t(ticks / 8 % 2) : 0;
        return level ? kChallengerFrames[step] : kWandererFrames[step];
    }
    case ActorType::kBlocker:
        return "blocker";
    default:
        return {};
    }
}

std::string enemyFrame(const Actor &a, const EnemyType &type, const Art &art, uint64_t ticks) {
    const std::string &sprite = type.spriteName();
    const std::string first = sprite + "0";
    if (art.ownFrame(first)) {
        const std::string other = a.state == kStunned ? sprite + ".stun" : ticks / 8 % 2 ? sprite + "1" : first;
        return art.ownFrame(other) ? other : first;
    }
    Actor look = a;
    look.type = ActorType(int(ActorType::kWalker) + std::clamp(type.looks, 0, kEnemyLooks - 1));
    if (look.type == ActorType::kGuard && a.speed > 0)
        look.state = kPaused;
    look.dy = type.shoot > 0 && type.aim == EnemyAim::kUp ? -1 : type.shoot > 0 && type.aim == EnemyAim::kDown ? 1 : 0;
    return std::string(actorFrame(look, ticks));
}

std::string enemyIcon(const EnemyType &type, const Art &art) {
    const std::string first = type.spriteName() + "0";
    if (art.ownFrame(first))
        return first;
    const std::string look = kEnemyLookNames[std::clamp(type.looks, 0, kEnemyLooks - 1)];
    if (look == "shooter" && type.shoot > 0 && (type.aim == EnemyAim::kUp || type.aim == EnemyAim::kDown))
        return type.aim == EnemyAim::kUp ? "shooter.up" : "shooter.down";
    const ObjectSpec *spec = findObjectSpec(look);
    return spec ? spec->icon : "";
}

std::string playerFrame(const Player &p) {
    const auto two = [&](const char *base, int count) { return std::string(base) + char('0' + count % 2); };
    switch (p.state) {
    case PlayerState::kGround:
        if (p.shootTicks > 0)
            return p.shootDir < 0 ? "player.shootup" : "player.shoot";
        if (p.vx != 0)
            return std::string("player.walk") + char('0' + p.walkTicks / 6 % 4);
        if (p.lookTicks <= -20)
            return "player.lookup";
        if (p.lookTicks >= 20)
            return "player.lookdown";
        return "player.stand";
    case PlayerState::kAir:
        if (p.shootTicks > 0)
            return p.shootDir < 0 ? "player.shootup" : p.shootDir > 0 ? "player.shootdown" : "player.shoot";
        return p.vy < 0 ? "player.jump" : "player.fall";
    case PlayerState::kPogo:
        if (p.shootTicks > 0)
            return p.shootDir < 0 ? "player.shootup" : p.shootDir > 0 ? "player.shootdown" : "player.shoot";
        return p.vy < 0 ? "player.pogo1" : "player.pogo0";
    case PlayerState::kPole:
        if (p.shootTicks > 0)
            return p.shootDir < 0 ? "player.shootup" : p.shootDir > 0 ? "player.shootdown" : "player.poleshoot";
        return two("player.pole", p.walkTicks / 8);
    case PlayerState::kHang:
        return "player.hang";
    case PlayerState::kLadder:
        if (p.shootTicks > 0)
            return p.shootDir < 0 ? "player.shootup" : p.shootDir > 0 ? "player.shootdown" : "player.poleshoot";
        return two("player.ladder", p.walkTicks / 8);
    case PlayerState::kCling:
        return "player.cling";
    case PlayerState::kRope:
        return two("player.pole", p.walkTicks / 8);
    case PlayerState::kClimb:
        return p.stateTicks < 12 ? "player.climb0" : "player.climb1";
    case PlayerState::kDoor:
        return "player.back";
    case PlayerState::kWarp:
        return p.stateTicks < kWarpTicks / 2 ? "player.back" : "player.stand";
    case PlayerState::kDead:
        return p.fell ? "" : two("player.die", p.stateTicks / 8);
    case PlayerState::kMap: {
        const char *way = p.mapDy > 0 && p.mapDx == 0   ? "player.map.down"
                          : p.mapDy < 0 && p.mapDx == 0 ? "player.map.up"
                                                        : "player.map.side";
        return two(way, p.walkTicks / 8);
    }
    }
    return {};
}

namespace {

bool drawnBehind(ActorType type) {
    switch (type) {
    case ActorType::kExit:
    case ActorType::kCheckpoint:
    case ActorType::kSign:
    case ActorType::kSwitch:
    case ActorType::kPlate:
    case ActorType::kHolder:
    case ActorType::kEntrance:
    case ActorType::kTeleport:
    case ActorType::kShooter:
    case ActorType::kPlatform:
    case ActorType::kFallPlatform:
        return true;
    default:
        return false;
    }
}

// A crackling line, a little different each tick.
void drawBeam(Surface &s, const Box &beam, int camX, int camY, uint64_t ticks) {
    const bool across = beam.right - beam.left > beam.bottom - beam.top;
    const int x0 = pixels(beam.left) - camX;
    const int y0 = pixels(beam.top) - camY;
    const int x1 = pixels(beam.right) - camX;
    const int y1 = pixels(beam.bottom) - camY;
    const int length = across ? x1 - x0 : y1 - y0;
    int last = 0;
    for (int i = 0; i <= length; i += 4) {
        const uint32_t h = uint32_t(i) * 2654435761u ^ uint32_t(ticks / 2) * 40503u;
        const int jitter = int(h >> 29) - 4 + 1;
        const Color bright = {255, 255, 255};
        const Color glow = {85, 255, 255};
        if (across) {
            const int mid = (y0 + y1) / 2;
            canvas::line(s, x0 + i - 4, mid + last, x0 + i, mid + jitter, glow);
            canvas::line(s, x0 + i - 4, mid + last / 2, x0 + i, mid + jitter / 2, bright);
        } else {
            const int mid = (x0 + x1) / 2;
            canvas::line(s, mid + last, y0 + i - 4, mid + jitter, y0 + i, glow);
            canvas::line(s, mid + last / 2, y0 + i - 4, mid + jitter / 2, y0 + i, bright);
        }
        last = jitter;
    }
}

// A bomb's blast: a ball of fire as far as it reached, white in the middle, shrinking to an orange ring as it goes.
void drawBlast(Surface &s, const Actor &a, int camX, int camY) {
    const int reach = std::max(1, pixels(a.value));
    const int cx = pixels(a.x) - camX;
    const int cy = pixels(a.y - a.height / 2) - camY;
    // The fire fills less of its reach as it dies away: its inner edge moves out.
    const int hole = reach * std::max(0, kBlastTicks / 2 - a.timer) / (kBlastTicks / 2);
    for (int dy = -reach; dy <= reach; ++dy) {
        if (cy + dy < 0 || cy + dy >= s.h)
            continue;
        for (int dx = -reach; dx <= reach; ++dx) {
            const int d2 = dx * dx + dy * dy;
            if (d2 > reach * reach || d2 < hole * hole || cx + dx < 0 || cx + dx >= s.w)
                continue;
            // In rings by how far from the middle, each ring a little ragged.
            const int ring = d2 * 4 / (reach * reach) + int((uint32_t(dx * 7 + dy * 13) * 2654435761u) >> 31);
            const Color c = ring <= 1 ? Color{255, 255, 170} : ring <= 2 ? Color{255, 255, 85} : Color{255, 170, 0};
            canvas::fill(s, cx + dx, cy + dy, 1, 1, c);
        }
    }
}

// A rope, from where it hangs to its end as it swings: twisted strands, two pixels wide, and a knot at the end.
void drawRope(Surface &s, const Actor &a, int camX, int camY) {
    const int x0 = pixels(a.homeX) - camX;
    const int y0 = pixels(a.homeY) - camY;
    int ex = 0;
    int ey = 0;
    ropePoint(a, a.height, ex, ey);
    const int x1 = pixels(ex) - camX;
    const int y1 = pixels(ey) - camY;
    canvas::line(s, x0, y0, x1, y1, {170, 85, 0});
    canvas::line(s, x0 + 1, y0, x1 + 1, y1, {255, 170, 85});
    canvas::fill(s, x1 - 1, y1 - 1, 3, 3, {170, 85, 0});
}

// A crusher: a steel block, riveted, a band of warning stripes along its bottom.
void drawCrusher(Surface &s, const Actor &a, int camX, int camY) {
    const Box box = a.box();
    const int x = pixels(box.left) - camX;
    const int y = pixels(box.top) - camY;
    const int w = pixels(box.right) - pixels(box.left);
    const int h = pixels(box.bottom) - pixels(box.top);
    canvas::fill(s, x, y, w, h, {85, 85, 100});
    canvas::frame(s, x, y, w, h, {0, 0, 0});
    canvas::frame(s, x + 1, y + 1, w - 2, h - 2, {150, 150, 165});
    for (int ry = y + 4; ry + 2 <= y + h - 8; ry += 8)
        for (int rx = x + 4; rx + 2 <= x + w - 3; rx += 8)
            canvas::fill(s, rx, ry, 2, 2, {40, 40, 50});
    const int band = std::min(5, h / 3);
    for (int i = 0; i < w - 2; ++i)
        canvas::fill(s, x + 1 + i, y + h - 1 - band, 1, band, (i / 4) % 2 == 0 ? Color{255, 255, 85} : Color{0, 0, 0});
}

// A rising liquid, from its top to its area's bottom: water seen through, lava not, its surface waving.
void drawLiquid(Surface &s, const Actor &a, int camX, int camY, uint64_t ticks) {
    const Box box = a.box();
    const int top = pixels(a.homeY) - camY;
    const int bottom = pixels(box.bottom) - camY;
    const int left = pixels(box.left) - camX;
    const int w = pixels(box.right) - pixels(box.left);
    if (bottom <= top)
        return;
    const bool lava = a.kind == 1;
    const Color body = lava ? Color{200, 60, 20} : Color{40, 100, 230};
    const Color edge = lava ? Color{255, 200, 60} : Color{170, 220, 255};
    canvas::shade(s, left, top + 1, w, bottom - top - 1, body, lava ? 230 : 110);
    // The surface a pixel up or down in runs of 4 that move along.
    for (int i = 0; i < w; ++i) {
        const int up = (uint64_t(i) + ticks / 6) / 4 % 2 == 0 ? 0 : 1;
        canvas::fill(s, left + i, top + up, 1, bottom - top > 1 ? 2 - up : 1, edge);
    }
}

// A device drawn to fill its area: a panel of lights blinking while it works, dark and smoking once destroyed, white
// a moment when hit.
void drawDevice(Surface &s, const Actor &a, int camX, int camY, uint64_t ticks) {
    const Box box = a.box();
    const int x = pixels(box.left) - camX;
    const int y = pixels(box.top) - camY;
    const int w = pixels(box.right) - pixels(box.left);
    const int h = pixels(box.bottom) - pixels(box.top);
    if (!a.on) {
        canvas::fill(s, x, y + h / 3, w, h - h / 3, {40, 40, 40});
        canvas::frame(s, x, y + h / 3, w, h - h / 3, {85, 85, 85});
        canvas::line(s, x + 2, y + h / 3 + 2, x + w / 2, y + h - 3, {0, 0, 0});
        canvas::line(s, x + w - 3, y + h / 3 + 3, x + w / 2 + 2, y + h - 2, {0, 0, 0});
        // A wisp of smoke rising from its middle, and starting again.
        const int rise = int(ticks / 4 % uint64_t(std::max(4, h / 2)));
        canvas::fill(s, x + w / 2 - 1 + int(ticks / 16 % 3) - 1, y + h / 3 - rise, 3, 2, {170, 170, 170});
        return;
    }
    canvas::fill(s, x, y, w, h, {85, 85, 85});
    canvas::frame(s, x, y, w, h, {0, 0, 0});
    canvas::frame(s, x + 1, y + 1, w - 2, h - 2, {170, 170, 170});
    canvas::fill(s, x + 3, y + 3, w - 6, std::max(2, h / 3), {0, 0, 170});
    // A row of lights each 4 pixels, lit in a run that moves along.
    for (int lx = x + 4, i = 0; lx + 2 <= x + w - 4; lx += 4, ++i) {
        const bool lit = (uint64_t(i) + ticks / 10) % 3 == 0;
        canvas::fill(s, lx, y + 4, 2, 2, lit ? Color{255, 255, 85} : Color{170, 85, 0});
    }
    // A vent across its lower part.
    for (int vy = y + h / 2 + 2; vy < y + h - 3; vy += 3)
        canvas::fill(s, x + 4, vy, w - 8, 1, {0, 0, 0});
    if (a.timer > 0)
        canvas::shade(s, x, y, w, h, {255, 255, 255}, 160);
}

// An opened box breaking apart: its four quarters thrown out and falling, gone by the end of kBoxBreakTicks.
void drawBoxPieces(Surface &s, const Art &art, const Actor &a, int camX, int camY) {
    const image::Image *image = nullptr;
    const SpriteFrame *f = art.frame("box", &image);
    if (!f)
        return;
    const int t = kBoxBreakTicks - a.timer;
    const int left = pixels(a.x) - camX - f->handleX;
    const int top = pixels(a.y) - camY - f->handleY;
    const int halfW = f->w / 2;
    const int halfH = f->h / 2;
    for (int q = 0; q < 4; ++q) {
        const int side = q % 2 ? 1 : -1;
        const int dx = side * t * (q / 2 ? 1 : 2) / 2;
        const int dy = t * t / 12 - t * (q / 2 ? 1 : 2) / 2;
        canvas::picture(s, *image, f->x + (q % 2) * halfW, f->y + (q / 2) * halfH, halfW, halfH,
                        left + (q % 2) * halfW + dx, top + (q / 2) * halfH + dy);
    }
}

// A key colour's symbol centred on (cx, cy), with a black edge, over a game's own art, which may tell its colours
// apart by nothing else; `hollow` (an empty holder's) its outline alone, as the engine's own empty holders have it.
void drawKeySymbol(Surface &s, int colour, int cx, int cy, bool hollow) {
    const Color light = artColor("RBGY"[colour]);
    const Color black = artColor('k');
    const auto in = [&](int x, int y) { return inKeySymbol(colour, x, y); };
    const int left = cx - kKeySymbolSize / 2;
    const int top = cy - kKeySymbolSize / 2;
    for (int y = -1; y <= kKeySymbolSize; ++y)
        for (int x = -1; x <= kKeySymbolSize; ++x) {
            const bool inner = in(x - 1, y) && in(x + 1, y) && in(x, y - 1) && in(x, y + 1);
            if (in(x, y))
                canvas::fill(s, left + x, top + y, 1, 1, hollow && inner ? black : light);
            else if (in(x - 1, y) || in(x + 1, y) || in(x, y - 1) || in(x, y + 1) || in(x - 1, y - 1) ||
                     in(x + 1, y - 1) || in(x - 1, y + 1) || in(x + 1, y + 1))
                canvas::fill(s, left + x, top + y, 1, 1, black);
        }
}

void drawActor(Surface &s, const Art &art, const Project &project, const Actor &a, uint64_t ticks, int camX, int camY,
               bool keySymbols) {
    std::string own;
    int scale = 1;
    if (a.type == ActorType::kEnemy && a.kind >= 0 && size_t(a.kind) < project.enemies.size()) {
        // Drawn as its phase's type, at its own type's size; one carried has no phases.
        const EnemyType &type = project.enemies[size_t(a.kind)];
        own = enemyFrame(a, a.state == kAttached ? type : enemyPhase(project, type, a.health), art, ticks);
        scale = std::clamp(type.scale, 1, 4);
    }
    // A game's weapon's shot and pickup look as it says.
    const bool weapon =
        (a.type == ActorType::kShot || (a.type == ActorType::kItem && ItemKind(a.kind) == ItemKind::kWeapon));
    const int kind = a.type == ActorType::kShot ? a.kind : a.value;
    if (weapon && kind >= 0 && size_t(kind) < project.weapons.size())
        own = weaponFrame(project.weapons[size_t(kind)], a.type == ActorType::kItem, ticks);
    // An item to carry looks as its use.
    if (a.type == ActorType::kItem && ItemKind(a.kind) == ItemKind::kCarried && a.value >= 0 &&
        size_t(a.value) < project.items.size())
        own = itemFrame(project.items[size_t(a.value)].use);
    // In a shut box, it isn't seen.
    if (a.type == ActorType::kItem && a.state == kItemInBox)
        return;
    std::string_view name = a.type == ActorType::kEnemy || !own.empty() ? std::string_view(own) : actorFrame(a, ticks);
    if (name.empty())
        return;
    // A game with its own empty holder, but none for the colour, has it for every colour.
    const bool holder = a.type == ActorType::kHolder;
    if (holder && !a.on && !art.ownFrame(name) && art.ownFrame("holder.empty"))
        name = "holder.empty";
    const image::Image *image = nullptr;
    const SpriteFrame *f = art.frame(name, &image);
    if (!f)
        return;
    int y = a.y;
    // The small ones are placed by their middle.
    if (a.type == ActorType::kShot || a.type == ActorType::kDart || a.type == ActorType::kZap)
        y -= a.height / 2;
    const bool flip = a.type == ActorType::kShooter ? a.dx < 0 : a.dir < 0;
    // A box just hit shakes.
    const int shake = a.type == ActorType::kBox && a.on && a.timer > 0 ? (a.timer % 4 < 2 ? 1 : -1) : 0;
    const int left = pixels(a.x) - camX - (flip ? f->w - f->handleX : f->handleX) * scale + shake;
    const int top = pixels(y) - camY - f->handleY * scale;
    canvas::picture(s, *image, f->x, f->y, f->w, f->h, left, top, flip, scale);
    if (a.state == kStunned &&
        (a.type == ActorType::kWalker || a.type == ActorType::kHopper || a.type == ActorType::kFlyer ||
         a.type == ActorType::kCharger || a.type == ActorType::kDropper || a.type == ActorType::kEnemy))
        drawSprite(s, art, kStarFrames[ticks / 6 % 3], pixels(a.x) - camX, pixels(a.y - a.height) - camY - 1);
    // A letter's own, on whatever its frame is.
    if (a.type == ActorType::kItem && ItemKind(a.kind) == ItemKind::kLetter && !a.text.empty())
        canvas::text(s, left + (f->w - canvas::textWidth(a.text)) / 2, top + (f->h - 7) / 2, a.text, {0, 0, 0});
    // The engine's own gems and holders have their symbols drawn in.
    const bool key = a.type == ActorType::kItem && ItemKind(a.kind) == ItemKind::kKey;
    if (keySymbols && (key || holder) && art.ownFrame(name))
        drawKeySymbol(s, std::clamp(key ? a.value : a.kind, 0, kKeyColors - 1), left + f->w / 2, top + f->h / 2,
                      holder && !a.on);
}

// A layer's top left where its screen is, as far from where the tiles' would be as its speed is from theirs; then
// repeated over `s` as it says. The screen's at (sx, sy) in `s`, and sh high.
void drawBackdrop(Surface &s, const Art &art, const Backdrop &b, const Camera &camera, int levelH, int sx, int sy,
                  int sh) {
    const image::Image *back = art.backdrop(b.file);
    if (!back || back->w <= 0 || back->h <= 0)
        return;
    const int left = sx - camera.x * b.speed / 100;
    const int top =
        sy + b.y + (b.bottom ? sh + (levelH - camera.y - sh) * b.vspeed / 100 - back->h : -(camera.y * b.vspeed / 100));
    const bool across = b.repeat != BackdropRepeat::kNone;
    const bool down = b.repeat == BackdropRepeat::kBoth;
    const int ox = across ? left % back->w : left;
    const int oy = down ? top % back->h : top;
    for (int y = down && oy > 0 ? oy - back->h : oy; y < s.h; y += back->h) {
        for (int x = across && ox > 0 ? ox - back->w : ox; x < s.w; x += back->w) {
            canvas::picture(s, *back, 0, 0, back->w, back->h, x, y);
            if (!across)
                break;
        }
        if (!down)
            break;
    }
}

} // namespace

void drawBackdrops(Surface &s, const Art &art, const Level &level, const Camera &camera) {
    drawBackdrops(s, art, level, camera, 0, 0, s.h);
}

void drawBackdrops(Surface &s, const Art &art, const Level &level, const Camera &camera, int screenX, int screenY,
                   int screenH) {
    for (const Backdrop &b : level.backdrops)
        drawBackdrop(s, art, b, camera, level.height * kTileSize, screenX, screenY, screenH);
}

std::vector<Light> worldLights(const World &world, const TileSet &tiles, const Camera &camera, int viewW, int viewH) {
    std::vector<Light> lights;
    const int light = world.level().effects.light;
    for (int i = 0; i < world.players() && light > 0; ++i) {
        const Player &p = world.player(i);
        if (!p.out)
            lights.push_back({pixels(p.x) - camera.x, pixels(p.y - kPlayerHeight / 2) - camera.y, light});
    }
    // The objects' as they are now: a light a switch names by its actor, the rest as the level has them, none the
    // difficulty leaves out; then the platforms' lamps where the platforms have got to.
    const Level &level = world.level();
    std::vector<const Actor *> actorOf(level.objects.size(), nullptr);
    for (const Actor &a : world.actors())
        if (a.alive && a.object >= 0 && size_t(a.object) < actorOf.size())
            actorOf[size_t(a.object)] = &a;
    std::vector<Light> objects;
    for (size_t i = 0; i < level.objects.size(); ++i) {
        const LevelObject &o = level.objects[i];
        const Actor *a = actorOf[i];
        const bool lit = a && a->type == ActorType::kLight ? a->on : objectProp(o, "on") != "off";
        if (o.type == "light" && lit && objectAtSkill(o, world.skill()))
            objects.push_back({o.x * kTileSize + kTileSize / 2, o.y * kTileSize + kTileSize / 2,
                               std::clamp(objectNumber(o, "radius", 48), 8, kMaxLight)});
    }
    for (size_t i = 0; i < level.objects.size(); ++i)
        if (const Actor *a = actorOf[i]; a && a->type == ActorType::kPlatform)
            if (const int radius = objectNumber(level.objects[i], "light"); radius > 0)
                objects.push_back({pixels(a->x), pixels(a->y - a->height / 2), radius});
    for (Light l : levelLights(level, tiles, camera.x, camera.y, viewW, viewH, &objects)) {
        if (int(lights.size()) == kMaxLights)
            break;
        l.x -= camera.x;
        l.y -= camera.y;
        lights.push_back(l);
    }
    return lights;
}

void drawWorld(Surface &s, const World &world, const Art &art, const Camera &camera, bool keySymbols, Effects effects) {
    const Level &level = world.level();
    const TileSet &tiles = art.tiles();
    const uint64_t ticks = world.ticks();
    canvas::fill(s, 0, 0, s.w, s.h, level.sky);
    drawBackdrops(s, art, level, camera);
    const auto weather = [&] {
        drawWeather(s, level.effects.weather,
                    weatherIn(level.effects, levelSeed(world.file()), ticks, camera.x, camera.y, s.w, s.h, effects));
    };
    if (level.effects.behind)
        weather();
    const int tx0 = floorDiv(camera.x, kTileSize);
    const int ty0 = floorDiv(camera.y, kTileSize);
    const int tx1 = floorDiv(camera.x + s.w - 1, kTileSize);
    const int ty1 = floorDiv(camera.y + s.h - 1, kTileSize);
    const auto tilesPass = [&](bool front) {
        for (int ty = std::max(ty0, 0); ty <= std::min(ty1, level.height - 1); ++ty)
            for (int tx = std::max(tx0, 0); tx <= std::min(tx1, level.width - 1); ++tx)
                for (int p = 0; p < kPlanes; ++p) {
                    const uint16_t t = level.tile(Plane(p), tx, ty);
                    if (t == 0 || tiles.at(t).front != front)
                        continue;
                    drawTile(s, tiles, animatedTile(tiles, t, ticks), tx * kTileSize - camera.x,
                             ty * kTileSize - camera.y);
                }
    };
    tilesPass(false);

    // Whether a box, in pixels, comes within `margin` of the view.
    const auto near = [&](int left, int top, int right, int bottom, int margin) {
        return right + margin >= camera.x && left - margin < camera.x + s.w && bottom + margin >= camera.y &&
               top - margin < camera.y + s.h;
    };
    // Any frame's pixels, and the stars over a stunned one's head, are within reach of its handle, which is
    // between the actor's feet and the top of its box; a key symbol drawn over one spreads past its middle.
    const int reach = art.reach() + kKeySymbolSize;
    const auto inView = [&](const Actor &a) {
        const int x = pixels(a.x);
        return near(x, pixels(a.y - a.height) - 1, x, pixels(a.y), reach);
    };
    const auto &actors = world.actors();
    for (const Actor &a : actors)
        if (a.alive && drawnBehind(a.type) && inView(a))
            drawActor(s, art, world.project(), a, ticks, camera.x, camera.y, keySymbols);
    for (const Actor &a : actors)
        if (a.alive && a.type == ActorType::kDevice) {
            const Box box = a.box();
            if (near(pixels(box.left), pixels(box.top), pixels(box.right), pixels(box.bottom), 8))
                drawDevice(s, a, camera.x, camera.y, ticks);
        }
    for (const Actor &a : actors)
        if (a.alive && a.type == ActorType::kCrusher) {
            const Box box = a.box();
            if (near(pixels(box.left), pixels(box.top), pixels(box.right), pixels(box.bottom), 0))
                drawCrusher(s, a, camera.x, camera.y);
        }
    for (const Actor &a : actors)
        if (a.alive && a.type == ActorType::kRope) {
            const Box box = a.box();
            if (near(pixels(box.left), pixels(box.top), pixels(box.right), pixels(box.bottom), 2))
                drawRope(s, a, camera.x, camera.y);
        }
    // A beam's zigzag goes a few pixels past its box.
    for (const Actor &a : actors)
        if (a.alive && a.type == ActorType::kZapper && world.zapperLit(a)) {
            const Box beam = World::beamBox(a);
            if (near(pixels(beam.left), pixels(beam.top), pixels(beam.right), pixels(beam.bottom), 8))
                drawBeam(s, beam, camera.x, camera.y, ticks);
        }
    for (const Actor &a : actors)
        if (a.alive && !drawnBehind(a.type) && a.type != ActorType::kZap && a.type != ActorType::kPopup && inView(a))
            drawActor(s, art, world.project(), a, ticks, camera.x, camera.y, keySymbols);

    // The second first, so that the first is in front where they meet.
    for (int i = world.players() - 1; i >= 0; --i) {
        const Player &p = world.player(i);
        const std::string frame = playerFrame(p);
        // Blinking, 4 ticks on and 4 off, while nothing that moves can kill them.
        const bool blinkedOut = p.safeTicks / 4 % 2 == 1;
        if (frame.empty() || blinkedOut || p.out)
            continue;
        const bool flip = p.state == PlayerState::kMap ? p.mapDx < 0 : p.dir < 0;
        if (i == 0)
            drawSprite(s, art, frame, pixels(p.x) - camera.x, pixels(p.y) - camera.y, flip);
        else
            drawSecondPlayer(s, art, frame, pixels(p.x) - camera.x, pixels(p.y) - camera.y, flip);
    }

    tilesPass(true);
    // A game's own door tiles, which the engine can't see into, have the symbol on each tile while shut.
    const bool doorSymbols = keySymbols && art.ownTiles();
    for (const Actor &a : actors) {
        if (!a.alive)
            continue;
        if (doorSymbols && a.type == ActorType::kDoor && a.on && a.kind >= 0 && a.kind < kKeyColors) {
            const Box box = a.box();
            for (int ty = 0; ty < a.areaH; ++ty)
                for (int tx = 0; tx < a.areaW; ++tx) {
                    const int x = pixels(box.left) + tx * kTileSize - camera.x + kTileSize / 2;
                    const int y = pixels(box.top) + ty * kTileSize - camera.y + kTileSize / 2;
                    if (x > -kTileSize && x < s.w + kTileSize && y > -kTileSize && y < s.h + kTileSize)
                        drawKeySymbol(s, a.kind, x, y, false);
                }
        }
        if (a.type == ActorType::kZap && inView(a))
            drawActor(s, art, world.project(), a, ticks, camera.x, camera.y, keySymbols);
        if (a.type == ActorType::kBlast)
            drawBlast(s, a, camera.x, camera.y);
        if (a.type == ActorType::kBox && !a.on && a.value == 0 && a.timer > 0 && inView(a))
            drawBoxPieces(s, art, a, camera.x, camera.y);
        if (a.type == ActorType::kPiece && a.value > 0 && a.value < tiles.count() && inView(a)) {
            const int across = std::max(1, tiles.image.w / kTileSize);
            const int half = kTileSize / 2;
            canvas::picture(s, tiles.image, (a.value % across) * kTileSize + (a.kind % 2) * half,
                            (a.value / across) * kTileSize + (a.kind / 2) * half, half, half,
                            pixels(a.x - a.halfWidth) - camera.x, pixels(a.y - a.height) - camera.y);
        }
        if (a.type == ActorType::kSecret && a.timer > 0) {
            // A found secret's tiles fade in steps, the last step going as it ends.
            const int shown = (a.timer * 4 + kSecretFade - 1) / kSecretFade;
            const Box box = a.box();
            size_t i = 0;
            for (int plane = 0; plane < kPlanes; ++plane)
                for (int ty = 0; ty < a.areaH; ++ty)
                    for (int tx = 0; tx < a.areaW; ++tx, ++i) {
                        const uint16_t t = i < a.saved.size() ? a.saved[i] : 0;
                        if (t == 0 || t >= tiles.count())
                            continue;
                        const uint16_t frame = animatedTile(tiles, t, ticks);
                        const int across = std::max(1, tiles.image.w / kTileSize);
                        canvas::faded(s, tiles.image, (frame % across) * kTileSize, (frame / across) * kTileSize,
                                      kTileSize, kTileSize, pixels(box.left) + tx * kTileSize - camera.x,
                                      pixels(box.top) + ty * kTileSize - camera.y, shown);
                    }
        }
        if (a.type == ActorType::kPopup) {
            const std::string points = a.text.empty() ? std::to_string(a.value) : a.text;
            canvas::shadowText(s, pixels(a.x) - camera.x - canvas::textWidth(points) / 2, pixels(a.y) - camera.y - 9,
                               points, {255, 255, 85});
        }
    }
    // Over what's in it, the players too.
    for (const Actor &a : actors)
        if (a.alive && a.type == ActorType::kFlood) {
            const Box box = a.box();
            if (near(pixels(box.left), pixels(a.homeY), pixels(box.right), pixels(box.bottom), 2))
                drawLiquid(s, a, camera.x, camera.y, ticks);
        }
    if (!level.effects.behind)
        weather();
    if (const int dark = world.dark() ? shownDark(level.effects, effects) : 0)
        drawDarkness(s, dark, worldLights(world, tiles, camera, s.w, s.h), 0, 0, s.w, s.h);
    // A teleporter's way: out to black by its half, and back in, the two players going together.
    for (int i = 0; i < world.players(); ++i)
        if (const Player &p = world.player(i); !p.out && p.state == PlayerState::kWarp) {
            const int half = kWarpTicks / 2;
            const int t = std::clamp(p.stateTicks, 0, kWarpTicks);
            canvas::shade(s, 0, 0, s.w, s.h, {0, 0, 0}, (t <= half ? t : kWarpTicks - t) * 255 / half);
            break;
        }
}

void drawBossBar(Surface &s, const World &world, const Camera &camera) {
    const Box view = {camera.x * kUnit, camera.y * kUnit, (camera.x + s.w) * kUnit, (camera.y + s.h) * kUnit};
    const Actor *boss = world.bossIn(view);
    if (!boss)
        return;
    constexpr int kW = 120;
    const int x = (s.w - kW) / 2;
    canvas::fill(s, x - 2, 2, kW + 4, 9, {0, 0, 0});
    canvas::frame(s, x - 2, 2, kW + 4, 9, {170, 170, 170});
    canvas::fill(s, x, 4, kW, 5, {85, 0, 0});
    canvas::fill(s, x, 4, kW * std::clamp(boss->health, 0, boss->maxHealth) / std::max(1, boss->maxHealth), 5,
                 {255, 85, 85});
}

void drawWordStrip(Surface &s, const World &world) {
    // Each word along the bottom, the next above it: its letters taken lit, the rest dim; out of order red, spelt green.
    int y = s.h - 13;
    for (const Actor &word : world.actors()) {
        if (!word.alive || word.type != ActorType::kWord || word.text.empty())
            continue;
        constexpr int kCell = 9;
        const std::vector<std::string> letters = splitLetters(word.text);
        const int w = int(letters.size()) * kCell + 5;
        const int x = (s.w - w) / 2;
        canvas::fill(s, x, y, w, 12, {0, 0, 0});
        canvas::frame(s, x, y, w, 12, {170, 170, 170});
        const std::vector<bool> taken = world.lettersTaken(word);
        for (size_t i = 0; i < letters.size(); ++i) {
            const Color c = !taken[i]         ? Color{85, 85, 85}
                            : word.state != 0 ? Color{255, 85, 85}
                            : !word.on        ? Color{85, 255, 85}
                                              : Color{255, 255, 85};
            canvas::text(s, x + 3 + int(i) * kCell + (kCell - canvas::textWidth(letters[i])) / 2, y + 3, letters[i], c);
        }
        y -= 13;
    }
}

namespace {

// A colour a third as bright, for health lost.
Color darker(Color c) {
    return {uint8_t(c.r / 3), uint8_t(c.g / 3), uint8_t(c.b / 3)};
}

// A heart 7 x 6 pixels with its top left at (x, y): whole, or its outline alone for health lost.
void drawHeart(Surface &s, int x, int y, Color color, bool whole) {
    static const char *const kRows[] = {".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."};
    const Color dark = darker(color);
    for (int j = 0; j < 6; ++j)
        for (int i = 0; i < 7; ++i)
            if (kRows[j][i] == '#') {
                const bool edge = i == 0 || i == 6 || j == 0 || kRows[j][i - 1] != '#' || kRows[j][i + 1] != '#' ||
                                  kRows[j - 1][i] != '#' || (j < 5 && kRows[j + 1][i] != '#');
                canvas::fill(s, x + i, y + j, 1, 1, whole ? color : edge ? color : dark);
            }
}

// A player's health under the score box: a heart each up to 10, else a bar.
void drawHealth(Surface &s, int x, int y, int health, int full, Color color) {
    constexpr int kHearts = 10;
    if (full <= kHearts) {
        for (int i = 0; i < full; ++i)
            drawHeart(s, x + i * 8, y, color, i < health);
        return;
    }
    constexpr int kBarW = 8 * kHearts - 1;
    canvas::fill(s, x, y, kBarW, 6, darker(color));
    canvas::fill(s, x, y, kBarW * std::clamp(health, 0, full) / full, 6, color);
}

} // namespace

void drawScoreBox(Surface &s, const World &world, const Art &art, const Words &words) {
    const Carried &c = world.carried();
    canvas::fill(s, 2, 2, 88, 31, {0, 0, 0});
    canvas::frame(s, 2, 2, 88, 31, {170, 170, 170});
    canvas::fill(s, 5, 5, 82, 11, {85, 0, 0});
    std::string score = std::to_string(c.score);
    if (score.size() < 9)
        score.insert(0, 9 - score.size(), ' ');
    canvas::text(s, 86 - canvas::textWidth(score), 6, score, {255, 85, 85});
    drawSprite(s, art, "item.life", 12, 31);
    canvas::text(s, 21, 20, std::to_string(c.lives), {255, 255, 85});
    // The first player's weapon in hand, and its shots: the blaster's are the ammo.
    const auto shots = [&](int which) {
        const int left = world.shotsOf(which);
        return left < 0 ? std::string("--") : std::to_string(left);
    };
    const Weapon *held = world.weaponOf(0);
    drawSprite(s, art, held ? weaponFrame(*held, true, 0) : "item.ammo", 54, 31);
    canvas::text(s, 62, 20, held ? shots(0) : std::to_string(c.ammo), {255, 255, 85});
    constexpr Color kFirst = {85, 255, 255};
    int bottom = 32;
    if (world.players() == 2) {
        // Under it, who's in the level, in their colours; one who's out greyed.
        canvas::fill(s, 2, 32, 88, 12, {0, 0, 0});
        canvas::frame(s, 2, 32, 88, 12, {170, 170, 170});
        constexpr Color kGone = {85, 85, 85};
        canvas::text(s, 8, 34, words.say("hud.player1"), world.player(0).out ? kGone : kFirst);
        canvas::text(s, 52, 34, words.say("hud.player2"), world.player(1).out ? kGone : secondPlayerColor(kFirst));
        bottom = 43;
    }
    if (world.isMap())
        return;
    // With health, a row for each player, the second's hearts in their colour; with two and the game's weapons,
    // the second's in hand at its end.
    const int full = world.fullHealth();
    const bool secondWeapon = world.players() == 2 && !world.project().weapons.empty();
    if (full > 0 || secondWeapon) {
        const int rows = world.players();
        const int rowH = secondWeapon ? 13 : 10;
        const int w = full > 0 && secondWeapon ? 128 : 88;
        canvas::fill(s, 2, bottom, w, rows * rowH + 3, {0, 0, 0});
        canvas::frame(s, 2, bottom, w, rows * rowH + 3, {170, 170, 170});
        for (int i = 0; i < rows; ++i) {
            const int y = bottom + 3 + i * rowH;
            if (full > 0)
                drawHealth(s, 6, y + (rowH - 7) / 2, world.player(i).health, full,
                           i == 0 ? Color{255, 85, 85} : Color{255, 85, 255});
            if (secondWeapon && i == 1) {
                const Weapon *second = world.weaponOf(1);
                const int x = full > 0 ? 92 : 46;
                drawSprite(s, art, second ? weaponFrame(*second, true, 0) : "item.ammo", x + 7, y + 11);
                canvas::text(s, x + 16, y + 2, shots(1), secondPlayerColor(kFirst));
            }
        }
        bottom += rows * rowH + 2;
    }
    // A boost's frame and its seconds left, for each who has one, blinking in its last two.
    int x = 2;
    for (int i = 0; i < world.players(); ++i) {
        const Player &p = world.player(i);
        if (p.boostTicks <= 0 || boostFrame(p.boost).empty() || p.out)
            continue;
        canvas::fill(s, x, bottom, 40, 18, {0, 0, 0});
        canvas::frame(s, x, bottom, 40, 18, {170, 170, 170});
        const bool shown = p.boostTicks > 2 * kTicksPerSecond || p.boostTicks / 8 % 2 == 0;
        if (shown) {
            drawSprite(s, art, boostFrame(p.boost), x + 10, bottom + 16);
            canvas::text(s, x + 20, bottom + 5, std::to_string((p.boostTicks + kTicksPerSecond - 1) / kTicksPerSecond),
                         i == 0 ? Color{255, 255, 85} : secondPlayerColor(kFirst));
        }
        x += 39;
    }
    // Then each player's item chosen and how many are carried, in a game with items.
    for (int i = 0; i < world.players(); ++i) {
        const ItemType *item = world.itemOf(i);
        if (!item || world.player(i).out)
            continue;
        canvas::fill(s, x, bottom, 40, 18, {0, 0, 0});
        canvas::frame(s, x, bottom, 40, 18, {170, 170, 170});
        drawSprite(s, art, itemFrame(item->use), x + 10, bottom + 16);
        canvas::text(s, x + 20, bottom + 5, std::to_string(c.items[size_t(c.item[size_t(i)])]),
                     i == 0 ? Color{255, 255, 85} : secondPlayerColor(kFirst));
        x += 39;
    }
}

void drawLevelTimer(Surface &s, const World &world) {
    const std::string time = timeText(world.ticks());
    // As wide as the longest time it shows below an hour, so that it doesn't grow as the minutes do.
    const int w = std::max(canvas::textWidth("00:00.00"), canvas::textWidth(time)) + 10;
    const int x = s.w - 2 - w;
    canvas::fill(s, x, 2, w, 13, {0, 0, 0});
    canvas::frame(s, x, 2, w, 13, {170, 170, 170});
    canvas::text(s, x + w - 5 - canvas::textWidth(time), 5, time, {255, 255, 85});
}

void drawCollisionBoxes(Surface &s, const World &world, const Camera &camera) {
    const auto outline = [&](const Box &b, Color c) {
        const int x = pixels(b.left) - camera.x;
        const int y = pixels(b.top) - camera.y;
        canvas::frame(s, x, y, std::max(1, pixels(b.right) - pixels(b.left)),
                      std::max(1, pixels(b.bottom) - pixels(b.top)), c);
    };
    for (const Actor &a : world.actors()) {
        if (!a.alive || a.type == ActorType::kPopup || a.type == ActorType::kPiece || a.type == ActorType::kZap ||
            a.type == ActorType::kBlast || (a.type == ActorType::kItem && a.state == kItemInBox))
            continue;
        const bool harms =
            isEnemyType(a.type) || a.type == ActorType::kDart || (a.type == ActorType::kDevice && a.on && a.value == 1);
        outline(a.box(), harms ? Color{255, 85, 85} : Color{255, 255, 85});
        if (a.type == ActorType::kZapper && world.zapperLit(a))
            outline(World::beamBox(a), {255, 85, 85});
    }
    for (int i = 0; i < world.players(); ++i)
        if (!world.player(i).out)
            outline(world.player(i).box(), {255, 255, 255});
}

} // namespace reluva::platformer
