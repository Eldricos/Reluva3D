// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode5/episode.h"
#include "engines/keen/galaxy/episode5/creatures.h"
#include "engines/keen/galaxy/episode5/messages.h"
#include "engines/keen/galaxy/episode5/numbers.h"
#include "engines/keen/galaxy/episode5/overworld.h"
#include "engines/keen/galaxy/episode5/things.h"
#include "engines/keen/galaxy/episode5/words.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/sound_numbers.h"
#include "engines/keen/galaxy/things.h"

#include <array>

namespace reluva::keen::galaxy::episode5 {

namespace {

// What Keen touches.

void keenTouch(World &world, Object &keen, Object &other) {
    if (other.kind == kind::kItem)
        takeItem(world, other);
    else if (other.kind == kind::kPlatform && !world.carrier)
        world.standOn(keen, other);
}

// The same on a pole or a ledge.
void hangingKeenTouch(World &world, Object &keen, Object &other) {
    const bool isPushed = other.kind == kind::kAmpton || other.kind == kind::kKorath;
    if (!isPushed && other.kind != kind::kPlatform)
        return;
    if (isPushed)
        keen.layer = Layer::kMiddle;
    keen.clipping = Clipping::kNormal;
    world.changeState(keen, world.game.episode.keen.fall[0]);
    keen.speedX = keen.speedY = 0;
    world.rise = 0;
    if (!isPushed)
        world.standOn(keen, other);
}

constexpr KeenStates kKeen = {.stand = 0x888,
                              .carried = 0x8a6,
                              .wait = 0x8c4,
                              .shrug = 0x8e2,
                              .read = 0x996,
                              .stopRead = 0xa68,
                              .lookUp = 0xac2,
                              .lookingUp = 0xae0,
                              .lookDown = 0xafe,
                              .lookingDown = 0xb3a,
                              .stopLookDown = 0xb58,
                              .frozen = 0xb94,
                              .die = {0xbb2, 0xbd0},
                              .shoot = 0xbee,
                              .shootUp = 0xc2a,
                              .useSwitch = 0xc66,
                              .useKey = 0xca2,
                              .walkTo = 0xcc0,
                              .enter = 0xd1a,
                              .gone = 0xdb0,
                              .pole = 0xdce,
                              .climbPole = 0xdec,
                              .slidePole = 0xe46,
                              .poleShoot = 0xebe,
                              .poleShootUp = 0xefa,
                              .poleShootDown = 0xf36,
                              .walk = {0xf72, 0xf90, 0xfae, 0xfcc},
                              .startPogo = 0xfea,
                              .pogo = 0x1008,
                              .jump = 0x1044,
                              .fall = {0x1080, 0x109e},
                              .airShoot = 0x10bc,
                              .airShootUp = 0x1116,
                              .airShootDown = 0x1170,
                              .hang = 0x11ca,
                              .climb = {0x1206, 0x1224, 0x1242, 0x1260},
                              .shot = 0x1502,
                              .burst = 0x157a,
                              .holder = 0x15b6};

constexpr ItemStates kItems = {.kind = kind::kItem,
                               .lying = 0x1946,
                               .rising = 0x19be,
                               .splash = 0x19dc,
                               .life = 0xc2,
                               .pictures = {224, 226, 228, 230, 210, 212, 214, 216, 218, 220, 222, 233, 207},
                               .worth = {232, 232, 232, 232, 195, 196, 197, 198, 199, 200, 201, 202, 209}};

constexpr PlatformStates kPlatforms = {.kind = kind::kPlatform, .waits = 0x1bb8, .sinks = 0x1bd6, .rises = 0x1bf4};

constexpr MapStates kMap = {.stands = 0x1398, .walks = 0x144c, .pictures = {247, 262, 244, 253, 250, 256, 241, 259}};

constexpr Screens kScreens = {
    .title = 0x58,
    .story = 0x57,
    .storySong = 0x11,
    .helpSong = 0x13,
    .endingSong = 14,
    .entering = 0x5c,
    .helpHand = 0x18,
    .endingKey = 0x1a,
    .panel = 0x43,
    .box = 0x63,
    .paddleSounds = 0x2e,
    .lettersColors = 0x1b8,
    .whiteLettersColors = 0x1c9,
    .storyColors = 0x19e,
    .scores = {.level = 0xf, .left = 0x28, .top = 0x23, .right = 0x118, .color = 12, .showsRescued = false}};

// How the game goes on.

size_t endingText(const Game &game) {
    return game.progress.done[kBaseLevel] == kFusedLevel ? 0x1337 : 0x1336;
}

bool goOn(Game &game, int level) {
    sayFused(game, level);
    return false;
}

void win(World &world) {
    world.leaving = Leaving::kWon;
}

// A mine's eye, and a sphereful's sparks.
void restore(Object &object) {
    if (object.kind == kind::kMine)
        object.own[3] = 0;
    else if (object.kind == kind::kSphereful)
        object.own = {};
}

WholeSize wholeSize(int /*kind*/) {
    return {0x200, 0x200};
}

StarsPlace stars(int kind) {
    switch (kind) {
    case kind::kSparky:
        return {0x40, 0};
    case kind::kAmpton:
    case kind::kKorath:
        return {0, -0x80};
    default:
        return {};
    }
}

// The levels' numbers for what starts in them. A creature has three: always, from normal on, and hard only.
struct Trio {
    int first;
    void (*add)(World &, int, int);
};
constexpr std::array<Trio, 13> kTrios = {{{4, addSparky},
                                          {7, addMine},
                                          {13, addRoboRed},
                                          {16, addSpirogrip},
                                          {19, addBouncingSlicestar},
                                          {42, addAmpton},
                                          {71, addVolteFace},
                                          {74, addShelley},
                                          {77, addSpindred},
                                          {88, addMaster},
                                          {99, addShikadi},
                                          {102, addShockshund},
                                          {105, addSphereful}}};

// What comes in a few sorts, with a number each.
struct Sorts {
    int first;
    int count;
    void (*add)(World &, int, int, int);
    Difficulty least = Difficulty::kNone;
};
constexpr std::array<Sorts, 8> kSorts = {{{27, 4, addPlatform},
                                          {36, 4, addTrackPlatform},
                                          {45, 4, addGun},
                                          {49, 4, addGun, Difficulty::kNormal},
                                          {53, 4, addGun, Difficulty::kHard},
                                          {57, 12, addItem},
                                          {80, 4, addSmallTrackPlatform},
                                          {84, 4, addSmallPlatform}}};

void spawn(World &world, int x, int y, int number) {
    constexpr int kFewShots = 5;
    constexpr int kAmmo = 11;
    constexpr int kKeycard = 12;
    const Difficulty difficulty = world.game.progress.difficulty;
    switch (number) {
    case 1:
        spawnKeen(world, x, y, 1);
        return;
    case 2:
        spawnKeen(world, x, y, -1);
        return;
    case 3:
        addOnMap(world, x, y);
        return;
    case 25:
        world.level.blockRow(y);
        return;
    case 26:
        addBeyond(world, x, y);
        return;
    case 32:
        addSinkingPlatform(world, x, y);
        return;
    case 33:
        if (difficulty < Difficulty::kNormal)
            addStillPlatform(world, x, y);
        return;
    case 34:
        if (difficulty < Difficulty::kHard)
            addStillPlatform(world, x, y);
        return;
    case 35:
        addStillPlatform(world, x, y);
        return;
    case 40:
        addFleeingPlatform(world, x, y);
        return;
    case 41:
        addFuse(world, x, y);
        return;
    case 69:
        if (world.game.progress.shots < kFewShots)
            addItem(world, x, y, kAmmo);
        return;
    case 70:
        addItem(world, x, y, kKeycard);
        return;
    case 124:
        addKorath(world, x, y);
        return;
    default:
        break;
    }
    // Whether it's of a trio that starts there and is due.
    const auto isDue = [&](int first) {
        constexpr std::array<Difficulty, 3> kLeast = {Difficulty::kNone, Difficulty::kNormal, Difficulty::kHard};
        return number >= first && number < first + int(kLeast.size()) && difficulty >= kLeast[size_t(number - first)];
    };
    constexpr int kSlicestars = 10;
    constexpr int kSideSlicestars = 22;
    if (isDue(kSlicestars))
        addSlicestar(world, x, y, 0);
    if (isDue(kSideSlicestars))
        addSlicestar(world, x, y, 1);
    for (const Trio &trio : kTrios)
        if (isDue(trio.first))
            trio.add(world, x, y);
    for (const Sorts &sorts : kSorts)
        if (number >= sorts.first && number < sorts.first + sorts.count && difficulty >= sorts.least)
            sorts.add(world, x, y, number - sorts.first);
}

constexpr std::array<Function<Action>, 43> kActions = {{{0xaf5d, keen_actions::stand},
                                                        {0xae1b, keen_actions::standUp},
                                                        {0xb021, keen_actions::read},
                                                        {0xb05f, keen_actions::lookUp},
                                                        {0xb0a7, keen_actions::lookDown},
                                                        {0xb1f1, keen_actions::walk},
                                                        {0xb39d, keen_actions::walkTo},
                                                        {0xb407, keen_actions::enter},
                                                        {0xb4aa, keen_actions::useSwitch},
                                                        {0xb652, keen_actions::useKey},
                                                        {0xb779, keen_actions::air},
                                                        {0xb8e7, keen_actions::startPogo},
                                                        {0xb913, keen_actions::pogo},
                                                        {0xbaf1, keen_actions::pole},
                                                        {0xbba7, keen_actions::climbPole},
                                                        {0xbc3a, keen_actions::slidePole},
                                                        {0xbcef, keen_actions::letGo},
                                                        {0xbcfe, keen_actions::hang},
                                                        {0xbdb3, keen_actions::shoot},
                                                        {0xbf68, keen_actions::climb1},
                                                        {0xbf87, keen_actions::climb2},
                                                        {0xbfb2, keen_actions::climb3},
                                                        {0xbfbd, keen_actions::climb4},
                                                        {0xbfd7, keen_actions::die},
                                                        {0xadea, keen_actions::stepIn},
                                                        {0xae02, keen_actions::otherStepIn},
                                                        {0xdfa5, keen_actions::openDoor},
                                                        {0xc5b6, keen_actions::drawStanding},
                                                        {0xc673, keen_actions::drawWalking},
                                                        {0xc75c, keen_actions::drawInAir},
                                                        {0xcafb, keen_actions::drawPogo},
                                                        {0xcc35, keen_actions::drawSliding},
                                                        {0xa7c0, creature_actions::fallAndGo},
                                                        {0xa7dc, creature_actions::fallSlowlyAndGo},
                                                        {0xa7f8, creature_actions::goOn},
                                                        {0xa816, creature_actions::showAgain},
                                                        {0xa88c, creature_actions::drawWalker},
                                                        {0xa93e, creature_actions::drawCarefulWalker},
                                                        {0xaa0a, creature_actions::drawStunned},
                                                        {0xdd8a, flyShot},
                                                        {0xde52, drawShot},
                                                        {0xa865, drawPlain},
                                                        {0xc58f, drawPlain}}};
constexpr std::array<Function<Contact>, 3> kContacts = {
    {{0xc087, keenTouch}, {0xc16f, hangingKeenTouch}, {0xa849, creature_actions::hurt}}};

template<typename Does>
void append(std::vector<Function<Does>> &to, std::span<const Function<Does>> from) {
    to.insert(to.end(), from.begin(), from.end());
}

} // namespace

const Episode &episode() {
    static const std::vector<Function<Action>> kAllActions = [] {
        std::vector<Function<Action>> all(kActions.begin(), kActions.end());
        append(all, mapActions());
        append(all, walkerActions());
        append(all, shikadiActions());
        append(all, machineActions());
        append(all, flierActions());
        append(all, thingActions());
        return all;
    }();
    static const std::vector<Function<Contact>> kAllContacts = [] {
        std::vector<Function<Contact>> all(kContacts.begin(), kContacts.end());
        append(all, walkerContacts());
        append(all, shikadiContacts());
        append(all, machineContacts());
        append(all, flierContacts());
        append(all, thingContacts());
        return all;
    }();
    static const Episode kEpisode = {.number = 5,
                                     .actions = kAllActions,
                                     .contacts = kAllContacts,
                                     .words = words(),
                                     .keen = kKeen,
                                     .items = kItems,
                                     .stunnedKind = kind::kStunned,
                                     .awakeRange = 6,
                                     .saveSign = 0x9b9f,
                                     .holderSound = sound::kFillHolder,
                                     .story = 0x1fde0,
                                     .openings = {0x133a, 0x133b},
                                     .credits = {0x53, 0x54, 0x55, 0x56},
                                     .helpTexts = {4914, 4915, 4916, 4920, 4917},
                                     .platforms = kPlatforms,
                                     .map = kMap,
                                     .screens = kScreens,
                                     .endingText = endingText,
                                     .goOn = goOn,
                                     .endGame = blowUpGalaxy,
                                     .win = win,
                                     .isBelow = isBelow,
                                     .breakFuse = breakFuse,
                                     .openDoor = openDoor,
                                     .restore = restore,
                                     .wholeSize = wholeSize,
                                     .spawn = spawn,
                                     .scoreBox = 0x133e,
                                     .demoBox = 0x135c,
                                     .scoreBoxPicture = 0xeb,
                                     .starsPicture = 0x8f,
                                     .stars = stars,
                                     .startMap = startMap,
                                     .touchMap = touchMap};
    return kEpisode;
}

} // namespace reluva::keen::galaxy::episode5
