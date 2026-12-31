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
// names are guessed, and it has no program's number here.
constexpr ScriptAnimation kAnimations[] = {
    {0, -1, "pause1", "cpause1"},        {1, 10052, "pause2", "cpause2"},     {2, 10030, "listen", "listen"},
    {3, 10032, "meditate", nullptr},     {4, 10033, "meditate", nullptr},     {5, 10038, "tlknorm", "tlknorm"},
    {6, 10039, "tlkplead", "tlknorm"},   {7, 10040, "tlkforce", "tlknorm"},   {8, 10041, "tlklaugh", "tlknorm"},
    {9, 10042, "tlksad", "tlknorm"},     {10, 10059, "getfromgnd", nullptr},  {11, 10060, "getfromtbl", nullptr},
    {12, 10057, "pausetrd", "cpause1"},  {13, 10058, "pausepsn", "cpause1"},  {14, 10120, "flirt", nullptr},
    {15, 10121, "usecomplp", nullptr},   {16, 10122, "dance", nullptr},       {17, 10123, "dance1", nullptr},
    {18, 10124, "horror", "horror"},     {19, 10118, "disabled", "disabled"}, {20, 10118, "disabled", "disabled"},
    {21, 10023, "spasm", "cspasm"},      {22, 10137, "sleep", "sleep"},       {23, 10139, "prone", nullptr},
    {24, 10151, "pause3", nullptr},      {25, 10152, "weld", "weld"},         {26, 10006, "dead", "cdead"},
    {27, 10154, "talkinj", "talkinj"},   {28, 10155, "listeninj", "listen"},  {29, 10160, "treatinjlp", nullptr},
    {30, 10156, "dead3", "cdead"},       {31, 10163, "kdtlkangry", nullptr},  {32, 10164, "kdtlksad", nullptr},
    {100, 10053, "hturnl", "chturnl"},   {101, 10054, "hturnr", "chturnr"},   {102, 10055, "pausesh", "cpause1"},
    {103, 10056, "pausebrd", "cpause1"}, {104, 10034, "salute", nullptr},     {105, 10035, "bow", nullptr},
    {106, 10029, "greeting", nullptr},   {107, 10028, "taunt", "ctaunt"},     {108, 10044, "victory", "cvictory"},
    {109, 10044, "victory", "cvictory"}, {110, 10044, "victory", "cvictory"}, {113, 10125, "usecomp", "usecomp"},
    {114, 10126, "persuade", nullptr},   {115, 10127, "activate", nullptr},   {116, 10150, "choke", "choke"},
    {117, 10129, "throwgren", nullptr},  {118, 10130, "throwgren1", nullptr}, {119, 10142, "usecomp", "usecomp"},
    {120, 10159, "treatinj", nullptr},
};

// 200 to 213, by the placeables' switch at 0x54072b.
constexpr std::array<const char *, 14> kPlaceable{"on",         "off",        "open",       "close",      "animloop01",
                                                  "animloop02", "animloop03", "animloop04", "animloop05", "animloop06",
                                                  "animloop07", "animloop08", "animloop09", "animloop10"};

} // namespace

const ScriptAnimation *programAnimation(int program) {
    for (const ScriptAnimation &a : kAnimations)
        if (program >= 0 && a.program == program)
            return &a;
    return nullptr;
}

// The 29th of each range is cut039's, not cut029's, as the program's
// switch has it; no conversation names one (from the code).
std::string cutAnimation(int number) {
    static constexpr std::array<const char *, 4> kSuffixes{"", "w", "l", "wl"};
    const int range = (number - 1000) / 200;
    const int n = (number - 1000) % 200 + 1;
    if (number < 1000 || range >= int(kSuffixes.size()) || n > 128)
        return "";
    const int shown = n == 29 ? 39 : n;
    std::string name = "cut000";
    name[3] = char('0' + shown / 100);
    name[4] = char('0' + shown / 10 % 10);
    name[5] = char('0' + shown % 10);
    return name + kSuffixes[size_t(range)];
}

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
