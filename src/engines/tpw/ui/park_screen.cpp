// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The HUD's places and the camera's start are measured on the recording:
// docs/engines/tpw/games/simcoaster/systems/park.md.

#include "engines/tpw/ui/park_screen.h"

#include "common/fs.h"
#include "engines/tpw/formats/sam.h"
#include "engines/tpw/game_files.h"
#include "engines/tpw/park/state_io.h"
#include "engines/tpw/saves.h"
#include "engines/tpw/textures.h"
#include "engines/tpw/ui/opening.h"
#include "engines/tpw/ui/text.h"
#include "engines/tpw/ui/ui_model.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace reluva::tpw {

namespace {

// The kinds of the members of staff given, for "Select An Employee".
std::vector<Park::StaffKind> staffKinds(const Park &park, const std::vector<int> &ids) {
    std::vector<Park::StaffKind> kinds;
    for (const int id : ids) {
        const Park::StaffMember *m = park.staffMember(id);
        kinds.push_back(m ? m->kind : Park::StaffKind::kEngineer);
    }
    return kinds;
}

constexpr int kWidth = kOpeningWidth;
constexpr int kHeight = kOpeningHeight;
constexpr uint32_t kFrameMillis = 40;

// The HUD at 640 × 480: the money at the top left, the date in its box at
// the top right.
// The money right of the thermometer, its first digit at x 108 as the
// recording's.
constexpr int kCashX = 65;
constexpr int kCashY = 5;
constexpr Color kHudText{255, 255, 255};
// The money pale yellow under § 4,000 and orange under § 3,000: the second
// recording's § 4,056 white, § 3,993 pale, § 3,130 pale, § 2,953 orange
// (ch012 16:30 to 19:30, ch011 4:16, 4:47).
// "Challenge Won!" (TAG_SYSTEM).
constexpr uint32_t kChallengeWonTitle = 46;
constexpr int kLowCash = 4000;
constexpr int kVeryLowCash = 3000;
constexpr Color kLowCashText{255, 255, 155};
constexpr Color kVeryLowCashText{255, 198, 0};
// The money's shadow, down and right of it.
constexpr Color kHudShadow{0, 0, 0};
constexpr int kShadow = 2;

// The camera's start: over the entrance, looking into the park from the
// road, as the recording's first view after the briefing; how far it may
// go in and out.
constexpr float kStartYaw = 0;
constexpr float kStartPitch = 0.45f;
constexpr float kGroundPitch = 0.08f; // the camcorder's: a visitor's eye height at the nearest
constexpr float kStartDistance = 200;
constexpr float kStartInside = 10; // units past the entrance it looks at
constexpr float kNearest = 60;
constexpr float kFarthest = 1600;

// How fast the keys move it: units a second at the start's distance,
// radians a second, and a factor a second.
constexpr float kPanPerSecond = 240;
constexpr float kTurnPerSecond = 1.6f;
constexpr float kZoomPerSecond = 2.5f;
constexpr float kWheelZoom = 1.15f;

// The visitors' sprites (esprites.wad), whole and their heads alone, by
// the settings' numbering of people (Park::Visitor::person), as their
// comments describe them: the boy, the girl with pigtails, the girl with
// a cap, the boy with a cap; the fat bloke, the tall woman; the old
// biddy, the old bloke.
constexpr std::array<const char *, Park::kPeople> kPersonSprites{
    "esprites/Generic/Kids/SPR_BD",
    "esprites/Generic/Kids/SPR_GB",
    "esprites/Generic/Kids/SPR_GK",
    "esprites/Generic/Kids/SPR_KB",
    "esprites/Generic/Parents/SPR_FA",
    "esprites/Generic/Parents/SPR_MO",
    nullptr,
    nullptr,
    "esprites/Generic/Grandparents/SPR_GM",
    "esprites/Generic/Grandparents/SPR_GR",
};
constexpr std::array<const char *, Park::kPeople> kPersonHeads{
    "esprites/Generic/Kidsheads/Spr_bd",
    "esprites/Generic/Kidsheads/Spr_gb",
    "esprites/Generic/Kidsheads/SPR_GK",
    "esprites/Generic/Kidsheads/SPR_KB",
    "esprites/Generic/Parentsheads/SPR_FA",
    "esprites/Generic/Parentsheads/SPR_MO",
    nullptr,
    nullptr,
    "esprites/Generic/Grandparentsheads/SPR_GM",
    "esprites/Generic/Grandparentsheads/SPR_GR",
};
// What else the people carry and leave about.
constexpr const char *kLitterSprite = "esprites/Generic/Litter/Spr_li";
constexpr const char *kThoughtSprite = "esprites/Generic/Thoughts/Spr_tb";
constexpr const char *kMoreThoughtSprite = "esprites/Generic/Thoughts/Spr_tc";
constexpr const char *kUmbrellaSprite = "esprites/Generic/Umbrellas/Spr_um";
constexpr const char *kBalloonSprite = "esprites/Generic/Balloons/Spr_bl";
constexpr const char *kParticleSprite = "esprites/Generic/Particles/Spr_pa";
// Each thought's bubble, by Park::Thought: its frame of Spr_tb, or of
// Spr_tc past kThoughtFrames (matched by what they show: the 21 visitors'
// bubbles, blue, for the 21 thoughts of THOUGHTS.str).
constexpr int kThoughtFrames = 16;
constexpr std::array<int, 22> kThoughtBubbles{-1, 8, 9, 10, 14, 11, 12, 15, 0,  1,  2,
                                              3,  7, 4, 6,  5,  13, 16, 17, 18, 19, 20};
// The menus' items acted on, UITEXT's: the Staff and Park menus', and the
// right-click menus' of an attraction, a plant, a member of staff and the
// gates.
constexpr uint32_t kTrainStaffItem = 828;
constexpr uint32_t kListStaffItem = 829;
constexpr uint32_t kLocateStaffItem = 830;
constexpr uint32_t kStaffFinanceItem = 831;
constexpr uint32_t kParkGatesItem = 847;
constexpr uint32_t kAttractionFinanceItem = 836;
constexpr uint32_t kListAttractionsItem = 835;
constexpr uint32_t kListVisitorsItem = 838;
constexpr uint32_t kLocateVisitorsItem = 839;
constexpr uint32_t kVisitorStatisticsItem = 840;
constexpr uint32_t kParkStatisticsItem = 846;
constexpr uint32_t kParkAwardsItem = 850;
constexpr uint32_t kParkMapItem = 852;
constexpr uint32_t kOverviewMapItem = 853;
constexpr uint32_t kVisitorOpinionItem = 854;
constexpr uint32_t kChallengesItem = 849;
constexpr uint32_t kFinancialStatisticsItem = 842;
constexpr uint32_t kLoansItem = 843;
constexpr uint32_t kSharePortfolioItem = 844;
constexpr uint32_t kCallEngineerItem = 524;
constexpr uint32_t kCancelEngineerItem = 525;
constexpr uint32_t kEditLineItem = 526;
constexpr uint32_t kEditTrackItem = 527;
// A ride's "Buy upgrade" window's rows: the upgrade being made ("Cancel
// upgrade to level {3}"), a photo kiosk, its next level ("Upgrade to level
// {3}"), its track's add-ons, in the second recording's order.
constexpr uint32_t kUpgradeLevelItem = 126;
// A ride's photo kiosk's name: "Photo Kiosk - {4}", the ride's.
constexpr uint32_t kPhotoKioskItem = 44;
// UIHELPTEXT's tooltips for what's in the park: an attraction ("{0}\nClick
// to view details\nRight-click for options"), a closed one, a special
// ride not yet activated; a member of staff, a visitor ("... Experience:
// ", "... Happiness: "); the mission's obstacle and another; the gates.
constexpr uint32_t kAttractionTip = 234;
constexpr uint32_t kClosedTip = 355;
constexpr uint32_t kNotActivatedTip = 335;
constexpr uint32_t kStaffTip = 155;
constexpr uint32_t kVisitorTip = 156;
constexpr uint32_t kObstacleTip = 161;
constexpr uint32_t kNotObjectiveTip = 360;
constexpr uint32_t kGatesTip = 364;
// Litter's, a stink bomb's ("Trash: Right-click for options" and the like);
// the billboard's, by the world it goes to, or none open.
// Litter's menu: its title "Trash", "Vomit" or "Stink Bomb", and "Call
// janitor" (UITEXT 519 to 521, 517).
constexpr uint32_t kTrashTitle = 519;
constexpr uint32_t kVomitTitle = 520;
constexpr uint32_t kStinkBombTitle = 521;
constexpr uint32_t kCallJanitorItem = 517;
constexpr uint32_t kStinkBombTip = 158;
constexpr uint32_t kVomitTip = 159;
constexpr uint32_t kTrashTip = 160;
constexpr uint32_t kLandOfInventionTip = 164;
constexpr uint32_t kArabianNightsTip = 165;
constexpr uint32_t kPolarZoneTip = 166;
constexpr uint32_t kNotOpenTip = 145;
// What each way of building says while it's in use: placing ("Rotate
// using < and >, click to build / Hold CTRL ..."), path, a line, a track.
constexpr uint32_t kPlacingTip = 146;
constexpr uint32_t kPathTip = 148;
constexpr uint32_t kLineTip = 150;
constexpr uint32_t kTrackTip = 152;
// The pointer moved further than this, in pixels, starts a tip's wait again.
constexpr int kTipStill = 3;
constexpr uint32_t kDeleteTrackItem = 528;
// "Incomplete Track", "Invalid Track": what laying track comes to, left
// unfinished or stopped (the Coaster Design Kit's titles; guessed).
constexpr uint32_t kIncompleteTrackText = 58;
constexpr uint32_t kCurrentObjectiveText = 492;
constexpr uint32_t kInvalidTrackText = 60;
constexpr uint32_t kOpenItem = 530;
constexpr uint32_t kCloseItem = 531;
constexpr uint32_t kCallGardenerItem = 583;
constexpr uint32_t kCancelGardenerItem = 584;
constexpr uint32_t kEntryPriceItem = 597;
constexpr uint32_t kParkNameItem = 598;
constexpr uint32_t kOpenParkItem = 599;
constexpr uint32_t kCloseParkItem = 600;
constexpr uint32_t kActivityItem = 602;
constexpr uint32_t kSetPatrolItem = 603;
constexpr uint32_t kEditPatrolItem = 604;
constexpr uint32_t kClearPatrolItem = 605;
constexpr uint32_t kTrainItem = 606;
constexpr uint32_t kMoveItem = 607;
constexpr uint32_t kFireItem = 608;
constexpr uint32_t kStaffNameItem = 609;
constexpr uint32_t kFollowItem = 610;
// "Hire another janitor" and the rest, by Park::StaffKind; the items above
// are the janitors', which read the same as the other kinds'.
constexpr std::array<uint32_t, Park::kStaffKinds> kHireAnotherItems{621, 611, 648, 639, 630, 657};
constexpr uint32_t kBuyAnotherItem = 514;
constexpr uint32_t kDeleteItem = 516;
constexpr uint32_t kBuyUpgradeItem = 529;
constexpr uint32_t kCancelUpgradeItem = 127;
constexpr uint32_t kRideItem = 532;
constexpr uint32_t kFinanceSummaryItem = 533;
constexpr uint32_t kEditNameItem = 534;
constexpr uint32_t kOpinionItem = 535;
constexpr uint32_t kKioskOpinionItem = 551;
constexpr uint32_t kKioskOpenItem = 547;
constexpr uint32_t kKioskCloseItem = 548;
constexpr uint32_t kKioskFinanceItem = 549;
constexpr uint32_t kKioskNameItem = 550;
// An info kiosk's: "Select attraction to promote", open, close, name.
constexpr uint32_t kPromoteItem = 567;
constexpr uint32_t kInfoOpenItem = 568;
constexpr uint32_t kInfoCloseItem = 569;
constexpr uint32_t kInfoNameItem = 570;
constexpr uint32_t kViewObjectivesItem = 591;
constexpr uint32_t kProceedItem = 592;
// What a solution refused says (UITEXT): "You need to research a
// solution.", "You currently don't have all the staff of the required
// type or ability", "GOLDEN TICKETS NEEDED:".
constexpr uint32_t kNeedSolutionText = 103;
constexpr uint32_t kNeedStaffText = 92;
constexpr uint32_t kNeedTicketsText = 85;
// Training refused: "not experienced enough", "no training room".
constexpr uint32_t kNotExperiencedText = 232;
constexpr uint32_t kNoTrainingRoomText = 233;
// What an upgrade refused says, by Park::Upgrading: "fully upgraded" (125),
// "hired some engineers and trained them" (11), "You need to research a
// solution" (103, guessed for an upgrade not researched); none for want of
// money.
constexpr uint32_t kFullyUpgradedText = 125;
constexpr uint32_t kNeedEngineersText = 11;
constexpr uint32_t kNeedResearchText = 103;
// A message's time over the park (guessed).
constexpr uint64_t kNoticeMillis = 6000;
constexpr ScreenRect kNoticeBox{120, 40, 400, 44};
// A member of staff is picked within this of their feet, in units.
constexpr float kStaffPickHalfWidth = 1.5f;
constexpr float kStaffPickHeight = 5;
// A visitor in a costume (Park::Visitor::appearance), drawn by the world's.
constexpr int kCostumed = 2;
// A stink bomb's cloud: the particles' white puff growing (animation 3).
constexpr size_t kStinkAnimation = 3;
// The umbrellas' size against their sprite (GenericUmbrellaModifiers.ScalingFactor),
// and how far the stick comes below the height the settings give (guessed).
constexpr float kUmbrellaScale = 1.25f;
constexpr float kUmbrellaBelow = 4.25f;
// A head sprite's tilts: from straight above, by 30 degrees, to from below;
// its 8 headings, the first facing the viewer.
constexpr int kHeadTilts = 7;
constexpr int kHeadHeadings = 8;
// Weather on the screen: so many raindrops, so long, falling so fast and
// slanting so (WeatherEffects.MaxRaindrops in a storm); snowflakes; a
// lightning flash so often, so long (all guessed but the most). Rain alone
// shows none: the second recording's spring of rain falls nowhere on the
// screen, only its icon in the HUD (ch013 64:20 to 70:10).
constexpr int kStormDrops = 600;
constexpr int kDropLength = 18;
constexpr float kDropPixelsPerSecond = 700;
constexpr float kDropSlant = 0.15f;
constexpr int kSnowflakes = 220;
constexpr float kSnowPixelsPerSecond = 60;
constexpr int kFlakeSize = 10;
constexpr uint64_t kLightningEveryMillis = 7000;
constexpr uint64_t kLightningMillis = 250;
constexpr Color kRainColour{170, 190, 230};
constexpr int kRainAlpha = 170;

// The HUD's icon of the weather, `heatwave`'s meshes: a heatwave, rain,
// snow, a storm.
int weatherIcon(Park::Weather weather) {
    switch (weather) {
    case Park::Weather::kHeatwave:
        return 0;
    case Park::Weather::kRain:
        return 1;
    case Park::Weather::kSnow:
        return 2;
    case Park::Weather::kStorm:
        return 3;
    case Park::Weather::kFine:
        break;
    }
    return -1;
}
constexpr size_t kWalkAnimation = 1;
constexpr size_t kStandAnimation = 0;
// A janitor sweeping up: the handyman's fifth animation, a frame this often.
constexpr size_t kSweepAnimation = 4;
constexpr uint64_t kSweepFrameMillis = 200;
constexpr size_t kStrikeAnimation = 5;
// A walking frame each unit walked: a step cycle of 8 units, about one
// and a half of an adult's heights (guessed).
constexpr float kUnitsPerWalkFrame = 1;
// A pixel of a frame, in the world's units: the recording's visitors stand
// about half a path's cell tall, and the settings hold an umbrella over a
// child at 5.7 units (Standard.sam's PersonSpriteUmbrellaModifiers), over
// sprites 50 to 60 pixels tall.
constexpr float kSpritePixelUnits = 0.1f;
constexpr Color kBlockedColour{230, 40, 40}; // a cell the path being laid can't cross
// An attraction's footprint being placed, and path or a line being laid,
// see-through dark blue: the colour that, so blended, gives the second
// recording's (19, 63, 63) over its grass's (12, 78, 21).
constexpr Color kPlacingColour{28, 43, 119};
constexpr int kPlacingAlpha = 110;
// The entrance's and exit's arrows on a footprint being placed: a cell's
// length and half its width, as the second recording's.
constexpr Color kEntranceArrowColour{30, 150, 40};
constexpr Color kExitArrowColour{220, 100, 20};
constexpr float kArrowLength = 0.6f;
constexpr float kArrowWidth = 0.5f;
// What it costs, under the money: the recording's at 2:55, yellow, smaller.
constexpr int kPriceY = 57;
constexpr int kPriceRightIn = 4; // its right edge, left of the money's
constexpr int kPriceDrawn = 48;  // the money font's rows drawn, before halving
constexpr Color kPriceColour{255, 222, 0};
// The golden tickets' count (ch012 6:18): the ticket's 32 × 32, "x 1" right of it.
constexpr ScreenRect kTicketIcon{62, 59, 32, 32};
constexpr int kTicketCountX = 97;
constexpr int kTicketCountY = kPriceY + 3; // its foot a little below the price's
// The queue's models, by the pieces they draw.
const std::array<std::pair<Park::QueueModel, const char *>, 7> kQueueModels{{
    {Park::QueueModel::kStraight, "questra.MD2"},
    {Park::QueueModel::kBend, "quebnd1.MD2"},
    {Park::QueueModel::kBendOther, "quebnd2.MD2"},
    {Park::QueueModel::kJoin, "queend.MD2"},
    {Park::QueueModel::kJoinBendSouth, "quebin1.MD2"},
    {Park::QueueModel::kJoinBendEast, "quebin2.MD2"},
    {Park::QueueModel::kDeadEnd, "quedead.MD2"},
}};
// The eye on a ride sits close to its seat's own parts.
constexpr float kRideNear = 0.5f;
// Getting off a ride: a third of a second of static, a fifth of its dots
// lit (ch006 4:07.7 to 4:08.0).
constexpr uint64_t kStaticMillis = 333;
constexpr uint32_t kStaticLit = 51; // of 256
// A hoarding's panel stands a cell tall on its edge (second recording,
// ch008 0:20-0:30, the log mill's).
constexpr float kPanelHeight = Park::kCellUnits;

// Bumper.WhichTrackType's: a go-kart track, a water track.
constexpr int kKartTrack = 1;
constexpr int kWaterTrack = 2;
// How fast the cars go round, in units a second (guessed).
constexpr float kKartUnitsPerSecond = 30;
constexpr float kBoatUnitsPerSecond = 12;
// How high the cars ride, over the pieces' ground: on the go-kart
// track's floor (gk_trckS's wood02, at 5), a kart's wheels at its own 0;
// in the water track's water (wr_trcks's water01, at 3.5), a ring's
// bottom a little under it.
constexpr float kKartLift = 5;
constexpr float kBoatLift = 2.8f;

constexpr float kRadiansPerDegree = 3.14159265f / 180;
// How far path lies over the ground, in units, and objects' models (their
// bases flat at 0, as the ground) over the path.
constexpr float kPathLift = 0.05f;
constexpr float kObjectLift = 0.1f;
// The world's fixed items lie within so many units of its corner; beyond,
// a model is a scene of its own (the cash machine's lobby, at 8,000).
constexpr float kFixedItemsWithin = 4000;
// The gates' script, by its NAME.
constexpr const char *kGatesScript = "Gates";
// How far the scripts of the objects there from the start are run on at
// once, past their building (guessed: none's building takes so long).
constexpr uint32_t kSettledMillis = 20000;
// How long an attraction without a script keeps a visitor, as the shops'
// scripts do (`WAIT 3000`).
constexpr uint64_t kUnscriptedUseMillis = 3000;
// The helpers riders' heads are put at, numbered from 1 by their seats:
// "Head01" on most rides, "SpriteHead01" on the robot.
constexpr std::string_view kHeadHelper = "head";
constexpr std::string_view kSpritePrefix = "sprite";
// A bouncy ride's bouncers are at its "Sprite 01" helpers, in the order
// they got on, the sprite's middle there: the helpers stand about this
// far over the cushion they bounce on, and its animation moves them.
constexpr float kSpriteMiddle = 2.5f;
constexpr Color kVisitorColour{255, 255, 255}; // a visitor whose sprite isn't read

// A square at a point of the world, `units` across.
void mark(Surface &screen, const soft3d::OrbitCamera &camera, const gfx::Vec3 &at, float units, Color c) {
    const soft3d::ViewVertex v = camera.toView(toViewerWorld(at));
    if (v.z < camera.nearZ)
        return;
    const soft3d::ScreenVertex s = camera.project(v);
    const int size = std::max(1, int(units * camera.focal / v.z / 2));
    fillRect(screen, {int(s.x) - size, int(s.y) - size, 2 * size, 2 * size}, c);
}

// A flat triangle on the screen, filled, clipped.
void fillTriangle(Surface &screen, const std::array<soft3d::ScreenVertex, 3> &p, Color c) {
    const float top = std::min({p[0].y, p[1].y, p[2].y});
    const float bottom = std::max({p[0].y, p[1].y, p[2].y});
    for (int y = std::max(0, int(std::ceil(top))); y < std::min(screen.h, int(std::ceil(bottom))); ++y) {
        float left = 1e9f;
        float right = -1e9f;
        for (size_t i = 0; i < 3; ++i) {
            const auto &a = p[i];
            const auto &b = p[(i + 1) % 3];
            if ((a.y <= float(y) && b.y > float(y)) || (b.y <= float(y) && a.y > float(y))) {
                const float x = a.x + (float(y) - a.y) / (b.y - a.y) * (b.x - a.x);
                left = std::min(left, x);
                right = std::max(right, x);
            }
        }
        for (int x = std::max(0, int(std::ceil(left))); x < std::min(screen.w, int(std::ceil(right))); ++x) {
            uint8_t *q = screen.row(y) + x * 4;
            q[0] = c.r;
            q[1] = c.g;
            q[2] = c.b;
        }
    }
}

void mark(Surface &screen, const soft3d::OrbitCamera &camera, const Park::Cell &cell, Color c) {
    mark(screen, camera, Park::cellCentre(cell), 4, c);
}

WorldView viewOf(const ParkScreen::Camera &camera) {
    WorldView view;
    view.aimed = true;
    view.target = camera.target;
    view.yaw = camera.yaw;
    view.pitch = camera.pitch;
    view.distance = camera.distance;
    view.objects = false;
    return view;
}

// A model laid from a cell's corner, turned about that cell's middle by
// `angle` degrees, posed by an animation at a frame (−1 for none).
// A model's place in the park: laid from its first cell's corner, turned
// about that cell's middle.
gfx::Mat4 placeOf(const Park::Cell &at, int angle) {
    const float half = Park::kCellUnits / 2;
    const float turn = float(angle) * kRadiansPerDegree;
    const float c = std::cos(turn);
    const float s = std::sin(turn);
    // A positive angle turns east (+x) towards south (+z), as the save's
    // path corners do. Column-major: x' = c x − s z, z' = s x + c z, about
    // the cell's middle.
    const float cx = float(at.x) * Park::kCellUnits + half;
    const float cz = float(at.y) * Park::kCellUnits + half;
    return {c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, cx - (c * half - s * half), kObjectLift, cz - (s * half + c * half),
            1};
}

// A piece of fence or track: its model two cells square (or `cells`), its
// middle on the point where the cells' corners meet, turned about it.
// A track piece's own animation, its name's with an m (wr_trcksm.MD2: its
// water flowing), the shortest so named: wr_trckhm, not wr_trckh_am.
int pieceAnimation(const LoadedModel &model) {
    int best = -1;
    for (size_t i = 0; i < model.animationNames.size(); ++i) {
        const std::string name = fs::toLower(model.animationNames[i]);
        if (name.size() > 5 && name.compare(name.size() - 5, 5, "m.md2") == 0 &&
            (best < 0 || name.size() < model.animationNames[size_t(best)].size()))
            best = int(i);
    }
    return best;
}

// Looping at the animations' pace by the park's clock.
float pieceFrame(const LoadedModel &model, int animation, uint64_t millis) {
    if (animation < 0)
        return 0;
    const uint32_t frames = std::max(1u, model.animations[size_t(animation)].frames());
    return std::fmod(float(millis) * Animation::kFramesPerSecond / 1000, float(frames));
}

void drawPiece(soft3d::Rasterizer &rasterizer, const soft3d::OrbitCamera &eye, const LoadedModel &model,
               const Park::Cell &point, int angle, const soft3d::Vec &light, int cells = Park::kTrackBlock,
               uint64_t millis = 0) {
    const float turn = float(angle) * kRadiansPerDegree;
    const float c = std::cos(turn);
    const float s = std::sin(turn);
    const float half = Park::kCellUnits * float(cells) / 2;
    const float px = float(point.x) * Park::kCellUnits;
    const float pz = float(point.y) * Park::kCellUnits;
    const gfx::Mat4 place{
        c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, px - (c * half - s * half), kObjectLift, pz - (s * half + c * half), 1};
    const int animation = pieceAnimation(model);
    const float frame = pieceFrame(model, animation, millis);
    std::vector<gfx::Mat4> transforms = meshTransforms(model, animation, frame);
    for (gfx::Mat4 &m : transforms)
        m = gfx::multiply(place, m);
    const std::vector<std::vector<gfx::Vec3>> positions = meshPositions(model, animation, frame);
    const std::vector<TexCoords> texCoords = meshTexCoords(model, animation, frame);
    drawMeshes(rasterizer, eye, model, true, light, &transforms, &positions, &texCoords);
}

void drawPlaced(soft3d::Rasterizer &rasterizer, const soft3d::OrbitCamera &eye, const LoadedModel &model,
                const Park::Cell &at, int angle, const soft3d::Vec &light, int animation = -1, float frame = 0) {
    const gfx::Mat4 place = placeOf(at, angle);
    std::vector<gfx::Mat4> transforms = meshTransforms(model, animation, frame);
    for (gfx::Mat4 &m : transforms)
        m = gfx::multiply(place, m);
    const std::vector<std::vector<gfx::Vec3>> positions = meshPositions(model, animation, frame);
    const std::vector<TexCoords> texCoords = meshTexCoords(model, animation, frame);
    drawMeshes(rasterizer, eye, model, true, light, &transforms, &positions, &texCoords);
}

// Each frame's dots new, from `seed`.
void drawStatic(Surface &screen, uint32_t seed) {
    uint32_t r = seed * 2654435761U + 1;
    for (int y = 0; y < screen.h; ++y) {
        uint8_t *row = screen.row(y);
        for (int x = 0; x < screen.w; ++x) {
            r = r * 1664525U + 1013904223U;
            const uint8_t v = (r >> 24) < kStaticLit ? 255 : 0;
            row[x * 4] = row[x * 4 + 1] = row[x * 4 + 2] = v;
            row[x * 4 + 3] = 255;
        }
    }
}

// A message over the park, broken to fit its frame.
void drawNotice(Surface &screen, const WindowKit &kit, const std::string &text) {
    kit.frame(screen, kNoticeBox);
    kit.paragraph(screen, kNoticeBox.x + 8, kNoticeBox.y + 8, kNoticeBox.w - 16, text);
}

} // namespace

Error ParkScreen::load(const SearchSet &files, const Park &park) {
    if (Error err = _world.load(files, park.folder()))
        return err;
    _hud = false;
    _furnitureRead = !_furniture.load(files);
    _files = &files;
    // The attractions and their names first: the objects' signs want them.
    _attractions.load(files, park.folder());
    _buyRead = !_buy.load(files);
    _hireRead = !_hire.load(files, park.folder());
    _kitRead = !_kit.load(files);
    _parkMap.load(files, park.folder());
    // Once: the globe's the front end's, the same in every world.
    if (!_overviewRead) {
        _overviewMap.load(files);
        _overviewRead = true;
    }
    // A world without its advisor goes without.
    _advisor = Advisor();
    if (_advisor.load(files, park.folder()))
        _advisor = Advisor();
    _gatesName = park.name();
    loadObjects(files, park);
    _runs.clear();
    _fixedRuns.clear();
    _lettingOff = true;
    _prizes = PrizeShow();
    _awardsJudged = false;
    _awardsDay = -1;
    _newestAward = -1;
    _runIds.clear();
    _ranTo = park.millis();
    _unscripted.clear();
    _prebuilt = park.objects().size();
    // The world's table names its textures: Land of Invention's ns_squ1,
    // Arabian Nights' an_squ1 and so on.
    _pathTextures.clear();
    std::vector<uint8_t> table;
    const std::string world = park.folder().substr(park.folder().rfind('/') + 1);
    _pathsRead = !files.read(park.folder() + "/terrain/" + world + ".tct", table);
    const std::vector<std::string> names = readPathTextures(std::string(table.begin(), table.end()));
    _pathTextures.resize(names.size());
    for (size_t i = 0; i < names.size() && _pathsRead; ++i)
        if (isPathTile(i) &&
            loadPicture(files, park.folder() + "/terrain/pathtex/" + names[i] + ".fsh", _pathTextures[i]))
            _pathsRead = false;
    for (size_t person = 0; person < Park::kPeople; ++person) {
        _personLooks[person].reset();
        _personHeads[person].reset();
        LoadedSprite sprite;
        if (kPersonSprites[person] && !sprite.load(files, kPersonSprites[person]))
            _personLooks[person] = std::move(sprite);
        LoadedSprite head;
        if (kPersonHeads[person] && !head.load(files, kPersonHeads[person]))
            _personHeads[person] = std::move(head);
    }
    for (auto [sprite, name] :
         {std::pair{&_litterSprite, kLitterSprite}, std::pair{&_thoughtSprite, kThoughtSprite},
          std::pair{&_moreThoughtSprite, kMoreThoughtSprite}, std::pair{&_umbrellaSprite, kUmbrellaSprite},
          std::pair{&_balloonSprite, kBalloonSprite}, std::pair{&_particleSprite, kParticleSprite}}) {
        sprite->reset();
        LoadedSprite loaded;
        if (!loaded.load(files, name))
            *sprite = std::move(loaded);
    }
    // The world's costume, whole and its head (esprites/Science/Costumes/SPR_GK).
    _costume.reset();
    _costumeHead.reset();
    for (const std::string &name : files.list()) {
        std::string low = name;
        std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        for (auto [sprite, part] : {std::pair{&_costume, "/costumes/"}, std::pair{&_costumeHead, "/costumeheads/"}}) {
            const std::string prefix = "esprites/" + world + part;
            if (sprite->has_value() || low.compare(0, prefix.size(), prefix) != 0 || low.size() < 4 ||
                low.compare(low.size() - 4, 4, ".esp") != 0)
                continue;
            LoadedSprite loaded;
            if (!loaded.load(files, name.substr(0, name.size() - 4)))
                *sprite = std::move(loaded);
        }
    }
    for (auto [picture, name] :
         {std::pair{&_snow, "generic/weather/snow.tga"}, std::pair{&_lightning, "generic/weather/lightning.tga"}})
        if (loadPicture(files, name, *picture))
            *picture = {};
    // Where each person holds their umbrella (PersonSpriteUmbrellaModifiers[n].Y).
    SamFile general;
    std::vector<uint8_t> settings;
    _umbrellaHeights.fill(5.7f);
    if (!files.read("levels/Standard.sam", settings) && !general.parse(settings))
        for (size_t person = 0; person < Park::kPeople; ++person)
            _umbrellaHeights[person] = float(general.number(
                "PersonSpriteUmbrellaModifiers[" + std::to_string(person) + "].Y", _umbrellaHeights[person]));
    const std::string language = languageOf(files);
    if (language.empty())
        return Error::success();
    const std::string folder = "Language/" + language + "/";
    std::vector<uint8_t> data;
    _hud = !files.read(folder + "MBToUni.dat", data) && !_characters.parse(data) &&
           !readGameFont(files, folder, "CASHMED", _cashFont) && !readGameFont(files, folder, "DATESMALL", _dateFont) &&

           !readStringTable(files, folder, "MONTHS", _characters, _months);
    return Error::success();
}

bool ParkScreen::cellAt(const Camera &camera, int x, int y, Park::Cell &out) const {
    const soft3d::OrbitCamera eye = worldCamera(_world, viewOf(camera), kWidth, kHeight);
    // The world's axes in the viewer's, to meet the ground's plane.
    const soft3d::Vec origin = toViewerWorld({0, 0, 0});
    const soft3d::Vec alongX = toViewerWorld({1, 0, 0}) - origin;
    const soft3d::Vec alongZ = toViewerWorld({0, 0, 1}) - origin;
    const soft3d::Vec upward = toViewerWorld({0, 1, 0}) - origin;
    const soft3d::Vec ray = eye.forward + eye.right * ((float(x) + 0.5f - eye.halfW) / eye.focal) +
                            eye.up * ((eye.halfH - float(y) - 0.5f) / eye.focal);
    const float rise = soft3d::dot(ray, upward);
    if (rise >= 0)
        return false;
    const soft3d::Vec hit = eye.eye + ray * (soft3d::dot(origin - eye.eye, upward) / rise);
    const float wx = soft3d::dot(hit - origin, alongX) / soft3d::dot(alongX, alongX);
    const float wz = soft3d::dot(hit - origin, alongZ) / soft3d::dot(alongZ, alongZ);
    out = {int(std::floor(wx / Park::kCellUnits)), int(std::floor(wz / Park::kCellUnits))};
    return true;
}

// The objects' models, by their numbers: each object's folder of the
// world's (`rides/robot/`) has its settings, `robot.sam`, its number their
// `Info.Id`, and its model, `robot.MD2`. Only those standing in the park
// are read.
void ParkScreen::loadObjects(const SearchSet &files, const Park &park) {
    _objectModels.clear();
    _queueModels.clear();
    std::set<int> wanted;
    for (const Park::PlacedObject &o : park.objects())
        wanted.insert(o.id);
    wanted.insert(park.fixedObjects().begin(), park.fixedObjects().end());
    const std::string prefix = park.folder() + "/";
    for (const std::string &name : files.list()) {
        if (wanted.empty())
            break;
        if (name.size() < prefix.size() + 4 || name.compare(0, prefix.size(), prefix) != 0 ||
            name.compare(name.size() - 4, 4, ".sam") != 0)
            continue;
        // <kind>/<object>/<object>.sam
        const std::string rest = name.substr(prefix.size(), name.size() - prefix.size() - 4);
        const size_t a = rest.find('/');
        const size_t b = a == std::string::npos ? a : rest.find('/', a + 1);
        if (b == std::string::npos || rest.find('/', b + 1) != std::string::npos ||
            rest.compare(a + 1, b - a - 1, rest, b + 1, std::string::npos) != 0)
            continue;
        std::vector<uint8_t> data;
        SamFile settings;
        if (files.read(name, data) || settings.parse(data))
            continue;
        const int id = int(settings.number("Info.Id", -1));
        if (!wanted.count(id))
            continue;
        LoadedModel model;
        const std::string path = name.substr(0, name.size() - 4) + ".MD2";
        if (!model.load(files, path)) {
            letterSign(id, path, model);
            _objectModels.emplace(id, std::move(model));
            _objectPaths[id] = path;
            wanted.erase(id);
        }
    }
    for (const auto &[piece, file] : kQueueModels) {
        LoadedModel model;
        if (!model.load(files, prefix + "queue/" + file))
            _queueModels.emplace(int(piece), std::move(model));
    }
    _closedPanel = {};
    loadPicture(files, prefix + "miscmesh/textures/Closed.fsh", _closedPanel);
}

std::string ParkScreen::parkName(const Park &park) const {
    return park.name().empty() ? _kit.worldName(park.theme()) : park.name();
}

namespace {

// Every world's gates are its features/Gates object.
bool isGates(const std::string &path) {
    static const std::string kGates = "/features/gates/gates.md2";
    if (path.size() < kGates.size())
        return false;
    std::string end = path.substr(path.size() - kGates.size());
    std::transform(end.begin(), end.end(), end.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return end == kGates;
}

} // namespace

void ParkScreen::letterGates(const Park &park) {
    _gatesName = park.name();
    if (!_files)
        return;
    for (const auto &[id, path] : _objectPaths) {
        if (!isGates(path))
            continue;
        LoadedModel model;
        if (model.load(*_files, path))
            return;
        letterSign(id, path, model);
        _objectModels[id] = std::move(model);
        return;
    }
}

// A park's name goes over the gates' two lines as Rename Item splits it.
void ParkScreen::letterSign(int id, const std::string &path, LoadedModel &model) const {
    const Attractions::Attraction *a = _attractions.find(id);
    if (!_files || !a || !_buyRead)
        return;
    std::array<std::string, 2> lines = _buy.names().lines(*a);
    if (!_gatesName.empty() && isGates(path)) {
        lines = RenameWindow::lines(_gatesName);
    }
    _signs.letter(*_files, path, lines, model);
}

// One placed since the park opened is read as it's first wanted.
const LoadedModel *ParkScreen::objectModel(int id) const {
    auto model = _objectModels.find(id);
    if (model == _objectModels.end() && _files && !_missingModels.count(id)) {
        const Attractions::Attraction *a = _attractions.find(id);
        LoadedModel loaded;
        if (a && !a->model.empty() && !loaded.load(*_files, a->model)) {
            letterSign(id, a->model, loaded);
            model = _objectModels.emplace(id, std::move(loaded)).first;
            _objectPaths[id] = a->model;
        } else {
            _missingModels.insert(id);
        }
    }
    return model == _objectModels.end() ? nullptr : &model->second;
}

// The pieces of a go-kart track (gk_trck*) or a water track (wr_trck*),
// beside the ride's own model.
const LoadedModel *ParkScreen::trackModel(int id, Park::TrackModel model) const {
    const auto key = std::make_pair(id, int(model));
    auto found = _trackModels.find(key);
    if (found == _trackModels.end()) {
        const Attractions::Attraction *a = _attractions.find(id);
        std::unique_ptr<LoadedModel> loaded;
        if (a && _files && (a->trackType == kKartTrack || a->trackType == kWaterTrack)) {
            const bool karts = a->trackType == kKartTrack;
            const char *piece = "S";
            switch (model) {
            case Park::TrackModel::kStart:
                piece = karts ? "M" : "S";
                break;
            case Park::TrackModel::kStraight:
                piece = "S";
                break;
            case Park::TrackModel::kBend:
                piece = "B";
                break;
            case Park::TrackModel::kCrossing:
                piece = "X";
                break;
            case Park::TrackModel::kEnd:
                piece = "Q";
                break;
            case Park::TrackModel::kBridge:
                piece = "H";
                break;
            case Park::TrackModel::kRampUp:
                piece = "H_U";
                break;
            case Park::TrackModel::kBridgeMiddle:
                piece = "H_A";
                break;
            case Park::TrackModel::kRampDown:
                piece = "H_D";
                break;
            }
            loaded = std::make_unique<LoadedModel>();
            const std::string folder = a->model.substr(0, a->model.rfind('/') + 1);
            if (loaded->load(*_files, folder + (karts ? "gk_trck" : "wr_trck") + piece + ".MD2"))
                loaded.reset();
        }
        found = _trackModels.emplace(key, std::move(loaded)).first;
    }
    return found->second.get();
}

const LoadedModel *ParkScreen::vehicleModel(int id, size_t vehicle) const {
    const auto key = std::make_pair(id, int(vehicle));
    auto found = _vehicleModels.find(key);
    if (found == _vehicleModels.end()) {
        const Attractions::Attraction *a = _attractions.find(id);
        std::unique_ptr<LoadedModel> loaded;
        if (a && _files && vehicle < a->vehicles.size()) {
            loaded = std::make_unique<LoadedModel>();
            if (loaded->load(*_files, a->model.substr(0, a->model.rfind('/') + 1) + a->vehicles[vehicle]))
                loaded.reset();
        }
        found = _vehicleModels.emplace(key, std::move(loaded)).first;
    }
    return found->second.get();
}

// Each track's pieces; and its cars, one a rider, spaced round a whole
// track's circuit, going at a guessed pace, each facing the way it goes
// (the go-karts' fronts are their models' −z).
void ParkScreen::drawTracks(soft3d::Rasterizer &rasterizer, const soft3d::OrbitCamera &eye, const Park &park,
                            const soft3d::Vec &light) const {
    for (size_t i = 0; i < park.objects().size(); ++i) {
        if (!park.hasTrack(i))
            continue;
        const int id = park.objects()[i].id;
        for (const Park::TrackPiece &piece : park.trackPieces(i))
            if (const LoadedModel *model = trackModel(id, piece.model))
                drawPiece(rasterizer, eye, *model, {piece.at.x + 1, piece.at.y + 1}, piece.angle, light,
                          Park::kTrackBlock, park.millis());
        // Its add-ons, four cells square, their own track through them.
        for (const Park::AddOnPiece &addOn : park.addOnPieces(i))
            if (const LoadedModel *model = objectModel(addOn.id))
                drawPiece(rasterizer, eye, *model, addOn.middle, addOn.angle, light, 2 * Park::kTrackBlock,
                          park.millis());
        const std::vector<gfx::Vec3> circuit = park.trackCircuit(i);
        const int queue = park.queueOf(i);
        if (circuit.size() < 2 || queue < 0)
            continue;
        const auto riders =
            size_t(std::count_if(park.visitorsAbout().begin(), park.visitorsAbout().end(), [&](const Park::Visitor &v) {
                return v.queue == queue && v.doing == Park::Doing::kRiding;
            }));
        std::vector<float> lengths;
        float whole = 0;
        for (size_t k = 0; k < circuit.size(); ++k) {
            const gfx::Vec3 &a = circuit[k];
            const gfx::Vec3 &b = circuit[(k + 1) % circuit.size()];
            lengths.push_back(std::hypot(b[0] - a[0], b[2] - a[2]));
            whole += lengths.back();
        }
        const Attractions::Attraction *a = park.attractions().find(id);
        const bool karts = a && a->trackType == kKartTrack;
        const float pace = karts ? kKartUnitsPerSecond : kBoatUnitsPerSecond;
        for (size_t car = 0; car < riders && whole > 0; ++car) {
            float along = std::fmod(float(park.millis()) / 1000 * pace + float(car) * whole / float(riders), whole);
            size_t k = 0;
            while (k + 1 < lengths.size() && along > lengths[k]) {
                along -= lengths[k];
                ++k;
            }
            const gfx::Vec3 &from = circuit[k];
            const gfx::Vec3 &to = circuit[(k + 1) % circuit.size()];
            const float t = lengths[k] > 0 ? along / lengths[k] : 0;
            const float dx = to[0] - from[0];
            const float dz = to[2] - from[2];
            const LoadedModel *model = vehicleModel(id, car % std::max<size_t>(1, a ? a->vehicles.size() : 1));
            if (!model)
                continue;
            const float turn = std::atan2(dx, -dz);
            const float c = std::cos(turn);
            const float s = std::sin(turn);
            const float lift = (karts ? kKartLift : kBoatLift) + from[1] + (to[1] - from[1]) * t;
            const gfx::Mat4 place{c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, from[0] + dx * t, lift, from[2] + dz * t, 1};
            std::vector<gfx::Mat4> transforms = meshTransforms(*model, -1, 0);
            for (gfx::Mat4 &m : transforms)
                m = gfx::multiply(place, m);
            drawMeshes(rasterizer, eye, *model, true, light, &transforms);
        }
    }
}

// Each object's script, beside its model, run on the stand-in for the park
// without its guests, the park's visitors not riding yet: it builds itself
// (its animation 0), then plays what it plays while it waits. Those there
// as the park opens are run on past their building.
void ParkScreen::advance(Park &park) {
    const uint32_t ms = uint32_t(park.millis() - std::min(park.millis(), _ranTo));
    _ranTo = park.millis();
    _advisor.advance(ms);
    _prizes.advance(ms, _advisor);
    // An award held today that wasn't yesterday flies its rosette; those
    // held as the park's put up are only noted.
    if (int(park.day()) != _awardsDay) {
        _awardsDay = int(park.day());
        const std::array<Park::AwardStanding, Park::kAwardCount> standing = park.awards();
        for (size_t i = 0; i < standing.size(); ++i) {
            if (standing[i].held && !_awardsHeld[i] && _awardsJudged) {
                _prizes.award(i);
                _newestAward = int(i);
            }
            _awardsHeld[i] = standing[i].held;
        }
        _awardsJudged = true;
    }
    for (const auto &[object, queue] : park.takeRemovals())
        removed(object, queue);
    // A saved park's riders: their rides' scripts start afresh, without
    // them, so they're let off.
    if (std::exchange(_lettingOff, false))
        for (const Park::Visitor &v : std::vector<Park::Visitor>(park.visitorsAbout()))
            if (v.doing == Park::Doing::kRiding && v.queue >= 0)
                park.letOff(v.queue, v.id);
    auto runOf = [&](size_t i) {
        std::unique_ptr<RideRun> run;
        const int id = park.objects()[i].id;
        if (objectModel(id) && _files) {
            run = std::make_unique<RideRun>();
            if (run->start(*_files, _objectPaths[id], false))
                run.reset();
            else if (i < _prebuilt)
                run->advance(kSettledMillis);
        }
        return run;
    };
    // An object changed for another (an obstacle cleared) runs the other's script.
    for (size_t i = 0; i < _runs.size() && i < park.objects().size(); ++i)
        if (_runIds[i] != park.objects()[i].id) {
            _runIds[i] = park.objects()[i].id;
            _runs[i] = runOf(i);
        }
    for (size_t i = _runs.size(); i < park.objects().size(); ++i) {
        _runs.push_back(runOf(i));
        _runIds.push_back(park.objects()[i].id);
    }
    // The gates' script opens them on VAR_COMMAND 1 and shuts them on 0:
    // open while the park is, as the park's there from the start.
    auto command = [&](RideRun &run) {
        if (ScriptMachine *machine = run.machine(); machine && machine->name() == kGatesScript) {
            const auto &names = machine->script().variables();
            for (size_t v = 0; v < names.size(); ++v)
                if (names[v] == "VAR_COMMAND")
                    machine->setVariable(v, park.parkOpen() ? 1 : 0);
        }
    };
    for (size_t i = _fixedRuns.size(); i < park.fixedObjects().size(); ++i) {
        std::unique_ptr<RideRun> run;
        const int id = park.fixedObjects()[i];
        if (objectModel(id) && _files) {
            run = std::make_unique<RideRun>();
            if (run->start(*_files, _objectPaths[id], false)) {
                run.reset();
            } else {
                run->advance(1);
                command(*run);
                run->advance(kSettledMillis);
            }
        }
        _fixedRuns.push_back(std::move(run));
    }
    for (const std::unique_ptr<RideRun> &run : _fixedRuns)
        if (run) {
            command(*run);
            run->advance(ms);
        }
    // Each ride's script takes the visitor waiting at its entrance when
    // it will, and lets its riders off.
    for (size_t i = 0; i < _runs.size(); ++i) {
        RideRun *run = _runs[i].get();
        const int queue = park.queueOf(i);
        if (!run) {
            // Without a script: each visitor in turn, a few seconds.
            if (queue < 0)
                continue;
            std::vector<std::pair<int, uint64_t>> &users = _unscripted[queue];
            if (users.empty())
                if (const int waiting = park.waitingAt(queue); waiting && park.board(queue, waiting))
                    users.emplace_back(waiting, park.millis() + kUnscriptedUseMillis);
            while (!users.empty() && users.front().second <= park.millis()) {
                park.letOff(queue, users.front().first);
                users.erase(users.begin());
            }
            continue;
        }
        SimulatedHost *host = run->host();
        if (host)
            host->setTrackValid(!park.hasTrack(i) || park.trackComplete(i));
        if (queue >= 0 && host && !host->hasOffered()) {
            if (const int waiting = park.waitingAt(queue))
                host->offerGuest(waiting);
        }
        // What the park tells the script: broken, or closed, or a special
        // ride activated (its variables by their names).
        if (ScriptMachine *machine = run->machine(); machine && i < park.objects().size()) {
            const Park::PlacedObject &o = park.objects()[i];
            const auto &names = machine->script().variables();
            for (size_t v = 0; v < names.size(); ++v) {
                if (names[v] == "VAR_BREAKSTAT")
                    machine->setVariable(v, o.broken ? 1 : 0);
                if (names[v] == "VAR_RIDECLOSED")
                    machine->setVariable(v, o.open ? 0 : 1);
                // Till then it loops its animation 11, as under its hoarding.
                if (names[v] == "VAR_SPECIAL")
                    machine->setVariable(v, o.active ? 1 : 0);
                if (names[v] == "VAR_BROKEN" && !o.broken)
                    machine->setVariable(v, 0);
                // As its sliders set them, its level's to begin with; without
                // them, the script's host gives its own settings'.
                if (const auto capacity = park.rideSetting(i, Park::RideSetting::kCapacity);
                    capacity && names[v] == "VAR_CAPACITY")
                    machine->setVariable(v, capacity->value);
                if (const auto duration = park.rideSetting(i, Park::RideSetting::kDuration);
                    duration && names[v] == "VAR_DURATION")
                    machine->setVariable(v, duration->value);
            }
        }
        run->advance(ms);
        if (queue < 0 || !host)
            continue;
        for (int id : host->takeBoarded())
            park.board(queue, id);
        for (int id : host->takeLetOff())
            park.letOff(queue, id);
    }
}

void ParkScreen::advanceScripts(Park &park, uint32_t ms) {
    advance(park);
    for (const std::unique_ptr<RideRun> &run : _runs)
        if (run)
            run->advance(ms);
    for (const std::unique_ptr<RideRun> &run : _fixedRuns)
        if (run)
            run->advance(ms);
}

void ParkScreen::drawObjects(soft3d::Rasterizer &rasterizer, const soft3d::OrbitCamera &eye, const Park &park) const {
    const soft3d::Vec light = _world.hasSky ? soft3d::normalize(toViewerWorld(_world.sky.light)) : defaultLight();
    for (size_t i = 0; i < park.objects().size(); ++i) {
        const Park::PlacedObject &o = park.objects()[i];
        const LoadedModel *model = objectModel(o.id);
        if (!model)
            continue;
        ModelView pose;
        if (i < _runs.size() && _runs[i])
            _runs[i]->pose(*model, pose);
        drawPlaced(rasterizer, eye, *model, o.at, o.angle, light, pose.animation, pose.frame);
    }
    // The fixed items, each as its script poses it: in the world's own
    // space, or, given a cell, stood up from there, as a model whose z is
    // up: so the gates fill the entrance's cells, centred on them
    // (inferred). Those far off the map, as the cash machine's lobby, are
    // scenes of their own.
    for (size_t i = 0; i < park.fixedObjects().size(); ++i) {
        const int id = park.fixedObjects()[i];
        const LoadedModel *model = objectModel(id);
        const Attractions::Attraction *a = park.attractions().find(id);
        if (!model || !a || std::sqrt(soft3d::dot(model->centre, model->centre)) > kFixedItemsWithin)
            continue;
        const bool atCell = a->fixedX != 0 || a->fixedY != 0;
        const float x = float(a->fixedX) * Park::kCellUnits;
        const float z = float(a->fixedY) * Park::kCellUnits;
        const gfx::Mat4 place = atCell ? gfx::Mat4{1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0, x, 0, z, 1}
                                       : gfx::Mat4{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        ModelView pose;
        if (i < _fixedRuns.size() && _fixedRuns[i])
            _fixedRuns[i]->pose(*model, pose);
        std::vector<gfx::Mat4> transforms = meshTransforms(*model, pose.animation, pose.frame);
        for (gfx::Mat4 &m : transforms)
            m = gfx::multiply(place, m);
        const std::vector<std::vector<gfx::Vec3>> positions = meshPositions(*model, pose.animation, pose.frame);
        const std::vector<TexCoords> texCoords = meshTexCoords(*model, pose.animation, pose.frame);
        drawMeshes(rasterizer, eye, *model, true, light, &transforms, &positions, &texCoords);
    }
    // The special rides' hoardings: a panel on each edge, its picture on
    // both sides, as the recording's corners show it from in and out.
    const image::Image *closed = _closedPanel.w > 0 ? &_closedPanel : nullptr;
    const auto at = [](const Park::Cell &p, float y) {
        return toViewerWorld({float(p.x) * Park::kCellUnits, kObjectLift + y, float(p.y) * Park::kCellUnits});
    };
    const TriangleStyle twoSided{false, false, false};
    for (size_t i = 0; i < park.objects().size(); ++i)
        for (const auto &[from, to] : park.hoardingEdges(i)) {
            const soft3d::Vec a = at(from, 0);
            const soft3d::Vec b = at(to, 0);
            const soft3d::Vec c = at(to, kPanelHeight);
            const soft3d::Vec d = at(from, kPanelHeight);
            drawTexturedTriangle(rasterizer, eye, {a, b, c}, {{{0, 0}, {1, 0}, {1, 1}}}, closed, light, twoSided);
            drawTexturedTriangle(rasterizer, eye, {a, c, d}, {{{0, 0}, {1, 1}, {0, 1}}}, closed, light, twoSided);
        }
    drawTracks(rasterizer, eye, park, light);
    for (const Park::Queue &queue : park.queues()) {
        if (queue.kiosk)
            continue;
        for (const Park::QueuePiece &q : Park::queuePieces(queue)) {
            const auto model = _queueModels.find(int(q.model));
            if (model != _queueModels.end())
                drawPlaced(rasterizer, eye, model->second, q.at, q.angle, light);
        }
    }
}

// Each cell a quad on the ground, filled over what's drawn, see-through.
void ParkScreen::drawPlacement(Surface &screen, const soft3d::OrbitCamera &eye) const {
    if (!_placement)
        return;
    shadeCells(screen, eye, _placement->cells, _placementFits ? kPlacingColour : kBlockedColour);
    // Its entrance and exit marked by flat arrows on their cells, green
    // pointing in and orange pointing out, along the side open to the
    // path, as the second recording shows them (its generic/dynamic
    // garrow and rarrow models, which Reluva can't read, drawn so).
    const Park::Footprint &f = *_placement;
    auto inside = [&](int x, int y) {
        return std::any_of(f.cells.begin(), f.cells.end(), [&](const Park::Cell &c) { return c.x == x && c.y == y; });
    };
    auto arrow = [&](const Park::Cell &cell, bool in, Color c) {
        constexpr std::array<std::array<int, 2>, 4> kWays{{{0, 1}, {0, -1}, {1, 0}, {-1, 0}}};
        for (const auto &w : kWays) {
            if (inside(cell.x + w[0], cell.y + w[1]))
                continue;
            // Out of the footprint along w; an entrance's points back in.
            const float dx = in ? -float(w[0]) : float(w[0]);
            const float dz = in ? -float(w[1]) : float(w[1]);
            const gfx::Vec3 mid = Park::cellCentre(cell);
            const float tip = Park::kCellUnits * kArrowLength / 2;
            const float wide = Park::kCellUnits * kArrowWidth / 2;
            const std::array<gfx::Vec3, 3> points{{
                {mid[0] + dx * tip, kObjectLift, mid[2] + dz * tip},
                {mid[0] - dx * tip - dz * wide, kObjectLift, mid[2] - dz * tip + dx * wide},
                {mid[0] - dx * tip + dz * wide, kObjectLift, mid[2] - dz * tip - dx * wide},
            }};
            std::array<soft3d::ScreenVertex, 3> on;
            for (size_t i = 0; i < 3; ++i) {
                const soft3d::ViewVertex v = eye.toView(toViewerWorld(points[i]));
                if (v.z < eye.nearZ)
                    return;
                on[i] = eye.project(v);
            }
            fillTriangle(screen, on, c);
            return;
        }
    };
    if (f.hasEntrance)
        arrow(f.entrance, true, kEntranceArrowColour);
    if (f.hasExit)
        arrow(f.exit, false, kExitArrowColour);
}

void ParkScreen::shadeCells(Surface &screen, const soft3d::OrbitCamera &eye, const std::vector<Park::Cell> &cells,
                            Color c) const {
    for (const Park::Cell &cell : cells) {
        std::array<soft3d::ScreenVertex, 4> corner;
        bool seen = true;
        const std::array<std::array<int, 2>, 4> at{{{0, 0}, {1, 0}, {1, 1}, {0, 1}}};
        for (size_t i = 0; i < 4; ++i) {
            const soft3d::ViewVertex v =
                eye.toView(toViewerWorld({float(cell.x + at[i][0]) * Park::kCellUnits, kObjectLift,
                                          float(cell.y + at[i][1]) * Park::kCellUnits}));
            seen = seen && v.z >= eye.nearZ;
            if (seen)
                corner[i] = eye.project(v);
        }
        if (!seen)
            continue;
        float top = corner[0].y;
        float bottom = corner[0].y;
        for (const auto &p : corner) {
            top = std::min(top, p.y);
            bottom = std::max(bottom, p.y);
        }
        for (int y = std::max(0, int(std::ceil(top))); y < std::min(screen.h, int(std::ceil(bottom))); ++y) {
            // The quad's span on this row, between its edges crossing it.
            float left = 1e9f;
            float right = -1e9f;
            for (size_t i = 0; i < 4; ++i) {
                const auto &a = corner[i];
                const auto &b = corner[(i + 1) % 4];
                if ((a.y <= float(y) && b.y > float(y)) || (b.y <= float(y) && a.y > float(y))) {
                    const float x = a.x + (float(y) - a.y) / (b.y - a.y) * (b.x - a.x);
                    left = std::min(left, x);
                    right = std::max(right, x);
                }
            }
            for (int x = std::max(0, int(std::ceil(left))); x < std::min(screen.w, int(std::ceil(right))); ++x) {
                uint8_t *p = screen.row(y) + x * 4;
                p[0] = uint8_t((p[0] * (255 - kPlacingAlpha) + c.r * kPlacingAlpha) / 255);
                p[1] = uint8_t((p[1] * (255 - kPlacingAlpha) + c.g * kPlacingAlpha) / 255);
                p[2] = uint8_t((p[2] * (255 - kPlacingAlpha) + c.b * kPlacingAlpha) / 255);
            }
        }
    }
}

bool ParkScreen::cellOnScreen(const Camera &camera, const Park::Cell &cell, int &x, int &y) const {
    const soft3d::OrbitCamera eye = worldCamera(_world, viewOf(camera), kWidth, kHeight);
    const soft3d::ViewVertex v = eye.toView(toViewerWorld(Park::cellCentre(cell)));
    if (v.z < eye.nearZ)
        return false;
    const soft3d::ScreenVertex s = eye.project(v);
    x = int(s.x);
    y = int(s.y);
    return true;
}

// Path is drawn as the ground's cells are, flat, a little over the ground
// so as not to fight it for the nearer.
void ParkScreen::drawPaths(soft3d::Rasterizer &rasterizer, const soft3d::OrbitCamera &eye, const Park &park) const {
    if (!_pathsRead)
        return;
    const soft3d::Vec light = _world.hasSky ? soft3d::normalize(toViewerWorld(_world.sky.light)) : defaultLight();
    const int w = park.groundWidth();
    const int h = park.groundHeight();
    std::vector<uint8_t> laid(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            laid[size_t(y) * size_t(w) + size_t(x)] = park.pathLaid({x, y});
    auto pathAt = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < w && y < h && laid[size_t(y) * size_t(w) + size_t(x)];
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!pathAt(x, y))
                continue;
            const uint8_t around = park.pathAround({x, y}, [&](const Park::Cell &c) { return pathAt(c.x, c.y); });
            const PathTile tile = pathTileFor(around, uint32_t(x * 73856093) ^ uint32_t(y * 19349663));
            // A corner of the cell, and the texture's point drawn there: the
            // texture laid with its first row to the south, as the game's
            // saves show it, then turned so many quarters clockwise. u along
            // its columns, v up its rows, as the rasterizer has them.
            auto corner = [&](int cx, int cy) {
                float u = float(cx);
                float v = float(cy);
                for (int t = 0; t < tile.turns; ++t) {
                    const float was = u;
                    u = v;
                    v = 1 - was;
                }
                return std::pair{
                    toViewerWorld({float(x + cx) * Park::kCellUnits, kPathLift, float(y + cy) * Park::kCellUnits}),
                    std::array<float, 2>{u, v}};
            };
            const auto [a, ua] = corner(0, 0);
            const auto [b, ub] = corner(1, 0);
            const auto [d, ud] = corner(1, 1);
            const auto [e, ue] = corner(0, 1);
            const image::Image *texture = &_pathTextures[tile.texture];
            drawTexturedTriangle(rasterizer, eye, {a, b, d}, {ua, ub, ud}, texture, light);
            drawTexturedTriangle(rasterizer, eye, {a, d, e}, {ua, ud, ue}, texture, light);
        }
}

ParkScreen::Camera ParkScreen::startCamera(const Park &park) const {
    const auto &entrance = park.fixedItems().entrance;
    const gfx::Vec3 a = Park::cellCentre(entrance[0]);
    const gfx::Vec3 b = Park::cellCentre(entrance[1]);
    return {{(a[0] + b[0]) / 2, 0, (a[2] + b[2]) / 2 + kStartInside}, kStartYaw, kStartPitch, kStartDistance};
}

// How the game's view from a ride is placed isn't worked out: close in
// over its middle, as the camera faced.
ParkScreen::Camera ParkScreen::rideCamera(const Park &park, size_t object, const Camera &from) const {
    if (object >= park.objects().size())
        return from;
    const Park::PlacedObject &o = park.objects()[object];
    const Attractions::Attraction *a = park.attractions().find(o.id);
    const std::vector<Park::Cell> cells = a ? Park::footprint(a->shape, o.at, o.angle).cells : std::vector{o.at};
    gfx::Vec3 middle{};
    for (const Park::Cell &c : cells) {
        const gfx::Vec3 at = Park::cellCentre(c);
        middle[0] += at[0] / float(cells.size());
        middle[2] += at[2] / float(cells.size());
    }
    return {middle, from.yaw, from.pitch, kNearest};
}

std::optional<soft3d::OrbitCamera> ParkScreen::rideEye(const Park &park, size_t object, int w, int h) const {
    if (object >= park.objects().size())
        return std::nullopt;
    const Park::PlacedObject &o = park.objects()[object];
    const LoadedModel *model = objectModel(o.id);
    if (!model)
        return std::nullopt;
    const std::vector<Model::Node> &nodes = model->model.nodes();
    const auto camera =
        std::find_if(nodes.begin(), nodes.end(), [](const Model::Node &n) { return (n.use & Model::kCamera) != 0; });
    if (camera == nodes.end())
        return std::nullopt;
    ModelView pose;
    if (object < _runs.size() && _runs[object])
        _runs[object]->pose(*model, pose);
    const std::vector<gfx::Mat4> posed = nodeTransforms(*model, pose.animation, pose.frame);
    const gfx::Mat4 at = gfx::multiply(placeOf(o.at, o.angle), posed[size_t(camera - nodes.begin())]);
    soft3d::OrbitCamera eye({0, 0, 0}, 0, 0, 1, w, h);
    eye.eye = toViewerWorld(gfx::transformPoint(at, {0, 0, 0}));
    const auto axis = [&](int c) {
        return soft3d::normalize(toViewerWorld({at[size_t(c) * 4], at[size_t(c) * 4 + 1], at[size_t(c) * 4 + 2]}));
    };
    // The node's z looks ahead and its y up: so the simulator's seat
    // faces its screen, and the robot's riders over its arm (inferred).
    eye.forward = axis(2);
    eye.up = axis(1);
    eye.right = soft3d::normalize(soft3d::cross(eye.forward, eye.up));
    eye.up = soft3d::cross(eye.right, eye.forward);
    eye.nearZ = kRideNear;
    return eye;
}

void ParkScreen::drawRide(Surface &screen, soft3d::Rasterizer &rasterizer, const Park &park,
                          const soft3d::OrbitCamera &eye) const {
    fillRect(screen, {0, 0, screen.w, screen.h}, Color{0, 0, 0});
    Camera facing;
    facing.yaw = std::atan2(eye.forward.y, eye.forward.x);
    drawWorld(screen, rasterizer, _world, viewOf(facing), eye);
    drawPaths(rasterizer, eye, park);
    drawObjects(rasterizer, eye, park);
    drawVisitors(screen, rasterizer, eye, park, facing);
    drawWeather(screen, park);
    if (_furnitureRead) {
        ParkHud::View hudView;
        hudView.riding = true;
        _furniture.draw(screen, hudView);
    }
}

std::string ParkScreen::dateText(uint32_t day) const {
    const Park::Date d = Park::dateOf(day);
    const std::string month =
        _months.size() > size_t(d.month) ? _months.text(size_t(d.month)) : std::to_string(d.month + 1);
    char text[48];
    std::snprintf(text, sizeof text, "%d.%s.%02d", d.day, month.c_str(), d.year % 100);
    return text;
}

// Where each object's riders are, the model posed as it plays: in their
// seats as its script shows them (ADDHEAD), at its head helpers; or
// bouncing (BOUNCE), at its sprite helpers.
std::vector<ParkScreen::Rider> ParkScreen::riders(const Park &park) const {
    std::vector<Rider> out;
    for (size_t i = 0; i < _runs.size() && i < park.objects().size(); ++i) {
        const RideRun *run = _runs[i].get();
        if (!run || !run->host() || (run->host()->heads().empty() && run->host()->bouncers().empty()))
            continue;
        const Park::PlacedObject &o = park.objects()[i];
        const LoadedModel *model = objectModel(o.id);
        if (!model)
            continue;
        ModelView pose;
        run->pose(*model, pose);
        const std::vector<gfx::Mat4> nodes = nodeTransforms(*model, pose.animation, pose.frame);
        const std::vector<int> &heads = run->host()->heads();
        const std::vector<int> bouncers = run->host()->bouncers();
        for (size_t n = 0; n < model->model.nodes().size() && n < nodes.size(); ++n) {
            std::string name;
            for (char c : model->model.nodes()[n].name)
                if (c != ' ')
                    name.push_back(char(std::tolower(static_cast<unsigned char>(c))));
            // "SpriteHead07" and "Head07" a seat; "Sprite 07" a bouncer's place.
            std::string rest = name;
            const bool sprite = rest.compare(0, kSpritePrefix.size(), kSpritePrefix.data(), kSpritePrefix.size()) == 0;
            if (sprite)
                rest = rest.substr(kSpritePrefix.size());
            const bool seat = rest.compare(0, kHeadHelper.size(), kHeadHelper.data(), kHeadHelper.size()) == 0;
            if (seat)
                rest = rest.substr(kHeadHelper.size());
            if ((!seat && !sprite) || rest.empty() || rest.find_first_not_of("0123456789") != std::string::npos)
                continue;
            const size_t place = size_t(std::atoi(rest.c_str()));
            const std::vector<int> &who = seat ? heads : bouncers;
            if (place < 1 || place > who.size() || who[place - 1] == 0)
                continue;
            const gfx::Mat4 placed = gfx::multiply(placeOf(o.at, o.angle), nodes[n]);
            const gfx::Vec3 at = gfx::transformPoint(placed, {0, 0, 0});
            // Facing the model's front, as turned with its seat (guessed).
            const gfx::Vec3 ahead = gfx::transformPoint(placed, {0, 0, -1});
            const float fx = ahead[0] - at[0];
            const float fz = ahead[2] - at[2];
            const float length = std::max(1e-6f, std::sqrt(fx * fx + fz * fz));
            out.push_back(
                {who[place - 1], {at[0], seat ? at[1] : at[1] - kSpriteMiddle, at[2]}, seat, fx / length, fz / length});
        }
    }
    return out;
}

void ParkScreen::drawVisitors(Surface &screen, const soft3d::Rasterizer &rasterizer, const soft3d::OrbitCamera &eye,
                              const Park &park, const Camera &camera) const {
    const float yaw = camera.yaw;
    // A frame of a sheet at a point of the world, farthest drawn first.
    struct Seen {
        float depth;
        const SpriteSheet *sheet;
        size_t frame;
        soft3d::ScreenVertex at;
        bool mirror;
        float scale;
    };
    std::vector<Seen> seen;
    auto see = [&](const LoadedSprite &sprite, size_t frame, const gfx::Vec3 &at, bool mirror, float size = 1,
                   float nearer = 0) {
        if (frame >= sprite.sheet.frames().size())
            return;
        const soft3d::ViewVertex view = eye.toView(toViewerWorld(at));
        if (view.z >= eye.nearZ)
            seen.push_back({view.z - nearer, &sprite.sheet, frame, eye.project(view), mirror, size});
    };
    // The way someone faces as the camera sees it: 0 away from it, a quarter turn to its right.
    auto turned = [&](float hx, float hz) {
        const float forward = hx * std::sin(yaw) + hz * std::cos(yaw);
        const float right = hx * std::cos(yaw) - hz * std::sin(yaw);
        return std::atan2(right, forward);
    };

    // What's on the ground, and stink bombs going off.
    if (_litterSprite)
        for (const Park::Litter &l : park.litter())
            see(*_litterSprite, size_t(l.frame), {l.x, 0, l.z}, false, 1, -1);
    if (_particleSprite)
        for (const Park::StinkBomb &b : park.stinkBombs()) {
            const auto &puff = _particleSprite->set.animations()[kStinkAnimation];
            const uint64_t span = std::max<uint64_t>(1, b.until - b.since);
            const int frame = int((park.millis() - b.since) * uint64_t(std::max(1, puff.frames)) / span);
            see(*_particleSprite, size_t(puff.first + std::min(frame, std::max(0, puff.frames - 1))), {b.x, 1, b.z},
                false, 2);
        }

    const std::vector<Rider> seated = riders(park);
    for (const Park::Visitor &v : park.visitorsAbout()) {
        const size_t person = size_t(std::clamp(v.person, 0, int(Park::kPeople) - 1));
        gfx::Vec3 feet{v.x, 0, v.z};
        bool shown = v.doing != Park::Doing::kRiding;
        if (!shown) {
            const auto rider = std::find_if(seated.begin(), seated.end(), [&](const Rider &r) { return r.id == v.id; });
            if (rider != seated.end() && rider->seated) {
                // Seated: their head alone, at the seat, by how the camera
                // looks down on it and the way they face.
                const std::optional<LoadedSprite> &headSprite =
                    v.appearance == kCostumed && _costumeHead ? _costumeHead : _personHeads[person];
                if (headSprite) {
                    const LoadedSprite &head = *headSprite;
                    const float down = std::clamp(camera.pitch, 0.0f, 1.5707964f);
                    const int tilt =
                        std::clamp(kHeadTilts / 2 - int(std::lround(down / 0.5235988f)), 0, kHeadTilts - 1);
                    // Facing the viewer at the first heading, round to the right.
                    const float away = turned(rider->headingX, rider->headingZ);
                    const int step = int(std::lround((3.14159265f - away) / (3.14159265f / 4)));
                    const int heading = ((step % kHeadHeadings) + kHeadHeadings) % kHeadHeadings;
                    see(head, size_t(head.set.animations()[0].first + tilt * kHeadHeadings + heading), rider->at,
                        false);
                }
                continue;
            }
            if (rider != seated.end()) {
                feet = rider->at;
                shown = true;
            } else {
                const Park::Queue &q = park.queues()[size_t(v.queue)];
                const Attractions::Attraction *a =
                    q.object >= 0 ? _attractions.find(park.objects()[size_t(q.object)].id) : nullptr;
                shown = a && a->handlesSprite;
            }
        }
        if (!shown)
            continue;
        const std::optional<LoadedSprite> &looks =
            v.appearance == kCostumed && _costume ? _costume : _personLooks[person];
        if (!looks) {
            mark(screen, eye, {v.x, 1, v.z}, 2, kVisitorColour);
            continue;
        }
        const LoadedSprite &look = *looks;
        const bool walking = v.doing != Park::Doing::kRiding && (v.headingX != 0 || v.headingZ != 0);
        const auto &animation = look.set.animations()[walking ? kWalkAnimation : kStandAnimation];
        const SpritePose pose = spritePose(animation, walking ? turned(v.headingX, v.headingZ) : 3.14159265f,
                                           walking ? uint32_t(v.walked / kUnitsPerWalkFrame) : 0);
        see(look, pose.frame, feet, pose.mirror);
        // What they carry over them, just nearer than they are, and their thought.
        if (v.appearance == 3 && _umbrellaSprite)
            see(*_umbrellaSprite, size_t(v.id) % _umbrellaSprite->sheet.frames().size(),
                {feet[0], feet[1] + _umbrellaHeights[person] - kUmbrellaBelow, feet[2]}, false, kUmbrellaScale, 0.1f);
        if (v.appearance == 1 && _balloonSprite)
            see(*_balloonSprite, size_t(v.id) % _balloonSprite->sheet.frames().size(), feet, false, 1, 0.1f);
        const size_t bubble = size_t(v.thought);
        if (v.thoughtUntil > park.millis() && bubble < kThoughtBubbles.size() && kThoughtBubbles[bubble] >= 0) {
            const int frame = kThoughtBubbles[bubble];
            const std::optional<LoadedSprite> &sheet = frame < kThoughtFrames ? _thoughtSprite : _moreThoughtSprite;
            if (sheet)
                see(*sheet, size_t(frame < kThoughtFrames ? frame : frame - kThoughtFrames), feet, false, 1, 0.2f);
        }
    }
    // The staff, by their kind's sprite: walking, standing, a janitor
    // sweeping (its fifth animation, stooping with pan and brush).
    for (const Park::StaffMember &m : park.staff()) {
        if (m.doing == Park::StaffDoing::kResting || m.doing == Park::StaffDoing::kTraining)
            continue;
        const LoadedSprite *look = _hire.spriteOf(m.kind);
        if (!look) {
            mark(screen, eye, {m.x, 1, m.z}, 2, kVisitorColour);
            continue;
        }
        const bool walking = !m.working && (m.headingX != 0 || m.headingZ != 0);
        // On strike, once there, they hold up a sign: their sixth animation, where they have it.
        const bool picketing =
            m.doing == Park::StaffDoing::kStriking && !walking && look->set.animations()[kStrikeAnimation].frames > 0;
        const size_t slot = picketing   ? kStrikeAnimation
                            : m.working ? kSweepAnimation
                            : walking   ? kWalkAnimation
                                        : kStandAnimation;
        const auto &animation = look->set.animations()[slot];
        const SpritePose pose =
            spritePose(animation, walking || m.working ? turned(m.headingX, m.headingZ) : 3.14159265f,
                       m.working || picketing ? uint32_t(park.millis() / kSweepFrameMillis)
                       : walking              ? uint32_t(m.walked / kUnitsPerWalkFrame)
                                              : 0);
        see(*look, pose.frame, {m.x, 0, m.z}, pose.mirror);
    }
    std::sort(seen.begin(), seen.end(), [](const Seen &a, const Seen &b) { return a.depth > b.depth; });
    for (const Seen &s : seen)
        // Hidden where the models are nearer.
        drawSpriteFrame(screen, *s.sheet, s.frame, s.at.x, s.at.y, s.scale * kSpritePixelUnits * eye.focal / s.depth,
                        s.mirror, rasterizer, s.at.invZ);
    // A hire held, standing, facing the camera, over all else: hanging with
    // their head at the pointer, at the size they'd be on the cell under it.
    if (_held)
        if (const LoadedSprite *look = _hire.spriteOf(_held->kind)) {
            const SpritePose pose = spritePose(look->set.animations()[kStandAnimation], 3.14159265f, 0);
            const soft3d::ViewVertex view =
                eye.toView(toViewerWorld({(float(_held->cell.x) + 0.5f) * Park::kCellUnits, 0,
                                          (float(_held->cell.y) + 0.5f) * Park::kCellUnits}));
            if (view.z >= eye.nearZ && pose.frame < look->sheet.frames().size()) {
                const float scale = kSpritePixelUnits * eye.focal / view.z;
                drawSpriteFrame(screen, look->sheet, pose.frame, float(_held->x),
                                float(_held->y) - float(look->sheet.frames()[pose.frame].top) * scale, scale,
                                pose.mirror);
            }
        }
}

// The weather over the park, on the screen: a storm's rain falling in
// streaks, with lightning now and then; snow drifting down. Each
// drop and flake by its number, so the same at the same time.
void ParkScreen::drawWeather(Surface &screen, const Park &park) const {
    const Park::Weather weather = park.weather();
    const float seconds = float(park.millis() % 1000000) / 1000;
    auto hash = [](uint32_t n) {
        n = (n ^ 61u) ^ (n >> 16);
        n *= 9u;
        n ^= n >> 4;
        n *= 0x27d4eb2du;
        return n ^ (n >> 15);
    };
    auto blend = [&](int x, int y, Color c, int alpha) {
        if (x < 0 || y < 0 || x >= screen.w || y >= screen.h)
            return;
        uint8_t *p = screen.row(y) + size_t(x) * 4;
        p[0] = uint8_t((c.r * alpha + p[0] * (255 - alpha)) / 255);
        p[1] = uint8_t((c.g * alpha + p[1] * (255 - alpha)) / 255);
        p[2] = uint8_t((c.b * alpha + p[2] * (255 - alpha)) / 255);
    };
    if (weather == Park::Weather::kStorm) {
        const int drops = kStormDrops;
        const int fall = screen.h + kDropLength;
        for (int i = 0; i < drops; ++i) {
            const uint32_t h = hash(uint32_t(i));
            const float speed = kDropPixelsPerSecond * (0.8f + float(h % 40) / 100);
            const int y = int(float(h >> 8) + seconds * speed) % fall - kDropLength;
            const int x = int(h % uint32_t(screen.w + screen.h)) - int(float(y) * kDropSlant);
            for (int k = 0; k < kDropLength; ++k)
                blend(x - int(float(k) * kDropSlant), y + k, kRainColour, kRainAlpha * k / kDropLength);
        }
    }
    if (weather == Park::Weather::kStorm && _lightning.w > 0) {
        const uint64_t at = park.millis() % kLightningEveryMillis;
        if (at < kLightningMillis) {
            // The bolt down the screen, at a place of its own each time, the sky lit.
            const int x = int(hash(uint32_t(park.millis() / kLightningEveryMillis)) % uint32_t(screen.w));
            for (int y = 0; y < screen.h; ++y)
                for (int dx = 0; dx < _lightning.w / 2; ++dx) {
                    const uint8_t *t = _lightning.pixel(_lightning.w / 4 + dx,
                                                        std::min(_lightning.h - 1, y * _lightning.h / screen.h));
                    blend(x + dx - _lightning.w / 4, y, Color{t[0], t[1], t[2]}, t[3] * t[0] / 255);
                }
            for (int y = 0; y < screen.h; ++y)
                for (int x2 = 0; x2 < screen.w; ++x2)
                    blend(x2, y, Color{255, 255, 255}, 60);
        }
    }
    if (weather == Park::Weather::kSnow && _snow.w > 0) {
        const int half = _snow.w / 2;
        for (int i = 0; i < kSnowflakes; ++i) {
            const uint32_t h = hash(uint32_t(i) + 7919u);
            const int size = kFlakeSize / 2 + int(h % uint32_t(kFlakeSize));
            const int y =
                int(float(h >> 8) + seconds * kSnowPixelsPerSecond * (0.6f + float(h % 50) / 100)) % (screen.h + size) -
                size;
            const int x = int(h % uint32_t(screen.w)) + int(8 * std::sin(seconds + float(i)));
            // One of the four flakes, scaled to its size.
            const int qx = int(h >> 3 & 1u) * half;
            const int qy = int(h >> 4 & 1u) * half;
            for (int fy = 0; fy < size; ++fy)
                for (int fx = 0; fx < size; ++fx) {
                    const uint8_t *t = _snow.pixel(qx + fx * half / size, qy + fy * half / size);
                    blend(x + fx, y + fy, Color{t[0], t[1], t[2]}, t[3]);
                }
        }
    }
}

// In the money's font at half its size: the recording's is half as wide as
// the same text in it (guessed: no font of the game's is that size).
void ParkScreen::drawHalfCashText(Surface &screen, int left, int top, const std::string &s, Color colour) const {
    const int wide = gameTextWidth(_cashFont, _characters, s);
    Surface text;
    text.create(wide + 2, kPriceDrawn, PixelFormat::kRGBA32);
    drawGameText(text, _cashFont, _characters, 0, 0, s, colour);
    const int full = std::max({int(colour.r), int(colour.g), int(colour.b), 1});
    for (int y = std::max(0, -top); y < kPriceDrawn / 2 && top + y < screen.h; ++y)
        for (int x = 0; x < wide / 2 && left + x < screen.w; ++x) {
            int sum[3] = {0, 0, 0};
            for (int dy = 0; dy < 2; ++dy)
                for (int dx = 0; dx < 2; ++dx) {
                    const uint8_t *q = text.row(2 * y + dy) + (2 * x + dx) * 4;
                    for (int i = 0; i < 3; ++i)
                        sum[i] += q[i];
                }
            // The colour on black: how bright it is, how much it covers.
            const int alpha = std::min(255, std::max({sum[0], sum[1], sum[2]}) / 4 * 255 / full);
            if (alpha == 0 || left + x < 0)
                continue;
            uint8_t *p = screen.row(top + y) + (left + x) * 4;
            const uint8_t c[3] = {colour.r, colour.g, colour.b};
            for (int i = 0; i < 3; ++i)
                p[i] = uint8_t((p[i] * (255 - alpha) + c[i] * alpha) / 255);
        }
}

void ParkScreen::draw(Surface &screen, soft3d::Rasterizer &rasterizer, const Park &park, const Camera &camera) const {
    std::fill(screen.pixels.begin(), screen.pixels.end(), uint8_t(0));
    WorldView view = viewOf(camera);
    drawWorld(screen, rasterizer, _world, view);
    const soft3d::OrbitCamera eye = worldCamera(_world, view, screen.w, screen.h);
    drawPaths(rasterizer, eye, park);
    drawObjects(rasterizer, eye, park);
    drawPlacement(screen, eye);
    // Path or a line being laid: its cells shaded, not drawn as path or
    // queue yet, as the second recording shows them laid.
    std::vector<Park::Cell> laying;
    for (const Park::Cell &c : _preview)
        if (park.ground(c) == Park::Ground::kOutside)
            mark(screen, eye, c, kBlockedColour);
        else
            laying.push_back(c);
    if (_queuePreview)
        for (const Park::Queue &q : park.queues())
            if (q.entrance.x == _queuePreview->entrance.x && q.entrance.y == _queuePreview->entrance.y)
                laying.insert(laying.end(),
                              _queuePreview->cells.begin() +
                                  long(std::min(q.cells.size(), _queuePreview->cells.size())),
                              _queuePreview->cells.end());
    if (_held)
        laying.push_back(_held->cell);
    shadeCells(screen, eye, laying, kPlacingColour);

    drawVisitors(screen, rasterizer, eye, park, camera);
    drawWeather(screen, park);
    if (_furnitureRead) {
        ParkHud::View hudView;
        hudView.mood = park.mood();
        hudView.weather = weatherIcon(park.weather());
        hudView.canZoomIn = camera.distance > kNearest;
        hudView.canZoomOut = camera.distance < kFarthest;
        hudView.unread = int(std::count_if(_inbox.begin(), _inbox.end(),
                                           [](const MessageCenterWindow::Received &m) { return !m.read; }));
        _furniture.draw(screen, hudView);
    }
    if (!_hud)
        return;
    // The money font's "$" is the game's currency sign, drawn like a "§".
    const std::string cash = (park.cash() < 0 ? "-$ " : "$ ") + std::to_string(std::abs(park.cash()));
    drawGameText(screen, _cashFont, _characters, kCashX + kShadow, kCashY + kShadow, cash, kHudShadow);
    const Color cashColour = park.cash() < kVeryLowCash ? kVeryLowCashText
                             : park.cash() < kLowCash   ? kLowCashText
                                                        : kHudText;
    drawGameText(screen, _cashFont, _characters, kCashX, kCashY, cash, cashColour);
    if (_placementPrice >= 0) {
        // The price of what's being placed, under the money, its right
        // edge by the money's.
        const std::string price = "$ " + std::to_string(_placementPrice);
        const int right = kCashX + gameTextWidth(_cashFont, _characters, cash);
        const int wide = gameTextWidth(_cashFont, _characters, price);
        drawHalfCashText(screen, right - kPriceRightIn - wide / 2, kPriceY, price, kPriceColour);
    }
    // The golden tickets held, once there's one: the ticket and "x 1" under
    // the money, as the second recording's (ch012 6:18), the count as small
    // as the price beside it (inferred).
    if (park.goldenTickets() > 0) {
        _kit.piece(screen, "gtick", 0, kTicketIcon);
        drawHalfCashText(screen, kTicketCountX, kTicketCountY, "x " + std::to_string(park.goldenTickets()), kHudText);
    }
    const ScreenRect field = ParkHud::dateField();
    if (!_furnitureRead)
        fillRect(screen, field, Color{0, 0, 0});
    const std::string date = dateText(park.day());
    const int w = gameTextWidth(_dateFont, _characters, date);
    drawGameText(screen, _dateFont, _characters, field.x + (field.w - w) / 2, field.y + 3, date, kHudText);
    _advisor.draw(screen);
    _prizes.draw(screen, _advisor);
    if (_buyRead)
        _buy.draw(screen);
    if (_hireRead)
        _hire.draw(screen);
    if (_kitRead) {
        _kit.clearTips();
        _attractionWindow.draw(screen, _kit, park);
        if (_kioskWindow.isOpen()) {
            const int promoted = park.objects()[_kioskWindow.object()].promoted;
            _kioskWindow.draw(screen, _kit, park, promoted >= 0 ? nameOf(park, size_t(promoted)) : std::string());
        }
        _promoteWindow.draw(screen, _kit);
        _gateWindow.draw(screen, _kit, park);
        _staffList.draw(screen, _kit, park, _hire);
        _trainingWindow.draw(screen, _kit, park, _hire);
        _staffFinance.draw(screen, _kit);
        _staffWindow.draw(screen, _kit, park, _hire);
        _abilityWindow.draw(screen, _kit);
        _employeeWindow.draw(screen, _kit, park, _hire);
        _researchLab.draw(screen, _kit, park, _hire, _buy.names());
        _projectWindow.draw(screen, _kit, park, _buy.names());
        _assignWindow.draw(screen, _kit, park, _hire, _buy.names());
        _financeSummary.draw(screen, _kit, park);
        _opinionSummary.draw(screen, _kit, park);
        _renameWindow.draw(screen, _kit);
        _financeStats.draw(screen, _kit, park);
        _loansWindow.draw(screen, _kit, park);
        _portfolio.draw(screen, _kit, park);
        _attractionFinance.draw(screen, _kit, park);
        _visitorStats.draw(screen, _kit, park);
        _visitorList.draw(screen, _kit, park);
        _visitorWindow.draw(screen, _kit, park);
        _attractionList.draw(screen, _kit, park, _buy.names());
        _parkStats.draw(screen, _kit, park);
        _awards.draw(screen, _kit, _awardsHeld);
        _activateRide.draw(screen, _kit, park, _hire);
        _parkMap.draw(screen, _kit, park);
        _overviewMap.draw(screen, _kit);
        _saveLoad.draw(screen, _kit);
        _optionsWindow.draw(screen, _kit);
        _messageCenter.draw(screen, _kit, _inbox, _playerName, [&](uint32_t day) { return dateText(day); });
        _messageWindow.draw(screen, _kit);
        _wageDemand.draw(screen, _kit, park, _hire);
        _buyUpgrade.draw(screen, _kit);
        _tipWindow.draw(screen, _kit);
        _popup.draw(screen, _kit);
        if (_notice && park.millis() < _noticeUntil)
            drawNotice(screen, _kit, _kit.ui(_notice));
        _gameMenu.draw(screen, _kit);
    }
    if (_furnitureRead)
        _furniture.tooltip().draw(screen, _tipX, _tipY, _tip,
                                  uint32_t(std::min<uint64_t>(_tipNow - _tipSince, UINT32_MAX)));
}

void ParkScreen::setTip(std::string text, int x, int y, uint64_t now) {
    if (text != _tip || std::abs(x - _tipX) + std::abs(y - _tipY) > kTipStill) {
        _tip = std::move(text);
        _tipSince = now;
    }
    _tipX = x;
    _tipY = y;
    _tipNow = now;
}

// "{0}: Click to view details ... Experience: " and the like, the
// measures after them as Reluva has them: staff's experience out of 100,
// a visitor's happiness in percent.
std::string ParkScreen::tipAt(const Park &park, const Camera &camera, int x, int y) const {
    if (!_furnitureRead)
        return {};
    const Tooltip &tip = _furniture.tooltip();
    if (onBillboard(camera, x, y)) {
        const int world = billboardWorld(park);
        return tip.help(world == 1   ? kLandOfInventionTip
                        : world == 0 ? kArabianNightsTip
                        : world == 2 ? kPolarZoneTip
                                     : kNotOpenTip);
    }
    if (const int id = staffAt(park, camera, x, y))
        if (const Park::StaffMember *m = park.staffMember(id))
            return tip.help(kStaffTip, {{0, _hire.nameOf(*m)}}) +
                   std::to_string(m->experience * 100 / Park::kMostExperience);
    if (const int id = visitorAt(park, camera, x, y))
        for (const Park::Visitor &v : park.visitorsAbout())
            if (v.id == id)
                return tip.help(kVisitorTip, {{1, std::to_string(v.id)}}) + std::to_string(int(v.happiness)) + "%";
    Park::Cell under;
    if (!cellAt(camera, x, y, under))
        return {};
    const auto in = [&](float wx, float wz) {
        return int(std::floor(wx / Park::kCellUnits)) == under.x && int(std::floor(wz / Park::kCellUnits)) == under.y;
    };
    for (const Park::StinkBomb &b : park.stinkBombs())
        if (in(b.x, b.z))
            return tip.help(kStinkBombTip);
    for (const Park::Litter &l : park.litter())
        if (in(l.x, l.z))
            return tip.help(l.vomit ? kVomitTip : kTrashTip);
    if (const int object = objectAt(park, under); object >= 0) {
        const Park::PlacedObject &o = park.objects()[size_t(object)];
        const Attractions::Attraction *a = park.attractions().find(o.id);
        const std::string name = nameOf(park, size_t(object));
        if (a && a->obstacle)
            return tip.help(o.id == park.mission().obstacle ? kObstacleTip : kNotObjectiveTip);
        if (park.awaitsActivation(size_t(object)))
            return tip.help(kNotActivatedTip, {{0, name}});
        if (!o.open)
            return tip.help(kClosedTip, {{0, name}});
        return tip.help(kAttractionTip, {{0, name}});
    }
    const auto &gates = park.fixedItems().entrance;
    if (std::find(gates.begin(), gates.end(), under) != gates.end())
        return tip.help(kGatesTip);
    return {};
}

// The billboard's box, its corners as the screen has them.
bool ParkScreen::onBillboard(const Camera &camera, int x, int y) const {
    if (!_world.billboard)
        return false;
    const soft3d::OrbitCamera eye = worldCamera(_world, viewOf(camera), kWidth, kHeight);
    const std::array<float, 6> &box = *_world.billboard;
    float left = 1e9f;
    float top = 1e9f;
    float right = -1e9f;
    float bottom = -1e9f;
    for (int corner = 0; corner < 8; ++corner) {
        const soft3d::ViewVertex v =
            eye.toView(toViewerWorld({box[corner & 1 ? 3 : 0], box[corner & 2 ? 4 : 1], box[corner & 4 ? 5 : 2]}));
        if (v.z < eye.nearZ)
            return false;
        const soft3d::ScreenVertex p = eye.project(v);
        left = std::min(left, p.x);
        right = std::max(right, p.x);
        top = std::min(top, p.y);
        bottom = std::max(bottom, p.y);
    }
    return float(x) >= left && float(x) <= right && float(y) >= top && float(y) <= bottom;
}

// A photo kiosk's window is titled for its ride: "Photo Kiosk - {4}" (UITEXT 44).
void ParkScreen::openAttraction(const Park &park, size_t object) {
    const Attractions::Attraction *a = park.attractions().find(park.objects()[object].id);
    if (a && a->infoDesk)
        _kioskWindow.open(park, object, windowTitle(park, object), modelOf(park, object));
    else
        _attractionWindow.open(park, object, windowTitle(park, object), modelOf(park, object));
}

// The arrows go round the park's others of the same kind that are used
// (those with a line, or info kiosks), as the game's do (guessed).
void ParkScreen::stepAttraction(const Park &park, size_t from, int step) {
    const size_t count = park.objects().size();
    if (from >= count)
        return;
    const Attractions::Attraction *a = park.attractions().find(park.objects()[from].id);
    if (!a)
        return;
    const auto n = std::ptrdiff_t(count);
    for (std::ptrdiff_t k = 1; k < n; ++k) {
        const auto i = size_t(((std::ptrdiff_t(from) + step * k) % n + n) % n);
        const Attractions::Attraction *b = park.attractions().find(park.objects()[i].id);
        if (b && b->kind == a->kind && b->infoDesk == a->infoDesk && b->photo == a->photo &&
            (b->infoDesk || park.queueOf(i) >= 0)) {
            openAttraction(park, i);
            return;
        }
    }
}

// An object's menu, in the game's order (the second recording's ride
// menus, ch011 24:59, ch013 1:07 and 1:10): of a pair, as calling and
// cancelling an engineer, both, the one that doesn't apply greyed;
// what has nothing to it, greyed. From its window's notes button, without
// opening and closing, which its door does, and Edit name. A shop's,
// kiosk's and plant's follow the ride's (guessed).
std::vector<ParkScreen::MenuItem> ParkScreen::objectMenu(const Park &park, size_t object, bool fromWindow) const {
    std::vector<MenuItem> items;
    if (object >= park.objects().size())
        return items;
    const Park::PlacedObject &o = park.objects()[object];
    const Attractions::Attraction *a = park.attractions().find(o.id);
    // An obstacle: the objectives, and, if it's the mission's, its solution.
    if (a && a->obstacle) {
        items.push_back({kViewObjectivesItem});
        if (o.id == park.mission().obstacle && park.mission().needsSolution())
            items.push_back({kProceedItem});
        return items;
    }
    const bool another = a && a->price > 0 && a->available;
    if (a && a->requiresWatering) {
        items.push_back({kCallGardenerItem, o.gardener != 0});
        items.push_back({kCancelGardenerItem, o.gardener == 0});
    }
    const int queue = park.queueOf(object);
    const bool ride = queue >= 0 && !park.queues()[size_t(queue)].kiosk;
    const auto openClose = [&](uint32_t open, uint32_t close) {
        if (!fromWindow)
            items.push_back({o.open ? close : open});
    };
    const auto name = [&](uint32_t item) {
        if (!fromWindow)
            items.push_back({item});
    };
    if (ride) {
        bool photoKiosk = false;
        for (const Attractions::Attraction &each : park.attractions().all())
            photoKiosk = photoKiosk || (each.photo && each.price > 0);
        items.push_back({kCallEngineerItem, o.engineer != 0});
        items.push_back({kCancelEngineerItem, o.engineer == 0});
        items.push_back({kEditLineItem});
        if (park.hasTrack(object)) {
            items.push_back({kEditTrackItem});
            items.push_back({kDeleteTrackItem, o.track.empty()});
        }
        items.push_back({kBuyUpgradeItem, !park.levelOf(object, o.level + 1) && o.upgrading <= 0 && !photoKiosk &&
                                              park.addOnsFor(object).empty()});
        openClose(kOpenItem, kCloseItem);
        items.push_back({kDeleteItem});
        items.push_back({kRideItem});
        items.push_back({kFinanceSummaryItem});
        name(kEditNameItem);
        if (another)
            items.push_back({kBuyAnotherItem});
        items.push_back({kOpinionItem});
        return items;
    }
    if (queue >= 0 && a && a->infoDesk) {
        items.push_back({kPromoteItem});
        openClose(kInfoOpenItem, kInfoCloseItem);
        items.push_back({kDeleteItem});
        name(kInfoNameItem);
    } else if (queue >= 0) {
        openClose(kKioskOpenItem, kKioskCloseItem);
        items.push_back({kDeleteItem});
        items.push_back({kKioskFinanceItem});
        name(kKioskNameItem);
        if (another)
            items.push_back({kBuyAnotherItem});
        items.push_back({kKioskOpinionItem});
        return items;
    } else {
        items.push_back({kDeleteItem});
    }
    if (another)
        items.push_back({kBuyAnotherItem});
    return items;
}

bool ParkScreen::openObjectMenu(const Park &park, size_t object, int x, int y, bool fromWindow) {
    const std::vector<MenuItem> menu = objectMenu(park, object, fromWindow);
    if (menu.empty())
        return false;
    std::vector<uint32_t> items;
    for (const MenuItem &m : menu)
        items.push_back(m.item);
    const Attractions::Attraction *a = park.attractions().find(park.objects()[object].id);
    _popup.open(nameOf(park, object), items, x, y,
                {{25, std::to_string(a ? a->price : 0)}, {27, std::to_string(park.scrapValue(object))}});
    for (size_t i = 0; i < menu.size(); ++i)
        if (menu[i].greyed)
            _popup.setGreyed(i);
    return true;
}

void ParkScreen::openPromote(const Park &park, size_t kiosk) {
    std::vector<PromoteWindow::Entry> entries;
    for (size_t i = 0; i < park.objects().size(); ++i)
        if (park.promotable(i))
            entries.push_back({i, nameOf(park, i)});
    _promoteWindow.open(park, std::move(entries), park.objects()[kiosk].promoted);
}

std::string ParkScreen::windowTitle(const Park &park, size_t object) const {
    if (const int ride = park.photoRideOf(object); ride >= 0)
        return _kit.ui(kPhotoKioskItem, {{4, nameOf(park, size_t(ride))}});
    return nameOf(park, object);
}

int ParkScreen::billboardWorld(const Park &park) const {
    const std::vector<OverviewMapWindow::World> all = worlds(park);
    size_t here = 0;
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].theme == park.theme())
            here = i;
    for (size_t step = 1; step < all.size(); ++step)
        if (const OverviewMapWindow::World &w = all[(here + step) % all.size()]; w.open)
            return w.theme;
    return -1;
}

// "Current Objective : {24}, {5}": the next mission's name and world;
// with none left, the last.
void ParkScreen::openOverviewMap(const Park &park) {
    const std::vector<Park::Mission> &missions = park.missions();
    std::string objective;
    if (!missions.empty()) {
        const size_t next = size_t(std::clamp(park.progress(), 0, int(missions.size()) - 1));
        objective = _kit.ui(kCurrentObjectiveText,
                            {{24, _kit.operation(int(next))}, {5, _kit.worldName(missions[next].theme)}});
    }
    _overviewMap.open(worlds(park), park.theme(), objective);
}

std::vector<OverviewMapWindow::World> ParkScreen::worlds(const Park &park) const {
    // Land of Invention, Polar Zone, Arabian Nights, as the globe has them.
    constexpr std::array<int, 3> kGlobeOrder{1, 2, 0};
    std::vector<OverviewMapWindow::World> out;
    const std::vector<int> &opened = park.themesOpened();
    for (const int theme : kGlobeOrder)
        out.push_back({theme,
                       theme == park.theme() || _worldOpen[size_t(theme)] ||
                           std::find(opened.begin(), opened.end(), theme) != opened.end(),
                       park.challengesWonIn(theme), _worldChallenges[size_t(theme)]});
    return out;
}

void ParkScreen::drawScene(Surface &screen, soft3d::Rasterizer &rasterizer, const Park &park,
                           const soft3d::OrbitCamera &eye, float yaw) const {
    fillRect(screen, {0, 0, screen.w, screen.h}, Color{0, 0, 0});
    Camera facing;
    facing.yaw = yaw;
    WorldView view = viewOf(facing);
    // The recording's fly-in has no sky: black behind the world.
    view.skyShown = false;
    drawWorld(screen, rasterizer, _world, view, eye);
    drawPaths(rasterizer, eye, park);
    drawObjects(rasterizer, eye, park);
    drawVisitors(screen, rasterizer, eye, park, facing);
    drawWeather(screen, park);
}

namespace {

// The screen's state's own version.
constexpr uint32_t kScreenStateVersion = 3;

template<class A>
void ioReceived(A &a, MessageCenterWindow::Received &r) {
    stateio::io(a, r.message);
    stateio::io(a, r.day);
    stateio::io(a, r.read);
}

template<class A>
void ioScreen(A &a, std::vector<MessageCenterWindow::Received> &inbox, std::vector<int> &cued) {
    const size_t n = a.count(inbox.size());
    if constexpr (A::kReading)
        inbox.assign(n, {});
    for (MessageCenterWindow::Received &r : inbox)
        ioReceived(a, r);
    stateio::io(a, cued);
}

} // namespace

namespace {

// A player's saves for the window's rows, and their files.
std::vector<SaveLoadWindow::Row> saveRows(const std::filesystem::path &folder, const std::string &player,
                                          std::vector<std::filesystem::path> &files) {
    files.clear();
    std::vector<SaveLoadWindow::Row> rows;
    if (!folder.empty())
        for (const SaveSlot &slot : listSaves(folder, player)) {
            files.push_back(slot.file);
            rows.push_back({slot.name, writtenAt(slot.file)});
        }
    return rows;
}

} // namespace

void ParkScreen::openSaveLoad(SaveLoadWindow::Mode mode) {
    _saveLoad.open(mode, saveRows(_savesFolder, _saver, _slotFiles));
}

void ParkScreen::setOptions(const GameOptions &options, std::filesystem::path saveFolder, audio::Mixer *mixer) {
    _optionsFolder = std::move(saveFolder);
    _mixer = mixer;
    _options = options;
    applyOptions(_options, _mixer);
    _advisor.setEnabled(_options.advisor);
}

void ParkScreen::closeTip() {
    _tipWindow.close();
    if (_tipWindow.disabled() && _options.tipOfTheDay) {
        GameOptions options = _options;
        options.tipOfTheDay = false;
        changeOptions(options);
    }
}

void ParkScreen::changeOptions(const GameOptions &options) {
    _options = options;
    applyOptions(_options, _mixer);
    _advisor.setEnabled(_options.advisor);
    (void)writeOptions(_optionsFolder, _options);
}

void ParkScreen::chooseAbility(Park &park, int staff) {
    const Park::StaffMember *m = park.staffMember(staff);
    if (!m)
        return;
    switch (park.trainingCheck(staff)) {
    case Park::Training::kSent: {
        // Scientists and entertainers learn none.
        const bool learns = m->kind != Park::StaffKind::kScientist && m->kind != Park::StaffKind::kEntertainer;
        _abilityWindow.open(staff, m->kind, m->ability, learns ? park.learnable(m->kind) : std::vector<int>{});
        break;
    }
    case Park::Training::kTooInexperienced:
        notify(park, kNotExperiencedText);
        break;
    case Park::Training::kNoRoom:
        notify(park, kNoTrainingRoomText);
        break;
    case Park::Training::kNotNow:
        break;
    }
}

void ParkScreen::deleteChosen() {
    const int row = _saveLoad.takeDelete();
    if (row < 0 || size_t(row) >= _slotFiles.size())
        return;
    (void)deleteSave(_slotFiles[size_t(row)]);
    _saveLoad.setRows(saveRows(_savesFolder, _saver, _slotFiles));
}

Error ParkScreen::saveChosen(const Park &park) {
    if (_savesFolder.empty())
        return Error::fail("no folder to save in");
    const int chosen = _saveLoad.chosen();
    return saveAs(park, chosen >= 0 ? listSaves(_savesFolder, _saver)[size_t(chosen)].name : _saveLoad.typed(),
                  chosen >= 0 ? _slotFiles[size_t(chosen)] : newSaveFile(_savesFolder));
}

Error ParkScreen::saveForNewPlayer(const Park &park) {
    _newPlayer = true;
    if (_savesFolder.empty())
        return Error::fail("no folder to save in");
    const std::string name = _kit.worldName(park.theme()) + " " + dateText(park.day());
    std::filesystem::path file = newSaveFile(_savesFolder);
    for (const SaveSlot &slot : listSaves(_savesFolder, _saver))
        if (slot.name == name)
            file = slot.file;
    return saveAs(park, name, file);
}

Error ParkScreen::saveAs(const Park &park, const std::string &name, const std::filesystem::path &file) const {
    SavedGame save;
    save.name = name;
    save.player = _saver;
    save.world = park.folder();
    save.mission = park.progress();
    save.day = park.day();
    save.park = park.saveState();
    save.screen = saveState();
    return writeSave(file, save);
}

std::vector<uint8_t> ParkScreen::saveState() const {
    std::vector<uint8_t> out;
    stateio::Writer w(out);
    uint32_t version = kScreenStateVersion;
    stateio::io(w, version);
    std::vector<MessageCenterWindow::Received> inbox = _inbox;
    std::vector<int> cued;
    for (const Advisor::Cue c : _advisor.cued())
        cued.push_back(int(c));
    ioScreen(w, inbox, cued);
    return out;
}

Error ParkScreen::restoreState(const std::vector<uint8_t> &data) {
    stateio::Reader r(data.data(), data.size());
    uint32_t version = 0;
    stateio::io(r, version);
    std::vector<MessageCenterWindow::Received> inbox;
    std::vector<int> cued;
    if (r.ok() && version == kScreenStateVersion)
        ioScreen(r, inbox, cued);
    if (!r.ok() || version != kScreenStateVersion || !r.atEnd())
        return Error::fail("a saved screen of another version, or cut short");
    _inbox = std::move(inbox);
    // The awards the saved park holds aren't news.
    _awardsJudged = false;
    _awardsDay = -1;
    std::set<Advisor::Cue> cues;
    for (const int c : cued)
        cues.insert(Advisor::Cue(c));
    _advisor.setCued(std::move(cues));
    return Error::success();
}

bool ParkScreen::windowOpen() const {
    return _popup.isOpen() || _attractionWindow.isOpen() || _kioskWindow.isOpen() || _promoteWindow.isOpen() ||
           _gateWindow.isOpen() || _staffWindow.isOpen() || _abilityWindow.isOpen() || _employeeWindow.isOpen() ||
           _staffList.isOpen() || _trainingWindow.isOpen() || _staffFinance.isOpen() || _wageDemand.isOpen() ||
           _researchLab.isOpen() || _projectWindow.isOpen() || _assignWindow.isOpen() || _financeSummary.isOpen() ||
           _opinionSummary.isOpen() || _renameWindow.isOpen() || _financeStats.isOpen() || _loansWindow.isOpen() ||
           _portfolio.isOpen() || _attractionFinance.isOpen() || _messageWindow.isOpen() || _visitorStats.isOpen() ||
           _visitorWindow.isOpen() || _visitorList.isOpen() || _attractionList.isOpen() || _parkStats.isOpen() ||
           _awards.isOpen() || _messageCenter.isOpen() || _gameMenu.isOpen() || _parkMap.isOpen() ||
           _overviewMap.isOpen() || _activateRide.isOpen() || _saveLoad.isOpen() || _optionsWindow.isOpen() ||
           _buyUpgrade.isOpen() || _tipWindow.isOpen();
}

// Every message goes to the Message Center, unread; the president's
// letters on an objective done, a promotion and the game's end show
// over the park too (guessed: the recording's Message Center has an
// "Objective Complete!" in it).
void ParkScreen::takeMessages(Park &park) {
    constexpr std::array<uint32_t, 4> kShown{168, 163, 165, 169};
    for (Park::Message &m : park.takeMessages()) {
        const bool shown = std::find(kShown.begin(), kShown.end(), m.title) != kShown.end();
        if (m.title == kShown[0] && m.text == 0)
            _advisor.cue(Advisor::Cue::kMissionDone);
        else if (m.title == kShown[0])
            _advisor.say(Advisor::missionDoneLine(int(m.text)));
        // Every challenge won pays at least a golden ticket ("This has a
        // minimum value of 1").
        if (m.challenge && m.title == kChallengeWonTitle)
            _prizes.ticket();
        if (const Park::StaffMember *s = park.staffMember(m.staff))
            m.values[8] = _hire.nameOf(*s);
        _inbox.push_back({m, park.day(), shown});
        if (shown)
            _messages.push_back(std::move(m));
    }
    if (!_messageWindow.isOpen() && !_messages.empty()) {
        _messageWindow.open(std::move(_messages.front()));
        _messages.pop_front();
    }
}

void ParkScreen::notify(const Park &park, uint32_t text) {
    _notice = text;
    _noticeUntil = park.millis() + kNoticeMillis;
}

// The scripts and the unscripted rides' users go by the objects' and queues' places.
void ParkScreen::removed(size_t object, int queue) {
    if (object < _runs.size()) {
        _runs.erase(_runs.begin() + long(object));
        _runIds.erase(_runIds.begin() + long(object));
    }
    if (object < _prebuilt)
        --_prebuilt;
    if (queue < 0)
        return;
    std::map<int, std::vector<std::pair<int, uint64_t>>> users;
    for (auto &[q, on] : _unscripted)
        if (q != queue)
            users.emplace(q > queue ? q - 1 : q, std::move(on));
    _unscripted = std::move(users);
}

int ParkScreen::objectAt(const Park &park, const Park::Cell &cell) const {
    for (size_t i = 0; i < park.objects().size(); ++i) {
        const Park::PlacedObject &o = park.objects()[i];
        const Attractions::Attraction *a = park.attractions().find(o.id);
        const std::vector<Park::Cell> cells =
            a ? Park::footprint(a->shape, o.at, o.angle).cells : std::vector<Park::Cell>{o.at};
        if (std::find(cells.begin(), cells.end(), cell) != cells.end())
            return int(i);
    }
    return -1;
}

// Within a sprite's half-width of where their feet are drawn, and up to
// their height above (guessed: about 5 units tall, 3 across).
// As staff are picked, but for those in the park walking or queueing.
int ParkScreen::visitorAt(const Park &park, const Camera &camera, int x, int y) const {
    const soft3d::OrbitCamera eye = worldCamera(_world, viewOf(camera), kWidth, kHeight);
    for (const Park::Visitor &v : park.visitorsAbout()) {
        if (!v.inPark || v.doing == Park::Doing::kRiding)
            continue;
        const soft3d::ViewVertex view = eye.toView(toViewerWorld({v.x, 0, v.z}));
        if (view.z < eye.nearZ)
            continue;
        const soft3d::ScreenVertex at = eye.project(view);
        const float scale = eye.focal / view.z;
        if (std::fabs(float(x) - at.x) <= kStaffPickHalfWidth * scale && float(y) <= at.y &&
            float(y) >= at.y - kStaffPickHeight * scale)
            return v.id;
    }
    return 0;
}

// Low over the ground, as the recording's camcorder looks at 11:50 (the
// camera's lowest tilt, its nearest).
ParkScreen::Camera ParkScreen::groundCamera(const Park::Cell &cell, const Camera &from) const {
    return {Park::cellCentre(cell), from.yaw, kGroundPitch, kNearest};
}

int ParkScreen::staffAt(const Park &park, const Camera &camera, int x, int y) const {
    const soft3d::OrbitCamera eye = worldCamera(_world, viewOf(camera), kWidth, kHeight);
    for (const Park::StaffMember &m : park.staff()) {
        if (m.doing == Park::StaffDoing::kResting || m.doing == Park::StaffDoing::kTraining)
            continue;
        const soft3d::ViewVertex view = eye.toView(toViewerWorld({m.x, 0, m.z}));
        if (view.z < eye.nearZ)
            continue;
        const soft3d::ScreenVertex at = eye.project(view);
        const float scale = eye.focal / view.z;
        if (std::fabs(float(x) - at.x) <= kStaffPickHalfWidth * scale && float(y) <= at.y &&
            float(y) >= at.y - kStaffPickHeight * scale)
            return m.id;
    }
    return 0;
}

std::string ParkScreen::nameOf(const Park &park, size_t object) const {
    if (object < park.objects().size() && !park.objects()[object].name.empty())
        return park.objects()[object].name;
    const Attractions::Attraction *a =
        object < park.objects().size() ? park.attractions().find(park.objects()[object].id) : nullptr;
    return a && _buyRead ? _buy.names().shown(*a) : a ? a->name : std::string();
}

const LoadedModel *ParkScreen::modelOf(const Park &park, size_t object) const {
    return object < park.objects().size() ? objectModel(park.objects()[object].id) : nullptr;
}

bool playPark(System &sys, ParkScreen &screen, Park &park, const ObjectivesShower &showObjectives) {
    Surface surface;
    surface.create(kWidth, kHeight, PixelFormat::kRGBA32);
    soft3d::Rasterizer rasterizer;
    ParkScreen::Camera camera = screen.startCamera(park);
    std::set<uint32_t> held;
    uint64_t last = sys.getMillis();
    uint64_t speedCarry = 0;
    // The path tool's length being laid: from its start to the cell under
    // the mouse; or the queue it's laying ("Edit line"), on from its end.
    std::optional<Park::Cell> pathStart;
    int queueLaying = -1;
    // The object ridden, its view drawn from its camera, or -1; and, left,
    // the static shown till then.
    int riding = -1;
    uint64_t staticUntil = 0;
    auto ride = [&](size_t object) {
        if (!screen.rideEye(park, object, surface.w, surface.h))
            return false;
        riding = int(object);
        return true;
    };
    // A track ride whose track is being laid, and one just built, whose
    // track comes once its line's laid.
    int trackLaying = -1;
    int trackNext = -1;
    // What Backspace takes back (TOTD 4): the path's lengths just laid, each
    // with where laying went on from before it; the line's, by its queue.
    struct PathLaid {
        std::vector<Park::Cell> cells;
        std::optional<Park::Cell> from;
    };
    std::vector<PathLaid> pathLaid;
    std::vector<std::pair<int, size_t>> queueLaid;
    auto endTrack = [&]() {
        if (trackLaying >= 0 && !park.trackComplete(size_t(trackLaying)))
            screen.notify(park, kIncompleteTrackText);
        trackLaying = -1;
    };
    auto queueEnd = [&](int index) {
        const Park::Queue &q = park.queues()[size_t(index)];
        return q.cells.empty() ? q.entrance : q.cells.back();
    };
    int mouseX = -1;
    int mouseY = -1;
    // The attraction being placed, bought in the Buy window, and its turn.
    const Attractions::Attraction *placing = nullptr;
    int placingAngle = 0;
    // What the right-click menu is of: an object, a member of staff, litter
    // on a cell, or the gates.
    int menuObject = -1;
    size_t promoteKiosk = 0; // the kiosk its menu's chooser is for
    int menuStaff = 0;
    std::optional<Park::Cell> menuLitter;
    // A member of staff's menu, in the strings' order, as the second
    // recording's from their window's menu button (ch010 2:10), which is
    // without Edit name, as an attraction's is; Clear patrol area greyed
    // without one (guessed).
    auto openStaffMenu = [&](int staff, int x, int y, bool fromWindow) {
        const Park::StaffMember *m = park.staffMember(staff);
        if (!m)
            return;
        menuStaff = staff;
        menuObject = -1;
        menuLitter.reset();
        std::vector<uint32_t> items{kActivityItem,    m->patrolling ? kEditPatrolItem : kSetPatrolItem,
                                    kClearPatrolItem, kTrainItem,
                                    kMoveItem,        kFireItem};
        if (!fromWindow)
            items.push_back(kStaffNameItem);
        items.insert(items.end(), {kFollowItem, kHireAnotherItems[size_t(m->kind)]});
        screen.popup().open(screen.hireWindow().nameOf(*m), items, x, y);
        if (!m->patrolling)
            screen.popup().setGreyed(2);
    };
    // What "Buy upgrade" offers, by its rows: the next level (0), the
    // photo kiosk (the kiosk's id) or a track add-on (its id), for the
    // ride; an add-on chosen, to be placed over its ride's track.
    std::vector<int> upgradeRows;
    size_t upgradeRide = 0;
    int addOnPlacing = 0;
    size_t addOnRide = 0;
    // A patrol area being set: whose, and its first corner once clicked.
    int patrolling = 0;
    // Whom Move has picked up, to be put on the path clicked; whom Follow
    // keeps the camera on, and where it last put it.
    int movingStaff = 0;
    // A candidate hired and not yet put down: their kind and place in its pool.
    std::optional<std::pair<Park::StaffKind, size_t>> holding;
    int following = 0;
    gfx::Vec3 followedAt{};
    std::optional<Park::Cell> patrolCorner;
    // Whether "Select An Employee" is choosing whom to train, not the
    // obstacle's staff.
    bool employeeForTraining = false;
    size_t located = 0;        // Locate Staff's last
    size_t locatedVisitor = 0; // Locate Visitors' last
    bool wantObjectives = false;
    int shownMission = park.mission().number; // the mission whose briefing was last shown
    auto onGates = [&](const Park::Cell &c) {
        const auto &gates = park.fixedItems().entrance;
        return std::find(gates.begin(), gates.end(), c) != gates.end();
    };
    // A right-click menu's items, by what it's of (UITEXT's).
    auto canBuyAnother = [](const Attractions::Attraction &a) { return a.price > 0 && a.available; };
    // The world's photo kiosk, bought for a ride from its menu.
    const Attractions::Attraction *photoKiosk = nullptr;
    for (const Attractions::Attraction &a : park.attractions().all())
        if (a.photo && a.price > 0)
            photoKiosk = &a;
    auto upgradeLevel = [&](size_t object) {
        switch (park.upgrade(object)) {
        case Park::Upgrading::kFullyUpgraded:
            screen.notify(park, kFullyUpgradedText);
            break;
        case Park::Upgrading::kNeedsEngineer:
            screen.notify(park, kNeedEngineersText);
            break;
        case Park::Upgrading::kNotResearched:
            screen.notify(park, kNeedResearchText);
            break;
        default:
            break;
        }
    };
    auto openBuyUpgrade = [&](size_t object) {
        std::vector<BuyUpgradeWindow::Offer> offers;
        upgradeRows.clear();
        upgradeRide = object;
        // The game counts the ride as bought as level 1, its first upgrade
        // level 2; Reluva's levels from 0.
        const Park::PlacedObject &o = park.objects()[object];
        const std::string next = std::to_string(o.level + 2);
        if (o.upgrading > 0) {
            offers.push_back({screen.kit().ui(kCancelUpgradeItem, {{3, next}}), 0});
            upgradeRows.push_back(-1);
        }
        if (photoKiosk) {
            offers.push_back({screen.buyWindow().names().shown(*photoKiosk), photoKiosk->price});
            upgradeRows.push_back(int(photoKiosk->id));
        }
        if (const Attractions::Attraction::Level *level = park.levelOf(object, o.level + 1);
            level && level->cost > 0 && o.upgrading <= 0) {
            offers.push_back({screen.kit().ui(kUpgradeLevelItem, {{3, next}}), level->cost});
            upgradeRows.push_back(0);
        }
        for (const Attractions::Attraction *a : park.addOnsFor(object)) {
            offers.push_back({screen.buyWindow().names().shown(*a), a->price});
            upgradeRows.push_back(int(a->id));
        }
        if (offers.empty())
            screen.notify(park, kFullyUpgradedText);
        else
            screen.buyUpgrade().open(std::move(offers));
    };
    // An object's menu at a point: its right click's, or its window's notes
    // button's (the second recording's, ch013 1:07).
    auto openObjectMenu = [&](size_t object, int x, int y, bool fromWindow) {
        if (!screen.openObjectMenu(park, object, x, y, fromWindow))
            return;
        menuObject = int(object);
        menuStaff = 0;
        menuLitter.reset();
    };
    // A park opened without its briefing shows a tip first (ch013 55:00).
    if (screen.takeTipOnOpening())
        screen.tipWindow().open(uint32_t(sys.getMillis()));
    for (;;) {
        Event ev;
        while (sys.pollEvent(ev)) {
            if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                return false;
            // F1 shows a tip at any time (TOTD 89), but over the game's menu.
            if (ev.type == EventType::kKeyDown && ev.key == key::kF1 && !screen.gameMenu().isOpen() &&
                !screen.saveLoad().isOpen() && !screen.optionsWindow().isOpen()) {
                if (!screen.tipWindow().isOpen())
                    screen.tipWindow().open(uint32_t(sys.getMillis()));
                continue;
            }
            if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown) {
                mouseX = ev.mouseX;
                mouseY = ev.mouseY;
            }
            // On a ride, Esc or the pointer's button gets off, through a
            // moment of static (ch006 4:07); the rest waits till then.
            if (riding >= 0 && !screen.windowOpen()) {
                const bool pointer = ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft &&
                                     ParkHud::ridingPointerRect().contains(ev.mouseX, ev.mouseY);
                if (pointer || (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    riding = -1;
                    staticUntil = sys.getMillis() + kStaticMillis;
                }
                continue;
            }
            // The smaller windows and the right-click menu take the mouse, and
            // Esc, while open: the uppermost first.
            if (screen.windowOpen()) {
                if (screen.gameMenu().isOpen()) {
                    const GameMenu::Choice choice = screen.gameMenu().handle(ev);
                    if (choice == GameMenu::Choice::kQuit)
                        return true;
                    if (choice == GameMenu::Choice::kNewPlayer) {
                        (void)screen.saveForNewPlayer(park);
                        return true;
                    }
                    if (choice == GameMenu::Choice::kOptions)
                        screen.optionsWindow().open(screen.options());
                    if (choice == GameMenu::Choice::kSave || choice == GameMenu::Choice::kLoad) {
                        screen.openSaveLoad(choice == GameMenu::Choice::kSave ? SaveLoadWindow::Mode::kSave
                                                                              : SaveLoadWindow::Mode::kLoad);
                    }
                } else if (screen.optionsWindow().isOpen()) {
                    if (screen.optionsWindow().handle(ev) == WindowResult::kChose)
                        screen.changeOptions(screen.optionsWindow().options());
                } else if (screen.tipWindow().isOpen()) {
                    if (screen.tipWindow().handle(ev) == WindowResult::kClosed ||
                        (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
                        screen.closeTip();
                } else if (screen.saveLoad().isOpen()) {
                    // Saved, the game goes on; loaded, this park's left for the save's.
                    const WindowResult result = screen.saveLoad().handle(ev);
                    screen.deleteChosen();
                    sys.setTextInput(screen.saveLoad().naming());
                    if (result == WindowResult::kChose && screen.saveLoad().mode() == SaveLoadWindow::Mode::kLoad) {
                        screen.takeLoadChosen();
                        return true;
                    }
                    if (result == WindowResult::kChose)
                        screen.saveChosen(park);
                    if (!screen.saveLoad().isOpen())
                        sys.setTextInput(false);
                } else if (screen.staffFinance().isOpen() &&
                           (ev.type == EventType::kKeyDown || ev.type == EventType::kTextInput)) {
                    screen.staffFinance().handle(ev, park);
                    sys.setTextInput(screen.staffFinance().isOpen());
                } else if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
                    screen.visitorStats().close();
                    screen.visitorWindow().close();
                    screen.visitorList().close();
                    screen.attractionList().close();
                    screen.parkStats().close();
                    screen.awards().close();
                    screen.parkMap().close();
                    screen.overviewMap().close();
                    screen.activateRide().close();
                    screen.buyUpgrade().close();
                    screen.messageCenter().close();
                    screen.popup().close();
                    screen.attractionWindow().close();
                    screen.kioskWindow().close();
                    screen.promoteWindow().close();
                    screen.gateWindow().close();
                    screen.staffWindow().close();
                    screen.abilityWindow().close();
                    screen.employeeWindow().close();
                    screen.staffList().close();
                    screen.trainingWindow().close();
                    screen.staffFinance().close();
                    screen.researchLab().close();
                    screen.projectWindow().close();
                    screen.assignWindow().close();
                    screen.financeSummary().close();
                    screen.opinionSummary().close();
                    screen.financeStats().close();
                    screen.loansWindow().close();
                    screen.portfolio().close();
                    screen.attractionFinance().close();
                    screen.messageWindow().close();
                    if (screen.renameWindow().isOpen()) {
                        screen.renameWindow().close();
                        sys.setTextInput(false);
                    }
                } else if (screen.messageWindow().isOpen()) {
                    screen.messageWindow().handle(ev);
                } else if (screen.messageCenter().isOpen()) {
                    // A wage demand's button answers it; another's about
                    // staff takes the camera to them (guessed).
                    if (screen.messageCenter().handle(ev, screen.inbox()) == WindowResult::kChose)
                        if (const auto *m = screen.messageCenter().chosen(screen.inbox()))
                            if (const Park::StaffMember *s = park.staffMember(m->message.staff)) {
                                screen.messageCenter().close();
                                if (park.answerFirst(s->id))
                                    screen.wageDemand().open(park.wageDemand()->raise);
                                else
                                    camera.target = {s->x, 0, s->z};
                            }
                } else if (screen.visitorWindow().isOpen()) {
                    // Its left button takes the camera to them.
                    if (screen.visitorWindow().handle(ev, park) == WindowResult::kChose)
                        for (const Park::Visitor &v : park.visitorsAbout())
                            if (v.id == screen.visitorWindow().visitor())
                                camera.target = {v.x, 0, v.z};
                } else if (screen.visitorList().isOpen()) {
                    if (screen.visitorList().handle(ev, park) == WindowResult::kChose)
                        screen.visitorWindow().open(screen.visitorList().chosen());
                } else if (screen.visitorStats().isOpen()) {
                    screen.visitorStats().handle(ev);
                } else if (screen.attractionList().isOpen()) {
                    if (screen.attractionList().handle(ev, park) == WindowResult::kChose) {
                        const size_t object = size_t(screen.attractionList().chosen());
                        if (park.queueOf(object) >= 0)
                            screen.openAttraction(park, object);
                        else
                            camera.target = Park::cellCentre(park.objects()[object].at);
                    }
                } else if (screen.parkStats().isOpen()) {
                    screen.parkStats().handle(ev);
                } else if (screen.awards().isOpen()) {
                    screen.awards().handle(ev);
                } else if (screen.activateRide().isOpen()) {
                    screen.activateRide().handle(ev, park);
                } else if (screen.overviewMap().isOpen()) {
                    // Another world chosen: the park's left for it.
                    if (screen.overviewMap().handle(ev) == WindowResult::kChose) {
                        screen.setTravel(screen.overviewMap().chosen());
                        return true;
                    }
                } else if (screen.parkMap().isOpen()) {
                    // A click on the map takes the camera there; the map stays.
                    if (screen.parkMap().handle(ev) == WindowResult::kChose)
                        camera.target = Park::cellCentre(screen.parkMap().target());
                } else if (screen.loansWindow().isOpen()) {
                    screen.loansWindow().handle(ev, park);
                } else if (screen.financeStats().isOpen()) {
                    screen.financeStats().handle(ev);
                } else if (screen.portfolio().isOpen()) {
                    screen.portfolio().handle(ev);
                } else if (screen.attractionFinance().isOpen()) {
                    screen.attractionFinance().handle(ev, park);
                } else if (screen.renameWindow().isOpen()) {
                    if (screen.renameWindow().handle(ev) == WindowResult::kChose) {
                        if (screen.renameWindow().park()) {
                            park.renamePark(screen.renameWindow().typed());
                            screen.letterGates(park);
                        } else if (screen.renameWindow().staff())
                            park.renameStaff(screen.renameWindow().staff(), screen.renameWindow().typed());
                        else
                            park.rename(screen.renameWindow().object(), screen.renameWindow().typed());
                    }
                    if (!screen.renameWindow().isOpen())
                        sys.setTextInput(false);
                } else if (screen.wageDemand().isOpen()) {
                    screen.wageDemand().handle(ev, park);
                } else if (screen.buyUpgrade().isOpen()) {
                    if (screen.buyUpgrade().handle(ev) == WindowResult::kChose &&
                        size_t(screen.buyUpgrade().chosen()) < upgradeRows.size()) {
                        const int row = upgradeRows[size_t(screen.buyUpgrade().chosen())];
                        if (row == 0) {
                            upgradeLevel(upgradeRide);
                        } else if (row < 0) {
                            park.cancelUpgrade(upgradeRide);
                        } else if (photoKiosk && row == int(photoKiosk->id)) {
                            placing = photoKiosk;
                            placingAngle = 0;
                        } else {
                            addOnPlacing = row;
                            addOnRide = upgradeRide;
                        }
                    }
                } else if (screen.popup().isOpen()) {
                    if (screen.popup().handle(ev) == WindowResult::kChose) {
                        const uint32_t item = screen.popup().chosen();
                        if (menuLitter && item == kCallJanitorItem)
                            park.callJanitor(*menuLitter);
                        if (menuObject >= 0) {
                            const size_t object = size_t(menuObject);
                            // Its window goes as the item's done: Buy upgrade's
                            // took its place in the recording (ch013 1:08); the
                            // rest likewise (guessed), Delete taking the object.
                            if (screen.attractionWindow().isOpen() && screen.attractionWindow().object() == object)
                                screen.attractionWindow().close();
                            if (screen.kioskWindow().isOpen() && screen.kioskWindow().object() == object)
                                screen.kioskWindow().close();
                            if (item == kCallEngineerItem)
                                park.callEngineer(object);
                            else if (item == kCancelEngineerItem)
                                park.cancelEngineer(object);
                            else if (item == kCallGardenerItem)
                                park.callGardener(object);
                            else if (item == kEditLineItem)
                                queueLaying = park.queueOf(object);
                            else if (item == kEditTrackItem)
                                trackLaying = int(object);
                            else if (item == kDeleteTrackItem)
                                park.undoTrack(object);
                            else if (item == kOpenItem || item == kCloseItem || item == kKioskOpenItem ||
                                     item == kKioskCloseItem || item == kInfoOpenItem || item == kInfoCloseItem)
                                park.setOpen(object,
                                             item == kOpenItem || item == kKioskOpenItem || item == kInfoOpenItem);
                            else if (item == kPromoteItem) {
                                promoteKiosk = object;
                                screen.openPromote(park, object);
                            } else if (item == kBuyUpgradeItem)
                                openBuyUpgrade(object);
                            else if (item == kViewObjectivesItem)
                                wantObjectives = true;
                            else if (item == kProceedItem) {
                                // Researched, the player picks who clears it.
                                if (park.clearing())
                                    ;
                                else if (park.mission().obstacleEffort > 0 && !park.obstacleResearched())
                                    screen.notify(park, kNeedSolutionText);
                                else if (park.obstacleCandidates().empty())
                                    screen.notify(park, kNeedStaffText);
                                else {
                                    employeeForTraining = false;
                                    screen.employeeWindow().open(park.obstacleCandidates(),
                                                                 staffKinds(park, park.obstacleCandidates()));
                                }
                            } else if (item == kRideItem) {
                                if (!ride(object))
                                    camera = screen.rideCamera(park, object, camera);
                            } else if (item == kFinanceSummaryItem || item == kKioskFinanceItem)
                                screen.financeSummary().open(object, screen.nameOf(park, object));
                            else if (item == kOpinionItem || item == kKioskOpinionItem)
                                screen.opinionSummary().open(object, screen.nameOf(park, object));
                            else if (item == kEditNameItem || item == kKioskNameItem || item == kInfoNameItem) {
                                screen.renameWindow().open(object, screen.nameOf(park, object));
                                sys.setTextInput(true);
                            } else if (item == kBuyAnotherItem) {
                                placing = park.attractions().find(park.objects()[object].id);
                                placingAngle = park.objects()[object].angle;
                            } else if (item == kDeleteItem) {
                                const int queue = park.queueOf(object);
                                park.remove(object);
                                addOnPlacing = 0;
                                for (int *track : {&trackLaying, &trackNext})
                                    if (*track == int(object))
                                        *track = -1;
                                    else if (*track > int(object))
                                        --*track;
                                if (queueLaying == queue)
                                    queueLaying = -1;
                                else if (queueLaying > queue && queue >= 0)
                                    --queueLaying;
                            }
                        } else if (menuStaff) {
                            const Park::StaffMember *m = park.staffMember(menuStaff);
                            if (item == kSetPatrolItem || item == kEditPatrolItem) {
                                patrolling = menuStaff;
                                patrolCorner.reset();
                            } else if (item == kClearPatrolItem) {
                                park.clearPatrol(menuStaff);
                            } else if (item == kTrainItem) {
                                screen.chooseAbility(park, menuStaff);
                            } else if (item == kFireItem) {
                                park.fire(menuStaff);
                            } else if (m && item == kActivityItem) {
                                // Their window, which shows what they're about (guessed).
                                screen.staffWindow().open(m->id, m->wage);
                            } else if (m && item == kStaffNameItem) {
                                screen.renameWindow().openStaff(m->id, screen.hireWindow().nameOf(*m));
                                sys.setTextInput(true);
                            } else if (item == kMoveItem || item == kFollowItem) {
                                // Their window out of the way of the park (guessed).
                                screen.staffWindow().close();
                                if (item == kMoveItem)
                                    holding.reset();
                                (item == kMoveItem ? movingStaff : following) = menuStaff;
                                followedAt = camera.target;
                            } else if (m && std::find(kHireAnotherItems.begin(), kHireAnotherItems.end(), item) !=
                                                kHireAnotherItems.end()) {
                                screen.staffWindow().close();
                                screen.hireWindow().open(park, m->kind);
                            }
                        } else if (item == kEntryPriceItem) {
                            screen.gateWindow().open(screen.parkName(park));
                        } else if (item == kParkNameItem) {
                            screen.renameWindow().openPark(screen.parkName(park));
                            sys.setTextInput(true);
                        } else if (item == kOpenParkItem || item == kCloseParkItem) {
                            park.setParkOpen(item == kOpenParkItem);
                        }
                    }
                } else if (screen.assignWindow().isOpen()) {
                    screen.assignWindow().handle(ev, park);
                } else if (screen.projectWindow().isOpen()) {
                    // A project chosen, scientists are assigned to it.
                    if (screen.projectWindow().handle(ev, park) == WindowResult::kChose)
                        screen.assignWindow().open(screen.researchLab().slot());
                } else if (screen.researchLab().isOpen()) {
                    switch (screen.researchLab().handle(ev, park)) {
                    case ResearchLabWindow::Wants::kChoose:
                        screen.projectWindow().open(screen.researchLab().slot());
                        break;
                    case ResearchLabWindow::Wants::kAssign:
                        screen.assignWindow().open(screen.researchLab().slot());
                        break;
                    default:
                        break;
                    }
                } else if (screen.financeSummary().isOpen()) {
                    screen.financeSummary().handle(ev);
                } else if (screen.opinionSummary().isOpen()) {
                    screen.opinionSummary().handle(ev);
                } else if (screen.abilityWindow().isOpen()) {
                    if (screen.abilityWindow().handle(ev) == WindowResult::kChose)
                        park.sendForTraining(screen.abilityWindow().staff(), screen.abilityWindow().chosen());
                } else if (screen.employeeWindow().isOpen()) {
                    const WindowResult result = screen.employeeWindow().handle(ev);
                    if (result == WindowResult::kChose && employeeForTraining) {
                        for (const int id : screen.employeeWindow().chosen())
                            park.sendForTraining(id);
                    } else if (result == WindowResult::kChose) {
                        switch (park.proceedWithSolution(screen.employeeWindow().chosen())) {
                        case Park::Solution::kNeedsStaff:
                            screen.notify(park, kNeedStaffText);
                            break;
                        case Park::Solution::kNeedsTickets:
                            screen.notify(park, kNeedTicketsText);
                            break;
                        default:
                            break;
                        }
                    }
                } else if (screen.staffWindow().isOpen()) {
                    screen.staffWindow().handle(ev, park);
                    if (screen.staffWindow().takeMenu())
                        openStaffMenu(screen.staffWindow().staff(), mouseX, mouseY, true);
                } else if (screen.staffList().isOpen()) {
                    if (screen.staffList().handle(ev, park) == WindowResult::kChose)
                        if (const Park::StaffMember *m = park.staffMember(screen.staffList().chosen()))
                            screen.staffWindow().open(m->id, m->wage);
                } else if (screen.trainingWindow().isOpen()) {
                    screen.trainingWindow().handle(ev, park);
                    if (screen.trainingWindow().takeAdd()) {
                        // Those who could go, as sendForTraining would take them.
                        std::vector<int> ids;
                        for (const Park::StaffMember &m : park.staff())
                            if (park.trainingCheck(m.id) == Park::Training::kSent)
                                ids.push_back(m.id);
                        employeeForTraining = true;
                        screen.employeeWindow().open(ids, staffKinds(park, ids));
                    }
                } else if (screen.staffFinance().isOpen()) {
                    screen.staffFinance().handle(ev, park);
                    sys.setTextInput(screen.staffFinance().isOpen());
                } else if (screen.promoteWindow().isOpen()) {
                    if (screen.promoteWindow().handle(ev) == WindowResult::kChose) {
                        if (screen.kioskWindow().isOpen())
                            screen.kioskWindow().promote(park, screen.promoteWindow().chosen());
                        else
                            park.promote(promoteKiosk, screen.promoteWindow().chosen());
                    }
                } else if (screen.kioskWindow().isOpen()) {
                    screen.kioskWindow().handle(ev, park);
                    if (screen.kioskWindow().takeChoose())
                        screen.openPromote(park, screen.kioskWindow().object());
                    else if (const int step = screen.kioskWindow().takeStep())
                        screen.stepAttraction(park, screen.kioskWindow().object(), step);
                    else if (screen.kioskWindow().takeMenu())
                        openObjectMenu(screen.kioskWindow().object(), mouseX, mouseY, true);
                } else if (screen.attractionWindow().isOpen()) {
                    screen.attractionWindow().handle(ev, park);
                    if (const int step = screen.attractionWindow().takeStep())
                        screen.stepAttraction(park, screen.attractionWindow().object(), step);
                    else if (screen.attractionWindow().takeMenu())
                        openObjectMenu(screen.attractionWindow().object(), mouseX, mouseY, true);
                } else if (screen.gateWindow().isOpen()) {
                    screen.gateWindow().handle(ev, park);
                }
                if (ev.type != EventType::kKeyUp)
                    continue;
            }
            // The Hire Staff window likewise. Its tick closes it, the hire
            // held by the pointer to be put down (ch007 0:46, ch008 2:12).
            HireWindow &hiring = screen.hireWindow();
            if (hiring.isOpen()) {
                if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
                    hiring.close();
                } else if (hiring.handle(ev) == HireWindow::Result::kHire &&
                           park.canHire(hiring.kind(), hiring.chosen()) == Park::Hiring::kHired) {
                    holding = {hiring.kind(), hiring.chosen()};
                    movingStaff = 0;
                }
                if (ev.type != EventType::kKeyUp)
                    continue;
            }
            // The Buy window takes the mouse, and Esc, while it's open.
            BuyWindow &buy = screen.buyWindow();
            if (buy.isOpen()) {
                if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
                    buy.close();
                } else if (buy.handle(ev) == BuyWindow::Result::kBuy) {
                    placing = buy.chosen();
                    placingAngle = 0;
                    pathStart.reset();
                    queueLaying = -1;
                }
                if (ev.type != EventType::kKeyUp)
                    continue;
            }
            if (screen.hud().handle(ev))
                continue;
            Park::Cell under;
            const bool onGround = screen.cellAt(camera, mouseX, mouseY, under);
            if (placing) {
                // "Rotate using < and >, click to build" (UIHELPTEXT 146).
                if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && onGround) {
                    const int queue =
                        park.place(placing->id, placing->price, placing->shape, placing->hasQueue, under, placingAngle);
                    // "Hold CTRL when placing to build multiple" (UIHELPTEXT
                    // 146): it's placed again, the lines and tracks laid
                    // later from their menus (guessed).
                    if (queue != Park::kNotPlaced)
                        screen.advisor().cue(Advisor::Cue::kPlaced);
                    if (queue != Park::kNotPlaced && !(ev.mods & keymod::kCtrl)) {
                        placing = nullptr;
                        // A ride's queue is laid at once, from its entrance
                        // ("Edit line"), then its track, if it has one.
                        queueLaying = queue;
                        if (park.hasTrack(park.objects().size() - 1))
                            trackNext = int(park.objects().size()) - 1;
                    }
                    continue;
                }
                if ((ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight) ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    placing = nullptr;
                    continue;
                }
                if (ev.type == EventType::kKeyDown &&
                    (ev.key == ',' || ev.key == '<' || ev.key == '.' || ev.key == '>')) {
                    placingAngle = (placingAngle + (ev.key == ',' || ev.key == '<' ? 270 : 90)) % 360;
                    continue;
                }
            }
            // A hire is put down by a click on a path, and hired then; a
            // right click or Esc lets them go unhired (guessed).
            if (holding) {
                if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && onGround) {
                    if (park.hire(holding->first, holding->second, under) != Park::Hiring::kNotPath)
                        holding.reset();
                    continue;
                }
                if ((ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight) ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    holding.reset();
                    continue;
                }
            }
            // Move: a click on a path puts them there; a right click or Esc
            // leaves them be (guessed).
            if (movingStaff) {
                if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && onGround) {
                    if (park.moveStaff(movingStaff, under))
                        movingStaff = 0;
                    continue;
                }
                if ((ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight) ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    movingStaff = 0;
                    continue;
                }
            }
            // A patrol area: two corners clicked on the ground; a right click or Esc drops it.
            if (patrolling) {
                if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && onGround) {
                    if (!patrolCorner) {
                        patrolCorner = under;
                    } else {
                        park.setPatrol(patrolling, *patrolCorner, under);
                        patrolling = 0;
                    }
                    continue;
                }
                if ((ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight) ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    patrolling = 0;
                    continue;
                }
            }
            // A track add-on: a click on its ride's track places it there.
            if (addOnPlacing) {
                if ((ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight) ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    addOnPlacing = 0;
                    continue;
                }
                if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && onGround) {
                    if (park.buyAddOn(addOnRide, addOnPlacing, under))
                        addOnPlacing = 0;
                    else
                        screen.notify(park, kInvalidTrackText);
                    continue;
                }
            }
            if (queueLaying < 0 && trackNext >= 0) {
                trackLaying = trackNext;
                trackNext = -1;
            }
            // Track: "Click to build the track ... Click onto a track end to
            // connect" (UIHELPTEXT 152), a straight run to the block
            // clicked; Backspace takes up the last block.
            if (trackLaying >= 0) {
                if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight) {
                    endTrack();
                    continue;
                }
                if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && onGround) {
                    const Park::TrackLaying laid = park.layTrack(size_t(trackLaying), under);
                    if (laid == Park::TrackLaying::kClosed)
                        trackLaying = -1;
                    else if (laid == Park::TrackLaying::kBlocked || laid == Park::TrackLaying::kNotInLine)
                        screen.notify(park, kInvalidTrackText);
                    continue;
                }
                if (ev.type == EventType::kKeyDown && ev.key == key::kBackspace) {
                    park.undoTrack(size_t(trackLaying));
                    continue;
                }
                if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
                    endTrack();
                    continue;
                }
            }
            // The bulldozer ("Delete mode") takes up what's clicked: an
            // attraction, sold for its scrap value, or a cell of path; not
            // an obstacle. The camcorder looks from the ground where it's
            // clicked.
            const ParkHud::Tool tool = screen.hud().tool();
            if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && onGround && queueLaying < 0 &&
                (tool == ParkHud::Tool::kBulldozer || tool == ParkHud::Tool::kCamera)) {
                // On a ride, it rides it, as the second recording's coaster
                // (ch006 3:27).
                if (tool == ParkHud::Tool::kCamera) {
                    const int object = screen.objectAt(park, under);
                    if (object < 0 || !ride(size_t(object)))
                        camera = screen.groundCamera(under, camera);
                    continue;
                }
                const int object = screen.objectAt(park, under);
                const Attractions::Attraction *a =
                    object >= 0 ? park.attractions().find(park.objects()[size_t(object)].id) : nullptr;
                if (object >= 0 && !(a && a->obstacle))
                    park.remove(size_t(object));
                else if (object < 0)
                    park.removePath(under);
                continue;
            }
            // With the pointer, a click on an attraction, a member of staff or
            // the gates opens their window; a right click, their menu.
            if (ev.type == EventType::kMouseDown && screen.hud().tool() == ParkHud::Tool::kPointer && queueLaying < 0 &&
                (ev.button == MouseButton::kLeft || ev.button == MouseButton::kRight)) {
                const bool left = ev.button == MouseButton::kLeft;
                const int staff = screen.staffAt(park, camera, mouseX, mouseY);
                const int object = onGround ? screen.objectAt(park, under) : -1;
                menuObject = -1;
                menuStaff = 0;
                menuLitter.reset();
                // A visitor's window, clicking them.
                if (const int visitor = left && !staff ? screen.visitorAt(park, camera, mouseX, mouseY) : 0) {
                    screen.visitorWindow().open(visitor);
                    continue;
                }
                if (staff) {
                    if (!left)
                        openStaffMenu(staff, mouseX, mouseY, false);
                    else if (const Park::StaffMember *m = park.staffMember(staff))
                        screen.staffWindow().open(staff, m->wage);
                    continue;
                }
                // "Hold the Ctrl key and click on an item to quickly buy
                // another one" (TOTD 2).
                if (left && object >= 0 && (ev.mods & keymod::kCtrl)) {
                    const Park::PlacedObject &o = park.objects()[size_t(object)];
                    if (const Attractions::Attraction *a = park.attractions().find(o.id); a && canBuyAnother(*a)) {
                        placing = a;
                        placingAngle = o.angle;
                        continue;
                    }
                }
                // A special ride waiting to be activated: its window, by
                // either click (guessed).
                if (object >= 0 && park.awaitsActivation(size_t(object))) {
                    screen.activateRide().open(size_t(object), screen.nameOf(park, size_t(object)),
                                               screen.modelOf(park, size_t(object)));
                    continue;
                }
                if (object >= 0) {
                    const bool hasMenu = !screen.objectMenu(park, size_t(object), false).empty();
                    if (left && park.queueOf(size_t(object)) >= 0)
                        screen.openAttraction(park, size_t(object));
                    else if (!left)
                        openObjectMenu(size_t(object), mouseX, mouseY, false);
                    if (left || hasMenu)
                        continue;
                }
                // The billboard outside the gates: the way to the next zone
                // open ("Once a new themed zone is open, you can get to it by
                // clicking the billboard", TOTD 3; "Go to Polar Zone" and
                // the others its tooltips, UIHELPTEXT 164 to 166).
                if (left && screen.onBillboard(camera, mouseX, mouseY)) {
                    if (const int world = screen.billboardWorld(park); world >= 0) {
                        screen.setTravel(world);
                        return true;
                    }
                    continue;
                }
                // Litter, vomit or a stink bomb: its menu, to call a janitor.
                if (!left && onGround) {
                    const auto in = [&](float x, float z) {
                        return int(std::floor(x / Park::kCellUnits)) == under.x &&
                               int(std::floor(z / Park::kCellUnits)) == under.y;
                    };
                    uint32_t title = 0;
                    for (const Park::Litter &l : park.litter())
                        if (in(l.x, l.z))
                            title = l.vomit ? kVomitTitle : kTrashTitle;
                    for (const Park::StinkBomb &b : park.stinkBombs())
                        if (in(b.x, b.z))
                            title = kStinkBombTitle;
                    if (title) {
                        menuLitter = under;
                        screen.popup().open(screen.kit().ui(title), {kCallJanitorItem}, mouseX, mouseY);
                        continue;
                    }
                }
                if (onGround && onGates(under)) {
                    if (left)
                        screen.gateWindow().open(screen.parkName(park));
                    else
                        screen.popup().open(
                            screen.kit().ui(kParkGatesItem),
                            {kEntryPriceItem, kParkNameItem, park.parkOpen() ? kCloseParkItem : kOpenParkItem}, mouseX,
                            mouseY);
                    continue;
                }
            }
            const bool laying = screen.hud().tool() == ParkHud::Tool::kPath || queueLaying >= 0;
            if (ev.type == EventType::kMouseDown && laying) {
                if (ev.button == MouseButton::kRight) {
                    pathStart.reset();
                    queueLaying = -1;
                } else if (ev.button == MouseButton::kLeft && onGround && queueLaying >= 0) {
                    // A click on its end finishes it; any other lays a length
                    // on, which finishes it if it meets path.
                    const Park::Cell end = queueEnd(queueLaying);
                    if (under == end) {
                        queueLaying = -1;
                    } else {
                        const int laid = park.layQueue(queueLaying, Park::pathRun(end, under));
                        if (laid > 0)
                            queueLaid.emplace_back(queueLaying, size_t(laid));
                        if (park.queues()[size_t(queueLaying)].atPath)
                            queueLaying = -1;
                    }
                } else if (ev.button == MouseButton::kLeft && onGround) {
                    if (!pathStart) {
                        // On an attraction's entrance, or a queue's loose end,
                        // it lays queue.
                        queueLaying = park.queueFrom(under);
                        if (queueLaying < 0 && park.ground(under) != Park::Ground::kOutside)
                            pathStart = under;
                    } else {
                        // A click onto path already laid finishes; any
                        // other lays the length and goes on from its end.
                        const bool ontoPath = park.isPath(under) && !(under == *pathStart);
                        const std::vector<Park::Cell> run = Park::pathRun(*pathStart, under);
                        PathLaid laid{{}, pathStart};
                        park.buildPath(run, &laid.cells);
                        if (!laid.cells.empty())
                            pathLaid.push_back(std::move(laid));
                        pathStart.reset();
                        if (!ontoPath)
                            pathStart = run.back();
                    }
                }
                continue;
            }
            if (ev.type == EventType::kKeyDown && ev.key == key::kBackspace) {
                if (queueLaying >= 0 && !queueLaid.empty() && queueLaid.back().first == queueLaying) {
                    park.undoQueue(queueLaying, queueLaid.back().second);
                    queueLaid.pop_back();
                } else if (screen.hud().tool() == ParkHud::Tool::kPath && queueLaying < 0 && !pathLaid.empty()) {
                    park.undoPath(pathLaid.back().cells);
                    pathStart = pathLaid.back().from;
                    pathLaid.pop_back();
                }
                continue;
            }
            if (screen.hud().tool() != ParkHud::Tool::kPath)
                pathLaid.clear();
            if (queueLaying < 0)
                queueLaid.clear();
            if (ev.type == EventType::kKeyDown) {
                if (ev.key == key::kEscape && (pathStart || queueLaying >= 0)) {
                    pathStart.reset();
                    queueLaying = -1;
                    continue;
                }
                // Esc opens the game's menu, which leaves the game.
                if (ev.key == key::kEscape) {
                    screen.gameMenu().open();
                    continue;
                }
                if (ev.key == key::kHome)
                    camera = screen.startCamera(park);
                held.insert(ev.key);
            } else if (ev.type == EventType::kKeyUp) {
                held.erase(ev.key);
            } else if (ev.type == EventType::kMouseWheel && ev.wheelY) {
                camera.distance *= ev.wheelY > 0 ? 1 / kWheelZoom : kWheelZoom;
            }
        }
        const uint64_t now = sys.getMillis();
        const float seconds = float(now - last) / 1000;
        // The park's clock at the game's speed, a day kFullSpeedDayMillis at
        // 100 percent; the rest of a millisecond carried on.
        constexpr uint64_t kPerParkMilli = 100 * GameOptions::kFullSpeedDayMillis;
        speedCarry += (now - last) * uint64_t(screen.options().gameSpeed) * Park::kDayMillis;
        park.advance(uint32_t(speedCarry / kPerParkMilli));
        speedCarry %= kPerParkMilli;
        screen.advance(park);
        screen.hud().advance(uint32_t(now - last));
        screen.buyWindow().advance(uint32_t(now - last));
        screen.hireWindow().advance(uint32_t(now - last));
        screen.awards().advance(uint32_t(now - last));
        screen.attractionWindow().advance(uint32_t(now - last));
        screen.kioskWindow().advance(uint32_t(now - last));
        screen.staffWindow().advance(uint32_t(now - last));
        screen.activateRide().advance(uint32_t(now - last));
        screen.wageDemand().advance(uint32_t(now - last));
        last = now;

        const uint32_t choice = screen.hud().takeChoice();
        if (choice == ParkHud::kBuildAttractionItem)
            screen.buyWindow().open(park.attractions(), Attractions::Kind::kRide, park);
        if (choice == ParkHud::kHireStaffItem)
            screen.hireWindow().open(park, Park::StaffKind::kJanitor);
        if (choice == kListStaffItem)
            screen.staffList().open(Park::StaffKind::kJanitor);
        if (choice == kTrainStaffItem)
            screen.trainingWindow().open();
        if (choice == kStaffFinanceItem)
            screen.staffFinance().open();
        if (choice == kParkGatesItem)
            screen.gateWindow().open(screen.parkName(park));
        if (choice == ParkHud::kResearchLabMenuItem)
            screen.researchLab().open();
        if (choice == kFinancialStatisticsItem)
            screen.financeStats().open();
        if (choice == kLoansItem)
            screen.loansWindow().open();
        if (choice == kSharePortfolioItem)
            screen.portfolio().open(screen.playerName(), screen.playerRank());
        if (choice == kAttractionFinanceItem)
            screen.attractionFinance().open();
        // The park's messages, one at a time; once the bankruptcy's letter
        // is put away, the park's over.
        screen.takeMessages(park);
        if ((park.bankrupt() || park.fired()) && !screen.messagesWaiting())
            return true;
        screen.hud().setResearchLab(park.hasResearchLab());
        screen.hud().setParkOpen(park.parkOpen());
        if (choice == kCloseParkItem)
            park.setParkOpen(!park.parkOpen());
        // Locate Staff: the camera to each in turn.
        if (choice == kListAttractionsItem)
            screen.attractionList().open();
        if (choice == kVisitorStatisticsItem)
            screen.visitorStats().open();
        if (choice == kListVisitorsItem)
            screen.visitorList().open();
        if (choice == kParkStatisticsItem)
            screen.parkStats().open();
        const Park::Cell cameraCell{int(std::floor(camera.target[0] / Park::kCellUnits)),
                                    int(std::floor(camera.target[2] / Park::kCellUnits))};
        if (choice == kParkMapItem)
            screen.parkMap().open(cameraCell);
        if (choice == kOverviewMapItem)
            screen.openOverviewMap(park);
        if (choice == kVisitorOpinionItem)
            screen.parkMap().open(cameraCell, ParkMapWindow::Mode::kOpinion);
        if (choice == kParkAwardsItem)
            screen.awards().open(screen.parkName(park), screen.takeNewestAward());
        if (choice == ParkHud::kMessageCenterItem) {
            screen.messageCenter().open();
            screen.markRead();
        }
        // Locate Visitors: the camera to each in the park in turn.
        if (choice == kLocateVisitorsItem) {
            std::vector<const Park::Visitor *> in;
            for (const Park::Visitor &v : park.visitorsAbout())
                if (v.inPark)
                    in.push_back(&v);
            if (!in.empty()) {
                locatedVisitor = (locatedVisitor + 1) % in.size();
                camera.target = {in[locatedVisitor]->x, 0, in[locatedVisitor]->z};
            }
        }
        // The game's menu, and saving and loading from it, stop the park's
        // clock; so does the tip, as the recording's date and money stand
        // while it shows (ch013 55:00 to 55:08).
        park.setPaused(screen.gameMenu().isOpen() || screen.saveLoad().isOpen() || screen.optionsWindow().isOpen() ||
                       screen.tipWindow().isOpen());
        if (choice == kLocateStaffItem && !park.staff().empty()) {
            located = (located + 1) % park.staff().size();
            const Park::StaffMember &m = park.staff()[located];
            camera.target = {m.x, 0, m.z};
        }
        // A new mission's briefing shows of itself, once the messages are read.
        if (park.mission().number != shownMission && !screen.messagesWaiting()) {
            shownMission = park.mission().number;
            wantObjectives = wantObjectives || shownMission >= 0;
        }
        const bool challenges = choice == kChallengesItem;
        if (challenges)
            screen.advisor().cue(Advisor::Cue::kChallenges);
        if ((choice == ParkHud::kObjectivesItem || challenges || std::exchange(wantObjectives, false)) &&
            showObjectives) {
            park.setPaused(true);
            const ParkScreen::Camera now = camera;
            const bool open = showObjectives([&](Surface &s) { screen.draw(s, rasterizer, park, now); }, challenges);
            park.setPaused(false);
            last = sys.getMillis();
            if (!open)
                return false;
        }
        // The advisor's first words on each.
        if (screen.buyWindow().isOpen())
            screen.advisor().cue(Advisor::Cue::kBuyWindow);
        if (screen.visitorStats().isOpen())
            screen.advisor().cue(Advisor::Cue::kVisitorStats);
        if (screen.researchLab().isOpen())
            screen.advisor().cue(Advisor::Cue::kResearchLab);
        if (screen.hud().tool() == ParkHud::Tool::kPath)
            screen.advisor().cue(Advisor::Cue::kPathTool);
        if (placing)
            screen.advisor().cue(Advisor::Cue::kPlacing);
        if (screen.attractionWindow().isOpen() && screen.attractionWindow().object() < park.objects().size()) {
            const Attractions::Attraction *a =
                park.attractions().find(park.objects()[screen.attractionWindow().object()].id);
            if (a && a->kind == Attractions::Kind::kRide)
                screen.advisor().cue(Advisor::Cue::kRideWindow);
            else if (a && a->kind == Attractions::Kind::kSideshow)
                screen.advisor().cue(Advisor::Cue::kSideshowWindow);
            else if (a && a->kind == Attractions::Kind::kShop)
                screen.advisor().cue(Advisor::Cue::kShopWindow);
        }
        if (screen.staffWindow().isOpen())
            screen.advisor().cue(Advisor::Cue::kStaffWindow);
        if (screen.renameWindow().isOpen())
            screen.advisor().cue(Advisor::Cue::kRenameWindow);
        if (screen.messageCenter().isOpen())
            screen.advisor().cue(Advisor::Cue::kMessageCenter);
        if (screen.awards().isOpen())
            screen.advisor().cue(Advisor::Cue::kParkAwards);
        if (screen.buyWindow().isOpen() && screen.buyWindow().kind() == Attractions::Kind::kFacility)
            screen.advisor().cue(Advisor::Cue::kBuyFacility);
        if (screen.hud().tool() != ParkHud::Tool::kPath)
            pathStart.reset();
        Park::Cell under;
        std::optional<Park::Footprint> footprint;
        bool fits = false;
        if (placing && !screen.hud().covers(mouseX, mouseY) && screen.cellAt(camera, mouseX, mouseY, under)) {
            footprint = Park::footprint(placing->shape, under, placingAngle);
            fits = park.canPlace(*footprint) && park.cash() >= placing->price &&
                   (!placing->photo || park.photoRideNear(*footprint) >= 0);
        }
        // A patrol area being set shows as the footprint does, from its
        // first corner to the cell under the mouse.
        if (patrolling && patrolCorner && screen.cellAt(camera, mouseX, mouseY, under)) {
            Park::Footprint area;
            for (int y = std::min(patrolCorner->y, under.y); y <= std::max(patrolCorner->y, under.y); ++y)
                for (int x = std::min(patrolCorner->x, under.x); x <= std::max(patrolCorner->x, under.x); ++x)
                    area.cells.push_back({x, y});
            footprint = std::move(area);
            fits = true;
        }
        screen.setPlacement(std::move(footprint), fits, placing ? placing->price : -1);
        std::vector<Park::Cell> preview;
        std::optional<Park::Queue> queuePreview;
        if (!placing && (screen.hud().tool() == ParkHud::Tool::kPath || queueLaying >= 0) &&
            !screen.hud().covers(mouseX, mouseY) && screen.cellAt(camera, mouseX, mouseY, under)) {
            if (queueLaying >= 0)
                queuePreview = park.queueWith(queueLaying, Park::pathRun(queueEnd(queueLaying), under));
            else
                preview = pathStart ? Park::pathRun(*pathStart, under) : std::vector<Park::Cell>{under};
        }
        // What the length being laid would cost, under the money, as for
        // something placed: its new cells' (the second recording's § 10 a
        // cell of path, § 25 of a line, § 0 over path already laid).
        if (queuePreview) {
            const Park::Queue &now = park.queues()[size_t(queueLaying)];
            screen.setPrice(int(queuePreview->cells.size() - std::min(queuePreview->cells.size(), now.cells.size())) *
                            park.queueCost());
        } else if (!preview.empty()) {
            const auto fresh = std::count_if(preview.begin(), preview.end(), [&](const Park::Cell &c) {
                return park.ground(c) == Park::Ground::kOpen;
            });
            screen.setPrice(int(fresh) * park.pathCost());
        }
        screen.setPathPreview(std::move(preview));
        if (holding && !screen.hud().covers(mouseX, mouseY) && screen.cellAt(camera, mouseX, mouseY, under))
            screen.setHeld(ParkScreen::Held{holding->first, under, mouseX, mouseY});
        else
            screen.setHeld({});
        // A tooltip: a window's button or tab under the pointer; else, over
        // the park, what the way of building in use says, or with the
        // pointer, what's there. The HUD's buttons show their own.
        {
            const Tooltip &tips = screen.hud().tooltip();
            std::string tip;
            if (screen.windowOpen() || screen.buyWindow().isOpen() || screen.hireWindow().isOpen()) {
                const std::optional<uint32_t> help = screen.buyWindow().isOpen() ? BuyWindow::tipAt(mouseX, mouseY)
                                                     : screen.hireWindow().isOpen()
                                                         ? HireWindow::tipAt(mouseX, mouseY)
                                                         : screen.kit().tipAt(mouseX, mouseY);
                if (help)
                    tip = tips.help(*help);
            } else if (!screen.hud().covers(mouseX, mouseY) && !screen.hud().menuOpen()) {
                const ParkHud::Tool tool = screen.hud().tool();
                if (placing)
                    tip = tips.help(kPlacingTip);
                else if (trackLaying >= 0)
                    tip = tips.help(kTrackTip);
                else if (queueLaying >= 0)
                    tip = tips.help(kLineTip);
                else if (tool == ParkHud::Tool::kPath)
                    tip = tips.help(kPathTip);
                else if (tool == ParkHud::Tool::kPointer && !patrolling)
                    tip = screen.tipAt(park, camera, mouseX, mouseY);
            }
            screen.setTip(std::move(tip), mouseX, mouseY, sys.getMillis());
        }
        screen.setQueuePreview(std::move(queuePreview));

        // The arrows move along the ground as the camera faces; farther
        // out, faster.
        const float pan = kPanPerSecond * seconds * camera.distance / kStartDistance;
        const float forward = (held.count(key::kUp) ? 1.0f : 0.0f) - (held.count(key::kDown) ? 1.0f : 0.0f);
        const float sideways = (held.count(key::kRight) ? 1.0f : 0.0f) - (held.count(key::kLeft) ? 1.0f : 0.0f);
        camera.target[0] += pan * (forward * std::sin(camera.yaw) + sideways * std::cos(camera.yaw));
        camera.target[2] += pan * (forward * std::cos(camera.yaw) - sideways * std::sin(camera.yaw));
        // Follow: the camera kept over them till it's moved some other way
        // or they're gone (guessed).
        if (following) {
            const Park::StaffMember *m = park.staffMember(following);
            if (!m || camera.target != followedAt)
                following = 0;
            else
                camera.target = followedAt = {m->x, 0, m->z};
        }
        // The compass's buttons as Q, E, Page Up and Page Down, while held.
        const ParkHud &hud = screen.hud();
        const bool turnLeft = held.count('q') || hud.held(ParkHud::CompassButton::kTurnLeft);
        const bool turnRight = held.count('e') || hud.held(ParkHud::CompassButton::kTurnRight);
        camera.yaw += kTurnPerSecond * seconds * ((turnRight ? 1.0f : 0.0f) - (turnLeft ? 1.0f : 0.0f));
        if (held.count(key::kPageUp) || hud.held(ParkHud::CompassButton::kZoomIn))
            camera.distance /= std::pow(kZoomPerSecond, seconds);
        if (held.count(key::kPageDown) || hud.held(ParkHud::CompassButton::kZoomOut))
            camera.distance *= std::pow(kZoomPerSecond, seconds);
        camera.distance = std::clamp(camera.distance, kNearest, kFarthest);

        const auto eye = riding >= 0 ? screen.rideEye(park, size_t(riding), surface.w, surface.h) : std::nullopt;
        if (riding >= 0 && !eye)
            riding = -1;
        if (now < staticUntil)
            drawStatic(surface, uint32_t(now));
        else if (eye)
            screen.drawRide(surface, rasterizer, park, *eye);
        else
            screen.draw(surface, rasterizer, park, camera);
        sys.updateScreen(surface);
        sys.delayMillis(kFrameMillis);
    }
}

} // namespace reluva::tpw
