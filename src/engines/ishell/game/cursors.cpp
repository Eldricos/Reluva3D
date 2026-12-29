// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/game/cursors.h"

#include "common/stream.h"
#include "video/pict.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

namespace reluva::ishell {

namespace {

constexpr int kSize = 16;
// How long each picture of a moving pointer is shown: ours, about as long as the original's.
constexpr double kStepMs = 100;

struct Strip {
    const char *name;
    int hotX;
    int hotY;
    int count = 1;
};

// The pointers of each picture, from the top, as DefaultCursors.k and ETCCursors.k list them.
constexpr Strip kDefault[] = {
    {"oEmptyCursor", 0, 0},    {"oArrowCursor", 4, 1},      {"oFingerCursor", 7, 0},  {"oPlusCursor", 7, 7},
    {"oQueryCursor", 2, 4},    {"oDontCursor", 7, 7},       {"oTargetCursor", 7, 7},  {"oCrossCursor", 7, 7},
    {"oWatchCursor", 8, 8, 7}, {"oBusyCursor", 7, 7, 4},    {"oHandCursor", 7, 0, 6}, {"oEarthCursor", 7, 7, 7},
    {"oOpenHandCursor", 7, 0}, {"oClosedHandCursor", 7, 3},
};
constexpr Strip kExtra[] = {
    {"oETCRightHandCursor", 2, 2},
    {"ETCLeftHandCursor", 14, 2},
    {"oBigArrowCursor", 7, 1},
    {"oBackArrowCursor", 7, 10},
};

// The pointers over a scene, which are QuickTime VR's and not in the game's files: our own drawings of the same
// things, white, and outlined in black below. An arrow's tail is where the mouse is.
using Drawing = std::array<std::string_view, kSize>;
constexpr int kSceneHot = 7;
constexpr Drawing kRing = {
    "                ", //
    "                ", //
    "     #####      ", //
    "   ##     ##    ", //
    "   #       #    ", //
    "  #         #   ", //
    "  #         #   ", //
    "  #    #    #   ", //
    "  #         #   ", //
    "  #         #   ", //
    "   #       #    ", //
    "   ##     ##    ", //
    "     #####      ", //
    "                ", //
    "                ", //
    "                ", //
};
constexpr Drawing kRingHand = {
    "                ", //
    "                ", //
    "                ", //
    "     #####      ", //
    "    #     #     ", //
    "   #       #    ", //
    "   #       #    ", //
    "   #   ##  #    ", //
    "   #   ##  #    ", //
    "   #   ##       ", //
    "    #  ##       ", //
    "       ##### #  ", //
    "    ## ######## ", //
    "    ########### ", //
    "      ########  ", //
    "                ", //
};
constexpr Drawing kOver = {
    "                ", //
    "       #        ", //
    "      ###       ", //
    "     #####      ", //
    "    #######     ", //
    "   #########    ", //
    "  ###########   ", //
    "     #####      ", //
    "     #####      ", //
    "                ", //
    "     #####      ", //
    "     #####      ", //
    "                ", //
    "                ", //
    "                ", //
    "                ", //
};
constexpr Drawing kLeft = {
    "                ", //
    "                ", //
    "                ", //
    "    #           ", //
    "   ##           ", //
    "  ###           ", //
    " #### ####      ", //
    "##########      ", //
    " #### ####      ", //
    "  ###           ", //
    "   ##           ", //
    "    #           ", //
    "                ", //
    "                ", //
    "                ", //
    "                ", //
};
constexpr Drawing kUpLeft = {
    "                ", //
    " #######        ", //
    " ######         ", //
    " #####          ", //
    " #####          ", //
    " ######         ", //
    " ##  ####       ", //
    " #    ###       ", //
    "      ###       ", //
    "                ", //
    "                ", //
    "                ", //
    "                ", //
    "                ", //
    "                ", //
    "                ", //
};

struct ScenePointer {
    const char *name;
    const Drawing &drawing;
    bool mirrored = false; // left for right
    bool upended = false;
    bool turned = false; // its rows for its columns, first
    bool barred = false; // where it points up or down
};

constexpr ScenePointer kScene[] = {
    {"scene", kRing},
    {"sceneHand", kRingHand},
    {"sceneOver", kOver},
    {"sceneLeft", kLeft},
    {"sceneRight", kLeft, true},
    {"sceneUp", kLeft, false, false, true},
    {"sceneDown", kLeft, false, true, true},
    {"sceneUpLeft", kUpLeft},
    {"sceneUpRight", kUpLeft, true},
    {"sceneDownLeft", kUpLeft, false, true},
    {"sceneDownRight", kUpLeft, true, true},
    {"sceneUpStop", kLeft, false, false, true, true},
    {"sceneDownStop", kLeft, false, true, true, true},
    {"sceneUpLeftStop", kUpLeft, false, false, false, true},
    {"sceneUpRightStop", kUpLeft, true, false, false, true},
    {"sceneDownLeftStop", kUpLeft, false, true, false, true},
    {"sceneDownRightStop", kUpLeft, true, true, false, true},
};

Cursor drawn(const ScenePointer &pointer) {
    // Turned about the middle of the point the mouse is at, so that it stays there.
    const auto inked = [&](int x, int y) {
        x = pointer.mirrored ? 2 * kSceneHot - x : x;
        y = pointer.upended ? 2 * kSceneHot - y : y;
        if (pointer.barred && y < 2)
            return y == 0 && x > 0 && x < 2 * kSceneHot;
        if (pointer.turned)
            std::swap(x, y);
        return x >= 0 && x < kSize && y >= 0 && y < kSize && pointer.drawing[size_t(y)][size_t(x)] == '#';
    };
    Cursor cursor{kSize, kSize, kSceneHot, kSceneHot, std::vector<uint8_t>(size_t(kSize) * kSize * 4)};
    for (int y = 0; y < kSize; y++)
        for (int x = 0; x < kSize; x++) {
            const bool edge = inked(x - 1, y) || inked(x + 1, y) || inked(x, y - 1) || inked(x, y + 1);
            uint8_t *to = cursor.pixel(x, y);
            std::fill_n(to, 3, uint8_t(inked(x, y) ? 255 : 0));
            to[3] = inked(x, y) || edge ? 255 : 0;
        }
    return cursor;
}

// A pointer is a row of three squares: its colours, the same in black and white, and its shape in black.
Cursor cut(const image::Image &picture, int top, const Strip &strip) {
    Cursor cursor{kSize, kSize, strip.hotX, strip.hotY, std::vector<uint8_t>(size_t(kSize) * kSize * 4)};
    for (int y = 0; y < kSize; y++)
        for (int x = 0; x < kSize; x++) {
            const uint8_t *from = picture.pixel(x, top + y);
            uint8_t *to = cursor.pixel(x, y);
            for (int n = 0; n < 3; n++)
                to[n] = from[n];
            to[3] = picture.pixel(2 * kSize + x, top + y)[0] < 128 ? 255 : 0;
        }
    return cursor;
}

} // namespace

void Cursors::load(const std::function<std::optional<std::filesystem::path>(const std::string &)> &find) {
    for (const ScenePointer &pointer : kScene)
        _cursors[pointer.name] = {drawn(pointer)};
    const auto read = [&](const char *name, const auto &strips) {
        const auto file = find(name);
        std::vector<uint8_t> data;
        image::Image picture;
        if (!file || !readFile(*file, data) || pict::decode(data, picture) || picture.w < 3 * kSize)
            return;
        int top = 0;
        for (const Strip &strip : strips)
            for (int n = 0; n < strip.count && top + kSize <= picture.h; n++, top += kSize)
                _cursors[strip.name].push_back(cut(picture, top, strip));
    };
    read("Scripts/DefaultCursors.pic", kDefault);
    read("Scripts/ETCCursors.PIC", kExtra);
}

const Cursor *Cursors::find(const std::string &name, double now) const {
    const auto it = _cursors.find(name);
    if (it == _cursors.end())
        return nullptr;
    return &it->second[size_t(now / kStepMs) % it->second.size()];
}

} // namespace reluva::ishell
