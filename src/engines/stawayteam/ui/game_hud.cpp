// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/ui/game_hud.h"
#include "engines/stawayteam/ui/blend.h"

#include "engines/stawayteam/ui/animation.h"
#include "engines/stawayteam/ui/button.h"
#include "engines/stawayteam/ui/layout.h"

#include <algorithm>
#include <cstdio>
#include <cmath>

namespace reluva::stawayteam {

namespace {

// The power indicator's ticks' height above it (0x53495b).
constexpr int kTickHigh = 4;

// A generic panel's text, characters a second (0x568d68).
constexpr double kGenericTypeSpeed = 90.0;

constexpr float kPi = 3.14159265f;

// The button box's buttons: Rules.txt's key and the picture shown
// (Button Box/<name>), as they are before anything's chosen (inferred).
struct BoxButton {
    const char *key;
    const char *picture;
};
constexpr BoxButton kBoxButtons[] = {{"Move State Button", "Walk Button"},
                                     {"Vision State Button", "Vision Default"},
                                     {"Sound State Button", "Sound Default"},
                                     {"Select All Button", "Select All Default"},
                                     {"Objectives Button", "Objectives Button Default"},
                                     {"Options Button", "Escape Button Default"},
                                     {"CancelOrdersButton Pos", "Cancel Orders Default"}};

// An officer's name is in their field's colour (0x5e2d5d).
const char *fieldFont(const std::string &field) {
    if (field == "Command" || field == "Security")
        return "Trek Small Red";
    if (field == "Engineering")
        return "Trek Small Gold";
    return "Trek Small";
}

int number(const TextObject *o, const char *key, int fallback) {
    return o ? int(o->integer(key).value_or(fallback)) : fallback;
}

// A head with `colour` (0 to 1) of its colour: each channel taken toward
// the pixel's grey, halfway between its brightest and darkest channels,
// and darkened to half at no colour, in steps of 1/256 (0x4db690,
// 0x4db030).
image::Image tintHead(const image::Image &head, float colour) {
    const int amount = int(std::lround(colour * 255.0f));
    const int bright = int(std::lround((0.5f * colour + 0.5f) * 255.0f));
    image::Image tinted = head;
    for (size_t i = 0; i + 3 < tinted.rgba.size(); i += 4) {
        uint8_t *p = &tinted.rgba[i];
        const int grey = (std::max({p[0], p[1], p[2]}) + std::min({p[0], p[1], p[2]})) / 2;
        for (int c = 0; c < 3; ++c)
            p[c] = uint8_t(std::clamp(((int(p[c]) - grey) * amount / 256 + grey) * bright / 256, 0, 255));
    }
    return tinted;
}

// The mission's time as hours, minutes and seconds, a day and more wrapped
// back into the last day (0x5c4700).
std::string clockText(float seconds) {
    int s = int(std::max(0.0f, seconds));
    if (s > 86400)
        s = (s - 1) % 86400 + 1;
    char text[16];
    std::snprintf(text, sizeof text, "%02d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
    return text;
}

} // namespace

float pauseBrightness(uint64_t now) {
    constexpr float kTurn = 6.2831853f;
    const float beat = float(now % 1000) / 1000.0f;
    return (std::sin(beat * kTurn) + 1.0f) * 0.3f + 0.4f;
}

GameHud::GameHud(const Archive &data, const TextObject &rules, std::vector<TeamMember> team, const std::string &minimap,
                 int mapW, int mapH)
    : _data(data), _custom(rules.object("Custom Rules")), _team(std::move(team)), _mapW(mapW), _mapH(mapH) {
    for (const TeamMember &m : _team) {
        _heads.push_back(cachePicture(data, "Character/Character Icons/" + m.headIcon));
        _greyHeads.push_back(tintHead(_heads.back(), 0.0f));
        if (!_fieldFonts.count(m.field))
            (void)_fieldFonts[m.field].load(data, fieldFont(m.field));
    }
    _items = loadItems(data);
    _minimap = cachePicture(data, "Levels/" + minimap);
    (void)_font.load(data, "Trek Small");
}

std::vector<int> GameHud::bar() const {
    if (_barSet)
        return _bar;
    std::vector<int> all;
    for (size_t i = 0; i < _team.size(); ++i)
        all.push_back(int(i));
    return all;
}

int GameHud::officerInSlot(int slot) const {
    const std::vector<int> officers = bar();
    return slot >= 0 && size_t(slot) < officers.size() ? officers[size_t(slot)] : -1;
}

std::map<std::string, float> GameHud::headColours() const {
    std::map<std::string, float> colours = _carried;
    for (size_t i = 0; i < _headColour.size() && i < _team.size(); ++i)
        colours[_team[i].id] = _headColour[i];
    return colours;
}

void GameHud::addMember(const TeamMember &member) {
    _team.push_back(member);
    _heads.push_back(cachePicture(_data, "Character/Character Icons/" + member.headIcon));
    _greyHeads.push_back(tintHead(_heads.back(), 0.0f));
    if (!_fieldFonts.count(member.field))
        (void)_fieldFonts[member.field].load(_data, fieldFont(member.field));
}

const image::Image &GameHud::picture(const std::string &name) {
    auto it = _pictures.find(name);
    if (it == _pictures.end())
        it = _pictures.emplace(name, screenPicture(_data, name)).first;
    return it->second;
}

int GameHud::infoTop(uint64_t now) {
    // It slides over Info Bar Popup Time, its Info Bar Visible rows showing
    // while it's down (0x4de991), up or down only as its open button or
    // Toggle Minimap turns it, back the way it came if turned while moving
    // (0x5462c0, 0x4dea23, 0x4dee5a): the mouse over it doesn't raise it.
    const double popup = _custom ? _custom->number("Info Bar Popup Time").value_or(0.25) : 0.25;
    const float step = popup > 0.0 ? float(double(now - std::min(now, _last)) / 1000.0 / popup) : 1.0f;
    _last = now;
    _open = std::clamp(_open + (_pinned ? step : -step), 0.0f, 1.0f);
    int x = 0;
    int y = 0;
    readPoint(_custom, "Info Pos", x, y);
    const int visible = number(_custom, "Info Bar Visible", 60);
    const int height = picture("Info Bar/Background").h;
    return y - visible - int(std::lround(_open * float(std::max(0, height - visible))));
}

void GameHud::pausePlace(int &x, int &y) {
    readPoint(_custom, "Pause Pos", x, y);
    const Animation &strip = sequence("Pause Indicator");
    const int stripW = strip.frames.empty() ? 0 : strip.frames.front().image.w;
    x += stripW - picture("Pause Time Button/Pause Time Default").w;
}

bool GameHud::overInfoBar(int x, int y, uint64_t now) {
    int ix = 0;
    int iy = 0;
    readPoint(_custom, "Info Pos", ix, iy);
    const image::Image &bar = picture("Info Bar/Background");
    const int top = infoTop(now);
    return x >= ix && x < ix + bar.w && y >= top && y < iy;
}

bool GameHud::overDetonate(int x, int y) {
    const ItemDefinition *item = chosenItem();
    if (!item || !item->infoRenderer || item->infoRenderer->className != "CDetonateInfoRenderer")
        return false;
    int bx = 0;
    int by = 0;
    readPoint(item->infoRenderer.get(), "Detonate Button Pos", bx, by);
    const image::Image &p = picture("Info Bar/Remote Mine/Detonate Default");
    return x >= _barX + bx && y >= _barY + by && x < _barX + bx + p.w && y < _barY + by + p.h;
}

GameHud::Result GameHud::handleEvent(const Event &ev, uint64_t now) {
    Result r;
    if (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown && ev.type != EventType::kMouseUp)
        return r;
    _mouseX = ev.mouseX;
    _mouseY = ev.mouseY;
    const bool overInfo = overInfoBar(ev.mouseX, ev.mouseY, now);
    int tx = 0;
    int ty = 0;
    readPoint(_custom, "Team Pos", tx, ty);
    const image::Image &teamBar = picture("Team Bar/Background");
    const bool overTeam =
        ev.mouseX >= tx && ev.mouseX < tx + teamBar.w && ev.mouseY >= ty && ev.mouseY < ty + teamBar.h;
    int bx = 0;
    int by = 0;
    readPoint(_custom, "Button Box Pos", bx, by);
    const image::Image &box = picture("Button Box/Background");
    const bool overBox = ev.mouseX >= bx && ev.mouseX < bx + box.w && ev.mouseY >= by && ev.mouseY < by + box.h;
    int vx = 0;
    int vy = 0;
    readPoint(_custom, "Inventory Pos", vx, vy);
    const image::Image &inv = picture("Inventory/Background");
    const bool overInventory = ev.mouseX >= vx && ev.mouseX < vx + inv.w && ev.mouseY >= vy && ev.mouseY < vy + inv.h;
    int pauseX = 0;
    int pauseY = 0;
    pausePlace(pauseX, pauseY);
    const image::Image &pause = picture("Pause Time Button/Pause Time Default");
    const bool overPause =
        ev.mouseX >= pauseX && ev.mouseY >= pauseY && ev.mouseX < pauseX + pause.w && ev.mouseY < pauseY + pause.h;
    // Over the full inventory's items counts as over the bar.
    int iconW = 0;
    int iconH = 0;
    readPoint(_custom, "Inventory Icon Size", iconW, iconH);
    int fullItem = -1;
    for (const Slot &s : _full ? _fullSlots : std::vector<Slot>{})
        if (ev.mouseX >= s.x && ev.mouseY >= s.y && ev.mouseX < s.x + iconW && ev.mouseY < s.y + iconH)
            fullItem = s.item;
    const bool overFull = fullItem >= 0;
    // It closes 1.5 seconds after the mouse leaves it and the bar
    // (0x423940, 0x423b8d).
    if (ev.type == EventType::kMouseMove && _full)
        _fullLeft = overInventory || overFull ? 0 : _fullLeft ? _fullLeft : std::max<uint64_t>(now, 1);
    // A right-click on the bar opens it, or closes it (0x423a60).
    if (overInventory && ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight) {
        _full = !_full;
        _fullLeft = 0;
    }
    r.used = overInfo || overTeam || overBox || overInventory || overPause || overFull;
    if (overTeam) {
        const int spacing = number(_custom, "Team Icon Spacing", 66);
        r.slot = spacing > 0 ? officerInSlot((ev.mouseY - ty) / spacing) : -1;
    }
    _mouseOver = r.used;
    // DETONATE is a toolkit button: pressed on, it goes off as the button's
    // let go over it (0x48bbb7, 0x5ba0e0).
    if (ev.button == MouseButton::kLeft && ev.type == EventType::kMouseDown)
        _detonateHeld = overDetonate(ev.mouseX, ev.mouseY);
    if (ev.button == MouseButton::kLeft && ev.type == EventType::kMouseUp) {
        r.detonate = _detonateHeld && overDetonate(ev.mouseX, ev.mouseY);
        _detonateHeld = false;
    }
    r.pause = overPause && ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft;
    if (ev.type != EventType::kMouseDown || ev.button != MouseButton::kLeft)
        return r;
    // A left click on an item of it or the bar chooses it, and closes it.
    if (overFull || overInventory)
        _full = false;
    if (overFull) {
        r.item = fullItem;
        return r;
    }
    if (overBox) {
        int mx = 0;
        int my = 0;
        readPoint(_custom, "Move State Button", mx, my);
        const image::Image &move = picture("Button Box/Walk Button");
        r.cycleMove = ev.mouseX >= bx + mx && ev.mouseY >= by + my && ev.mouseX < bx + mx + move.w &&
                      ev.mouseY < by + my + move.h;
        int sx = 0;
        int sy = 0;
        readPoint(_custom, "Select All Button", sx, sy);
        const image::Image &all = picture("Button Box/Select All Default");
        r.selectAll =
            ev.mouseX >= bx + sx && ev.mouseY >= by + sy && ev.mouseX < bx + sx + all.w && ev.mouseY < by + sy + all.h;
        int ox = 0;
        int oy = 0;
        readPoint(_custom, "Sound State Button", ox, oy);
        const image::Image &sound = picture("Button Box/Sound Default");
        r.toggleSound = ev.mouseX >= bx + ox && ev.mouseY >= by + oy && ev.mouseX < bx + ox + sound.w &&
                        ev.mouseY < by + oy + sound.h;
        const auto on = [&](const char *key, const char *name) {
            int x = 0;
            int y = 0;
            readPoint(_custom, key, x, y);
            const image::Image &p = picture(std::string("Button Box/") + name);
            return ev.mouseX >= bx + x && ev.mouseY >= by + y && ev.mouseX < bx + x + p.w && ev.mouseY < by + y + p.h;
        };
        r.objectives = on("Objectives Button", "Objectives Button Default");
        r.cancelOrders = on("CancelOrdersButton Pos", "Cancel Orders Default");
        r.vision = on("Vision State Button", "Vision Default");
        r.options = on("Options Button", "Escape Button Default");
    }
    // The chosen item's panel's buttons (inferred: as drawn).
    if (const ItemDefinition *item = chosenItem(); item && item->infoRenderer) {
        const TextObject *panel = item->infoRenderer.get();
        const auto onButton = [&](const char *key, const image::Image &p) {
            int x = 0;
            int y = 0;
            readPoint(panel, key, x, y);
            return ev.mouseX >= _barX + x && ev.mouseY >= _barY + y && ev.mouseX < _barX + x + p.w &&
                   ev.mouseY < _barY + y + p.h;
        };
        if (panel->className == "CPhaserInfoRenderer" && item->multipleSettings)
            r.toggleStun = onButton("Stun Pos", picture("Inventory/Toggle Default"));
        if (panel->className == "CPhaserInfoRenderer" && item->overloadable && !r.toggleStun)
            r.toggleOverload = onButton("Overload Pos", picture("Inventory/Toggle Default"));
        if (panel->className == "CChargedItemInfoRenderer" && panel->integer("Show Activate Button").value_or(0))
            r.toggleCharge = onButton("Button Pos", picture(readText(panel, "Button Off Frame")));
        const bool meld = panel->className == "CPsycheDisplacementInfoRenderer" ||
                          panel->className == "CPsycheControllerInfoRenderer";
        if (meld && _chargeOn) {
            const image::Image &button = picture("Info Bar/Psyche Displacement/Psyche Default");
            r.breakMeld = onButton("Activate Button Pos", button);
            r.centreMeld = panel->value("Center Button Pos") && onButton("Center Button Pos", button);
        }
    }
    if (overInventory) {
        // An item's icon chooses it, an empty place none (as the original
        // does), the Previous and Next buttons go along them as Inventory
        // Prev and Next (inferred).
        int iw = 0;
        int ih = 0;
        readPoint(_custom, "Inventory Icon Size", iw, ih);
        for (const Slot &s : _slots)
            if (ev.mouseX >= s.x && ev.mouseY >= s.y && ev.mouseX < s.x + iw && ev.mouseY < s.y + ih) {
                r.item = s.item;
                r.noItem = s.item == kEmptySlot;
            }
        const auto on = [&](const char *key, const char *name) {
            int x = 0;
            int y = 0;
            readPoint(_custom, key, x, y);
            const image::Image &p = picture(std::string("Inventory/") + name);
            return ev.mouseX >= vx + x && ev.mouseY >= vy + y && ev.mouseX < vx + x + p.w && ev.mouseY < vy + y + p.h;
        };
        if (on("Inventory Previous Button Pos", "Previous Inventory Item Default"))
            r.step = -1;
        if (on("Inventory Next Button Pos", "Next Inventory Item Default"))
            r.step = 1;
    }
    if (overInfo) {
        // Its open button raises it, or lets it down.
        int ix = 0;
        int iy = 0;
        int ox = 0;
        int oy = 0;
        readPoint(_custom, "Info Pos", ix, iy);
        readPoint(_custom, "Info Open Pos", ox, oy);
        const image::Image &open = picture("Info Bar/Open Button Default");
        const int x = ix + ox;
        const int y = infoTop(now) + oy;
        if (ev.mouseX >= x && ev.mouseY >= y && ev.mouseX < x + open.w && ev.mouseY < y + open.h)
            _pinned = !_pinned;
    }
    if (overTeam) {
        // An officer's slot chooses them (inferred).
        r.select = r.slot;
    }
    if (overInfo && _minimap.w && _mapW > 0 && _mapH > 0) {
        // A click on the minimap moves the view there (inferred).
        int mx = 0;
        int my = 0;
        int cx = 0;
        int cy = 0;
        readPoint(_custom, "Info MiniMap Pos", mx, my);
        readPoint(_custom, "Info MiniMap Map Center Pos", cx, cy);
        int ix = 0;
        int iy = 0;
        readPoint(_custom, "Info Pos", ix, iy);
        const int left = ix + mx + cx - _minimap.w / 2;
        const int top = infoTop(now) + my + cy - _minimap.h / 2;
        if (ev.mouseX >= left && ev.mouseY >= top && ev.mouseX < left + _minimap.w && ev.mouseY < top + _minimap.h) {
            r.moveCamera = true;
            r.cameraX = float(ev.mouseX - left) * float(_mapW) / float(_minimap.w);
            r.cameraY = float(ev.mouseY - top) * float(_mapH) / float(_minimap.h);
        }
    }
    return r;
}

void GameHud::draw(Surface &screen, uint64_t now, int selected, float cameraX, float cameraY, int viewW, int viewH) {
    // The info bar, under the rest: from under the screen's bottom.
    int ix = 0;
    int iy = 0;
    readPoint(_custom, "Info Pos", ix, iy);
    const int infoY = infoTop(now);
    blit16(screen, picture("Info Bar/Background"), ix, infoY);
    int ox = 0;
    int oy = 0;
    readPoint(_custom, "Info Open Pos", ox, oy);
    blit16(screen, picture(_pinned ? "Info Bar/Open Button Press" : "Info Bar/Open Button Default"), ix + ox,
           infoY + oy);
    int mx = 0;
    int my = 0;
    int cx = 0;
    int cy = 0;
    readPoint(_custom, "Info MiniMap Pos", mx, my);
    readPoint(_custom, "Info MiniMap Map Center Pos", cx, cy);
    blit16(screen, picture("Info Bar/MiniMap Background"), ix + mx, infoY + my);
    if (_minimap.w && _mapW > 0 && _mapH > 0) {
        const int left = ix + mx + cx - _minimap.w / 2;
        const int top = infoY + my + cy - _minimap.h / 2;
        blit16(screen, _minimap, left, top);
        // The view's place on it, outlined (inferred).
        const float sx = float(_minimap.w) / float(_mapW);
        const float sy = float(_minimap.h) / float(_mapH);
        const int x0 = left + int((cameraX - float(viewW) / 2) * sx);
        const int y0 = top + int((cameraY - float(viewH) / 2) * sy);
        const int x1 = x0 + int(float(viewW) * sx);
        const int y1 = y0 + int(float(viewH) * sy);
        const auto dot = [&](int x, int y) {
            if (x >= 0 && y >= 0 && x < screen.w && y < screen.h) {
                uint8_t *p = screen.row(y) + x * 4;
                p[0] = p[1] = p[2] = 255;
            }
        };
        for (int x = x0; x <= x1; ++x) {
            dot(x, y0);
            dot(x, y1);
        }
        for (int y = y0; y <= y1; ++y) {
            dot(x0, y);
            dot(x1, y);
        }
        drawMarks(screen, left, top, now);
    }
    // The chosen item's panel at Info Renderer Pos on it, drawn after the
    // bar's own (0x4dea7c, 0x4deb03).
    int rx = 0;
    int ry = 0;
    readPoint(_custom, "Info Renderer Pos", rx, ry);
    _barX = ix;
    _barY = infoY;
    // A panel's set up afresh as another officer's or item's is shown
    // (0x4d6810).
    std::string shown = std::to_string(selected) + '/' + std::to_string(_heldChosen);
    if (_heldChosen >= 0 && size_t(_heldChosen) < _held.size())
        shown += '/' + _held[size_t(_heldChosen)].name;
    if (shown != _panelShown) {
        _panelShown = std::move(shown);
        _panelSince = now;
    }
    drawItemPanel(screen, ix + rx, infoY + ry, now);

    // The team bar: each officer's slot, name in their field's colour, head
    // in the middle of it and health bar, filled from the bottom
    // (0x5e3290).
    int tx = 0;
    int ty = 0;
    readPoint(_custom, "Team Pos", tx, ty);
    blit16(screen, picture("Team Bar/Background"), tx, ty);
    int iconX = 0;
    int iconY = 0;
    int offX = 0;
    int offY = 0;
    int hoverX = 0;
    int hoverY = 0;
    int fieldX = 0;
    int fieldY = 0;
    int healthX = 0;
    int healthY = 0;
    readPoint(_custom, "Team Icon Pos", iconX, iconY);
    readPoint(_custom, "Team Icon Offset", offX, offY);
    readPoint(_custom, "Team Hover Pos", hoverX, hoverY);
    readPoint(_custom, "Team Field Offset", fieldX, fieldY);
    readPoint(_custom, "Team Health Offset", healthX, healthY);
    int classX = 0;
    int classY = 0;
    readPoint(_custom, "Team Class Offset", classX, classY);
    const int spacing = number(_custom, "Team Icon Spacing", 66);
    const float dt = _teamLast && now > _teamLast ? float(now - _teamLast) / 1000.0f : 0.0f;
    _teamLast = now;
    _hover.resize(_team.size(), 0.0f);
    _hurt.resize(_team.size());
    _lastHealth.resize(_team.size(), 1.0f);
    while (_headColour.size() < _team.size()) {
        const auto carried = _carried.find(_team[_headColour.size()].id);
        _headColour.push_back(carried == _carried.end() ? 1.0f : carried->second);
    }
    for (size_t i = 0; i < _team.size(); ++i) {
        const float health = i < _health.size() ? _health[i] : 1.0f;
        // A hurt, the health going down but not to none, shows Damage
        // Background for 2 seconds from the last, on and off each quarter
        // second, a hurt while it shows keeping its beat (0x481690,
        // 0x481760).
        Hurt &hurt = _hurt[i];
        if (hurt.left <= 0.0f) {
            hurt.shown = false;
        } else {
            hurt.left = std::max(0.0f, hurt.left - dt);
            hurt.beat -= dt;
            if (hurt.beat <= 0.0f) {
                hurt.beat = 0.25f;
                hurt.shown = !hurt.shown;
            }
        }
        if (health > 0.0f && health < _lastHealth[i]) {
            hurt.shown = true;
            if (hurt.left <= 0.0f)
                hurt.beat = 0.25f;
            hurt.left = 2.0f;
        }
        _lastHealth[i] = health;
        // The hover fades in and out at 4 a second (0x481760).
        _hover[i] = int(i) == _hovered ? std::min(1.0f, _hover[i] + dt * 4.0f) : std::max(0.0f, _hover[i] - dt * 4.0f);
    }
    // Those taken off the team are taken off the bar, the rest moving up
    // (0x5bea57, 0x5b7060).
    int slot = 0;
    _choiceMade = _choiceMade || selected >= 0 || std::find(_chosen.begin(), _chosen.end(), true) != _chosen.end();
    for (const int officer : bar()) {
        const auto i = size_t(officer);
        if (i >= _team.size())
            continue;
        const int x = tx + iconX;
        const int y = ty + iconY + slot++ * spacing;
        blit16(screen, picture("Team Bar/Member Background"), x - iconX, y - iconY);
        // A head's colour goes to full as its officer's chosen and to none
        // as they're not, at 4 a second (0x481820, 0x4db610). It's kept
        // with the officer from mission to mission, full only as they're
        // first in one (0x5b8df7, 0x480780). Every head's set each time
        // anyone's chosen, and not before (0x5c6170), so till then they stay
        // as they began: all in colour in Missions 01 and 03's footage,
        // Thatcher grey in Mission 13's, as Mission 12 left her.
        float &colour = _headColour[i];
        if (_choiceMade) {
            const bool chosen = int(i) == selected || (i < _chosen.size() && _chosen[i]);
            colour = chosen ? std::min(1.0f, colour + dt * 4.0f) : std::max(0.0f, colour - dt * 4.0f);
        }
        if (colour >= 1.0f || colour <= 0.0f) {
            const image::Image &head = colour >= 1.0f ? _heads[i] : _greyHeads[i];
            blit16(screen, head, x + offX - head.w / 2, y + offY - head.h / 2);
        } else {
            const image::Image head = tintHead(_heads[i], colour);
            blit16(screen, head, x + offX - head.w / 2, y + offY - head.h / 2);
        }
        // Their field's icon over the head's corner, by its top left, chosen
        // or not (0x5e2a72; loaded as "<field> Icon", 0x480d8f).
        blit16(screen, picture("Team Bar/" + _team[i].field + " Icon"), x + classX, y + classY);
        // With no health left, the Static Overlay over their head, centred
        // on it, a frame of it at random each time its frames per second
        // move it on (0x5e3080, 0x5e3590).
        if (i < _health.size() && _health[i] <= 0.0f) {
            const Animation &noise = sequence("Static Overlay");
            if (!noise.frames.empty()) {
                const uint64_t tick = noise.fps > 0.0f ? uint64_t(double(now) * double(noise.fps) / 1000.0) : 0;
                uint32_t r = uint32_t(tick * 2654435761u) ^ uint32_t(i * 40503u);
                r = r * 1103515245u + 12345u;
                const image::Image &frame = noise.frames[(r >> 16) % noise.frames.size()].image;
                blit16(screen, frame, x + offX - frame.w / 2, y + offY - frame.h / 2);
            }
        }
        const auto font = _fieldFonts.find(_team[i].field);
        if (font != _fieldFonts.end() && font->second.loaded())
            font->second.draw(screen, x + fieldX, y + fieldY, _team[i].name());
        // Health: the background, then the foreground over it cut to its
        // bottom rows, as many as the background's height times how whole
        // they are, the fraction dropped (0x5e2f50, 0x5e2ff6).
        const image::Image &back = picture("Team Bar/Health Bar Background");
        blit16(screen, back, x + healthX, y + healthY);
        const image::Image &bar = picture("Team Bar/Health Bar Foreground");
        const float whole = i < _health.size() ? std::clamp(_health[i], 0.0f, 1.0f) : 1.0f;
        const int shown = std::min(bar.h, int(float(back.h) * whole));
        if (shown > 0) {
            image::Image part;
            part.w = bar.w;
            part.h = shown;
            part.rgba.assign(bar.rgba.end() - ptrdiff_t(size_t(shown) * size_t(bar.w) * 4), bar.rgba.end());
            blit16(screen, part, x + healthX, y + healthY + bar.h - shown);
        }
        // Over the head, Hover Background as the pointer's over them on the
        // map, drawn at its fade's level, which the drawers take as its
        // opacity (0x5e2ac0, 0x44dae0, 0x44f8d0); and Damage Background
        // while a hurt shows it (0x5e2be0).
        if (_hover[i] > 0.0f) {
            const image::Image &lit = picture("Team Bar/Hover Background");
            blit16(screen, lit, x + hoverX - lit.w / 2, y + hoverY - lit.h / 2, int(_hover[i] * 255.0f));
        }
        if (_hurt[i].shown) {
            const image::Image &hurt = picture("Team Bar/Damage Background");
            blit16(screen, hurt, x + hoverX - hurt.w / 2, y + hoverY - hurt.h / 2);
        }
    }

    // The button box, its buttons as they start (0x476362, inferred for
    // which pictures).
    int bx = 0;
    int by = 0;
    readPoint(_custom, "Button Box Pos", bx, by);
    blit16(screen, picture("Button Box/Background"), bx, by);
    for (const BoxButton &b : kBoxButtons) {
        int x = 0;
        int y = 0;
        readPoint(_custom, b.key, x, y);
        std::string name = b.picture;
        // The move button shows how the chosen officer moves.
        if (&b == &kBoxButtons[0])
            name = _move == 1 ? "Run Button" : _move == 2 ? "Crouch Button" : "Walk Button";
        // The sound button held down while the noises show (inferred); the
        // vision button by its state (0x4765c0).
        if (&b == &kBoxButtons[2] && _listening)
            name = "Sound Press";
        if (&b == &kBoxButtons[1])
            name = _vision == 1 ? "Vision Select" : _vision == 2 ? "Vision Press" : "Vision Default";
        blit16(screen, picture("Button Box/" + name), bx + x, by + y);
    }
    int cancelX = 0;
    int cancelY = 0;
    int textX = 0;
    int textY = 0;
    readPoint(_custom, "CancelOrdersButton Pos", cancelX, cancelY);
    readPoint(_custom, "CancelOrdersButton Text Pos", textX, textY);
    if (_font.loaded()) {
        const std::string label = readText(_custom, "CancelOrdersButton Text");
        const int w = picture("Button Box/Cancel Orders Default").w;
        _font.draw(screen, bx + cancelX + (w - _font.width(label)) / 2 + textX, by + cancelY + textY, label);
    }

    // The inventory: the chosen officer's items along its bar (0x41aba7,
    // inferred for their order: as the roster lists them).
    int vx = 0;
    int vy = 0;
    int barX = 0;
    int barY = 0;
    int px = 0;
    int py = 0;
    int nx = 0;
    int ny = 0;
    int iw = 0;
    int ih = 0;
    readPoint(_custom, "Inventory Pos", vx, vy);
    readPoint(_custom, "Inventory Bar Offset", barX, barY);
    readPoint(_custom, "Inventory Previous Button Pos", px, py);
    readPoint(_custom, "Inventory Next Button Pos", nx, ny);
    readPoint(_custom, "Inventory Icon Size", iw, ih);
    const int gap = number(_custom, "Inventory Icon Spacing", 2);
    const image::Image &inv = picture("Inventory/Background");
    blit16(screen, inv, vx, vy);
    blit16(screen, picture("Inventory/Previous Inventory Item Default"), vx + px, vy + py);
    blit16(screen, picture("Inventory/Next Inventory Item Default"), vx + nx, vy + ny);
    // A place for each item type (0x423f70): an empty one darkened (10,
    // 10, 40, half see-through), else its item in its frame, the chosen
    // one on its Selected Icon Background (0x41ae4b), its uses left in its
    // corner.
    _slots.clear();
    _fullSlots.clear();
    // An item in its frame, the chosen one's Selected Icon Background over
    // that (0x423190, 0x422e2d), its uses left in its corner. On the bar,
    // the More Indicator over those whatever the item, under its icon, so
    // seen only where the icon leaves its corner clear (0x422e69, 0x41ae65);
    // the full inventory's places are handed none (0x424a85).
    const auto drawItem = [&](int item, int x, int y, bool more) {
        const Held &held = _held[size_t(item)];
        const auto def = _items.find(held.name);
        // The frame and the chosen one's background centred on the place,
        // as the icon is (0x422e09, 0x422e48); the full inventory's items
        // likewise, each over black (0x423188, 0x423358).
        const auto centred = [&](const image::Image &pic) {
            blit16(screen, pic, x + (iw - pic.w) / 2, y + (ih - pic.h) / 2);
        };
        centred(picture("Inventory/Item Frame"));
        if (item == _heldChosen)
            centred(picture("Inventory/Selected Icon Background"));
        if (more)
            centred(picture("Inventory/More Indicator"));
        if (def != _items.end()) {
            auto found = _icons.find(def->second.iconImage);
            if (found == _icons.end())
                found = _icons
                            .emplace(def->second.iconImage,
                                     cachePicture(_data, "Inventory/Icon Frames/" + def->second.iconImage))
                            .first;
            const image::Image &icon = found->second;
            blit16(screen, icon, x + (iw - icon.w) / 2, y + (ih - icon.h) / 2);
        }
        // Its uses left by its Count Format String, or its Empty String with
        // none, at the place's bottom left, 2 in and 3 up (0x422fa2); none
        // for one that's never used up.
        if (held.count >= 0 && _font.loaded() && def != _items.end()) {
            std::string count = def->second.emptyText;
            if (held.count > 0) {
                count = def->second.countFormat;
                if (const size_t at = count.find("%d"); at != std::string::npos)
                    count.replace(at, 2, std::to_string(held.count));
            }
            _font.draw(screen, x + 2, y + ih - _font.height() - 3, count);
        }
    };
    if (_full && _fullLeft && now - _fullLeft >= 1500)
        _full = false;
    if (!_held.empty() && iw > 0) {
        int x = vx + barX;
        std::vector<int> columns; // each place's x
        for (const Place &place : _places) {
            if (x + iw > vx + nx)
                break;
            columns.push_back(x);
            const int y = vy + barY;
            if (place.item < 0 || size_t(place.item) >= _held.size()) {
                for (int row = std::max(0, y); row < std::min(screen.h, y + ih); ++row)
                    for (int col = std::max(0, x); col < std::min(screen.w, x + iw); ++col) {
                        uint8_t *p = screen.row(row) + col * 4;
                        p[0] = uint8_t((p[0] + 10) / 2);
                        p[1] = uint8_t((p[1] + 10) / 2);
                        p[2] = uint8_t((p[2] + 40) / 2);
                    }
                _slots.push_back({x, y, kEmptySlot});
                x += iw + gap;
                continue;
            }
            drawItem(place.item, x, y, true);
            _slots.push_back({x, y, place.item});
            x += iw + gap;
        }
        // The full inventory: over each place, all the officer's items of
        // its type, one above another from an icon and a space over the
        // bar, each on black (0x424880).
        for (size_t p = 0; _full && p < columns.size(); ++p) {
            int y = vy + barY;
            for (const int item : _places[p].items) {
                if (item < 0 || size_t(item) >= _held.size())
                    continue;
                y -= ih + gap;
                const int cx = columns[p];
                for (int row = std::max(0, y); row < std::min(screen.h, y + ih); ++row)
                    for (int col = std::max(0, cx); col < std::min(screen.w, cx + iw); ++col) {
                        uint8_t *px = screen.row(row) + col * 4;
                        px[0] = px[1] = px[2] = 0;
                        px[3] = 255;
                    }
                drawItem(item, cx, y, false);
                _fullSlots.push_back({cx, y, item});
            }
        }
        // The chosen item's name over the bar a while after it's chosen, in
        // the bar's Trek Small (0x41ad95), centred at Inventory Title Pos
        // (inferred).
        if (_itemTitle && _heldChosen >= 0 && size_t(_heldChosen) < _held.size() && _font.loaded()) {
            std::string name = _held[size_t(_heldChosen)].name;
            name = name.substr(name.rfind('/') + 1);
            int tx = 0;
            int ty = 0;
            readPoint(_custom, "Inventory Title Pos", tx, ty);
            _font.draw(screen, vx + tx - _font.width(name) / 2, vy + ty, name);
        }
    }

    // The pause button.
    int pauseX = 0;
    int pauseY = 0;
    pausePlace(pauseX, pauseY);
    // Held down while time's stopped, lit under the mouse (0x5c3cb7).
    const image::Image &pauseDefault = picture("Pause Time Button/Pause Time Default");
    const bool overPause = _mouseX >= pauseX && _mouseY >= pauseY && _mouseX < pauseX + pauseDefault.w &&
                           _mouseY < pauseY + pauseDefault.h;
    blit16(screen,
           picture(_paused     ? "Pause Time Button/Pause Time Press"
                   : overPause ? "Pause Time Button/Pause Time Hover"
                               : "Pause Time Button/Pause Time Default"),
           pauseX, pauseY);
    // On it at TimeOffset Pos, the mission's time, blue, or red with time
    // stopped (0x5c4060), going brighter and darker with the strip, as a
    // recording shows.
    int timeX = 0;
    int timeY = 0;
    readPoint(_custom, "TimeOffset Pos", timeX, timeY);
    const Font &clock = panelFont(_paused ? "Trek Title Red" : "Trek Title Blue");
    if (clock.loaded())
        clock.draw(screen, pauseX + timeX, pauseY + timeY, clockText(_missionTime), 255,
                   _paused ? pauseBrightness(now) : 1.0f);
}

void GameHud::drawMarks(Surface &screen, int left, int top, uint64_t now) {
    // On the minimap (0x4ddf50): a dot of (128, 128, 255) for an officer,
    // red for an enemy; a square of (64, 64, 255) for a point of interest,
    // shrinking from 4 pixels each side of it, round again every 4/1.5
    // seconds (0x4de220).
    const float seconds = float(now - std::min(now, _pulseLast)) / 1000.0f;
    _pulseLast = now;
    _pulse = std::fmod(_pulse + seconds * 1.5f, 4.0f);
    const auto dot = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b) {
        if (x < 0 || y < 0 || x >= screen.w || y >= screen.h)
            return;
        uint8_t *p = screen.row(y) + x * 4;
        p[0] = r;
        p[1] = g;
        p[2] = b;
    };
    const int half = int(4.0f - _pulse);
    for (const Mark &m : _marks) {
        const int x = left + int(m.x * float(_minimap.w) / float(_mapW));
        const int y = top + int(m.y * float(_minimap.h) / float(_mapH));
        if (m.kind == Mark::kOfficer)
            dot(x, y, 128, 128, 255);
        else if (m.kind == Mark::kEnemy)
            dot(x, y, 255, 0, 0);
        else if (half > 0)
            for (int k = -half; k <= half; ++k) {
                dot(x + k, y - half, 64, 64, 255);
                dot(x + k, y + half, 64, 64, 255);
                dot(x - half, y + k, 64, 64, 255);
                dot(x + half, y + k, 64, 64, 255);
            }
    }
}

const ItemDefinition *GameHud::chosenItem() const {
    if (_heldChosen < 0 || size_t(_heldChosen) >= _held.size())
        return nullptr;
    const auto it = _items.find(_held[size_t(_heldChosen)].name);
    return it != _items.end() ? &it->second : nullptr;
}

const Animation &GameHud::sequence(const std::string &name) {
    auto it = _sequences.find(name);
    if (it == _sequences.end()) {
        Animation a;
        (void)a.load(_data, name);
        it = _sequences.emplace(name, std::move(a)).first;
    }
    return it->second;
}

const Font &GameHud::panelFont(const std::string &name) {
    auto it = _panelFonts.find(name);
    if (it == _panelFonts.end()) {
        it = _panelFonts.emplace(name, Font()).first;
        (void)it->second.load(_data, name);
    }
    return it->second;
}

void GameHud::drawDecoyWave(Surface &screen, const TextObject *panel, int x, int y, uint64_t now) {
    // Its phase goes on a second a second while it's shown, its noise
    // back down to none (0x4450e0).
    const float seconds = float(now - std::min(now, _waveLast)) / 1000.0f;
    _waveLast = now;
    _wavePhase += seconds;
    _waveNoise = std::max(0.0f, _waveNoise - seconds);
    // A green dot a column inside its Sound Background, 4 in from each
    // side (0x445000, 0x444e60): a sine a quarter of the half-height high,
    // 4 waves across, moving 5 radians a second; with noise, more waves
    // and a jitter of up to 0.75 of the half-height, most in the middle,
    // both fading with it.
    const image::Image &frame = picture("Info Bar/Audio Decoy/Sound Background");
    int bx = 0;
    int by = 0;
    readPoint(panel, "Sound Background Pos", bx, by);
    bx += x;
    by += y;
    const int w = frame.w - 8;
    const float half = float(frame.h - 8) * 0.5f;
    const float mid = float(by + 4) + half;
    const float noise = _waveNoise / kWaveNoiseTime;
    const float waves = noise * 6.0f + 4.0f;
    const float fade = std::cos((1.0f - noise) * kPi / 2.0f);
    for (int i = 0; i < w; ++i) {
        _waveRandom = _waveRandom * 1103515245u + 12345u;
        const float jitter = (float((_waveRandom >> 8) & 0xffff) / 65535.0f * 1.5f - 0.75f) * half;
        const float u = float(i) / float(w);
        const float wave = std::sin(u * 2.0f * kPi * waves + _wavePhase * 5.0f) * half * 0.25f;
        const int py = int(std::lround(mid + wave + std::sin(u * kPi) * fade * jitter));
        const int px = bx + 4 + i;
        if (px >= 0 && py >= 0 && px < screen.w && py < screen.h) {
            uint8_t *p = screen.row(py) + px * 4;
            p[0] = 0;
            p[1] = 255;
            p[2] = 0;
        }
    }
    blit16(screen, frame, bx, by);
}

void GameHud::drawItemPanel(Surface &screen, int x, int y, uint64_t now) {
    // The chosen item's Info Renderer: its Background Sequence, and what
    // its kind shows on it (0x534a70).
    const ItemDefinition *item = chosenItem();
    if (!item || !item->infoRenderer)
        return;
    const TextObject *panel = item->infoRenderer.get();
    blitBy(screen, sequence(readText(panel, "Background Sequence")).at(now), x, y);
    // Its sequences are placed from the point the info bar hands it, its
    // Info Renderer Pos (0x4deb03, 0x534b52: the Phaser Indicator Pos 0,-8
    // from there); its pictures and words from the info bar's corner, with
    // nothing added (0x534d61).
    const auto at = [&](const char *key, int &px, int &py) {
        px = 0;
        py = 0;
        readPoint(panel, key, px, py);
        px += _barX;
        py += _barY;
    };
    const auto fromPoint = [&](const char *key, int &px, int &py) {
        px = 0;
        py = 0;
        readPoint(panel, key, px, py);
        px += x;
        py += y;
    };
    int px = 0;
    int py = 0;
    const std::string &kind = panel->className;
    const Font &window = panelFont(readText(_custom, "Info Window Font"));
    if (kind == "CGenericInfoRenderer" || kind == "CAudioDecoyInfoRenderer") {
        // Its Text, wrapped in its Text Size, typed out at 90 characters a
        // second from when it's shown (0x568d68, 0x4d6987).
        int w = 0;
        int h = 0;
        readPoint(panel, "Text Size", w, h);
        at("Text Pos", px, py);
        const std::string text = readText(panel, "Text");
        const size_t typed = size_t(double(now - _panelSince) * kGenericTypeSpeed / 1000.0);
        if (window.loaded())
            window.drawWrapped(screen, px, py, w, std::string_view(text).substr(0, std::min(typed, text.size())),
                               Font::Align::kLeft);
        if (kind == "CAudioDecoyInfoRenderer")
            drawDecoyWave(screen, panel, x, y, now);
    } else if (kind == "CPhaserInfoRenderer") {
        // Its power: the indicator cut to its energy's share of its width,
        // from the left, red ticks 4 high along its top a shot's Energy Use
        // apart and at either end (0x534890); its damage and range, as the
        // item has them now (enhanced, or "---" for damage while its Weapon
        // Setting is Stun, 0x5cfff0), and, overloaded, the seconds left at
        // Overload Offset (0x534c80); and its STUN or KILL as it's set, in their
        // fonts, on the toolkit's toggle, and OVERLOAD likewise, for an
        // item that can overload (0x534ed1).
        fromPoint("Phaser Indicator Pos", px, py);
        if (const Animation::Picture *power =
                sequence(readText(panel, "Phaser Power Indicator Sequence")).frame(0, 0)) {
            const int left = px - power->originX;
            const int top = py - power->originY;
            const int w = power->image.w;
            const float energy = std::clamp(_energy, 0.0f, 100.0f);
            blitBy(screen, power, px, py, 1.0f, 255, INT_MIN, left + int(float(w) * energy / 100.0f));
            const float shots = 100.0f / (item->energyUse > 0.0f ? item->energyUse : 1.0f);
            const auto tick = [&](int x) {
                for (int y = std::max(0, top - kTickHigh); y < std::min(top, screen.h); ++y)
                    if (x >= 0 && x < screen.w) {
                        uint8_t *p = screen.row(y) + x * 4;
                        p[0] = 255;
                        p[1] = 0;
                        p[2] = 0;
                    }
            };
            tick(left);
            for (int k = 1; float(k) < shots; ++k)
                tick(left + int(float(w) / shots * float(k)));
            tick(left + w);
        }
        const Font &font = panelFont(readText(panel, "Phaser Font"));
        char text[48];
        if (_stun)
            std::snprintf(text, sizeof text, "Damage: ---");
        else
            std::snprintf(text, sizeof text, "Damage: %3.0f", double(item->weaponDamage * _enhancement));
        at("Phaser Damage Pos", px, py);
        if (font.loaded())
            font.draw(screen, px, py, text);
        std::snprintf(text, sizeof text, "Range: %3.0f", double(item->range * _enhancement));
        at("Phaser Range Pos", px, py);
        if (font.loaded())
            font.draw(screen, px, py, text);
        if (_overload >= 0.0f) {
            std::snprintf(text, sizeof text, "OVERLOAD: %1.1f", double(_overload));
            at("Overload Offset", px, py);
            if (font.loaded())
                font.draw(screen, px, py, text);
        }
        const auto toggle = [&](const char *pos, const char *textPos, bool on, const char *onText, const char *onFont,
                                const char *offText, const char *offFont) {
            at(pos, px, py);
            blit16(screen, picture(on ? "Inventory/Toggle Press" : "Inventory/Toggle Default"), px, py);
            int tx = 0;
            int ty = 0;
            readPoint(panel, textPos, tx, ty);
            const Font &f = panelFont(readText(panel, on ? onFont : offFont));
            if (f.loaded())
                f.draw(screen, px + tx, py + ty, readText(panel, on ? onText : offText));
        };
        if (item->multipleSettings)
            toggle("Stun Pos", "Stun Text Pos", _stun, "Stun On Text", "Stun On Font", "Stun Off Text",
                   "Stun Off Font");
        if (item->overloadable)
            toggle("Overload Pos", "Overload Text Pos", _overload >= 0.0f, "Overload On Text", "Overload On Font",
                   "Overload Off Text", "Overload Off Font");
    } else if (kind == "CDetonateInfoRenderer") {
        // Its button, its words on it; and how many mines are left, beside
        // its Count Text (inferred for the count's place after it). Held
        // down on, the button's Press picture, red as its words, which go
        // into it; it has no Hover (a recording, Mission 15 at 1317).
        at("Detonate Button Pos", px, py);
        const bool pressed = _detonateHeld && overDetonate(_mouseX, _mouseY);
        blit16(screen,
               picture(pressed ? "Info Bar/Remote Mine/Detonate Press" : "Info Bar/Remote Mine/Detonate Default"), px,
               py);
        int tx = 0;
        int ty = 0;
        readPoint(panel, "Detonate Button Text Pos", tx, ty);
        const Font &button = panelFont(readText(panel, "Detonate Button Font"));
        if (button.loaded())
            button.draw(screen, px + tx, py + ty, readText(panel, "Detonate Button Text"));
        const Font &count = panelFont(readText(panel, "Count Font"));
        at("Count Text Pos", px, py);
        if (count.loaded() && _heldChosen >= 0) {
            const std::string text =
                readText(panel, "Count Text") + ": " + std::to_string(std::max(0, _held[size_t(_heldChosen)].count));
            count.draw(screen, px, py, text);
        }
    } else if (kind == "CChargedItemInfoRenderer") {
        // Its charge: the foreground indicator over the background one,
        // cut to as much as is left (Clip Foreground As Charge Indicator),
        // and as a percentage; its button, on or off, with its words
        // (inferred for where each is drawn, and the percentage's form).
        fromPoint("Indicator Position", px, py);
        blitBy(screen, sequence(readText(panel, "Background Indicator Sequence")).frame(0, 0), px, py);
        if (const Animation::Picture *fore = sequence(readText(panel, "Foreground Indicator Sequence")).frame(0, 0)) {
            Animation::Picture cut = *fore;
            if (panel->integer("Clip Foreground As Charge Indicator").value_or(0)) {
                const int w = int(float(cut.image.w) * std::clamp(_energy, 0.0f, 100.0f) / 100.0f);
                image::Image part;
                part.w = w;
                part.h = cut.image.h;
                for (int row = 0; row < cut.image.h; ++row) {
                    const auto from = cut.image.rgba.begin() + ptrdiff_t(size_t(row) * size_t(cut.image.w) * 4);
                    part.rgba.insert(part.rgba.end(), from, from + ptrdiff_t(size_t(w) * 4));
                }
                cut.image = std::move(part);
            }
            if (cut.image.w > 0)
                blitBy(screen, &cut, px, py);
        }
        const Font &font = panelFont(readText(panel, "Button Font"));
        at("Percent Pos", px, py);
        if (font.loaded())
            font.draw(screen, px, py, std::to_string(int(std::lround(std::clamp(_energy, 0.0f, 100.0f)))) + "%");
        if (panel->integer("Show Activate Button").value_or(0)) {
            at("Button Pos", px, py);
            blit16(screen, picture(readText(panel, _chargeOn ? "Button On Frame" : "Button Off Frame")), px, py);
            int tx = 0;
            int ty = 0;
            readPoint(panel, "Button Text Pos", tx, ty);
            if (font.loaded())
                font.draw(screen, px + tx, py + ty, readText(panel, _chargeOn ? "Button On Text" : "Button Off Text"));
        }
    } else if (kind == "CPsycheDisplacementInfoRenderer" || kind == "CPsycheControllerInfoRenderer") {
        // Its charge, the meter's frame as much as is left of its frames,
        // and as a percentage; taking an enemy over, BREAK CONTROL and
        // CENTER on the Psyche buttons (0x54a42e), else its Text in its
        // Text Width (inferred: the two share a place). The taken enemy's
        // own (the Psyche Displacement Controller's) has BREAK CONTROL
        // alone.
        const Animation &meter = sequence(readText(panel, "Meter Sequence"));
        const int frames = std::max(1, meter.perDirection());
        const int frame = int(std::lround(std::clamp(_energy, 0.0f, 100.0f) / 100.0f * float(frames - 1)));
        fromPoint("Indicator Position", px, py);
        blitBy(screen, meter.frame(frame, 0), px, py);
        at("Percent Pos", px, py);
        if (window.loaded())
            window.draw(screen, px, py, std::to_string(int(std::lround(std::clamp(_energy, 0.0f, 100.0f)))) + "%");
        if (_chargeOn) {
            const image::Image &button = picture("Info Bar/Psyche Displacement/Psyche Default");
            for (const char *which : {"Activate", "Center"}) {
                const std::string key = std::string(which) + " Button";
                if (!panel->value(key + " Pos"))
                    continue;
                at((key + " Pos").c_str(), px, py);
                blit16(screen, button, px, py);
                int tx = 0;
                int ty = 0;
                readPoint(panel, key + " Text Pos", tx, ty);
                const Font &font = panelFont(readText(panel, key + " Font"));
                const std::string label = readText(panel, key + " Text");
                if (font.loaded())
                    font.draw(screen, px + tx + (button.w - font.width(label)) / 2, py + ty, label);
            }
        } else if (window.loaded()) {
            at("Text Pos", px, py);
            window.drawWrapped(screen, px, py, int(panel->integer("Text Width").value_or(0)), readText(panel, "Text"),
                               Font::Align::kLeft);
        }
    } else if (kind == "CTricorderInfoRenderer") {
        // What it's said, typed out, at Rules.txt's Tricorder Pos in its
        // Tricorder Size.
        int tx = 0;
        int ty = 0;
        int tw = 0;
        int th = 0;
        readPoint(_custom, "Tricorder Pos", tx, ty);
        readPoint(_custom, "Tricorder Size", tw, th);
        if (window.loaded())
            window.drawWrapped(screen, x + tx, y + ty, tw, _scan.substr(0, std::min(_scanTyped, _scan.size())),
                               Font::Align::kLeft);
    }
}

} // namespace reluva::stawayteam
