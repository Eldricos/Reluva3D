// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode4/episode.h"
#include "engines/keen/galaxy/episode4/creatures.h"
#include "engines/keen/galaxy/episode4/messages.h"
#include "engines/keen/galaxy/episode4/numbers.h"
#include "engines/keen/galaxy/episode4/overworld.h"
#include "engines/keen/galaxy/episode4/swimming.h"
#include "engines/keen/galaxy/episode4/things.h"
#include "engines/keen/galaxy/episode4/words.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/sound_numbers.h"
#include "engines/keen/galaxy/things.h"

#include <array>

namespace reluva::keen::galaxy::episode4 {

namespace {

constexpr int kJanitorLevel = 14;
constexpr uint16_t kLetGo = 0x11a2;

// What Keen touches.

void keenTouch(World &world, Object &keen, Object &other) {
    switch (other.kind) {
    case kind::kItem:
        takeItem(world, other);
        break;
    case kind::kCouncilMember:
        if (keen.ground == 0)
            break;
        if (world.level.number() == kJanitorLevel) {
            meetJanitor(world.game);
            world.remove(other);
        } else {
            world.sound(sound::kRescue);
            world.leaving = Leaving::kRescued;
        }
        break;
    case kind::kBounder:
        world.blockBy(keen, other);
        break;
    case kind::kStunned:
        if (other.own[3] != kind::kBounder)
            break;
        [[fallthrough]];
    case kind::kPlatform:
        if (!world.carrier)
            world.standOn(keen, other);
        break;
    case kind::kPrincess:
        hearPrincess(world.game);
        world.remove(other);
        world.showAgain();
        break;
    case kind::kFoot:
        world.leaving = Leaving::kFlown;
        break;
    default:
        break;
    }
}

// The same on a pole or a ledge.
void hangingKeenTouch(World &world, Object &keen, Object &other) {
    const auto letGo = [&] {
        keen.clipping = Clipping::kNormal;
        world.changeState(keen, kLetGo);
        keen.speedX = keen.speedY = 0;
        world.rise = 0;
    };
    switch (other.kind) {
    case kind::kMushroom:
    case kind::kArachnut:
    case kind::kBerkeloid:
        kill(world);
        break;
    case kind::kBounder:
        keen.layer = Layer::kMiddle;
        letGo();
        world.blockBy(keen, other);
        break;
    case kind::kPlatform:
        letGo();
        world.standOn(keen, other);
        break;
    default:
        break;
    }
}

constexpr KeenStates kKeen = {.stand = 0x98c,
                              .wait = 0x9aa,
                              .shrug = 0x9c8,
                              .moon = 0xa7c,
                              .read = 0xad6,
                              .stopRead = 0xba8,
                              .lookUp = 0xc02,
                              .lookingUp = 0xc20,
                              .lookDown = 0xc3e,
                              .lookingDown = 0xc7a,
                              .stopLookDown = 0xc98,
                              .frozen = 0xcd4,
                              .die = {0xcf2, 0xd10},
                              .dieInWater = {0xd2e, 0xd4c},
                              .shoot = 0xd6a,
                              .shootUp = 0xda6,
                              .useSwitch = 0xde2,
                              .useKey = 0xe1e,
                              .walkTo = 0xe3c,
                              .enter = 0xe5a,
                              .pole = 0xef0,
                              .climbPole = 0xf0e,
                              .slidePole = 0xf68,
                              .poleShoot = 0xfe0,
                              .poleShootUp = 0x101c,
                              .poleShootDown = 0x1058,
                              .walk = {0x1094, 0x10b2, 0x10d0, 0x10ee},
                              .startPogo = 0x110c,
                              .pogo = 0x112a,
                              .jump = 0x1166,
                              .fall = {0x11a2, 0x11c0},
                              .airShoot = 0x11de,
                              .airShootUp = 0x1238,
                              .airShootDown = 0x1292,
                              .hang = 0x12ec,
                              .climb = {0x1328, 0x1346, 0x1364, 0x1382},
                              .shot = 0x1738,
                              .burst = 0x17b0,
                              .holder = 0x17ec};

constexpr ItemStates kItems = {.kind = kind::kItem,
                               .lying = 0x1eec,
                               .rising = 0x1f28,
                               .splash = 0x1f46,
                               .life = 225,
                               .pictures = {242, 244, 246, 248, 227, 229, 231, 233, 235, 237, 239, 251},
                               .worth = {250, 250, 250, 250, 219, 220, 221, 222, 223, 224, 225, 226}};

constexpr PlatformStates kPlatforms = {
    .kind = kind::kPlatform, .waits = 0x3188, .sinks = 0x31a6, .rises = 0x31c4, .most = 0xf0};

constexpr MapStates kMap = {.stands = 0x14ec, .walks = 0x15a0, .pictures = {259, 274, 256, 265, 262, 268, 253, 271}};

constexpr Screens kScreens = {
    .title = 0x6d,
    .story = 0x6c,
    .storySong = 12,
    .endingSong = 7,
    .entering = 0x73,
    .helpHand = 0x2d,
    .endingKey = 0x2f,
    .panel = 0x58,
    .box = 0x79,
    .paddleSounds = 0x2f,
    .lettersColors = 0x208,
    .whiteLettersColors = 0x219,
    .storyColors = 0x1ee,
    .scores = {.level = 0x13, .left = 0x18, .top = 0x33, .right = 0x128, .color = 15, .showsRescued = true}};

// How the game goes on.

constexpr int kToRescue = 8;

size_t endingText(const Game & /*game*/) {
    return 0x1287;
}

bool thank(Game &game, int /*level*/) {
    thankKeen(game);
    return game.progress.rescued == kToRescue;
}

void win(World &world) {
    world.game.progress.rescued = kToRescue - 1;
    world.leaving = Leaving::kRescued;
}

bool openDoor(World &world, Object &keen, bool /*wide*/) {
    goThroughDoor(world, keen);
    return true;
}

// A platform's two flames.
void restore(Object &object) {
    if (object.kind == kind::kPlatform)
        object.own[1] = object.own[2] = 0;
}

WholeSize wholeSize(int kind) {
    switch (kind) {
    case galaxy::kind::kKeen:
        return {0x280, 0x180};
    case kind::kEagle:
        return {0x400, 0x200};
    case kind::kDopefish:
        return {0x580, 0x400};
    default:
        return {0x100, 0x80}; // the schoolfish
    }
}

StarsPlace stars(int kind) {
    switch (kind) {
    case kind::kSlug:
    case kind::kLick:
        return {0, -0x80};
    case kind::kEgg:
        return {0x80, -0x80};
    case kind::kWormouth:
        return {0x40, -0x15e};
    case kind::kBounder:
        return {0x40, -0x80};
    case kind::kInchworm:
        return {-0x40, -0x80};
    case kind::kMimrock:
        return {0, -0x40};
    case kind::kTreasureEater:
        return {0x80, 0};
    default:
        return {};
    }
}

// The levels' numbers for what starts in them. A creature may have three: always, from normal on, and hard only.
using Add = void (*)(World &, int, int);
struct Start {
    int number;
    Add add;
    Difficulty least = Difficulty::kNone;
};
constexpr Difficulty kNormal = Difficulty::kNormal;
constexpr Difficulty kHard = Difficulty::kHard;
constexpr std::array<Start, 39> kStarts = {{{3, addOnMap},
                                            {4, addCouncilMember},
                                            {5, addBerkeloid},
                                            {49, addBerkeloid, kNormal},
                                            {50, addBerkeloid, kHard},
                                            {6, addPrincess},
                                            {7, addWormouth},
                                            {51, addWormouth, kNormal},
                                            {52, addWormouth, kHard},
                                            {8, addSkypest},
                                            {45, addSkypest, kNormal},
                                            {46, addSkypest, kHard},
                                            {9, addThundercloud},
                                            {10, addFoot},
                                            {11, addInchworm},
                                            {12, addBounder},
                                            {13, addEgg},
                                            {14, addLick},
                                            {47, addLick, kNormal},
                                            {48, addLick, kHard},
                                            {15, addDopefish},
                                            {87, addDopefish, kNormal},
                                            {88, addDopefish, kHard},
                                            {16, addSchoolfish},
                                            {17, addSprite},
                                            {23, addSprite, kNormal},
                                            {24, addSprite, kHard},
                                            {18, addTreasureEater},
                                            {19, addMimrock},
                                            {20, addArachnut},
                                            {73, addArachnut, kNormal},
                                            {74, addArachnut, kHard},
                                            {21, addMushroom},
                                            {22, addSlug},
                                            {43, addSlug, kNormal},
                                            {44, addSlug, kHard},
                                            {76, addEagle},
                                            {77, addEagle, kNormal},
                                            {78, addEagle, kHard}}};

// What comes in a few sorts, with a number each.
struct Sorts {
    int first;
    int count;
    void (*add)(World &, int, int, int);
    Difficulty least = Difficulty::kNone;
};
constexpr std::array<Sorts, 6> kSorts = {{{27, 4, addPlatform},
                                          {53, 4, addDartGun},
                                          {57, 12, addItem},
                                          {69, 4, addMine},
                                          {79, 4, addDartGun, kNormal},
                                          {83, 4, addDartGun, kHard}}};

void spawn(World &world, int x, int y, int number) {
    constexpr int kFewShots = 5;
    constexpr int kAmmo = 11;
    const Difficulty difficulty = world.game.progress.difficulty;
    switch (number) {
    case 1:
        spawnKeen(world, x, y, 1);
        return;
    case 2:
        spawnKeen(world, x, y, -1);
        return;
    case 25:
        world.level.blockRow(y);
        return;
    case 26:
        world.level.blockColumn(x);
        return;
    case 32:
        addSinkingPlatform(world, x, y);
        return;
    case 33:
        addMirage(world, x, y);
        return;
    case 34:
        if (world.game.progress.shots < kFewShots)
            addItem(world, x, y, kAmmo);
        return;
    case 35:
        addWetsuit(world, x, y);
        return;
    case 42:
        addSwimmer(world, x, y);
        return;
    default:
        break;
    }
    for (const Start &start : kStarts)
        if (start.number == number && difficulty >= start.least)
            start.add(world, x, y);
    for (const Sorts &sorts : kSorts)
        if (number >= sorts.first && number < sorts.first + sorts.count && difficulty >= sorts.least)
            sorts.add(world, x, y, number - sorts.first);
}

constexpr std::array<Function<Action>, 40> kActions = {{{0xbb95, keen_actions::stand},
                                                        {0xbc5c, keen_actions::read},
                                                        {0xbc9a, keen_actions::lookUp},
                                                        {0xbce2, keen_actions::lookDown},
                                                        {0xbe2c, keen_actions::walk},
                                                        {0xbfd8, keen_actions::walkTo},
                                                        {0xc042, keen_actions::enter},
                                                        {0xc0b9, keen_actions::useSwitch},
                                                        {0xc234, keen_actions::useKey},
                                                        {0xc35b, keen_actions::air},
                                                        {0xc4c9, keen_actions::startPogo},
                                                        {0xc4f5, keen_actions::pogo},
                                                        {0xc6d3, keen_actions::pole},
                                                        {0xc789, keen_actions::climbPole},
                                                        {0xc81c, keen_actions::slidePole},
                                                        {0xc8d1, keen_actions::letGo},
                                                        {0xc8e0, keen_actions::hang},
                                                        {0xc995, keen_actions::shoot},
                                                        {0xcb4a, keen_actions::climb1},
                                                        {0xcb69, keen_actions::climb2},
                                                        {0xcb94, keen_actions::climb3},
                                                        {0xcb9f, keen_actions::climb4},
                                                        {0xcbb9, keen_actions::die},
                                                        {0xba34, keen_actions::stepIn},
                                                        {0xba4c, keen_actions::otherStepIn},
                                                        {0xe875, keen_actions::openDoor},
                                                        {0xd2a2, keen_actions::drawStanding},
                                                        {0xd35f, keen_actions::drawWalking},
                                                        {0xd448, keen_actions::drawInAir},
                                                        {0xd781, keen_actions::drawPogo},
                                                        {0xd871, keen_actions::drawSliding},
                                                        {0xe65a, flyShot},
                                                        {0xe722, drawShot},
                                                        {0xb52e, drawPlain},
                                                        {0xd27b, drawPlain},
                                                        {0xb489, creature_actions::fallAndGo},
                                                        {0xb4a5, creature_actions::fallSlowlyAndGo},
                                                        {0xb4c1, creature_actions::goOn},
                                                        {0xb4df, creature_actions::showAgain},
                                                        {0x126c1, creature_actions::drawMissile}}};
constexpr std::array<Function<Action>, 3> kWalkers = {{{0xb555, creature_actions::drawWalker},
                                                       {0xb607, creature_actions::drawCarefulWalker},
                                                       {0xb6d3, creature_actions::drawStunned}}};
constexpr std::array<Function<Contact>, 3> kContacts = {
    {{0xcca9, keenTouch}, {0xce32, hangingKeenTouch}, {0xb512, creature_actions::hurt}}};

template<typename Does>
void append(std::vector<Function<Does>> &to, std::span<const Function<Does>> from) {
    to.insert(to.end(), from.begin(), from.end());
}

} // namespace

const Episode &episode() {
    static const std::vector<Function<Action>> kAllActions = [] {
        std::vector<Function<Action>> all(kActions.begin(), kActions.end());
        append<Action>(all, kWalkers);
        append(all, mapActions());
        append(all, walkerActions());
        append(all, flierActions());
        append(all, jumperActions());
        append(all, swimmerActions());
        append(all, thingActions());
        return all;
    }();
    static const std::vector<Function<Contact>> kAllContacts = [] {
        std::vector<Function<Contact>> all(kContacts.begin(), kContacts.end());
        append(all, walkerContacts());
        append(all, flierContacts());
        append(all, jumperContacts());
        append(all, swimmerContacts());
        append(all, thingContacts());
        return all;
    }();
    static const Episode kEpisode = {.number = 4,
                                     .actions = kAllActions,
                                     .contacts = kAllContacts,
                                     .words = words(),
                                     .keen = kKeen,
                                     .items = kItems,
                                     .stunnedKind = kind::kStunned,
                                     .awakeRange = 4,
                                     .waterLevel = kWaterLevel,
                                     .saveSign = 0xa537,
                                     .keepsGear = true,
                                     .holderSound = galaxy::sound::kOpenDoor,
                                     .story = 0x1ee40,
                                     .openings = {0x1280, 0x1281},
                                     .credits = {0x68, 0x69, 0x6a, 0x6b},
                                     .helpTexts = {0x1283, 0x1285, 0x1284, 0x1289, 0x1286},
                                     .platforms = kPlatforms,
                                     .map = kMap,
                                     .screens = kScreens,
                                     .endingText = endingText,
                                     .goOn = thank,
                                     .endGame = sayGameOver,
                                     .win = win,
                                     .openDoor = openDoor,
                                     .restore = restore,
                                     .wholeSize = wholeSize,
                                     .spawn = spawn,
                                     .scoreBox = 0x1456,
                                     .demoBox = 0x1474,
                                     .scoreBoxPicture = 0xfd,
                                     .starsPicture = 0xa4,
                                     .stars = stars,
                                     .startMap = startMap,
                                     .touchMap = touchMap};
    return kEpisode;
}

} // namespace reluva::keen::galaxy::episode4
