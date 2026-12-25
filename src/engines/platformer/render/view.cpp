// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/render/view.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "image/image.h"

#include <algorithm>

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

} // namespace

Art::Art() : _tiles(builtinTiles()) {
}

std::vector<std::string> Art::load(const std::filesystem::path &gameDir) {
    std::vector<std::string> problems;
    _dir = gameDir;
    _tiles = builtinTiles();
    _ownTiles = false;
    _tilesProblem.clear();
    _sprites = {};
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
                if (const Error e = parseTileInfo(text, own.info))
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
    image::Image sprites;
    if (readImage(gameDir, "sprites.png", sprites, problem)) {
        std::string text;
        const auto ini = fs::findFile(gameDir, "sprites.ini");
        if (!ini || !readText(*ini, text)) {
            problems.push_back("sprites.png has no sprites.ini to say where its frames are");
        } else if (const Error e = parseSpriteFrames(text, sprites.w, sprites.h, _sprites.frames)) {
            problems.push_back("sprites.ini: " + e.message);
            _sprites.frames.clear();
        } else {
            _sprites.image = std::move(sprites);
        }
    } else if (!problem.empty()) {
        problems.push_back(problem);
    }
    return problems;
}

const SpriteFrame *Art::frame(const std::string &name, const image::Image **image) const {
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

void drawTile(Surface &s, const TileSet &tiles, uint16_t tile, int x, int y, int scale) {
    if (tile == 0 || tile >= tiles.count())
        return;
    const int across = std::max(1, tiles.image.w / kTileSize);
    canvas::picture(s, tiles.image, (tile % across) * kTileSize, (tile / across) * kTileSize, kTileSize, kTileSize, x,
                    y, false, scale);
}

bool drawSprite(Surface &s, const Art &art, const std::string &name, int x, int y, bool flip, int scale) {
    const image::Image *image = nullptr;
    const SpriteFrame *f = art.frame(name, &image);
    if (!f)
        return false;
    const int hx = flip ? f->w - f->handleX : f->handleX;
    canvas::picture(s, *image, f->x, f->y, f->w, f->h, x - hx * scale, y - f->handleY * scale, flip, scale);
    return true;
}

void Camera::follow(const World &world, int viewW, int viewH, bool snap) {
    const Player &p = world.player();
    const Level &level = world.level();
    const int px = pixels(p.x);
    const int py = pixels(p.y);
    if (p.state == PlayerState::kDead && !snap)
        return;
    if (world.isMap()) {
        x = px - viewW / 2;
        y = py - viewH / 2;
    } else {
        // Across, the player stays in the middle fifth; up and down, the
        // view settles on them once they stand, and only a big jump or fall
        // moves it before.
        const int left = viewW * 2 / 5;
        const int right = viewW * 3 / 5;
        if (snap) {
            x = px - viewW / 2;
            y = py - viewH * 3 / 5 + p.look;
        }
        if (px < x + left)
            x = px - left;
        if (px > x + right)
            x = px - right;
        const bool standing = p.state == PlayerState::kGround || p.state == PlayerState::kPole ||
                              p.state == PlayerState::kHang || p.state == PlayerState::kClimb;
        if (standing) {
            const int target = py - viewH * 3 / 5 + p.look;
            const int step = std::max(1, std::abs(target - y) / 6);
            y = y < target ? std::min(y + step, target) : std::max(y - step, target);
        }
        const int head = py - pixels(kPlayerHeight);
        if (head < y + viewH / 5)
            y = head - viewH / 5;
        if (py > y + viewH * 17 / 20)
            y = py - viewH * 17 / 20;
    }
    const int levelW = level.width * kTileSize;
    const int levelH = level.height * kTileSize;
    x = levelW <= viewW ? (levelW - viewW) / 2 : std::clamp(x, 0, levelW - viewW);
    y = levelH <= viewH ? (levelH - viewH) / 2 : std::clamp(y, 0, levelH - viewH);
}

std::string actorFrame(const Actor &a, uint64_t ticks) {
    const auto two = [&](const char *base, int every) {
        return std::string(base) + char('0' + int(ticks / uint64_t(every) % 2));
    };
    switch (a.type) {
    case ActorType::kItem:
        switch (ItemKind(a.kind)) {
        case ItemKind::kPoints:
            return "item." + std::to_string(a.value);
        case ItemKind::kDrop:
            return two("item.drop", 12);
        case ItemKind::kLife:
            return "item.life";
        case ItemKind::kAmmo:
            return "item.ammo";
        case ItemKind::kKey:
            return std::string("item.key.") + kKeyColorNames[std::clamp(a.value, 0, kKeyColors - 1)];
        case ItemKind::kGoal:
            return two("item.goal", 15);
        }
        return {};
    case ActorType::kShot:
        return two("shot", 4);
    case ActorType::kDart:
        return a.dy != 0 ? two("dart.v", 6) : two("dart", 6);
    case ActorType::kZap:
        return a.timer > 5 ? "zap0" : "zap1";
    case ActorType::kWalker:
        return a.state == kStunned ? "walker.stun" : two("walker", 8);
    case ActorType::kHopper:
        return a.state == kStunned ? "hopper.stun" : a.ground ? "hopper0" : "hopper1";
    case ActorType::kFlyer:
        return a.state == kStunned ? "flyer.stun" : two("flyer", 6);
    case ActorType::kCharger:
        return a.state == kStunned ? "charger.stun" : a.state == kCharging ? two("charger.run", 4) : two("charger", 8);
    case ActorType::kDropper:
        return a.state == kStunned                         ? "dropper.stun"
               : a.state == kHanging || a.state == kRising ? "dropper0"
                                                           : "dropper1";
    case ActorType::kGuard:
        return a.state == kPaused ? "guard0" : two("guard", 8);
    case ActorType::kShooter:
        return a.dy < 0 ? "shooter.up" : a.dy > 0 ? "shooter.down" : "shooter";
    case ActorType::kPlatform:
        return "platform";
    case ActorType::kFallPlatform:
        return "fallplat";
    case ActorType::kSwitch:
        return a.on ? "switch.on" : "switch.off";
    case ActorType::kHolder:
        return a.on ? std::string("holder.") + kKeyColorNames[std::clamp(a.kind, 0, kKeyColors - 1)] : "holder.empty";
    case ActorType::kCheckpoint:
        return a.on ? "checkpoint.on" : "checkpoint.off";
    case ActorType::kSign:
        return "sign";
    case ActorType::kExit:
        return "exit";
    case ActorType::kEntrance:
        return a.on ? "entrance" : "entrance.done";
    case ActorType::kTeleport:
        return two("teleport", 10);
    default:
        return {};
    }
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
    case PlayerState::kClimb:
        return p.stateTicks < 12 ? "player.climb0" : "player.climb1";
    case PlayerState::kDoor:
        return "player.back";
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

void drawActor(Surface &s, const Art &art, const Actor &a, uint64_t ticks, int camX, int camY) {
    const std::string name = actorFrame(a, ticks);
    if (name.empty())
        return;
    int y = a.y;
    // The small ones are placed by their middle.
    if (a.type == ActorType::kShot || a.type == ActorType::kDart || a.type == ActorType::kZap)
        y -= a.height / 2;
    const bool flip = a.type == ActorType::kShooter ? a.dx < 0 : a.dir < 0;
    drawSprite(s, art, name, pixels(a.x) - camX, pixels(y) - camY, flip);
    if (a.state == kStunned &&
        (a.type == ActorType::kWalker || a.type == ActorType::kHopper || a.type == ActorType::kFlyer ||
         a.type == ActorType::kCharger || a.type == ActorType::kDropper)) {
        const std::string stars = "stars" + std::to_string(ticks / 6 % 3);
        drawSprite(s, art, stars, pixels(a.x) - camX, pixels(a.y - a.height) - camY - 1);
    }
}

} // namespace

void drawWorld(Surface &s, const World &world, const Art &art, const Camera &camera) {
    const Level &level = world.level();
    const TileSet &tiles = art.tiles();
    const uint64_t ticks = world.ticks();
    canvas::fill(s, 0, 0, s.w, s.h, level.sky);
    if (const image::Image *back = art.backdrop(level.backdrop)) {
        // At half the speed of the level, repeated.
        const int ox = -(camera.x / 2) % back->w;
        const int oy = -(camera.y / 2) % back->h;
        for (int y = oy > 0 ? oy - back->h : oy; y < s.h; y += back->h)
            for (int x = ox > 0 ? ox - back->w : ox; x < s.w; x += back->w)
                canvas::picture(s, *back, 0, 0, back->w, back->h, x, y);
    }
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

    const auto &actors = world.actors();
    for (const Actor &a : actors)
        if (a.alive && drawnBehind(a.type))
            drawActor(s, art, a, ticks, camera.x, camera.y);
    for (const Actor &a : actors)
        if (a.alive && a.type == ActorType::kZapper && world.zapperLit(a))
            drawBeam(s, World::beamBox(a), camera.x, camera.y, ticks);
    for (const Actor &a : actors)
        if (a.alive && !drawnBehind(a.type) && a.type != ActorType::kZap && a.type != ActorType::kPopup)
            drawActor(s, art, a, ticks, camera.x, camera.y);

    const Player &p = world.player();
    const std::string frame = playerFrame(p);
    // Blinking, 4 ticks on and 4 off, while nothing that moves can kill them.
    const bool blinkedOut = p.safeTicks / 4 % 2 == 1;
    if (!frame.empty() && !blinkedOut) {
        const bool flip = p.state == PlayerState::kMap ? p.mapDx < 0 : p.dir < 0;
        drawSprite(s, art, frame, pixels(p.x) - camera.x, pixels(p.y) - camera.y, flip);
    }

    tilesPass(true);
    for (const Actor &a : actors) {
        if (!a.alive)
            continue;
        if (a.type == ActorType::kZap)
            drawActor(s, art, a, ticks, camera.x, camera.y);
        if (a.type == ActorType::kPopup) {
            const std::string points = std::to_string(a.value);
            canvas::shadowText(s, pixels(a.x) - camera.x - canvas::textWidth(points) / 2, pixels(a.y) - camera.y - 9,
                               points, {255, 255, 85});
        }
    }
}

void drawScoreBox(Surface &s, const World &world, const Art &art) {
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
    drawSprite(s, art, "item.ammo", 54, 31);
    canvas::text(s, 62, 20, std::to_string(c.ammo), {255, 255, 85});
}

} // namespace reluva::platformer
