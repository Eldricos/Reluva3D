// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/world/animations.h"

#include <array>
#include <cstddef>

namespace reluva::odyssey {

namespace {

// By ActionPlayAnimation's switch at 0x5403da, from the number to the
// program's own, and 0x69c370's, from that to animations.2da's row for a
// humanoid and for any other model. 0 takes another way, not traced: its
// names are guessed.
constexpr ScriptAnimation kAnimations[] = {
    {0, "pause1", "cpause1"},     {1, "pause2", "cpause2"},     {2, "listen", "listen"},
    {3, "meditate", nullptr},     {4, "meditate", nullptr},     {5, "tlknorm", "tlknorm"},
    {6, "tlkplead", "tlknorm"},   {7, "tlkforce", "tlknorm"},   {8, "tlklaugh", "tlknorm"},
    {9, "tlksad", "tlknorm"},     {10, "getfromgnd", nullptr},  {11, "getfromtbl", nullptr},
    {12, "pausetrd", "cpause1"},  {13, "pausepsn", "cpause1"},  {14, "flirt", nullptr},
    {15, "usecomplp", nullptr},   {16, "dance", nullptr},       {17, "dance1", nullptr},
    {18, "horror", "horror"},     {19, "disabled", "disabled"}, {20, "disabled", "disabled"},
    {21, "spasm", "cspasm"},      {22, "sleep", "sleep"},       {23, "prone", nullptr},
    {24, "pause3", nullptr},      {25, "weld", "weld"},         {26, "dead", "cdead"},
    {27, "talkinj", "talkinj"},   {28, "listeninj", "listen"},  {29, "treatinjlp", nullptr},
    {30, "dead3", "cdead"},       {31, "kdtlkangry", nullptr},  {32, "kdtlksad", nullptr},
    {100, "hturnl", "chturnl"},   {101, "hturnr", "chturnr"},   {102, "pausesh", "cpause1"},
    {103, "pausebrd", "cpause1"}, {104, "salute", nullptr},     {105, "bow", nullptr},
    {106, "greeting", nullptr},   {107, "taunt", "ctaunt"},     {108, "victory", "cvictory"},
    {109, "victory", "cvictory"}, {110, "victory", "cvictory"}, {113, "usecomp", "usecomp"},
    {114, "persuade", nullptr},   {115, "activate", nullptr},   {116, "choke", "choke"},
    {117, "throwgren", nullptr},  {118, "throwgren1", nullptr}, {119, "usecomp", "usecomp"},
    {120, "treatinj", nullptr},
};

// 200 to 213, by the placeables' switch at 0x54072b.
constexpr std::array<const char *, 14> kPlaceable{"on",         "off",        "open",       "close",      "animloop01",
                                                  "animloop02", "animloop03", "animloop04", "animloop05", "animloop06",
                                                  "animloop07", "animloop08", "animloop09", "animloop10"};

} // namespace

const ScriptAnimation *scriptAnimation(int number) {
    for (const ScriptAnimation &a : kAnimations)
        if (a.number == number)
            return &a;
    return nullptr;
}

// 116 is both ANIMATION_LOOPING_CHOKE and the fire-and-forget one; it's
// taken as the second, by its number (guessed).
bool loopingAnimation(int number) {
    return number >= 0 && number < 100;
}

const char *placeableAnimation(int number) {
    return number >= 200 && number < 200 + int(kPlaceable.size()) ? kPlaceable[std::size_t(number - 200)] : nullptr;
}

} // namespace reluva::odyssey
