// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Floors page: each floor as the game first shows it, with what the
// program's tables put there marked: shut doors, phones and what they do,
// keys, trap doors, and where Noids come in.
//   Left/Right: floor   Home/End: street/roof   M: marks
//   Space: doors open, trap doors open and phones ringing

#include "engines/noid/pages/pages.h"

#include "common/events.h"
#include "graphics/font.h"

#include <algorithm>

namespace reluva::noid {

namespace {

constexpr int kZoom = 2;
constexpr Color kDoorMark{255, 220, 90};
constexpr Color kPhoneMark{120, 255, 160};
constexpr Color kKeyMark{255, 140, 255};
constexpr Color kTrapDoorMark{255, 110, 90};
constexpr Color kNoidMark{140, 210, 255};

const char *phoneName(PhoneKind kind) {
    switch (kind) {
    case PhoneKind::kBomb:
        return "phone: bomb";
    case PhoneKind::kBombTwice:
        return "phone: bomb, twice";
    case PhoneKind::kBombThrice:
        return "phone: bomb, 3 times";
    case PhoneKind::kKey:
        return "phone: key";
    case PhoneKind::kClue:
        return "phone: clue";
    case PhoneKind::kBonus:
        return "phone: bonus";
    case PhoneKind::kComputer:
        return "computer";
    case PhoneKind::kLastDoor:
        return "last door";
    }
    return "?";
}

const char *noidName(NoidKind kind) {
    switch (kind) {
    case NoidKind::kWalking:
        return "Noid";
    case NoidKind::kLauncher:
        return "Noid with rockets";
    case NoidKind::kRocket:
        return "rocket";
    case NoidKind::kPlane:
        return "plane";
    case NoidKind::kBalloon:
        return "water balloon";
    }
    return "?";
}

std::string floorName(int floor) {
    if (floor == kStreet)
        return "Street";
    if (floor == kRoof)
        return "Roof";
    const int first = (floor - 1) * kStoreys + 1;
    return "Floors " + std::to_string(first) + " to " + std::to_string(first + kStoreys - 1);
}

class FloorPage : public Page {
public:
    FloorPage(Surface &screen, const GameData &data) : _screen(screen), _data(data) {}

    const char *name() const override { return "Floors"; }
    void activate(uint64_t) override { draw(); }

    void handleKey(uint32_t key, uint64_t) override {
        switch (key) {
        case key::kRight:
            _floor = std::min(kFloors - 1, _floor + 1);
            break;
        case key::kLeft:
            _floor = std::max(0, _floor - 1);
            break;
        case key::kHome:
            _floor = 0;
            break;
        case key::kEnd:
            _floor = kFloors - 1;
            break;
        case 'm':
            _marks = !_marks;
            break;
        case key::kSpace:
            _changed = !_changed;
            break;
        default:
            return;
        }
        draw();
    }

private:
    int storeyY(int storey) const { return _data.tables.storeyY[size_t(storey - 1)]; }
    const Picture *background(int index) const { return _data.picture("BACKGR.XYZ", index); }

    // Draws it on the floor if it changes and that's to be shown, and marks its place.
    void thing(Picture &screen, int index, int x, int y, Color mark, const std::string &text, bool changes = true) {
        const Picture *picture = background(index);
        if (picture && changes && _changed)
            copyPicture(screen, *picture, x, y);
        const int w = picture ? picture->w : 8;
        const int h = picture ? picture->h : 8;
        _placed.push_back({(x & ~3) * kZoom - 1, y * kZoom - 1, w * kZoom + 2, h * kZoom + 2, mark, text});
    }

    void draw() {
        const Floor &floor = _data.tables.floors[size_t(_floor)];
        Picture screen = drawFloor(_data, _floor);
        _placed.clear();
        for (int storey = 1; storey <= kStoreys; ++storey) {
            const int y = _data.tables.doorY[size_t(storey - 1)];
            if (floor.doors.shutLeft[size_t(storey - 1)])
                thing(screen, doorPicture(true, false), kDoorLeftX, y, kDoorMark, "shut door");
            if (floor.doors.shutRight[size_t(storey - 1)])
                thing(screen, doorPicture(false, false), kDoorRightX, y, kDoorMark, "shut door");
        }
        for (const Phone &phone : floor.phones)
            thing(screen, kPhoneRingingPicture, phone.x, storeyY(phone.storey) - 1, kPhoneMark, phoneName(phone.kind),
                  rings(phone.kind));
        for (const TrapDoor &trap : floor.trapDoors) {
            const int y = storeyY(trap.storey);
            thing(screen, kHolePicture, trap.x, y + kHoleY, kTrapDoorMark, "trap door");
            if (const Picture *edge = background(kHoleEdgePicture); edge && _changed)
                copyPicture(screen, *edge, trap.x, y + kHoleEdgeY);
        }
        drawPicture(_screen, screen, 0, 0, kZoom);
        if (_marks)
            drawMarks(floor);
        drawInfo(_screen,
                 floorName(_floor) + ", " + floorPictureFile(_floor) + ": song " +
                     std::to_string(floorSong(_floor) + 1) + ", at most " + std::to_string(floor.mostNoids) + " Noids",
                 "Left/Right: floor   Space: doors, trap doors, phones   M: marks   Tab: page");
    }

    void drawMarks(const Floor &floor) {
        for (const Key &key : floor.keys)
            if (const Picture *p = background(kKeyPicture))
                _placed.push_back(
                    {(key.x & ~3) * kZoom - 1, key.y * kZoom - 1, p->w * kZoom + 2, p->h * kZoom + 2, kKeyMark, "key"});
        for (const Mark &m : _placed) {
            frameRect(_screen, m.x, m.y, m.w, m.h, m.color);
            label(m.x, m.y - font::kLineHeight - 1, m.text, m.color);
        }
        // Noids by the side and storey they come in at, a line each.
        int lines[2][kStoreys] = {};
        for (const Wave &wave : floor.waves) {
            const std::string text = std::string(noidName(wave.kind)) + ", 1 in " + std::to_string(wave.chance) +
                                     ", speed " + std::to_string(wave.speed);
            const int width = int(text.size()) * font::kAdvance + 2;
            const int line = lines[wave.fromLeft ? 0 : 1][wave.storey - 1]++;
            label(wave.fromLeft ? 0 : kPageW - width, storeyY(wave.storey) * kZoom + 8 + line * (font::kLineHeight + 1),
                  text, kNoidMark);
        }
    }

    // On black, so that it can be read over any picture.
    void label(int x, int y, const std::string &text, Color color) {
        const int width = int(text.size()) * font::kAdvance + 2;
        x = std::clamp(x, 0, std::max(0, kPageW - width));
        y = std::max(y, 0);
        fillRect(_screen, x, y, width, font::kLineHeight, {0, 0, 0});
        font::drawText(_screen, x + 1, y + 1, text, color);
    }

    struct Mark {
        int x;
        int y;
        int w;
        int h;
        Color color;
        std::string text;
    };

    Surface &_screen;
    const GameData &_data;
    int _floor = 0;
    bool _marks = true;
    bool _changed = false;
    std::vector<Mark> _placed;
};

} // namespace

std::unique_ptr<Page> makeFloorPage(Surface &screen, const GameData &data) {
    return std::make_unique<FloorPage>(screen, data);
}

} // namespace reluva::noid
