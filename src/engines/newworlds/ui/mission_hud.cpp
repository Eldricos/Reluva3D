// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/ui/mission_surface.h"
#include "engines/newworlds/pages/viewers.h"

#include "engines/newworlds/formats/paths.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace reluva::newworlds {

namespace {

// The vehicle menu's list of the side's orders (exe.md#vehicle-production:
// one list for all the yards): those in work at a yard first, in the
// list's order, then the player's waiting, as the yards will take them
// (the highest priority first, the oldest first within it). A building's
// request for a worker bee has no entry until a yard starts on it.
std::vector<const Economy::VehicleJob *> ordersShown(const Economy &e) {
    std::vector<const Economy::VehicleJob *> out;
    for (const Economy::VehicleJob &j : e.vehicleJobs())
        if (j.yard)
            out.push_back(&j);
    for (int priority = 2; priority >= 0; --priority)
        for (const Economy::VehicleJob &j : e.vehicleJobs())
            if (!j.yard && !j.asker && j.priority == priority)
                out.push_back(&j);
    return out;
}

// A building's large portrait, per side (gui.md#pictures).
std::string buildingPortrait(std::string_view id, char side) {
    static const struct {
        const char *id;
        const char *fed;
        const char *kln;
        const char *rom;
    } kPortraits[] = {{"colony-hub", "fhub", "kchub", "rchub"},
                      {"construction-yard", "fcy", "kcy", "rcy"},
                      {"vehicle-yard", "fvpy", "kvy", "rvy"},
                      {"resource-processor", "frps", "krps", "rrpp"},
                      {"power-generator", "fpgs1", "kpg1", "rps1"},
                      {"advanced-generator", "fpgs2", "kpg2", "rps2"},
                      {"mining-station", "fms1", "kms1", "rms1"},
                      {"accommodation", "fca", "kcho", "rab"},
                      {"advanced-mining-station", "fms2", "kms2", "rms2"},
                      {"sickbay", "fsb", "ksb", "ruh"},
                      {"science-station", "fss", "kss", "rsb"},
                      {"security-center", "fsc", "ka", "risb"},
                      {"farm", "fhf", "klsf", "rf"},
                      {"storage-facility", "fsfr", "ksf", "rsf"},
                      {"transporter-pad", "flp", "kief", "rlp"},
                      {"landing-pad", "flp", "", ""},
                      {"shield-generator", "fsg", "ksg", "rsg"},
                      {"defensive-weapon", "fpdt", "kdws", "rdsb"},
                      {"defensive-artillery", "fpds", "kdpt", "rddt"}};
    for (const auto &p : kPortraits)
        if (id == p.id)
            return side == 'K' ? p.kln : side == 'R' ? p.rom : p.fed;
    return {};
}

// The menus' one-line roles (Reluva's own words; the game's hover text
// isn't copied).
const char *roleOf(std::string_view id) {
    static const std::pair<const char *, const char *> kRoles[] = {
        {"storage-facility", "KEEPS THE COLONY'S MATERIALS"},
        {"power-generator", "POWERS THE COLONY"},
        {"advanced-generator", "POWERS THE COLONY, MORE"},
        {"construction-yard", "SUPPLIES THE BUILDING SITES"},
        {"vehicle-yard", "BUILDS VEHICLES"},
        {"resource-processor", "TURNS ORE INTO MATERIALS"},
        {"mining-station", "DIGS ORE FROM A DEPOSIT"},
        {"advanced-mining-station", "DIGS ORE FROM A DEPOSIT"},
        {"transporter-pad", "BEAMS PEOPLE DOWN"},
        {"landing-pad", "BRINGS PEOPLE DOWN"},
        {"science-station", "RESEARCH AND LABS"},
        {"sickbay", "LOOKS AFTER THE SICK"},
        {"security-center", "THE COLONY'S SECURITY"},
        {"accommodation", "HOUSES MORE PEOPLE"},
        {"farm", "FEEDS LIFE SUPPORT"},
        {"shield-generator", "SHIELDS WHAT'S ROUND IT"},
        {"defensive-weapon", "A GUN THAT GUARDS THE COLONY"},
        {"defensive-artillery", "SHELLS ATTACKERS FROM AFAR"},
        {"cargo-bee", "CARRIES ORE AND GOODS"},
        {"construction-bee", "PUTS UP BUILDINGS"},
        {"worker-bee", "MOVES GOODS IN AND OUT"},
        {"ground-scout", "FAST, UNARMED, SCANS"},
        {"armed-apc", "CARRIES CREW, CAPTURES"},
        {"unarmed-apc", "CARRIES CREW"},
        {"science-vehicle", "SCANS CLOSE UP"},
        {"mobile-shield-generator", "SHIELDS UNITS ROUND IT"}};
    for (const auto &[n, role] : kRoles)
        if (id == n)
            return role;
    return "";
}

constexpr int kJumpRows = 2; // JUMP TO: an icon's height, in lines
// The build and vehicle menus' portraits: the large ones, 64 x 60.
constexpr int kMenuIconW = 64;
constexpr int kMenuIcon = 60;
// The build and Engineering panels' entries (drawMenu): 90 x 60 cells from
// (50, 25), 65 apart; their text box (20, 218), 127 x 75.
constexpr int kMenuCellX = 50;
constexpr int kMenuCellY = 25;
constexpr int kMenuCellStep = 65;
constexpr int kMenuCellW = 90;
constexpr int kMenuCellH = 60;
constexpr int kMenuTextX = 20;
constexpr int kMenuTextY = 218;
constexpr int kMenuTextW = 127;
constexpr int kMenuTextH = 75;

// The play screen's layout (gui.md#the-in-game-interface), on the 640 x
// 480 screen; a panel's lines of text add to the heights.
// The panels as STNW.exe lays them out (its HUD builder 0x5283d0, from
// descriptors anchored to the screen's edges, 0x548a70): NEW WORLDS
// (W - 162, 0, 162, 315), the TRICORDER (W - 162, H - 167, 162, 167) and
// COMMUNICATIONS ((W - 320) / 2, H - 103, 320, 103). Inside, the frame's
// top bar is 17 high and its sides 12 wide (GameUi::kFrame*).
constexpr int kSideW = 162;
constexpr int kNewWorldsH = 315;
constexpr int kTextLeft = 13; // a panel's lines from its left edge (the multiselection's header, 13)
// NEW WORLDS: at least kNewWorldsH; its first line 19 under its top.
constexpr int kColonyTop = 24;
constexpr int kColonyFoot = 8;
constexpr int kColonyFirstLine = 19;
// TRICORDER: its map (12, 17, 138, 128); COMMS (10, 151, 45 x 12, the long
// pill), ALLY (58, 151, 45, long) and ZOOM (108, 151, 41, the short); its
// readout line over the map's top at (18, 18) (its widget, 0x6651b0).
constexpr int kTricorderH = 167;
constexpr int kTricorderMapX = 12;
constexpr int kTricorderMapY = 17;
constexpr int kTricorderMapW = 138;
constexpr int kTricorderMapH = 128;
constexpr int kTricorderButtonsY = 151;
constexpr int kTricorderReadoutX = 18;
constexpr int kTricorderReadoutY = 18;
// COMMUNICATIONS: 320 x 103; the portrait (12, 17, 64, 64), the text
// (78, 17, 232 x 46); DELETE (11, 86, 52, the short pill), the VCR
// buttons |<, <, >, >| at x 65, 84, 103, 122 (y 86), MISSION (150, 84,
// 70, short), the close box (295, 86).
constexpr int kCommsW = 320;
constexpr int kCommsH = 103;
constexpr int kCommsPortrait = 64;
constexpr int kCommsTextX = 78;
constexpr int kCommsTextW = 232;
constexpr int kCommsTextH = 46;
constexpr int kCommsButtonsY = 86;
// NEW WORLDS' insides (its descriptors and 0x550618, 0x5515b0): its lines
// in white; a material's "= figure" kStockValueX right of its name (a
// recording); JUMP TO's slots kJumpIcon square at x kJumpLeftX and
// kJumpRightX, from y kJumpTop kJumpStep apart; the multiselection's grid
// from y kMultiTop, kMultiRows to a column; its pills (kPillH high) and
// page arrows kPillRise over its foot.
constexpr Color kPanelWhite{255, 255, 255};
constexpr int kStockValueX = 65;
// A selected object's page: a figure's value 70 right of its label.
constexpr int kInfoValueX = 70;
// One object's pages (0x551330, 0x552a10, 0x5542e0): the page area from
// (kPageX, kPageY), kPageW wide; its lines kPageLineH apart; the sections
// from kPageSectionsY down under the header.
constexpr int kPageX = 12;
constexpr int kPageY = 33;
constexpr int kPageW = 138;
constexpr int kPageLineH = 8;
constexpr int kPageSectionsY = 44;
constexpr int kJumpIcon = 32;
constexpr int kJumpLeftX = 35;
constexpr int kJumpRightX = 99;
constexpr int kJumpTop = 110;
constexpr int kJumpStep = 35;
constexpr int kMultiTop = 33;
constexpr int kMultiRows = 5;
constexpr int kPillH = 14;
constexpr int kPillRise = 18;
// Staff: cards 48 high, as many as the panel's inside holds.
constexpr int kStaffRows = 5;
// Its open place: H - 104 (0x529a10); shut, H.
constexpr int kCommsOpenRise = 104;
// The slides' speed (0x549170: the furthest-moving edge at 0.4 pixels a
// millisecond, linear) and how far each panel comes: NEW WORLDS in from
// x = W, the TRICORDER up from y = H - 16.
constexpr float kSlidePerMs = 0.4f;
constexpr int kNewWorldsSlide = kSideW;
constexpr int kTricorderSlide = kTricorderH - 16;
// COMMAND
constexpr int kCommandW = 320;
constexpr int kCommandH = 292;
constexpr int kCommandRows = 4;
constexpr int kCommandRowH = 42;
// The playbook: icons 32 across, in a column 4 apart, kPlaybookRight left
// of the right-hand panels and kPlaybookFoot over the screen's foot; the
// name under the pointer in a bar kPlaybookGap left of its icon, the name
// kPlaybookLabelX and kPlaybookLabelY in from the bar's edges.
constexpr int kPlaybookIcon = 32;
constexpr int kPlaybookGap = 4;
constexpr int kPlaybookRight = 8;
constexpr int kPlaybookFoot = 4;
constexpr int kPlaybookLabelX = 5;
constexpr int kPlaybookLabelY = 3;

constexpr int kStripTop = 2; // the compass strip (or the Tricorder's readout) along the top

// A panel's text buttons: the label kButtonPad in from each end, the
// button kButtonRise above and below its line, kButtonGap to the next in
// its row. COMMUNICATIONS' buttons and ALLY's postures are tighter
// (kTightPad each end; COMMUNICATIONS' as far apart), the menus' arrows
// wider (kArrowPad each end, kArrowGap apart), the quit box's YES and NO
// wider.
constexpr int kButtonPad = 4;
constexpr int kButtonRise = 2;
constexpr int kButtonGap = 4;
constexpr int kTightPad = 3;
constexpr int kArrowPad = 5;
constexpr int kArrowGap = 6;
// A button that is a whole line of a list (a course, an officer's card, a
// site going up, an order, an ALLY race): kRowInset in from the panel's
// sides; the button rows wrap there too.
constexpr int kRowInset = 6;
// A row of buttons along a panel's foot (TRICORDER, COMMUNICATIONS): its
// line kButtonRowFoot and a line above the foot; the line over it (the
// Tricorder's readout, the message's last) kOverButtonRowFoot and two.
constexpr int kButtonRowFoot = 11;
constexpr int kOverButtonRowFoot = 14;
// A selected object's hit points: a bar kHpBarH high, kHpBarGap under its
// lines and over what follows.
constexpr int kHpBarH = 4;
constexpr int kHpBarGap = 2;
// JUMP TO's icons: kJumpGapX between its two columns, kJumpGapY between rows.
constexpr int kJumpGapX = 8;
constexpr int kJumpGapY = 2;
// ALLY: its rows a line and kAllyRowGap apart; a race's postures
// kAllyIndent in from the panel's left.
constexpr int kAllyRowGap = 2;
constexpr int kAllyIndent = 14;
// COMMUNICATIONS: the message beside its sender's 44 x 41 portrait,
// kCommsText from the panel's left, its first line kCommsTop under the top.
constexpr int kCommsText = 58;
constexpr int kCommsTop = 14;
// Escape's box (STNW.exe's yes/no box, 0x535ec0 laid out by 0x535880):
// kQuitW x kQuitH, centred, its frame kDialogEdge all round; the
// portrait at (16, 16), 32 x 32; the question from (52, 16); the YES and
// NO pills centred on x 112 and 212, their tops at 68.
constexpr int kQuitW = 324;
constexpr int kQuitH = 100;
constexpr int kQuitFaceAt = 16;
constexpr int kQuitFace = 32;
constexpr int kQuitTextX = 52;
constexpr int kQuitTextY = 16;
constexpr int kQuitYesX = 112;
constexpr int kQuitNoX = 212;
constexpr int kQuitButtonsY = 68;

// What's drawn over a panel's rectangle while one lives, blended at its end
// over what was there before at the panel's alpha (a fading panel and all
// in it, 0x548bf0 sending its alpha to each of its parts).
class FadeScope {
public:
    FadeScope(Surface &s, int x, int y, int w, int h, float alpha)
        : _s(s), _x0(std::max(0, x)), _y0(std::max(0, y)), _x1(std::min(s.w, x + w)), _y1(std::min(s.h, y + h)),
          _alpha(int(std::lround(alpha))) {
        if (_alpha >= 255 || _x1 <= _x0 || _y1 <= _y0)
            return;
        const size_t rowBytes = size_t(_x1 - _x0) * 4;
        _before.resize(rowBytes * size_t(_y1 - _y0));
        for (int yy = _y0; yy < _y1; ++yy)
            std::copy_n(s.row(yy) + _x0 * 4, rowBytes, _before.data() + rowBytes * size_t(yy - _y0));
    }
    FadeScope(const FadeScope &) = delete;
    FadeScope &operator=(const FadeScope &) = delete;
    ~FadeScope() {
        if (_before.empty())
            return;
        const size_t rowBytes = size_t(_x1 - _x0) * 4;
        for (int yy = _y0; yy < _y1; ++yy) {
            uint8_t *row = _s.row(yy) + _x0 * 4;
            const uint8_t *was = _before.data() + rowBytes * size_t(yy - _y0);
            for (size_t i = 0; i < rowBytes; ++i)
                row[i] = uint8_t(was[i] + (int(row[i]) - int(was[i])) * _alpha / 255);
        }
    }

private:
    Surface &_s;
    int _x0;
    int _y0;
    int _x1;
    int _y1;
    int _alpha;
    std::vector<uint8_t> _before;
};

} // namespace

// A type's small portrait (gui.md#pictures), by the game's type id.
const char *portraitOf(int type) {
    static const std::pair<int, const char *> kPortraits[] = {
        // Hubs, mining stations, defensive weapons and artillery (JUMP TO).
        {23, "fhub_s"},
        {28, "kchub_s"},
        {43, "rchub_s"},
        {45, "fms1_s"},
        {52, "kms1_s"},
        {65, "rms1_s"},
        {80, "fpdt_s"},
        {54, "kdws_s"},
        {81, "rdsb_s"},
        {83, "fpds_s"},
        {82, "kdpt_s"},
        {84, "rddt_s"},
        // Vehicles.
        {8, "fpv_s"},
        {55, "fapc_s"},
        {56, "fapcwt_s"},
        {12, "fwb_s"},
        {13, "fcrgb_s"},
        {14, "fconb_s"},
        {97, "fgs_s"},
        {47, "fptl_s"},
        {9, "fptla_s"},
        {62, "fsv_s"},
        {154, "fmsg_s"},
        {88, "kapc_s"},
        {10, "kdt_s"},
        {229, "kcdt_s"},
        {228, "kmdb_s"},
        {11, "kwb_s"},
        {36, "kpa_s"},
        {37, "kfgs_s"},
        {40, "kapcwt_s"},
        {46, "kcb_s"},
        {95, "ksv_s"},
        {89, "rctp_s"},
        {35, "rct_s"},
        {98, "rfgs_s"},
        {87, "rptl_s"},
        {64, "rapc_s"},
        {230, "rcapc_s"},
        {90, "rcrgb_s"},
        {91, "rconb_s"},
        {92, "rwb_s"},
        {63, "rsv_s"},
        {148, "rt_s"}};
    for (const auto &[id, name] : kPortraits)
        if (id == type)
            return name;
    return "";
}

const char *MissionViewer::pendingOrderName() const {
    switch (_play.pendingOrder) {
    case 's':
        return "> SCIENCE SCAN";
    case 'm':
        return "> MEDICAL SCAN";
    case 'e':
        return "> ENGINEERING SCAN";
    case 'c':
        return "> CAPTURE BUILDING";
    case 'a':
        return "> ATTACK EN ROUTE / ASSAULT";
    case 'p':
        return "> PROTECT";
    default:
        return "";
    }
}

// The Tricorder's relief (exe.md#the-tricorder): blocks the side hasn't
// surveyed, its surveyed ground, and the deposits it has surveyed by ore,
// in the map's palette shifted for the race; the main camera's place
// marked, white outlined in black.
// The ground the player's side has surveyed as the mission starts (its
// starting objects' fog marks, in a world of their own): a briefing's
// Tricorders show the deposits' classes there only.
void MissionViewer::ensureBriefingSurvey() {
    // The ground covered now (STNW.exe: the channels cleared and marked
    // afresh by every object's sensors, a phase a tick, 0x4f96b0,
    // 0x5c466b; not kept): the side's starting objects, its computer's
    // own among them (F1's geology scout, whose patrol the briefing
    // follows), and a scene's unit where it is now.
    const BriefingScene *sc =
        _running && _step >= 0 && size_t(_step) < _script.size() && _script[size_t(_step)].scene >= 0
            ? briefingScene(_script[size_t(_step)].scene)
            : nullptr;
    const std::string key = _missions[size_t(_current)].shortName + side() +
                            (sc ? ":" + std::to_string(int(_sceneX / MapViewer::kBlockUnits)) + "," +
                                      std::to_string(int(_sceneY / MapViewer::kBlockUnits))
                                : std::string());
    if (_briefingSurveyOf != key) {
        _briefingSurveyOf = key;
        _briefingSurvey.clear();
        const int bw = _map.blocksWide();
        const int bh = _map.blocksHigh();
        Terrain t;
        t.width = 2 * bw, t.height = 2 * bh;
        t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
        t.heightAt = [](float, float) { return 0.0f; };
        World w(t);
        const char race = side();
        const int slot = race == 'K' ? 1 : race == 'R' ? 2 : 0;
        for (const SidePlacement *p : sidePlacements(_missions[size_t(_current)].shortName, slot))
            if (const CombatType *ct = combatType(p->type);
                ct && !(sc && p->type == sc->type)) // (a scene's unit where it is now, below)
                spawnObject(w, slot, race, *ct, float(p->b) / 8 * MapViewer::kBlockUnits,
                            float(p->a) / 8 * MapViewer::kBlockUnits, {});
        if (sc) {
            if (const CombatType *ct = combatType(sc->type))
                spawnObject(w, slot, race, *ct, _sceneX, _sceneY, {});
        }
        // The side's ground units the briefing follows, in the world from
        // its start (F1's geology scout, the level's "~Geology Scout", on
        // its patrol before its step shows it): where their patrol starts.
        for (int i = 0; const BriefingScene *other = briefingScene(i); ++i) {
            const CombatType *ct = combatType(other->type);
            if (other == sc || !ct || ct->race != race || ct->building || other->height > 0 ||
                !std::any_of(_script.begin(), _script.end(), [&](const BriefingStep &st) { return st.scene == i; }))
                continue;
            spawnObject(w, slot, race, *ct, float(other->b) / 8 * MapViewer::kBlockUnits,
                        float(other->a) / 8 * MapViewer::kBlockUnits, {});
        }
        Fog fog(bw, bh);
        fog.refresh(w);
        _briefingSurveyW = bw;
        _briefingSurvey.assign(size_t(bw) * size_t(bh), 0);
        for (int y = 0; y < bh; ++y)
            for (int x = 0; x < bw; ++x)
                _briefingSurvey[size_t(y) * size_t(bw) + size_t(x)] = fog.has(x, y, Fog::kSurveyed, slot) ? 1 : 0;
    }
}

bool MissionViewer::briefingSurveyed(int bx, int by) const {
    // (The running briefing world's own survey: covered now by the side's
    // objects, the followed scout's as it goes.)
    if (_briefingWorld)
        return _briefingWorld->fog().has(bx, by, Fog::kSurveyed, _briefingWorld->playerSlot());
    const size_t i = size_t(by) * size_t(_briefingSurveyW) + size_t(bx);
    return bx >= 0 && by >= 0 && bx < _briefingSurveyW && i < _briefingSurvey.size() && _briefingSurvey[i];
}

std::vector<MapViewer::TricorderStamp> MissionViewer::tricorderStamps(const World &world,
                                                                      const std::function<bool(const Unit &)> &shown,
                                                                      float crossX, float crossY) const {
    // Each object's colour its side's (0x66311c), red while it's flashing
    // after a hit or a report of its own: any object a shot strikes, of
    // any side, or one reporting (a hub, a mine), for 41 of its
    // sheet's refreshes (a sheet each paint in turn, so about 410 paints,
    // 20.5 s at 20 a second; 0x5fdb45, 0x532426). The pattern's other part
    // black, white every other 10 paints (0x5318c0, half a second) on one
    // selected (the selection mark, 0x5d1b00) or flashing.
    constexpr int kFlashTicks = 410;
    const bool blink = (_nowMs / 500) % 2 == 1;
    std::vector<MapViewer::TricorderStamp> stamps;
    // Which objects, by their class bits (0x5321e0 -> 0x532050, the masks
    // 0x6637f8): buildings, mines, turrets and the containment device
    // (0x20001e) on every sheet; armed vehicles, starships, armed APCs,
    // tractors and devices, science vehicles and ground scouts as well
    // (0x476011e) on the top sheet alone. The pattern: a coloured core
    // for a vehicle's classes (0x4540f40), a coloured ring otherwise
    // (a starship's, a building's).
    for (const Unit &u : world.units()) {
        const CombatType *ct = combatType(u.type);
        const int mask = ct ? ct->mask : 0;
        const bool every = mask ? (mask & 0x20001e) != 0 : u.building;
        const bool top = mask ? (mask & 0x476011e) != 0 : u.weapon.kind != WeaponKind::kNone;
        if (u.hp <= 0 || !(every || top) || !shown(u))
            continue;
        const bool flashing = world.tick() - std::max(u.attackedTick, u.reportedTick) < kFlashTicks;
        MapViewer::TricorderStamp st;
        const bool core = mask ? (mask & 0x4540f40) != 0 : !u.building;
        st.kind = core ? MapViewer::TricorderStamp::kUnit : MapViewer::TricorderStamp::kBuilding;
        st.everySheet = every;
        st.x = u.x, st.y = u.y;
        st.colour = flashing ? Color{255, 0, 0} : blipColour(u, false);
        st.second = blink && (u.selected || flashing) ? Color{255, 255, 255} : Color{0, 0, 0};
        stamps.push_back(st);
    }
    MapViewer::TricorderStamp cross;
    cross.kind = MapViewer::TricorderStamp::kCross, cross.x = crossX, cross.y = crossY;
    stamps.push_back(cross);
    return stamps;
}

void MissionViewer::drawTricorderMap(const MapViewer::Relief &relief) {
    // The side's objects and the cross stamped into the sheets, as the
    // game's (the small and full-screen Tricorders alike, 0x5321e0): what
    // the player sees; the cross at the main camera's eye, the sheet's
    // middle (0x531f40).
    // (In a briefing, before play: the starting world's objects, the
    // player's own and others' on the ground it has surveyed, and that
    // ground's classes alone, as the relief steps show them.)
    const bool briefing = !_playing && _running && _hasMap;
    if (briefing)
        ensureBriefingSurvey();
    if (_world && !briefing)
        _map.setTricorderStamps(
            tricorderStamps(*_world, [&](const Unit &u) { return visible(u); }, relief.sx, relief.sy));
    else if (briefing && _briefingWorld) {
        const int me = _briefingWorld->playerSlot();
        _map.setTricorderStamps(tricorderStamps(
            _briefingWorld->world(),
            [&](const Unit &u) {
                return u.slot == me ||
                       briefingSurveyed(int(u.x / MapViewer::kBlockUnits), int(u.y / MapViewer::kBlockUnits));
            },
            relief.sx, relief.sy));
    } else {
        MapViewer::TricorderStamp cross;
        cross.kind = MapViewer::TricorderStamp::kCross, cross.x = relief.sx, cross.y = relief.sy;
        _map.setTricorderStamps({cross});
    }
    _map.drawTricorderRelief(
        _screen, relief, side(),
        [&](int bx, int by) {
            if (briefing ? !briefingSurveyed(bx, by) : _fog && !_fog->has(bx, by, Fog::kSurveyed, _playerSlot))
                return 1;
            const int kind = _map.depositAt(bx, by);
            return kind >= 1 && kind <= 6 && _map.depositAmount(bx, by) > 0 ? 1 + kind : 0;
        },
        [&](int bx, int by) { return !_fog || _fog->has(bx, by, Fog::kSeen, _playerSlot); });
}

// The playbook: its icons in a column left of the Tricorder; the one
// under the pointer named in a bar beside it.
void MissionViewer::drawPlaybook() {
    if (_play.playbook.empty())
        return;
    const int n = int(_play.playbook.size());
    _play.playbookAt = {_screen.w - _sideW - kPlaybookIcon - kPlaybookRight,
                        _screen.h - n * (kPlaybookIcon + kPlaybookGap) - kPlaybookFoot};
    for (int i = 0; i < n; ++i) {
        const Rect r = playbookIcon(i);
        if (const Texture *t = _ui.icon(_play.playbook[size_t(i)].icon))
            _ui.drawPicture(_screen, *t, r.x, r.y, r.w, r.h);
        else
            _ui.drawSmall(_screen, r.x, r.y + r.h / 2, std::string(1, _play.playbook[size_t(i)].order),
                          _ui.brightColor());
        if (r.contains(_mouseX, _mouseY)) {
            const std::string name = _play.playbook[size_t(i)].name;
            const int w = _ui.smallWidth(name) + 2 * kPlaybookLabelX;
            const int bx = r.x - w - kPlaybookGap;
            const int by = r.y + r.h / 2 - _ui.smallHeight() / 2 - kPlaybookLabelY;
            fillRect(_screen, bx, by, w, _ui.smallHeight() + 2 * kPlaybookLabelY, Color{30, 120, 40});
            _ui.drawSmall(_screen, bx + kPlaybookLabelX, by + kPlaybookLabelY, name, Color{220, 255, 220});
        }
    }
}

// Where drawPlaybook() put its icons, and where a click gives their orders.
MissionViewer::Rect MissionViewer::playbookIcon(int i) const {
    const int step = kPlaybookIcon + kPlaybookGap;
    return {_play.playbookAt[0], _play.playbookAt[1] + i * step, kPlaybookIcon, kPlaybookIcon};
}

// The STAFF panel: a card for each of the side's officers: rank and name,
// section and skill, where they are.
std::vector<std::string> MissionViewer::staffCards() const {
    std::vector<std::string> out;
    if (!_fieldWork)
        return out;
    const char race = side();
    for (const FieldWork::OfficerAt &o : _fieldWork->officers()) {
        out.push_back(upperCase(std::string(rankTitle(race, o.officer->rank)) + " " + o.officer->name));
        out.push_back(specialityName(o.officer->speciality));
        out.push_back(skillWord(o.skill));
        std::string where = o.in < 0 ? "DEAD" : "OFF PLANET"; // (-1: died with what they were in)
        if (const Unit *u = o.in > 0 && _world ? _world->unit(o.in) : nullptr) {
            const BuildingType *t = u->building ? buildingType(u->name) : nullptr;
            where = t ? t->panel : u->kind.name;
        }
        out.push_back(where);
    }
    return out;
}

const ColonyStructure *MissionViewer::structureOf(int unit) const {
    for (size_t i = 0; _economy && i < colonyObjects().size() && i < structureIds().size(); ++i)
        if (colonyObjects()[i] == unit)
            for (const ColonyStructure &s : _economy->structures())
                if (s.id == structureIds()[i])
                    return &s;
    return nullptr;
}

// The TRAINING list: a line for each officer's course, as the game's
// buttons read: who, and train in / training in / trained in their
// speciality (with how far it has got).
std::vector<std::string> MissionViewer::trainingLines() const {
    std::vector<std::string> out;
    if (!_fieldWork)
        return out;
    for (const FieldWork::Course &c : _fieldWork->courses()) {
        const Officer &o = *_fieldWork->officers()[c.officer].officer;
        const std::string name = upperCase(o.name);
        const std::string what = c.finished ? "TRAINED IN " : c.running ? "TRAINING IN " : "TRAIN IN ";
        out.push_back(name + ": " + what + specialityName(o.speciality) +
                      (c.running ? " " + std::to_string(c.done * 100 / FieldWork::kCoursePoints) + "%" : ""));
    }
    return out;
}

// A picked object's header lines (0x552a10, 0x552860), as recordings of
// the game show them (a Federation colony hub, a Klingon construction
// yard, an armed transport): its race (the holder's, when captured); its
// state (OPERATIONAL or INCOMPLETE, CAPTURED, EVACUATING, DESTROYED; a
// vehicle READY or EN ROUTE); its shield cover (HIGH inside a shield field
// of its side, else BASIC). Its name is the page's title.
std::array<std::string, 3> MissionViewer::objectHeader(const Unit &u) const {
    std::array<std::string, 3> out;
    const int owner = u.heldBy >= 0 ? u.heldBy : u.slot;
    const char race = owner == _playerSlot ? side() : _ai ? _ai->raceOf(owner) : u.side;
    out[0] = upperName(raceName(race == '?' ? u.side : race));
    const ColonyStructure *own = structureOf(u.id);
    out[1] = u.hp < 1                 ? "DESTROYED"
             : own && own->evacuating ? "EVACUATING"
             : u.heldBy >= 0          ? "CAPTURED"
             : u.building             ? (u.built >= 1 ? "OPERATIONAL" : "INCOMPLETE")
             : u.moving()             ? "EN ROUTE"
                                      : "READY";
    const bool high =
        _fog && _fog->has(int(u.x / MapViewer::kBlockUnits), int(u.y / MapViewer::kBlockUnits), Fog::kShielded, u.slot);
    out[2] = u.hp < 1 ? "NONE" : high ? "HIGH" : "BASIC";
    return out;
}

// The pages (0x54f400), each titled with the object's name (recordings of
// the game). The player's own building: its figures, its sections by class
// (0x54f681), then "<NAME> UPGRADE" listing the upgrades it's offered (a
// recording: a science station's labs), each its picture, name and costs,
// a click ordering it. The hub's INFO: "COLONY DETAILS" (the colony's
// power, people, life support, raw and refined materials; 0x551760), then
// a page for each site going up ("BUILDING: i OF n", then "ENGINEERING: i
// OF n"). Anything else: the header alone.
std::vector<MissionViewer::ObjectPage> MissionViewer::objectPages(const Unit &u) const {
    auto pct = [](double v) { return std::to_string(int(std::lround(std::clamp(v, 0.0, 9.99) * 100))) + "%"; };
    const BuildingType *bt = u.building ? buildingType(u.name) : nullptr;
    const ColonyStructure *c = u.slot == _playerSlot ? structureOf(u.id) : nullptr;
    const std::string name = bt && u.slot == _playerSlot ? bt->panel : upperName(u.building ? u.name : u.kind.name);
    if (!c || !bt || !_economy)
        return {{name, true, false, {}}};
    const std::string &type = c->type;
    auto is = [&](std::string_view prefix) { return type.rfind(prefix, 0) == 0; };
    auto materials = [&](const Stock &st) {
        ObjectSection s{"pcmdicon", 0, "DILITHIUM\nPOLYCOMP\nTHERMOCONC\nTRANS AL\nNITRIUM\nDURANIUM", "", 55};
        for (int m = 0; m < kMaterials; ++m)
            s.values += (m ? "\n" : "") + std::to_string(st[size_t(m)]);
        return s;
    };
    auto raw = [&](const auto &ore) {
        ObjectSection s{"rcmdicon", 0, "RAW DILITHIUM\nTALGONITE\nSILICON\nKELBONITE\nMAGNESITE\nDOLAMIDE", "", 55};
        for (int k = 0; k < kOres; ++k)
            s.values += (k ? "\n" : "") + std::to_string(int(ore[size_t(k)]));
        return s;
    };
    auto power = [&](const char *level) {
        return ObjectSection{"pwricon", 0, "GENERATOR:\nCONSUMPTION\nDEMAND MET\nRESERVE",
                             std::string(level) + "\n" + pct(_economy->consumption()) + "\n" +
                                 pct(_economy->demandMet()) + "\n" + pct(_economy->reserve())};
    };
    auto consumer = [&] {
        const double reserve = bt->bufferCap > 0 ? (4 * c->fill + c->stored / bt->bufferCap) / 4 : 1.0;
        return ObjectSection{"pwricon", 0, "CONSUMER.\nSUPPLY\nRESERVE",
                             "\n" + pct(c->supply > 0.99f ? 1.0 : c->supply) + "\n" +
                                 pct(reserve > 0.99 ? 1.0 : reserve)};
    };
    auto people = [&](bool pool) {
        int officers = 0;
        if (_fieldWork)
            for (const FieldWork::OfficerAt &o : _fieldWork->officers())
                officers += o.in == u.id;
        ObjectSection s{"popnicon", 0, "OFFICERS\nCREW", std::to_string(officers) + "\n" + std::to_string(c->crew)};
        if (pool)
            s.labels += "\nPOOL", s.values += "\n" + std::to_string(c->pool);
        return s;
    };
    auto bees = [&] {
        // (The worker bees the side's, wherever they are: the economy's
        // own, the buildings' too; exe.md#bees.)
        auto housed = [&](const char *kind) {
            auto it = beesHoused().find(kind);
            return it == beesHoused().end() ? 0 : it->second;
        };
        const auto workers = std::count_if(_economy->bees().begin(), _economy->bees().end(),
                                           [](const Economy::Bee &b) { return b.worker; });
        return ObjectSection{"crfticon", 0, "WORKBEE\nCARGOBEE\nCNSTRCTNBEE\nTRANSPORT",
                             std::to_string(workers) + "\n" + std::to_string(housed("cargo-bee")) + "\n" +
                                 std::to_string(housed("construction-bee")) + "\n" +
                                 std::to_string(_sim ? _sim->transports() : 0)};
    };

    // The hub's INFO: the colony's details (rows 40, 40, 40, 60, 60 high).
    if (_play.colonyDetails && is("colony-hub")) {
        std::vector<ObjectPage> pages(1);
        ObjectPage &d = pages[0];
        d.title = "COLONY DETAILS", d.header = false;
        d.sections.push_back(
            {"pwricon", 0, "CONSUMPTION\nDEMAND MET\nRESERVE",
             pct(_economy->consumption()) + "\n" + pct(_economy->demandMet()) + "\n" + pct(_economy->reserve()), 40});
        // (Ready: the pool's; active: those at work; the average health
        // out of each one's 256, the dead counting none.)
        const int dead = _economy->dead();
        const int assigned = _economy->crew() + _economy->pool() + dead;
        const int64_t health = _effects ? _effects->healthSum() : int64_t(assigned - dead) * 256;
        d.sections.push_back({"popnicon", 0, "READY\nACTIVE\nAVG. HEALTH",
                              std::to_string(_economy->pool()) + "\n" + std::to_string(_economy->crew()) + "\n" +
                                  (assigned ? std::to_string(health * 100 / (int64_t(assigned) * 256)) : "100") + "%",
                              40});
        d.sections.push_back({"farmicon", 0, "CONSUMPTION\nDEMAND MET\nRESERVE",
                              pct(_economy->lifeConsumption()) + "\n" + pct(_economy->lifeDemandMet()) + "\n" +
                                  pct(_economy->lifeSupport()),
                              40});
        d.sections.push_back(raw(_economy->oreStock()));
        d.sections.back().h = 60;
        d.sections.push_back(materials(_economy->stock()));
        d.sections.back().h = 60;
        // A page for each site going up, buildings first, then upgrades;
        // a click on it asks to cancel it.
        std::vector<const ColonyStructure *> builds;
        std::vector<const ColonyStructure *> upgrades;
        for (const ColonyStructure &s : _economy->structures())
            if (s.progress < 1) {
                const BuildingType *t = buildingType(s.type);
                (t && !t->upgradeOf.empty() ? upgrades : builds).push_back(&s);
            }
        auto list = [&](const std::vector<const ColonyStructure *> &v, const char *what) {
            for (size_t i = 0; i < v.size(); ++i) {
                const BuildingType *t = buildingType(v[i]->type);
                ObjectPage p{
                    std::string(what) + std::to_string(i + 1) + " OF " + std::to_string(v.size()), false, false, {}};
                p.sections.push_back({"bildicon", 0, t ? t->panel : upperName(v[i]->type),
                                      "\n" + std::to_string(int(v[i]->progress * 100)) + "%", 39, -1,
                                      "cancel" + std::to_string(v[i]->id)});
                pages.push_back(std::move(p));
            }
        };
        list(builds, "BUILDING: ");
        list(upgrades, "ENGINEERING: ");
        return pages;
    }

    ObjectPage p{name, true, true, {}};
    auto &s = p.sections;
    if (is("colony-hub"))
        s = {power("LOW"), people(true), bees()};
    else if (is("power-generator"))
        s = {power("MED.")};
    else if (is("advanced-generator"))
        s = {power("HIGH")};
    else if (is("storage-facility"))
        s = {consumer(), people(false), materials(_economy->storeOf(c->id))};
    else if (is("construction-yard")) {
        const int size = _economy->capacity() ? _economy->colonySize() * 100 / _economy->capacity() : 0;
        s = {consumer(),
             people(false),
             bees(),
             {"bildicon", 0, "COLONY SIZE", std::to_string(size) + "%"},
             materials(_economy->stock())};
    } else if (is("vehicle-yard")) {
        s = {consumer(), people(false), materials(_economy->stock())};
        // What it's making (its portrait, a bar of how far), SUSPENDED
        // while it can't go on.
        const Economy::VehicleJob *job = nullptr;
        for (const Economy::VehicleJob &j : _economy->vehicleJobs())
            if (j.yard == c->id && !job)
                job = &j;
        if (const VehicleType *v = job ? vehicleType(job->type) : nullptr) {
            ObjectSection m{"", v->type, std::string("MANUFACTURING\n") + v->panel, ""};
            if (!_economy->yardRunning(c->id))
                m.labels += "\n\n   SUSPENDED";
            m.bar = job->total > 0 ? float(std::clamp(1.0 - std::max(0.0, job->work) / job->total, 0.0, 1.0)) : 1.0f;
            s.push_back(std::move(m));
        }
    } else if (is("shield-generator"))
        s = {consumer(),
             {"shldicon", 0, "COVERAGE",
              u.efficiency > 0.6f   ? "HIGH"
              : u.efficiency > 0.2f ? "MED."
                                    : "LOW"}};
    else if (is("transporter-pad") || is("accommodation"))
        s = {consumer(), people(true)};
    else if (is("resource-processor"))
        s = {consumer(), people(false), raw(_economy->oreStock())};
    else if (isMineType(type))
        s = {consumer(), people(false), raw(_economy->mineStock(c->id))};
    else if (is("defensive") || is("special-weapons") || is("disruptor-matrix"))
        s = {consumer()};
    else if (is("farm"))
        s = {consumer(),
             people(false),
             {"farmicon", 0, "PRODUCER.\nCONSUMPTION\nDEMAND MET\nRESERVE",
              "\n" + pct(_economy->lifeConsumption()) + "\n" + pct(_economy->lifeDemandMet()) + "\n" +
                  pct(_economy->lifeSupport())}};
    else if (is("sickbay")) {
        // The colony's crew (not officers): healthy, sick (infected and
        // alive), dead, and their average health.
        const int dead = _economy->dead();
        const int assigned = _economy->crew() + _economy->pool() + dead;
        const int infected = _effects ? _effects->infected() : 0;
        const int64_t health = _effects ? _effects->healthSum() : int64_t(assigned - dead) * 256;
        s = {consumer(),
             people(false),
             {"medcicon", 0, "HEALTHY\nSICK\nDEAD\nAVG. HEALTH",
              std::to_string(std::max(0, assigned - infected)) + "\n" + std::to_string(std::max(0, infected - dead)) +
                  "\n" + std::to_string(dead) + "\n" +
                  (assigned ? std::to_string(health * 100 / (int64_t(assigned) * 256)) : "999") + "%"}};
    } else // (the security centre, the science station, the rest)
        s = {consumer(), people(false)};
    std::vector<ObjectPage> pages{p};
    // Its upgrades on offer (the build menu's, 0x545560): rows 42 apart,
    // five to a page.
    static const char *const kUnits[] = {"G", "T", "T", "T", "KG", "KG"};
    std::vector<ObjectSection> rows;
    for (const BuildingType *t : upgradesOffered())
        if (t->upgradeOf == bt->id || (!t->upgradeOf.empty() && type.rfind(t->upgradeOf, 0) == 0)) {
            std::string lines = t->panel;
            int n = 0;
            for (int m = 0; m < kMaterials && n < 3; ++m)
                if (const int cost = t->costFor(side())[size_t(m)]; cost > 0)
                    lines += "\n" + std::string(materialName(m)) + " = " + std::to_string(cost) + kUnits[m], ++n;
            ObjectSection row{"", 0, lines, "", 41, -1, "objupgrade:" + t->id};
            row.picture = buildingPortrait(t->upgradeOf, side());
            rows.push_back(std::move(row));
        }
    for (size_t k = 0; k < rows.size(); k += 5) {
        ObjectPage up{name + " UPGRADE", true, false, {}};
        up.sections.assign(rows.begin() + long(k), rows.begin() + long(std::min(rows.size(), k + 5)));
        pages.push_back(std::move(up));
    }
    return pages;
}

// The buildings and upgrades going up, in the colony details' order
// (buildings, then upgrades).
std::vector<int> MissionViewer::pendingBuilds() const {
    std::vector<int> builds;
    std::vector<int> upgrades;
    if (_economy)
        for (const ColonyStructure &s : _economy->structures())
            if (s.progress < 1) {
                const BuildingType *t = buildingType(s.type);
                (t && !t->upgradeOf.empty() ? upgrades : builds).push_back(s.id);
            }
    builds.insert(builds.end(), upgrades.begin(), upgrades.end());
    return builds;
}

// The compass strip, as the game's: a character a degree round the
// camera's heading (about 13 each way), "+" every 5, a three-digit label
// every 10 ("350", "010"), the quarters bracketed ("[ N ]"), dashes
// between.
std::string MissionViewer::compassStrip() const {
    constexpr int kHalf = 14;
    const int heading = int(std::lround(_map.heading()));
    std::string strip(2 * kHalf + 1, '-');
    auto put = [&](int at, const std::string &label) {
        for (size_t i = 0; i < label.size(); ++i)
            if (const int k = at - int(label.size() / 2) + int(i); k >= 0 && k < int(strip.size()))
                strip[size_t(k)] = label[i];
    };
    for (int d = -kHalf - 2; d <= kHalf + 2; ++d)
        if (((heading + d) % 360 + 360) % 360 % 10 == 5)
            put(d + kHalf, "+");
    for (int d = -kHalf - 2; d <= kHalf + 2; ++d) {
        const int deg = ((heading + d) % 360 + 360) % 360;
        static const char *kPoints[] = {"N", "E", "S", "W"};
        if (deg % 90 == 0)
            put(d + kHalf, std::string("[ ") + kPoints[deg / 90] + " ]");
        else if (deg % 10 == 0) {
            char label[4];
            std::snprintf(label, sizeof label, "%03d", deg);
            put(d + kHalf, label);
        }
    }
    return strip;
}

// Where the full-screen Tricorder (Tab) draws its relief, and its zoom:
// the main view's place, left of the right-hand panels (the small
// Tricorder's panel showing the main view meanwhile).
MissionViewer::Rect MissionViewer::fullTricorderRect(int &tiles) const {
    // (Twice as many tiles across as the small one.)
    tiles = kTricorderTiles << (_tricorderZoom + 1);
    // The whole screen, the panels over it (a recording of the game: the
    // sheet and its cross centred on the screen).
    return {0, 0, _screen.w, _screen.h};
}

MapViewer::Relief MissionViewer::tricorderRelief(const Rect &map, int tiles) const {
    // Relief orbit turns 256/65536 of a turn a drawn frame from a quarter
    // turn (STNW.exe's scanner camera, 0x5d4b89): here at 20 frames a
    // second, a turn in 12.8 s.
    const float orbit = 1.5707963f + float((_nowMs / 50) % 256) * 6.2831853f / 256;
    const bool large = _play.tricorderFull && tiles == (kTricorderTiles << (_tricorderZoom + 1));
    MapViewer::Relief r = _map.tricorderRelief(map.x, map.y, map.w, map.h, tiles, _tricorderView, orbit, large);
    if (large)
        r.grid = std::max(2, _screen.h * 20 / 480);
    return r;
}

MapViewer::Relief MissionViewer::tricorderRelief() const {
    int tiles = 0;
    if (_play.tricorderFull && _hasMap)
        return tricorderRelief(fullTricorderRect(tiles), tiles);
    if (_tricorder.w <= 0)
        return {};
    return tricorderRelief(_tricorder, kTricorderTiles << _tricorderZoom);
}

// A blip's colour (exe.md#the-tricorder): each side's own, whoever it is
// to the player: the Federation blue, the Klingons orange, the Romulans
// green, the Taubat and Metar yellow, the Hubrin magenta, the Orions red;
// an alerted object red.
Color MissionViewer::blipColour(const Unit &u, bool alerted) const {
    static constexpr Color kSideColours[] = {{0, 0, 255},   {255, 128, 0}, {0, 255, 0}, {255, 255, 0},
                                             {255, 0, 255}, {255, 255, 0}, {255, 0, 0}};
    if (alerted)
        return {255, 0, 0};
    return u.slot >= 0 && u.slot < int(std::size(kSideColours)) ? kSideColours[u.slot] : Color{0, 0, 255};
}

// A briefing's relief step (a recording of the game: J1's Starship steps,
// F1's and F2's Relief orbits): the full-screen Tricorder at the step's
// view and zoom, its sheet round the step's target, on the black,
// grid-lined screen, its view and zoom named along the top ("STARSHIP
// X2"); the step's text and scene boxes over it.
void MissionViewer::drawBriefingTricorder() {
    if (!_hasMap || !_running || _playing || _step < 0 || size_t(_step) >= _script.size() ||
        _script[size_t(_step)].view != BriefingView::kRelief)
        return;
    const int tiles = kTricorderTiles << (_tricorderZoom + 1);
    // (Its orbit from a quarter turn as the step starts: the step sets the
    // view afresh, setView 0x531780.)
    const float orbit = 1.5707963f + float(((_nowMs - _stepStartMs) / 50) % 256) * 6.2831853f / 256;
    MapViewer::Relief r = _map.tricorderRelief(0, 0, _screen.w, _screen.h, tiles, _tricorderView, orbit, true);
    // Behind it the side's wallpaper, as the model views' (the recordings:
    // the Federation's blue grid, the Romulans' green crosses), the grid
    // drawn without one.
    r.grid = std::max(2, _screen.h * 20 / 480);
    r.backdrop = &wallpaper(side());
    // Round the main camera's eye, as the game's (0x531f40), the camera
    // circling the step's object (a recording of J6's Federation briefing:
    // its colony turning round the cross); without an object to circle,
    // round the step's target.
    float tx = r.sx;
    float ty = r.sy;
    // (A step following a scene's unit has a camera of its own, its eye
    // the sheets' centre, F1012's at the geology scout.)
    if (!_orbiting && _script[size_t(_step)].scene < 0) {
        _map.cameraTarget(tx, ty);
        const float dx = tx - r.sx;
        const float dy = ty - r.sy;
        r.sx += dx, r.sy += dy, r.cx += dx, r.cy += dy;
    }
    // The relief, its deposits' classes only on the ground the player's
    // side has surveyed at the start (a recording: F2's colours round the
    // colony, none away from it): its starting objects' fog marks, in a
    // world of their own; all of it in view; the cross on the target.
    ensureBriefingSurvey();
    // Stamped into the sheets as the game's (0x5321e0): the cross at the
    // eye's ground point on the top sheet; each building in its side's
    // colour on every sheet (a see-through box), each armed unit on the
    // top one; the player's own, and others' on ground it has surveyed.
    // (The recordings: J6's colonies as boxes standing on the sheets, the
    // cross turning with them.)
    {
        auto surveyed = [&](float x, float y) {
            // (Others' objects where the side sees them now, 0x532050.)
            const int bx = int(x / MapViewer::kBlockUnits);
            const int by = int(y / MapViewer::kBlockUnits);
            if (_briefingWorld)
                return _briefingWorld->fog().has(bx, by, Fog::kSeen, _briefingWorld->playerSlot());
            const size_t i = size_t(by) * size_t(_briefingSurveyW) + size_t(bx);
            return bx >= 0 && by >= 0 && bx < _briefingSurveyW && i < _briefingSurvey.size() && _briefingSurvey[i];
        };
        std::vector<MapViewer::TricorderStamp> stamps;
        if (_briefingWorld) {
            const int me = _briefingWorld->playerSlot();
            stamps = tricorderStamps(
                _briefingWorld->world(), [&](const Unit &u) { return u.slot == me || surveyed(u.x, u.y); }, tx, ty);
        } else {
            MapViewer::TricorderStamp cross;
            cross.kind = MapViewer::TricorderStamp::kCross, cross.x = tx, cross.y = ty;
            stamps.push_back(cross);
        }
        _map.setTricorderStamps(std::move(stamps));
    }
    _map.drawTricorderRelief(
        _screen, r, side(),
        [&](int bx, int by) {
            const size_t i = size_t(by) * size_t(_briefingSurveyW) + size_t(bx);
            // (Ground the side hasn't surveyed: the unsurveyed class, 1, the
            // dark band, as the game's sheet shows all but the colony's
            // surroundings; Reluva had given it plain ground's.)
            if (_briefingWorld
                    ? !briefingSurveyed(bx, by)
                    : bx < 0 || by < 0 || bx >= _briefingSurveyW || i >= _briefingSurvey.size() || !_briefingSurvey[i])
                return 1;
            const int kind = _map.depositAt(bx, by);
            return kind >= 1 && kind <= 6 && _map.depositAmount(bx, by) > 0 ? 1 + kind : 0;
        },
        [](int, int) { return true; });
    const char side = this->side();
    if (_uiSide != side) {
        _uiSide = side;
        _ui = GameUi{};
        _ui.load(_archives, side);
    }
    // Along the top: what's under the pointer, over the sheet (the game's
    // "TERRAIN AT (x:y)"), else the view and zoom ("STARSHIP X2").
    if (_ui.loaded()) {
        static constexpr const char *kViews[] = {"STARSHIP", "RELIEF", "RELIEF ORBIT", "RELIEF FIXED"};
        static constexpr const char *kZooms[] = {" X4", " X2", " X1"};
        std::string label =
            std::string(kViews[std::clamp(_tricorderView, 0, 3)]) + kZooms[std::clamp(_tricorderZoom, 0, 2)];
        float wx = 0;
        float wy = 0;
        if (_map.reliefToWorld(r, _mouseX, _mouseY, wx, wy))
            label = tricorderReadoutAt(wx, wy, 1500.0f);
        _ui.drawSmall(_screen, (_screen.w - _ui.smallWidth(label)) / 2, kStripTop, label, Color{220, 220, 225});
    }
}

// What play adds over the map: the full-screen Tricorder (Tab), with the
// units on it, and the box a left drag draws.
// What play draws under the interface: the full-screen Tricorder's sheet
// (its panels stay on top, as the recordings show) and the drag box.
void MissionViewer::drawUnderHud() {
    if (_play.tricorderFull && _hasMap) {
        int tiles = 0;
        const Rect map = fullTricorderRect(tiles);
        const MapViewer::Relief relief = tricorderRelief(map, tiles);
        dimRect(_screen, 0, 0, _screen.w, _screen.h);
        drawTricorderMap(relief);
        // (Its objects stamped into the sheets: drawTricorderMap.)
    }
    // The drag box (0x55d5d0, drawn with the scene before the interface):
    // black at alpha 128 over the box, no border, from 5 pixels either way.
    if (_play.boxing && (std::abs(_mouseX - _boxX) >= kBoxDrag || std::abs(_mouseY - _boxY) >= kBoxDrag)) {
        const int x0 = std::max(0, std::min(_boxX, _mouseX));
        const int x1 = std::min(_screen.w - 1, std::max(_boxX, _mouseX));
        const int y0 = std::max(0, std::min(_boxY, _mouseY));
        const int y1 = std::min(_screen.h - 1, std::max(_boxY, _mouseY));
        for (int y = y0; y <= y1; ++y) {
            uint8_t *p = _screen.row(y) + x0 * 4;
            for (int x = x0; x <= x1; ++x, p += 4)
                p[0] = uint8_t(p[0] * 127 / 255), p[1] = uint8_t(p[1] * 127 / 255), p[2] = uint8_t(p[2] * 127 / 255);
        }
    }
}

void MissionViewer::drawPlay() {
    if (_play.tricorderFull && _hasMap) {
        // Its readout along the top, in the compass's place (0x530020):
        // what's under the pointer on the sheet (the recording's
        // "IMPASSABLE" with the pointer resting on it), an object within two
        // pixels' worth; off the sheet, the map under the cross, the
        // camera's target.
        int tiles = 0;
        const Rect map = fullTricorderRect(tiles);
        const MapViewer::Relief relief = tricorderRelief(map, tiles);
        float cx = 0;
        float cy = 0;
        std::string line;
        if (Rect{relief.x, relief.y, relief.w, relief.h}.contains(_mouseX, _mouseY) &&
            _map.reliefToWorld(relief, _mouseX, _mouseY, cx, cy)) {
            float x1 = cx;
            float y1 = cy;
            _map.reliefToWorld(relief, _mouseX + 2, _mouseY, x1, y1);
            line = tricorderReadoutAt(cx, cy, std::max(std::hypot(x1 - cx, y1 - cy), 1500.0f));
        } else {
            _map.cameraTarget(cx, cy);
            line = tricorderReadoutAt(cx, cy, 1500.0f);
        }
        _ui.drawSmall(_screen, (_screen.w - _ui.smallWidth(line)) / 2, kStripTop, line, Color{220, 220, 225});
    }
    // Escape's box, as the game's: the Intelligence officer's large
    // portrait made small, the question in white, YES and NO long pills
    // (lit under the pointer).
    if (_play.quitAsked) {
        const int x = (_screen.w - kQuitW) / 2;
        const int y = (_screen.h - kQuitH) / 2;
        _ui.drawDialog(_screen, x, y, kQuitW, kQuitH);
        if (const Texture *face = _ui.messageFace(2))
            _ui.drawPicture(_screen, *face, x + kQuitFaceAt, y + kQuitFaceAt, kQuitFace, kQuitFace);
        else if (const Texture *logo = _ui.icon("logo32"))
            _ui.drawPicture(_screen, *logo, x + kQuitFaceAt, y + kQuitFaceAt, kQuitFace, kQuitFace);
        // (Its line pushed right by its leading spaces, 16 of them.)
        const std::string q = "DO YOU REALLY WISH TO QUIT THE GAME?";
        _ui.drawSmall(_screen, x + kQuitTextX + 16 * _ui.smallWidth(" "), y + kQuitTextY, q, Color{255, 255, 255});
        const int bw = std::max(_ui.smallWidth("YES"), _ui.smallWidth("NO")) + 4;
        const int bh = _ui.smallHeight() + 4;
        _quitYes = {x + kQuitYesX - bw / 2, y + kQuitButtonsY, bw, bh};
        _quitNo = {x + kQuitNoX - bw / 2, y + kQuitButtonsY, bw, bh};
        // (Held: pressed while the pointer is on it, lit off it; else lit
        // under the pointer.)
        auto state = [&](const Rect &r, int which) {
            if (_quitHeld)
                return _quitHeld != which ? 0 : r.contains(_mouseX, _mouseY) ? 2 : 1;
            return r.contains(_mouseX, _mouseY) ? 1 : 0;
        };
        _ui.drawPill(_screen, _quitYes.x, _quitYes.y, bw, bh, "YES", true, state(_quitYes, 1));
        _ui.drawPill(_screen, _quitNo.x, _quitNo.y, bw, bh, "NO", true, state(_quitNo, 2));
    }
}

// The in-game interface, laid out as the recordings show it on the 640 x
// 480 screen; see docs/formats/newworlds/gui.md#the-in-game-interface.
// NEW WORLDS' page arrows (its prev / next pair, 0x6661c0: the vcr sheet's
// < and > at 6 and 25 along its row of pills). Reluva has no pages for
// them to turn: drawn, not live.
// A race's emblem for the ALLY panel (the game's list, lbp/gui: its races
// in order, the rival Romulans' and rebel Taubat's their own).
static const char *raceEmblem(char race) {
    switch (race) {
    case 'F':
        return "fedaln";
    case 'K':
        return "klnaln";
    case 'R':
        return "romaln";
    case 'T':
        return "tbalmt";
    case 'H':
        return "hbalmt";
    case 'M':
        return "mtalmt";
    case 'O':
        return "orionaln";
    case 'V':
        return "rromaln";
    case 'E':
        return "rtaualn";
    default:
        return "";
    }
}

void MissionViewer::drawPageArrows(int panelX, int rowY, int page, int pages) {
    // (Lit while there's a page that way, dark else: recordings.)
    _ui.drawVcr(_screen, panelX + 6, rowY, 4, page > 0 ? 1 : 0);
    _ui.drawVcr(_screen, panelX + 6 + GameUi::kVcrW, rowY, 5, page < pages - 1 ? 1 : 0);
    if (page > 0)
        _play.buttons.push_back({{panelX + 6, rowY, GameUi::kVcrW, GameUi::kButtonH}, "page-prev"});
    if (page < pages - 1)
        _play.buttons.push_back({{panelX + 6 + GameUi::kVcrW, rowY, GameUi::kVcrW, GameUi::kButtonH}, "page-next"});
}

void MissionViewer::addOpacityButton(const std::string &panel, int x, int y, int w, int opacityY) {
    _play.buttons.push_back({{x + w - 19, y + (opacityY < 0 ? _ui.opacityY() : opacityY), 12, 12}, "opacity:" + panel});
}

void MissionViewer::drawInterface() {
    const Level &level = _missions[size_t(_current)];
    const char side = this->side();
    _play.buttons.clear();
    _play.panels.clear();
    if (_uiSide != side) {
        _uiSide = side;
        _ui = GameUi{};
        _ui.load(_archives, side);
    }
    if (!_ui.loaded()) {
        drawText(kPanelMargin, kPanelMargin, "no GUI archive for this side", kNoteColor);
        return;
    }
    const int lh = _ui.smallHeight();
    const Color text = _ui.textColor();
    const Color bright = _ui.brightColor();
    // The right-hand panels as narrow as the recordings show them: just
    // their widest figures' lines (the Tricorder's "TERRAIN AT <000:000>");
    // an officer's card wraps beside its face.
    const int sideW = kSideW;
    // How far a panel still has to come, `span` pixels from `startMs`.
    bool sliding = false;
    auto still = [&](int span, uint64_t startMs) {
        const int left = std::max(0, span - int(float(_nowMs - std::min(_nowMs, startMs)) * kSlidePerMs));
        sliding |= left > 0;
        return left;
    };
    _sideW = sideW;
    // A panel's alpha this frame: with its fading on, down towards 64 while
    // the pointer is away from it, up towards 255 while it's over it.
    auto fadeOf = [&](const std::string &panel, int x, int y, int w, int h) {
        PlayUi::Fade &f = _play.fades[panel];
        const float dt = f.lastMs && _nowMs > f.lastMs ? float(_nowMs - f.lastMs) : 0.0f;
        f.lastMs = _nowMs;
        if (!f.on)
            f.alpha = 255;
        else if (Rect{x, y, w, h}.contains(_mouseX, _mouseY))
            f.alpha = std::min(255.0f, f.alpha + dt * 1.91f);
        else
            f.alpha = std::max(64.0f, f.alpha - dt * 0.764f);
        sliding |= f.alpha > 64 && f.alpha < 255;
        return f.alpha;
    };

    // The strip along the top: the compass, or with the full-screen
    // Tricorder up, its readout (the compass moves to the
    // small Tricorder's line; play-14east.md, play-fed-lp.md).
    if (_hasMap) {
        const Color pale{220, 220, 225}; // the game's strip is a pale grey throughout
        if (!_play.tricorderFull) {      // (with it up, drawPlay() puts its readout here)
            const std::string strip = compassStrip();
            const int adv = _ui.smallWidth("-");
            int x = _screen.w / 2 - adv * int(strip.size() / 2) - adv / 2;
            for (size_t i = 0; i < strip.size(); ++i, x += adv)
                _ui.drawSmall(_screen, x, kStripTop, std::string(1, strip[i]), pale);
        }
    }

    // NEW WORLDS: the colony panel: the colony's size and stock (in play
    // the economy's; else what every recording started with), the
    // selection, or the build menu.
    {
        const auto menu = _play.buildMenu ? buildMenu() : std::vector<const BuildingType *>{};
        const auto offered = _play.researchMenu && _research ? _research->offered() : std::vector<size_t>{};
        const auto vehicles = _play.vehicleMenu && _economy ? vehicleMenu() : std::vector<const VehicleType *>{};
        const size_t jobs = _play.vehicleMenu && _economy ? ordersShown(*_economy).size() : 0;
        // The selection; as the mission starts, until the player picks
        // something, the level's starting set (play_.startSet).
        std::vector<int> sel = _world ? _world->selection() : std::vector<int>{};
        noteSelection();
        if (!sel.empty() || _play.selectedBuilding)
            _play.startSet.clear();
        if (sel.empty() && _world)
            for (int id : _play.startSet)
                if (_world->unit(id))
                    sel.push_back(id);
        const Unit *picked = _play.selectedBuilding && _world ? _world->unit(_play.selectedBuilding) : nullptr;
        if (!picked && _world && sel.size() == 1 && !_play.buildMenu && !_play.researchMenu && !_play.vehicleMenu)
            picked = _world->unit(sel[0]);
        const std::vector<ObjectPage> objPages = picked ? objectPages(*picked) : std::vector<ObjectPage>{};
        // The building's buttons, as the game's (BUILD, STAFF on the hub,
        // the labs' research, the crew assigned).
        // NEW WORLDS' pills along its foot, as the game shows them by what's
        // picked (0x54f400; places from its descriptors): INFO or RAZE at
        // 45, BUILD at 85, STAFF at 120, RSRCH at 112. The hub has STAFF,
        // INFO and BUILD; the yards and the resource processor RAZE and
        // BUILD; the labs RSRCH and RAZE; storage and the transporter pad
        // BUILD; the other buildings RAZE and BUILD; nothing picked, BUILD.
        // (The game's CREW pill is never shown.)
        struct Pill {
            const char *label;
            std::string action;
            int px;
            int pw;
        };
        static constexpr int kInfoX = 45;
        static constexpr int kInfoW = 40;
        static constexpr int kBuildX = 85;
        static constexpr int kBuildW = 35;
        static constexpr int kStaffX = 120;
        static constexpr int kStaffW = 40;
        static constexpr int kRsrchX = 112;
        static constexpr int kRsrchW = 45;
        std::vector<Pill> actions;
        std::string asking; // a question over the pills (DEMOLISH?, CANCEL IT?)
        if (picked && picked->building && picked->slot == _playerSlot && picked->built >= 1) {
            const std::string &n = picked->name;
            const bool razable = [&] {
                const ColonyStructure *c = structureOf(picked->id);
                return c && _economy->razable(c->id);
            }();
            const Pill raze{"RAZE", "raze", kInfoX, kInfoW};
            const Pill build{"BUILD", "build", kBuildX, kBuildW};
            if (n.rfind("colony-hub", 0) == 0)
                actions = {{"STAFF", "staff", kStaffX, kStaffW}, {"INFO", "info", kInfoX, kInfoW}, build};
            else if (n.rfind("science-station", 0) == 0 || n == "sickbay")
                actions = {{"RSRCH", "research", kRsrchX, kRsrchW}};
            else if (n == "storage-facility" || n == "transporter-pad")
                actions = {build};
            else
                actions = {build};
            if (razable && n.rfind("colony-hub", 0) != 0 && n != "storage-facility" && n != "transporter-pad")
                actions.push_back(raze);
            // RAZE asks first; so does cancelling a site (while it's still
            // going up).
            if (_play.razeAsked == picked->id)
                asking = "DEMOLISH?",
                actions = {{"YES", "raze-yes", kInfoX, kInfoW}, {"NO", "raze-no", kBuildX, kBuildW}};
            if (const std::vector<int> pending = _play.cancelAsked ? pendingBuilds() : std::vector<int>{};
                _play.cancelFrom == picked->id && _play.colonyDetails &&
                std::find(pending.begin(), pending.end(), _play.cancelAsked) != pending.end())
                asking = "CANCEL IT?",
                actions = {{"YES", "cancel-yes", kInfoX, kInfoW}, {"NO", "cancel-no", kBuildX, kBuildW}};
        }
        const std::vector<std::string> cards = _play.staffView ? staffCards() : std::vector<std::string>{};
        int cardRows = 0; // (the panel's own 315 holds them)
        const std::vector<std::string> training =
            _play.staffView && _play.trainingView ? trainingLines() : std::vector<std::string>{};
        const size_t selected = sel.size();
        const int multiLines = (kMultiCellH * int((std::min(selected, kMultiPage) + 2) / 3) + lh - 1) / lh; // its grid
        const int lines = _play.buildMenu                         ? menuLines(lh)
                          : _play.researchMenu                    ? std::max(2, int(offered.size()) + 1)
                          : _play.vehicleMenu                     ? menuLines(lh) + int(std::min<size_t>(jobs, 4))
                          : _play.trainingView && _play.staffView ? 1
                          : _play.staffView                       ? cardRows + 2
                          : picked                                ? 0
                          : selected > 1                          ? 3 + (_play.pendingOrder ? 1 : 0) + multiLines
                          : _economy                              ? 9 + 5 * kJumpRows
                                                                  : 7;
        const int x = _screen.w - sideW + still(kNewWorldsSlide, _play.slideStartMs);
        const int y = 0;
        const int w = sideW;
        const int h = std::max(kNewWorldsH, kColonyTop + lines * lh + kColonyFoot);
        // (The panels over it, the build and Engineering ones, have their
        // titles a little lower: 7, 5, 6.)
        const bool overlay = _play.buildMenu || _play.vehicleMenu || _play.researchMenu;
        const char *title = _play.vehicleMenu && !_play.buildMenu   ? "ENGINEERING"
                            : _play.staffView && _play.trainingView ? "TRAINING"
                            : _play.staffView                       ? "STAFF"
                                                                    : "NEW WORLDS";
        const FadeScope fade(_screen, x, y, w, h, fadeOf(title, x, y, w, h));
        _ui.drawPanel(_screen, x, y, w, h, title,
                      overlay || _play.staffView ? (side == 'F'   ? 7
                                                    : side == 'K' ? 5
                                                                  : 6)
                                                 : -1,
                      -1, !_play.fades[title].on);
        _play.panels.push_back({{x, y, w, h}, _play.buttons.size()});
        addOpacityButton(title, x, y, w, -1);
        // The Romulans start with a little less (most of their recordings).
        static const char *const kNames[] = {"DILITHIUM",   "POLYCOMP", "THERMOCONC",
                                             "TRANSALUMIN", "NITRIUM",  "DURANIUM"};
        static constexpr int kStart[] = {500, 1000, 2300, 500, 4000, 5000};
        static constexpr int kRomulan[] = {500, 988, 2211, 497, 3500, 5000};
        std::pair<const char *, int> kStock[6];
        for (int i = 0; i < 6; ++i)
            kStock[i] = {kNames[i], side == 'R' ? kRomulan[i] : kStart[i]};
        int ty = y + kColonyFirstLine;
        const BuildingType *placing = _play.placing.empty() ? nullptr : buildingType(_play.placing);
        if ((_play.vehicleMenu && _economy) || _play.buildMenu) {
            drawMenu(x, ty, w, _play.buildMenu ? std::vector<const VehicleType *>{} : vehicles, menu, jobs);
        } else if (_play.researchMenu && _research) {
            // Research, as STNW.exe's research panel (0x55b6d0, 0x55b770,
            // 0x55b810; descriptors 0x6695d8, 0x6696f8, 0x669818) over NEW
            // WORLDS: the emblem at (12, 17) (the Federation's at (7, 17)),
            // its words at (51, 20, 100 x 80), and the topics in rows 50
            // high and 54 apart from (15, 80), three showing: each an icon
            // at (2, 2) and its name and state at (38, 0), 98 wide; a
            // click starts it. Page arrows and the close box along the foot.
            if (const Texture *logo = _ui.icon("logo32"))
                _ui.drawPicture(_screen, *logo, x + (side == 'F' ? 7 : 12), y + GameUi::kFrameTop, 32, 32);
            int iy = y + 20;
            for (const std::string &l : _ui.wrapSmall(
                     "RESEARCH PROJECTS CAN PROVIDE SOLUTIONS TO IMMEDIATE PROBLEMS AND INSIGHTS INTO THE FUTURE.",
                     100)) {
                if (iy + lh > y + 100)
                    break;
                _ui.drawSmall(_screen, x + 51, iy, l, kPanelWhite);
                iy += lh;
            }
            const int pages = std::max(1, int(offered.size() + 2) / 3);
            _play.menuPage = std::clamp(_play.menuPage, 0, pages - 1);
            const char *iconName = picked && picked->name == "sickbay" ? "medical" : "science";
            for (int k = 0; k < 3; ++k) {
                const size_t i = size_t(_play.menuPage * 3 + k);
                if (i >= offered.size())
                    break;
                const Research::Topic &t = _research->topics()[offered[i]];
                const int rx = x + 15;
                const int ry = y + 80 + k * 54;
                if (const Texture *ic = _ui.icon(iconName))
                    _ui.drawPicture(_screen, *ic, rx + 2, ry + 2, 32, 32);
                const std::string state =
                    t.running ? "RESEARCH IN PROGRESS. " + std::to_string(t.done * 100 / std::max(1, t.points)) + "%"
                              : "NOT STARTED.";
                int ly = ry;
                for (const std::string &line : {upperName(t.name) + " :", state})
                    for (const std::string &l : _ui.wrapSmall(line, 98)) {
                        if (ly + lh > ry + 50)
                            break;
                        _ui.drawSmall(_screen, rx + 38, ly, l, t.running ? bright : text);
                        ly += lh;
                    }
                _play.buttons.push_back({{rx, ry, 136, 50}, "topic" + std::to_string(i)});
            }
            if (offered.empty())
                _ui.drawSmall(_screen, x + 15 + 38, y + 80, "NO TOPICS", text);
            const int fy = y + (side == 'F' ? 295 : side == 'K' ? 296 : 297);
            _ui.drawVcr(_screen, x + 10, fy, 4, _play.menuPage > 0 ? 0 : 2);
            _ui.drawVcr(_screen, x + 10 + GameUi::kVcrW, fy, 5, _play.menuPage + 1 < pages ? 0 : 2);
            _play.buttons.push_back({{x + 10, fy, GameUi::kVcrW, GameUi::kButtonH}, "menu-prev"});
            _play.buttons.push_back({{x + 10 + GameUi::kVcrW, fy, GameUi::kVcrW, GameUi::kButtonH}, "menu-next"});
            _ui.drawClose(_screen, x + 138, fy);
            _play.buttons.push_back({{x + 138, fy, 12, 12}, "menu-close"});
        } else if (placing) {
            // Placing: the building and what it costs.
            _ui.drawSmall(_screen, x + kTextLeft, ty, placing->panel, bright);
            int line = 1;
            for (int m = 0; m < kMaterials; ++m)
                if (placing->costFor(side)[size_t(m)] > 0)
                    _ui.drawSmall(
                        _screen, x + kTextLeft, ty + lh * line++,
                        std::string(materialName(m)) + " = " + std::to_string(placing->costFor(side)[size_t(m)]),
                        _economy->stock()[size_t(m)] >= placing->costFor(side)[size_t(m)] ? text : Color{255, 80, 60});
        } else if (_play.staffView && _play.trainingView) {
            // Training, as STNW.exe's (0x5577a0, descriptor 0x667668):
            // the emblem at (12, 17), its words at (45, 18, 107 x 46),
            // each officer's course in a row from (16, 72), 46 apart (the
            // game's grid has two columns of 138 that can't both show in
            // the panel: Reluva shows one), its text at (36, 0), 102 wide;
            // a click starts it. Page arrows and the close box along the
            // foot.
            if (const Texture *logo = _ui.icon("logo32"))
                _ui.drawPicture(_screen, *logo, x + GameUi::kFrameSide, y + GameUi::kFrameTop, 32, 32);
            int iy = y + 18;
            for (const std::string &l :
                 _ui.wrapSmall("A STAFF DEVELOPMENT PROGRAM CAN IMPROVE THE WHOLE COLONY'S PROSPECTS.", 107)) {
                if (iy + lh > y + 64)
                    break;
                _ui.drawSmall(_screen, x + 45, iy, l, kPanelWhite);
                iy += lh;
            }
            if (training.empty())
                _ui.drawSmall(_screen, x + 16 + 36, y + 72, "NO ONE TO TRAIN", text);
            const int pages = std::max(1, int(training.size() + 3) / 4);
            _play.menuPage = std::clamp(_play.menuPage, 0, pages - 1);
            for (int k = 0; k < 4; ++k) {
                const size_t i = size_t(_play.menuPage * 4 + k);
                if (i >= training.size())
                    break;
                const FieldWork::Course &c = _fieldWork->courses()[i];
                const int rx = x + 16;
                const int ry = y + 72 + k * 46;
                if (const Texture *face = _ui.officerFace(_fieldWork->officers()[c.officer].officer->face))
                    _ui.drawPicture(_screen, *face, rx + 2, ry + 2, 32, 32);
                int ly = ry;
                for (const std::string &l : _ui.wrapSmall(training[i], 102)) {
                    if (ly + lh > ry + 42)
                        break;
                    _ui.drawSmall(_screen, rx + 36, ly, l, c.running ? bright : text);
                    ly += lh;
                }
                if (!c.finished && !c.running)
                    _play.buttons.push_back({{rx, ry, 138, 42}, "course" + std::to_string(i)});
            }
            const int fy = y + (side == 'F' ? 295 : side == 'K' ? 296 : 297);
            _ui.drawVcr(_screen, x + 10, fy, 4, _play.menuPage > 0 ? 0 : 2);
            _ui.drawVcr(_screen, x + 10 + GameUi::kVcrW, fy, 5, _play.menuPage + 1 < pages ? 0 : 2);
            _play.buttons.push_back({{x + 10, fy, GameUi::kVcrW, GameUi::kButtonH}, "menu-prev"});
            _play.buttons.push_back({{x + 10 + GameUi::kVcrW, fy, GameUi::kVcrW, GameUi::kButtonH}, "menu-next"});
            _ui.drawClose(_screen, x + 138, fy);
            _play.buttons.push_back({{x + 138, fy, 12, 12}, "training-close"});
        } else if (_play.staffView && _fieldWork) {
            // Staff, as STNW.exe's (0x5459b0; descriptor 0x664a50): the
            // officers' cards, each a row 48 high across the panel's inside
            // from its top: the officer's face, 32 x 32 at (2, 0), and four
            // lines at (36, 0): rank and name, speciality, skill, and the
            // building they're in (or OFF PLANET); a click picks one, and
            // the next of the colony's buildings or vehicles clicked takes
            // them. Along the foot the page arrows (8, 299), TRAINING (58,
            // 296, 55 wide) and the close box (137, 299).
            const int pages = std::max(1, int(cards.size() / 4 + kStaffRows - 1) / kStaffRows);
            _play.menuPage = std::clamp(_play.menuPage, 0, pages - 1);
            for (int k = 0; k < kStaffRows; ++k) {
                const size_t i = size_t(_play.menuPage * kStaffRows + k);
                if ((i + 1) * 4 > cards.size())
                    break;
                const int cx = x + GameUi::kFrameSide;
                const int cy = y + GameUi::kFrameTop + k * 48;
                const auto &o = _fieldWork->officers()[i];
                if (const Texture *face = _ui.officerFace(o.officer->face))
                    _ui.drawPicture(_screen, *face, cx + 2, cy, 32, 32);
                for (int l = 0; l < 4; ++l)
                    _ui.drawSmall(_screen, cx + 36, cy + lh * l, cards[i * 4 + size_t(l)],
                                  int(i) == _play.pickedOfficer ? bright
                                  : l == 0                      ? kPanelWhite
                                                                : text);
                _play.buttons.push_back({{cx, cy, w - 2 * GameUi::kFrameSide, 48}, "officer" + std::to_string(i)});
            }
            _ui.drawVcr(_screen, x + 8, y + 299, 4, _play.menuPage > 0 ? 0 : 2);
            _ui.drawVcr(_screen, x + 8 + GameUi::kVcrW, y + 299, 5, _play.menuPage + 1 < pages ? 0 : 2);
            _play.buttons.push_back({{x + 8, y + 299, GameUi::kVcrW, GameUi::kButtonH}, "menu-prev"});
            _play.buttons.push_back({{x + 8 + GameUi::kVcrW, y + 299, GameUi::kVcrW, GameUi::kButtonH}, "menu-next"});
            _ui.drawPill(_screen, x + 58, y + 296, 55, GameUi::kButtonH, "TRAINING", true);
            _play.buttons.push_back({{x + 58, y + 296, 55, GameUi::kButtonH}, "training"});
            _ui.drawClose(_screen, x + 137, y + 299);
            _play.buttons.push_back({{x + 137, y + 299, 12, 12}, "staff"});
        } else if (picked) {
            // One object, a unit or a building: its pages (objectPages()),
            // as the game lays them out in the panel's page area from (12,
            // 33): the page's title over it; the header's portrait (32 x 32
            // at (2, 0)), its health bar under it (32 x 3 at (2, 34), green
            // over red) and its lines 8 apart at (36, 0), each value 70 to
            // the right; then the sections from 44 down, each its icon at
            // (2, 1) and its label lines at (36, 0), the values 70 right.
            if (_play.pagedObject != picked->id)
                _play.pagedObject = picked->id, _play.objectPage = 0, _play.detailsPage = 0;
            _play.pagingDetails = _play.colonyDetails && picked->building && picked->slot == _playerSlot;
            int &page = _play.pagingDetails ? _play.detailsPage : _play.objectPage;
            page = std::clamp(page, 0, int(objPages.size()) - 1);
            const ObjectPage &pg = objPages[size_t(page)];
            _ui.drawSmall(_screen, x + kTextLeft, ty, pg.title, kPanelWhite);
            // (Recordings: the header's lines cyan, the sections' white.)
            constexpr Color kHeaderCyan{72, 232, 232};
            const int px = x + kPageX;
            const int py = y + kPageY;
            auto block = [&](const std::string &rows, int lx, int ly, Color colour) {
                int k = 0;
                for (size_t from = 0;; ++k) {
                    const size_t to = rows.find('\n', from);
                    if (const std::string l = rows.substr(from, to - from); !l.empty())
                        _ui.drawSmall(_screen, lx, ly + kPageLineH * k, l, colour);
                    if (to == std::string::npos)
                        break;
                    from = to + 1;
                }
            };
            int sy = py;
            if (pg.header) {
                const BuildingType *pbt = picked->building ? buildingType(picked->name) : nullptr;
                const std::string own =
                    pbt ? buildingPortrait(pbt->upgradeOf.empty() ? pbt->id : pbt->upgradeOf, side) : "";
                const Texture *t = !own.empty() ? _ui.objectPortrait(own) : nullptr;
                if (!t && picked->type)
                    t = _ui.objectPortrait(portraitOf(picked->type));
                if (t)
                    _ui.drawPicture(_screen, *t, px + 2, py, 32, 32);
                const int green = int(32 * std::clamp(picked->hp / std::max(1.0f, picked->maxHp), 0.0f, 1.0f));
                fillRect(_screen, px + 2, py + 34, green, 3, Color{0, 255, 0});
                fillRect(_screen, px + 2 + green, py + 34, 32 - green, 3, Color{255, 0, 0});
                const auto head = objectHeader(*picked);
                block(head[0] + "\n" + head[1] + "\nSHIELD COVER" + (pg.efficiency ? "\nEFFICIENCY" : ""), px + 36, py,
                      kHeaderCyan);
                const ColonyStructure *c = pg.efficiency ? structureOf(picked->id) : nullptr;
                block("\n\n" + head[2] +
                          (c && _economy ? "\n" + std::to_string(int(_economy->efficiency(*c) * 100)) + "%" : ""),
                      px + 36 + kInfoValueX, py, kHeaderCyan);
                sy = py + kPageSectionsY;
            }
            for (const ObjectSection &sec : pg.sections) {
                const Texture *icon = !sec.picture.empty() ? _ui.objectPortrait(sec.picture)
                                      : sec.portrait       ? _ui.objectPortrait(portraitOf(sec.portrait))
                                                           : _ui.icon(sec.icon);
                if (icon)
                    _ui.drawPicture(_screen, *icon, px + 2, sy + 1, 32, 32);
                block(sec.labels, px + 36, sy, kPanelWhite);
                block(sec.values, px + 36 + kInfoValueX, sy, kPanelWhite);
                if (sec.bar >= 0) { // (the vehicle yard's, at (2, 222))
                    const int done = int(32 * std::clamp(sec.bar, 0.0f, 1.0f));
                    fillRect(_screen, px + 2, py + 222, done, 3, Color{0, 255, 0});
                    fillRect(_screen, px + 2 + done, py + 222, 32 - done, 3, Color{255, 0, 0});
                }
                if (!sec.action.empty())
                    _play.buttons.push_back({{px, sy, kPageW, std::max(sec.h, 32)}, sec.action});
                sy += std::max(sec.h, 32) + 1;
            }
            if (_play.pendingOrder)
                _ui.drawSmall(_screen, x + kTextLeft, y + h - kPillRise - 2 * lh - 4, pendingOrderName(), bright);
            if (!asking.empty())
                _ui.drawSmall(_screen, x + kTextLeft, y + h - kPillRise - lh - 2, asking, bright);
            for (const Pill &p : actions) {
                _ui.drawPill(_screen, x + p.px, y + h - kPillRise, p.pw, kPillH, p.label, false);
                _play.buttons.push_back({{x + p.px, y + h - kPillRise, p.pw, kPillH}, p.action});
            }
            drawPageArrows(x, y + h - kPillRise, page, int(objPages.size()));
        } else if (sel.size() > 1) {
            // MULTISELECTION as the game lays it out (0x5515b0, 0x555ed0):
            // its header, then pages of 15 in cells of 46 x 48 from (12, 33),
            // filled a column of five at a time, three columns; each
            // object's portrait at (7, 3) in its cell, 32 x 32, its health a
            // bar 32 x 3 under it at (7, 37); those ticked framed. No
            // buttons (the game's DELETE and INVERT aren't shown).
            const int pages = int((sel.size() + kMultiPage - 1) / kMultiPage);
            _play.multiPage = std::clamp(_play.multiPage, 0, pages - 1);
            _ui.drawSmall(_screen, x + kTextLeft, ty,
                          pages > 1
                              ? "MULTISELECTION " + std::to_string(_play.multiPage + 1) + "/" + std::to_string(pages)
                              : std::string("MULTISELECTION"),
                          kPanelWhite);
            const int gx = x + GameUi::kFrameSide;
            const int gy = y + kMultiTop;
            const size_t first = size_t(_play.multiPage) * kMultiPage;
            for (size_t i = first; i < sel.size() && i < first + kMultiPage; ++i) {
                const Unit *m = _world->unit(sel[i]);
                if (!m)
                    continue;
                const int k = int(i - first);
                const int cx = gx + (k / kMultiRows) * kMultiCellW;
                const int cy = gy + (k % kMultiRows) * kMultiCellH;
                // Each entry a button: the portrait in a 2-pixel bevel
                // within its 32 x 32, raised (light over and left, dark
                // under and right, as a recording shows); a ticked one
                // pressed in (the bevel the other way round).
                const bool ticked = _play.multiTicked.count(m->id) > 0;
                constexpr Color kLight{198, 198, 200};
                constexpr Color kDark{64, 66, 67};
                const Color over = ticked ? kDark : kLight;
                const Color under = ticked ? kLight : kDark;
                fillRect(_screen, cx + 7, cy + 3, 32, 2, over), fillRect(_screen, cx + 7, cy + 3, 2, 32, over);
                fillRect(_screen, cx + 7, cy + 33, 32, 2, under), fillRect(_screen, cx + 37, cy + 3, 2, 32, under);
                if (const Texture *t = m->type ? _ui.objectPortrait(portraitOf(m->type)) : nullptr) {
                    // (At half its brightness: a recording shows an entry's
                    // portrait so against the same one on its own page.)
                    _ui.drawPicture(_screen, *t, cx + 9, cy + 5, 28, 28);
                    for (int yy = std::max(0, cy + 5); yy < std::min(_screen.h, cy + 33); ++yy) {
                        uint8_t *row = _screen.row(yy);
                        for (int xx = std::max(0, cx + 9); xx < std::min(_screen.w, cx + 37); ++xx)
                            for (int ch = 0; ch < 3; ++ch)
                                row[xx * 4 + ch] = uint8_t(row[xx * 4 + ch] / 2);
                    }
                } else
                    _ui.drawSmall(_screen, cx + 9, cy + 12, m->kind.name.substr(0, 4), text);
                const int green = int(32 * std::clamp(m->hp / std::max(1.0f, m->maxHp), 0.0f, 1.0f));
                fillRect(_screen, cx + 7, cy + 37, green, 3, Color{0, 255, 0});
                fillRect(_screen, cx + 7 + green, cy + 37, 32 - green, 3, Color{255, 0, 0});
                _play.buttons.push_back({{cx, cy, kMultiCellW, kMultiCellH}, "msel" + std::to_string(m->id)});
            }
            if (_play.pendingOrder)
                _ui.drawSmall(_screen, x + kTextLeft, y + h - kPillRise, pendingOrderName(), bright);
        } else {
            // The colony's summary as the game writes it (0x550618): its
            // size, a blank line, the six materials (their names, and "="
            // and the figure in a column of their own), a blank line and
            // JUMP TO; white.
            std::string size = "COLONY SIZE = 20/50";
            if (_economy) {
                for (int i = 0; i < 6; ++i)
                    kStock[i].second = _economy->stock()[size_t(i)];
                size = "COLONY SIZE = " + std::to_string(_economy->colonySize()) + "/" +
                       std::to_string(_economy->capacity());
            }
            const int space = _ui.smallWidth(" ");
            _ui.drawSmall(_screen, x + kTextLeft + space, ty, size, kPanelWhite);
            for (int i = 0; i < 6; ++i) {
                const int ly = ty + lh * (2 + i);
                _ui.drawSmall(_screen, x + kTextLeft, ly, kStock[i].first, kPanelWhite);
                _ui.drawSmall(_screen, x + kTextLeft + kStockValueX, ly, "= " + std::to_string(kStock[i].second),
                              kPanelWhite);
            }
            // JUMP TO: on the left a slot for each class of the colony's
            // objects (a click: the camera to the next of them), on the
            // right battle groups 1-5 (the first member's portrait as Ctrl+N
            // stored it; a click selects the group and goes to its first
            // member); 32 x 32 at x 35 and
            // 99, y 110 on, 35 apart (the game's slots 0x6d-0x76).
            if (_economy && _world) {
                _ui.drawSmall(_screen, x + kTextLeft + 12 * space, ty + lh * 9, "JUMP TO", kPanelWhite);
                const int race = side == 'K' ? 1 : side == 'R' ? 2 : 0;
                for (int i = 0; i < 10; ++i) {
                    const int ix = x + (i < 5 ? kJumpLeftX : kJumpRightX);
                    const int iy = y + kJumpTop + (i % 5) * kJumpStep;
                    // (A group's: its first member's when it was stored.)
                    const int type = i < 5 ? kJumpIcons[race][i] : _play.groupPicture[size_t(i - 5)];
                    const Texture *t = type ? _ui.objectPortrait(portraitOf(type)) : nullptr;
                    if (t)
                        _ui.drawPicture(_screen, *t, ix, iy, kJumpIcon, kJumpIcon);
                    frameRect(_screen, ix - 1, iy - 1, kJumpIcon + 2, kJumpIcon + 2,
                              Color{uint8_t(text.r / 2), uint8_t(text.g / 2), uint8_t(text.b / 2)});
                    if (i >= 5 && !t)
                        _ui.drawSmall(_screen, ix + kJumpIcon / 2 - 3, iy + kJumpIcon / 2 - lh / 2,
                                      std::to_string(i - 4), text);
                    _play.buttons.push_back({{ix, iy, kJumpIcon, kJumpIcon}, "jump" + std::to_string(i)});
                }
            }
            _ui.drawPill(_screen, x + 85, y + h - kPillRise, 35, kPillH, "BUILD", false);
            _play.buttons.push_back({{x + 85, y + h - kPillRise, 35, kPillH}, "build"});
            drawPageArrows(x, y + h - kPillRise);
        }
    }

    // TRICORDER (exe.md#the-tricorder): the relief round the camera at
    // its zoom, the side's units on it (with the full-screen one up, the
    // main view instead: drawPlay()); a line naming what's under the
    // pointer (else the view and zoom); COMMS, ALLY, ZOOM under it.
    {
        const int x = _screen.w - sideW;
        const int w = sideW;
        const int h = kTricorderH;
        const int y = _screen.h - h + still(kTricorderSlide, _play.slideStartMs);
        const FadeScope fade(_screen, x, y, w, h, fadeOf("TRICORDER", x, y, w, h));
        _ui.drawPanel(_screen, x, y, w, h, "TRICORDER", _ui.tricorderTitleY(), _ui.tricorderOpacityY(),
                      !_play.fades["TRICORDER"].on);
        _ui.drawSizeToggle(_screen, x, y);
        _play.panels.push_back({{x, y, w, h}, _play.buttons.size()});
        addOpacityButton("TRICORDER", x, y, w, _ui.tricorderOpacityY());
        const int textY = y + kTricorderReadoutY;
        const int mx = x + kTricorderMapX;
        const int my = y + kTricorderMapY;
        const int mw = kTricorderMapW;
        const int mh = kTricorderMapH;
        const int tiles = kTricorderTiles << _tricorderZoom;
        if (_hasMap) {
            _tricorder = {mx, my, mw, mh};
            const MapViewer::Relief relief = tricorderRelief(_tricorder, tiles);
            // (With the full-screen one up, the main camera's view, made
            // small, in its place: play-fed-lp.md.)
            if (!_play.tricorderFull)
                drawTricorderMap(relief);
            else
                drawSceneInset(_tricorder);
            // (Its objects, each side's own colour, whoever it is to the
            // player, stamped into the sheets: drawTricorderMap.)
            // With the full-screen Tricorder up its line carries the compass.
            // (One line, as the game writes it, 0x530020.)
            const std::string line = _play.tricorderFull ? compassStrip() : tricorderReadout(relief);
            _ui.drawSmall(_screen, x + kTricorderReadoutX, textY, line, Color{235, 235, 235});
        }
        struct PillAt {
            int x;
            int w;
            bool longPill;
            const char *label;
            const char *action;
        };
        // (The Federation's row 2 higher, its ZOOM 35 wide: the row's
        // descriptors, 0x6687c0, 0x668930, 0x668aa0.)
        const bool fed = side == 'F';
        const int rowY = y + kTricorderButtonsY - (fed ? 2 : 0);
        for (const PillAt &p : {PillAt{10, 45, true, "COMMS", "tri-comms"}, PillAt{58, 45, true, "ALLY", "tri-ally"},
                                PillAt{108, fed ? 35 : 41, false, "ZOOM", "tri-zoom"}}) {
            const bool lit = _play.allyOpen && std::string_view(p.action) == "tri-ally";
            _ui.drawPill(_screen, x + p.x, rowY, p.w, GameUi::kButtonH, p.label, p.longPill, lit ? 1 : 0);
            _play.buttons.push_back({{x + p.x, rowY, p.w, GameUi::kButtonH}, p.action});
        }
        // ALLY: STNW.exe's standing-orders panel (0x55bac0, 0x55bbc0,
        // 0x55bc50; descriptors 0x6699b0, 0x669a90, 0x669b70) over NEW
        // WORLDS: the emblem at (12, 17), its words at (55, 28, 98 x 56),
        // then a row for each other race in the mission from (16, 84), 34
        // apart: the race's emblem (lbp/gui/fedaln ...) and its name and
        // the player's posture towards it at (34, 0); the close box along
        // the foot. A click on a race opens the posture box (0x52f350) in
        // the screen's middle, its three choices (the game's control is a
        // three-way switch; Reluva's labels).
        if (_play.allyOpen && _world) {
            const int ax = _screen.w - sideW;
            const int ay = 0;
            const int aw = sideW;
            const int ah = kNewWorldsH;
            // (It fades as NEW WORLDS, whose place and title it takes.)
            _ui.drawPanel(_screen, ax, ay, aw, ah, "NEW WORLDS",
                          side == 'F'   ? 7
                          : side == 'K' ? 5
                                        : 6,
                          -1, !_play.fades["NEW WORLDS"].on);
            _play.panels.push_back({{ax, ay, aw, ah}, _play.buttons.size()});
            addOpacityButton("NEW WORLDS", ax, ay, aw, -1);
            if (const Texture *logo = _ui.icon("logo32"))
                _ui.drawPicture(_screen, *logo, ax + GameUi::kFrameSide, ay + GameUi::kFrameTop, 32, 32);
            int iy = ay + 28;
            for (const std::string &l :
                 _ui.wrapSmall("YOU CAN SET YOUR FORCE'S STANDING ORDERS FOR ENCOUNTERS WITH VARIOUS RACES.", 98)) {
                if (iy + lh > ay + 84)
                    break;
                _ui.drawSmall(_screen, ax + 55, iy, l, kPanelWhite);
                iy += lh;
            }
            int ry = ay + 84;
            for (int slot : allyRaces()) {
                if (ry + 32 > ay + ah - GameUi::kFrameFoot)
                    break;
                const char race = _ai ? _ai->raceOf(slot) : '?';
                const int st = _world->stance(_playerSlot, slot);
                if (const Texture *e = _ui.icon(raceEmblem(race)))
                    _ui.drawPicture(_screen, *e, ax + 16, ry, 32, 32);
                _ui.drawSmall(_screen, ax + 16 + 34, ry + 4, upperCase(raceName(race)),
                              slot == _play.allyPick ? bright : text);
                _ui.drawSmall(_screen, ax + 16 + 34, ry + 4 + lh,
                              st == 1   ? "FRIENDLY"
                              : st == 2 ? "NEUTRAL"
                                        : "HOSTILE",
                              st == 3 ? Color{255, 90, 70} : text);
                _play.buttons.push_back({{ax + 16, ry, 180 - 34, 32}, "ally-race" + std::to_string(slot)});
                ry += 34;
            }
            const int fy = ay + (side == 'F' ? 295 : side == 'K' ? 296 : 297);
            _ui.drawClose(_screen, ax + 138, fy);
            _play.buttons.push_back({{ax + 138, fy, 12, 12}, "tri-ally"});
            if (_play.allyPick >= 0) {
                constexpr int kPw = 102;
                constexpr int kPh = 94;
                const int px = (_screen.w - kPw) / 2;
                const int py = (_screen.h - kPh) / 2;
                _ui.drawPanel(_screen, px, py, kPw, kPh, "POSTURE", -1, -2);
                _play.panels.push_back({{px, py, kPw, kPh}, _play.buttons.size()});
                const int cur = _world->stance(_playerSlot, _play.allyPick);
                int oy = py + GameUi::kFrameTop + 4;
                for (const auto &[label, v] :
                     {std::pair{"FRIENDLY", 1}, std::pair{"NEUTRAL", 2}, std::pair{"HOSTILE", 3}}) {
                    _ui.drawPill(_screen, px + 16, oy, kPw - 32, GameUi::kButtonH, label, true, v == cur ? 1 : 0);
                    _play.buttons.push_back(
                        {{px + 16, oy, kPw - 32, GameUi::kButtonH}, "ally-set" + std::to_string(v)});
                    oy += GameUi::kButtonH + 6;
                }
            }
        }
    }

    // COMMUNICATIONS: a message (the latest, unless the arrows have gone
    // back), with its sender's portrait and n/N; under it DELETE, the
    // first / previous / next / last arrows, MISSION (the objectives) and
    // X (the panel away until the next message).
    if (!_play.commsClosed) {
        if (!_play.commsSlid)
            _play.commsSlid = true, _play.commsSlideMs = _nowMs;
        // (In the first-person camera, the game's mode 0, at the screen's
        // top instead, 0x529a10.)
        const bool eye = _map.view() == MapViewer::View::kFirstPerson;
        const int w = kCommsW;
        const int h = kCommsH;
        const int x = (_screen.w - w) / 2;
        const int y = eye ? 0 : _screen.h - kCommsOpenRise + still(kCommsOpenRise, _play.commsSlideMs);
        const FadeScope fade(_screen, x, y, w, h, fadeOf("COMMUNICATIONS", x, y, w, h));
        _ui.drawPanel(_screen, x, y, w, h, "COMMUNICATIONS", -1, -1, !_play.fades["COMMUNICATIONS"].on);
        _play.panels.push_back({{x, y, w, h}, _play.buttons.size()});
        addOpacityButton("COMMUNICATIONS", x, y, w, -1);
        const int n = int(_log.size());
        const int shown = _play.commsShown < 0 || _play.commsShown >= n ? n - 1 : _play.commsShown;
        const int tx = x + kCommsTextX;
        const int ty0 = y + GameUi::kFrameTop;
        if (_log.empty()) {
            _ui.drawSmall(_screen, tx, ty0, "NO MESSAGES ON FILE.", text);
        } else {
            const auto &[sender, message] = _log[size_t(shown)];
            const std::string natives = level.shortName == "C9" ? "orion" : "taubat";
            // The face the message's officer number gives (the mission's
            // mail for that section), else the section's.
            const std::string section = fs::toLower(sender.substr(0, sender.find(' ')));
            const int own = size_t(shown) < _logFaces.size() ? _logFaces[size_t(shown)] : 0;
            const Texture *face = _ui.messageFace(own > 0 ? own : messageOfficer(level.shortName, side, section));
            if (const Texture *p = face ? face : _ui.portraitFor(sender, natives))
                _ui.drawPicture(_screen, *p, x + GameUi::kFrameSide, ty0, kCommsPortrait, kCommsPortrait);
            int ty = ty0;
            _ui.drawSmall(_screen, tx, ty, upperCase(sender + ":"), text);
            ty += lh; // (a line between the sender and the message, as the recordings show)
            for (const std::string &l : _ui.wrapSmall(message, kCommsTextW)) {
                ty += lh;
                if (ty + lh > ty0 + kCommsTextH + lh)
                    break;
                _ui.drawSmall(_screen, tx, ty, l, text);
            }
            const std::string counter = std::to_string(shown + 1) + "/" + std::to_string(n);
            _ui.drawSmall(_screen, tx + kCommsTextW - _ui.smallWidth(counter), ty0 + kCommsTextH + 2, counter, text);
        }
        const int by = y + kCommsButtonsY;
        _ui.drawPill(_screen, x + 11, by, 52, GameUi::kButtonH, "DELETE", false);
        _play.buttons.push_back({{x + 11, by, 52, GameUi::kButtonH}, "comms-delete"});
        static constexpr const char *kVcrActions[4] = {"comms-first", "comms-prev", "comms-next", "comms-last"};
        for (int i = 0; i < 4; ++i) {
            _ui.drawVcr(_screen, x + 65 + i * GameUi::kVcrW, by, i);
            _play.buttons.push_back(
                {{x + 65 + i * GameUi::kVcrW, by, GameUi::kVcrW, GameUi::kButtonH}, kVcrActions[i]});
        }
        _ui.drawPill(_screen, x + 150, y + 84, 70, GameUi::kButtonH, "MISSION", false, _play.commandShown ? 1 : 0);
        _play.buttons.push_back({{x + 150, y + 84, 70, GameUi::kButtonH}, "comms-mission"});
        _ui.drawClose(_screen, x + 295, by);
        _play.buttons.push_back({{x + 295, by, 12, 12}, "comms-close"});
    }

    // COMMAND: what MISSION (on COMMUNICATIONS) opens, as STNW.exe's
    // Command panel (0x529c70; descriptors 0x667788, 0x6678a8, 0x6679c8):
    // 320 x 292 in the screen's middle (7 lower), the side's emblem at
    // (12, 17), the level's name and its title in white at (55, 28), and
    // the side's objectives four to a page in rows of 42 from (18, 72)
    // (each "Mission objective: ... - incomplete / - complete", in the
    // body font's light blue, its text 38 in); the page arrows at (10,
    // 272) and the close box at (296, 272).
    if (_run && _play.commandShown) {
        const MissionScript *script = findMissionScript(level.shortName, side);
        const int w = kCommandW;
        const int h = kCommandH;
        const int x = (_screen.w - w) / 2;
        const int y = (_screen.h - h) / 2 + 7;
        const int titleY = side == 'F' ? 7 : side == 'K' ? 5 : 6;
        const FadeScope fade(_screen, x, y, w, h, fadeOf("COMMAND", x, y, w, h));
        _ui.drawPanel(_screen, x, y, w, h, "COMMAND", titleY, -1, !_play.fades["COMMAND"].on);
        _play.panels.push_back({{x, y, w, h}, _play.buttons.size()});
        addOpacityButton("COMMAND", x, y, w, -1);
        if (const Texture *logo = _ui.icon("logo32"))
            _ui.drawPicture(_screen, *logo, x + GameUi::kFrameSide, y + GameUi::kFrameTop, 32, 32);
        _ui.drawSmall(_screen, x + 55, y + 28, upperCase(levelLabel()), kPanelWhite);
        _ui.drawSmall(_screen, x + 55, y + 28 + lh, upperCase(level.title), kPanelWhite);
        std::vector<std::string> rows;
        for (const MissionScript::Objective &o : script->objectives) {
            const MissionRun::State st = _run->objectiveState(o.id);
            if (st == MissionRun::State::kHidden)
                continue;
            const std::string *t = _table.find(o.id);
            rows.push_back("MISSION OBJECTIVE: " + (t ? *t : std::to_string(o.id)) +
                           (st == MissionRun::State::kComplete ? " - COMPLETE" : " - INCOMPLETE"));
        }
        const int pages = std::max(1, int(rows.size() + kCommandRows - 1) / kCommandRows);
        _play.commandPage = std::clamp(_play.commandPage, 0, pages - 1);
        constexpr Color kRowText{187, 230, 255};
        for (int r = 0; r < kCommandRows; ++r) {
            const size_t i = size_t(_play.commandPage * kCommandRows + r);
            if (i >= rows.size())
                break;
            const int ry = y + 72 + r * kCommandRowH;
            int ly = ry;
            for (const std::string &l : _ui.wrapSmall(rows[i], 244)) {
                if (ly + lh > ry + kCommandRowH)
                    break;
                _ui.drawSmall(_screen, x + 18 + 38, ly, l, kRowText);
                ly += lh;
            }
        }
        _ui.drawVcr(_screen, x + 10, y + 272, 4, _play.commandPage > 0 ? 0 : 2);
        _ui.drawVcr(_screen, x + 10 + GameUi::kVcrW, y + 272, 5, _play.commandPage + 1 < pages ? 0 : 2);
        _play.buttons.push_back({{x + 10, y + 272, GameUi::kVcrW, GameUi::kButtonH}, "cmd-prev"});
        _play.buttons.push_back({{x + 10 + GameUi::kVcrW, y + 272, GameUi::kVcrW, GameUi::kButtonH}, "cmd-next"});
        _ui.drawClose(_screen, x + 296, y + 272);
        _play.buttons.push_back({{x + 296, y + 272, 12, 12}, "cmd-close"});
    }
    drawPlaybook();
    if (sliding)
        redraw(); // (the next frame moves them on)
}

int MissionViewer::menuLines(int lh) const {
    (void)lh;
    return 1; // (the menus fill NEW WORLDS' own 315)
}

// The build and vehicle menus as STNW.exe's build and Engineering panels
// (0x55b1c0, 0x5574b0; descriptors 0x6690b8, 0x669270, 0x669428 and
// 0x667320, 0x667438, 0x667550), over NEW WORLDS in its place: the side's
// emblem at (12, 17); three entries a page in a column from (50, 25), 65
// apart, each the side's 90 x 60 cell (ptrt/r_s) with the large portrait
// over it; the text box at (20, 218), 127 x 75: the entry under the
// pointer's name and role, then its costs as the game writes them
// (0x5435d0, 0x542f00: "DILITHIUM = 5G", four at most; "SUPPLIED
// PREFABRICATED / NO COMMODITIES REQUIRED." for none; "INSUFFICIENT
// RESOURCES" for a vehicle the stock can't pay). Along the foot the page
// arrows (10), the build panel's PER and DEMO pills (52, 96: the game's do
// nothing) and the close box (138), at y 297 (the Klingons' 296, the
// Federation's 295). Reluva shows its vehicle orders in the text box while
// no entry is under the pointer (the game's panel has no place for them).
void MissionViewer::drawMenu(int x, int ty, int w, const std::vector<const VehicleType *> &vehicles,
                             const std::vector<const BuildingType *> &buildings, size_t jobs) {
    (void)w;
    const int lh = _ui.smallHeight();
    const Color text = _ui.textColor();
    const Color bright = _ui.brightColor();
    const char side = this->side();
    const int y = ty - kColonyFirstLine;
    struct Item {
        std::string portrait;
        std::string name;
        std::string role;
        Stock cost;
        bool pays;
        bool open;
    };
    std::vector<Item> items;
    const Stock st = _economy ? _economy->stock() : Stock{};
    auto pays = [&](const Stock &c) {
        for (int m = 0; m < kMaterials; ++m)
            if (st[size_t(m)] < c[size_t(m)])
                return false;
        return true;
    };
    for (const BuildingType *t : buildings) {
        const bool upgrade = !t->upgradeOf.empty();
        items.push_back({buildingPortrait(upgrade ? t->upgradeOf : t->id, side), t->panel,
                         upgrade ? "AN UPGRADE" : roleOf(t->id), t->costFor(side), pays(t->costFor(side)),
                         _economy->available(*t)});
    }
    for (const VehicleType *v : vehicles) {
        const CombatType *ct = combatType(v->type);
        std::string pic = portraitOf(v->type);
        if (pic.size() > 2)
            pic.resize(pic.size() - 2); // the large one
        items.push_back({pic, v->panel, ct ? roleOf(ct->name) : "", v->cost, pays(v->cost), true});
    }
    const int pages = std::max(1, int((items.size() + 2) / 3));
    _play.menuPage = std::clamp(_play.menuPage, 0, pages - 1);
    if (const Texture *logo = _ui.icon("logo32"))
        _ui.drawPicture(_screen, *logo, x + GameUi::kFrameSide, y + GameUi::kFrameTop, 32, 32);
    int shown = -1; // the entry under the pointer
    for (int k = 0; k < 3; ++k) {
        const int i = _play.menuPage * 3 + k;
        if (i >= int(items.size()))
            break;
        const Item &it = items[size_t(i)];
        const Rect cell{x + kMenuCellX, y + kMenuCellY + k * kMenuCellStep, kMenuCellW, kMenuCellH};
        if (const Texture *back = _ui.icon("cell"))
            _ui.drawPicture(_screen, *back, cell.x, cell.y, cell.w, cell.h);
        if (const Texture *t = _ui.objectPortrait(it.portrait))
            _ui.drawPicture(_screen, *t, cell.x + (kMenuCellW - kMenuIconW) / 2, cell.y, kMenuIconW, kMenuIcon, true);
        // (Reluva marks the entry under the pointer, and a click that
        // can't be taken, with a frame round it.)
        const bool flash = _play.menuFlash.first == i && _nowMs - _play.menuFlash.second < 300;
        if (cell.contains(_mouseX, _mouseY))
            shown = i;
        if (flash || shown == i)
            frameRect(_screen, cell.x - 1, cell.y - 1, cell.w + 2, cell.h + 2, flash ? Color{255, 60, 255} : bright);
        if (!it.open || !it.pays) // (dimmed: not yet open, or the stock can't pay)
            for (int yy = cell.y; yy < cell.y + cell.h && yy < _screen.h; ++yy)
                for (int xx = cell.x; xx < cell.x + cell.w && xx < _screen.w; ++xx) {
                    uint8_t *px = _screen.row(yy) + xx * 4;
                    px[0] = uint8_t(px[0] / 2), px[1] = uint8_t(px[1] / 2), px[2] = uint8_t(px[2] / 2);
                }
        _play.buttons.push_back({cell, "menu-item" + std::to_string(i)});
    }
    // The text box.
    std::vector<std::string> box;
    if (shown >= 0) {
        const Item &it = items[size_t(shown)];
        box.push_back(it.name + ".");
        if (!it.role.empty())
            box.push_back(it.role);
        static const char *const kUnits[] = {"G", "T", "T", "T", "KG", "KG"};
        int lines = 0;
        for (int m = 0; m < kMaterials && lines < 4; ++m)
            if (it.cost[size_t(m)] > 0)
                box.push_back(std::string(materialName(m)) + " = " + std::to_string(it.cost[size_t(m)]) + kUnits[m]),
                    ++lines;
        if (lines == 0)
            box.push_back("SUPPLIED PREFABRICATED"), box.push_back("NO COMMODITIES REQUIRED.");
        if (_play.vehicleMenu && !it.pays)
            box.push_back("INSUFFICIENT RESOURCES");
    }
    int by = y + kMenuTextY;
    for (const std::string &line : box)
        for (const std::string &l : _ui.wrapSmall(line, kMenuTextW)) {
            if (by + lh > y + kMenuTextY + kMenuTextH)
                break;
            _ui.drawSmall(_screen, x + kMenuTextX, by, l, by == y + kMenuTextY ? bright : text);
            by += lh;
        }
    // The yards' work, while no entry is under the pointer: the side's
    // orders, in work then waiting; a click on one of the player's (not
    // yet rolling out) asks, a second cancels it.
    const auto orders = _play.vehicleMenu && _economy && shown < 0 ? ordersShown(*_economy)
                                                                   : std::vector<const Economy::VehicleJob *>{};
    for (size_t i = 0; i < orders.size() && i < jobs && i < 8; ++i) {
        const Economy::VehicleJob &j = *orders[i];
        const VehicleType *v = vehicleType(j.type);
        const int pct = j.total > 0 ? int(100 - std::max(0.0, j.work) * 100 / j.total) : 100;
        const int ly = y + kMenuTextY + lh * int(i);
        const std::string name = v ? v->panel : "?";
        const bool asked = _play.orderAsked == j.id;
        _ui.drawSmall(_screen, x + kMenuTextX, ly,
                      asked    ? "CANCEL " + name + "?"
                      : j.yard ? name + " " + std::to_string(pct) + "%"
                               : name + " IN QUEUE",
                      asked ? bright : text);
        if (!j.asker && j.rollout < 0)
            _play.buttons.push_back({{x + kMenuTextX, ly, kMenuTextW, lh}, "order" + std::to_string(j.id)});
    }
    // The foot.
    const int fy = y + (side == 'F' ? 295 : side == 'K' ? 296 : 297);
    _ui.drawVcr(_screen, x + 10, fy, 4, _play.menuPage > 0 ? 0 : 2);
    _ui.drawVcr(_screen, x + 10 + GameUi::kVcrW, fy, 5, _play.menuPage + 1 < pages ? 0 : 2);
    _play.buttons.push_back({{x + 10, fy, GameUi::kVcrW, GameUi::kButtonH}, "menu-prev"});
    _play.buttons.push_back({{x + 10 + GameUi::kVcrW, fy, GameUi::kVcrW, GameUi::kButtonH}, "menu-next"});
    if (!_play.vehicleMenu || _play.buildMenu) {
        _ui.drawPill(_screen, x + 52, fy, 40, GameUi::kButtonH, "PER", true);
        _ui.drawPill(_screen, x + 96, fy, 40, GameUi::kButtonH, "DEMO", true);
    }
    _ui.drawClose(_screen, x + 138, fy);
    _play.buttons.push_back({{x + 138, fy, 12, 12}, "menu-close"});
}

const char *MissionViewer::buildMenuTitle() const {
    return _play.vehicleMenu && !_play.buildMenu ? "VEHICLES" : "BUILD";
}

// The Tricorder's line (exe.md#the-tricorder): with the pointer over
// it, what's there: one of the side's objects in sight (FRIENDLY,
// NEUTRAL or HOSTILE, by the player's posture to its side, then DEFENSES,
// STRUCTURE or UNIT), ground no unit can cross (IMPASSABLE), a surveyed
// deposit (its ore AT <a:b>) or the ground (TERRAIN AT <a:b>); else the
// view and its zoom (RELIEF X2).
std::string MissionViewer::tricorderReadout(const MapViewer::Relief &relief) const {
    // The game's line (0x530020): a space, the view's name padded to 13,
    // the zoom.
    static const char *const kView[] = {" STARSHIP     ", " RELIEF       ", " RELIEF ORBIT ", " RELIEF FIXED "};
    static const char *const kZoom[] = {"X4", "X2", "X1"};
    float wx = 0;
    float wy = 0;
    if (!Rect{relief.x, relief.y, relief.w, relief.h}.contains(_mouseX, _mouseY) ||
        !_map.reliefToWorld(relief, _mouseX, _mouseY, wx, wy))
        return std::string(kView[std::clamp(_tricorderView, 0, 3)]) + kZoom[_tricorderZoom];
    // An object within two pixels' worth of the pointer.
    float x1 = wx;
    float y1 = wy;
    _map.reliefToWorld(relief, _mouseX + 2, _mouseY, x1, y1);
    return tricorderReadoutAt(wx, wy, std::max(std::hypot(x1 - wx, y1 - wy), 1500.0f));
}

// The main camera's view made small in a panel's place (the scene as last
// drawn, under the overlay): its middle, as wide as the place allows.
void MissionViewer::drawSceneInset(const Rect &at) {
    drawSceneInset(at, _map.lastScene());
}

void MissionViewer::drawSceneInset(const Rect &at, const std::vector<uint8_t> &scene) {
    if (at.w <= 0 || at.h <= 0 || scene.size() != size_t(_screen.w) * size_t(_screen.h) * 4)
        return;
    // The scene's part with the place's shape, centred.
    int sw = _screen.w;
    int sh = _screen.w * at.h / at.w;
    if (sh > _screen.h)
        sh = _screen.h, sw = _screen.h * at.w / at.h;
    const int sx = (_screen.w - sw) / 2;
    const int sy = (_screen.h - sh) / 2;
    for (int y = 0; y < at.h; ++y) {
        if (at.y + y < 0 || at.y + y >= _screen.h)
            continue;
        const uint8_t *src = &scene[size_t(sy + y * sh / at.h) * size_t(_screen.w) * 4];
        uint8_t *row = _screen.row(at.y + y);
        for (int x = 0; x < at.w; ++x)
            if (at.x + x >= 0 && at.x + x < _screen.w)
                std::copy_n(src + size_t(sx + x * sw / at.w) * 4, 4, row + (at.x + x) * 4);
    }
}

// What the Tricorder's line says of a world point (objects within reach).
std::string MissionViewer::tricorderReadoutAt(float wx, float wy, float reach) const {
    if (_world)
        for (const Unit &u : _world->units())
            if (visible(u) && std::hypot(u.x - wx, u.y - wy) < reach) {
                const int st = u.slot == _playerSlot ? 1 : _world->stance(_playerSlot, u.slot);
                const CombatType *t = combatType(u.type);
                const char *kind = t && (t->mask & 0x10) ? " DEFENSES" : u.building ? " STRUCTURE" : " UNIT";
                return std::string(st == 1 ? "FRIENDLY" : st == 2 ? "NEUTRAL" : "HOSTILE") + kind;
            }
    const int a = int(wy / MapViewer::kBlockUnits * 8);
    const int b = int(wx / MapViewer::kBlockUnits * 8);
    auto pad = [](int v) {
        std::string s = std::to_string(v);
        return std::string(s.size() < 3 ? 3 - s.size() : 0, '0') + s;
    };
    if (_world && !_world->passableAt(wx, wy))
        return "IMPASSABLE";
    std::string what = "TERRAIN";
    if (_fog && _fog->has(b / 8, a / 8, Fog::kSurveyed, _playerSlot) && _map.depositAmount(b / 8, a / 8) > 0)
        if (const int kind = _map.depositAt(b / 8, a / 8))
            what = upperCase(kind == 5 ? "MAGNESITE ORE" : oreName(kind));
    return what + " AT <" + pad(a) + ":" + pad(b) + ">";
}

// The other races in the mission, one slot each (not the player's).
std::vector<int> MissionViewer::allyRaces() const {
    std::vector<int> out;
    std::set<char> seen;
    if (!_world || !_ai)
        return out;
    for (const Unit &u : _world->units()) {
        const char race = _ai->raceOf(u.slot);
        if (u.slot != _playerSlot && race != '?' && seen.insert(race).second)
            out.push_back(u.slot);
    }
    std::sort(out.begin(), out.end());
    return out;
}

} // namespace reluva::newworlds
