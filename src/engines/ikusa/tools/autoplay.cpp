// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/tools/autoplay.h"

#include "common/random.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <utility>
#include <vector>

namespace reluva::ikusa::galaxyangel {

namespace {

// Where the program (GA.exe) keeps its state
// (docs/engines/ikusa/games/galaxyangel/systems/running.md).
constexpr uint32_t kProgram = 0x4eac40; // a pointer to the whole program's object
constexpr uint32_t kProgress = 0x308;   // in it: a pointer to what's saved, past 0x90 of settings
constexpr uint32_t kTopScreen = 0x318;  // and to the last of its list of screens
constexpr uint32_t kScreenKind = 0x08;  // in a place of that list
constexpr uint32_t kScreenObject = 0x18;

// The screens by the numbers they're made by (0x405bd0).
enum ScreenKind : uint32_t {
    kStory = 1,
    kBattle = 2,
    kResults = 3,
    kQuestion = 4,
    kMap = 5,
    kBetweenParts = 6,
    kChapterTitle = 7,
    kTitle = 8,
    kMovie = 9,
    kReport = 10,
    kStoryBegun = 11,
    kSavedGames = 12,
    kSaving = 13,
    kSettings = 14,
    kAlbum = 15,
    kMenu = 16,
    kGameOver = 17,
};

// A row of buttons (its methods from 0x401cd0).
constexpr uint32_t kRowState = 0x34;
constexpr uint32_t kRowWaits = 3; // for the mouse
constexpr uint32_t kRowCount = 0x3c;
constexpr uint32_t kRowFlags = 0x40;
constexpr uint32_t kRowPictures = 0x44;
constexpr uint32_t kHidden = 4;       // of a button's flags
constexpr uint32_t kPictureAt = 0x20; // left, top, right and bottom, in Iks2DGrp.dll's object

// The story's screen: the script's player in it, and then the text window.
constexpr uint32_t kScriptName = 0x5f0;
constexpr uint32_t kWindow = 0x3538;
constexpr uint32_t kAnswers = kWindow + 0x148; // its buttons: the answers, then four of its own
constexpr uint32_t kWindowButtons = 4;
constexpr uint32_t kWindowDoes = kWindow + 0x130;
constexpr uint32_t kWindowStep = kWindow + 0x134;
constexpr uint32_t kRunsScript = 1; // of what the window does
constexpr uint32_t kShowsText = 5;
constexpr uint32_t kAsks = 6;

// The map's: its four decks', the one shown hidden, and then the rooms'.
constexpr uint32_t kMapRooms = 0x1250;
// A deck's button is hit by its picture's shape, which its middle isn't in.
constexpr AutoPlayer::Press kDecks[] = {{425, 18}, {425, 120}, {598, 18}, {598, 120}};

// The battle's: whether it can be given orders (0x4176e0).
constexpr uint32_t kBattleLoaded = 0x398c;
constexpr uint32_t kBattleOn = 0x31cc;
constexpr uint32_t kBattleOver = 0x31c8;
constexpr uint32_t kBattleBusy = 0x224;
constexpr size_t kShipCount = 6;
constexpr uint64_t kOrdersEvery = 1500; // the first may be gone by then
constexpr uint64_t kLooksEvery = 60;    // for who needs one
constexpr uint64_t kOrdersAgain = 300;  // if the last couldn't be
constexpr size_t kSteps = 5;            // to an order
const AutoPlayer::Press kCallOff = {0, 0, "escape"};

// What's in the battle is found by handles, in two halves: a slot of the
// table of objects, and the number that slot has to have still (0x43b290).
constexpr uint32_t kBattleState = 0x50; // in the screen
constexpr uint32_t kObjects = 0x1f0;
constexpr uint32_t kObjectNumbers = 0x1f4;
constexpr uint32_t kShips = 0x2f8c;   // by their numbers, the Elsior first
constexpr uint32_t kFullHull = 0x31c; // in a ship
constexpr uint32_t kHull = 0x320;
constexpr uint32_t kSpirits = 0x330;                    // up to 100, for a special attack
constexpr uint32_t kEnemies = 5;                        // a kind of object
constexpr uint32_t kFirstEnemy = 0x1ac4 + 8 * kEnemies; // the first of each kind, by kind
constexpr uint32_t kTakesMouse = 0x2a8; // an order waiting for its target, or a ship's menu: the clock's stopped
constexpr uint32_t kCamera = 0x292c;
constexpr uint32_t kObjectKind = 0xc; // in bits 4 to 7
constexpr uint32_t kNextObject = 0x28;
constexpr uint32_t kObjectAt = 0x58;
constexpr uint32_t kCameraView = 0xdc; // a matrix, points being rows
// Half the picture's height and width, a unit from the eye: 30 degrees of height.
constexpr float kHalfHeight = 0.26795f;
constexpr float kHalfWidth = kHalfHeight * 4 / 3;

constexpr AutoPlayer::Press kText = {320, 400}; // anywhere off the buttons

const char *screenName(uint32_t kind) {
    switch (kind) {
    case kStory:
        return "the story";
    case kBattle:
        return "a battle";
    case kResults:
        return "a battle's results";
    case kQuestion:
        return "a question";
    case kMap:
        return "the map";
    case kBetweenParts:
        return "the menu between parts";
    case kChapterTitle:
        return "a chapter's title";
    case kTitle:
        return "the title screen";
    case kMovie:
        return "a movie";
    case kReport:
        return "how the pilots feel";
    case kStoryBegun:
        return "the story, from its beginning";
    case kSavedGames:
        return "the saved games";
    case kSaving:
        return "the saved games, to save one";
    case kSettings:
        return "the settings";
    case kAlbum:
        return "the album";
    case kMenu:
        return "the menu Escape opens";
    case kGameOver:
        return "the game over";
    default:
        return "another screen";
    }
}

uint32_t read32(const x86::Cpu &cpu, uint32_t address) {
    return cpu.valid(address, 4) ? cpu.read32(address) : 0;
}

} // namespace

uint32_t screenShown(const x86::Cpu &cpu) {
    return read32(cpu, read32(cpu, read32(cpu, kProgram) + kTopScreen) + kScreenKind);
}

uint32_t AutoPlayer::read(uint32_t address) const {
    return read32(_cpu, address);
}

std::vector<AutoPlayer::Button> AutoPlayer::buttons(uint32_t row) const {
    std::vector<Button> out;
    if (!row || read(row + kRowState) != kRowWaits)
        return out;
    const uint32_t count = read(row + kRowCount);
    for (uint32_t i = 0; i < count && i < 64; ++i) {
        const uint32_t picture = read(read(row + kRowPictures) + 4 * i);
        if (!picture || read(read(row + kRowFlags) + 4 * i) & kHidden)
            continue;
        const auto side = [&](uint32_t n) { return int(read(picture + kPictureAt + 4 * n)); };
        if (side(2) > side(0) && side(3) > side(1))
            out.push_back({i, {(side(0) + side(2)) / 2, (side(1) + side(3)) / 2}});
    }
    return out;
}

const AutoPlayer::Button &AutoPlayer::pick(const std::vector<Button> &from) {
    return random::pick(_generator, from);
}

std::optional<AutoPlayer::Press> AutoPlayer::story(uint64_t frame, uint32_t screen) {
    const std::string script = _cpu.string(screen + kScriptName);
    if (script != _script) {
        std::printf("[script] %llu: %s\n", static_cast<unsigned long long>(frame), script.c_str());
        _script = script;
    }
    const uint32_t does = read(screen + kWindowDoes);
    const uint32_t step = read(screen + kWindowStep);
    if (does == kRunsScript || (does == kShowsText && step < 2))
        return std::nullopt;
    if (does != kAsks) {
        _due = frame + (does == kShowsText ? 8 : 60);
        return kText;
    }
    // The answers can be clicked before their buttons say they're waiting.
    const uint32_t row = read(screen + kAnswers);
    const uint32_t count = read(row + kRowCount);
    if (!row || count <= kWindowButtons || count > 64)
        return std::nullopt;
    const uint32_t answer = random::below(_generator, count - kWindowButtons);
    const uint32_t picture = read(read(row + kRowPictures) + 4 * answer);
    std::printf("[answer] %llu: %u of %u\n", static_cast<unsigned long long>(frame), answer + 1,
                count - kWindowButtons);
    _due = frame + 40;
    const auto middle = [&](uint32_t n) {
        return int(read(picture + kPictureAt + 4 * n) + read(picture + kPictureAt + 4 * n + 8)) / 2;
    };
    return Press{middle(0), middle(1)};
}

std::optional<AutoPlayer::Press> AutoPlayer::map(uint64_t frame, uint32_t screen) {
    const std::vector<Button> rooms = buttons(read(screen + kMapRooms));
    if (rooms.empty())
        return std::nullopt;
    const Button &room = pick(rooms);
    std::printf("[map] %llu: %u of %zu\n", static_cast<unsigned long long>(frame), room.number, rooms.size());
    _due = frame + 30;
    return room.number < std::size(kDecks) ? kDecks[room.number] : room.middle;
}

// What the handle at `at` in the battle's state is of, 0 if it's gone.
uint32_t AutoPlayer::objectOf(uint32_t battle, uint32_t at) const {
    const uint32_t slot = 4 * (read(battle + at) & 0xfff);
    const bool there = read(read(battle + kObjectNumbers) + slot) == (read(battle + at + 4) & 0xfffff);
    return there ? read(read(battle + kObjects) + slot) : 0;
}

// Where the picture shows the first of the battle's enemies that's in it:
// the flagship leads the list, where there's one.
std::optional<AutoPlayer::Press> AutoPlayer::enemy(uint32_t battle, uint32_t near, size_t rank) const {
    const auto number = [&](uint32_t address) { return std::bit_cast<float>(read(address)); };
    const auto place = [&](uint32_t object) {
        return std::array{number(object + kObjectAt), number(object + kObjectAt + 4), number(object + kObjectAt + 8)};
    };
    const uint32_t view = read(battle + kCamera) + kCameraView;
    const std::array<float, 3> from = place(near);
    std::vector<std::pair<float, Press>> found; // each with how far it is, squared
    for (uint32_t object = objectOf(battle, kFirstEnemy); object && (read(object + kObjectKind) >> 4 & 0xf) == kEnemies;
         object = read(object + kNextObject)) {
        const std::array<float, 3> at = place(object);
        std::array<float, 3> seen{};
        float away = 0;
        for (uint32_t i = 0; i < 3; ++i) {
            away += (at[i] - from[i]) * (at[i] - from[i]);
            seen[i] = number(view + 4 * (12 + i));
            for (uint32_t k = 0; k < 3; ++k)
                seen[i] += at[k] * number(view + 4 * (4 * k + i));
        }
        const float x = seen[0] / seen[2] / kHalfWidth;
        const float y = seen[1] / seen[2] / kHalfHeight;
        // Off the panels above and below.
        const bool shown = seen[2] > 0 && std::fabs(x) < 0.95f && std::fabs(y) < 0.7f;
        if (shown)
            found.push_back({away, {int(320 + 320 * x), int(240 - 240 * y)}});
    }
    if (found.empty())
        return std::nullopt;
    if (near)
        std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    return found[rank % found.size()].second;
}

// A ship is chosen by its number's key, then sent for repairs
// (S), or told to attack (F or A) and what, on the map the battle then shows.
std::optional<AutoPlayer::Press> AutoPlayer::battle(uint64_t frame, uint32_t screen) {
    if (!read(screen + kBattleLoaded) || !read(screen + kBattleOn) || read(screen + kBattleOver) ||
        read(screen + kBattleBusy))
        return std::nullopt;
    const auto hullUnder = [&](uint32_t ship, uint32_t percent) {
        return ship && read(ship + kHull) < read(ship + kFullHull) / 100 * percent;
    };
    const uint32_t elsior = objectOf(screen + kBattleState, kShips);
    // Another way each time it's lost: they pick whom to attack themselves, but
    // for their special attacks; all at the flagship; each at another near the
    // Elsior, which waits for them rather than go on alone. That's done too once it's hurt.
    const bool near = _lost % 3 == 2 || hullUnder(elsior, 70);
    const bool alone = !near && _lost % 3 == 0;
    const bool waits = objectOf(screen + kBattleState, kTakesMouse) != 0;
    const size_t step = _orders % kSteps;
    if (waits && step < 2) { // for an order gone wrong
        _due = frame + 30;
        return kCallOff;
    }
    const size_t ship = _orders / kSteps; // 0 is the Elsior
    const uint32_t object = objectOf(screen + kBattleState, kShips + 8 * uint32_t(ship));
    const bool damaged = hullUnder(object, 50);
    const bool charged = object && read(object + kSpirits) >= 100;
    const bool needed = object && (ship == 0 ? near : !alone || damaged || charged);
    // To the next ship after the last step, or if this one's to have no order, or one without a target.
    if ((!needed && step == 0) || ((ship == 0 || damaged) && step == 1))
        _orders += kSteps - step;
    else
        ++_orders;
    _due = frame + (step == 3 ? 60 : 15);
    if (_orders >= kShipCount * kSteps) {
        _orders = 0;
        _due = frame + (alone ? kLooksEvery : _given ? kOrdersEvery : kOrdersAgain);
    }
    if (!needed && step == 0)
        return std::nullopt;
    switch (step) {
    case 0:
        return Press{0, 0, std::to_string(ship)};
    case 1:
        // To wait, go for repairs, or make its special attack, which has to be charged.
        return Press{0, 0, ship == 0 ? "h" : damaged ? "s" : "f"};
    case 2:
        return waits || alone ? std::nullopt : std::optional(Press{0, 0, "a"});
    case 3:
        return Press{0, 0, "down", 0, 40}; // tilts the map, for what's far to be in it
    default:
        break;
    }
    if (!waits) { // the battle's opening is still shown, or it needs no target
        _given = false;
        return std::nullopt;
    }
    const std::optional<Press> target = alone  ? enemy(screen + kBattleState, object, 0)
                                        : near ? enemy(screen + kBattleState, elsior, ship - 1)
                                               : enemy(screen + kBattleState, 0, 0);
    _given = target.has_value();
    std::printf("[order] %llu: ship %zu, attack %s\n", static_cast<unsigned long long>(frame), ship,
                target ? "an enemy" : "nothing, as none is in sight");
    return target ? *target : kCallOff;
}

std::optional<AutoPlayer::Press> AutoPlayer::next(uint64_t frame) {
    const uint32_t program = read(kProgram);
    const uint32_t top = read(program + kTopScreen);
    const uint32_t kind = read(top + kScreenKind);
    const uint32_t screen = read(top + kScreenObject);
    const uint32_t scene = read(read(program + kProgress) + 0x90 + 8);
    if (kind != _kind || scene != _scene) {
        std::printf("[screen] %llu: %u, %s; scene %u\n", static_cast<unsigned long long>(frame), kind, screenName(kind),
                    scene);
        // The screen has to come up before it can be clicked.
        if (kind != _kind) {
            _due = frame + 30;
            _orders = 0;
            if (kind == kStory)
                _saved = false;
            if (kind == kResults)
                _lost = 0;
            if (kind == kGameOver) {
                ++_lost;
                _load = true;
            }
        }
        _kind = kind;
        _scene = scene;
    }
    if (frame < _due || !screen)
        return std::nullopt;
    if (kind == kStory || kind == kStoryBegun)
        return story(frame, screen);
    if (kind == kMap)
        return map(frame, screen);
    if (kind == kBattle)
        return battle(frame, screen);
    _due = frame + 45;
    switch (kind) {
    case kResults:
        return Press{563, 440}; // on
    case kQuestion:
        return Press{260, 247}; // yes
    case kBetweenParts:
        return _saved ? Press{534, 445} : Press{540, 330}; // on with the story, or save it
    case kSaving:
        return std::exchange(_saved, true) ? Press{525, 452} : Press{320, 88}; // close, or the first place
    case kGameOver:
        return Press{573, 449}; // to the title
    case kChapterTitle:
        return Press{320, 240};
    case kReport:
        return Press{320, 436}; // close
    case kTitle:
        return _load ? Press{320, 327} : Press{320, 290};
    case kSavedGames:
        return Press{320, 88}; // the first
    default:
        return std::nullopt;
    }
}

} // namespace reluva::ikusa::galaxyangel
