// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/briefing.h"

#include "engines/newworlds/game/ai_data.h"
#include "engines/newworlds/game/briefing_data.h"

#include <algorithm>
#include <cctype>

namespace reluva::newworlds {

namespace {

using V = BriefingView;

// A clip's number and letter: "K12009A" -> (9, 'A'); the number is the
// last three digits before an optional letter.
std::pair<int, char> clipOrder(const std::string &stem) {
    size_t end = stem.size();
    char letter = 0;
    if (end && std::isalpha(static_cast<unsigned char>(stem[end - 1])))
        letter = char(std::toupper(static_cast<unsigned char>(stem[--end])));
    int n = 0;
    for (size_t i = end >= 3 ? end - 3 : 0; i < end; ++i)
        n = n * 10 + (std::isdigit(static_cast<unsigned char>(stem[i])) ? stem[i] - '0' : 0);
    return {n, letter};
}

// "~HEADING~text" -> "HEADING"; empty if the string isn't a page.
std::string headingOf(const std::string &text) {
    if (text.size() < 2 || text[0] != '~')
        return {};
    const size_t close = text.find('~', 1);
    return close == std::string::npos ? std::string() : text.substr(1, close - 1);
}

// Pages the generic rule shows: headed, with text, not a transmission or
// the pass and fail pages.
bool briefingPage(const std::string &text) {
    std::string heading = headingOf(text);
    if (heading.empty())
        return false;
    for (char &c : heading)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    if (heading.find("TRANSMISSION") != std::string::npos || heading.find("RECEIVING") != std::string::npos ||
        heading.rfind("MISSION PASS", 0) == 0 || heading.rfind("MISSION FAIL", 0) == 0)
        return false;
    const std::string body = text.substr(heading.size() + 2);
    return body.find_first_not_of(" \t\r\n") != std::string::npos;
}

} // namespace

bool clipBefore(const std::string &a, const std::string &b) {
    return clipOrder(a) < clipOrder(b);
}

bool hasRecordedBriefing(std::string_view shortName, char side) {
    return !briefingRows(shortName, char(std::toupper(static_cast<unsigned char>(side)))).empty();
}

std::vector<BriefingStep> briefingScript(std::string_view shortName, char side, const StringTable &table,
                                         const std::vector<std::string> &clips) {
    std::vector<BriefingStep> out;
    // The executable's table: each step's clip, page, view and object.
    if (const auto rows = briefingRows(shortName, char(std::toupper(static_cast<unsigned char>(side))));
        !rows.empty()) {
        static constexpr V kViews[] = {V::kRelief, V::kGround, V::kModel, V::kGalaxy, V::kStarSystem, V::kEmblem};
        for (const BriefingRow *r : rows) {
            BriefingStep step;
            step.clip = r->clip;
            step.page = r->page;
            step.view = kViews[std::clamp(r->view, 0, 5)];
            step.siteA = r->a, step.siteB = r->b;
            // Its light by the side that owns the object the game names
            // (STNW.exe 0x4d87a5: [object]+0x18, its slot: 0 the
            // Federation's, 1 the Klingons', 2 the Romulans', else the
            // natives' default): the mission's first of the type, slots 0-6
            // in turn (0x582ccc); its type's race when none is placed.
            if (const CombatType *t = r->type ? combatType(r->type) : nullptr) {
                step.model = t->model, step.modelRace = t->race;
                bool found = false;
                for (int slot = 0; slot < 7 && !found; ++slot)
                    for (const SidePlacement *p : sidePlacements(shortName, slot))
                        if (p->type == r->type) {
                            step.modelRace = slot == 0 ? 'F' : slot == 1 ? 'K' : slot == 2 ? 'R' : '?';
                            found = true;
                            break;
                        }
            }
            step.minimum = r->minimum * kScriptSecond;
            step.scene = r->scene;
            step.scheme = r->scheme;
            step.zoom = r->zoom, step.tricorderView = r->tricorderView;
            step.hold = r->hold;
            step.solid = r->solid;
            step.textSlot = r->textSlot;
            step.sceneSlot = r->sceneSlot;
            const BriefingCamera &cam = briefingCamera(*r);
            step.cameraMode = cam.mode, step.lag = cam.lag, step.distance = cam.distance;
            step.objectSet = cam.object, step.towardSet = cam.toward;
            // (The Taubat colonies' places, for mode 13 where their sets
            // aren't found: ~Taubat_Colony_1 the house at 334:182,
            // ~Taubat_Colony_2 the hangar at 330:166.)
            if (step.cameraMode == 13 && step.objectSet == "~Taubat_Colony_1")
                step.shoulderA = 334, step.shoulderB = 182, step.towardA = 330, step.towardB = 166;
            if (step.cameraMode == 13 && step.objectSet == "~Taubat_Colony_2")
                step.shoulderA = 330, step.shoulderB = 166, step.towardA = 334, step.towardB = 182;
            out.push_back(std::move(step));
        }
        return out;
    }
    std::vector<std::string> sorted = clips;
    std::stable_sort(sorted.begin(), sorted.end(), clipBefore);
    std::vector<uint32_t> pages;
    for (const StringTable::String &s : table.strings())
        if (briefingPage(s.text))
            pages.push_back(s.id);
    const size_t n = std::max(pages.size(), sorted.size());
    for (size_t i = 0; i < n; ++i) {
        BriefingStep step;
        step.clip = i < sorted.size() ? sorted[i] : std::string();
        step.page = i < pages.size() ? pages[i] : 0;
        step.view = i >= pages.size() ? V::kEmblem : i == 0 ? V::kGalaxy : i == 1 ? V::kStarSystem : V::kGround;
        out.push_back(std::move(step));
    }
    return out;
}

Color briefingModelLight(char race) {
    auto c = [](float r, float g, float b) {
        return Color{uint8_t(r * 255 + 0.5f), uint8_t(g * 255 + 0.5f), uint8_t(b * 255 + 0.5f)};
    };
    switch (race) {
    case 'F':
        return c(0.27f, 0.64f, 1.0f);
    case 'K':
        return c(1.0f, 0.64f, 0.5f);
    case 'R':
        return c(0.27f, 1.0f, 0.64f);
    default:
        return c(0.5f, 0.5f, 1.0f);
    }
}

bool briefingSlot(int slot, int &x, int &y, int &w, int &h) {
    // STNW.exe's table (0x6580a0): slot, left, top, width, height.
    static constexpr int kSlots[7][2] = {{20, 20}, {220, 40}, {420, 20}, {20, 180}, {420, 180}, {20, 340}, {220, 320}};
    if (slot < 1 || slot > 7)
        return false;
    x = kSlots[slot - 1][0], y = kSlots[slot - 1][1], w = 184, h = 144;
    return true;
}

} // namespace reluva::newworlds
