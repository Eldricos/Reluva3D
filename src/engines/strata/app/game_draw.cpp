// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the game draws: the view and the weapon in 8 bits at the detail
// chosen, scaled up through the palette onto the RGBA screen, and the
// HUD, automap, terminals, tallies and menus drawn on it in TrueType.

#include "engines/strata/app/game.h"

#include "engines/strata/app/face.h"

#include "common/maths.h"
#include "engines/strata/app/view.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace reluva::strata {

namespace {

constexpr Rgba kPanel{6, 12, 16, 190};
constexpr Rgba kEdge{80, 190, 180, 255};
constexpr Rgba kLabel{150, 190, 185, 255};
constexpr Rgba kNumber{255, 222, 140, 255};
constexpr Rgba kLow{255, 90, 70, 255};
constexpr Rgba kKeyColours[3] = {{230, 50, 40, 255}, {60, 110, 255, 255}, {250, 215, 40, 255}};
// Each key's letter beside its colour, for those who can't tell the colours apart.
constexpr const char *kKeyLetters[3] = {"R", "B", "Y"};
constexpr const char *kAmmoNames[kAmmoTypes] = {"Bullets", "Shells", "Cells", "Rockets"};
// The players' colours, as their figures have them (sprites.cpp): green, red, blue and yellow.
constexpr Rgba kPlayerRgba[kMaxPlayers] = {
    {90, 220, 90, 255}, {235, 70, 60, 255}, {80, 130, 255, 255}, {245, 215, 50, 255}};

// The HUD's bar along the bottom: the view is above it.
int barHeight(int screenH) {
    return int(92.0f * float(screenH) / 800.0f);
}

std::string clockText(uint32_t ticks) {
    const uint32_t seconds = ticks / kTicRate;
    char buf[32];
    std::snprintf(buf, sizeof buf, "%u:%02u", seconds / 60, seconds % 60);
    return buf;
}

std::string fraction(int got, int of) {
    if (of <= 0)
        return "-";
    return std::to_string(got * 100 / of) + "%  (" + std::to_string(got) + " of " + std::to_string(of) + ")";
}

// The camera at the map's player start, for the title's backdrop.
Camera startCamera(const Level &level) {
    Camera cam;
    for (const Thing &t : level.things)
        if (t.type == "player1") {
            cam.pos = t.pos;
            cam.angle = radians(t.angle);
            break;
        }
    if (level.things.empty() && !level.sectors.empty()) {
        const Box &b = level.sectors[0].bounds;
        cam.pos = (b.min + b.max) * 0.5f;
    }
    cam.sector = level.sectorAt(cam.pos);
    if (cam.sector != kNone)
        cam.z = level.sectors[size_t(cam.sector)].floorZ + rules::kViewHeight;
    return cam;
}

} // namespace

void Game::draw(Surface &screen) {
    _canvas.target(screen);
    switch (_mode) {
    case Mode::kTitle:
        drawTitle(screen);
        break;
    case Mode::kPlaying:
        drawPanels(screen);
        break;
    case Mode::kTally:
        drawTally();
        break;
    case Mode::kFinale:
        drawFinale();
        break;
    }
    // Half a second without another player's input: who play waits for.
    if (_netWorld && _mode == Mode::kPlaying && _stalledSince && _netMillis > _stalledSince + 500 && _net &&
        _stalledFor >= 0 && size_t(_stalledFor) < _net->names().size()) {
        const std::string waiting = "Waiting for " + _net->names()[size_t(_stalledFor)] + "...";
        const float size = 24 * float(screen.h) / 800.0f * textScale();
        _canvas.shadowed((screen.w - _canvas.textWidth(waiting, size)) / 2, screen.h * 2 / 5, waiting, size,
                         {255, 230, 160, 255});
    }
    if (_netWorld && _mode == Mode::kPlaying && _world && _rules.mode == PlayMode::kDeathmatch)
        drawFrags(screen.w, screen.h);
    _menus.draw(_canvas, textScale());
    if (_net)
        drawChat(screen.h);
    if (playingDemo()) {
        const std::string caption = "Demo: press any key for the menu";
        const float size = 18 * float(screen.h) / 800.0f * textScale();
        _canvas.shadowed((screen.w - _canvas.textWidth(caption, size)) / 2, int(size), caption, size,
                         {255, 230, 160, 255});
    }
    if (_options.showFps) {
        const std::string fps = std::to_string(_fps) + " fps";
        const float u = float(screen.h) / 800.0f;
        _canvas.shadowed(screen.w - _canvas.textWidth(fps, 16 * u) - int(10 * u), int(8 * u), fps, 16 * u,
                         {200, 255, 200, 255});
    }
}

void Game::drawPanels(Surface &screen) {
    const auto drawOne = [this](Surface &s) {
        drawView(s);
        if (_world && _world->playerState(_viewer).terminal > 0)
            drawTerminal();
        else if (_automap)
            drawAutomap();
        drawHud();
    };
    const std::vector<Panel> panels = this->panels(screen.w, screen.h);
    if (panels.size() == 1) {
        _viewer = me();
        drawOne(screen);
        _viewer = 0;
        return;
    }
    // Each player's part is drawn whole, as a screen of its own size, then put in its place.
    const int bytes = bytesPerPixel(screen.format);
    for (size_t i = 0; i < panels.size(); ++i) {
        const Panel &p = panels[i];
        if (_panel.w != p.w || _panel.h != p.h || _panel.format != screen.format)
            _panel.create(p.w, p.h, screen.format);
        _viewer = int(i);
        _canvas.target(_panel);
        drawOne(_panel);
        for (int y = 0; y < p.h; ++y)
            std::copy_n(_panel.row(y), size_t(p.w * bytes), screen.row(p.y + y) + size_t(p.x * bytes));
    }
    _viewer = 0;
    _canvas.target(screen);
    // Three players leave a quarter: the scores go there.
    if (panels.size() == 3)
        drawScores();
    const int line = std::max(1, screen.h / 400);
    _canvas.fill(0, screen.h / 2 - line / 2, screen.w, line, kEdge);
    if (panels.size() > 2)
        _canvas.fill(screen.w / 2 - line / 2, 0, line, screen.h, kEdge);
}

void Game::drawScores() {
    Canvas &c = _canvas;
    const float u = float(c.height()) / 800.0f;
    const int x0 = c.width() / 2;
    const int y0 = c.height() / 2;
    c.fill(x0, y0, c.width() - x0, c.height() - y0, {4, 8, 10, 255});
    const bool dm = _rules.mode == PlayMode::kDeathmatch;
    const float size = 22 * u * textScale();
    int y = y0 + int(30 * u);
    c.text(x0 + int(30 * u), y, _level->info.title.empty() ? _mapName : _level->info.title, 26 * u * textScale(),
           kNumber, true);
    y += int(50 * u * textScale());
    for (int i = 0; i < _world->players(); ++i) {
        const PlayerState &ps = _world->playerState(i);
        const std::string score =
            dm ? std::to_string(_world->frags(i)) + " frags" : std::to_string(ps.kills) + " kills";
        c.text(x0 + int(30 * u), y, nameOf(i), size, kPlayerRgba[i], true);
        c.text(c.width() - int(30 * u) - c.textWidth(score, size), y, score, size, kLabel);
        y += c.lineHeight(size) + int(8 * u);
    }
    if (dm && _rules.timeLimit > 0) {
        const uint32_t limit = uint32_t(_rules.timeLimit) * 60 * kTicRate;
        const uint32_t left = limit > _world->time() ? limit - _world->time() : 0;
        c.text(x0 + int(30 * u), y + int(10 * u), clockText(left) + " left", size, kLabel);
    }
}

void Game::drawView(Surface &screen) {
    const int scale = _options.detail == 0 ? 4 : _options.detail == 1 ? 2 : 1;
    const int viewH = screen.h - barHeight(screen.h);
    const int w = screen.w / scale;
    const int h = viewH / scale;
    if (_frame.w != w || _frame.h != h)
        _frame.create(w, h, 0);
    _renderer.fov = float(_options.fov);
    _renderer.extraLight = muzzleLight(*_world, _options.lessFlashing, _viewer);
    // Light goggles: all in full light, near or far; their last four seconds they flicker off.
    const int goggles = _world->playerState(_viewer).gogglesTics;
    const bool seeing = goggles > 0 && (goggles > 4 * kTicRate || _options.lessFlashing || (goggles / 8) % 2 == 0);
    _renderer.extraLight = seeing ? 255 : _renderer.extraLight;
    _renderer.fade = seeing ? 0 : Renderer::kFade;
    const Camera cam = camera(_viewer);
    worldSprites(*_world, _content.sprites, _frac, cam.pos, _sprites, _viewer);
    drawnPlanes(*_world, _frac, _planes);
    _seen.clear();
    _renderer.render(*_level, cam, _sprites, _world->time(), _frame, &_seen, _planes, _world->marks());
    for (int wall : _seen)
        _level->walls[size_t(wall)].flags |= wallflag::kMapped;
    drawWeapon(_frame, *_world, _content.sprites, _content.palette, _frac, _viewer);

    const PlayerState &ps = _world->playerState(_viewer);
    Rgba tint{0, 0, 0, 0};
    auto stronger = [&](Rgba t) {
        if (t.a > tint.a)
            tint = t;
    };
    // With less flashing, a hit's and a pickup's flashes are a third as strong, and a power running out doesn't blink.
    const int flash = _options.lessFlashing ? 1 : 3;
    if (ps.damageFlash > 0)
        stronger({255, 20, 10, uint8_t(std::min(ps.damageFlash * flash, 150 * flash / 3))});
    if (ps.bonusFlash > 0)
        stronger({255, 210, 80, uint8_t(std::min(ps.bonusFlash * flash, 70 * flash / 3))});
    // A power running out blinks, its last four seconds.
    auto blinking = [this](int tics) { return _options.lessFlashing || tics > 4 * kTicRate || (tics / 8) % 2 == 0; };
    if (ps.suitTics > 0 && blinking(ps.suitTics))
        stronger({40, 255, 70, 45});
    if (ps.shieldTics > 0 && blinking(ps.shieldTics))
        stronger({200, 230, 255, 55});
    // A cloak dims the view a little, as if seen through it.
    if (ps.cloakTics > 0 && blinking(ps.cloakTics))
        stronger({20, 16, 40, 50});
    // Under water, the view is the water's colour, by the eye's sector.
    const int eyeIn = _level->sectorAt(cam.pos, cam.sector);
    if (eyeIn != kNone && _level->sectors[size_t(eyeIn)].water() && _level->sectors[size_t(eyeIn)].waterZ > cam.z)
        stronger({20, 90, 150, 110});
    if (_world->player(_viewer).health <= 0)
        stronger({120, 0, 0, uint8_t(std::min(60 + ps.deadTics, 140))});
    _canvas.fill(0, 0, screen.w, viewH, {0, 0, 0, 255});
    _canvas.picture(_frame, _content.palette, (screen.w - w * scale) / 2, (viewH - h * scale) / 2, scale, tint,
                    _options.brightness);
}

void Game::drawHurtArc() {
    const PlayerState &ps = _world->playerState(_viewer);
    const Actor &p = _world->player(_viewer);
    const uint32_t age = _world->time() - ps.hurtAt;
    if (ps.hurtAt == 0 || age >= uint32_t(kTicRate))
        return;
    Canvas &c = _canvas;
    const float u = float(c.height()) / 800.0f;
    const float cx = float(c.width()) / 2;
    const float cy = float(c.height() - barHeight(c.height())) / 2;
    // Around the crosshair, a third of the way to the view's top: up is ahead, left is to the left.
    const float r = cy * 0.66f;
    const float toward = wrapAngle(angleOf(ps.hurtFrom - p.pos) - p.angle);
    const float fade = 1 - float(age) / float(kTicRate);
    const Rgba col{255, 40, 20, uint8_t(220 * fade * (_options.lessFlashing ? 0.6f : 1.0f))};
    constexpr int kDots = 24;
    constexpr float kSpan = 0.7f; // radians each way
    for (int i = 0; i <= kDots; ++i) {
        const float a = toward + kSpan * (float(2 * i) / float(kDots) - 1);
        // Thickest at its middle.
        const float size = (5 + 4 * (1 - std::fabs(float(2 * i) / float(kDots) - 1))) * u;
        c.disc(cx - maths::sin(a) * r, cy - maths::cos(a) * r, size, col);
    }
}

std::string Game::captionLine(const Caption &cap) {
    // Where it's from, as the text can say it: ahead, behind, or to a side; the player's own say none.
    if (cap.local)
        return cap.text;
    const float b = wrapAngle(cap.bearing);
    if (std::fabs(b) < kPi / 4)
        return "^ " + cap.text;
    if (std::fabs(b) > 3 * kPi / 4)
        return "v " + cap.text;
    return b > 0 ? "< " + cap.text : cap.text + " >";
}

std::vector<std::string> Game::captionLines() const {
    std::vector<std::string> lines;
    for (const Caption &cap : _captions)
        if (cap.until > _uiMillis)
            lines.push_back(captionLine(cap));
    return lines;
}

void Game::drawCaptions() {
    std::erase_if(_captions, [this](const Caption &cap) { return cap.until <= _uiMillis; });
    if (_captions.empty())
        return;
    Canvas &c = _canvas;
    const float u = float(c.height()) / 800.0f;
    const float size = 18 * u * textScale();
    const int lineH = c.lineHeight(size) + int(6 * u);
    const int right = c.width() - int(16 * u);
    int y = c.height() - barHeight(c.height()) - int(12 * u) - lineH * int(_captions.size());
    for (const Caption &cap : _captions) {
        const std::string s = captionLine(cap);
        const uint64_t left = cap.until - _uiMillis;
        const auto alpha = uint8_t(std::min<uint64_t>(255, left * 255 / 500));
        const int w = c.textWidth(s, size) + int(16 * u);
        c.fill(right - w, y, w, lineH - int(2 * u), {0, 0, 0, uint8_t(alpha * 3 / 5)});
        c.text(right - w + int(8 * u), y + int(2 * u), s, size, {255, 255, 255, alpha});
        y += lineH;
    }
}

void Game::drawHud() {
    Canvas &c = _canvas;
    const float u = float(c.height()) / 800.0f;
    const World &world = *_world;
    const PlayerState &ps = world.playerState(_viewer);
    const Actor &p = world.player(_viewer);

    if (_options.crosshair && p.health > 0 && !_automap && ps.terminal == 0) {
        const int cx = c.width() / 2;
        const int cy = (c.height() - barHeight(c.height())) / 2;
        const int r = std::max(3, int(7 * u));
        const int t = std::max(1, int(2 * u));
        const Rgba col{140, 255, 220, 170};
        c.fill(cx - r, cy - t / 2, r - t, t, col);
        c.fill(cx + t, cy - t / 2, r - t, t, col);
        c.fill(cx - t / 2, cy - r, t, r - t, col);
        c.fill(cx - t / 2, cy + t, t, r - t, col);
    }

    // The message line, fading.
    if (ps.messageTics > 0 && ps.terminal == 0) {
        const uint8_t alpha = uint8_t(std::min(255, ps.messageTics * 8));
        const float size = 22 * u * textScale();
        int y = int(14 * u);
        for (const std::string &line : c.wrap(ps.message, size, c.width() - int(40 * u))) {
            c.shadowed(int(20 * u), y, line, size, {255, 255, 255, alpha});
            y += c.lineHeight(size);
        }
    }

    // The powers on, with their seconds left.
    {
        int y = int(16 * u) + (_options.showFps ? int(24 * u) : 0);
        auto power = [&](const char *name, int tics, Rgba col) {
            std::string s = name;
            if (tics > 0)
                s += " " + std::to_string((tics + kTicRate - 1) / kTicRate);
            c.shadowed(c.width() - c.textWidth(s, 20 * u, true) - int(16 * u), y, s, 20 * u, col, true);
            y += int(26 * u);
        };
        if (ps.suitTics > 0)
            power("Hazard suit", ps.suitTics, {90, 255, 110, 255});
        if (ps.shieldTics > 0)
            power("Shield", ps.shieldTics, {200, 230, 255, 255});
        if (ps.gogglesTics > 0)
            power("Light goggles", ps.gogglesTics, {190, 255, 150, 255});
        if (ps.cloakTics > 0)
            power("Cloak", ps.cloakTics, {170, 160, 230, 255});
        if (ps.berserk)
            power("Adrenaline", 0, {255, 110, 90, 255});
        // Breath, while it's short: its seconds left, red when they're few.
        if (ps.air < rules::kAirTics)
            power("Air", ps.air, ps.air < 5 * kTicRate ? Rgba{255, 90, 80, 255} : Rgba{140, 210, 255, 255});
        if (world.god)
            power("Invulnerable", 0, {255, 255, 255, 255});
    }

    if (p.health > 0 && !_automap)
        drawHurtArc();
    if (_options.captions && ps.terminal == 0)
        drawCaptions();

    if (p.health <= 0 && ps.deadTics > kTicRate) {
        // A player of several comes back; their pad's are fixed (pads.h).
        const bool back = _world->players() > 1;
        const std::string keys =
            _viewer > 0 && !_net ? "X or the right trigger" : boundTo("use") + " or " + boundTo("fire");
        // Classic Rules: what the death has cost, and the last one the game.
        const bool classic = _rules.classic && !back && !_testing;
        const int lives = ps.lives - 1;
        const std::string livesLeft = std::to_string(lives) + (lives == 1 ? " life" : " lives");
        const std::string again = classic && lives < 1 ? keys + " to go on"
                                  : classic
                                      ? keys + " to try the map again, with " + livesLeft + " left and only a pistol"
                                      : keys + (back ? " to come back" : " to try the map again");
        // A test play has no saves to load, nor a game of several.
        const std::string prompt =
            _testing || back ? again : again + ", or " + boundTo("pause_menu") + " for the menu to load a game";
        const float size = 20 * u * textScale();
        const auto lines = c.wrap(prompt, size, c.width() - int(40 * u));
        const int linesH = c.lineHeight(size) * int(lines.size());
        c.fill(0, c.height() / 2 - int(40 * u), c.width(), int(60 * u) + linesH, {0, 0, 0, 140});
        c.centred(c.width() / 2, c.height() / 2 - int(30 * u), classic && lives < 1 ? "Game over" : "You are dead",
                  34 * u * textScale(), {255, 120, 100, 255}, true);
        int y = c.height() / 2 + int(10 * u * textScale());
        for (const std::string &l : lines) {
            c.centred(c.width() / 2, y, l, size, {230, 230, 230, 255});
            y += c.lineHeight(size);
        }
    }

    // The bar along the bottom.
    const int barH = barHeight(c.height());
    const int y0 = c.height() - barH;
    // Classic Rules' score and lives, on a strip above the bar's left.
    if (_rules.classic && !several()) {
        const std::string line = "SCORE " + std::to_string(ps.score) + "   LIVES " + std::to_string(ps.lives);
        const float size = 18 * u;
        c.fill(0, y0 - int(28 * u), c.textWidth(line, size, true) + int(36 * u), int(28 * u), kPanel);
        c.text(int(24 * u), y0 - int(24 * u), line, size, kNumber, true);
    }
    // The pack's chosen item, and how many; on a strip above the bar's right.
    if (!ps.pack.empty()) {
        const size_t chosen = size_t(std::clamp(ps.chosen, 0, int(ps.pack.size()) - 1));
        const Carried &item = ps.pack[chosen];
        const std::string &label = world.catalog()[item.def].label;
        std::string line = label.substr(0, label.find(" (")) + " " + std::to_string(item.count);
        if (ps.pack.size() > 1)
            line += "   " + std::to_string(chosen + 1) + "/" + std::to_string(ps.pack.size());
        const float size = 18 * u;
        const int w = c.textWidth(line, size, true) + int(36 * u);
        c.fill(c.width() - w, y0 - int(28 * u), w, int(28 * u), kPanel);
        c.text(c.width() - w + int(18 * u), y0 - int(24 * u), line, size, kNumber, true);
    }
    c.fill(0, y0, c.width(), barH, kPanel);
    c.fill(0, y0, c.width(), std::max(1, int(2 * u)), kEdge);
    const float big = 46 * u;
    const float small = 15 * u;
    const int labelY = y0 + int(10 * u);
    const int numberY = y0 + int(30 * u);

    auto stat = [&](int x, const char *label, int value, bool low) {
        c.text(x, labelY, label, small, kLabel, true);
        c.text(x, numberY, std::to_string(value), big, low ? kLow : kNumber, true);
    };
    stat(int(24 * u), "HEALTH", std::max(0, p.health), p.health <= 25);
    stat(int(190 * u), ps.armorClass == 2 ? "ARMOR (HEAVY)" : "ARMOR", ps.armor, false);

    const WeaponDef &wd = world.catalog().weapon(ps.weapon);
    const int ammoX = int(400 * u);
    c.text(ammoX, labelY, wd.label, small, kLabel, true);
    // Out of ammo, a weapon with a cell shows what's in it, in the cell's blue.
    const bool fromCell = wd.ammo >= 0 && wd.charge > 0 && ps.ammo[size_t(wd.ammo)] < wd.perShot;
    if (fromCell)
        c.text(ammoX, numberY, std::to_string(ps.charge) + " charged", 30 * u, Rgba{120, 220, 255, 255}, true);
    else if (wd.ammo >= 0)
        c.text(ammoX, numberY, std::to_string(ps.ammo[size_t(wd.ammo)]), big,
               ps.ammo[size_t(wd.ammo)] < wd.perShot * 5 ? kLow : kNumber, true);
    else
        c.text(ammoX, numberY + int(14 * u), wd.label, 26 * u, kNumber, true);

    // The face, between the ammo and the arms.
    const float toward = wrapAngle(angleOf(ps.hurtFrom - p.pos) - p.angle);
    const Face face = faceFor(p.health, world.time(), ps.hurtAt, toward, ps.bonusFlash, ps.shieldTics > 0 || world.god);
    const int faceH = barH - int(12 * u);
    drawFace(c, int(528 * u), y0 + int(8 * u), faceH, face);

    // The weapons held, by their keys.
    const int slotX = int(600 * u);
    c.text(slotX, labelY, "ARMS", small, kLabel, true);
    for (int i = 0; i < kWeapons; ++i) {
        const int x = slotX + i * int(30 * u);
        const bool have = ps.weapons[size_t(i)];
        const bool current = ps.weapon == i;
        if (current)
            c.fill(x - int(4 * u), numberY + int(4 * u), int(26 * u), int(30 * u), {60, 150, 140, 200});
        c.text(x, numberY + int(6 * u), std::to_string(i + 1), 24 * u,
               have ? Rgba{255, 255, 255, 255} : Rgba{80, 90, 90, 255}, true);
    }

    // The keys.
    const int keyX = int(810 * u);
    c.text(keyX, labelY, "KEYS", small, kLabel, true);
    for (int k = 0; k < 3; ++k) {
        const int x = keyX + k * int(26 * u);
        const bool have = ps.keys[size_t(k)];
        if (have)
            c.fill(x, numberY + int(6 * u), int(18 * u), int(28 * u), kKeyColours[k]);
        else
            c.frame(x, numberY + int(6 * u), int(18 * u), int(28 * u), {70, 80, 80, 255}, std::max(1, int(u)));
        c.centred(x + int(9 * u), numberY + int(10 * u), kKeyLetters[k], 16 * u,
                  have ? Rgba{10, 14, 16, 255} : Rgba{70, 80, 80, 255}, true);
    }

    // All the ammo.
    const int tableX = int(930 * u);
    for (int a = 0; a < kAmmoTypes; ++a) {
        const int y = y0 + int(10 * u) + a * int(19 * u);
        const bool current = wd.ammo == a;
        const Rgba col = current ? Rgba{255, 255, 255, 255} : kLabel;
        c.text(tableX, y, kAmmoNames[a], small, col, current);
        const std::string n = std::to_string(ps.ammo[size_t(a)]) + " / " + std::to_string(ps.maxAmmo[size_t(a)]);
        c.text(c.width() - int(24 * u) - c.textWidth(n, small, current), y, n, small, col, current);
    }
}

void Game::drawAutomap() {
    Canvas &c = _canvas;
    const float u = float(c.height()) / 800.0f;
    const World &world = *_world;
    const Level &level = *_level;
    const PlayerState &ps = world.playerState(_viewer);
    c.fill(0, 0, c.width(), c.height(), {4, 8, 10, 240});

    const Camera cam = camera(_viewer);
    const float zoom = _mapZoom * u;
    const float cx = float(c.width()) / 2;
    const float cy = float(c.height() - barHeight(c.height())) / 2;
    auto toScreen = [&](Vec2 p) { return Vec2{cx + (p.x - cam.pos.x) * zoom, cy - (p.y - cam.pos.y) * zoom}; };

    for (const Wall &w : level.walls) {
        if (w.flags & wallflag::kHidden)
            continue;
        const bool mapped = (w.flags & wallflag::kMapped) != 0;
        if (!mapped && !ps.scanner)
            continue;
        Rgba col{210, 70, 60, 255}; // a solid wall
        int key = 0;                // a key door's, 1 to 3
        if (w.twoSided() && !(w.flags & wallflag::kSecret)) {
            const Sector &f = level.sectors[size_t(w.front)];
            const Sector &b = level.sectors[size_t(w.back)];
            const Special &sp = w.special;
            if ((sp.action == Action::kDoor || sp.action == Action::kDoorOpen) && sp.key != KeyColor::kNone)
                key = int(sp.key);
            if (key)
                col = kKeyColours[key - 1];
            else if (sp.action == Action::kTeleport)
                col = {200, 90, 255, 255};
            else if (std::fabs(f.floorZ - b.floorZ) > 0.5f)
                col = {170, 120, 70, 255};
            else if (std::fabs(f.ceilZ - b.ceilZ) > 0.5f)
                col = {200, 190, 80, 255};
            else
                continue; // no step or ledge: not worth a line
        }
        if (!mapped)
            col = {110, 110, 120, 255};
        const Vec2 a = toScreen(level.vertices[size_t(w.v1)]);
        const Vec2 b = toScreen(level.vertices[size_t(w.v2)]);
        c.line(a.x, a.y, b.x, b.y, col);
        if (key && mapped) {
            // Thicker than a wall, and lettered: red against a wall's red is close.
            const Vec2 along = b - a;
            const float len = length(along);
            const Vec2 side = len > 0 ? Vec2{-along.y / len, along.x / len} : Vec2{};
            for (float o : {-1.5f, -0.75f, 0.75f, 1.5f})
                c.line(a.x + side.x * o * u, a.y + side.y * o * u, b.x + side.x * o * u, b.y + side.y * o * u, col);
            const Vec2 mid = (a + b) * 0.5f + side * (10 * u);
            c.centred(int(mid.x), int(mid.y - 8 * u), kKeyLetters[key - 1], 14 * u, col, true);
        }
    }

    // The player, as an arrow; in co-op the others too, in their colours, as a deathmatch's aren't.
    const float len = std::max(9.0f, 24 * zoom);
    const auto arrow = [&](Vec2 pos, float angle, Rgba col) {
        const Vec2 dir = direction(angle);
        const Vec2 side{-dir.y, dir.x};
        const Vec2 at = toScreen(pos);
        auto pt = [&](float f, float s) {
            return Vec2{at.x + (dir.x * f + side.x * s) * len, at.y - (dir.y * f + side.y * s) * len};
        };
        const Vec2 tip = pt(1, 0);
        const Vec2 l = pt(-0.7f, 0.6f);
        const Vec2 r = pt(-0.7f, -0.6f);
        const Vec2 tail = pt(-0.4f, 0);
        c.line(tip.x, tip.y, l.x, l.y, col);
        c.line(tip.x, tip.y, r.x, r.y, col);
        c.line(l.x, l.y, tail.x, tail.y, col);
        c.line(r.x, r.y, tail.x, tail.y, col);
    };
    if (_rules.mode == PlayMode::kCoop)
        for (int i = 0; i < world.players(); ++i)
            if (i != _viewer && world.player(i).health > 0)
                arrow(world.player(i).pos, world.player(i).angle, kPlayerRgba[i]);
    arrow(cam.pos, cam.angle, {255, 255, 255, 255});

    const std::string title = level.info.title.empty() ? _mapName : level.info.title;
    c.shadowed(int(20 * u), int(60 * u), title, 26 * u, {255, 220, 120, 255}, true);
    const std::string stats = "Kills " + std::to_string(ps.kills) + "/" + std::to_string(world.totalKills()) +
                              "   Items " + std::to_string(ps.items) + "/" + std::to_string(world.totalItems()) +
                              "   Secrets " + std::to_string(ps.secrets) + "/" + std::to_string(world.totalSecrets()) +
                              "   Time " + clockText(world.time());
    c.shadowed(int(20 * u), int(94 * u), stats, 18 * u, kLabel);
}

void Game::drawTerminal() {
    Canvas &c = _canvas;
    const float u = float(c.height()) / 800.0f;
    const PlayerState &ps = _world->playerState(_viewer);
    const int tag = ps.terminal;
    const auto &messages = _level->info.messages;
    // A character speaks in a box low on the screen, under their name, the world still showing above it; a terminal
    // fills the screen.
    const bool speech = ps.speaker != kNone;
    std::string speaker;
    if (speech) {
        const std::string &label = _world->catalog()[_world->actors()[size_t(ps.speaker)].def].label;
        speaker = label.substr(0, label.find(" ("));
    }
    const std::string text = tag >= 1 && size_t(tag) <= messages.size() ? messages[size_t(tag) - 1]
                             : speech                                   ? "They have nothing to say."
                                                                        : "The terminal's screen is blank.";
    const Rgba ink = speech ? Rgba{240, 230, 200, 255} : Rgba{120, 255, 160, 255};
    const Rgba hint = speech ? Rgba{200, 180, 120, 255} : Rgba{80, 200, 120, 255};
    const int w = std::min(c.width() - int(80 * u), int(900 * u));
    const int x = (c.width() - w) / 2;
    const int bottom = c.height() - barHeight(c.height()) - int(40 * u);
    const int y = speech ? std::max(int(80 * u), bottom - int(300 * u)) : int(80 * u);
    const int h = bottom - y;
    c.fill(x, y, w, h, speech ? Rgba{24, 18, 10, 225} : Rgba{2, 18, 10, 235});
    c.frame(x, y, w, h, speech ? Rgba{220, 180, 90, 255} : Rgba{60, 230, 120, 255}, std::max(1, int(2 * u)));
    int at = y + int(24 * u);
    const float size = 22 * u * textScale();
    if (speech) {
        c.text(x + int(24 * u), at, speaker, size, {255, 210, 110, 255});
        at += c.lineHeight(size) * 3 / 2;
    }
    // Each paragraph wrapped on its own, so the text's own lines stay.
    size_t start = 0;
    while (start <= text.size() && at < y + h - int(60 * u)) {
        const size_t end = std::min(text.find('|', start), text.size());
        const std::string para = text.substr(start, end - start);
        for (const std::string &line : c.wrap(para, size, w - int(48 * u))) {
            c.text(x + int(24 * u), at, line, size, ink);
            at += c.lineHeight(size);
        }
        if (para.empty())
            at += c.lineHeight(size);
        start = end + 1;
    }
    const bool blink = (_uiTick / 30) % 2 == 0;
    // Use puts it down, or moving away; firing doesn't.
    const std::string close = boundTo("use") + " or move to close";
    c.text(x + int(24 * u), y + h - int(40 * u), blink ? close + " _" : close, 18 * u * textScale(), hint);
}

void Game::drawTally() {
    Canvas &c = _canvas;
    const float u = float(c.height()) / 800.0f;
    c.fill(0, 0, c.width(), c.height(), {10, 16, 22, 255});
    // A slow scanline drift behind it.
    for (int y = int(_uiTick % 8); y < c.height(); y += 8)
        c.fill(0, y, c.width(), 1, {20, 40, 44, 255});
    const Tally &t = _tally;
    const int cx = c.width() / 2;
    c.centred(cx, int(110 * u), t.title, 44 * u, {255, 220, 120, 255}, true);
    c.centred(cx, int(170 * u), "Completed", 24 * u, kLabel);

    const uint32_t shown = _uiTick - t.shownSince;
    if (!t.scores.empty()) {
        drawScoresTally(shown);
        return;
    }
    std::vector<std::array<std::string, 2>> lines = {
        {"Kills", fraction(t.kills, t.totalKills)},
        {"Items", fraction(t.items, t.totalItems)},
        {"Secrets", fraction(t.secrets, t.totalSecrets)},
    };
    // On a map with people, how many were helped, and any killed.
    if (t.totalPeople > 0)
        lines.push_back({"People", std::to_string(t.helped) + " helped" +
                                       (t.harmed > 0 ? ", " + std::to_string(t.harmed) + " killed" : "")});
    lines.push_back({"Time", clockText(t.ticks)});
    lines.push_back({"Par", t.par > 0 ? clockText(uint32_t(t.par) * kTicRate) : "-"});
    if (t.classic) {
        const int bonus = t.bonus.kills + t.bonus.items + t.bonus.secrets + t.bonus.time;
        lines.push_back({"Bonus", std::to_string(bonus)});
        lines.push_back(
            {"Score", std::to_string(t.score) + ", " + std::to_string(t.lives) + (t.lives == 1 ? " life" : " lives")});
    }
    const int count = int(lines.size());
    const int rows = std::min<int>(count, int(shown / 20));
    const int step = count > 7 ? int(36 * u) : count > 5 ? int(44 * u) : int(52 * u);
    for (int i = 0; i < rows; ++i) {
        const int y = int(250 * u) + i * step;
        const auto &line = lines[size_t(i)];
        c.text(cx - int(260 * u), y, line[0], 30 * u, kLabel, true);
        c.text(cx + int(260 * u) - c.textWidth(line[1], 30 * u, true), y, line[1], 30 * u, kNumber, true);
    }
    if (rows == count) {
        const std::string next = t.next.empty() ? "The end of the episode" : "Next: " + t.nextTitle;
        // Below the last row, however many there are.
        const int nextY = std::max(int(560 * u), int(250 * u) + count * step + int(20 * u));
        c.centred(cx, nextY, next, 28 * u, {255, 255, 255, 255}, true);
        if ((_uiTick / 30) % 2 == 0)
            c.centred(cx, nextY + int(80 * u), "Press a key to go on", 20 * u, kLabel);
    }
}

// A game of several players' tally: a row each, as the rows of one player's come in, then the map's time.
void Game::drawScoresTally(uint32_t shown) {
    Canvas &c = _canvas;
    const float u = float(c.height()) / 800.0f;
    const Tally &t = _tally;
    const int cx = c.width() / 2;
    const bool dm = t.mode == PlayMode::kDeathmatch;
    const auto percent = [](int got, int of) { return of > 0 ? std::to_string(got * 100 / of) + "%" : "-"; };
    const std::vector<std::string> heads =
        dm ? std::vector<std::string>{"Frags", "Kills"} : std::vector<std::string>{"Kills", "Items", "Secrets"};
    const float size = 28 * u;
    const int left = cx - int(320 * u);
    const int columnW = int(200 * u);
    const int firstColumn = cx - int(80 * u);
    int y = int(240 * u);
    for (size_t h = 0; h < heads.size(); ++h)
        c.text(firstColumn + int(h) * columnW, y, heads[h], 22 * u, kLabel, true);
    y += int(46 * u);
    const int rows = std::min(int(t.scores.size()), int(shown / 20));
    for (int i = 0; i < rows; ++i) {
        const Tally::Score &s = t.scores[size_t(i)];
        const std::vector<std::string> cells =
            dm ? std::vector<std::string>{std::to_string(s.frags), std::to_string(s.kills)}
               : std::vector<std::string>{percent(s.kills, t.totalKills), percent(s.items, t.totalItems),
                                          percent(s.secrets, t.totalSecrets)};
        c.text(left, y, nameOf(i), size, kPlayerRgba[i], true);
        for (size_t k = 0; k < cells.size(); ++k)
            c.text(firstColumn + int(k) * columnW, y, cells[k], size, kNumber, true);
        y += int(50 * u);
    }
    if (rows < int(t.scores.size()))
        return;
    const std::string time =
        "Time " + clockText(t.ticks) + (t.par > 0 ? "   Par " + clockText(uint32_t(t.par) * kTicRate) : "");
    c.centred(cx, y + int(20 * u), time, 24 * u, kLabel);
    const std::string next = t.next.empty() ? "The end of the episode" : "Next: " + t.nextTitle;
    c.centred(cx, int(600 * u), next, 28 * u, {255, 255, 255, 255}, true);
    if ((_uiTick / 30) % 2 == 0)
        c.centred(cx, int(670 * u), "Press a key to go on", 20 * u, kLabel);
}

void Game::drawFinale() {
    Canvas &c = _canvas;
    const float u = float(c.height()) / 800.0f;
    c.fill(0, 0, c.width(), c.height(), {6, 8, 14, 255});
    const int cx = c.width() / 2;
    const std::string episode =
        _content.project.episodes.empty() ? _content.project.title : _content.project.episodes[size_t(_episode)].title;
    c.centred(cx, int(220 * u), episode, 46 * u, {255, 220, 120, 255}, true);
    c.centred(cx, int(300 * u), "is over. Well fought.", 28 * u, {230, 230, 230, 255});
    c.centred(cx, int(380 * u), "Difficulty: " + std::string(skillName(_skill)), 22 * u, kLabel);
    if (_uiTick > 60 && (_uiTick / 30) % 2 == 0)
        c.centred(cx, int(560 * u), "Press a key for the title", 20 * u, kLabel);
}

void Game::drawTitle(Surface &screen) {
    Canvas &c = _canvas;
    const float u = float(screen.h) / 800.0f;
    if (_titleLevel) {
        const int scale = 2;
        const int w = screen.w / scale;
        const int h = screen.h / scale;
        if (_frame.w != w || _frame.h != h)
            _frame.create(w, h, 0);
        Camera cam = startCamera(*_titleLevel);
        cam.angle += _titleAngle;
        _renderer.fov = float(_options.fov);
        _renderer.extraLight = 0;
        _renderer.fade = Renderer::kFade;
        _sprites.clear();
        _renderer.render(*_titleLevel, cam, _sprites, _uiTick, _frame);
        c.picture(_frame, _content.palette, 0, 0, scale, {0, 0, 0, 120}, _options.brightness);
    } else {
        c.fill(0, 0, screen.w, screen.h, {10, 14, 20, 255});
    }
    c.shadowed(int(40 * u), int(30 * u), _content.project.title, 52 * u, {255, 220, 120, 255}, true);
    if (!_content.project.description.empty())
        c.shadowed(int(42 * u), int(96 * u), _content.project.description, 20 * u, {220, 230, 230, 255});
    if (!_content.warnings.empty()) {
        const std::string w = std::to_string(_content.warnings.size()) +
                              " of the project's files couldn't be used: the level editor's Checks lists them.";
        c.shadowed(int(42 * u), screen.h - int(40 * u), w, 16 * u, {255, 170, 120, 255});
    }
}

std::string Game::nameOf(int player) const {
    if (_net && player >= 0 && size_t(player) < _net->names().size())
        return _net->names()[size_t(player)];
    if (_run && player >= 0 && size_t(player) < _run->recording().header.names.size())
        return _run->recording().header.names[size_t(player)];
    return playerName(player);
}

void Game::drawFrags(int width, int height) {
    const float u = float(height) / 800.0f;
    const float size = 20 * u * textScale();
    std::vector<int> order;
    for (int i = 0; i < _world->players(); ++i)
        order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [this](int a, int b) { return _world->frags(a) > _world->frags(b); });
    int y = int(10 * u);
    for (const int i : order) {
        const std::string frags = std::to_string(_world->frags(i));
        const int right = width - int(12 * u);
        _canvas.shadowed(right - _canvas.textWidth(frags, size), y, frags, size, kPlayerRgba[i], true);
        const std::string name = nameOf(i);
        _canvas.shadowed(right - int(50 * u * textScale()) - _canvas.textWidth(name, size), y, name, size,
                         kPlayerRgba[i], i == me());
        y += _canvas.lineHeight(size);
    }
}

void Game::drawChat(int height) {
    std::erase_if(_chatShown, [this](const ChatShown &c) { return _netMillis > c.until; });
    const float u = float(height) / 800.0f;
    const float size = 20 * u * textScale();
    // Above the status bar, the newest lowest.
    int y = height - int(130 * u) - int(_chatShown.size()) * _canvas.lineHeight(size);
    for (const ChatShown &c : _chatShown) {
        const Rgba colour = c.from >= 0 && c.from < kMaxPlayers ? kPlayerRgba[c.from] : Rgba{255, 255, 255, 255};
        _canvas.shadowed(int(12 * u), y, c.text, size, colour);
        y += _canvas.lineHeight(size);
    }
}

} // namespace reluva::strata
