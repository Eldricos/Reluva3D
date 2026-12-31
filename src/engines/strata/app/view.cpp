// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/app/view.h"

#include "common/maths.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <cmath>

namespace reluva::strata {

Camera playerCamera(const World &world, float frac, const MouseView &mouse, int player) {
    const Actor &p = world.player(player);
    const PlayerState &ps = world.playerState(player);
    Camera cam;
    cam.pos = p.prevPos + (p.pos - p.prevPos) * frac;
    // The whole eye between ticks, not the feet alone: its bob and its easing after a step move smoothly too.
    cam.z = ps.prevViewZ + (world.viewZ(player) - ps.prevViewZ) * frac;
    // What the view showed of the mouse's motion before the last tick stays shown, so only the rest moves on, the
    // short way round: the mouse's own may be more than half a turn. After a jump, the previous view has it.
    const float tickedTurn = world.viewJumped(player) ? 0 : mouse.tickedTurn;
    const float tickedLook = world.viewJumped(player) ? 0 : mouse.tickedLook;
    const float turned = tickedTurn + wrapAngle(p.angle - ps.prevAngle - tickedTurn) * frac;
    cam.angle = ps.prevAngle + turned + mouse.pendingTurn;
    const float looked = tickedLook + (ps.pitch - ps.prevPitch - tickedLook) * frac;
    cam.pitch = std::clamp(ps.prevPitch + looked + mouse.pendingLook, -rules::kMaxPitch, rules::kMaxPitch);
    cam.sector = p.sector;
    return cam;
}

void worldSprites(const World &world, const SpriteSet &sprites, float frac, Vec2 eye, std::vector<SpriteInstance> &out,
                  int viewer) {
    out.clear();
    const auto &actors = world.actors();
    const ThingCatalog &catalog = world.catalog();
    for (size_t i = 0; i < actors.size(); ++i) {
        const Actor &a = actors[i];
        if (int(i) == viewer || (a.flags & actorflag::kRemoved))
            continue;
        const ThingDef &d = catalog[a.def];
        // A player, or the body one left, is player1's; any other place is only a place.
        const bool person =
            world.isPlayer(int(i)) || (d.kind == ThingKind::kPlayerStart && (a.flags & actorflag::kCorpse));
        if (!person && (d.kind == ThingKind::kPlayerStart || d.kind == ThingKind::kTeleportDest))
            continue;
        const State &st = catalog.states()[size_t(a.state)];
        SpriteInstance s;
        s.pos = a.prevPos + (a.pos - a.prevPos) * frac;
        s.z = a.prevZ + (a.z - a.prevZ) * frac;
        const int colour = person ? (world.isPlayer(int(i)) ? int(i) : a.tag) : 0;
        const std::string coloured = colour > 0 ? playerFrame(st.frame, colour) : std::string();
        s.frame = &sprites.view(colour > 0 ? std::string_view(coloured) : std::string_view(st.frame),
                                viewFrom(s.pos, a.angle, eye), s.flip);
        s.sector = a.sector;
        s.shadow = (d.flags & defflag::kShadow) && !(a.flags & actorflag::kCorpse);
        s.translucent = (d.flags & defflag::kTranslucent) != 0;
        s.id = uint32_t(i);
        s.bright = st.bright;
        out.push_back(s);
    }
}

void drawnPlanes(const World &world, float frac, std::vector<PlaneHeights> &out) {
    const std::vector<Sector> &sectors = world.level().sectors;
    out.resize(sectors.size());
    for (size_t i = 0; i < sectors.size(); ++i) {
        const float floorFrom = world.prevFloorZ(int(i));
        const float ceilFrom = world.prevCeilZ(int(i));
        out[i] = {floorFrom + (sectors[i].floorZ - floorFrom) * frac, ceilFrom + (sectors[i].ceilZ - ceilFrom) * frac};
    }
}

int muzzleLight(const World &world, bool lessFlashing, int player) {
    const PlayerState &ps = world.playerState(player);
    if (ps.flashTics <= 0 || world.player(player).health <= 0)
        return 0;
    const int full = world.catalog().weapon(ps.weapon).flashLight;
    // The last tick dims it, so it falls away rather than going out at once.
    const int light = ps.flashTics == 1 ? full / 2 : full;
    return lessFlashing ? light / 3 : light;
}

void drawWeapon(Frame &frame, const World &world, const SpriteSet &sprites, const Palette &palette, float frac,
                int player) {
    const PlayerState &ps = world.playerState(player);
    const Actor &p = world.player(player);
    if (p.health <= 0)
        return;
    const WeaponDef &w = world.catalog().weapon(ps.weapon);
    // A blow shows for its first 10 ticks, or the whole of a shorter cooldown.
    const bool firing = ps.flashTics > 0 || (w.melee && ps.cooldown > std::max(0, w.cooldown - 10));
    const std::string *name = &w.frames[0];
    if (firing)
        name = &w.frames[1];
    else if (ps.cooldown > 6)
        name = &w.frames[2];
    const SpriteFrame &f = sprites.get(*name);
    const float scale = float(frame.h) / 200.0f;

    // Swaying with the walk; lowered while switching.
    const float phase = ps.bobPhase + 2 * kPi / 34 * frac;
    const float sway = ps.bob * 2.2f * world.viewBob;
    float dx = maths::cos(phase) * sway;
    float dy = std::fabs(maths::sin(phase)) * sway;
    if (ps.switchTics > 0) {
        const int half = rules::kSwitchTics / 2;
        const float lowered = ps.switchTics > half ? float(rules::kSwitchTics - ps.switchTics) / float(half)
                                                   : float(ps.switchTics) / float(half);
        dy += lowered * 110;
    }
    if (firing && ps.weapon != kFist)
        dy += 3;

    int level = kLightLevels - 1;
    int tint = 0;
    if (p.sector != kNone) {
        const Sector &sec = world.level().sectors[size_t(p.sector)];
        level = std::clamp(sec.light * kLightLevels / 256 + 2, 0, kLightLevels - 1);
        tint = sec.tint;
    }
    if (firing && ps.weapon != kFist)
        level = kLightLevels - 1;
    // In the room's coloured light, but too near for its fog.
    const uint8_t *shade = palette.shade(level, tint, 0, 0);

    const float x0 = float(frame.w) / 2 + dx * scale - float(f.originX) * scale;
    const float y0 = float(frame.h) + (dy + 4) * scale - float(f.originY) * scale;
    const int cStart = std::max(0, int(x0));
    const int cEnd = std::min(frame.w, int(x0 + float(f.w) * scale) + 1);
    const int rStart = std::max(0, int(y0));
    const int rEnd = std::min(frame.h, int(y0 + float(f.h) * scale) + 1);
    for (int col = cStart; col < cEnd; ++col) {
        const int tx = int((float(col) + 0.5f - x0) / scale);
        if (tx < 0 || tx >= f.w)
            continue;
        for (int row = rStart; row < rEnd; ++row) {
            const int ty = int((float(row) + 0.5f - y0) / scale);
            if (ty < 0 || ty >= f.h)
                continue;
            const uint8_t c = f.px[size_t(tx * f.h + ty)];
            if (c != kTransparent)
                frame.row(row)[col] = shade[c];
        }
    }
}

} // namespace reluva::strata
