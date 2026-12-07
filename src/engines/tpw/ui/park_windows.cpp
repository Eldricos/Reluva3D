// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The park's smaller windows. The attraction's is measured on the
// recording's at 11:18, its menu on the one at 11:16, at 640 × 480; the
// others, which the recording doesn't open, are laid out in their style
// (docs/engines/tpw/games/simcoaster/systems/staff.md#the-windows).

#include "engines/tpw/ui/park_windows.h"

#include "engines/tpw/game_files.h"
#include "engines/tpw/textures.h"
#include "engines/tpw/ui/sprites.h"
#include "engines/tpw/ui/text.h"

#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>

namespace reluva::tpw {

namespace {

constexpr Color kWhite{255, 255, 255};
constexpr Color kChosenRow{106, 125, 150};
constexpr Color kMenuTitle{236, 253, 255};
constexpr Color kMenuItem{166, 193, 218};
constexpr Color kMenuItemLit{255, 255, 255};
// An item that doesn't apply, darker than the panel: the second
// recording's "Cancel called engineer" (ch011 24:59, ch013 1:10), as the
// HUD menus' greyed items.
constexpr Color kMenuItemGreyed{40, 80, 115};

constexpr std::array<const char *, 11> kButtonModels{
    "ui/b_minus.MD2",   "ui/b_plus.MD2",  "ui/b_door.MD2",   "ui/b_fire.MD2",    "ui/b_train.MD2",  "ui/b_okay.MD2",
    "ui/mb_cancel.MD2", "ui/b_close.MD2", "ui/b_arleft.MD2", "ui/b_arright.MD2", "ui/b_options.MD2"};
constexpr std::array<const char *, Park::kStaffKinds> kTabModels{"ui/tab_sengnr.MD2",    "ui/tab_scleaner.MD2",
                                                                 "ui/tab_sgardenr.MD2",  "ui/tab_sguard.MD2",
                                                                 "ui/tab_sentertnr.MD2", "ui/tab_sscientst.MD2"};

// UITEXT's strings.
constexpr uint32_t kUsersText = 117;
constexpr uint32_t kExcitementText = 118;
constexpr uint32_t kReliabilityText = 119;
constexpr uint32_t kRepairText = 120;
constexpr uint32_t kRemainingLifeText = 121;
constexpr uint32_t kSatisfactionText = 122;
constexpr uint32_t kRunningCostText = 123;
constexpr uint32_t kScrapText = 124;
constexpr uint32_t kCustomersText = 128;
constexpr uint32_t kEntryPriceText = 428;
constexpr uint32_t kSalePriceText = 135;
constexpr uint32_t kGamePriceText = 143;
constexpr uint32_t kParkEntryText = 189;
constexpr uint32_t kCapacityText = 148;
constexpr uint32_t kEmployedText = 190;
constexpr uint32_t kWageText = 191;
constexpr uint32_t kStatusText = 192;
constexpr uint32_t kExperienceText = 193;
constexpr uint32_t kEnergyText = 194;
constexpr uint32_t kHappinessText = 195;
constexpr uint32_t kMotivationText = 196;
constexpr uint32_t kAgencyText = 197;
constexpr uint32_t kFirstAgencyText = 110;
constexpr uint32_t kSpecialAbilityText = 198;
constexpr uint32_t kNoAbilityText = 36;
constexpr uint32_t kOneDayText = 945;
constexpr uint32_t kDaysText = 946;
constexpr uint32_t kTrainingRoomText = 226;
constexpr std::array<uint32_t, 4> kTrainingColumns{227, 228, 229, 230};
constexpr uint32_t kNoneTrainingText = 231;
constexpr uint32_t kDropAbilityText = 706;
constexpr uint32_t kEnRouteText = 933;
constexpr uint32_t kTrainedPercentText = 934;
constexpr std::array<uint32_t, 6> kListColumns{234, 698, 235, 697, 237, 163};
constexpr uint32_t kListStatusText = 206;
constexpr uint32_t kAverageHappinessText = 238;
// "Engineers' Happiness" and the rest, by Park::StaffKind.
constexpr std::array<uint32_t, Park::kStaffKinds> kKindHappinessText{240, 239, 244, 241, 242, 243};
// "All Engineers" and the rest, by Park::StaffKind.
constexpr std::array<uint32_t, Park::kStaffKinds> kAllOfKindText{250, 245, 248, 246, 247, 249};
// Each kind's wage's label, by Park::StaffKind.
constexpr std::array<uint32_t, Park::kStaffKinds> kWageLabels{265, 266, 267, 268, 269, 270};
constexpr uint32_t kDemandTitle = 251;
constexpr uint32_t kOfferText = 252;
constexpr uint32_t kDemandText = 253;
constexpr uint32_t kResultTitle = 254;
constexpr uint32_t kAcceptedText = 255;
constexpr uint32_t kStaysText = 256;
constexpr uint32_t kRefusedText = 257;
constexpr uint32_t kAcceptDemandText = 258;
constexpr uint32_t kLetGoText = 259;
constexpr uint32_t kFinanceTitle = 260;
constexpr uint32_t kAdjustmentText = 261;
constexpr uint32_t kSetToText = 262; // then $ change, % change
constexpr uint32_t kStaffListTitle = 829;

// The right-click menu: its title's line, then a line an item.
constexpr int kMenuWidth = 150;
constexpr int kMenuHead = 36;
constexpr int kMenuLine = 16;
constexpr int kMenuIndent = 6;
constexpr int kMenuTitleY = 6;

// The attraction's window, as the second recording's (ch013 1:05:18,
// ch011 25:03): its model turning, its level under it; its ratings and
// accounts; a ride's sliders down the right, speed and capacity in a
// slideboxh2 with a bar green to the level's red line and red past it,
// cycles or duration in a slideboxh; its price in a varibox; the weather
// it's more or less wanted in under the model; the door with its lights,
// the arrows, the tick and the cross.
constexpr ScreenRect kAttractionWindow{90, 62, 515, 296};
constexpr int kTitleX = 118;
constexpr int kTitleY = 69;
constexpr ScreenRect kPreview{105, 103, 127, 127};
constexpr int kUpgradeLineY = 214;
// An engineer's job, on the striped panel over the model (ch012 13:54,
// 14:17): its two lines in blue, about its middle.
constexpr int kJobPanelW = 165;
constexpr int kJobPanelH = 58;
constexpr int kJobLineY = 20; // within the panel
constexpr int kJobLine = 12;
constexpr Color kJobText{80, 96, 184};
constexpr uint32_t kUpgradeJobText = 879; // then waiting, on strike, none, in progress
constexpr uint32_t kRepairJobText = 891;
// While the park's closed, the panel says so in one pale line about its
// middle (ch004 0:50).
constexpr uint32_t kParkClosedText = 979;
constexpr Color kClosedText{215, 215, 215};
constexpr ScreenRect kStats{242, 104, 213, 138};
constexpr int kStatX = 250;
constexpr int kStatY = 112;
constexpr int kStatLine = 16;
constexpr int kValueX = 372;
constexpr int kBarWidth = 75;
constexpr ScreenRect kPriceBox{285, 250, 128, 56};
constexpr int kPriceValueY = 13; // within the box: the blue field's text, and the label's in the strip below
constexpr int kPriceLabelY = 36;
constexpr std::array<ScreenRect, 3> kRideSliders{{{465, 101, 128, 62}, {465, 176, 128, 62}, {465, 250, 128, 56}}};
constexpr ScreenRect kRedLineBar{8, 4, 106, 6}; // within a slideboxh2
constexpr int kBarredTrackY = 25;               // the track's middle within a slideboxh2, and a slideboxh
constexpr int kPlainTrackY = 15;
constexpr int kBarredLabelY = 44;
constexpr int kPlainLabelY = 36;
constexpr ScreenRect kWeatherIcon{98, 234, 32, 32};
constexpr int kWeatherStep = 71;
constexpr uint32_t kSpeedText = 932;
constexpr uint32_t kCapacityLineText = 936;
constexpr uint32_t kSecondText = 937;
constexpr uint32_t kSecondsText = 938;
constexpr uint32_t kCyclesText = 940;
// The most cycles a ride counts in: Rides.sam's MaxDuration, which the
// recording's rides on its 1 to 10 show as "Cycles : 3" (inferred); the
// others' durations in seconds.
constexpr int kMostCycles = 10;
constexpr uint32_t kGreenZoneTip = 274;
constexpr uint32_t kRedZoneTip = 275;
constexpr Color kSliderGreen{40, 170, 60};
constexpr Color kSliderRed{190, 40, 30};

// A shop's window, as the second recording's (ch006 5:55): its stats
// (UITEXT 128, 132, 131, 133, 129, 17), customers as "{1} of {2}" (968);
// its sliders down the right, each a slideboxh with − and + either side
// of its track, the knob b_hscroller, its label in the box's strip; a
// cross by the tick.
constexpr uint32_t kShopCustomersText = 128;
constexpr uint32_t kShopSatisfactionText = 132;
constexpr uint32_t kShopRunningText = 131;
constexpr uint32_t kShopScrapText = 133;
constexpr uint32_t kCostOfGoodsText = 129;
constexpr uint32_t kValueForMoneyText = 17;
constexpr uint32_t kOneOfTwoText = 968;
constexpr uint32_t kQualityText = 134;
constexpr uint32_t kPortionText = 130;
constexpr ScreenRect kShopSlider{462, 104, 128, 56};
constexpr int kShopSliderStep = 60;
constexpr ScreenRect kShopSliderMinus{3, 5, 20, 20}; // within its box
constexpr ScreenRect kShopSliderPlus{105, 5, 20, 20};
constexpr int kKnobLeast = 31; // the knob's middle at either end, within its box
constexpr int kKnobMost = 97;
constexpr int kKnobW = 14;
constexpr int kKnobH = 28;
constexpr int kShopLabelY = 36;
constexpr int kShopStep = 5; // what − and + move a slider (guessed)
constexpr ScreenRect kAttractionCancel{561, 316, 28, 28};

ScreenRect within(const ScreenRect &box, const ScreenRect &r) {
    return {box.x + r.x, box.y + r.y, r.w, r.h};
}

// The tick box applying its settings to all of its kind, under its price
// in a bar of its own, and its label by what it is (the second
// recording's shop, ch006 5:55).
constexpr ScreenRect kApplyAllBar{296, 303, 210, 30};
constexpr ScreenRect kApplyAllBox{304, 310, 16, 16};
constexpr int kApplyAllLabelX = 328;
constexpr uint32_t kApplyShopsText = 70;
constexpr uint32_t kApplySideshowsText = 71;
constexpr uint32_t kApplyBathroomsText = 72;
constexpr uint32_t kApplyInfoKiosksText = 73;
constexpr uint32_t kApplyPhotoKiosksText = 74;
constexpr size_t kTickEmpty = 0; // checkbox2's
constexpr size_t kTicked = 3;

// 0 for a ride, which has none; an info kiosk is a facility whose ShopType is 0.
uint32_t applyAllText(const Attractions::Attraction &a) {
    if (a.photo)
        return kApplyPhotoKiosksText;
    if (a.relief)
        return kApplyBathroomsText;
    switch (a.kind) {
    case Attractions::Kind::kShop:
        return kApplyShopsText;
    case Attractions::Kind::kSideshow:
        return kApplySideshowsText;
    case Attractions::Kind::kFacility:
        return a.shopType == 0 ? kApplyInfoKiosksText : 0;
    default:
        return 0;
    }
}

// The tick within its bar.
ScreenRect tickIn(const ScreenRect &bar) {
    return {bar.x + kApplyAllBox.x - kApplyAllBar.x, bar.y + kApplyAllBox.y - kApplyAllBar.y, kApplyAllBox.w,
            kApplyAllBox.h};
}

void applyAllBox(Surface &screen, const WindowKit &kit, bool ticked, const std::string &label,
                 const ScreenRect &bar = kApplyAllBar) {
    kit.piece(screen, "!f_plain", 0, bar);
    const ScreenRect box = tickIn(bar);
    kit.piece(screen, "checkbox2", ticked ? kTicked : kTickEmpty, box);
    kit.text(screen, box.x + kApplyAllLabelX - kApplyAllBox.x, box.y + 4, label);
}

// A ride's slider's box, its track's middle and its knob's place.
ScreenRect rideSlider(size_t setting) {
    return kRideSliders[setting];
}

int trackY(size_t setting) {
    return rideSlider(setting).y + (setting < 2 ? kBarredTrackY : kPlainTrackY);
}

constexpr uint32_t kNotUpgradedText = 37;
constexpr uint32_t kUpgradedText = 38;
constexpr ScreenRect kAttractionMinus{288, 257, 20, 20};
constexpr ScreenRect kAttractionPlus{389, 257, 20, 20};
constexpr ScreenRect kAttractionDoor{106, 298, 64, 48}; // its lights within it
constexpr ScreenRect kAttractionMenu{176, 316, 32, 32}; // the notes button, opening its menu (ch013 1:07)
constexpr ScreenRect kAttractionPrevious{214, 316, 32, 32};
constexpr ScreenRect kAttractionNext{248, 316, 32, 32};
constexpr ScreenRect kAttractionOk{526, 316, 28, 28};
constexpr ScreenRect kAttractionClose{568, 64, 26, 26};

// What moves between the attraction window and a photo kiosk's smaller
// one, as the second recording's (ch013 58:12): quality its one slider,
// beside the price.
struct Layout {
    ScreenRect window;
    ScreenRect close;
    ScreenRect preview;
    ScreenRect stats;
    int statX;
    int statY;
    int valueX;
    ScreenRect price;
    ScreenRect minus;
    ScreenRect plus;
    ScreenRect slider;
    ScreenRect door;
    ScreenRect menu;
    ScreenRect previous;
    ScreenRect next;
    ScreenRect ok;
    ScreenRect cancel;
    ScreenRect applyBar;
};

constexpr Layout kAttractionLayout{
    .window = kAttractionWindow,
    .close = kAttractionClose,
    .preview = kPreview,
    .stats = kStats,
    .statX = kStatX,
    .statY = kStatY,
    .valueX = kValueX,
    .price = kPriceBox,
    .minus = kAttractionMinus,
    .plus = kAttractionPlus,
    .slider = kShopSlider,
    .door = kAttractionDoor,
    .menu = kAttractionMenu,
    .previous = kAttractionPrevious,
    .next = kAttractionNext,
    .ok = kAttractionOk,
    .cancel = kAttractionCancel,
    .applyBar = kApplyAllBar,
};
constexpr Layout kPhotoLayout{
    .window = {100, 71, 495, 278},
    .close = {552, 73, 26, 26},
    .preview = {139, 112, 128, 128},
    .stats = {299, 112, 214, 109},
    .statX = 307,
    .statY = 123,
    .valueX = 429,
    .price = {299, 235, 128, 56},
    .minus = {302, 242, 20, 20},
    .plus = {403, 242, 20, 20},
    .slider = {437, 235, 128, 56},
    .door = {115, 286, 64, 48},
    .menu = {186, 303, 32, 32},
    .previous = {224, 303, 32, 32},
    .next = {258, 303, 32, 32},
    .ok = {515, 306, 28, 28},
    .cancel = {550, 306, 28, 28},
    .applyBar = {299, 305, 210, 30},
};

const Layout &layoutOf(bool photo) {
    return photo ? kPhotoLayout : kAttractionLayout;
}

ScreenRect shopSlider(size_t setting, const Layout &l) {
    return {l.slider.x, l.slider.y + int(setting) * kShopSliderStep, l.slider.w, l.slider.h};
}

// The gates' window, the staff member's and the rest: in the attraction
// window's style (guessed).
constexpr ScreenRect kGateWindow{170, 150, 300, 160};
constexpr ScreenRect kGatePriceBox{258, 195, 124, 50};
constexpr ScreenRect kGateMinus{262, 202, 18, 18};
constexpr ScreenRect kGatePlus{360, 202, 18, 18};
constexpr ScreenRect kGateDoor{196, 262, 36, 36};
constexpr ScreenRect kGateOk{420, 268, 28, 28};
constexpr ScreenRect kGateClose{440, 154, 26, 26};

// A member of staff's window, as the second recording's at ch010 2:10.
constexpr ScreenRect kStaffWindow{137, 67, 422, 286};
constexpr ScreenRect kStaffPreview{171, 108, 88, 79};
constexpr ScreenRect kStaffWagePanel{150, 193, 127, 54};
constexpr ScreenRect kStaffMinus{154, 201, 18, 18};
constexpr ScreenRect kStaffWage{175, 203, 78, 14};
constexpr ScreenRect kStaffPlus{256, 201, 18, 18};
constexpr ScreenRect kStaffWageLabel{155, 227, 118, 14};
constexpr Color kStaffWageColour{30, 100, 220};
constexpr ScreenRect kStaffStats{285, 109, 258, 136};
constexpr int kStaffLabelX = 291;
constexpr int kStaffValueX = 435;
constexpr int kStaffStatY = 116;
constexpr int kStaffBarWidth = 103;
constexpr ScreenRect kStaffThought{231, 260, 234, 39};
constexpr ScreenRect kStaffThoughtBar{278, 270, 180, 17};
constexpr ScreenRect kStaffMenu{152, 310, 30, 30};
constexpr ScreenRect kStaffPrevious{190, 310, 30, 30};
constexpr ScreenRect kStaffNext{223, 310, 30, 30};
constexpr ScreenRect kStaffOk{480, 310, 30, 30};
constexpr ScreenRect kStaffCancel{515, 310, 30, 30};
constexpr ScreenRect kStaffClose{520, 69, 22, 22};

// List All Staff, as the second recording's at ch008 4:12.
constexpr ScreenRect kListWindow{63, 25, 570, 368};
constexpr ScreenRect kListClose{594, 27, 22, 22};
constexpr int kListTabX = 102;
constexpr int kListTabY = 60;
constexpr int kTabWidth = 42;
constexpr int kTabHeight = 48;
constexpr ScreenRect kListPage{73, 105, 550, 210};
// Name, experience, monthly wage, ability, happiness, energy.
constexpr std::array<ScreenRect, 6> kListColumnRects{{{92, 123, 77, 32},
                                                      {172, 123, 78, 32},
                                                      {253, 123, 77, 32},
                                                      {334, 123, 78, 32},
                                                      {415, 123, 78, 32},
                                                      {497, 123, 78, 32}}};
constexpr ScreenRect kListFrame{89, 159, 490, 142};
constexpr int kListRowY = 161;
constexpr int kListBarWidth = 64;
constexpr ScreenRect kListSummary{216, 325, 263, 60};
constexpr int kListSummaryValueX = 369;
constexpr int kListSummaryBarWidth = 105;
constexpr ScreenRect kListOk{556, 355, 30, 30};
constexpr ScreenRect kListCancel{590, 355, 30, 30};
constexpr int kRowHeight = 13;

// The Training Room, as the second recording's at ch008 3:56 and 4:04.
constexpr ScreenRect kTrainingWindow{83, 99, 527, 221};
constexpr ScreenRect kTrainingClose{570, 102, 22, 22};
constexpr ScreenRect kTrainingPage{100, 140, 497, 130};
// Name, type, ability to learn and progress: the labels' middles and the
// rows' boxes.
constexpr std::array<int, 4> kTrainingLabelX{159, 264, 387, 510};
constexpr int kTrainingLabelY = 150;
// The Training Room's column labels, in the titles' font.
constexpr Color kPanelLabel{236, 253, 255};
constexpr std::array<ScreenRect, 4> kTrainingBoxes{
    {{107, 175, 103, 22}, {214, 175, 102, 22}, {320, 175, 137, 22}, {459, 175, 103, 22}}};
constexpr ScreenRect kTrainingArrow{434, 177, 21, 19};
constexpr ScreenRect kTrainingRecall{568, 175, 22, 22};
constexpr int kTrainingRowStep = 32;
constexpr ScreenRect kTrainingAdd{100, 276, 30, 30};
constexpr ScreenRect kTrainingCancel{566, 276, 30, 30};
// The drop-down: its panel, its "Ability" header, its list.
constexpr ScreenRect kDropPanel{460, 241, 107, 152};
constexpr ScreenRect kDropHeader{471, 248, 84, 30};
constexpr ScreenRect kDropList{467, 285, 93, 101};

// Financial Controls For Staff, as the second recording's at ch012 1:31:
// the adjustment's three buttons in a panel above two rows of three wage
// boxes, each with its tick box to the left.
constexpr ScreenRect kFinanceWindow{89, 72, 515, 290};
constexpr ScreenRect kFinanceHelp{530, 75, 26, 26};
constexpr ScreenRect kFinanceClose{560, 75, 26, 26};
constexpr ScreenRect kFinanceHowPanel{225, 114, 258, 53};
constexpr int kFinanceHowTextY = 117;
constexpr ScreenRect kFinanceHow{231, 137, 78, 23}; // % change; $ change and set to after it
constexpr int kFinanceHowStep = 84;
constexpr ScreenRect kFinanceBox{134, 174, 128, 56}; // the engineers'; the others by row and column
constexpr int kFinanceColumnStep = 162;
constexpr int kFinanceRowStep = 64;
constexpr ScreenRect kFinanceOk{521, 303, 28, 28};
constexpr ScreenRect kFinanceCancel{557, 303, 28, 28};
constexpr Color kFinanceHowText{190, 214, 236};
constexpr size_t kLongestAmount = 6; // digits

// Buy upgrade, as the second recording's at ch009 1:08.
constexpr ScreenRect kUpgradeWindow{170, 85, 353, 251};
constexpr ScreenRect kUpgradeClose{485, 88, 22, 22};
constexpr ScreenRect kUpgradePage{193, 123, 308, 162};
constexpr ScreenRect kUpgradeNameHeader{204, 133, 181, 32};
constexpr ScreenRect kUpgradePriceHeader{389, 133, 70, 32};
constexpr ScreenRect kUpgradeList{200, 172, 262, 107};
constexpr ScreenRect kUpgradeOk{438, 292, 30, 30};
constexpr ScreenRect kUpgradeCancel{473, 292, 30, 30};
constexpr uint32_t kBuyUpgradeText = 529;
constexpr uint32_t kUpgradeNameText = 12;
constexpr uint32_t kUpgradePriceText = 277;

// A wage demand, as the second recording's at ch009 0:42.
constexpr ScreenRect kDemandWindow{142, 59, 411, 301};
constexpr ScreenRect kDemandClose{514, 62, 22, 22};
constexpr ScreenRect kDemandPortrait{189, 99, 89, 81};
constexpr ScreenRect kDemandName{170, 191, 127, 21};
constexpr ScreenRect kDemandTextFrame{305, 99, 222, 81};
constexpr ScreenRect kDemandStats{305, 188, 222, 123};
constexpr int kDemandLabelX = 312;
constexpr int kDemandValueX = 424;
constexpr int kDemandStatY = 197;
constexpr int kDemandBarWidth = 97;
constexpr ScreenRect kDemandOfferPanel{170, 257, 127, 55};
constexpr ScreenRect kDemandMinus{173, 265, 18, 18};
constexpr ScreenRect kDemandOffer{195, 268, 76, 13};
constexpr ScreenRect kDemandPlus{274, 265, 18, 18};
constexpr ScreenRect kDemandOfferLabel{175, 290, 117, 15};
constexpr ScreenRect kDemandOk{460, 318, 30, 30};
constexpr ScreenRect kDemandCancel{496, 318, 30, 30};
// Refused: accept the demand or let them go, under what they say.
constexpr ScreenRect kDemandAccept{312, 152, 102, 22};
constexpr ScreenRect kDemandLetGo{418, 152, 102, 22};

constexpr float kTurnPerSecond = 0.6f;
constexpr int kInset = 5;
constexpr uint32_t kSpriteTurnMillis = 400;

bool isClick(const Event &ev) {
    return WindowKit::isClick(ev);
}

// The control under the mouse, of those given.
template<typename Control, size_t N>
Control under(const Event &ev, const std::array<std::pair<Control, ScreenRect>, N> &controls) {
    for (const auto &[c, r] : controls)
        if (r.contains(ev.mouseX, ev.mouseY))
            return c;
    return Control::kNone;
}

void fill(Surface &s, const ScreenRect &r, Color c) {
    WindowKit::fill(s, r, c);
}

std::string money(int amount) {
    return WindowKit::money(amount);
}

// A price box: its label under, the amount between − and +.
void priceBox(Surface &screen, const WindowKit &kit, const ScreenRect &box, const ScreenRect &minus,
              const ScreenRect &plus, int amount, const std::string &label, bool minusLit, bool plusLit) {
    kit.piece(screen, "varibox", 0, box);
    kit.button(screen, WindowKit::Button::kMinus, minus, minusLit ? WindowKit::kLit : WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kPlus, plus, plusLit ? WindowKit::kLit : WindowKit::kPlain);
    const std::string value = money(amount);
    kit.text(screen, box.x + (box.w - kit.textWidth(value)) / 2, box.y + kPriceValueY * box.h / kPriceBox.h, value);
    kit.text(screen, box.x + (box.w - kit.textWidth(label)) / 2, box.y + kPriceLabelY * box.h / kPriceBox.h, label);
}

// The price's label by what it is.
uint32_t priceLabel(const Attractions::Attraction &a) {
    switch (a.kind) {
    case Attractions::Kind::kShop:
        return kSalePriceText;
    case Attractions::Kind::kSideshow:
        return kGamePriceText;
    default:
        return kEntryPriceText;
    }
}

} // namespace

Error WindowKit::load(const SearchSet &files) {
    for (auto [model, name] : {std::pair{&_window, "ui/!window_s.MD2"}, std::pair{&_dialog, "ui/!window.MD2"},
                               std::pair{&_frame, "ui/!frame.MD2"}, std::pair{&_header, "ui/!cbut.MD2"},
                               std::pair{&_panel, "ui/!f_plain.MD2"}})
        if (Error err = model->load(files, name))
            return err;
    for (size_t i = 0; i < kButtonModels.size(); ++i)
        if (Error err = _buttons[i].load(files, kButtonModels[i]))
            return err;
    for (size_t i = 0; i < kTabModels.size(); ++i)
        if (Error err = _tabs[i].load(files, kTabModels[i]))
            return err;
    if (Error err = loadPicture(files, "ui/textures/ridestatbar.fsh", _bar))
        return err;
    const std::string language = languageOf(files);
    if (language.empty())
        return Error::fail("no language's folder (Language/<language>/MBToUni.dat)");
    const std::string folder = "Language/" + language + "/";
    std::vector<uint8_t> data;
    if (Error err = files.read(folder + "MBToUni.dat", data))
        return err;
    if (Error err = _characters.parse(data))
        return err;
    for (auto [font, name] : {std::pair{&_titleFont, "TITLEMED"}, std::pair{&_font, "GAME7AA"}})
        if (Error err = readGameFont(files, folder, name, *font))
            return err;
    if (Error err = readStringTable(files, folder, "UITEXT", _characters, _ui))
        return err;
    if (Error err = readStringTable(files, folder, "MONTHS", _characters, _months))
        return err;
    if (Error err = readStringTable(files, folder, "STAFF_TYPES", _characters, _staffTypes))
        return err;
    if (Error err = readStringTable(files, folder, "STAFFSTATES", _characters, _staffStates))
        return err;
    if (Error err = readStringTable(files, folder, "TAG_SYSTEM", _characters, _tags))
        return err;
    if (Error err = readStringTable(files, folder, "LOANNAMES", _characters, _lenders))
        return err;
    if (Error err = readStringTable(files, folder, "OPERATION", _characters, _operations))
        return err;
    if (Error err = readStringTable(files, folder, "INGREDIENT", _characters, _ingredients))
        return err;
    if (Error err = readStringTable(files, folder, "PROMOTIONLEVELS", _characters, _ranks))
        return err;
    if (Error err = readStringTable(files, folder, "OBJECTIVE_COMPLETE", _characters, _objectiveLetters))
        return err;
    if (Error err = readStringTable(files, folder, "KIDSTATES", _characters, _kidStates))
        return err;
    if (Error err = readStringTable(files, folder, "THEMENAMES", _characters, _worlds))
        return err;
    if (Error err = readStringTable(files, folder, "CHALLENGE_TITLES", _characters, _challengeTitles))
        return err;
    if (Error err = readStringTable(files, folder, "ABILITIES", _characters, _abilities))
        return err;
    if (Error err = readStringTable(files, folder, "TOTD", _characters, _totd))
        return err;
    if (Error err = readGameFont(files, folder, "MENUBIG", _menuFont))
        return err;
    if (Error err = readGameFont(files, folder, "TITLESMALL", _smallTitleFont))
        return err;
    if (Error err = readGameFont(files, folder, "GAME9AA", _dialogFont))
        return err;
    // The other windows' tabs and buttons.
    for (const char *name :
         {"tab_vall",      "tab_vchild",    "tab_vadult",   "tab_vsenior", "tab_arides", "tab_asshows", "tab_ashops",
          "tab_afeatures", "tab_afacility", "b_goto",       "b_delete",    "i_boxtick",  "checkbox",    "slideboxh",
          "!slider",       "b_combo",       "staffinlay",   "thoughbox1",  "!tablist",   "!f_plain",    "mapgizmo",
          "mappad",        "comp_zoomin",   "comp_zoomout", "b_help",      "effortslid", "b_vscroller", "effort",
          "atmapgizmo",    "comp_rotatel",  "comp_rotater", "b_hscroller", "checkbox2",  "b_select",    "slideboxh2",
          "varibox",       "clim_sun",      "clim_rain",    "clim_storm",  "clim_snow",  "chev",        "award",
          "awardglow",     "gtick",         "mugshot",      "graphlight",  "b_arup",     "b_ardown"})
        if (Error err = _pieces[name].load(files, std::string("ui/") + name + ".MD2"))
            return err;
    return readStringTable(files, folder, "THOUGHTS", _characters, _thoughts);
}

bool WindowKit::isClick(const Event &ev) {
    return ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft;
}

void WindowKit::fill(Surface &screen, const ScreenRect &r, Color c) {
    for (int y = std::max(0, r.y); y < std::min(screen.h, r.y + r.h); ++y)
        for (int x = std::max(0, r.x); x < std::min(screen.w, r.x + r.w); ++x) {
            uint8_t *p = screen.row(y) + x * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
        }
}

namespace {

constexpr int kGraphRows = 10;
constexpr Color kGridLine{30, 56, 32};
constexpr Color kGridAxis{40, 110, 45};
constexpr Color kGridNumber{64, 170, 64};

} // namespace

void WindowKit::graphGrid(Surface &screen, const ScreenRect &r, int columns) const {
    for (int row = 0; row < kGraphRows; ++row)
        fill(screen, {r.x, r.y + r.h * row / kGraphRows, r.w + 1, 1}, kGridLine);
    for (int column = 1; column <= columns; ++column) {
        const int x = r.x + r.w * column / columns;
        fill(screen, {x, r.y, 1, r.h}, kGridLine);
        const std::string number = std::to_string(column);
        text(screen, x - textWidth(number) / 2, r.y + r.h + 2, number, kGridNumber);
    }
    fill(screen, {r.x, r.y, 1, r.h + 1}, kGridAxis);
    fill(screen, {r.x, r.y + r.h, r.w + 1, 1}, kGridAxis);
}

void WindowKit::graphLine(Surface &screen, const ScreenRect &r, const std::vector<int> &values, int months, int low,
                          int high, Color c) const {
    // In 64 bits: the money's values times the graph's height overflow 32.
    const auto at = [&](size_t i) {
        const int64_t above = int64_t(std::clamp(values[i], low, high)) - low;
        return std::pair{r.x + r.w * int(i) / std::max(1, months),
                         r.y + r.h - int(above * r.h / std::max<int64_t>(1, int64_t(high) - low))};
    };
    for (size_t i = 1; i < values.size(); ++i) {
        const auto [x0, y0] = at(i - 1);
        const auto [x1, y1] = at(i);
        const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
        for (int s = 0; s <= steps; ++s)
            fill(screen, {steps ? x0 + (x1 - x0) * s / steps : x0, steps ? y0 + (y1 - y0) * s / steps : y0, 1, 1}, c);
        fill(screen, {x1 - 1, y1 - 1, 3, 3}, c);
    }
    if (values.size() > 1) {
        const auto [x, y] = at(values.size() - 1);
        const std::string last = std::to_string(values.back());
        text(screen, x - textWidth(last) - 2, y - 9, last, c);
    }
}

// Below nothing, the minus before the sign, as "Cash  -$ {39}" (967) has it.
std::string WindowKit::money(int amount) {
    return (amount < 0 ? "-$ " : "$ ") + std::to_string(std::abs(amount));
}

std::string WindowKit::kidState(uint32_t index, const std::map<int, std::string> &values) const {
    return fillGameString(_kidStates, index, values);
}

void WindowKit::piece(Surface &screen, const std::string &name, size_t mesh, const ScreenRect &r) const {
    if (const auto p = _pieces.find(name); p != _pieces.end())
        drawUiMesh(screen, p->second, mesh, r);
}

void WindowKit::menuText(Surface &screen, int x, int y, const std::string &s, Color c) const {
    drawGameText(screen, _menuFont, _characters, x, y, s, c);
}

void WindowKit::smallTitle(Surface &screen, int x, int y, const std::string &s, Color c) const {
    drawGameText(screen, _smallTitleFont, _characters, x, y, s, c);
}

int WindowKit::smallTitleWidth(const std::string &s) const {
    return gameTextWidth(_smallTitleFont, _characters, s);
}

int WindowKit::menuTextWidth(const std::string &s) const {
    return gameTextWidth(_menuFont, _characters, s);
}

// A promotion's rank fills its {4} ("Promotion to {4}").
std::string WindowKit::messageTitle(const Park::Message &m) const {
    std::map<int, std::string> values = m.values;
    if (m.rank > 0)
        values[4] = rank(m.rank);
    return tag(m.title, values);
}

// A challenge's letters end with its title: "...select the challenge called:".
// A report's figures are set off from its text by a blank line, as the
// annual report's in the second recording (ch012 21:32).
std::vector<std::string> WindowKit::messageText(const Park::Message &m) const {
    std::map<int, std::string> values = m.values;
    if (m.rank > 0)
        values[4] = rank(m.rank);
    std::string text = m.objectiveLetter ? objectiveLetter(int(m.text)) : tag(m.text, values);
    while (!text.empty() && text.back() == '\n')
        text.pop_back();
    std::vector<std::string> out{text};
    for (const Park::Message::Line &line : m.lines) {
        std::string s = tag(line.text, line.values) + (line.suffix ? tag(line.suffix, line.values) : "");
        while (!s.empty() && s.back() == '\n')
            s.pop_back();
        out.push_back(&line == &m.lines.front() ? "\n" + s : s);
    }
    if (m.challenge > 0)
        out.push_back(challengeTitle(m.challenge));
    if (m.signature && m.sender)
        out.push_back("\n" + tag(m.sender) + "\n" + tag(m.sender + 1));
    return out;
}

std::string WindowKit::tag(uint32_t index, const std::map<int, std::string> &values) const {
    return fillGameString(_tags, index, values);
}

void WindowKit::window(Surface &screen, const ScreenRect &r, const std::string &title) const {
    drawUiMesh(screen, _window, 0, r);
    drawGameText(screen, _titleFont, _characters, r.x + kTitleX - kAttractionWindow.x,
                 r.y + kTitleY - kAttractionWindow.y, title, kWhite);
}

namespace {

// The dialog as the Personnel File's, measured on the first recording; the
// second's "FILE ALREADY EXISTS" stands in the same place.
constexpr ScreenRect kDialogWindow{156, 72, 316, 186};
constexpr int kDialogTitleX = 187;
constexpr int kDialogTitleY = 80;
constexpr int kDialogLineY = 149;
constexpr int kDialogLineStep = 13;
constexpr ScreenRect kDialogYes{394, 214, 28, 28};
constexpr ScreenRect kDialogNo{430, 214, 28, 28};
constexpr ScreenRect kDialogClose{430, 74, 25, 25};
constexpr int kDialogDimPercent = 48;
constexpr Color kDialogTextColour{40, 72, 104};

} // namespace

void WindowKit::dialog(Surface &screen, const std::string &text, DialogControl over) const {
    for (int y = 0; y < screen.h; ++y) {
        uint8_t *p = screen.row(y);
        for (int x = 0; x < screen.w * 4; ++x)
            if (x % 4 != 3)
                p[x] = uint8_t(p[x] * kDialogDimPercent / 100);
    }
    drawUiMesh(screen, _dialog, 0, kDialogWindow);
    std::vector<std::string> lines;
    for (size_t at = 0;;) {
        const size_t end = text.find('\n', at);
        lines.push_back(text.substr(at, end == std::string::npos ? std::string::npos : end - at));
        if (end == std::string::npos)
            break;
        at = end + 1;
    }
    drawGameText(screen, _titleFont, _characters, kDialogTitleX, kDialogTitleY, lines.front(), kWhite);
    int y = kDialogLineY;
    for (size_t i = 2; i < lines.size(); ++i, y += kDialogLineStep)
        drawGameText(screen, _dialogFont, _characters,
                     kDialogWindow.x + (kDialogWindow.w - gameTextWidth(_dialogFont, _characters, lines[i])) / 2, y,
                     lines[i], kDialogTextColour);
    const auto state = [&](DialogControl c) { return over == c ? kLit : kPlain; };
    button(screen, Button::kClose, kDialogClose, state(DialogControl::kClose));
    button(screen, Button::kOk, kDialogYes, state(DialogControl::kYes));
    button(screen, Button::kCancel, kDialogNo, state(DialogControl::kNo));
}

ScreenRect WindowKit::dialogPlace(DialogControl control) {
    switch (control) {
    case DialogControl::kYes:
        return kDialogYes;
    case DialogControl::kNo:
        return kDialogNo;
    case DialogControl::kClose:
        return kDialogClose;
    case DialogControl::kNone:
        break;
    }
    return {};
}

WindowKit::DialogControl WindowKit::dialogControl(int x, int y) {
    return kDialogYes.contains(x, y)     ? DialogControl::kYes
           : kDialogNo.contains(x, y)    ? DialogControl::kNo
           : kDialogClose.contains(x, y) ? DialogControl::kClose
                                         : DialogControl::kNone;
}

void WindowKit::frame(Surface &screen, const ScreenRect &r) const {
    drawUiMesh(screen, _frame, 0, r);
}

void WindowKit::panel(Surface &screen, const ScreenRect &r) const {
    drawUiMesh(screen, _panel, 0, r);
}

void WindowKit::title(Surface &screen, int x, int y, const std::string &s, Color c) const {
    drawGameText(screen, _titleFont, _characters, x, y, s, c);
}

std::string WindowKit::staffType(Park::StaffKind kind) const {
    // STAFF_TYPES.str: each kind's name, then its plural; janitors first.
    static constexpr std::array<size_t, Park::kStaffKinds> kTypes{2, 0, 10, 6, 4, 8};
    return _staffTypes.text(kTypes[size_t(kind)]);
}

std::string WindowKit::staffState(const Park::StaffMember &m) const {
    // STAFFSTATES.str: idle, looking for work, working, resting, on strike,
    // picked up, -, researching, training.
    size_t state = 1;
    switch (m.doing) {
    case Park::StaffDoing::kWorking:
        state = m.working || m.target >= 0 || m.chasing ? 2 : 1;
        break;
    // At the obstacle, working; STAFFSTATES has no line of its own for it.
    case Park::StaffDoing::kGoingToClear:
    case Park::StaffDoing::kClearing:
        state = 2;
        break;
    case Park::StaffDoing::kGoingToRest:
    case Park::StaffDoing::kResting:
        state = 3;
        break;
    case Park::StaffDoing::kStriking:
        state = 4;
        break;
    case Park::StaffDoing::kGoingToResearch:
    case Park::StaffDoing::kResearching:
        state = 7;
        break;
    case Park::StaffDoing::kGoingToTrain:
    case Park::StaffDoing::kTraining:
        state = 8;
        break;
    }
    return _staffStates.text(state);
}

std::string WindowKit::date(uint32_t day) const {
    const Park::Date d = Park::dateOf(day);
    const std::string month =
        _months.size() > size_t(d.month) ? _months.text(size_t(d.month)) : std::to_string(d.month + 1);
    return std::to_string(d.day) + "." + month + "." + (d.year % 100 < 10 ? "0" : "") + std::to_string(d.year % 100);
}

void WindowKit::text(Surface &screen, int x, int y, const std::string &s, Color c) const {
    drawGameText(screen, _font, _characters, x, y, s, c);
}

int WindowKit::textWidth(const std::string &s) const {
    return gameTextWidth(_font, _characters, s);
}

int WindowKit::titleWidth(const std::string &s) const {
    return gameTextWidth(_titleFont, _characters, s);
}

std::vector<std::string> WindowKit::wrap(const std::string &s, int width) const {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= s.size()) {
        const size_t end = std::min(s.find('\n', start), s.size());
        std::string line;
        size_t word = start;
        while (word < end) {
            size_t next = s.find(' ', word);
            next = next == std::string::npos || next > end ? end : next;
            const std::string with =
                line.empty() ? s.substr(word, next - word) : line + " " + s.substr(word, next - word);
            if (!line.empty() && textWidth(with) > width) {
                lines.push_back(line);
                line = s.substr(word, next - word);
            } else {
                line = with;
            }
            word = next + 1;
        }
        lines.push_back(line);
        start = end + 1;
    }
    return lines;
}

int WindowKit::paragraph(Surface &screen, int x, int y, int width, const std::string &s) const {
    for (const std::string &line : wrap(s, width)) {
        text(screen, x, y, line);
        y += kLineHeight;
    }
    return y;
}

void WindowKit::bar(Surface &screen, int x, int y, int width, float level, int height) const {
    const int filled = int(std::lround(std::clamp(level, 0.0f, 1.0f) * float(width)));
    for (int dy = 0; dy < height; ++dy)
        for (int dx = 0; dx < width; ++dx) {
            // The picture's top half the fill, red to green; its bottom the empty.
            const uint8_t *src = _bar.pixel(dx * _bar.w / width, dx < filled ? _bar.h / 4 : 3 * _bar.h / 4);
            if (x + dx < 0 || y + dy < 0 || x + dx >= screen.w || y + dy >= screen.h)
                continue;
            std::copy(src, src + 3, screen.row(y + dy) + (x + dx) * 4);
        }
}

// UIHELPTEXT's for each Button: OK "Ok", cancel "Cancel", close
// "Close", the arrows "Previous" and "Next", fire "Fire employee"; the
// others' depend on their window.
constexpr uint32_t kNoTip = UINT32_MAX;
constexpr std::array<uint32_t, 11> kButtonTips{kNoTip, kNoTip, kNoTip, 14, kNoTip, 0, 3, 1, 5, 4, kNoTip};
// The staff tabs': "Show engineers" to "Show scientists", by kind.
constexpr uint32_t kStaffTabTips = 57;

void WindowKit::button(Surface &screen, Button b, const ScreenRect &r, size_t state) const {
    drawUiMesh(screen, _buttons[size_t(b)], state, r);
    if (kButtonTips[size_t(b)] != kNoTip)
        _tips.emplace_back(r, kButtonTips[size_t(b)]);
}

std::optional<uint32_t> WindowKit::tipAt(int x, int y) const {
    for (auto it = _tips.rbegin(); it != _tips.rend(); ++it)
        if (it->first.contains(x, y))
            return it->second;
    return std::nullopt;
}

// Its label centred, a line at a time where it breaks ("Users\nLast Month").
namespace {

constexpr int kHeaderMargin = 6; // a header's label's room either side, all told

} // namespace

void WindowKit::header(Surface &screen, const ScreenRect &r, const std::string &label, bool greyed, bool chosen) const {
    drawUiMesh(screen, _header, 0, r);
    // Chosen, a third brighter and its label dark, as the second
    // recording's chosen tabs and buttons (ch012 1:31, ch013 52:46).
    if (chosen)
        for (int y = std::max(0, r.y); y < std::min(screen.h, r.y + r.h); ++y)
            for (int x = std::max(0, r.x); x < std::min(screen.w, r.x + r.w); ++x) {
                uint8_t *p = screen.row(y) + x * 4;
                for (int c = 0; c < 3; ++c)
                    p[c] = uint8_t(std::min(255, p[c] * 4 / 3));
            }
    // The button's blue as greys of its brightness, as the recording's:
    // the model has no greyed mesh.
    if (greyed)
        for (int y = std::max(0, r.y); y < std::min(screen.h, r.y + r.h); ++y)
            for (int x = std::max(0, r.x); x < std::min(screen.w, r.x + r.w); ++x) {
                uint8_t *p = screen.row(y) + x * 4;
                const uint8_t v = uint8_t((p[0] * 30 + p[1] * 59 + p[2] * 11) / 100);
                p[0] = p[1] = p[2] = v;
            }
    // A line too wide for the button goes onto two, as the second
    // recording's "Loan Term (months)" (ch011 6:20).
    std::vector<std::string> lines;
    for (size_t at = 0;;) {
        const size_t end = label.find('\n', at);
        const std::string line = label.substr(at, end == std::string::npos ? std::string::npos : end - at);
        for (const std::string &part :
             textWidth(line) > r.w - kHeaderMargin ? wrap(line, r.w - kHeaderMargin) : std::vector<std::string>{line})
            lines.push_back(part);
        if (end == std::string::npos)
            break;
        at = end + 1;
    }
    constexpr int kLine = 10;
    int y = r.y + r.h / 2 - 4 - (int(lines.size()) - 1) * kLine / 2;
    for (const std::string &line : lines) {
        text(screen, r.x + (r.w - textWidth(line)) / 2, y, line, chosen ? kChosenLabel : Color{255, 255, 255});
        y += kLine;
    }
}

void WindowKit::staffTab(Surface &screen, Park::StaffKind kind, const ScreenRect &r, size_t state) const {
    drawUiMesh(screen, _tabs[size_t(kind)], state, r);
    _tips.emplace_back(r, kStaffTabTips + uint32_t(kind));
}

std::string WindowKit::ui(uint32_t index, const std::map<int, std::string> &values) const {
    return fillGameString(_ui, index, values);
}

// The menu.

void PopupMenu::open(std::string title, std::vector<uint32_t> items, int x, int y, std::map<int, std::string> values) {
    _open = true;
    _values = std::move(values);
    _title = std::move(title);
    _items = std::move(items);
    _labels.clear();
    _greyed.clear();
    _x = x;
    _y = y;
    _lit = -1;
    _chosen = 0;
}

// At the point clicked, kept on the screen.
ScreenRect PopupMenu::panel() const {
    const int h = kMenuHead + kMenuLine * int(_items.size()) + kMenuLine / 2;
    // Above the point where it won't fit under it: the second recording's
    // opened from a window's notes button low on the screen (ch013 1:07).
    const int y = _y + h > 480 ? _y - h : _y;
    return {std::clamp(_x, 0, 640 - kMenuWidth), std::clamp(y, 0, 480 - h), kMenuWidth, h};
}

ScreenRect PopupMenu::itemRect(size_t item) const {
    const ScreenRect p = panel();
    return {p.x, p.y + kMenuHead + kMenuLine * int(item) - 2, p.w, kMenuLine};
}

WindowResult PopupMenu::handle(const Event &ev) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _lit = -1;
    bool onGreyed = false;
    for (size_t i = 0; i < _items.size(); ++i)
        if (itemRect(i).contains(ev.mouseX, ev.mouseY)) {
            if (greyed(i))
                onGreyed = true;
            else
                _lit = int(i);
        }
    if (ev.type != EventType::kMouseDown || (onGreyed && ev.button == MouseButton::kLeft))
        return WindowResult::kNone;
    _open = false;
    if (_lit < 0 || ev.button != MouseButton::kLeft)
        return WindowResult::kClosed;
    _chosen = _items[size_t(_lit)];
    _chosenIndex = size_t(_lit);
    return WindowResult::kChose;
}

void PopupMenu::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    const ScreenRect p = panel();
    kit.panel(screen, p);
    kit.title(screen, p.x + kMenuIndent, p.y + kMenuTitleY, _title, kMenuTitle);
    for (size_t i = 0; i < _items.size(); ++i)
        kit.text(screen, p.x + kMenuIndent, itemRect(i).y + 2,
                 i < _labels.size() && !_labels[i].empty() ? _labels[i] : kit.ui(_items[i], _values),
                 greyed(i)        ? kMenuItemGreyed
                 : int(i) == _lit ? kMenuItemLit
                                  : kMenuItem);
}

// The attraction's window.

void AttractionWindow::open(const Park &park, size_t object, std::string name, const LoadedModel *model) {
    _open = true;
    _object = object;
    _name = std::move(name);
    _model = model;
    _applyAll = false;
    _step = 0;
    const Attractions::Attraction *a =
        object < park.objects().size() ? park.attractions().find(park.objects()[object].id) : nullptr;
    _photo = a && a->photo;
    const int queue = park.queueOf(object);
    _openedFare = queue >= 0 ? park.queues()[size_t(queue)].fare : 0;
    for (size_t s = 0; s < Park::kShopSettings; ++s)
        _openedShop[s] = park.shopSetting(object, Park::ShopSetting(s));
    for (size_t n = 0; n < Park::kRideSettings; ++n) {
        const std::optional<Park::SettingRange> r = park.rideSetting(object, Park::RideSetting(n));
        _openedSettings[n] = r ? r->value : -1;
    }
}

ScreenRect AttractionWindow::placeOf(Control control, bool photo) {
    const Layout &l = layoutOf(photo);
    switch (control) {
    case Control::kMinus:
        return l.minus;
    case Control::kPlus:
        return l.plus;
    case Control::kDoor:
        return l.door;
    case Control::kOk:
        return l.ok;
    case Control::kClose:
        return l.close;
    case Control::kSpeed:
    case Control::kCapacity:
    case Control::kDuration: {
        const size_t n = size_t(control) - size_t(Control::kSpeed);
        const ScreenRect box = rideSlider(n);
        return {box.x + kKnobLeast - kKnobW / 2, trackY(n) - kKnobH / 2, kKnobMost - kKnobLeast + kKnobW, kKnobH};
    }
    case Control::kSpeedMinus:
    case Control::kCapacityMinus:
    case Control::kDurationMinus: {
        const size_t n = size_t(control) - size_t(Control::kSpeedMinus);
        return {rideSlider(n).x + kShopSliderMinus.x, trackY(n) - kShopSliderMinus.h / 2, kShopSliderMinus.w,
                kShopSliderMinus.h};
    }
    case Control::kSpeedPlus:
    case Control::kCapacityPlus:
    case Control::kDurationPlus: {
        const size_t n = size_t(control) - size_t(Control::kSpeedPlus);
        return {rideSlider(n).x + kShopSliderPlus.x, trackY(n) - kShopSliderPlus.h / 2, kShopSliderPlus.w,
                kShopSliderPlus.h};
    }
    case Control::kMenu:
        return l.menu;
    case Control::kPrevious:
        return l.previous;
    case Control::kNext:
        return l.next;
    case Control::kApplyAll:
        return tickIn(l.applyBar);
    case Control::kCancel:
        return l.cancel;
    case Control::kQuality:
    case Control::kPortion:
    case Control::kIngredient: {
        const ScreenRect box = shopSlider(size_t(control) - size_t(Control::kQuality), l);
        return {box.x + kKnobLeast - kKnobW / 2, box.y + 1, kKnobMost - kKnobLeast + kKnobW, kKnobH};
    }
    case Control::kQualityMinus:
    case Control::kPortionMinus:
    case Control::kIngredientMinus:
        return within(shopSlider(size_t(control) - size_t(Control::kQualityMinus), l), kShopSliderMinus);
    case Control::kQualityPlus:
    case Control::kPortionPlus:
    case Control::kIngredientPlus:
        return within(shopSlider(size_t(control) - size_t(Control::kQualityPlus), l), kShopSliderPlus);
    default:
        return {};
    }
}

// Whether a control is in its window: a shop's sliders on a shop's, a
// ride's on a ride's that has them, the tick box where it applies.
bool AttractionWindow::shows(Control c, const Park &park) const {
    const Attractions::Attraction *a = park.attractions().find(park.objects()[_object].id);
    if (c >= Control::kQuality && c <= Control::kIngredientPlus)
        return park.shopSetting(_object,
                                Park::ShopSetting((size_t(c) - size_t(Control::kQuality)) % Park::kShopSettings)) >= 0;
    if (c >= Control::kSpeed && c <= Control::kDuration)
        return park.rideSetting(_object, Park::RideSetting(size_t(c) - size_t(Control::kSpeed))).has_value();
    if (c >= Control::kSpeedMinus && c <= Control::kDurationMinus)
        return shows(Control(size_t(Control::kSpeed) + size_t(c) - size_t(Control::kSpeedMinus)), park);
    if (c >= Control::kSpeedPlus && c <= Control::kDurationPlus)
        return shows(Control(size_t(Control::kSpeed) + size_t(c) - size_t(Control::kSpeedPlus)), park);
    if (c == Control::kApplyAll)
        return a && applyAllText(*a);
    return c != Control::kNone;
}

WindowResult AttractionWindow::handle(const Event &ev, Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown) ||
        _object >= park.objects().size())
        return WindowResult::kNone;
    _over = Control::kNone;
    for (int c = int(Control::kMinus); c <= int(Control::kMenu); ++c)
        if (shows(Control(c), park) && placeOf(Control(c), _photo).contains(ev.mouseX, ev.mouseY))
            _over = Control(c);
    if (!isClick(ev))
        return WindowResult::kNone;
    const int queue = park.queueOf(_object);
    // Those it's to go to as well: every one of its kind, ticked.
    const auto alike = [&](auto &&set) {
        set(_object);
        if (_applyAll)
            for (size_t i = 0; i < park.objects().size(); ++i)
                if (i != _object && park.objects()[i].id == park.objects()[_object].id)
                    set(i);
    };
    // A ride's slider set where its track's clicked, or stepped a
    // twentieth of its range by − and + (guessed).
    if (_over >= Control::kSpeed && _over <= Control::kDurationPlus &&
        (_over <= Control::kDuration || _over >= Control::kSpeedMinus)) {
        const size_t n = _over <= Control::kDuration        ? size_t(_over) - size_t(Control::kSpeed)
                         : _over <= Control::kDurationMinus ? size_t(_over) - size_t(Control::kSpeedMinus)
                                                            : size_t(_over) - size_t(Control::kSpeedPlus);
        const auto setting = Park::RideSetting(n);
        const std::optional<Park::SettingRange> r = park.rideSetting(_object, setting);
        if (!r)
            return WindowResult::kNone;
        int to = r->value;
        if (_over <= Control::kDuration)
            to =
                r->least + (ev.mouseX - rideSlider(n).x - kKnobLeast) * (r->most - r->least) / (kKnobMost - kKnobLeast);
        else
            to += (_over >= Control::kSpeedPlus ? 1 : -1) * std::max(1, (r->most - r->least) / 20);
        park.setRideSetting(_object, setting, to);
        return WindowResult::kNone;
    }
    if (_over >= Control::kQuality && _over <= Control::kIngredientPlus) {
        const size_t n = (size_t(_over) - size_t(Control::kQuality)) % Park::kShopSettings;
        const auto setting = Park::ShopSetting(n);
        int to = park.shopSetting(_object, setting);
        if (_over <= Control::kIngredient) {
            const ScreenRect box = shopSlider(n, layoutOf(_photo));
            to = (ev.mouseX - box.x - kKnobLeast) * Park::kMostShopSetting / (kKnobMost - kKnobLeast);
        } else
            to += _over >= Control::kQualityPlus ? kShopStep : -kShopStep;
        alike([&](size_t i) { park.setShopSetting(i, setting, to); });
        return WindowResult::kNone;
    }
    switch (_over) {
    case Control::kApplyAll:
        _applyAll = !_applyAll;
        return WindowResult::kNone;
    case Control::kPrevious:
    case Control::kNext:
        _step = _over == Control::kNext ? 1 : -1;
        return WindowResult::kNone;
    case Control::kMenu:
        _menu = true;
        return WindowResult::kNone;
    case Control::kCancel:
        if (queue >= 0)
            park.setFare(queue, _openedFare);
        for (size_t n = 0; n < Park::kShopSettings; ++n)
            park.setShopSetting(_object, Park::ShopSetting(n), _openedShop[n]);
        for (size_t n = 0; n < Park::kRideSettings; ++n)
            if (_openedSettings[n] >= 0)
                park.setRideSetting(_object, Park::RideSetting(n), _openedSettings[n]);
        _open = false;
        return WindowResult::kClosed;
    case Control::kMinus:
    case Control::kPlus:
        if (queue >= 0) {
            const int fare = park.queues()[size_t(queue)].fare + (_over == Control::kPlus ? 1 : -1);
            alike([&](size_t i) {
                if (const int q = park.queueOf(i); q >= 0)
                    park.setFare(q, fare);
            });
        }
        return WindowResult::kNone;
    case Control::kDoor: {
        const bool open = !park.objects()[_object].open;
        alike([&](size_t i) { park.setOpen(i, open); });
        return WindowResult::kNone;
    }
    case Control::kOk:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void AttractionWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open || _object >= park.objects().size())
        return;
    const Park::PlacedObject &o = park.objects()[_object];
    const Attractions::Attraction *a = park.attractions().find(o.id);
    const auto lit = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    const Layout &l = layoutOf(_photo);
    kit.window(screen, l.window, _name);
    kit.button(screen, WindowKit::Button::kClose, l.close, lit(Control::kClose));
    // Its model turning, its level under it.
    kit.frame(screen, l.preview);
    if (_model) {
        ModelView mv;
        mv.yaw = float(_clock) / 1000 * kTurnPerSecond;
        // A ride's leaves room under it for its level.
        const int bottom = a && a->kind == Attractions::Kind::kRide ? kUpgradeLineY : l.preview.y + l.preview.h;
        drawModelAt(screen, l.preview.x + kInset, l.preview.y + kInset, l.preview.w - 2 * kInset,
                    bottom - l.preview.y - 2 * kInset, _rasterizer, *_model, mv);
    }
    const bool ride = a && a->kind == Attractions::Kind::kRide;
    if (ride) {
        const std::string upgraded =
            o.level > 0 ? kit.ui(kUpgradedText, {{3, std::to_string(o.level + 1)}}) : kit.ui(kNotUpgradedText);
        kit.text(screen, kPreview.x + (kPreview.w - kit.textWidth(upgraded)) / 2, kUpgradeLineY, upgraded);
    }
    // The weather it's wanted more (+) or less (−) in: a heatwave's sun,
    // rain, a storm, snow (Park::Weather's order after fine).
    if (a && !_photo) {
        static constexpr std::array<const char *, 4> kIcons{"clim_sun", "clim_rain", "clim_storm", "clim_snow"};
        int x = kWeatherIcon.x;
        for (size_t w = 1; w < a->weatherPercent.size(); ++w)
            if (a->weatherPercent[w] != 100) {
                kit.piece(screen, kIcons[w - 1], a->weatherPercent[w] > 100 ? 0 : 1,
                          {x, kWeatherIcon.y, kWeatherIcon.w, kWeatherIcon.h});
                x += kWeatherStep;
            }
    }
    // Its ratings and accounts.
    kit.frame(screen, l.stats);
    if (park.shopSetting(_object, Park::ShopSetting::kQuality) >= 0)
        drawShop(screen, kit, park);
    else
        drawRide(screen, kit, park);
    kit.button(screen, WindowKit::Button::kDoor, l.door, o.open ? WindowKit::kLit : WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kMenu, l.menu, lit(Control::kMenu));
    kit.button(screen, WindowKit::Button::kLeft, l.previous, lit(Control::kPrevious));
    kit.button(screen, WindowKit::Button::kRight, l.next, lit(Control::kNext));
    kit.button(screen, WindowKit::Button::kOk, l.ok, lit(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, l.cancel, lit(Control::kCancel));
    // Over the stats' box's edge too, as the recording's.
    const ScreenRect panel{l.preview.x + (l.preview.w - kJobPanelW) / 2, l.preview.y + (l.preview.h - kJobPanelH) / 2,
                           kJobPanelW, kJobPanelH};
    if (const Park::JobNotice job = park.engineerJob(_object); job.job != Park::EngineerJob::kNone) {
        kit.piece(screen, "chev", 0, panel);
        const uint32_t first = job.job == Park::EngineerJob::kUpgrade ? kUpgradeJobText : kRepairJobText;
        const std::string s = kit.ui(first + uint32_t(job.state));
        int y = panel.y + kJobLineY;
        for (size_t start = 0; start <= s.size(); y += kJobLine) {
            const size_t end = std::min(s.find('\n', start), s.size());
            const std::string line = s.substr(start, end - start);
            kit.text(screen, panel.x + (panel.w - kit.textWidth(line)) / 2, y, line, kJobText);
            start = end + 1;
        }
    } else if (!park.parkOpen()) {
        kit.piece(screen, "chev", 0, panel);
        const std::string closed = kit.ui(kParkClosedText);
        kit.text(screen, panel.x + (panel.w - kit.textWidth(closed)) / 2, panel.y + (panel.h - kJobLine) / 2, closed,
                 kClosedText);
    }
}

// A ride's ratings, all of them as the recording's; a sideshow's,
// toilet's or kiosk's those it has.
void AttractionWindow::drawRide(Surface &screen, const WindowKit &kit, const Park &park) const {
    const Park::PlacedObject &o = park.objects()[_object];
    const Attractions::Attraction *a = park.attractions().find(o.id);
    const bool ride = a && a->kind == Attractions::Kind::kRide;
    int y = kStatY;
    const auto line = [&](uint32_t label, const std::string &value) {
        kit.text(screen, kStatX, y, kit.ui(label));
        kit.text(screen, kValueX, y, value);
        y += kStatLine;
    };
    const auto rating = [&](uint32_t label, float level) {
        kit.text(screen, kStatX, y, kit.ui(label));
        kit.bar(screen, kValueX, y + 1, kBarWidth, level);
        y += kStatLine;
    };
    line(ride ? kUsersText : kCustomersText, std::to_string(o.lastUsers));
    const int excitement = park.excitementOf(_object);
    if (ride || excitement >= 0)
        rating(kExcitementText, float(std::max(0, excitement)) / 100);
    if (ride)
        rating(kSatisfactionText, std::max(0.0f, park.satisfaction(_object)));
    if (ride || (a && a->wearRate > 0)) {
        rating(kReliabilityText, a ? 1 - float(a->wearRate) / 10 : 0);
        rating(kRepairText, o.repair / 100);
    }
    if (ride)
        rating(kRemainingLifeText, std::max(0.0f, park.remainingLife(_object)));
    line(kRunningCostText, money(park.runningCost(_object)));
    line(kScrapText, money(park.scrapValue(_object)));
    for (size_t n = 0; n < Park::kRideSettings; ++n) {
        const std::optional<Park::SettingRange> r = park.rideSetting(_object, Park::RideSetting(n));
        if (!r)
            continue;
        const ScreenRect box = rideSlider(n);
        const bool barred = n < 2;
        kit.piece(screen, barred ? "slideboxh2" : "slideboxh", 0, box);
        if (barred) {
            const ScreenRect bar = within(box, kRedLineBar);
            const int red = r->redLine > 0 && r->redLine < r->most
                                ? bar.x + (r->redLine - r->least) * bar.w / std::max(1, r->most - r->least)
                                : bar.x + bar.w;
            fillRect(screen, {bar.x, bar.y, red - bar.x, bar.h}, kSliderGreen);
            fillRect(screen, {red, bar.y, bar.x + bar.w - red, bar.h}, kSliderRed);
            kit.addTip({bar.x, bar.y, red - bar.x, bar.h}, kGreenZoneTip);
            kit.addTip({red, bar.y, bar.x + bar.w - red, bar.h}, kRedZoneTip);
        }
        const auto state = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
        kit.button(screen, WindowKit::Button::kMinus, placeOf(Control(size_t(Control::kSpeedMinus) + n)),
                   state(Control(size_t(Control::kSpeedMinus) + n)));
        kit.button(screen, WindowKit::Button::kPlus, placeOf(Control(size_t(Control::kSpeedPlus) + n)),
                   state(Control(size_t(Control::kSpeedPlus) + n)));
        const int knob =
            box.x + kKnobLeast +
            (r->most > r->least ? (r->value - r->least) * (kKnobMost - kKnobLeast) / (r->most - r->least) : 0);
        kit.piece(screen, "b_hscroller", 0, {knob - kKnobW / 2, trackY(n) - kKnobH / 2, kKnobW, kKnobH});
        const std::string value = std::to_string(r->value);
        const std::string label = n == 0   ? kit.ui(kSpeedText, {{32, value}})
                                  : n == 1 ? kit.ui(kCapacityLineText, {{34, value}})
                                  : r->most <= kMostCycles
                                      ? kit.ui(kCyclesText, {{35, value}})
                                      : kit.ui(r->value == 1 ? kSecondText : kSecondsText, {{35, value}});
        kit.text(screen, box.x + (box.w - kit.textWidth(label)) / 2, box.y + (barred ? kBarredLabelY : kPlainLabelY),
                 label);
    }
    const int queue = park.queueOf(_object);
    if (queue >= 0 && a)
        priceBox(screen, kit, kPriceBox, kAttractionMinus, kAttractionPlus, park.queues()[size_t(queue)].fare,
                 kit.ui(priceLabel(*a)), _over == Control::kMinus, _over == Control::kPlus);
    if (a && applyAllText(*a))
        applyAllBox(screen, kit, _applyAll, kit.ui(applyAllText(*a)));
}

// Nobody turns away from a shop in Reluva: its customers are all who came.
void AttractionWindow::drawShop(Surface &screen, const WindowKit &kit, const Park &park) const {
    const Park::PlacedObject &o = park.objects()[_object];
    const Attractions::Attraction *a = park.attractions().find(o.id);
    const Layout &l = layoutOf(_photo);
    int y = l.statY;
    const auto line = [&](uint32_t label, const std::string &value) {
        kit.text(screen, l.statX, y, kit.ui(label));
        kit.text(screen, l.valueX, y, value);
        y += kStatLine;
    };
    const auto rating = [&](uint32_t label, float level) {
        kit.text(screen, l.statX, y, kit.ui(label));
        kit.bar(screen, l.valueX, y + 1, kBarWidth, level);
        y += kStatLine;
    };
    // Of those who came: a shop's all of them, a photo kiosk's its ride's
    // riders (guessed).
    const int ride = _photo ? park.photoRideOf(_object) : -1;
    const std::string came = std::to_string(ride >= 0 ? park.objects()[size_t(ride)].lastUsers
                                            : _photo  ? 0
                                                      : o.lastUsers);
    line(kShopCustomersText, kit.ui(kOneOfTwoText, {{1, std::to_string(o.lastUsers)}, {2, came}}));
    rating(kShopSatisfactionText, std::max(0.0f, park.satisfaction(_object)));
    line(kShopRunningText, money(park.runningCost(_object)));
    line(kShopScrapText, money(park.scrapValue(_object)));
    line(kCostOfGoodsText, money(park.costOfGoods(_object)));
    rating(kValueForMoneyText, park.valueForMoney(_object));
    for (size_t n = 0; n < Park::kShopSettings; ++n) {
        const int value = park.shopSetting(_object, Park::ShopSetting(n));
        if (value < 0)
            continue;
        const ScreenRect box = shopSlider(n, l);
        kit.piece(screen, "slideboxh", 0, box);
        const auto lit = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
        kit.button(screen, WindowKit::Button::kMinus, within(box, kShopSliderMinus),
                   lit(Control(size_t(Control::kQualityMinus) + n)));
        kit.button(screen, WindowKit::Button::kPlus, within(box, kShopSliderPlus),
                   lit(Control(size_t(Control::kQualityPlus) + n)));
        const int knob = box.x + kKnobLeast + value * (kKnobMost - kKnobLeast) / Park::kMostShopSetting;
        kit.piece(screen, "b_hscroller", 0, {knob - kKnobW / 2, box.y + 1, kKnobW, kKnobH});
        const std::string label = n == 0   ? kit.ui(kQualityText)
                                  : n == 1 ? kit.ui(kPortionText)
                                           : kit.ingredient(a->ingredient);
        kit.text(screen, box.x + (box.w - kit.textWidth(label)) / 2, box.y + kShopLabelY, label);
    }
    const int queue = park.queueOf(_object);
    if (queue >= 0)
        priceBox(screen, kit, l.price, l.minus, l.plus, park.queues()[size_t(queue)].fare, kit.ui(priceLabel(*a)),
                 _over == Control::kMinus, _over == Control::kPlus);
    applyAllBox(screen, kit, _applyAll, kit.ui(applyAllText(*a)), l.applyBar);
}

// The gates' window.

ScreenRect GateWindow::placeOf(Control control) {
    switch (control) {
    case Control::kMinus:
        return kGateMinus;
    case Control::kPlus:
        return kGatePlus;
    case Control::kDoor:
        return kGateDoor;
    case Control::kOk:
        return kGateOk;
    case Control::kClose:
        return kGateClose;
    default:
        return {};
    }
}

WindowResult GateWindow::handle(const Event &ev, Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = under(ev, std::array{std::pair{Control::kMinus, kGateMinus}, std::pair{Control::kPlus, kGatePlus},
                                 std::pair{Control::kDoor, kGateDoor}, std::pair{Control::kOk, kGateOk},
                                 std::pair{Control::kClose, kGateClose}});
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kMinus:
    case Control::kPlus:
        park.setAdmissionFee(park.admissionFee() + (_over == Control::kPlus ? 1 : -1));
        return WindowResult::kNone;
    case Control::kDoor:
        park.setParkOpen(!park.parkOpen());
        return WindowResult::kNone;
    case Control::kOk:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void GateWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open)
        return;
    kit.window(screen, kGateWindow, _name);
    kit.button(screen, WindowKit::Button::kClose, kGateClose,
               _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
    priceBox(screen, kit, kGatePriceBox, kGateMinus, kGatePlus, park.admissionFee(), kit.ui(kParkEntryText),
             _over == Control::kMinus, _over == Control::kPlus);
    kit.button(screen, WindowKit::Button::kDoor, kGateDoor, park.parkOpen() ? WindowKit::kLit : WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kOk, kGateOk, _over == Control::kOk ? WindowKit::kLit : WindowKit::kPlain);
}

// Tip of the Day, as the second recording's (ch013 55:00 to 55:08): the
// portrait's frame and the tip's beside it, the tick's bar under them, as
// "apply to all"'s is, then Next (b_arright) and the cross.

namespace {

constexpr ScreenRect kTipWindow{143, 135, 411, 152};
constexpr ScreenRect kTipClose{510, 135, 26, 26};
constexpr ScreenRect kTipPortraitFrame{167, 174, 62, 63};
constexpr ScreenRect kTipPortrait{170, 178, 56, 55};
constexpr ScreenRect kTipFrame{236, 174, 294, 63};
constexpr int kTipMargin = 10; // the tip's lines within its frame, each side
constexpr ScreenRect kTipBar{165, 245, 210, 30};
constexpr ScreenRect kTipNext{465, 244, 30, 30};
constexpr ScreenRect kTipCancel{501, 244, 30, 30};
constexpr int kTipTitle = 93;
constexpr int kTipDisable = 92;
// ui/mugshot's: the president, mugshot1, and the advisor, mugshot8, the
// two the recording's tips show.
constexpr std::array<size_t, 2> kTipPortraits{0, 7};

} // namespace

void TipWindow::open(uint32_t seed) {
    _open = true;
    _disable = false;
    _random = seed;
    _tip = -1;
    pick();
}

// Another tip than the one shown, by a simple generator: the recording's
// came in no order (76, 0, 14).
void TipWindow::pick() {
    const auto next = [this] {
        _random = _random * 1664525u + 1013904223u;
        return _random >> 8;
    };
    int tip = _tip;
    while (tip == _tip)
        tip = int(next() % uint32_t(kTips));
    _tip = tip;
    _portrait = kTipPortraits[next() % kTipPortraits.size()];
}

ScreenRect TipWindow::placeOf(Control control) {
    switch (control) {
    case Control::kDisable:
        return tickIn(kTipBar);
    case Control::kNext:
        return kTipNext;
    case Control::kCancel:
        return kTipCancel;
    case Control::kClose:
        return kTipClose;
    default:
        return {};
    }
}

WindowResult TipWindow::handle(const Event &ev) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = under(ev, std::array{std::pair{Control::kDisable, tickIn(kTipBar)}, std::pair{Control::kNext, kTipNext},
                                 std::pair{Control::kCancel, kTipCancel}, std::pair{Control::kClose, kTipClose}});
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kDisable:
        _disable = !_disable;
        return WindowResult::kNone;
    case Control::kNext:
        pick();
        return WindowResult::kNone;
    case Control::kCancel:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void TipWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    const auto lit = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    // Titled smaller than the other windows (ch013 55:00).
    kit.window(screen, kTipWindow, "");
    kit.smallTitle(screen, kTipWindow.x + kTitleX - kAttractionWindow.x, kTipWindow.y + kTitleY - kAttractionWindow.y,
                   kit.totd(kTipTitle), kWhite);
    kit.button(screen, WindowKit::Button::kClose, kTipClose, lit(Control::kClose));
    kit.frame(screen, kTipPortraitFrame);
    kit.piece(screen, "mugshot", _portrait, kTipPortrait);
    kit.frame(screen, kTipFrame);
    const std::vector<std::string> lines = kit.wrap(kit.totd(_tip), kTipFrame.w - 2 * kTipMargin);
    int y = kTipFrame.y + (kTipFrame.h - int(lines.size()) * WindowKit::kLineHeight) / 2;
    for (const std::string &line : lines) {
        kit.text(screen, kTipFrame.x + (kTipFrame.w - kit.textWidth(line)) / 2, y, line);
        y += WindowKit::kLineHeight;
    }
    applyAllBox(screen, kit, _disable, kit.totd(kTipDisable), kTipBar);
    kit.button(screen, WindowKit::Button::kRight, kTipNext, lit(Control::kNext));
    kit.button(screen, WindowKit::Button::kCancel, kTipCancel, lit(Control::kCancel));
}

// A member of staff's window.

ScreenRect StaffWindow::placeOf(Control control) {
    switch (control) {
    case Control::kMinus:
        return kStaffMinus;
    case Control::kPlus:
        return kStaffPlus;
    case Control::kMenu:
        return kStaffMenu;
    case Control::kPrevious:
        return kStaffPrevious;
    case Control::kNext:
        return kStaffNext;
    case Control::kOk:
        return kStaffOk;
    case Control::kCancel:
        return kStaffCancel;
    case Control::kClose:
        return kStaffClose;
    default:
        return {};
    }
}

WindowResult StaffWindow::handle(const Event &ev, Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    const Park::StaffMember *m = park.staffMember(_staff);
    // Fired from its menu.
    if (!m) {
        _open = false;
        return WindowResult::kClosed;
    }
    _over = under(ev, std::array{std::pair{Control::kMinus, kStaffMinus}, std::pair{Control::kPlus, kStaffPlus},
                                 std::pair{Control::kMenu, kStaffMenu}, std::pair{Control::kPrevious, kStaffPrevious},
                                 std::pair{Control::kNext, kStaffNext}, std::pair{Control::kOk, kStaffOk},
                                 std::pair{Control::kCancel, kStaffCancel}, std::pair{Control::kClose, kStaffClose}});
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kMinus:
    case Control::kPlus:
        park.setWage(_staff, m->wage + (_over == Control::kPlus ? 1 : -1));
        return WindowResult::kNone;
    case Control::kMenu:
        _menu = true;
        return WindowResult::kNone;
    case Control::kPrevious:
    case Control::kNext: {
        // On to the next of their kind, round from the last to the first.
        std::vector<int> kind;
        size_t at = 0;
        for (const Park::StaffMember &other : park.staff())
            if (other.kind == m->kind) {
                if (other.id == _staff)
                    at = kind.size();
                kind.push_back(other.id);
            }
        const size_t step = _over == Control::kNext ? 1 : kind.size() - 1;
        const int id = kind[(at + step) % kind.size()];
        open(id, park.staffMember(id)->wage);
        return WindowResult::kNone;
    }
    case Control::kCancel:
        park.setWage(_staff, _openedWage);
        _open = false;
        return WindowResult::kClosed;
    case Control::kOk:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void StaffWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const {
    const Park::StaffMember *m = park.staffMember(_staff);
    if (!_open || !m)
        return;
    auto state = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kStaffWindow, names.nameOf(*m));
    kit.button(screen, WindowKit::Button::kClose, kStaffClose, state(Control::kClose));
    // Their sprite, turning.
    kit.frame(screen, kStaffPreview);
    if (const LoadedSprite *sprite = names.spriteOf(m->kind)) {
        const SpritePose pose =
            spritePose(sprite->set.animations()[0], float(_clock / kSpriteTurnMillis % 8) * 3.14159265f / 4, 0);
        drawSpriteFrame(screen, sprite->sheet, pose.frame, float(kStaffPreview.x + kStaffPreview.w / 2),
                        float(kStaffPreview.y + kStaffPreview.h - kInset), 1, pose.mirror);
    }
    // The wage, on its own panel.
    kit.piece(screen, "staffinlay", 0, kStaffWagePanel);
    kit.button(screen, WindowKit::Button::kMinus, kStaffMinus, state(Control::kMinus));
    kit.button(screen, WindowKit::Button::kPlus, kStaffPlus, state(Control::kPlus));
    WindowKit::fill(screen, kStaffWage, kStaffWageColour);
    const std::string wage = money(m->wage);
    kit.text(screen, kStaffWage.x + (kStaffWage.w - kit.textWidth(wage)) / 2, kStaffWage.y + 3, wage);
    WindowKit::fill(screen, kStaffWageLabel, Color{0, 0, 0});
    const std::string label = kit.ui(kWageText);
    kit.text(screen, kStaffWageLabel.x + (kStaffWageLabel.w - kit.textWidth(label)) / 2, kStaffWageLabel.y + 3, label);
    kit.frame(screen, kStaffStats);
    int y = kStaffStatY;
    auto line = [&](uint32_t text, const std::string &value) {
        kit.text(screen, kStaffLabelX, y, kit.ui(text));
        kit.text(screen, kStaffValueX, y, value);
        y += kStatLine;
    };
    auto rating = [&](uint32_t text, float level) {
        kit.text(screen, kStaffLabelX, y, kit.ui(text));
        kit.bar(screen, kStaffValueX, y + 1, kStaffBarWidth, level);
        y += kStatLine;
    };
    const uint32_t days = park.day() - std::min(park.day(), m->hiredDay);
    rating(kExperienceText, float(m->experience) / float(Park::kMostExperience));
    line(kEmployedText, kit.ui(days == 1 ? kOneDayText : kDaysText, {{19, std::to_string(days)}}));
    line(kAgencyText, kit.ui(kFirstAgencyText + uint32_t(std::max(0, m->agency))));
    line(kSpecialAbilityText, m->ability ? kit.ability(m->ability) : kit.ui(kNoAbilityText));
    rating(kMotivationText, m->motivation / 100);
    rating(kHappinessText, m->happiness / 100);
    rating(kEnergyText, m->energy / 100);
    line(kStatusText, kit.staffState(*m));
    // Their thought's bar, empty as the recording's.
    kit.piece(screen, "thoughbox1", 0, kStaffThought);
    WindowKit::fill(screen, kStaffThoughtBar, Color{0, 0, 0});
    kit.button(screen, WindowKit::Button::kMenu, kStaffMenu, state(Control::kMenu));
    kit.button(screen, WindowKit::Button::kLeft, kStaffPrevious, state(Control::kPrevious));
    kit.button(screen, WindowKit::Button::kRight, kStaffNext, state(Control::kNext));
    kit.button(screen, WindowKit::Button::kOk, kStaffOk, state(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, kStaffCancel, state(Control::kCancel));
}

// The staff list.

ScreenRect StaffListWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kTab:
        return {kListTabX + int(index) * kTabWidth, kListTabY, kTabWidth, kTabHeight};
    case Control::kRow:
        return {kListFrame.x + 1, kListRowY + int(index) * kRowHeight, kListFrame.w - 2, kRowHeight};
    case Control::kOk:
        return kListOk;
    case Control::kCancel:
        return kListCancel;
    case Control::kClose:
        return kListClose;
    default:
        return {};
    }
}

std::vector<int> StaffListWindow::listed(const Park &park) const {
    std::vector<int> ids;
    for (const Park::StaffMember &m : park.staff())
        if (m.kind == _kind)
            ids.push_back(m.id);
    return ids;
}

WindowResult StaffListWindow::handle(const Event &ev, const Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = Control::kNone;
    for (size_t i = 0; i < Park::kStaffKinds; ++i)
        if (placeOf(Control::kTab, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kTab;
            _overIndex = i;
        }
    const std::vector<int> ids = listed(park);
    for (size_t i = 0; i < ids.size(); ++i)
        if (placeOf(Control::kRow, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kRow;
            _overIndex = i;
        }
    for (Control c : {Control::kOk, Control::kCancel, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kTab:
        open(Park::StaffKind(_overIndex));
        return WindowResult::kNone;
    case Control::kRow:
        _chosen = ids[_overIndex];
        return WindowResult::kNone;
    case Control::kOk:
        _open = false;
        return _chosen ? WindowResult::kChose : WindowResult::kClosed;
    case Control::kCancel:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void StaffListWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const {
    if (!_open)
        return;
    auto state = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kListWindow, kit.ui(kAllOfKindText[size_t(_kind)]));
    kit.button(screen, WindowKit::Button::kClose, kListClose, state(Control::kClose));
    kit.piece(screen, "!tablist", 0, kListPage);
    for (size_t i = 0; i < Park::kStaffKinds; ++i) {
        const bool lit = _over == Control::kTab && _overIndex == i;
        kit.staffTab(screen, Park::StaffKind(i), placeOf(Control::kTab, i),
                     size_t(_kind) == i ? 5
                     : lit              ? WindowKit::kLit
                                        : WindowKit::kPlain);
    }
    for (size_t c = 0; c < kListColumns.size(); ++c)
        kit.header(screen, kListColumnRects[c], kit.ui(kListColumns[c]));
    kit.frame(screen, kListFrame);
    const std::vector<int> ids = listed(park);
    float kindHappiness = 0;
    for (size_t i = 0; i < ids.size(); ++i) {
        const Park::StaffMember *m = park.staffMember(ids[i]);
        if (!m)
            continue;
        const ScreenRect row = placeOf(Control::kRow, i);
        if (m->id == _chosen)
            fill(screen, row, kChosenRow);
        // The bars to the left of their columns, the words in their middles.
        auto bar = [&](size_t column, float level) {
            kit.bar(screen, kListColumnRects[column].x + 6, row.y + 3, kListBarWidth, level);
        };
        auto centred = [&](size_t column, const std::string &s) {
            const ScreenRect &r = kListColumnRects[column];
            kit.text(screen, r.x + (r.w - kit.textWidth(s)) / 2, row.y + 1, s);
        };
        kit.text(screen, kListColumnRects[0].x, row.y + 1, names.nameOf(*m));
        bar(1, float(m->experience) / float(Park::kMostExperience));
        centred(2, money(m->wage));
        centred(3, m->ability ? kit.ability(m->ability) : kit.ui(kNoAbilityText));
        bar(4, m->happiness / 100);
        bar(5, m->energy / 100);
        kindHappiness += m->happiness;
    }
    // The one chosen's status, their kind's happiness and all the staff's.
    kit.frame(screen, kListSummary);
    const int x = kListSummary.x + 7;
    int y = kListSummary.y + 10;
    kit.text(screen, x, y, kit.ui(kListStatusText));
    if (const Park::StaffMember *m = park.staffMember(_chosen))
        kit.text(screen, kListSummaryValueX, y, kit.staffState(*m));
    y += 17;
    kit.text(screen, x, y, kit.ui(kKindHappinessText[size_t(_kind)]));
    if (!ids.empty())
        kit.bar(screen, kListSummaryValueX, y + 1, kListSummaryBarWidth, kindHappiness / float(ids.size()) / 100);
    y += 17;
    kit.text(screen, x, y, kit.ui(kAverageHappinessText));
    float allHappiness = 0;
    for (const Park::StaffMember &m : park.staff())
        allHappiness += m.happiness;
    if (!park.staff().empty())
        kit.bar(screen, kListSummaryValueX, y + 1, kListSummaryBarWidth,
                allHappiness / float(park.staff().size()) / 100);
    kit.button(screen, WindowKit::Button::kOk, kListOk, state(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, kListCancel, state(Control::kCancel));
}

// The training room.

ScreenRect TrainingWindow::placeOf(Control control, size_t index) {
    const int down = int(index) * kTrainingRowStep;
    switch (control) {
    case Control::kArrow:
        return {kTrainingArrow.x, kTrainingArrow.y + down, kTrainingArrow.w, kTrainingArrow.h};
    case Control::kRecall:
        return {kTrainingRecall.x, kTrainingRecall.y + down, kTrainingRecall.w, kTrainingRecall.h};
    case Control::kChoice:
        return {kDropList.x + 1, kDropList.y + 2 + int(index) * kRowHeight, kDropList.w - 2, kRowHeight};
    case Control::kAdd:
        return kTrainingAdd;
    case Control::kCancel:
        return kTrainingCancel;
    case Control::kClose:
        return kTrainingClose;
    default:
        return {};
    }
}

std::vector<int> TrainingWindow::trainees(const Park &park) {
    std::vector<int> ids;
    for (const Park::StaffMember &m : park.staff())
        if (m.doing == Park::StaffDoing::kTraining || m.doing == Park::StaffDoing::kGoingToTrain)
            ids.push_back(m.id);
    return ids;
}

WindowResult TrainingWindow::handle(const Event &ev, Park &park) {
    if (!_open || !isClick(ev))
        return WindowResult::kNone;
    const auto hit = [&](Control c, size_t i = 0) { return placeOf(c, i).contains(ev.mouseX, ev.mouseY); };
    // An open drop-down takes the click: a choice, or anywhere else to shut it.
    if (_dropped) {
        const Park::StaffMember *m = park.staffMember(std::exchange(_dropped, 0));
        if (m) {
            const std::vector<int> abilities = park.learnable(m->kind);
            for (size_t i = 0; i < abilities.size(); ++i)
                if (hit(Control::kChoice, i))
                    park.setLearning(m->id, abilities[i]);
        }
        return WindowResult::kNone;
    }
    const std::vector<int> ids = trainees(park);
    for (size_t i = 0; i < ids.size() && i < kRows; ++i) {
        if (hit(Control::kArrow, i))
            _dropped = ids[i];
        else if (hit(Control::kRecall, i))
            park.recallFromTraining(ids[i]);
    }
    if (hit(Control::kAdd))
        _add = true;
    if (hit(Control::kCancel) || hit(Control::kClose)) {
        _open = false;
        return WindowResult::kClosed;
    }
    return WindowResult::kNone;
}

void TrainingWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const {
    if (!_open)
        return;
    kit.window(screen, kTrainingWindow, kit.ui(kTrainingRoomText));
    kit.button(screen, WindowKit::Button::kClose, kTrainingClose, WindowKit::kPlain);
    kit.piece(screen, "!f_plain", 0, kTrainingPage);
    for (size_t c = 0; c < kTrainingColumns.size(); ++c) {
        const std::string label = kit.ui(kTrainingColumns[c]);
        kit.title(screen, kTrainingLabelX[c] - kit.titleWidth(label) / 2, kTrainingLabelY, label, kPanelLabel);
    }
    const std::vector<int> ids = trainees(park);
    if (ids.empty())
        kit.text(screen, kTrainingBoxes[0].x, kTrainingBoxes[0].y + 6, kit.ui(kNoneTrainingText));
    for (size_t i = 0; i < ids.size() && i < kRows; ++i) {
        const Park::StaffMember *m = park.staffMember(ids[i]);
        const int down = int(i) * kTrainingRowStep;
        std::array<ScreenRect, 4> boxes = kTrainingBoxes;
        for (ScreenRect &r : boxes) {
            r.y += down;
            kit.frame(screen, r);
        }
        const int y = boxes[0].y + 7;
        const auto centred = [&](const ScreenRect &r, int w, const std::string &s) {
            kit.text(screen, r.x + (w - kit.textWidth(s)) / 2, y, s);
        };
        kit.text(screen, boxes[0].x + 5, y, names.nameOf(*m));
        centred(boxes[1], boxes[1].w, kit.staffType(m->kind));
        centred(boxes[2], kTrainingArrow.x - boxes[2].x,
                m->learning ? kit.ability(m->learning) : kit.ui(kNoAbilityText));
        kit.piece(screen, "b_combo", 0, placeOf(Control::kArrow, i));
        centred(boxes[3], boxes[3].w,
                m->doing == Park::StaffDoing::kGoingToTrain
                    ? kit.ui(kEnRouteText)
                    : kit.ui(kTrainedPercentText,
                             {{33, std::to_string(int(std::lround(park.trainingProgress(*m) * 100)))}}));
        kit.button(screen, WindowKit::Button::kCancel, placeOf(Control::kRecall, i), WindowKit::kGreyed);
    }
    kit.button(screen, WindowKit::Button::kMenu, kTrainingAdd, WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kCancel, kTrainingCancel, WindowKit::kPlain);
    // The drop-down open: what their kind can learn, theirs marked.
    if (const Park::StaffMember *m = park.staffMember(_dropped)) {
        kit.piece(screen, "!f_plain", 0, kDropPanel);
        kit.header(screen, kDropHeader, kit.ui(kDropAbilityText));
        kit.frame(screen, kDropList);
        const std::vector<int> abilities = park.learnable(m->kind);
        for (size_t i = 0; i < abilities.size(); ++i) {
            const ScreenRect row = placeOf(Control::kChoice, i);
            if (row.y + row.h > kDropList.y + kDropList.h)
                break;
            if (abilities[i] == m->learning)
                fill(screen, row, kChosenRow);
            kit.text(screen, row.x + 3, row.y + 1, kit.ability(abilities[i]));
        }
    }
}

// The staff's finance controls.

namespace {

// The buttons run % change, $ change, set to; the adjustments the other way.
Park::Adjustment adjustmentAt(size_t place) {
    return Park::Adjustment(2 - int(place));
}

std::string amountText(Park::Adjustment how, int amount) {
    return how == Park::Adjustment::kPercent ? std::to_string(amount) + " %" : money(amount);
}

} // namespace

ScreenRect StaffFinanceWindow::placeOf(Control control, size_t index) {
    const ScreenRect box{kFinanceBox.x + int(index % 3) * kFinanceColumnStep,
                         kFinanceBox.y + int(index / 3) * kFinanceRowStep, kFinanceBox.w, kFinanceBox.h};
    switch (control) {
    case Control::kHow:
        return {kFinanceHow.x + int(index) * kFinanceHowStep, kFinanceHow.y, kFinanceHow.w, kFinanceHow.h};
    case Control::kTick:
        return {box.x - 24, box.y + 17, 22, 22};
    case Control::kField:
        return {box.x + 26, box.y + 9, 76, 18};
    case Control::kMinus:
        return {box.x + 3, box.y + 8, 20, 20};
    case Control::kPlus:
        return {box.x + 104, box.y + 8, 20, 20};
    case Control::kOk:
        return kFinanceOk;
    case Control::kCancel:
        return kFinanceCancel;
    case Control::kClose:
        return kFinanceClose;
    case Control::kNone:
        break;
    }
    return {};
}

WindowResult StaffFinanceWindow::handle(const Event &ev, Park &park) {
    if (!_open)
        return WindowResult::kNone;
    if (ev.type == EventType::kTextInput) {
        if (_field < 0)
            return WindowResult::kNone;
        std::optional<int> &amount = _amounts[size_t(_field)];
        for (char c : std::string_view(ev.text))
            if (c >= '0' && c <= '9' && std::to_string(amount.value_or(0)).size() < kLongestAmount)
                amount = amount.value_or(0) * 10 + (amount.value_or(0) < 0 ? -(c - '0') : c - '0');
        return WindowResult::kNone;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kBackspace) {
        if (_field >= 0 && _amounts[size_t(_field)]) {
            std::optional<int> &amount = _amounts[size_t(_field)];
            amount = *amount / 10 == 0 ? std::nullopt : std::optional<int>(*amount / 10);
        }
        return WindowResult::kNone;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
        _open = false;
        return WindowResult::kClosed;
    }
    if (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown)
        return WindowResult::kNone;
    _over = Control::kNone;
    for (size_t i = 0; i < 3; ++i)
        if (placeOf(Control::kHow, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kHow;
            _overIndex = i;
        }
    for (size_t k = 0; k < Park::kStaffKinds; ++k)
        for (Control c : {Control::kTick, Control::kField, Control::kMinus, Control::kPlus})
            if (placeOf(c, k).contains(ev.mouseX, ev.mouseY)) {
                _over = c;
                _overIndex = k;
            }
    for (Control c : {Control::kOk, Control::kCancel, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kHow:
        _how = adjustmentAt(_overIndex);
        return WindowResult::kNone;
    case Control::kTick:
        _ticked[_overIndex] = !_ticked[_overIndex];
        _field = _ticked[_overIndex] ? int(_overIndex) : -1;
        return WindowResult::kNone;
    case Control::kField:
        // Typing for a kind ticks it, as the recording's boxes come ticked
        // as their amounts are typed.
        _ticked[_overIndex] = true;
        _field = int(_overIndex);
        return WindowResult::kNone;
    case Control::kMinus:
    case Control::kPlus: {
        std::optional<int> &amount = _amounts[_overIndex];
        amount = amount.value_or(0) + (_over == Control::kPlus ? 1 : -1);
        if (_how == Park::Adjustment::kSetTo)
            amount = std::max(0, *amount);
        _ticked[_overIndex] = true;
        _field = int(_overIndex);
        return WindowResult::kNone;
    }
    case Control::kOk:
        for (size_t k = 0; k < Park::kStaffKinds; ++k)
            if (_ticked[k] && _amounts[k])
                park.adjustWages(Park::StaffKind(k), _how, *_amounts[k]);
        _open = false;
        return WindowResult::kChose;
    case Control::kCancel:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    case Control::kNone:
        break;
    }
    return WindowResult::kNone;
}

void StaffFinanceWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    const auto state = [&](Control c, size_t i = 0) {
        return _over == c && _overIndex == i ? WindowKit::kLit : WindowKit::kPlain;
    };
    kit.window(screen, kFinanceWindow, kit.ui(kFinanceTitle));
    kit.piece(screen, "b_help", 0, kFinanceHelp);
    kit.button(screen, WindowKit::Button::kClose, kFinanceClose, state(Control::kClose));
    kit.panel(screen, kFinanceHowPanel);
    const std::string adjustment = kit.ui(kAdjustmentText);
    kit.smallTitle(screen, kFinanceHowPanel.x + (kFinanceHowPanel.w - kit.smallTitleWidth(adjustment)) / 2,
                   kFinanceHowTextY, adjustment, kFinanceHowText);
    for (size_t i = 0; i < 3; ++i) {
        const ScreenRect r = placeOf(Control::kHow, i);
        kit.header(screen, r, kit.ui(kSetToText + uint32_t(adjustmentAt(i))), false, adjustmentAt(i) == _how);
    }
    for (size_t k = 0; k < Park::kStaffKinds; ++k) {
        const ScreenRect field = placeOf(Control::kField, k);
        const ScreenRect box{field.x - 26, field.y - 9, kFinanceBox.w, kFinanceBox.h};
        kit.piece(screen, "checkbox2", _ticked[k] ? kTicked : kTickEmpty, placeOf(Control::kTick, k));
        kit.piece(screen, "varibox", 0, box);
        kit.button(screen, WindowKit::Button::kMinus, placeOf(Control::kMinus, k), state(Control::kMinus, k));
        kit.button(screen, WindowKit::Button::kPlus, placeOf(Control::kPlus, k), state(Control::kPlus, k));
        if (_amounts[k]) {
            const std::string value = amountText(_how, *_amounts[k]);
            kit.text(screen, box.x + (box.w - kit.textWidth(value)) / 2, box.y + kPriceValueY, value);
        }
        const std::string label = kit.ui(kWageLabels[k]);
        kit.text(screen, box.x + (box.w - kit.textWidth(label)) / 2, box.y + kPriceLabelY, label);
    }
    kit.button(screen, WindowKit::Button::kOk, kFinanceOk, state(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, kFinanceCancel, state(Control::kCancel));
}

// A wage demand.

ScreenRect WageDemandWindow::placeOf(Control control) {
    switch (control) {
    case Control::kMinus:
        return kDemandMinus;
    case Control::kPlus:
        return kDemandPlus;
    case Control::kOk:
        return kDemandOk;
    case Control::kCancel:
        return kDemandCancel;
    case Control::kClose:
        return kDemandClose;
    case Control::kAccept:
        return kDemandAccept;
    case Control::kLetGo:
        return kDemandLetGo;
    default:
        return {};
    }
}

WindowResult WageDemandWindow::handle(const Event &ev, Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = under(ev, std::array{std::pair{Control::kMinus, kDemandMinus}, std::pair{Control::kPlus, kDemandPlus},
                                 std::pair{Control::kOk, kDemandOk}, std::pair{Control::kCancel, kDemandCancel},
                                 std::pair{Control::kClose, kDemandClose}, std::pair{Control::kAccept, kDemandAccept},
                                 std::pair{Control::kLetGo, kDemandLetGo}});
    const Park::WageDemand *demand = park.wageDemand();
    if (!isClick(ev))
        return WindowResult::kNone;
    // Once answered, the next click closes it.
    if (!demand || _answer == kAcceptedText || _answer == kStaysText) {
        _open = false;
        return WindowResult::kClosed;
    }
    switch (_over) {
    case Control::kMinus:
    case Control::kPlus:
        _offer = std::max(0, _offer + (_over == Control::kPlus ? 1 : -1));
        return WindowResult::kNone;
    case Control::kOk:
        switch (park.offer(_offer)) {
        case Park::Offer::kAccepted:
            _answer = kAcceptedText;
            break;
        case Park::Offer::kStays:
            _answer = kStaysText;
            break;
        case Park::Offer::kRefused:
            _answer = kRefusedText;
            break;
        }
        return WindowResult::kNone;
    case Control::kAccept:
        if (_answer != kRefusedText)
            return WindowResult::kNone;
        park.offer(demand->raise);
        _open = false;
        return WindowResult::kClosed;
    case Control::kLetGo:
        if (_answer != kRefusedText)
            return WindowResult::kNone;
        [[fallthrough]];
    case Control::kCancel:
    case Control::kClose:
        park.refuseDemand();
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void WageDemandWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const {
    const Park::WageDemand *demand = park.wageDemand();
    const Park::StaffMember *m = demand ? park.staffMember(demand->staff) : nullptr;
    if (!_open)
        return;
    auto state = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kDemandWindow, kit.ui(_answer ? kResultTitle : kDemandTitle));
    kit.button(screen, WindowKit::Button::kClose, kDemandClose, state(Control::kClose));
    // Who: their sprite turning, as their own window has it, and their name.
    kit.frame(screen, kDemandPortrait);
    kit.frame(screen, kDemandName);
    if (m) {
        if (const LoadedSprite *sprite = names.spriteOf(m->kind)) {
            const SpritePose pose =
                spritePose(sprite->set.animations()[0], float(_clock / kSpriteTurnMillis % 8) * 3.14159265f / 4, 0);
            drawSpriteFrame(screen, sprite->sheet, pose.frame, float(kDemandPortrait.x + kDemandPortrait.w / 2),
                            float(kDemandPortrait.y + kDemandPortrait.h - kInset), 1, pose.mirror);
        }
        kit.text(screen, kDemandName.x + 5, kDemandName.y + 6, names.nameOf(*m));
    }
    // What they say, each line centred.
    kit.frame(screen, kDemandTextFrame);
    const std::string said = _answer             ? kit.ui(_answer, {{13, std::to_string(demand ? demand->raise : 0)}})
                             : demand != nullptr ? kit.ui(kDemandText, {{13, std::to_string(demand->raise)}})
                                                 : std::string();
    std::vector<std::string> lines;
    std::string line;
    for (size_t at = 0; at <= said.size();) {
        size_t end = said.find(' ', at);
        if (end == std::string::npos)
            end = said.size();
        const std::string word = said.substr(at, end - at);
        if (!line.empty() && kit.textWidth(line + " " + word) > kDemandTextFrame.w - 12) {
            lines.push_back(line);
            line = word;
        } else {
            line = line.empty() ? word : line + " " + word;
        }
        at = end + 1;
    }
    if (!line.empty())
        lines.push_back(line);
    const bool choosing = _answer == kRefusedText;
    int y = kDemandTextFrame.y + (choosing ? 8 : (kDemandTextFrame.h - int(lines.size()) * WindowKit::kLineHeight) / 2);
    for (const std::string &l : lines) {
        kit.text(screen, kDemandTextFrame.x + (kDemandTextFrame.w - kit.textWidth(l)) / 2, y, l);
        y += WindowKit::kLineHeight;
    }
    if (choosing) {
        kit.header(screen, kDemandAccept, kit.ui(kAcceptDemandText));
        kit.header(screen, kDemandLetGo, kit.ui(kLetGoText));
    }
    // Their numbers.
    kit.frame(screen, kDemandStats);
    if (m) {
        y = kDemandStatY;
        auto row = [&](uint32_t text, const std::string &value) {
            kit.text(screen, kDemandLabelX, y, kit.ui(text));
            kit.text(screen, kDemandValueX, y, value);
            y += kStatLine;
        };
        auto rating = [&](uint32_t text, float level) {
            kit.text(screen, kDemandLabelX, y, kit.ui(text));
            kit.bar(screen, kDemandValueX, y + 1, kDemandBarWidth, level);
            y += kStatLine;
        };
        const uint32_t days = park.day() - std::min(park.day(), m->hiredDay);
        row(kWageText, money(m->wage));
        rating(kExperienceText, float(m->experience) / float(Park::kMostExperience));
        row(kEmployedText, kit.ui(days == 1 ? kOneDayText : kDaysText, {{19, std::to_string(days)}}));
        row(kAgencyText, kit.ui(kFirstAgencyText + uint32_t(std::max(0, m->agency))));
        row(kSpecialAbilityText, m->ability ? kit.ability(m->ability) : kit.ui(kNoAbilityText));
        rating(kMotivationText, m->motivation / 100);
        rating(kHappinessText, m->happiness / 100);
    }
    // The offer, on its own panel.
    kit.piece(screen, "staffinlay", 0, kDemandOfferPanel);
    kit.button(screen, WindowKit::Button::kMinus, kDemandMinus, state(Control::kMinus));
    kit.button(screen, WindowKit::Button::kPlus, kDemandPlus, state(Control::kPlus));
    fill(screen, kDemandOffer, kStaffWageColour);
    const std::string offered = money(_offer);
    kit.text(screen, kDemandOffer.x + (kDemandOffer.w - kit.textWidth(offered)) / 2, kDemandOffer.y + 2, offered);
    fill(screen, kDemandOfferLabel, Color{0, 0, 0});
    const std::string label = kit.ui(kOfferText);
    kit.text(screen, kDemandOfferLabel.x + (kDemandOfferLabel.w - kit.textWidth(label)) / 2, kDemandOfferLabel.y + 3,
             label);
    kit.button(screen, WindowKit::Button::kOk, kDemandOk, state(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, kDemandCancel, state(Control::kCancel));
}

// Buy upgrade.

ScreenRect BuyUpgradeWindow::placeOf(Control control, size_t row) {
    switch (control) {
    case Control::kRow:
        return {kUpgradeList.x + 2, kUpgradeList.y + 3 + int(row) * kRowHeight, kUpgradeList.w - 4, kRowHeight};
    case Control::kOk:
        return kUpgradeOk;
    case Control::kCancel:
        return kUpgradeCancel;
    case Control::kClose:
        return kUpgradeClose;
    case Control::kNone:
        break;
    }
    return {};
}

WindowResult BuyUpgradeWindow::handle(const Event &ev) {
    if (!_open || !isClick(ev))
        return WindowResult::kNone;
    const auto hit = [&](Control c, size_t i = 0) { return placeOf(c, i).contains(ev.mouseX, ev.mouseY); };
    for (size_t i = 0; i < _offers.size(); ++i)
        if (hit(Control::kRow, i))
            _chosen = int(i);
    if (hit(Control::kOk) && _chosen >= 0) {
        _open = false;
        return WindowResult::kChose;
    }
    if (hit(Control::kCancel) || hit(Control::kClose)) {
        _open = false;
        return WindowResult::kClosed;
    }
    return WindowResult::kNone;
}

void BuyUpgradeWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    kit.window(screen, kUpgradeWindow, kit.ui(kBuyUpgradeText));
    kit.button(screen, WindowKit::Button::kClose, kUpgradeClose, WindowKit::kPlain);
    kit.piece(screen, "!f_plain", 0, kUpgradePage);
    kit.header(screen, kUpgradeNameHeader, kit.ui(kUpgradeNameText));
    kit.header(screen, kUpgradePriceHeader, kit.ui(kUpgradePriceText));
    kit.frame(screen, kUpgradeList);
    for (size_t i = 0; i < _offers.size(); ++i) {
        const ScreenRect row = placeOf(Control::kRow, i);
        if (row.y + row.h > kUpgradeList.y + kUpgradeList.h)
            break;
        if (int(i) == _chosen)
            fill(screen, row, kChosenRow);
        kit.text(screen, row.x + 2, row.y + 1, _offers[i].name);
        // The price to the right, under its header's right edge.
        if (_offers[i].price > 0) {
            const std::string price = money(_offers[i].price);
            kit.text(screen, kUpgradePriceHeader.x + kUpgradePriceHeader.w - kit.textWidth(price), row.y + 1, price);
        }
    }
    kit.button(screen, WindowKit::Button::kOk, kUpgradeOk, WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kCancel, kUpgradeCancel, WindowKit::kPlain);
}

// The Research Lab.

namespace {

constexpr uint32_t kResearchLabText = 285;
constexpr uint32_t kEditProjectText = 286;
constexpr uint32_t kCancelProjectText = 288;
constexpr uint32_t kStartProjectText = 290;
constexpr uint32_t kNoProjectText = 291;
constexpr uint32_t kWorkRateText = 294;
constexpr uint32_t kProgressText = 295;
constexpr uint32_t kDaysToGoText = 296;
constexpr uint32_t kExpenditureText = 297;
constexpr uint32_t kAssignedText = 298;
constexpr uint32_t kFinishedText = 305;
constexpr uint32_t kNewProjectText = 306;
constexpr uint32_t kChooseText = 307;
constexpr std::array<uint32_t, 5> kChooserColumns{308, 309, 312, 311, 310};
constexpr uint32_t kRideTypeText = 313; // then sideshow, shop, feature, facility
constexpr uint32_t kUpgradeTypeText = 319;
constexpr uint32_t kExpansionTypeText = 318;
constexpr uint32_t kAssignTitle = 321;
constexpr uint32_t kAvailableText = 322;
constexpr uint32_t kAssignedListText = 323;
constexpr uint32_t kNoConsultantNeededText = 293;
constexpr uint32_t kConsultantText = 299;
constexpr uint32_t kConsultingText = 324;
constexpr uint32_t kAssignNameText = 696;
constexpr uint32_t kAssignExperienceText = 193;
constexpr uint32_t kOthersAssignedText = 326;
constexpr uint32_t kNoScientistsText = 329;
constexpr uint32_t kNoConsultantText = 331;
constexpr uint32_t kNoneText = 36;
constexpr uint32_t kFinanceSummaryTitle = 45;
constexpr std::array<uint32_t, 6> kFinanceRows{173, 170, 174, 175, 177, 178};
constexpr uint32_t kEditNameText = 534;

// As the recording's at 14:52.
constexpr ScreenRect kLabWindow{65, 20, 563, 378};
constexpr int kLabSlotStep = 145;
constexpr ScreenRect kLabSlot{83, 66, 434, 134};
constexpr ScreenRect kLabInfo{90, 103, 275, 88};
constexpr ScreenRect kLabEdit{374, 118, 135, 22};
constexpr ScreenRect kLabCancel{374, 152, 135, 22};
constexpr ScreenRect kLabStart{228, 355, 145, 30};
// The work rate, as the second recording's (`ch008` 3:00, `ch009` 0:58):
// a slider (effortslid), its + and − at its ends and a knob
// (b_vscroller) on its track; under it a scientist's face (effort), calm
// to frantic as the rate goes up.
constexpr ScreenRect kLabSlider{558, 61, 32, 194};
constexpr int kLabTrackTop = 85;
constexpr int kLabTrackBottom = 235;
constexpr ScreenRect kLabRate{562, kLabTrackTop - 6, 24, kLabTrackBottom - kLabTrackTop + 12};
constexpr ScreenRect kLabRateUp{562, 62, 24, 14};
constexpr ScreenRect kLabRateDown{562, 240, 24, 14};
constexpr ScreenRect kLabFace{542, 256, 62, 62};
constexpr size_t kLabFaces = 9;
constexpr ScreenRect kLabRateLabel{532, 321, 82, 26};
constexpr ScreenRect kLabOk{586, 357, 26, 26};
constexpr ScreenRect kLabHelp{560, 22, 26, 26};
constexpr ScreenRect kLabClose{590, 22, 26, 26};
constexpr int kRateStep = 5;
constexpr Color kFinishedColour{240, 230, 100};

// As the recording's at 14:42.
constexpr ScreenRect kChooserWindow{65, 62, 563, 320};
constexpr std::array<ScreenRect, 5> kChooserHeaders{
    {{95, 118, 130, 30}, {231, 118, 78, 30}, {315, 118, 105, 30}, {426, 118, 73, 30}, {505, 118, 67, 30}}};
constexpr ScreenRect kChooserList{88, 153, 488, 145};
constexpr int kChooserRowY = 157;
constexpr ScreenRect kChooserMessage{85, 312, 452, 42};
constexpr ScreenRect kChooserOk{546, 322, 28, 28};
constexpr ScreenRect kChooserCancel{580, 324, 26, 26};
constexpr ScreenRect kChooserHelp{560, 61, 26, 26};
constexpr ScreenRect kChooserClose{590, 61, 26, 26};
// The estimated time's bar is full at this cost (guessed).
constexpr float kLongestProject = 1200;

// Assign staff, as the second recording's at ch009 1:00.
constexpr ScreenRect kAssignWindow{108, 38, 479, 345};
constexpr ScreenRect kAssignClose{546, 42, 22, 22};
constexpr int kAssignLabelY = 81;
// Each side's panel, its headers (name, experience) and list.
constexpr std::array<ScreenRect, 2> kAssignPanels{{{127, 100, 199, 159}, {371, 100, 199, 159}}};
constexpr ScreenRect kAvailableList{134, 149, 151, 103};
constexpr ScreenRect kAssignedList{378, 149, 151, 103};
constexpr int kAssignHeaderY = 111;
constexpr int kAssignNameWidth = 79;
constexpr int kAssignExperienceX = 84; // from the panel's header's left
constexpr int kAssignExperienceWidth = 58;
constexpr int kAssignBarX = 87; // from the list's left
constexpr int kAssignBarWidth = 61;
constexpr int kAssignRow = 10;
constexpr ScreenRect kAssignArrow{334, 140, 30, 30};
constexpr ScreenRect kUnassignArrow{334, 188, 30, 30};
constexpr ScreenRect kAssignNote{130, 288, 337, 79};
constexpr ScreenRect kAssignOk{512, 338, 30, 30};
constexpr ScreenRect kAssignCancel{546, 338, 30, 30};

constexpr ScreenRect kSummaryWindow{150, 110, 340, 230};
constexpr ScreenRect kSummaryFrame{165, 150, 310, 120};
constexpr ScreenRect kSummaryOk{440, 292, 28, 28};

constexpr uint32_t kRenameItemText = 716; // then a member of staff's, the park's
// As the second recording's Rename Item, measured at 640 x 480.
constexpr ScreenRect kRenameWindow{184, 117, 325, 187};
constexpr std::array<ScreenRect, 2> kRenameFields{{{237, 170, 230, 26}, {237, 213, 230, 26}}};
constexpr ScreenRect kRenameCancel{462, 255, 30, 30};
constexpr ScreenRect kRenameClose{463, 121, 24, 24};
constexpr ScreenRect kRenameOk{428, 255, 30, 30};
// The longest name kept.
constexpr size_t kLongestName = 30;

// A project's name: its attraction's, and an upgrade's level; an add-on's
// is its own, as the recording's "Miniature Dreadnoughts Jump".
std::string projectName(const Park &park, const Park::Project &p, const ObjectNames &names) {
    const Attractions::Attraction *a = park.attractions().find(p.id);
    std::string name = a ? names.shown(*a) : std::to_string(p.id);
    if (p.kind == Park::ProjectKind::kUpgrade && p.level > 0)
        name += " " + std::to_string(p.level);
    return name;
}

uint32_t typeText(const Park &park, const Park::Project &p) {
    if (p.kind == Park::ProjectKind::kUpgrade)
        return kUpgradeTypeText;
    if (p.kind == Park::ProjectKind::kExpansion)
        return kExpansionTypeText;
    const Attractions::Attraction *a = park.attractions().find(p.id);
    if (!a)
        return kRideTypeText;
    switch (a->kind) {
    case Attractions::Kind::kRide:
        return kRideTypeText;
    case Attractions::Kind::kSideshow:
        return kRideTypeText + 1;
    case Attractions::Kind::kShop:
        return kRideTypeText + 2;
    case Attractions::Kind::kFeature:
        return kRideTypeText + 3;
    case Attractions::Kind::kFacility:
        return kRideTypeText + 4;
    }
    return kRideTypeText;
}

std::optional<Park::StaffKind> consultantKind(const Park &park, const Park::Project &p) {
    const Attractions::Attraction *a = park.attractions().find(p.id);
    return a ? Park::consultantKind(a->consultant) : std::nullopt;
}

std::string consultantOf(const WindowKit &kit, const Park &park, const Park::Project &p) {
    const std::optional<Park::StaffKind> kind = consultantKind(park, p);
    return kind ? kit.staffType(*kind) : kit.ui(kNoneText);
}

// Who consults: the first of the kind employed (guessed).
const Park::StaffMember *consultant(const Park &park, const Park::Project &p) {
    const std::optional<Park::StaffKind> kind = consultantKind(park, p);
    for (const Park::StaffMember &m : park.staff())
        if (kind && m.kind == *kind)
            return &m;
    return nullptr;
}

// A consultant's parameters: {0} their name, {15} their kind (guessed by
// "Consultant: {0}, {15}"); {17} unknown.
std::map<int, std::string> consultantValues(const WindowKit &kit, const HireWindow &staffNames,
                                            const Park::StaffMember &m) {
    return {{0, staffNames.nameOf(m)}, {15, kit.staffType(m.kind)}, {17, ""}};
}

} // namespace

ScreenRect ResearchLabWindow::placeOf(Control control, size_t slot) {
    const int dy = int(slot) * kLabSlotStep;
    switch (control) {
    case Control::kEdit:
        return {kLabEdit.x, kLabEdit.y + dy, kLabEdit.w, kLabEdit.h};
    case Control::kCancel:
        return {kLabCancel.x, kLabCancel.y + dy, kLabCancel.w, kLabCancel.h};
    case Control::kStart:
        return kLabStart;
    case Control::kRateUp:
        return kLabRateUp;
    case Control::kRateDown:
        return kLabRateDown;
    case Control::kOk:
        return kLabOk;
    case Control::kClose:
        return kLabClose;
    case Control::kRate:
        return kLabRate;
    default:
        return {};
    }
}

ResearchLabWindow::Wants ResearchLabWindow::handle(const Event &ev, Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return Wants::kNothing;
    _over = Control::kNone;
    for (size_t slot = 0; slot < Park::kProjectSlots; ++slot)
        for (Control c : {Control::kEdit, Control::kCancel})
            if (placeOf(c, slot).contains(ev.mouseX, ev.mouseY)) {
                _over = c;
                _overSlot = slot;
            }
    for (Control c :
         {Control::kStart, Control::kRate, Control::kRateUp, Control::kRateDown, Control::kOk, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return Wants::kNothing;
    switch (_over) {
    case Control::kEdit:
        if (!park.projects()[_overSlot] || park.projects()[_overSlot]->finished)
            return Wants::kNothing;
        _slot = _overSlot;
        return Wants::kAssign;
    case Control::kCancel:
        park.cancelProject(_overSlot);
        return Wants::kNothing;
    case Control::kStart:
        // Into the first slot free, or one finished.
        for (size_t slot = 0; slot < Park::kProjectSlots; ++slot)
            if (!park.projects()[slot] || park.projects()[slot]->finished) {
                _slot = slot;
                return Wants::kChoose;
            }
        return Wants::kNothing;
    case Control::kRateUp:
    case Control::kRateDown:
        park.setWorkRate(park.workRate() + (_over == Control::kRateUp ? kRateStep : -kRateStep));
        return Wants::kNothing;
    case Control::kRate:
        // A click on the track puts the knob there (guessed).
        park.setWorkRate(std::clamp(
            (kLabTrackBottom - ev.mouseY) * 100 / (kLabTrackBottom - kLabTrackTop) / kRateStep * kRateStep, 0, 100));
        return Wants::kNothing;
    case Control::kOk:
    case Control::kClose:
        _open = false;
        return Wants::kNothing;
    default:
        return Wants::kNothing;
    }
}

void ResearchLabWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &staffNames,
                             const ObjectNames &names) const {
    if (!_open)
        return;
    kit.window(screen, kLabWindow, kit.ui(kResearchLabText));
    kit.piece(screen, "b_help", 0, kLabHelp);
    kit.button(screen, WindowKit::Button::kClose, kLabClose,
               _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
    for (size_t slot = 0; slot < Park::kProjectSlots; ++slot) {
        const int dy = int(slot) * kLabSlotStep;
        const ScreenRect info{kLabInfo.x, kLabInfo.y + dy, kLabInfo.w, kLabInfo.h};
        kit.panel(screen, {kLabSlot.x, kLabSlot.y + dy, kLabSlot.w, kLabSlot.h});
        kit.frame(screen, info);
        const std::optional<Park::Project> &p = park.projects()[slot];
        // Its name in quotes as it's researched; done, "Facility : Info
        // Kiosk", its type first, as the second recording's.
        const std::string title = !p            ? kit.ui(kNoProjectText)
                                  : p->finished ? kit.ui(typeText(park, *p)) + " : " + projectName(park, *p, names)
                                                : "'" + projectName(park, *p, names) + "'";
        kit.title(screen, kLabSlot.x + 8, kLabSlot.y + dy + 8, title, kWhite);
        int y = info.y + 22;
        auto line = [&](const std::string &text) { y = kit.paragraph(screen, info.x + 6, y, info.w - 12, text); };
        if (!p) {
            line(kit.ui(kNewProjectText));
        } else if (p->finished) {
            kit.text(screen, info.x + 6, info.y + info.h / 2 - 4, kit.ui(kFinishedText), kFinishedColour);
        } else {
            const float perDay = park.researchPerDay(slot);
            const float left = float(p->cost) - p->done;
            const auto value = [](float v) { return std::map<int, std::string>{{14, std::to_string(int(v))}}; };
            line(kit.ui(kProgressText, value(100 * p->done / float(std::max(1, p->cost)))));
            line(kit.ui(kDaysToGoText, {{14, perDay > 0 ? std::to_string(int(std::ceil(left / perDay))) : "-"}}));
            line(kit.ui(kExpenditureText, value(left)));
            line(kit.ui(kAssignedText, value(float(p->scientists.size()))));
            if (const Park::StaffMember *adviser = consultant(park, *p))
                line(kit.ui(kConsultantText, consultantValues(kit, staffNames, *adviser)));
            else if (!consultantKind(park, *p))
                line(kit.ui(kNoConsultantNeededText));
            if (const uint32_t held = park.projectHeldUp(slot))
                line(kit.ui(held));
        }
        // Grey with nothing going on, as the recording's.
        const bool idle = !p || p->finished;
        kit.header(screen, placeOf(Control::kEdit, slot), kit.ui(kEditProjectText), idle);
        kit.header(screen, placeOf(Control::kCancel, slot), kit.ui(kCancelProjectText), idle);
    }
    kit.header(screen, kLabStart, kit.ui(kStartProjectText));
    kit.piece(screen, "effortslid", 0, kLabSlider);
    const int knob = kLabTrackBottom - (kLabTrackBottom - kLabTrackTop) * std::clamp(park.workRate(), 0, 100) / 100;
    kit.piece(screen, "b_vscroller", _over == Control::kRate ? WindowKit::kLit : WindowKit::kPlain,
              {kLabSlider.x + kLabSlider.w / 2 - 15, knob - 12, 31, 25});
    // A ninth of the rate a face (guessed).
    kit.piece(screen, "effort", std::min<size_t>(kLabFaces - 1, size_t(park.workRate()) * kLabFaces / 101), kLabFace);
    kit.frame(screen, kLabRateLabel);
    const std::string rate = kit.ui(kWorkRateText);
    kit.text(screen, kLabRateLabel.x + (kLabRateLabel.w - kit.textWidth(rate)) / 2, kLabRateLabel.y + 9, rate);
    kit.button(screen, WindowKit::Button::kOk, kLabOk, _over == Control::kOk ? WindowKit::kLit : WindowKit::kPlain);
}

// Choosing a project.

ScreenRect ProjectWindow::placeOf(Control control, size_t row) {
    switch (control) {
    case Control::kRow:
        return {kChooserList.x + 2, kChooserRowY + int(row) * kRowHeight, kChooserList.w - 4, kRowHeight};
    case Control::kOk:
        return kChooserOk;
    case Control::kCancel:
        return kChooserCancel;
    case Control::kClose:
        return kChooserClose;
    default:
        return {};
    }
}

WindowResult ProjectWindow::handle(const Event &ev, Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    const std::vector<Park::Project> choices = park.projectChoices();
    _over = Control::kNone;
    size_t row = 0;
    for (size_t i = 0; i < choices.size(); ++i)
        if (placeOf(Control::kRow, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kRow;
            row = i;
        }
    for (Control c : {Control::kOk, Control::kCancel, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kRow:
        _row = row;
        _message = 0;
        return WindowResult::kNone;
    case Control::kOk:
        if (_row >= choices.size())
            return WindowResult::kNone;
        // "You need to hire some scientists before you can carry out any
        // research!"; "You cannot start this project as you don't have anyone
        // with the required ability to act as consultant".
        if (std::none_of(park.staff().begin(), park.staff().end(),
                         [](const Park::StaffMember &m) { return m.kind == Park::StaffKind::kScientist; })) {
            _message = kNoScientistsText;
            return WindowResult::kNone;
        }
        if (consultantKind(park, choices[_row]) && !consultant(park, choices[_row])) {
            _message = kNoConsultantText;
            return WindowResult::kNone;
        }
        park.startProject(_slot, choices[_row]);
        _open = false;
        return WindowResult::kChose;
    case Control::kCancel:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void ProjectWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const ObjectNames &names) const {
    if (!_open)
        return;
    kit.window(screen, kChooserWindow, kit.ui(kChooseText));
    kit.piece(screen, "b_help", 0, kChooserHelp);
    kit.button(screen, WindowKit::Button::kClose, kChooserClose,
               _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
    for (size_t c = 0; c < kChooserHeaders.size(); ++c)
        kit.header(screen, kChooserHeaders[c], kit.ui(kChooserColumns[c]));
    kit.frame(screen, kChooserList);
    const std::vector<Park::Project> choices = park.projectChoices();
    for (size_t i = 0; i < choices.size(); ++i) {
        const ScreenRect row = placeOf(Control::kRow, i);
        if (row.y + row.h > kChooserList.y + kChooserList.h)
            break;
        if (i == _row)
            fill(screen, row, kChosenRow);
        const Park::Project &p = choices[i];
        auto centred = [&](size_t column, const std::string &text) {
            const ScreenRect &h = kChooserHeaders[column];
            kit.text(screen, h.x + (h.w - kit.textWidth(text)) / 2, row.y + 1, text);
        };
        kit.text(screen, kChooserHeaders[0].x, row.y + 1, projectName(park, p, names));
        centred(1, kit.ui(typeText(park, p)));
        centred(2, consultantOf(kit, park, p));
        kit.bar(screen, kChooserHeaders[3].x, row.y + 3, kChooserHeaders[3].w, float(p.cost) / kLongestProject);
        const std::string cost = money(p.cost);
        kit.text(screen, kChooserHeaders[4].x + kChooserHeaders[4].w - 6 - kit.textWidth(cost), row.y + 1, cost);
    }
    kit.frame(screen, kChooserMessage);
    // Why it can't start, else what the chosen one is: its Buy window's
    // description, an upgrade's its ride's, as the second recording's.
    std::string about = _message ? kit.ui(_message) : "";
    if (!_message && _row < choices.size())
        if (const Attractions::Attraction *a = park.attractions().find(choices[_row].id))
            about = names.description(*a);
    kit.paragraph(screen, kChooserMessage.x + 8, kChooserMessage.y + 8, kChooserMessage.w - 16, about);
    kit.button(screen, WindowKit::Button::kOk, kChooserOk, _over == Control::kOk ? WindowKit::kLit : WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kCancel, kChooserCancel,
               _over == Control::kCancel ? WindowKit::kLit : WindowKit::kPlain);
}

// Assigning scientists.

ScreenRect AssignWindow::placeOf(Control control, size_t row) {
    switch (control) {
    case Control::kAvailableRow:
        return {kAvailableList.x + 2, kAvailableList.y + 3 + int(row) * kAssignRow, kAvailableList.w - 4, kAssignRow};
    case Control::kAssignedRow:
        return {kAssignedList.x + 2, kAssignedList.y + 3 + int(row) * kAssignRow, kAssignedList.w - 4, kAssignRow};
    case Control::kAssign:
        return kAssignArrow;
    case Control::kUnassign:
        return kUnassignArrow;
    case Control::kOk:
        return kAssignOk;
    case Control::kCancel:
        return kAssignCancel;
    case Control::kClose:
        return kAssignClose;
    default:
        return {};
    }
}

std::vector<int> AssignWindow::available(const Park &park) const {
    const std::vector<int> on = assigned(park);
    std::vector<int> ids;
    for (const Park::StaffMember &m : park.staff())
        if (m.kind == Park::StaffKind::kScientist && std::find(on.begin(), on.end(), m.id) == on.end())
            ids.push_back(m.id);
    return ids;
}

std::vector<int> AssignWindow::assigned(const Park &park) const {
    const std::optional<Park::Project> &p = park.projects()[_slot];
    return p ? p->scientists : std::vector<int>{};
}

WindowResult AssignWindow::handle(const Event &ev, Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    const std::vector<int> left = available(park);
    const std::vector<int> right = assigned(park);
    _over = Control::kNone;
    int under = 0;
    for (size_t i = 0; i < left.size(); ++i)
        if (placeOf(Control::kAvailableRow, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kAvailableRow;
            under = left[i];
        }
    for (size_t i = 0; i < right.size(); ++i)
        if (placeOf(Control::kAssignedRow, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kAssignedRow;
            under = right[i];
        }
    for (Control c : {Control::kAssign, Control::kUnassign, Control::kOk, Control::kCancel, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kAvailableRow:
    case Control::kAssignedRow:
        _chosen = under;
        return WindowResult::kNone;
    case Control::kAssign:
        if (std::find(left.begin(), left.end(), _chosen) != left.end())
            park.assign(_slot, _chosen);
        return WindowResult::kNone;
    case Control::kUnassign:
        if (std::find(right.begin(), right.end(), _chosen) != right.end())
            park.unassign(_slot, _chosen);
        return WindowResult::kNone;
    case Control::kOk:
    case Control::kCancel:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void AssignWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &staffNames,
                        const ObjectNames &names) const {
    const std::optional<Park::Project> &p = park.projects()[_slot];
    if (!_open || !p)
        return;
    auto state = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kAssignWindow, kit.ui(kAssignTitle, {{16, projectName(park, *p, names)}}));
    kit.button(screen, WindowKit::Button::kClose, kAssignClose, state(Control::kClose));
    for (size_t side = 0; side < 2; ++side) {
        const ScreenRect &panel = kAssignPanels[side];
        const ScreenRect &list = side ? kAssignedList : kAvailableList;
        const std::string label = kit.ui(side ? kAssignedListText : kAvailableText);
        kit.text(screen, panel.x + (panel.w - kit.textWidth(label)) / 2, kAssignLabelY, label);
        kit.piece(screen, "!f_plain", 0, panel);
        const int headerX = list.x + 4;
        kit.header(screen, {headerX, kAssignHeaderY, kAssignNameWidth, 31}, kit.ui(kAssignNameText));
        // "Experience level" broken at its space, as the recording's header has it.
        std::string experience = kit.ui(kAssignExperienceText);
        if (const size_t space = experience.find(' '); space != std::string::npos)
            experience[space] = '\n';
        kit.header(screen, {headerX + kAssignExperienceX, kAssignHeaderY, kAssignExperienceWidth, 31}, experience);
        kit.frame(screen, list);
        const std::vector<int> ids = side ? assigned(park) : available(park);
        const Control control = side ? Control::kAssignedRow : Control::kAvailableRow;
        for (size_t i = 0; i < ids.size(); ++i) {
            const ScreenRect row = placeOf(control, i);
            if (row.y + row.h > list.y + list.h)
                break;
            if (ids[i] == _chosen)
                fill(screen, row, kChosenRow);
            if (const Park::StaffMember *m = park.staffMember(ids[i])) {
                kit.text(screen, row.x + 2, row.y + 1, staffNames.nameOf(*m));
                kit.bar(screen, list.x + kAssignBarX, row.y + 1, kAssignBarWidth,
                        float(m->experience) / float(Park::kMostExperience));
            }
        }
    }
    kit.button(screen, WindowKit::Button::kRight, kAssignArrow, state(Control::kAssign));
    kit.button(screen, WindowKit::Button::kLeft, kUnassignArrow, state(Control::kUnassign));
    kit.frame(screen, kAssignNote);
    const int x = kAssignNote.x + 6;
    const int width = kAssignNote.w - 12;
    int y = kAssignNote.y + 14;
    if (const Park::StaffMember *adviser = consultant(park, *p))
        y = kit.paragraph(screen, x, y, width, kit.ui(kConsultingText, consultantValues(kit, staffNames, *adviser)));
    else if (!consultantKind(park, *p))
        y = kit.paragraph(screen, x, y, width, kit.ui(kNoConsultantNeededText));
    // Only when others are assigned elsewhere, as the recording's.
    size_t others = 0;
    for (size_t slot = 0; slot < Park::kProjectSlots; ++slot)
        if (slot != _slot && park.projects()[slot])
            others += park.projects()[slot]->scientists.size();
    if (others)
        kit.paragraph(screen, x, y + WindowKit::kLineHeight, width,
                      kit.ui(kOthersAssignedText, {{14, std::to_string(others)}}));
    kit.button(screen, WindowKit::Button::kOk, kAssignOk, state(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, kAssignCancel, state(Control::kCancel));
}

// An attraction's financial summary.

ScreenRect FinanceSummaryWindow::okRect() {
    return kSummaryOk;
}

WindowResult FinanceSummaryWindow::handle(const Event &ev) {
    if (!_open || !isClick(ev) || !kSummaryOk.contains(ev.mouseX, ev.mouseY))
        return WindowResult::kNone;
    _open = false;
    return WindowResult::kClosed;
}

void FinanceSummaryWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open || _object >= park.objects().size())
        return;
    const Park::PlacedObject &o = park.objects()[_object];
    kit.window(screen, kSummaryWindow, kit.ui(kFinanceSummaryTitle, {{4, _name}}));
    kit.frame(screen, kSummaryFrame);
    // Users, takings, less its costs, profit last month; profit to date.
    const std::array<std::string, 6> values{std::to_string(o.lastUsers),
                                            money(o.lastTakings),
                                            money(-o.lastCosts),
                                            money(-o.lastGoods),
                                            money(o.lastTakings - o.lastCosts - o.lastGoods),
                                            money(o.profit)};
    int y = kSummaryFrame.y + 8;
    for (size_t i = 0; i < kFinanceRows.size(); ++i) {
        kit.text(screen, kSummaryFrame.x + 8, y, kit.ui(kFinanceRows[i]));
        kit.text(screen, kSummaryFrame.x + kSummaryFrame.w - 10 - kit.textWidth(values[i]), y, values[i]);
        y += 17;
    }
    kit.button(screen, WindowKit::Button::kOk, kSummaryOk, WindowKit::kPlain);
}

// An attraction's Opinion Summary, as the second recording's (ch013
// 1:05:20): two panels a side, each a header over a black list; the
// percentages whole, the middle row what's left of 100, as its 48 percent
// "Okay" and 91 percent "About Right" are.

constexpr ScreenRect kOpinionWindow{80, 66, 533, 288};
constexpr int kSurveyX = 108;
constexpr int kSurveyY = 102;
constexpr ScreenRect kOpinionClose{575, 70, 26, 26};
constexpr ScreenRect kOpinionCancel{570, 315, 30, 30};
struct OpinionPanel {
    ScreenRect panel;
    ScreenRect list;
    int percentX; // right-aligned
    int barX;     // or the value's x, for user statistics
};
constexpr OpinionPanel kGeneralPanel{{99, 121, 247, 131}, {105, 157, 234, 85}, 216, 235};
constexpr OpinionPanel kStatisticsPanel{{99, 261, 247, 79}, {105, 296, 234, 37}, 0, 267};
constexpr OpinionPanel kPricingPanel{{351, 121, 247, 97}, {357, 157, 235, 53}, 466, 489};
constexpr OpinionPanel kReasonsPanel{{351, 225, 247, 81}, {357, 261, 235, 36}, 466, 489};
constexpr int kPanelHeaderX = 22;
constexpr int kPanelHeaderY = 12;
constexpr int kOpinionRow = 16;
constexpr int kOpinionBarW = 100;
constexpr uint32_t kOpinionTitle = 429;
constexpr uint32_t kSurveyDaysText = 430;
constexpr uint32_t kSurveyYesterdayText = 431;
constexpr uint32_t kSurveyStartedText = 432;
constexpr uint32_t kVeryGoodText = 433;     // to Very Poor, 437
constexpr uint32_t kTooExpensiveText = 438; // About Right, A Bargain!
constexpr uint32_t kSmallPortionText = 441;
constexpr uint32_t kPoorQualityText = 442;
constexpr uint32_t kCheapPrizeText = 443;
constexpr uint32_t kLongLineText = 444;
constexpr uint32_t kTooScaryText = 445;
constexpr uint32_t kReasonsText = 446;
constexpr uint32_t kPricingText = 447;
constexpr uint32_t kGeneralOpinionText = 448;
constexpr uint32_t kUserStatisticsText = 449;
constexpr uint32_t kActualUsersText = 450;
constexpr uint32_t kWalkedAwayText = 451;

// Each count as a whole percent of the total, the middle one what's left.
std::vector<int> percents(const std::vector<int> &counts) {
    std::vector<int> out(counts.size(), 0);
    int sum = 0;
    for (int c : counts)
        sum += c;
    if (sum <= 0)
        return out;
    int given = 0;
    for (size_t i = 0; i < counts.size(); ++i)
        if (i != counts.size() / 2) {
            out[i] = counts[i] * 100 / sum;
            given += out[i];
        }
    out[counts.size() / 2] = 100 - given;
    return out;
}

void opinionPanel(Surface &screen, const WindowKit &kit, const OpinionPanel &p, uint32_t header,
                  const std::vector<std::pair<uint32_t, int>> &rows) {
    kit.piece(screen, "!f_plain", 0, p.panel);
    kit.text(screen, p.panel.x + kPanelHeaderX, p.panel.y + kPanelHeaderY, kit.ui(header));
    kit.frame(screen, p.list);
    std::vector<int> counts;
    for (const auto &row : rows)
        counts.push_back(row.second);
    const std::vector<int> shares = percents(counts);
    int y = p.list.y + 8;
    for (size_t i = 0; i < rows.size(); ++i) {
        kit.text(screen, p.list.x + 4, y, kit.ui(rows[i].first));
        const std::string percent = std::to_string(shares[i]) + "%";
        kit.text(screen, p.percentX - kit.textWidth(percent), y, percent);
        kit.bar(screen, p.barX, y + 1, kOpinionBarW, float(shares[i]) / 100);
        y += kOpinionRow;
    }
}

ScreenRect OpinionWindow::placeOf(Control control) {
    switch (control) {
    case Control::kClose:
        return kOpinionClose;
    case Control::kCancel:
        return kOpinionCancel;
    default:
        return {};
    }
}

WindowResult OpinionWindow::handle(const Event &ev) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over =
        under(ev, std::array{std::pair{Control::kClose, kOpinionClose}, std::pair{Control::kCancel, kOpinionCancel}});
    if (!isClick(ev) || _over == Control::kNone)
        return WindowResult::kNone;
    _open = false;
    return WindowResult::kClosed;
}

void OpinionWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open || _object >= park.objects().size())
        return;
    const Park::PlacedObject &o = park.objects()[_object];
    const Attractions::Attraction *a = park.attractions().find(o.id);
    kit.window(screen, kOpinionWindow, kit.ui(kOpinionTitle, {{0, _name}}));
    kit.button(screen, WindowKit::Button::kClose, kOpinionClose,
               _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
    const uint32_t days = park.day() - std::min(park.day(), o.surveyDay);
    kit.text(screen, kSurveyX, kSurveyY,
             days == 0   ? kit.ui(kSurveyStartedText)
             : days == 1 ? kit.ui(kSurveyYesterdayText)
                         : kit.ui(kSurveyDaysText, {{19, std::to_string(days)}}));
    std::vector<std::pair<uint32_t, int>> general;
    for (size_t i = 0; i < o.rated.size(); ++i)
        general.emplace_back(kVeryGoodText + uint32_t(i), o.rated[i]);
    opinionPanel(screen, kit, kGeneralPanel, kGeneralOpinionText, general);
    opinionPanel(screen, kit, kPricingPanel, kPricingText,
                 {{kTooExpensiveText, o.pricey},
                  {kTooExpensiveText + 1, o.opinions - o.pricey - o.cheap},
                  {kTooExpensiveText + 2, o.cheap}});
    // What lets a shop's buyers down, a sideshow's players and a ride's
    // riders (the sideshow's guessed: the recording shows a ride's).
    const bool shop = a && a->kind == Attractions::Kind::kShop;
    const bool sideshow = a && a->kind == Attractions::Kind::kSideshow;
    const int came = o.users + o.walkedAway;
    const std::array<std::pair<uint32_t, int>, 2> reasons =
        shop ? std::array{std::pair{kSmallPortionText, o.smallPortion}, std::pair{kPoorQualityText, o.poorQuality}}
        : sideshow ? std::array{std::pair{kCheapPrizeText, 0}, std::pair{kLongLineText, o.lineTooLong}}
                   : std::array{std::pair{kTooScaryText, o.tooScary}, std::pair{kLongLineText, o.lineTooLong}};
    kit.piece(screen, "!f_plain", 0, kReasonsPanel.panel);
    kit.text(screen, kReasonsPanel.panel.x + kPanelHeaderX, kReasonsPanel.panel.y + kPanelHeaderY,
             kit.ui(kReasonsText));
    kit.frame(screen, kReasonsPanel.list);
    int y = kReasonsPanel.list.y + 8;
    for (const auto &[label, count] : reasons) {
        const int share = came > 0 ? count * 100 / came : 0;
        kit.text(screen, kReasonsPanel.list.x + 4, y, kit.ui(label));
        const std::string percent = std::to_string(share) + "%";
        kit.text(screen, kReasonsPanel.percentX - kit.textWidth(percent), y, percent);
        kit.bar(screen, kReasonsPanel.barX, y + 1, kOpinionBarW, float(share) / 100);
        y += kOpinionRow;
    }
    kit.piece(screen, "!f_plain", 0, kStatisticsPanel.panel);
    kit.text(screen, kStatisticsPanel.panel.x + kPanelHeaderX, kStatisticsPanel.panel.y + kPanelHeaderY,
             kit.ui(kUserStatisticsText));
    kit.frame(screen, kStatisticsPanel.list);
    y = kStatisticsPanel.list.y + 8;
    for (const auto &[label, count] :
         {std::pair{kActualUsersText, o.users}, std::pair{kWalkedAwayText, o.walkedAway}}) {
        kit.text(screen, kStatisticsPanel.list.x + 4, y, kit.ui(label));
        kit.text(screen, kStatisticsPanel.barX, y, std::to_string(count));
        y += kOpinionRow;
    }
    kit.button(screen, WindowKit::Button::kCancel, kOpinionCancel,
               _over == Control::kCancel ? WindowKit::kLit : WindowKit::kPlain);
}

// An info kiosk's window, as the second recording's (ch011 24:57): its
// model, the attraction it promotes and its scrap value, b_select beside
// them opening the chooser; the door, the tick box in its bar, the tick
// and the cross.

constexpr ScreenRect kKioskWindow{108, 92, 482, 236};
constexpr ScreenRect kKioskClose{556, 94, 26, 26};
constexpr ScreenRect kKioskPreview{128, 132, 125, 128};
constexpr ScreenRect kKioskStats{278, 178, 252, 37};
constexpr int kKioskLabelX = 284;
constexpr int kKioskValueX = 406;
constexpr ScreenRect kKioskPromote{540, 180, 32, 32};
constexpr ScreenRect kKioskDoor{141, 280, 36, 36};
constexpr ScreenRect kKioskMenu{189, 285, 30, 30}; // the second recording's ch011 24:51
constexpr ScreenRect kKioskPrevious{227, 285, 30, 30};
constexpr ScreenRect kKioskNext{261, 285, 30, 30};
constexpr ScreenRect kKioskApplyBar{300, 286, 205, 30};
constexpr ScreenRect kKioskOk{512, 287, 28, 28};
constexpr ScreenRect kKioskCancel{547, 287, 28, 28};
constexpr uint32_t kPromotedText = 157;
constexpr uint32_t kKioskScrapText = 156;

void InfoKioskWindow::open(const Park &park, size_t object, std::string name, const LoadedModel *model) {
    _open = true;
    _object = object;
    _name = std::move(name);
    _model = model;
    _applyAll = false;
    _choose = false;
    _openedPromoted = object < park.objects().size() ? park.objects()[object].promoted : -1;
}

ScreenRect InfoKioskWindow::placeOf(Control control) {
    switch (control) {
    case Control::kPromote:
        return kKioskPromote;
    case Control::kDoor:
        return kKioskDoor;
    case Control::kApplyAll:
        return tickIn(kKioskApplyBar);
    case Control::kOk:
        return kKioskOk;
    case Control::kCancel:
        return kKioskCancel;
    case Control::kClose:
        return kKioskClose;
    case Control::kMenu:
        return kKioskMenu;
    case Control::kPrevious:
        return kKioskPrevious;
    case Control::kNext:
        return kKioskNext;
    default:
        return {};
    }
}

void InfoKioskWindow::promote(Park &park, int object) const {
    park.promote(_object, object);
    if (_applyAll)
        for (size_t i = 0; i < park.objects().size(); ++i)
            if (park.objects()[i].id == park.objects()[_object].id)
                park.promote(i, object);
}

WindowResult InfoKioskWindow::handle(const Event &ev, Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = Control::kNone;
    for (int c = int(Control::kPromote); c <= int(Control::kNext); ++c)
        if (placeOf(Control(c)).contains(ev.mouseX, ev.mouseY))
            _over = Control(c);
    if (!isClick(ev) || _object >= park.objects().size())
        return WindowResult::kNone;
    switch (_over) {
    case Control::kPromote:
        _choose = true;
        return WindowResult::kNone;
    case Control::kMenu:
        _menu = true;
        return WindowResult::kNone;
    case Control::kPrevious:
    case Control::kNext:
        _step = _over == Control::kNext ? 1 : -1;
        return WindowResult::kNone;
    case Control::kDoor: {
        const bool open = !park.objects()[_object].open;
        park.setOpen(_object, open);
        if (_applyAll)
            for (size_t i = 0; i < park.objects().size(); ++i)
                if (park.objects()[i].id == park.objects()[_object].id)
                    park.setOpen(i, open);
        return WindowResult::kNone;
    }
    case Control::kApplyAll:
        _applyAll = !_applyAll;
        if (_applyAll)
            promote(park, park.objects()[_object].promoted);
        return WindowResult::kNone;
    case Control::kCancel:
        park.promote(_object, _openedPromoted);
        _open = false;
        return WindowResult::kClosed;
    case Control::kOk:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void InfoKioskWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const std::string &promoted) const {
    if (!_open || _object >= park.objects().size())
        return;
    const Park::PlacedObject &o = park.objects()[_object];
    const auto lit = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kKioskWindow, _name);
    kit.button(screen, WindowKit::Button::kClose, kKioskClose, lit(Control::kClose));
    kit.frame(screen, kKioskPreview);
    if (_model) {
        ModelView mv;
        mv.yaw = float(_clock) / 1000 * kTurnPerSecond;
        drawModelAt(screen, kKioskPreview.x + kInset, kKioskPreview.y + kInset, kKioskPreview.w - 2 * kInset,
                    kKioskPreview.h - 2 * kInset, _rasterizer, *_model, mv);
    }
    kit.frame(screen, kKioskStats);
    kit.text(screen, kKioskLabelX, kKioskStats.y + 6, kit.ui(kPromotedText));
    kit.text(screen, kKioskValueX, kKioskStats.y + 6, o.promoted >= 0 ? promoted : kit.ui(kNoneText));
    kit.text(screen, kKioskLabelX, kKioskStats.y + 22, kit.ui(kKioskScrapText));
    kit.text(screen, kKioskValueX, kKioskStats.y + 22, money(park.scrapValue(_object)));
    kit.piece(screen, "b_select", lit(Control::kPromote), kKioskPromote);
    kit.button(screen, WindowKit::Button::kDoor, kKioskDoor, o.open ? WindowKit::kLit : WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kMenu, kKioskMenu, lit(Control::kMenu));
    kit.button(screen, WindowKit::Button::kLeft, kKioskPrevious, lit(Control::kPrevious));
    kit.button(screen, WindowKit::Button::kRight, kKioskNext, lit(Control::kNext));
    applyAllBox(screen, kit, _applyAll, kit.ui(kApplyInfoKiosksText), kKioskApplyBar);
    kit.button(screen, WindowKit::Button::kOk, kKioskOk, lit(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, kKioskCancel, lit(Control::kCancel));
}

// "Select Attraction to Promote", as the second recording's (ch011
// 24:53): tabs for rides, sideshows and shops, their names a column under
// "Name", in order of their names; the tick or the cross.

constexpr ScreenRect kPromoteWindow{143, 60, 407, 300};
constexpr ScreenRect kPromoteClose{512, 62, 26, 26};
constexpr int kPromoteTabX = 209;
constexpr int kPromoteTabY = 96;
constexpr int kPromoteTabStep = 42;
constexpr int kPromoteTabSide = 36;
constexpr ScreenRect kPromotePanel{180, 140, 277, 210};
constexpr ScreenRect kPromoteHeader{203, 156, 206, 32};
constexpr ScreenRect kPromoteList{195, 193, 220, 143};
constexpr int kPromoteRow = 12;
constexpr ScreenRect kPromoteOk{474, 320, 28, 28};
constexpr ScreenRect kPromoteCancel{509, 320, 28, 28};
constexpr uint32_t kPromoteTitle = 46;
constexpr uint32_t kNameHeaderText = 12;
constexpr std::array<const char *, 3> kPromoteTabs{"tab_arides", "tab_asshows", "tab_ashops"};
constexpr std::array<Attractions::Kind, 3> kPromoteKinds{Attractions::Kind::kRide, Attractions::Kind::kSideshow,
                                                         Attractions::Kind::kShop};
constexpr size_t kChosenPromoteTab = 5;
constexpr Color kPromoteChosen{60, 100, 200};

void PromoteWindow::open(const Park &park, std::vector<Entry> entries, int promoted) {
    _open = true;
    _entries = std::move(entries);
    std::sort(_entries.begin(), _entries.end(), [](const Entry &a, const Entry &b) { return a.name < b.name; });
    _chosen = promoted;
    _tab = 0;
    if (promoted >= 0 && size_t(promoted) < park.objects().size())
        if (const Attractions::Attraction *a = park.attractions().find(park.objects()[size_t(promoted)].id))
            for (size_t t = 0; t < kPromoteKinds.size(); ++t)
                if (kPromoteKinds[t] == a->kind)
                    _tab = t;
    _kinds.clear();
    for (const Entry &e : _entries) {
        const Attractions::Attraction *a = park.attractions().find(park.objects()[e.object].id);
        _kinds.push_back(a ? a->kind : Attractions::Kind::kRide);
    }
}

std::vector<size_t> PromoteWindow::shown() const {
    std::vector<size_t> out;
    for (size_t i = 0; i < _entries.size(); ++i)
        if (_kinds[i] == kPromoteKinds[_tab])
            out.push_back(i);
    return out;
}

ScreenRect PromoteWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kTab:
        return {kPromoteTabX + int(index) * kPromoteTabStep, kPromoteTabY, kPromoteTabSide, kPromoteTabSide};
    case Control::kRow:
        return {kPromoteList.x + 4, kPromoteList.y + 4 + int(index) * kPromoteRow, kPromoteList.w - 8, kPromoteRow};
    case Control::kOk:
        return kPromoteOk;
    case Control::kCancel:
        return kPromoteCancel;
    case Control::kClose:
        return kPromoteClose;
    default:
        return {};
    }
}

WindowResult PromoteWindow::handle(const Event &ev) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    const std::vector<size_t> rows = shown();
    _over = Control::kNone;
    size_t index = 0;
    for (size_t t = 0; t < kPromoteTabs.size(); ++t)
        if (placeOf(Control::kTab, t).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kTab;
            index = t;
        }
    for (size_t r = 0; r < rows.size(); ++r)
        if (placeOf(Control::kRow, r).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kRow;
            index = r;
        }
    for (Control c : {Control::kOk, Control::kCancel, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kTab:
        _tab = index;
        return WindowResult::kNone;
    case Control::kRow:
        _chosen = int(_entries[rows[index]].object);
        return WindowResult::kNone;
    case Control::kOk:
        _open = false;
        return WindowResult::kChose;
    case Control::kCancel:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void PromoteWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    const auto lit = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kPromoteWindow, kit.ui(kPromoteTitle));
    kit.button(screen, WindowKit::Button::kClose, kPromoteClose, lit(Control::kClose));
    for (size_t t = 0; t < kPromoteTabs.size(); ++t)
        kit.piece(screen, kPromoteTabs[t], _tab == t ? kChosenPromoteTab : WindowKit::kPlain,
                  placeOf(Control::kTab, t));
    kit.piece(screen, "!f_plain", 0, kPromotePanel);
    kit.header(screen, kPromoteHeader, kit.ui(kNameHeaderText));
    kit.frame(screen, kPromoteList);
    const std::vector<size_t> rows = shown();
    for (size_t r = 0; r < rows.size(); ++r) {
        const ScreenRect at = placeOf(Control::kRow, r);
        if (at.y + at.h > kPromoteList.y + kPromoteList.h)
            break;
        const Entry &e = _entries[rows[r]];
        if (int(e.object) == _chosen)
            fillRect(screen, at, kPromoteChosen);
        kit.text(screen, at.x + 2, at.y + 1, e.name);
    }
    kit.button(screen, WindowKit::Button::kOk, kPromoteOk, lit(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, kPromoteCancel, lit(Control::kCancel));
}

// Naming an attraction.

std::array<std::string, 2> RenameWindow::lines(const std::string &name) {
    size_t end = name.size();
    const size_t last = name.rfind(' ');
    if (last != std::string::npos && last + 1 < name.size() &&
        name.find_first_not_of("0123456789", last + 1) == std::string::npos)
        end = last;
    const size_t at = name.rfind(' ', end == 0 ? 0 : end - 1);
    if (at == std::string::npos || at >= end)
        return {name, ""};
    return {name.substr(0, at), name.substr(at + 1)};
}

std::string RenameWindow::typed() const {
    return _lines[1].empty() ? _lines[0] : _lines[0].empty() ? _lines[1] : _lines[0] + " " + _lines[1];
}

ScreenRect RenameWindow::placeOf(Control control) {
    switch (control) {
    case Control::kFirst:
        return kRenameFields[0];
    case Control::kSecond:
        return kRenameFields[1];
    case Control::kOk:
        return kRenameOk;
    case Control::kCancel:
        return kRenameCancel;
    case Control::kClose:
        return kRenameClose;
    case Control::kNone:
        break;
    }
    return {};
}

WindowResult RenameWindow::handle(const Event &ev) {
    if (!_open)
        return WindowResult::kNone;
    std::string &line = _lines[_field];
    if (ev.type == EventType::kTextInput) {
        if (std::exchange(_chosenText, false))
            line.clear();
        for (char c : std::string_view(ev.text))
            if (line.size() < kLongestName && static_cast<unsigned char>(c) >= ' ')
                line.push_back(c);
        return WindowResult::kNone;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kBackspace) {
        if (std::exchange(_chosenText, false)) {
            line.clear();
            return WindowResult::kNone;
        }
        // A whole character off, its UTF-8 continuation bytes and all.
        while (!line.empty() && (static_cast<unsigned char>(line.back()) & 0xC0) == 0x80)
            line.pop_back();
        if (!line.empty())
            line.pop_back();
        return WindowResult::kNone;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kTab) {
        _field = 1 - _field;
        _chosenText = false;
        return WindowResult::kNone;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
        _open = false;
        return WindowResult::kClosed;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kReturn) {
        _open = false;
        return WindowResult::kChose;
    }
    if (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown)
        return WindowResult::kNone;
    _over = Control::kNone;
    for (Control c : {Control::kFirst, Control::kSecond, Control::kOk, Control::kCancel, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kFirst:
    case Control::kSecond:
        _field = _over == Control::kFirst ? 0 : 1;
        _chosenText = false;
        return WindowResult::kNone;
    case Control::kOk:
        _open = false;
        return WindowResult::kChose;
    case Control::kCancel:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    case Control::kNone:
        break;
    }
    return WindowResult::kNone;
}

void RenameWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    const auto lit = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kRenameWindow, kit.ui(kRenameItemText + (_park ? 2 : _staff ? 1 : 0)));
    kit.button(screen, WindowKit::Button::kClose, kRenameClose, lit(Control::kClose));
    for (size_t i = 0; i < kRenameFields.size(); ++i) {
        const ScreenRect &f = kRenameFields[i];
        kit.frame(screen, f);
        const int y = f.y + (f.h - WindowKit::kLineHeight) / 2 + 1;
        const int width = kit.textWidth(_lines[i]);
        if (i == _field && _chosenText && width > 0)
            fill(screen, {f.x + 7, y - 1, width + 2, WindowKit::kLineHeight}, WindowKit::kFieldSelection);
        kit.text(screen, f.x + 8, y, _lines[i]);
        if (i == _field && !_chosenText)
            fill(screen, {f.x + 9 + width, y - 1, 2, WindowKit::kLineHeight}, WindowKit::kFieldSelection);
    }
    kit.button(screen, WindowKit::Button::kOk, kRenameOk, lit(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, kRenameCancel, lit(Control::kCancel));
}

// The money's windows, laid out by guess in the others' style: the
// recording opens none of them.

namespace {

constexpr uint32_t kFinancialStatisticsTitle = 386;
constexpr uint32_t kBankBalanceText = 387;
constexpr uint32_t kParkValueText = 388;
constexpr uint32_t kTotalIncomeText = 389;
constexpr uint32_t kGateTakingsText = 390; // then rides', shops', sideshows', facilities'
constexpr uint32_t kTotalExpenditureText = 395;
constexpr uint32_t kNewAttractionsText = 396; // then running costs, wages
constexpr uint32_t kLastMonthText = 399;
constexpr uint32_t kTakingsText = 400; // then less expenditure, balance
constexpr uint32_t kAvailableLoansText = 403;
constexpr uint32_t kOutstandingLoansText = 404;
constexpr uint32_t kOutstandingTabText = 405;
constexpr uint32_t kAvailableTabText = 406;
constexpr std::array<uint32_t, 6> kAvailableColumns{407, 409, 408, 410, 411, 412};
constexpr std::array<uint32_t, 6> kOutstandingColumns{407, 413, 414, 410, 411, 415};
constexpr uint32_t kRepayTitle = 416;
constexpr uint32_t kRepayText = 417;
constexpr uint32_t kCantRepayTitle = 418;
constexpr uint32_t kCantRepayText = 419;
constexpr uint32_t kTakeTitle = 420;
constexpr uint32_t kTakeText = 421;
constexpr uint32_t kSharePortfolioTitle = 844;
constexpr uint32_t kPortfolioFor = 469;
constexpr uint32_t kSharePriceText = 466;
constexpr uint32_t kSharesOwnedText = 467;
constexpr uint32_t kPortfolioValueText = 468;
constexpr uint32_t kStakeText = 470;
constexpr uint32_t kAttractionFinanceTitle = 179;
constexpr uint32_t kPriceKindText = 184; // ride, shop, sideshow, bathroom, photo, park entry
constexpr uint32_t kAdjustmentTypeText = 180;
constexpr uint32_t kSetToAmountText = 181; // then $ change, % change

// As the third recording's at ch016 57:37 (and 38:34), measured at 640 by
// 480: the lines' buttons down the left, a gap after the park's value,
// the spans' tabs over the graph and the summary below it.
constexpr ScreenRect kStatsWindow{69, 2, 559, 414};
constexpr ScreenRect kStatsHelp{556, 4, 26, 26};
constexpr ScreenRect kStatsClose{585, 4, 26, 26};
constexpr ScreenRect kStatsPanel{83, 43, 494, 364};
constexpr ScreenRect kStatsSpan{295, 49, 78, 22}; // 1 year; 3 and 12 after it
constexpr int kStatsSpanStep = 84;
constexpr uint32_t kOneYearText = 872; // then 3 years, 12
constexpr ScreenRect kStatsLine{90, 80, 135, 22};
constexpr int kStatsLineStep = 26;
constexpr int kStatsLineGap = 8;                  // after the park's value
constexpr ScreenRect kStatsLamp{230, 77, 32, 26}; // graphlight's: its lead runs from the button
constexpr ScreenRect kStatsGraph{270, 81, 297, 222};
constexpr ScreenRect kStatsGrid{285, 107, 260, 163};
constexpr ScreenRect kStatsSummary{300, 316, 237, 79};
constexpr int kSummaryLabelX = 307;
constexpr int kSummaryValueRight = 531;
constexpr int kSummaryTitleY = 325;
constexpr int kSummaryRowY = 346;
constexpr int kSummaryRowStep = 17;
constexpr ScreenRect kStatsCancel{584, 375, 32, 32};
constexpr Color kStatsLoss{255, 20, 0};
constexpr std::array<int, 3> kStatsSpanYears{1, 3, 12};
// graphlight's lit meshes, 1 to 10: line n has mesh n + 1, as the
// recording's bank balance, total income and total expenditure; the last
// two lines, past the meshes, start them again (guessed).
constexpr std::array<Color, 10> kLampColors{{{255, 255, 0},
                                             {255, 0, 172},
                                             {255, 0, 0},
                                             {0, 213, 255},
                                             {255, 131, 0},
                                             {164, 255, 0},
                                             {255, 106, 98},
                                             {164, 74, 255},
                                             {0, 255, 172},
                                             {0, 82, 255}}};
size_t lampOf(size_t line) {
    return line % kLampColors.size() + 1;
}
// A line's colour, its lamp's a little darker, as the recording's yellow
// and Park Statistics' are (guessed).
Color lineColor(size_t line) {
    const Color lamp = kLampColors[lampOf(line) - 1];
    return {uint8_t(lamp.r * 7 / 8), uint8_t(lamp.g * 7 / 8), uint8_t(lamp.b * 7 / 8)};
}

// Loans, as the second recording's (ch011 6:20, ch013 3:04): both lists
// in the same six columns' places, the names from the left, the term and
// rate in their middles, the sums to the right.
constexpr ScreenRect kLoansWindow{83, 67, 528, 300};
constexpr ScreenRect kLoansHelp{538, 70, 26, 26};
constexpr ScreenRect kLoansClose{567, 70, 26, 26};
constexpr ScreenRect kAvailableTab{120, 106, 90, 26};
constexpr ScreenRect kOutstandingTab{214, 106, 92, 26};
constexpr int kLoansTabInset = 3; // the button within its tab
constexpr ScreenRect kLoansPanel{99, 134, 498, 170};
constexpr std::array<ScreenRect, 6> kLoanHeaders{{{119, 150, 98, 33},
                                                  {222, 150, 62, 33},
                                                  {291, 150, 62, 33},
                                                  {358, 150, 60, 33},
                                                  {424, 150, 60, 33},
                                                  {488, 150, 62, 33}}};
enum class Align : uint8_t { kLeft, kMiddle, kRight };
constexpr std::array<Align, 6> kLoanAlign{Align::kLeft,   Align::kRight, Align::kMiddle,
                                          Align::kMiddle, Align::kRight, Align::kRight};
constexpr ScreenRect kLoanList{114, 189, 438, 101};
constexpr int kLoanRowY = 191;
constexpr int kLoanRow = 10;
constexpr int kLoanNameX = 117;
constexpr ScreenRect kLoansOk{530, 309, 30, 30};
constexpr ScreenRect kLoansCancel{565, 309, 30, 30};
constexpr Color kLoanChosen{36, 107, 155};
constexpr Color kOwingText{220, 40, 40};

constexpr ScreenRect kPortfolioWindow{150, 130, 340, 200};
constexpr ScreenRect kPortfolioFrame{165, 168, 310, 108};
constexpr ScreenRect kPortfolioOk{452, 290, 28, 28};
constexpr int kPortfolioLine = 17;

constexpr ScreenRect kPricesWindow{150, 110, 340, 250};
constexpr ScreenRect kPricesClose{456, 114, 26, 26};
constexpr ScreenRect kPricesKindLeft{170, 156, 26, 26};
constexpr ScreenRect kPricesKindRight{444, 156, 26, 26};
constexpr ScreenRect kPricesCurrent{170, 190, 300, 26};
constexpr ScreenRect kPricesLeft{170, 250, 26, 26};
constexpr ScreenRect kPricesRight{444, 250, 26, 26};
constexpr ScreenRect kPricesMinus{250, 284, 26, 26};
constexpr ScreenRect kPricesPlus{364, 284, 26, 26};
constexpr ScreenRect kPricesOk{452, 322, 28, 28};
// The kinds of price the arrows go through; photos aren't sold yet.
constexpr std::array<Park::PriceKind, 5> kPriceKinds{Park::PriceKind::kRide, Park::PriceKind::kShop,
                                                     Park::PriceKind::kSideshow, Park::PriceKind::kBathroom,
                                                     Park::PriceKind::kEntry};

constexpr int kMessageWidth = 400;
constexpr int kMessageX = 120;
constexpr int kMessageY = 60;

// A label at the left of a frame, its value at the right.
void row(Surface &screen, const WindowKit &kit, const ScreenRect &frame, int y, const std::string &label,
         const std::string &value, int indent = 0) {
    kit.text(screen, frame.x + 8 + indent, y, label);
    kit.text(screen, frame.x + frame.w - 10 - kit.textWidth(value), y, value);
}

} // namespace

// Financial Statistics.

ScreenRect FinanceStatsWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kSpan:
        return {kStatsSpan.x + int(index) * kStatsSpanStep, kStatsSpan.y, kStatsSpan.w, kStatsSpan.h};
    case Control::kLine:
        return {kStatsLine.x, kStatsLine.y + int(index) * kStatsLineStep + (index >= 2 ? kStatsLineGap : 0),
                kStatsLine.w, kStatsLine.h};
    case Control::kClose:
        return kStatsClose;
    case Control::kCancel:
        return kStatsCancel;
    case Control::kNone:
        break;
    }
    return {};
}

// The bank balance and the park's value as they stood at each month's end,
// the rest each month's takings or costs; the span's start as Park
// Statistics' is, the opening the money the park opened with and nothing
// else (guessed).
std::vector<int> FinanceStatsWindow::points(const Park &park, size_t span, size_t line, int &months) {
    months = kStatsSpanYears[std::min(span, kStatsSpanYears.size() - 1)] * 12;
    const std::vector<Park::MonthEnd> &history = park.history();
    const size_t first = history.size() / size_t(months) * size_t(months);
    const auto value = [&](size_t end) {
        if (end == 0)
            return line == 0 ? park.initialCash() : 0;
        const Park::MonthEnd &m = history[end - 1];
        switch (line) {
        case 0:
            return m.cash;
        case 1:
            return m.parkValue;
        case 2:
            return Park::income(m.accounts);
        case 8:
            return Park::expenditure(m.accounts);
        case 9:
        case 10:
        case 11:
            return m.accounts[size_t(Park::Ledger::kBuilding) + line - 9];
        default:
            return m.accounts[line - 3];
        }
    };
    std::vector<int> out;
    for (size_t end = first; end <= history.size(); ++end)
        out.push_back(value(end));
    return out;
}

WindowResult FinanceStatsWindow::handle(const Event &ev) {
    if (!_open)
        return WindowResult::kNone;
    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
        _open = false;
        return WindowResult::kClosed;
    }
    if (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown)
        return WindowResult::kNone;
    _over = Control::kNone;
    for (size_t i = 0; i < kStatsSpanYears.size(); ++i)
        if (placeOf(Control::kSpan, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kSpan;
            _overIndex = i;
        }
    for (size_t i = 0; i < kLines; ++i)
        if (placeOf(Control::kLine, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kLine;
            _overIndex = i;
        }
    for (Control c : {Control::kClose, Control::kCancel})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kSpan:
        _span = _overIndex;
        break;
    case Control::kLine:
        _shown[_overIndex] = !_shown[_overIndex];
        break;
    case Control::kClose:
    case Control::kCancel:
        _open = false;
        return WindowResult::kClosed;
    case Control::kNone:
        break;
    }
    return WindowResult::kNone;
}

void FinanceStatsWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open)
        return;
    const auto lit = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kStatsWindow, kit.ui(kFinancialStatisticsTitle));
    kit.piece(screen, "b_help", 0, kStatsHelp);
    kit.button(screen, WindowKit::Button::kClose, kStatsClose, lit(Control::kClose));
    kit.panel(screen, kStatsPanel);
    for (size_t i = 0; i < kStatsSpanYears.size(); ++i)
        kit.header(screen, placeOf(Control::kSpan, i), kit.ui(kOneYearText + uint32_t(i)), false, i == _span);
    for (size_t i = 0; i < kLines; ++i) {
        const ScreenRect button = placeOf(Control::kLine, i);
        kit.header(screen, button, kit.ui(kBankBalanceText + uint32_t(i)), false, _shown[i]);
        kit.piece(screen, "graphlight", _shown[i] ? lampOf(i) : 0,
                  {kStatsLamp.x, button.y + kStatsLamp.y - kStatsLine.y, kStatsLamp.w, kStatsLamp.h});
    }

    // All the lines shown on one scale, from the highest down to nothing,
    // or to the lowest when it's below (guessed).
    kit.frame(screen, kStatsGraph);
    int months = 12;
    std::vector<std::vector<int>> lines(kLines);
    int low = 0;
    int high = 1;
    for (size_t i = 0; i < kLines; ++i)
        if (_shown[i]) {
            lines[i] = points(park, _span, i, months);
            low = std::min(low, *std::min_element(lines[i].begin(), lines[i].end()));
            high = std::max(high, *std::max_element(lines[i].begin(), lines[i].end()));
        }
    kit.graphGrid(screen, kStatsGrid, 12);
    for (size_t i = 0; i < kLines; ++i)
        if (_shown[i])
            kit.graphLine(screen, kStatsGrid, lines[i], months, low, high, lineColor(i));

    kit.frame(screen, kStatsSummary);
    const std::string title = kit.ui(kLastMonthText);
    kit.text(screen, kStatsSummary.x + (kStatsSummary.w - kit.textWidth(title)) / 2, kSummaryTitleY, title);
    const Park::Accounts &month = park.lastMonth();
    const int balance = Park::income(month) - Park::expenditure(month);
    int y = kSummaryRowY;
    for (auto [label, amount] :
         {std::pair{kTakingsText, Park::income(month)}, std::pair{kTakingsText + 1, Park::expenditure(month)},
          std::pair{kTakingsText + 2, balance}}) {
        const std::string value = money(amount);
        kit.text(screen, kSummaryLabelX, y, kit.ui(label));
        kit.text(screen, kSummaryValueRight - kit.textWidth(value), y, value,
                 amount < 0 ? kStatsLoss : Color{255, 255, 255});
        y += kSummaryRowStep;
    }
    kit.button(screen, WindowKit::Button::kCancel, kStatsCancel, lit(Control::kCancel));
}

// Loans.

ScreenRect LoansWindow::placeOf(Control control, size_t row) {
    switch (control) {
    case Control::kAvailable:
        return kAvailableTab;
    case Control::kOutstanding:
        return kOutstandingTab;
    case Control::kRow:
        return {kLoanList.x + 1, kLoanRowY + int(row) * kLoanRow, kLoanList.w - 2, kLoanRow};
    case Control::kOk:
        return kLoansOk;
    case Control::kCancel:
        return kLoansCancel;
    case Control::kClose:
        return kLoansClose;
    case Control::kNone:
        break;
    }
    return {};
}

WindowResult LoansWindow::handle(const Event &ev, Park &park) {
    if (!_open)
        return WindowResult::kNone;
    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
        if (std::exchange(_asking, Asking::kNothing) == Asking::kNothing)
            _open = false;
        return _open ? WindowResult::kNone : WindowResult::kClosed;
    }
    if (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown)
        return WindowResult::kNone;
    // Asking, only the dialog's buttons count; yes takes or repays the
    // loan, the window left open on what's left, as the recordings' were on
    // taking one (ch011 6:24, ch016 15:24).
    if (_asking != Asking::kNothing) {
        _overDialog = WindowKit::dialogControl(ev.mouseX, ev.mouseY);
        if (!isClick(ev) || _overDialog == WindowKit::DialogControl::kNone)
            return WindowResult::kNone;
        const Asking asked = std::exchange(_asking, Asking::kNothing);
        if (_overDialog != WindowKit::DialogControl::kYes || asked == Asking::kCantRepay)
            return WindowResult::kNone;
        if (asked == Asking::kTake) {
            const std::vector<Park::Loan> offers = park.availableLoans();
            if (_row < offers.size())
                park.takeLoan(offers[_row].offer);
        } else {
            park.repayLoan(_row);
        }
        _row = 0;
        return WindowResult::kChose;
    }
    const size_t rows = _outstanding ? park.loans().size() : park.availableLoans().size();
    size_t under = 0;
    _over = Control::kNone;
    for (size_t i = 0; i < rows; ++i)
        if (placeOf(Control::kRow, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kRow;
            under = i;
        }
    for (Control c : {Control::kAvailable, Control::kOutstanding, Control::kOk, Control::kCancel, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kAvailable:
    case Control::kOutstanding:
        _outstanding = _over == Control::kOutstanding;
        _row = 0;
        return WindowResult::kNone;
    case Control::kRow:
        _row = under;
        return WindowResult::kNone;
    case Control::kOk:
        // With none to take or repay, the tick only closes it (guessed).
        if (_row >= rows) {
            _open = false;
            return WindowResult::kClosed;
        }
        _asking = !_outstanding                               ? Asking::kTake
                  : park.cash() >= park.loans()[_row].balance ? Asking::kRepay
                                                              : Asking::kCantRepay;
        _overDialog = WindowKit::DialogControl::kNone;
        return WindowResult::kNone;
    case Control::kCancel:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    case Control::kNone:
        break;
    }
    return WindowResult::kNone;
}

void LoansWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open)
        return;
    const auto lit = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kLoansWindow, kit.ui(_outstanding ? kOutstandingLoansText : kAvailableLoansText));
    kit.piece(screen, "b_help", 0, kLoansHelp);
    kit.button(screen, WindowKit::Button::kClose, kLoansClose, lit(Control::kClose));
    for (auto [tab, text, shown] : {std::tuple{kAvailableTab, kAvailableTabText, !_outstanding},
                                    std::tuple{kOutstandingTab, kOutstandingTabText, _outstanding}}) {
        kit.panel(screen, tab);
        kit.header(
            screen,
            {tab.x + kLoansTabInset, tab.y + kLoansTabInset, tab.w - 2 * kLoansTabInset, tab.h - 2 * kLoansTabInset},
            kit.ui(text), false, shown);
    }
    kit.panel(screen, kLoansPanel);
    const std::array<uint32_t, 6> &columns = _outstanding ? kOutstandingColumns : kAvailableColumns;
    for (size_t c = 0; c < columns.size(); ++c)
        kit.header(screen, kLoanHeaders[c], kit.ui(columns[c]));
    kit.frame(screen, kLoanList);
    const auto percent = [](float rate) {
        char text[16];
        std::snprintf(text, sizeof text, "%g%%", double(rate));
        return std::string(text);
    };
    std::vector<std::array<std::string, 6>> cells;
    if (_outstanding) {
        for (const Park::Loan &l : park.loans())
            cells.push_back({kit.lender(l.lender), money(l.amount), std::to_string(l.monthsLeft), percent(l.rate),
                             money(l.repayment), money(l.balance)});
    } else {
        for (const Park::Loan &l : park.availableLoans())
            cells.push_back({kit.lender(l.lender), money(l.amount), std::to_string(l.months), percent(l.rate),
                             money(l.repayment), money(l.totalPayable())});
    }
    // What's owed in red, as the recording's outstanding loans.
    const Color text = _outstanding ? kOwingText : Color{255, 255, 255};
    for (size_t r = 0; r < cells.size(); ++r) {
        const ScreenRect place = placeOf(Control::kRow, r);
        if (place.y + place.h > kLoanList.y + kLoanList.h)
            break;
        if (r == _row)
            fill(screen, place, kLoanChosen);
        for (size_t c = 0; c < cells[r].size(); ++c) {
            const ScreenRect &h = kLoanHeaders[c];
            const int width = kit.textWidth(cells[r][c]);
            const int x = kLoanAlign[c] == Align::kLeft     ? kLoanNameX
                          : kLoanAlign[c] == Align::kMiddle ? h.x + (h.w - width) / 2
                                                            : h.x + h.w - 2 - width;
            kit.text(screen, x, place.y, cells[r][c], text);
        }
    }
    kit.button(screen, WindowKit::Button::kOk, kLoansOk, lit(Control::kOk));
    kit.button(screen, WindowKit::Button::kCancel, kLoansCancel, lit(Control::kCancel));
    if (_asking == Asking::kNothing)
        return;
    int amount = 0;
    if (_asking == Asking::kTake && _row < park.availableLoans().size())
        amount = park.availableLoans()[_row].amount;
    else if (_asking != Asking::kTake && _row < park.loans().size())
        amount = park.loans()[_row].balance;
    const std::map<int, std::string> sum{{18, std::to_string(amount)}};
    const uint32_t title = _asking == Asking::kTake    ? kTakeTitle
                           : _asking == Asking::kRepay ? kRepayTitle
                                                       : kCantRepayTitle;
    const uint32_t body = _asking == Asking::kTake    ? kTakeText
                          : _asking == Asking::kRepay ? kRepayText
                                                      : kCantRepayText;
    kit.dialog(screen, kit.ui(title) + "\n\n" + kit.ui(body, sum), _overDialog);
}

// The Share Portfolio.

ScreenRect PortfolioWindow::okRect() {
    return kPortfolioOk;
}

WindowResult PortfolioWindow::handle(const Event &ev) {
    if (!_open || !isClick(ev) || !kPortfolioOk.contains(ev.mouseX, ev.mouseY))
        return WindowResult::kNone;
    _open = false;
    return WindowResult::kClosed;
}

void PortfolioWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open)
        return;
    // "Portfolio details for {0}, {12}": the player's name and rank (guessed).
    kit.window(screen, kPortfolioWindow,
               _owner.empty() ? kit.ui(kSharePortfolioTitle)
                              : kit.ui(kPortfolioFor, {{0, _owner}, {12, kit.rank(_rank)}}));
    kit.frame(screen, kPortfolioFrame);
    const Park::Shares &shares = park.shares();
    int y = kPortfolioFrame.y + 8;
    for (auto [label, value] :
         {std::pair{kSharePriceText, money(shares.price)}, std::pair{kSharesOwnedText, std::to_string(shares.owned)},
          std::pair{kPortfolioValueText, money(shares.owned * shares.price)}}) {
        row(screen, kit, kPortfolioFrame, y, kit.ui(label), value);
        y += kPortfolioLine;
    }
    // A whole percent, as the Personnel File shows it ("3%" for 1,000 of 30,000).
    const int stake = shares.issued > 0 ? shares.owned * 100 / shares.issued : 0;
    kit.paragraph(screen, kPortfolioFrame.x + 8, y + 6, kPortfolioFrame.w - 16,
                  kit.ui(kStakeText, {{21, std::to_string(stake)}}));
    kit.button(screen, WindowKit::Button::kOk, kPortfolioOk, WindowKit::kPlain);
}

// Attraction Finance Controls.

ScreenRect AttractionFinanceWindow::placeOf(Control control) {
    switch (control) {
    case Control::kKindLeft:
        return kPricesKindLeft;
    case Control::kKindRight:
        return kPricesKindRight;
    case Control::kLeft:
        return kPricesLeft;
    case Control::kRight:
        return kPricesRight;
    case Control::kMinus:
        return kPricesMinus;
    case Control::kPlus:
        return kPricesPlus;
    case Control::kOk:
        return kPricesOk;
    case Control::kClose:
        return kPricesClose;
    default:
        return {};
    }
}

WindowResult AttractionFinanceWindow::handle(const Event &ev, Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = Control::kNone;
    for (Control c : {Control::kKindLeft, Control::kKindRight, Control::kLeft, Control::kRight, Control::kMinus,
                      Control::kPlus, Control::kOk, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!isClick(ev))
        return WindowResult::kNone;
    constexpr int kHows = 3;
    const size_t at = size_t(std::find(kPriceKinds.begin(), kPriceKinds.end(), _kind) - kPriceKinds.begin());
    switch (_over) {
    case Control::kKindLeft:
    case Control::kKindRight:
        _kind = kPriceKinds[(at + (_over == Control::kKindRight ? 1 : kPriceKinds.size() - 1)) % kPriceKinds.size()];
        return WindowResult::kNone;
    case Control::kLeft:
    case Control::kRight:
        _how = Park::Adjustment((int(_how) + (_over == Control::kRight ? 1 : kHows - 1)) % kHows);
        return WindowResult::kNone;
    case Control::kMinus:
    case Control::kPlus:
        _amount += _over == Control::kPlus ? 1 : -1;
        return WindowResult::kNone;
    case Control::kOk:
        park.adjustPrices(_kind, _how, _amount);
        _amount = 0;
        return WindowResult::kChose;
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void AttractionFinanceWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open)
        return;
    kit.window(screen, kPricesWindow, kit.ui(kAttractionFinanceTitle));
    kit.button(screen, WindowKit::Button::kClose, kPricesClose,
               _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
    auto picker = [&](const ScreenRect &left, const ScreenRect &right, Control l, Control r, const std::string &label) {
        kit.button(screen, WindowKit::Button::kLeft, left, _over == l ? WindowKit::kLit : WindowKit::kPlain);
        kit.button(screen, WindowKit::Button::kRight, right, _over == r ? WindowKit::kLit : WindowKit::kPlain);
        kit.text(screen, (left.x + left.w + right.x - kit.textWidth(label)) / 2, left.y + 8, label);
    };
    picker(kPricesKindLeft, kPricesKindRight, Control::kKindLeft, Control::kKindRight,
           kit.ui(kPriceKindText + uint32_t(_kind)));
    // The kind's prices as they stand: their average.
    int total = 0;
    int count = 0;
    if (_kind == Park::PriceKind::kEntry) {
        total = park.admissionFee();
        count = 1;
    }
    for (const Park::Queue &q : park.queues()) {
        const Attractions::Attraction *a =
            q.object >= 0 ? park.attractions().find(park.objects()[size_t(q.object)].id) : nullptr;
        const bool match = a && ((_kind == Park::PriceKind::kRide && a->kind == Attractions::Kind::kRide) ||
                                 (_kind == Park::PriceKind::kShop && a->kind == Attractions::Kind::kShop) ||
                                 (_kind == Park::PriceKind::kSideshow && a->kind == Attractions::Kind::kSideshow) ||
                                 (_kind == Park::PriceKind::kBathroom && a->kind == Attractions::Kind::kFacility));
        if (match) {
            total += q.fare;
            ++count;
        }
    }
    kit.frame(screen, kPricesCurrent);
    const std::string current = count ? money(total / count) : "-";
    kit.text(screen, kPricesCurrent.x + (kPricesCurrent.w - kit.textWidth(current)) / 2, kPricesCurrent.y + 9, current);
    kit.text(screen, kPricesLeft.x, kPricesLeft.y - 18, kit.ui(kAdjustmentTypeText));
    picker(kPricesLeft, kPricesRight, Control::kLeft, Control::kRight, kit.ui(kSetToAmountText + uint32_t(_how)));
    kit.button(screen, WindowKit::Button::kMinus, kPricesMinus,
               _over == Control::kMinus ? WindowKit::kLit : WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kPlus, kPricesPlus,
               _over == Control::kPlus ? WindowKit::kLit : WindowKit::kPlain);
    const std::string amount = _how == Park::Adjustment::kPercent ? std::to_string(_amount) + " %" : money(_amount);
    kit.text(screen, (kPricesMinus.x + kPricesMinus.w + kPricesPlus.x - kit.textWidth(amount)) / 2, kPricesMinus.y + 8,
             amount);
    kit.button(screen, WindowKit::Button::kOk, kPricesOk, _over == Control::kOk ? WindowKit::kLit : WindowKit::kPlain);
}

// A message.

namespace {

// Its text and lines, as they're drawn.
std::vector<std::string> messageLines(const WindowKit &kit, const Park::Message &m) {
    return kit.messageText(m);
}

// How tall it is: measured by drawing it where it can't be seen.
int messageHeight(const WindowKit &kit, const Park::Message &m) {
    Surface scratch;
    scratch.create(kMessageWidth, 1, PixelFormat::kRGBA32);
    int y = 44;
    for (const std::string &text : messageLines(kit, m))
        y = kit.paragraph(scratch, 18, y, kMessageWidth - 36, text) + 4;
    return y + 56;
}

ScreenRect messageOk(int height) {
    return {kMessageX + kMessageWidth - 44, kMessageY + height - 40, 28, 28};
}

} // namespace

ScreenRect MessageWindow::okRect() const {
    return messageOk(_height);
}

WindowResult MessageWindow::handle(const Event &ev) {
    if (!_open || !isClick(ev) || !okRect().contains(ev.mouseX, ev.mouseY))
        return WindowResult::kNone;
    _open = false;
    return WindowResult::kClosed;
}

void MessageWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    const int height = messageHeight(kit, _message);
    _height = height;
    kit.window(screen, {kMessageX, kMessageY, kMessageWidth, height}, kit.messageTitle(_message));
    kit.frame(screen, {kMessageX + 12, kMessageY + 36, kMessageWidth - 24, height - 84});
    int y = kMessageY + 44;
    for (const std::string &text : messageLines(kit, _message))
        y = kit.paragraph(screen, kMessageX + 18, y, kMessageWidth - 36, text) + 4;
    kit.button(screen, WindowKit::Button::kOk, messageOk(height), WindowKit::kPlain);
}

// Choosing an ability to learn, and staff to clear the obstacle: laid
// out by guess, in the staff list's style.

namespace {

constexpr uint32_t kSelectAbilityText = 705;
constexpr uint32_t kAbilityColumnText = 706;
// "There are currently no special abilities available for janitors", for
// engineers, gardeners, guards; entertainers and scientists can't learn.
constexpr std::array<uint32_t, Park::kStaffKinds> kNoAbilitiesText{708, 707, 709, 710, 711, 712};
constexpr uint32_t kAlreadyTrainedText = 714;
constexpr uint32_t kLoseAbilityText = 715;
constexpr uint32_t kSelectEmployeeText = 695;
constexpr std::array<uint32_t, 5> kEmployeeColumns{696, 697, 698, 699, 700};
constexpr ScreenRect kChooseWindow{80, 70, 480, 340};
constexpr ScreenRect kChooseList{95, 132, 450, 200};
constexpr int kChooseRow = 16;
constexpr ScreenRect kChooseNote{95, 338, 340, 54};
constexpr ScreenRect kChooseOk{482, 362, 28, 28};
constexpr ScreenRect kChooseCancel{516, 364, 26, 26};
// Select An Employee, as the second recording's at ch008 4:00.
constexpr ScreenRect kEmployeeWindow{61, 39, 569, 341};
constexpr ScreenRect kEmployeeClose{594, 42, 22, 22};
constexpr int kEmployeeTabX = 100;
constexpr int kEmployeeTabY = 75;
constexpr ScreenRect kEmployeePage{75, 122, 548, 209};
constexpr std::array<ScreenRect, 5> kEmployeeHeaders{
    {{93, 139, 92, 32}, {189, 139, 94, 32}, {287, 139, 93, 32}, {384, 139, 93, 32}, {481, 139, 94, 32}}};
constexpr ScreenRect kEmployeeList{89, 175, 490, 143};
constexpr int kEmployeeRow = 10;
constexpr ScreenRect kEmployeeOk{556, 338, 30, 30};
constexpr ScreenRect kEmployeeCancel{591, 338, 30, 30};
constexpr size_t kChooseRows = size_t(kChooseList.h / kChooseRow);

ScreenRect chooseRow(size_t index) {
    return {kChooseList.x + 4, kChooseList.y + 4 + int(index) * kChooseRow, kChooseList.w - 8, kChooseRow};
}

} // namespace

ScreenRect AbilityWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kRow:
        return chooseRow(index);
    case Control::kOk:
        return kChooseOk;
    case Control::kCancel:
        return kChooseCancel;
    case Control::kNone:
        break;
    }
    return {};
}

WindowResult AbilityWindow::handle(const Event &ev) {
    if (!_open || !isClick(ev))
        return WindowResult::kNone;
    if (kChooseCancel.contains(ev.mouseX, ev.mouseY)) {
        _open = false;
        return WindowResult::kClosed;
    }
    if (kChooseOk.contains(ev.mouseX, ev.mouseY)) {
        // With none to learn, the tick sends them for the experience alone.
        if (_chosen < 0 && !_abilities.empty())
            return WindowResult::kNone;
        if (_chosen >= 0 && chosen() == _held) {
            _note = kAlreadyTrainedText;
            return WindowResult::kNone;
        }
        // Another ability held: asked once, then gone.
        if (_chosen >= 0 && _held && !_asking) {
            _asking = true;
            return WindowResult::kNone;
        }
        _open = false;
        return WindowResult::kChose;
    }
    for (size_t i = 0; i < std::min(_abilities.size(), kChooseRows); ++i)
        if (chooseRow(i).contains(ev.mouseX, ev.mouseY)) {
            _chosen = int(i);
            _note = 0;
            _asking = false;
        }
    return WindowResult::kNone;
}

void AbilityWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    kit.window(screen, kChooseWindow, kit.ui(kSelectAbilityText));
    kit.header(screen, {kChooseList.x, 106, kChooseList.w, 22}, kit.ui(kAbilityColumnText));
    kit.frame(screen, kChooseList);
    if (_abilities.empty())
        kit.paragraph(screen, kChooseList.x + 8, kChooseList.y + 8, kChooseList.w - 16,
                      kit.ui(kNoAbilitiesText[size_t(_kind)]));
    for (size_t i = 0; i < std::min(_abilities.size(), kChooseRows); ++i) {
        const ScreenRect r = chooseRow(i);
        if (int(i) == _chosen)
            fill(screen, r, kChosenRow);
        kit.text(screen, r.x + 4, r.y + 2, kit.ability(_abilities[i]));
    }
    if (_note || _asking)
        kit.paragraph(screen, kChooseNote.x, kChooseNote.y, kChooseNote.w, kit.ui(_asking ? kLoseAbilityText : _note));
    kit.button(screen, WindowKit::Button::kOk, kChooseOk, WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kCancel, kChooseCancel, WindowKit::kPlain);
}

void EmployeeWindow::open(std::vector<int> staff, std::vector<Park::StaffKind> kinds) {
    _open = true;
    _staff = std::move(staff);
    _kinds = std::move(kinds);
    _kinds.resize(_staff.size());
    _chosen.clear();
    _kind = _kinds.empty() ? Park::StaffKind::kEngineer : *std::min_element(_kinds.begin(), _kinds.end());
}

std::vector<int> EmployeeWindow::shown() const {
    std::vector<int> ids;
    for (size_t i = 0; i < _staff.size(); ++i)
        if (_kinds[i] == _kind)
            ids.push_back(_staff[i]);
    return ids;
}

ScreenRect EmployeeWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kTab:
        return {kEmployeeTabX + int(index) * kTabWidth, kEmployeeTabY, kTabWidth, kTabHeight};
    case Control::kRow:
        return {kEmployeeList.x + 2, kEmployeeList.y + 4 + int(index) * kEmployeeRow, kEmployeeList.w - 4,
                kEmployeeRow};
    case Control::kOk:
        return kEmployeeOk;
    case Control::kCancel:
        return kEmployeeCancel;
    case Control::kClose:
        return kEmployeeClose;
    case Control::kNone:
        break;
    }
    return {};
}

WindowResult EmployeeWindow::handle(const Event &ev) {
    if (!_open || !isClick(ev))
        return WindowResult::kNone;
    const auto hit = [&](Control c, size_t i = 0) { return placeOf(c, i).contains(ev.mouseX, ev.mouseY); };
    if (hit(Control::kCancel) || hit(Control::kClose)) {
        _open = false;
        return WindowResult::kClosed;
    }
    if (hit(Control::kOk)) {
        _open = false;
        return WindowResult::kChose;
    }
    for (size_t i = 0; i < Park::kStaffKinds; ++i)
        if (hit(Control::kTab, i))
            _kind = Park::StaffKind(i);
    const std::vector<int> ids = shown();
    const size_t rows = size_t(kEmployeeList.h - 4) / size_t(kEmployeeRow);
    for (size_t i = 0; i < std::min(ids.size(), rows); ++i)
        if (hit(Control::kRow, i)) {
            const auto at = std::find(_chosen.begin(), _chosen.end(), ids[i]);
            if (at == _chosen.end())
                _chosen.push_back(ids[i]);
            else
                _chosen.erase(at);
        }
    return WindowResult::kNone;
}

void EmployeeWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const {
    if (!_open)
        return;
    kit.window(screen, kEmployeeWindow, kit.ui(kSelectEmployeeText));
    kit.button(screen, WindowKit::Button::kClose, kEmployeeClose, WindowKit::kPlain);
    kit.piece(screen, "!tablist", 0, kEmployeePage);
    // The kinds with no one to offer greyed.
    for (size_t i = 0; i < Park::kStaffKinds; ++i) {
        const bool any = std::find(_kinds.begin(), _kinds.end(), Park::StaffKind(i)) != _kinds.end();
        kit.staffTab(screen, Park::StaffKind(i), placeOf(Control::kTab, i),
                     size_t(_kind) == i ? 5
                     : any              ? WindowKit::kPlain
                                        : WindowKit::kGreyed);
    }
    for (size_t c = 0; c < kEmployeeHeaders.size(); ++c)
        kit.header(screen, kEmployeeHeaders[c], kit.ui(kEmployeeColumns[c]));
    kit.frame(screen, kEmployeeList);
    const std::vector<int> ids = shown();
    for (size_t i = 0; i < ids.size(); ++i) {
        const Park::StaffMember *m = park.staffMember(ids[i]);
        const ScreenRect r = placeOf(Control::kRow, i);
        if (!m || r.y + r.h > kEmployeeList.y + kEmployeeList.h)
            continue;
        if (std::find(_chosen.begin(), _chosen.end(), m->id) != _chosen.end())
            fill(screen, r, kChosenRow);
        const int y = r.y + 1;
        kit.text(screen, kEmployeeHeaders[0].x, y, names.nameOf(*m));
        kit.text(screen, kEmployeeHeaders[1].x, y, m->ability ? kit.ability(m->ability) : kit.ui(kNoAbilityText));
        kit.bar(screen, kEmployeeHeaders[2].x, y + 1, kEmployeeHeaders[2].w,
                float(m->experience) / float(Park::kMostExperience));
        kit.bar(screen, kEmployeeHeaders[3].x, y + 1, kEmployeeHeaders[3].w, m->happiness / 100);
        kit.text(screen, kEmployeeHeaders[4].x, y, kit.staffState(*m));
    }
    kit.button(screen, WindowKit::Button::kOk, kEmployeeOk, WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kCancel, kEmployeeCancel, WindowKit::kPlain);
}

} // namespace reluva::tpw
