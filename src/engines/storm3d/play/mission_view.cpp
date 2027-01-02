// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/play/mission_view.h"

#include "audio/wav.h"
#include "common/text.h"
#include "engines/storm3d/formats/odf.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <map>
#include <numbers>
#include <set>

namespace reluva::storm3d {

namespace {

constexpr Color kClear = {0, 0, 0};

float distanceOf(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
}
// RTS_CFG.h's limits on the overview's height.
constexpr float kMinHeight = 10;  // OVERVIEW_MIN_HEIGHT
constexpr float kMaxHeight = 700; // OVERVIEW_MAX_HEIGHT
constexpr float kFocus = 200;     // OVERVIEW_PARABOLA_FOCUS
// Fitted to the camera in the game's memory before and after its keys
// (camera.md): + held 0.6 s took the height from 450 to 333.4, e^-0.3, so
// it zooms by e^0.5 a second; * held 0.6 s turned it 17.3 degrees; an
// arrow held 0.6 s at 333.4 high moved the target 908, about
// KEYBOARD_SCROLL_RATE (6) times the camera's distance behind it a second.
constexpr double kZoomPerSecond = 0.5;
constexpr double kTurnPerSecond = 0.5;
constexpr double kScrollRate = 6; // KEYBOARD_SCROLL_RATE
// How far the camera looks, for its near and far planes.
constexpr float kRange = 1000;
// Pixels the pointer may move between press and release, and still click.
constexpr int kClickSlop = 4;
// The ring lies near the map's plane: the starbase's and a ship's, placed
// back in the world, at 3.2 and 7.0.
constexpr float kRingHeight = 5;
// Pixels between the health bar's top and its unit's box's top.
constexpr int kBarAbove = 6;

// A place's cell on a computer player's map, `across` by `down` cells
// from the map's least x and z: its place cut to whole units, its row
// counted from the map's far edge (0x420920, 0x40f590), so a unit just
// past a line between two cells is in the one below it.
size_t cellAt(const BznMap &map, int across, int down, const gfx::Vec3 &at) {
    const int x = std::clamp(int((std::trunc(at[0]) - map.area[0]) / Strategy::kCell), 0, across - 1);
    const int row = int((map.area[5] - std::trunc(at[2])) / Strategy::kCell);
    const int z = std::clamp(down - 1 - row, 0, down - 1);
    return size_t(z * across + x);
}

Odf::Loader loaderOf(const SearchSet &files) {
    return [&files](std::string_view name, std::string &text) {
        std::vector<uint8_t> data;
        if (Error err = files.read(name, data))
            return err;
        text.assign(data.begin(), data.end());
        return Error::success();
    };
}

} // namespace

Odf::Loader MissionView::odfLoader() const {
    return [this](std::string_view name, std::string &text) {
        if (auto it = _texts.find(name); it != _texts.end()) {
            text = it->second;
            return Error::success();
        }
        std::vector<uint8_t> data;
        if (Error err = _files.files().read(name, data))
            return err;
        text.assign(data.begin(), data.end());
        _texts.emplace(std::string(name), text);
        return Error::success();
    };
}

int MissionView::actionOf(uint32_t key) {
    switch (key) {
    case key::kKpPlus:
        return kZoomIn;
    case key::kKpMinus:
        return kZoomOut;
    case key::kKpDivide:
        return kTurnLeft;
    case key::kKpMultiply:
        return kTurnRight;
    case key::kLeft:
        return kScrollLeft;
    case key::kRight:
        return kScrollRight;
    case key::kUp:
        return kScrollUp;
    case key::kDown:
        return kScrollDown;
    default:
        return -1;
    }
}

MissionView::Overview MissionView::moved(Overview o, const std::set<int> &actions, double seconds) {
    const double zoom = (actions.count(kZoomOut) ? 1 : 0) - (actions.count(kZoomIn) ? 1 : 0);
    o.height = std::clamp(float(o.height * std::exp(zoom * kZoomPerSecond * seconds)), kMinHeight, kMaxHeight);
    // * turns it the way the game's memory showed: to a smaller angle.
    o.turn +=
        float(((actions.count(kTurnLeft) ? 1 : 0) - (actions.count(kTurnRight) ? 1 : 0)) * kTurnPerSecond * seconds);
    const double across = (actions.count(kScrollRight) ? 1 : 0) - (actions.count(kScrollLeft) ? 1 : 0);
    const double ahead = (actions.count(kScrollUp) ? 1 : 0) - (actions.count(kScrollDown) ? 1 : 0);
    const double step = kScrollRate * std::sqrt(kFocus * o.height) * seconds;
    // Right is (cos a, -sin a) in the game's left-handed coordinates; ahead (sin a, cos a).
    const double s = std::sin(o.turn);
    const double c = std::cos(o.turn);
    o.target[0] += float((across * c + ahead * s) * step);
    o.target[2] += float((-across * s + ahead * c) * step);
    return o;
}

Hud::Resources MissionView::resourcesOf(const Hud::Resources &start, const std::vector<std::string> &units,
                                        const SearchSet &files) {
    Hud::Resources r = start;
    r.officers = 0;
    const Odf::Loader loader = loaderOf(files);
    for (const std::string &unit : units) {
        Odf odf;
        if (odf.load(unit + ".odf", loader))
            continue;
        r.officers += int(odf.number("officerCost"));
        r.maxOfficers += int(odf.number("officerGain"));
    }
    return r;
}

Hud::Unit MissionView::displayOf(const std::string &odfName, const Odf::Loader &loader, const Hud &hud, size_t pick) {
    Hud::Unit u;
    Odf odf;
    if (odf.load(odfName + ".odf", loader))
        return u;
    const std::string race = text::toLower(odf.string("race", "federation"));
    u.raceIcon = race + "_icon";
    u.className = odf.string("unitName");
    const std::vector<std::string> names = odf.strings("possibleCraftNames");
    if (!names.empty())
        u.name = names[pick % names.size()];
    u.crew = int(odf.number("crewCost"));
    // A ship without maximumCrew has room for no more than it comes with:
    // the construction ship's 500/500.
    u.maxCrew = int(odf.number("maximumCrew", u.crew));
    u.officers = int(odf.number("officerCost"));
    // Its wireframe: the race's letter, W, the rest of its name (FWbase).
    if (!odfName.empty())
        u.wireframe =
            std::string(1, char(std::toupper(static_cast<unsigned char>(odfName[0])))) + "W" + odfName.substr(1);
    // A system it has costs crew when hit; the starbase, without engines,
    // loses none to them.
    static const char *const kSystems[] = {"shieldGenerator", "engines", "weapons", "lifeSupport", "sensors"};
    for (size_t i = 0; i < u.systems.size(); ++i)
        u.systems[i] = odf.number(std::string(kSystems[i]) + "CrewLoss") > 0;
    bool attacks = false;
    for (int i = 1;; ++i) {
        const std::string weapon = odf.string("weapon" + std::to_string(i));
        if (weapon.empty())
            break;
        const std::string button = "b_" + text::toLower(weapon);
        if (!hud.hasSprite(button))
            attacks = true;
        else if (std::find(u.specials.begin(), u.specials.end(), button) == u.specials.end())
            u.specials.push_back(button);
    }
    const bool starbase = text::equalsIgnoreCase(odf.string("classLabel"), "starbase");
    const bool moves = odf.number("enginesHitPoints") > 0;
    u.controls.push_back({1, "b_move", "bb_standard", moves});
    u.controls.push_back({2, "b_attack", "bb_standard", attacks});
    u.controls.push_back({3, "b_stop", "bb_standard", true});
    // Seen dark on the construction ship, the one ship seen yet.
    // Repair and Recrew, for a ship: lit as it draws, while it needs it.
    if (!starbase)
        u.controls.push_back({4, "b_repair", "bb_standard", false});
    u.controls.push_back({5, "b_order", "bb_standard", true});
    u.controls.push_back({6, "b_standdown", "bb_standard", true});
    if (starbase) {
        static const std::map<std::string, std::string> kOfficers = {
            {"federation", "b_fedoff"}, {"klingon", "b_klingoff"}, {"romulan", "b_romoff"}, {"borg", "b_borgoff"}};
        auto officers = kOfficers.find(race);
        u.controls.push_back({7, "b_recrew", "bb_standard", true});
        u.controls.push_back({9, officers == kOfficers.end() ? "b_fedoff" : officers->second, "bb_build", true});
    }
    if (!odf.string("buildItem0").empty())
        u.controls.push_back({10, "b_build", "bb_standard", true});
    if (starbase)
        u.controls.push_back({11, "b_rally", "bb_standard", true});
    return u;
}

std::vector<Hud::Unit::Button> MissionView::orderPanelOf(bool ship) {
    std::vector<Hud::Unit::Button> panel = {{1, "b_galert", "bb_standard", true},
                                            {2, "b_yalert", "bb_standard", true},
                                            {3, "b_ralert", "bb_standard", true}};
    if (ship) {
        panel.push_back({4, "b_patrol", "bb_standard", true});
        panel.push_back({5, "b_scout", "bb_standard", true});
        panel.push_back({6, "b_sandd", "bb_standard", true});
        panel.push_back({7, "b_guard", "bb_standard", true});
    }
    panel.push_back({10, "b_decom", "bb_standard", true});
    panel.push_back({12, "b_back", "bb_standard", true});
    return panel;
}

void MissionView::sendTo(std::vector<Movement::Ship> &ships, const std::vector<MapScene::Unit> &units,
                         const std::vector<int> &selection, const std::vector<bool> &moves, const gfx::Vec3 &point,
                         const Movement::Terrain &terrain, const std::vector<float> &warpSpeeds, bool formation,
                         const std::vector<Movement::Link> &links, std::vector<std::pair<size_t, size_t>> *through) {
    // Ships keep the rings' half sides apart, as the original's way round
    // the starbase did.
    std::vector<Movement::Obstacle> standing;
    for (size_t i = 0; i < units.size(); ++i)
        if (i >= moves.size() || !moves[i])
            standing.push_back({ringMiddleOf(units[i]), ringHalfOf(units[i])});
    std::vector<size_t> going;
    for (int i : selection)
        if (size_t(i) < ships.size() && size_t(i) < moves.size() && moves[size_t(i)])
            going.push_back(size_t(i));
    if (going.empty())
        return;
    // RTS_CFG.h's FORMATION_SPACING; clusters of those within 800 of one's
    // middle (0x47be70).
    constexpr float kSpacing = 100;
    constexpr float kCluster = 800;
    struct Cluster {
        std::vector<size_t> ships;
        gfx::Vec3 middle{};
    };
    std::vector<Cluster> clusters;
    for (size_t i : going) {
        const gfx::Vec3 &at = ships[i].at;
        auto near = std::find_if(clusters.begin(), clusters.end(), [&at](const Cluster &c) {
            return std::hypot(c.middle[0] - at[0], c.middle[2] - at[2]) <= kCluster;
        });
        if (near == clusters.end())
            near = clusters.insert(clusters.end(), Cluster{});
        near->ships.push_back(i);
        const float n = float(near->ships.size());
        for (size_t d = 0; d < 3; ++d)
            near->middle[d] += (at[d] - near->middle[d]) / n;
    }
    // Several, side by side across the way they're going on average.
    float angle = 0;
    for (size_t i : going)
        angle += std::atan2(point[2] - ships[i].at[2], point[0] - ships[i].at[0]);
    angle /= float(going.size());
    gfx::Vec3 centre = point;
    for (const Cluster &cluster : clusters) {
        const size_t count = cluster.ships.size();
        const int side = int(std::ceil(std::sqrt(double(count))));
        // The slots, row by row from the far side, each taken by the
        // nearest left of the ships, with the grid laid from the cluster's
        // corner (0x47c420).
        float x0 = 1e30f;
        float z0 = 1e30f;
        for (size_t i : cluster.ships)
            x0 = std::min(x0, ships[i].at[0]), z0 = std::min(z0, ships[i].at[2]);
        std::vector<size_t> left = cluster.ships;
        std::vector<std::pair<size_t, gfx::Vec3>> slots; // ship, its place from the centre
        for (int r = 0; r < side && !left.empty(); ++r)
            for (int c = 0; c < side && !left.empty(); ++c) {
                const float x = x0 + float(c) * kSpacing;
                const float z = z0 + float(side - 1 - r) * kSpacing;
                auto nearest = std::min_element(left.begin(), left.end(), [&](size_t a, size_t b) {
                    return std::hypot(ships[a].at[0] - x, ships[a].at[2] - z) <
                           std::hypot(ships[b].at[0] - x, ships[b].at[2] - z);
                });
                slots.emplace_back(
                    *nearest, gfx::Vec3{float(c - side / 2) * kSpacing, 0, float(side - 1 - r - side / 2) * kSpacing});
                left.erase(nearest);
            }
        // The leader the slowest, the first of those as slow in the order
        // they were sent (0x480a00): for a computer's goal, the order its
        // walk took them.
        auto warp = [&](size_t i) { return i < warpSpeeds.size() ? warpSpeeds[i] : 0.0f; };
        size_t leader = cluster.ships.front();
        for (size_t i : cluster.ships)
            if (warp(i) < warp(leader))
                leader = i;
        const size_t lead = size_t(
            std::find_if(slots.begin(), slots.end(), [leader](const auto &slot) { return slot.first == leader; }) -
            slots.begin());
        const gfx::Vec3 spot{centre[0] + slots[lead].second[0], ships[leader].at[1], centre[2] + slots[lead].second[2]};
        // The planner's way over the terrain, to its slot or as near as it
        // can get; each leg of it round what stands in it.
        // With no way there, the cluster stops where it is, as each of the
        // program's ships does when its own plan fails (0x42c6dc).
        std::optional<size_t> link;
        const std::optional<std::vector<gfx::Vec3>> planned =
            Movement::plan(terrain, ships[leader].at, spot, links, &link);
        if (!planned) {
            for (const auto &[i, place] : slots) {
                ships[i].goal.reset();
                ships[i].route.clear();
            }
            continue;
        }
        const std::vector<gfx::Vec3> &way = *planned;
        const gfx::Vec3 goal = way.empty() ? spot : way.back();
        std::vector<gfx::Vec3> route;
        gfx::Vec3 leg = ships[leader].at;
        for (size_t k = 0; k < way.size(); ++k) {
            if (leader < units.size())
                for (const gfx::Vec3 &p : Movement::routeAround(leg, way[k], standing, ringHalfOf(units[leader])))
                    route.push_back(p);
            if (k + 1 < way.size())
                route.push_back(way[k]);
            leg = way[k];
        }
        // The others on the leader's way, off by their slots' places from
        // its, each at its own speed (0x427340).
        for (const auto &slot : slots)
            ++ships[slot.first].moves;
        for (const auto &[i, place] : slots) {
            const gfx::Vec3 off{place[0] - slots[lead].second[0], 0, place[2] - slots[lead].second[2]};
            ships[i].waiting = Movement::kSetOff;
            ships[i].most = formation && i == leader && leader < warpSpeeds.size() ? 0.9f * warpSpeeds[leader] : 0;
            ships[i].goal = gfx::Vec3{goal[0] + off[0], Movement::kPlane, goal[2] + off[2]};
            ships[i].leader.reset();
            ships[i].ledTo.reset();
            if (formation && i != leader) {
                ships[i].leader = leader;
                ships[i].ledTo = ships[i].goal;
                ships[i].ledAt = ships[leader].moves;
            }
            ships[i].route.clear();
            for (const gfx::Vec3 &p : route)
                ships[i].route.push_back({p[0] + off[0], p[1], p[2] + off[2]});
            // The way goes through a wormhole: the cluster on to its mouth,
            // to be sent in.
            if (link && through)
                through->emplace_back(i, *link);
        }
        const float step = float(side) * kSpacing;
        centre[0] += std::sin(angle) * step;
        centre[2] -= std::cos(angle) * step;
    }
}

std::vector<int> MissionView::boxed(const std::vector<MapScene::Unit> &units, const std::vector<bool> &moves,
                                    const gfx::Mat4 &viewProj, int slot, int x0, int y0, int x1, int y1) {
    std::vector<int> inside;
    bool anyMoves = false;
    for (size_t i = 0; i < units.size(); ++i) {
        if (slot >= 0 && units[i].slot != slot)
            continue;
        const auto at = MapScene::project(viewProj, units[i].middle());
        if (!at || (*at)[0] < std::min(x0, x1) || (*at)[0] > std::max(x0, x1) || (*at)[1] < std::min(y0, y1) ||
            (*at)[1] > std::max(y0, y1))
            continue;
        inside.push_back(int(i));
        anyMoves = anyMoves || (i < moves.size() && moves[i]);
    }
    // The starbase in a box with the construction ships was left out of
    // it; alone, a box selected it.
    if (anyMoves)
        std::erase_if(inside, [&moves](int i) { return size_t(i) >= moves.size() || !moves[size_t(i)]; });
    return inside;
}

Hud::Unit MissionView::ordersOf(const std::vector<Hud::Unit> &units) {
    if (units.size() == 1)
        return units.front();
    Hud::Unit orders;
    for (const Hud::Unit &u : units) {
        for (const Hud::Unit::Button &b : u.controls) {
            auto same = std::find_if(orders.controls.begin(), orders.controls.end(),
                                     [&b](const Hud::Unit::Button &o) { return o.slot == b.slot; });
            if (same == orders.controls.end())
                orders.controls.push_back(b);
            else
                same->enabled = same->enabled || b.enabled;
        }
        for (const std::string &s : u.specials)
            if (std::find(orders.specials.begin(), orders.specials.end(), s) == orders.specials.end())
                orders.specials.push_back(s);
    }
    // Two construction ships had their build button dark.
    for (Hud::Unit::Button &b : orders.controls)
        if (b.sprite == "b_build")
            b.enabled = false;
    std::sort(orders.controls.begin(), orders.controls.end(),
              [](const Hud::Unit::Button &a, const Hud::Unit::Button &b) { return a.slot < b.slot; });
    return orders;
}

MapScene::Camera MissionView::closeUpOf(const MapScene::Unit &unit) {
    // Fitted to the original's draws of a construction ship standing, its
    // hull in the panel within 0.7 units (docs: play.md): 41.8 from its
    // box's middle, 1.53 times its ring's half side, along (-0.38, 0.857,
    // -0.348) with it facing +z; a focal length of 80 pixels for the 80
    // high view.
    constexpr float kOut = 1.53f;
    constexpr gfx::Vec3 kFrom{-0.38f, 0.857f, -0.348f};
    const float s = std::sin(unit.heading);
    const float c = std::cos(unit.heading);
    const gfx::Vec3 from{kFrom[0] * c + kFrom[2] * s, kFrom[1], -kFrom[0] * s + kFrom[2] * c};
    const float length = std::sqrt(from[0] * from[0] + from[1] * from[1] + from[2] * from[2]);
    const gfx::Vec3 target = unit.middle();
    const float distance = kOut * ringHalfOf(unit);
    MapScene::Camera cam;
    for (size_t k = 0; k < 3; ++k) {
        cam.eye[k] = target[k] + from[k] / length * distance;
        cam.forward[k] = -from[k] / length;
    }
    // Up: square to forward, in the plane of forward and the world's up.
    const float fy = cam.forward[1];
    cam.up = {-fy * cam.forward[0], 1 - fy * fy, -fy * cam.forward[2]};
    const float upLength = std::sqrt(cam.up[0] * cam.up[0] + cam.up[1] * cam.up[1] + cam.up[2] * cam.up[2]);
    for (float &v : cam.up)
        v /= upLength;
    cam.fovY = 2 * std::atan(40.0f / 80.0f);
    return cam;
}

std::vector<std::string> MissionView::buildListOf(const std::string &odf, const Odf::Loader &loader) {
    std::vector<std::string> items;
    Odf unit;
    if (unit.load(odf + ".odf", loader))
        return items;
    for (int i = 0;; ++i) {
        const std::string item = unit.string("buildItem" + std::to_string(i));
        if (item.empty())
            break;
        Odf what;
        if (!what.load(item + ".odf", loader) && !text::equalsIgnoreCase(what.string("classLabel"), "upgrade"))
            items.push_back(item);
    }
    return items;
}

const std::vector<std::string> &MissionView::buildItemsOf(const std::string &odf) const {
    auto it = _buildLists.find(odf);
    if (it == _buildLists.end())
        it = _buildLists.emplace(odf, buildListOf(odf, odfLoader())).first;
    return it->second;
}

Hud::Unit MissionView::buildMenuOf(const std::vector<std::string> &items, const Odf::Loader &loader,
                                   const std::vector<std::string> &owned, const TechTree &tree) {
    if (!tree.empty()) {
        // As the map's tech tree has it: the original's dark items, the
        // starbase's freighter and the construction ship's last four, are
        // those whose needs the starting units don't meet.
        std::set<std::string> have;
        for (const std::string &o : owned)
            have.insert(text::toLower(o));
        // One the tree doesn't list gets no button at all (0x4594d5).
        Hud::Unit menu;
        for (size_t i = 0; i < items.size() && i < 11; ++i)
            if (tree.needsOf(text::toLower(items[i])))
                menu.controls.push_back(
                    {int(i) + 1, "b_" + text::toLower(items[i]), "bb_build", tree.allows(items[i], have)});
        menu.controls.push_back({12, "b_back", "bb_standard", true});
        return menu;
    }
    // What an item needs the player to have, by class. A freighter has
    // nothing to carry without a mining station: the original's was dark
    // with none, and the computer player builds one first (inferred). The
    // construction ship's last four were dark with the starting units;
    // what each needs is a guess.
    static const std::map<std::string, std::string> kNeeds = {
        {"fresear2", "research"}, {"fyard2", "shipyard"}, {"fturret2", "research"}, {"fsuperbl", "research"}};
    std::set<std::string> classes;
    for (const std::string &o : owned) {
        Odf unit;
        if (!unit.load(o + ".odf", loader))
            classes.insert(text::toLower(unit.string("classLabel")));
    }
    const bool mining = classes.count("mining") > 0;
    Hud::Unit menu;
    for (size_t i = 0; i < items.size() && i < 11; ++i) {
        Odf item;
        const bool freighter =
            !item.load(items[i] + ".odf", loader) && text::equalsIgnoreCase(item.string("classLabel"), "freighter");
        auto need = kNeeds.find(text::toLower(items[i]));
        const bool needs = need != kNeeds.end() && !classes.count(need->second);
        menu.controls.push_back(
            {int(i) + 1, "b_" + text::toLower(items[i]), "bb_build", (!freighter || mining) && !needs});
    }
    menu.controls.push_back({12, "b_back", "bb_standard", true});
    return menu;
}

MissionView::Order MissionView::orderOf(const std::string &item, const Odf::Loader &loader) {
    Order o;
    o.item = item;
    Odf odf;
    if (odf.load(item + ".odf", loader))
        return o;
    o.time = odf.number("buildTime");
    o.dilithium = int(odf.number("dilithiumCost"));
    o.crew = int(odf.number("crewCost"));
    o.officers = int(odf.number("officerCost"));
    return o;
}

bool MissionView::pay(Hud::Resources &resources, const Order &order) {
    if (resources.dilithium < order.dilithium || resources.crew < order.crew ||
        resources.officers + order.officers > resources.maxOfficers)
        return false;
    resources.dilithium -= order.dilithium;
    resources.crew -= order.crew;
    resources.officers += order.officers;
    return true;
}

gfx::Vec3 MissionView::launchPointOf(const gfx::Vec3 &builder) {
    // The original's construction ship, built at the starbase, flew out to
    // 131 to the -x and 110 to the -z of it, 15 above, and stopped there
    // (one build).
    return {builder[0] - 131, builder[1] + 15, builder[2] - 110};
}

gfx::Vec3 MissionView::standOffOf(const gfx::Vec3 &site, const gfx::Vec3 &from, float distance) {
    const float dx = from[0] - site[0];
    const float dz = from[2] - site[2];
    const float length = std::hypot(dx, dz);
    if (length < 1e-3f)
        return {site[0], from[1], site[2] + distance};
    return {site[0] + dx / length * distance, from[1], site[2] + dz / length * distance};
}

std::set<std::pair<int, int>> MissionView::takenCellsOf(const std::vector<Footprint> &footprints, float originX,
                                                        float originZ) {
    constexpr float kCell = 50; // STATION_PLACEMENT_GRID_SIZE
    // The starbase's box, 37.7 and 36.6 each way, and its 80 give the
    // original's yellow block, cells 11 to 15 by 7 to 12, to the cell.
    std::set<std::pair<int, int>> taken;
    for (const Footprint &f : footprints) {
        const int x0 = int(std::floor((f.x - f.halfX - f.buffer - originX) / kCell));
        const int x1 = int(std::floor((f.x + f.halfX + f.buffer - originX) / kCell));
        const int z0 = int(std::floor((f.z - f.halfZ - f.buffer - originZ) / kCell));
        const int z1 = int(std::floor((f.z + f.halfZ + f.buffer - originZ) / kCell));
        for (int x = x0; x <= x1; ++x)
            for (int z = z0; z <= z1; ++z)
                taken.insert({x, z});
    }
    return taken;
}

std::vector<std::pair<int, int>> MissionView::siteCellsOf(const gfx::Vec3 &site, const Footprint &station) {
    constexpr float kCell = 50;
    const float across = 2 * (std::max(station.halfX, station.halfZ) + station.buffer) / kCell;
    const int reach = std::max(0, (int(std::lround(across)) - 1) / 2);
    const int cx = int(std::floor(site[0] / kCell));
    const int cz = int(std::floor(site[2] / kCell));
    std::vector<std::pair<int, int>> cells;
    for (int x = cx - reach; x <= cx + reach; ++x)
        for (int z = cz - reach; z <= cz + reach; ++z)
            cells.emplace_back(x, z);
    return cells;
}

std::optional<MissionView::Footprint> MissionView::footprintOf(const std::string &odf, const gfx::Vec3 &at,
                                                               float fallback) {
    const auto box = _scene.boxOf(odf);
    if (!box)
        return std::nullopt;
    Odf def;
    const float buffer =
        def.load(odf + ".odf", odfLoader()) ? fallback : float(def.number("footprintBuffer", fallback));
    Footprint f;
    f.x = at[0] + (box->first[0] + box->second[0]) / 2;
    f.z = at[2] + (box->first[2] + box->second[2]) / 2;
    f.halfX = (box->second[0] - box->first[0]) / 2;
    f.halfZ = (box->second[2] - box->first[2]) / 2;
    f.buffer = buffer;
    return f;
}

const std::set<std::pair<int, int>> &MissionView::takenCells() const {
    if (_takenFor != _footprints) {
        _taken = takenCellsOf(_footprints, _scene.map().area[0], _scene.map().area[4]);
        _takenFor = _footprints;
    }
    return _taken;
}

bool MissionView::placeable(const gfx::Vec3 &site, const Footprint &station, int slot) const {
    // Every cell its box widened by its buffer covers, from the least
    // edge's to the greatest's, free (0x445b50).
    const BznMap &grid = _scene.map();
    const auto &taken = takenCells();
    Footprint here = station;
    here.x += site[0];
    here.z += site[2];
    for (const auto &c : takenCellsOf({here}, grid.area[0], grid.area[4]))
        if (taken.count(c))
            return false;
    // Not within 100 of the map's edge, its box widened by its buffer; no
    // unit's middle within its box widened by that unit's radius; no other
    // side's station, not an ally's, within 450 of its edge (0x45dd60).
    const float x = site[0] + station.x;
    const float z = site[2] + station.z;
    const BznMap &map = _scene.map();
    constexpr float kEdge = 100;
    if (x - station.halfX - station.buffer < map.area[0] + kEdge ||
        x + station.halfX + station.buffer > map.area[1] - kEdge ||
        z - station.halfZ - station.buffer < map.area[4] + kEdge ||
        z + station.halfZ + station.buffer > map.area[5] - kEdge)
        return false;
    const float radius = std::hypot(station.halfX, station.halfZ);
    const std::vector<MapScene::Unit> &units = _scene.units();
    for (size_t i = 0; i < units.size() && i < _dead.size(); ++i) {
        if (_dead[i] || _classes[i] == "wormhole_obj")
            continue;
        const gfx::Vec3 c = units[i].middle();
        const float r = units[i].radius();
        if (std::abs(c[0] - x) < station.halfX + r && std::abs(c[2] - z) < station.halfZ + r)
            return false;
        // A sensor array doesn't count (its flag 0x100).
        constexpr float kForeign = 450;
        if (slot >= 0 && i < _moves.size() && !_moves[i] && units[i].slot != slot && !allied(slot, units[i].slot) &&
            _classes[i] != "sensor" && std::hypot(c[0] - x, c[2] - z) - r - radius < kForeign)
            return false;
    }
    // Nor any of the map's objects inside its box widened by their size (0x445cd9).
    for (const auto &[bx, bz, r] : _siteBlockers)
        if (std::abs(bx - x) < station.halfX + r && std::abs(bz - z) < station.halfZ + r)
            return false;
    return true;
}

float MissionView::standOffDistanceOf(const Footprint &station, float builder) {
    // Its radius, the station's box's half diagonal, and 10 (0x429b73).
    return builder + std::hypot(station.halfX, station.halfZ) + 10;
}

std::optional<size_t> MissionView::dockingAt(size_t unit) const {
    // Sliding out it's still in its station's undocking queue (0x54d530),
    // not pushed off it: Assimilation's Klingon freighter held its 40.3
    // all the way out in the program *(confirmed)*, where Reluva's, pushed
    // up from its dock in the station's middle, went from 53 to 134.
    const bool sliding = unit < _ships.size() && _ships[unit].undocking;
    for (const Freighter &f : _freighters)
        if (f.unit == unit &&
            ((f.state == Freighter::State::kToStation && f.lined) || f.state == Freighter::State::kUnloading ||
             (f.state == Freighter::State::kToMoon && sliding)))
            return f.station;
    return std::nullopt;
}

std::pair<gfx::Vec3, gfx::Vec3> MissionView::dockOf(size_t station) {
    auto known = _docks.find(station);
    if (known != _docks.end())
        return known->second;
    // Its dockingHardpoint node ("dock" without); the line-up point
    // dockingBuffer (70) back along the node's z axis (0x4532a9, 0x45778b),
    // and the point a freighter comes back to 40 further (0x54ce20); without
    // the node, its middle.
    gfx::Vec3 dock = _ships[station].at;
    gfx::Vec3 approach = dock;
    Odf def;
    const bool read = !def.load(_scene.units()[station].odf + ".odf", odfLoader());
    const std::string node = read && !def.string("dockingHardpoint").empty() ? def.string("dockingHardpoint") : "dock";
    const float buffer = read ? float(def.number("dockingBuffer", 70)) : 70;
    if (auto m = _scene.nodeMatrixAt(station, node)) {
        const gfx::Vec3 axis{(*m)[8], (*m)[9], (*m)[10]};
        const float length = std::hypot(axis[0], axis[2]);
        dock = {(*m)[12], dock[1], (*m)[14]};
        approach = dock;
        if (length > 1e-6f)
            approach = {dock[0] - axis[0] / length * (buffer + 40), dock[1],
                        dock[2] - axis[2] / length * (buffer + 40)};
    }
    return _docks[station] = {dock, approach};
}

void MissionView::work(Freighter &freighter, Movement::Ship &ship, const gfx::Vec3 &moon, const gfx::Vec3 &station,
                       const gfx::Vec3 &dock, const gfx::Vec3 &approach, int &dilithium, double seconds, bool moonTaken,
                       bool dockTaken, float impulse, float clear, float spheres) {
    // Where it mines from, √(120² − 60²) − 10 from the moon, its beam's
    // reach and the moon below the plane (0x455630);
    // minebm's damage and the shot delay; freight.odf's maxScrap;
    // fmining.odf's dilithiumTransferRate.
    constexpr float kReach = 94;
    constexpr float kRange = 120; // gminebm.odf's
    constexpr float kFirstShot = 1.1f * kRange;
    constexpr float kShot = 15;
    constexpr double kShotDelay = 1.5;
    constexpr float kHold = 150;
    constexpr float kTransfer = 15;
    constexpr int kMaxDilithium = 999999; // RTS_CFG.h's cfgMaxDilithium
    using State = Freighter::State;
    switch (freighter.state) {
    case State::kToMoon:
        if (ship.undocking) {
            // Empty, it's slid on out of its dock along the dock line,
            // away from the point it comes in by, at cnstphys.odf's
            // dockingSpeedFactor (2.5) times its impulse, every
            // freighter's 50, until it's `clear` out (0x54d6a3, 0x462420);
            // then it's put 87.5 from the dock, facing out, to fly from
            // there: read each 0.1 seconds in the program's memory, in A
            // Line in the Sand still on its dock order, and in
            // Assimilation sliding 78.2 out in 1.6 seconds *(confirmed)*.
            constexpr float kDockingSpeed = 2.5f;
            const float slide = kDockingSpeed * impulse;
            const double sliding = clear / std::max(1.0f, slide);
            constexpr float kOut = 87.5f;
            const float ax = dock[0] - approach[0];
            const float az = dock[2] - approach[2];
            const float length = std::max(1e-3f, std::hypot(ax, az));
            freighter.timer += seconds;
            const float out = freighter.timer >= sliding ? kOut : slide * float(freighter.timer);
            ship.at = gfx::Vec3{dock[0] + ax / length * out, ship.at[1], dock[2] + az / length * out};
            ship.heading = std::atan2(ax, az);
            if (freighter.timer >= sliding) {
                ship.undocking = false;
                freighter.timer = 0;
            }
            break;
        }
        // Within its beam's range less 15 of the moon, between their
        // spheres, in three dimensions, its order turns to lapping the
        // moon, its throttle impulse's, and drag alone slows it from there
        // (0x429fb3, 0x42a0c7, 0x42c2e0): Assimilation's Klingon freighter,
        // its sticks watched each frame, turned to lapping 187.2 from the
        // moon's middle, and slowed from 50 to 21 in 1.3 seconds
        // *(confirmed)*.
        if (ship.goal && freighter.timer < 0) {
            const float gap = std::hypot(ship.at[0] - moon[0], ship.at[1] - moon[1], ship.at[2] - moon[2]) - spheres;
            ship.most = gap <= kRange - 15 ? impulse : 0;
        }
        // Within 132 of the moon's middle on the way, in three dimensions,
        // it mines from there: Assimilation's Klingon freighter had each
        // round's first load 131 to 133 from it, 108 to 114 across the
        // plane and 0.5 to 1.5 seconds after it was within 120 of it
        // there *(confirmed)*; 132 is its beam's 120 and a tenth
        // *(inferred)*.
        if (ship.goal && freighter.timer < 0 && !moonTaken &&
            std::hypot(ship.at[0] - moon[0], ship.at[1] - moon[1], ship.at[2] - moon[2]) <= kFirstShot) {
            freighter.state = State::kMining;
            freighter.timer = 0;
            freighter.cargo = std::min(kHold, freighter.cargo + kShot);
            ship.route.clear();
            break;
        }
        if (!ship.goal) {
            // The original's passed the moon's side and mined out of view
            // beyond it: at its side, square to the way from the station,
            // which gives its rounds' 44 seconds (inferred).
            const float dx = moon[0] - station[0];
            const float dz = moon[2] - station[2];
            const float length = std::max(1e-3f, std::hypot(dx, dz));
            // One at a moon: another waits 30 further out (the moon's +0x494).
            const float reach = moonTaken ? kReach + 30 : kReach;
            // At the moon's height: the program's move is to the moon itself,
            // and its Klingon freighter in Assimilation dived from 38 to 8
            // on its way and mined at 10 *(confirmed)*, its moves' ends at
            // the moon's or the dock's height, not its own (0x455630).
            const gfx::Vec3 spot{moon[0] - dz / length * reach, moon[1], moon[2] + dx / length * reach};
            // Sent once: stopped short, where the way ends (its spot in
            // cells it can't enter, as by Dark Omens' moon), it mines from
            // there. The timer, below 0, marks it sent until it mines.
            if (std::hypot(spot[0] - ship.at[0], spot[2] - ship.at[2]) > 20 && freighter.timer >= 0) {
                ship.goal = spot;
                freighter.timer = -1;
                // Round the moon, not through it.
                ship.route = Movement::routeAround(ship.at, spot, {{moon, kReach / 2}}, 0);
                for (gfx::Vec3 &point : ship.route)
                    point[1] = spot[1];
            } else if (!moonTaken) {
                // Its first shot as it gets there.
                freighter.state = State::kMining;
                freighter.timer = 0;
                freighter.cargo = std::min(kHold, freighter.cargo + kShot);
            }
        }
        break;
    case State::kMining: {
        // It laps the moon at impulse as it mines, the way round its heading
        // is nearer: the original's came round 70 degrees each 5.6 seconds,
        // 85 to 87 out, and left along its lap *(confirmed)*. Reluva steers
        // it for a point an eighth of the way on, as far out as keeps it on
        // that circle *(inferred)*.
        constexpr float kLap = 86;
        constexpr float kAhead = std::numbers::pi_v<float> / 4;
        const float angle = std::atan2(ship.at[2] - moon[2], ship.at[0] - moon[0]);
        const float along = -std::sin(angle) * std::sin(ship.heading) + std::cos(angle) * std::cos(ship.heading);
        const float ahead = angle + (along >= 0 ? kAhead : -kAhead);
        const float out = kLap / std::cos(kAhead);
        ship.goal = gfx::Vec3{moon[0] + out * std::cos(ahead), ship.at[1], moon[2] + out * std::sin(ahead)};
        ship.route.clear();
        ship.most = impulse;
        const int before = int(freighter.timer / kShotDelay);
        freighter.timer += seconds;
        const int shots = int(freighter.timer / kShotDelay) - before;
        freighter.cargo = std::min(kHold, freighter.cargo + kShot * float(shots));
        if (freighter.cargo >= kHold) {
            freighter.state = State::kToStation;
            freighter.timer = 0;
            freighter.lined = false;
            freighter.inbound = false;
            ship.most = 0;
            // Back up to its dock's height: the program's climbed from 10
            // to 38 on its way *(confirmed)*.
            ship.goal = gfx::Vec3{approach[0], dock[1], approach[2]};
            ship.route = Movement::routeAround(ship.at, *ship.goal, {{moon, kReach / 2}}, 0);
            for (gfx::Vec3 &point : ship.route)
                point[1] = dock[1];
        }
        break;
    }
    case State::kToStation:
        // Round its station to the point it comes back to, then, within
        // cnstphys.odf's tooCloseToTurn (50, every freighter's) and 20 of
        // it, in to the dock, one docked at a time: the others wait there
        // (0x428ff3). The way in is two moves, to the line-up point
        // dockingBuffer (70, every station's) back from the dock, then to
        // the dock (0x45778b, 0x4578bb): Assimilation's Klingon freighter
        // all but stopped at its line-up point each round, and was docked
        // 21 seconds after it left its moon, not 18 *(confirmed)*.
        // Within 400 of where it's sent, the move leaves its way and steers
        // straight there (0x427750): the Klingon freighter turned for its
        // line-up point 399 out, past its station *(confirmed)*.
        if (ship.goal && !ship.route.empty() &&
            std::hypot((*ship.goal)[0] - ship.at[0], (*ship.goal)[1] - ship.at[1], (*ship.goal)[2] - ship.at[2]) <= 400)
            ship.route.clear();
        if (!freighter.lined) {
            if ((!ship.goal || std::hypot(ship.at[0] - approach[0], ship.at[2] - approach[2]) <= 70) && !dockTaken) {
                constexpr float kLineUp = 70.0f / 110.0f;
                freighter.lined = true;
                ship.goal = gfx::Vec3{dock[0] + (approach[0] - dock[0]) * kLineUp, dock[1],
                                      dock[2] + (approach[2] - dock[2]) * kLineUp};
                ship.route.clear();
            }
        } else if (!freighter.inbound) {
            if (!ship.goal) {
                freighter.inbound = true;
                ship.goal = gfx::Vec3{dock[0], dock[1], dock[2]};
            }
        } else if (!ship.goal) {
            freighter.state = State::kUnloading;
            freighter.docked = true;
        } else if (std::hypot(ship.at[0] - dock[0], ship.at[2] - dock[2]) < 100 && (freighter.timer += seconds) > 5) {
            // Kept from the middle by its station's own cells (a Klingon
            // station's), it circles it at 80 for good, as Sto'Vo'Kor's did:
            // five seconds that near, against the two a way in takes, and
            // it's docked *(inferred)*.
            ship.goal.reset();
        }
        break;
    case State::kUnloading: {
        const float out = std::min(freighter.cargo, float(kTransfer * seconds));
        freighter.cargo -= out;
        freighter.carry += out;
        const double whole = std::floor(freighter.carry);
        freighter.carry -= whole;
        dilithium = int(std::min<double>(kMaxDilithium, dilithium + whole));
        if (freighter.cargo <= 0) {
            // What's left of the sum's fractions: the load comes to its 150.
            dilithium = int(std::min<double>(kMaxDilithium, dilithium + std::lround(freighter.carry)));
            freighter.carry = 0;
            freighter.cargo = 0;
            freighter.state = State::kToMoon;
            freighter.timer = 0;
            ship.goal.reset();
            ship.route.clear();
            ship.undocking = true;
        }
        break;
    }
    case State::kIdle:
        break;
    }
}

void MissionView::stopWorking(const std::vector<int> &units) {
    // Call to Power's Ferengi count the dilithium aboard freighters brought
    // to them (Romulan4R.drl, 0x1000ad9a), so one sent off keeps its load
    // and doesn't unload where it stops *(inferred)*.
    for (Freighter &f : _freighters)
        if (std::find(units.begin(), units.end(), int(f.unit)) != units.end()) {
            f.state = Freighter::State::kIdle;
            f.timer = 0;
            if (f.unit < _ships.size()) {
                _ships[f.unit].undocking = false;
                _ships[f.unit].most = 0;
            }
        }
}

int MissionView::grownCrew(int crew, double &carry, double perSecond, double seconds, int most) {
    carry += perSecond * seconds;
    const double whole = std::floor(carry);
    carry -= whole;
    // The less of the two, even from more than the most (0x45c90b).
    return int(std::min<double>(most, crew + whole));
}

double MissionView::starbaseCrewRate(size_t unit) {
    const std::string &odf = _scene.units()[unit].odf;
    auto known = _raceCrew.find(odf);
    if (known == _raceCrew.end()) {
        // Its race's (fed.odf...), as the unit's race record holds them.
        double rate = 3.5;
        double planetFactor = 1.25;
        Odf def;
        Odf race;
        if (!def.load(odf + ".odf", odfLoader())) {
            const std::string raceFile = Combat::raceFileOf(def.string("race"));
            if (!raceFile.empty() && !race.load(raceFile + ".odf", odfLoader())) {
                rate = race.number("crewAccumulationRate", rate);
                planetFactor = race.number("planetCrewAccumulationModifier", planetFactor);
            }
        }
        known = _raceCrew.emplace(odf, std::pair{rate, planetFactor}).first;
    }
    // The planet whose edge is nearest in the ground plane, if within 300
    // (0x44fdc0, from 0x45c3dd), scales it by its crewModifier (0x45c8c0).
    const gfx::Vec3 &at = _scene.units()[unit].at;
    const Planet *near = nullptr;
    float best = 300;
    for (const Planet &p : _planets) {
        const float gap = std::hypot(at[0] - p.x, at[2] - p.z) - p.radius;
        if (gap <= best)
            best = gap, near = &p;
    }
    return known->second.first * (near ? known->second.second * near->crewModifier : 1.0);
}

void MissionView::pressControl(int slot) {
    if (slot == 0 || _selection.empty())
        return;
    if (_ordering) {
        // The alert levels and Search and Destroy, for every ship chosen;
        // decommission, for one; the panel left open as the original's was,
        // or back. Patrol, explore and guard aren't made yet.
        if (slot >= 1 && slot <= 3) {
            for (int i : _selection)
                setAlert(size_t(i), slot == 1 ? kGreenAlert : slot == 2 ? kYellowAlert : kRedAlert);
            voice(_selection, slot == 1 ? kVoiceGreenAlert : slot == 2 ? kVoiceYellowAlert : kVoiceRedAlert);
        }
        if (slot == 6) {
            std::vector<int> sent;
            for (int i : obeying(_selection))
                if (size_t(i) < _moves.size() && _moves[size_t(i)] && !_weapons[size_t(i)].empty()) {
                    searchAndDestroy(size_t(i));
                    sent.push_back(i);
                }
            voice(sent, kVoiceAcknowledge);
        }
        if (slot == 10 && _selection.size() == 1)
            decommission(size_t(_selection.front()));
        if (slot == 12)
            _ordering = false;
        return;
    }
    if (!_building) {
        for (const Hud::Unit::Button &b : _orders.controls)
            if (b.slot == slot && b.sprite == "b_order" && b.enabled) {
                _ordering = true;
                return;
            }
        if (_selection.size() != 1)
            return;
        // Repair and Recrew: to the nearest shipyard or starbase.
        const size_t one = size_t(_selection.front());
        for (const Hud::Unit::Button &b : _orders.controls)
            if (b.slot == slot && b.sprite == "b_repair" && one < _vitals.size() &&
                (_vitals[one].shields < _vitals[one].maxShields || _vitals[one].crew < _vitals[one].maxCrew ||
                 _vitals[one].damaged()))
                if (auto station = repairStationFor(one)) {
                    _repairingAt[one] = *station;
                    _ships[one].goal = _scene.units()[*station].at;
                    _targets[one] = -1;
                    voice(_selection, kVoiceRepair);
                }
        // Recrew: a station's crew from the pool.
        for (const Hud::Unit::Button &b : _orders.controls)
            if (b.slot == slot && b.sprite == "b_recrew" && b.enabled)
                _recrewing.insert(one);
        // The attack button: the next click on a unit is the target.
        for (const Hud::Unit::Button &b : _orders.controls)
            if (b.slot == slot && b.sprite == "b_attack" && b.enabled)
                _targeting = true;
        // The build button opens the unit's menu.
        for (const Hud::Unit::Button &b : _orders.controls)
            if (b.slot == slot && b.sprite == "b_build" && b.enabled) {
                _buildItems = buildListOf(_scene.units()[size_t(_selection.front())].odf, odfLoader());
                _buildMenu = buildMenuOf(_buildItems, odfLoader(), ownedOdfs(), _techTree);
                // A pod researched goes dark, as the original's Antimatter
                // Mines did once built.
                for (Hud::Unit::Button &b : _buildMenu.controls)
                    if (b.slot >= 1 && size_t(b.slot) <= _buildItems.size()) {
                        Odf item;
                        if (!item.load(_buildItems[size_t(b.slot) - 1] + ".odf", odfLoader()) &&
                            text::equalsIgnoreCase(item.string("classLabel"), "pod") &&
                            _researched[_slot].count(Combat::researchKeyOf(item.string("tooltip"))))
                            b.enabled = false;
                        // Without a tech tree, one for a ship whose yard
                        // can't be built yet *(inferred)*: the original's
                        // Corbomite Reflector, for the Sovereign of the
                        // Advanced Starship Yard, was dark with no shipyard
                        // (tech1.tt has it need that yard).
                        if (b.enabled && _techTree.empty() &&
                            text::equalsIgnoreCase(item.string("classLabel"), "pod") &&
                            !yardReady(item.string("tooltip")))
                            b.enabled = false;
                    }
                _building = true;
            }
        return;
    }
    if (_selection.size() != 1)
        return;
    const size_t builder = size_t(_selection.front());
    const auto site =
        std::find_if(_sites.begin(), _sites.end(), [builder](const Site &x) { return x.builder == builder; });
    if (slot == 12) {
        _building = false;
    } else if (site != _sites.end()) {
        // Busy building a station: cancel gives it up, paid back if it was
        // paid for *(guessed)*.
        if (slot == 11) {
            if (site->started && _resources) {
                _tallies[_slot].spent -= site->order.dilithium;
                _resources->dilithium += site->order.dilithium;
                _resources->crew += site->order.crew;
                _resources->officers -= site->order.officers;
            }
            _sites.erase(site);
        }
    } else if (slot == 11 && !_queues[builder].empty()) {
        // Cancelled, the one being built goes, paid back whole however far
        // it got; the next starts (0x458e20).
        const Order o = _queues[builder].front();
        _queues[builder].erase(_queues[builder].begin());
        announce("ConstructionCancelled", builder);
        if (_resources && o.paid) {
            _tallies[_slot].spent -= o.dilithium;
            _resources->dilithium += o.dilithium;
            _resources->crew += o.crew;
            _resources->officers -= o.officers;
        }
    } else if (slot >= 1 && size_t(slot) <= _buildItems.size()) {
        for (const Hud::Unit::Button &b : _buildMenu.controls)
            if (b.slot == slot && b.enabled && builder < _moves.size() && _moves[builder]) {
                // A ship builds a station where it's placed, and pays as it
                // starts.
                _placing = _buildItems[size_t(slot) - 1];
                _placingFootprint = footprintOf(*_placing, {}, 0).value_or(Footprint{});
            } else if (b.slot == slot && b.enabled && _resources && _queues[builder].size() < kMostQueued) {
                // Queued unpaid: paid as it starts.
                _queues[builder].push_back(orderOf(_buildItems[size_t(slot) - 1], odfLoader()));
            }
    }
}

void MissionView::place(int x, int y) {
    if (!_placing || _selection.size() != 1)
        return;
    const size_t builder = size_t(_selection.front());
    if (builder >= _ships.size())
        return;
    const auto at = MapScene::pointOn(camera(), _ships[builder].at[1], x, y);
    if (!at)
        return;
    if (!placeable(*at, _placingFootprint, _slot)) {
        announce("CantBuildThere", builder);
        return;
    }
    startSite(builder, *at, *_placing, _placingFootprint);
    _placing.reset();
    // Told to build, it acknowledges (order 0x1c).
    voice({int(builder)}, kVoiceAcknowledge);
}

Hud::Resources *MissionView::bankOf(int slot) {
    if (slot == _slot)
        return _resources ? &*_resources : nullptr;
    for (Computer &c : _computers)
        if (c.slot == slot)
            return &c.bank;
    return nullptr;
}

void MissionView::startSite(size_t builder, const gfx::Vec3 &at, const std::string &item, const Footprint &station) {
    Site site;
    site.builder = builder;
    site.at = at;
    site.order = orderOf(item, odfLoader());
    site.footprint = station;
    _sites.push_back(site);
    _ships[builder].goal =
        standOffOf(at, _ships[builder].at, standOffDistanceOf(station, _scene.units()[builder].radius()));
    _ships[builder].route.clear();
    _ships[builder].waiting = Movement::kSetOff;
}

std::optional<gfx::Vec3> MissionView::siteFor(Computer &c, const ComputerPlayer::Element &e, const Footprint &station) {
    const std::vector<MapScene::Unit> &units = _scene.units();
    if (c.bases.empty()) {
        // Its first base: its starbase's spot, else its first unit's (0x4180f0).
        std::optional<gfx::Vec3> home;
        for (size_t i = 0; i < units.size() && !home; ++i)
            if (units[i].slot == c.slot && !_dead[i] && _classes[i] == "starbase")
                home = units[i].at;
        for (size_t i = 0; i < units.size() && !home; ++i)
            if (units[i].slot == c.slot && !_dead[i])
                home = units[i].at;
        if (!home)
            return std::nullopt;
        c.bases.push_back(*home);
    }
    Odf def;
    const bool mining =
        !def.load(e.type + ".odf", odfLoader()) && text::equalsIgnoreCase(def.string("classLabel"), "mining");
    size_t base = c.lastBase;
    if (e.base >= 0 && size_t(e.base) < c.bases.size()) {
        base = size_t(e.base);
    } else if (mining) {
        // A base past those it has, for a mining station: the moon nearest its
        // first base that isn't one of its bases yet (0x418580).
        std::optional<size_t> best;
        float bestDistance = 0;
        for (size_t m = 0; m < _moons.size(); ++m) {
            if (std::find(c.baseMoons.begin(), c.baseMoons.end(), m) != c.baseMoons.end())
                continue;
            const float d = std::hypot(_moons[m][0] - c.bases[0][0], _moons[m][2] - c.bases[0][2]);
            if (!best || d < bestDistance)
                best = m, bestDistance = d;
        }
        if (best) {
            c.bases.push_back({_moons[*best][0], c.bases[0][1], _moons[*best][2]});
            c.baseMoons.push_back(*best);
            base = c.bases.size() - 1;
        }
    }
    // Round its base, then each of the others in turn, till a spot fits;
    // within 100 of the map's edges, and not one taken in its last 20 looks.
    const BznMap &map = _scene.map();
    std::optional<gfx::Vec3> found;
    for (size_t k = 0; k < c.bases.size() && !found; ++k) {
        const size_t b = (base + k) % c.bases.size();
        const gfx::Vec3 middle = c.bases[b];
        int tried = -1;
        int taken = 0;
        const auto spot = ComputerPlayer::siteNear([&](float dx, float dz) {
            ++tried;
            if (auto off = c.offLimits.find({b, tried}); off != c.offLimits.end() && off->second > 0)
                return false;
            const float x = middle[0] + dx;
            const float z = middle[2] + dz;
            if (x <= map.area[0] + 100 || x >= map.area[1] - 100 || z <= map.area[4] + 100 || z >= map.area[5] - 100)
                return false;
            taken = tried;
            return placeable({x, middle[1], z}, station, c.slot);
        });
        if (spot) {
            c.lastBase = b;
            found = gfx::Vec3{middle[0] + spot->first, middle[1], middle[2] + spot->second};
            c.offLimits[{b, taken}] = 21; // less the one below: 20 more looks
        }
    }
    for (auto &[spot, looks] : c.offLimits)
        looks = std::max(looks - 1, 0);
    return found;
}

void MissionView::explore(Computer &c) {
    // Seen: the cells its units' middles have stood in, not what they've
    // scanned (0x420d90).
    const std::vector<MapScene::Unit> &units = _scene.units();
    const BznMap &map = _scene.map();
    const int across = std::max(1, int(std::ceil((map.area[1] - map.area[0]) / Strategy::kCell)));
    const int down = std::max(1, int(std::ceil((map.area[5] - map.area[4]) / Strategy::kCell)));
    if (c.explored.size() != size_t(across * down))
        c.explored.assign(size_t(across * down), false);
    for (size_t i = 0; i < units.size() && i < _dead.size(); ++i)
        if (units[i].slot == c.slot && !_dead[i])
            c.explored[cellAt(map, across, down, units[i].middle())] = true;
}

void MissionView::plan(Computer &c) {
    const std::vector<MapScene::Unit> &units = _scene.units();
    const BznMap &map = _scene.map();
    const int across = std::max(1, int(std::ceil((map.area[1] - map.area[0]) / Strategy::kCell)));
    const int down = std::max(1, int(std::ceil((map.area[5] - map.area[4]) / Strategy::kCell)));
    explore(c);
    auto cellOf = [&](const gfx::Vec3 &at) { return cellAt(map, across, down, at); };
    std::vector<Strategy::Cell> cells(size_t(across * down));
    for (size_t k = 0; k < cells.size(); ++k)
        cells[k].explored = c.explored[k];
    _seenSteps = Strategy::stepsFrom(c.explored, across, down);
    for (size_t m = 0; m < _moons.size(); ++m)
        if (m >= _moonsLeft.size() || _moonsLeft[m] > 0)
            ++cells[cellOf(_moons[m])].moons;
    std::vector<Strategy::Escorted> escorted;
    // Whether one of its units has `j` within its sensors' reach.
    auto sees = [&](size_t j) {
        for (size_t m = 0; m < units.size() && m < _dead.size(); ++m)
            if (units[m].slot == c.slot && !_dead[m] &&
                distanceOf(units[m].middle(), units[j].middle()) <= (m < _scans.size() ? _scans[m] : 500))
                return true;
        return false;
    };
    c.hottest = 0;
    for (size_t i = 0; i < units.size(); ++i) {
        if (_dead[i] || _classes[i] == "wormhole_obj")
            continue;
        // By its model's middle, the program's place for a unit (+0x12c):
        // Call to Power's starbase, put at x 4808, counts from 4799.3.
        const size_t k = cellOf(units[i].middle());
        Strategy::Cell &cell = cells[k];
        const bool station = !_moves[i];
        const double strength = double(_vitals[i].maxShields) * (i < _attackPowers.size() ? _attackPowers[i] : 0.5f);
        if (units[i].slot == c.slot) {
            cell.ourStations += station;
            // Its freighters and construction ships are escorted, from
            // where they were when they came (0x419d10).
            if (_classes[i] == "constructionrig" || _classes[i] == "freighter") {
                auto from =
                    c.escortFrom.try_emplace(i, units[i].middle()[0] - map.area[0], units[i].middle()[2] - map.area[4]);
                escorted.push_back(
                    {i, int(k) % across, int(k) / across, from.first->second.first, from.first->second.second});
            }
        } else if (!allied(c.slot, units[i].slot)) {
            // Every other's unit, neutrals' too, seen or not (0x420920).
            cell.enemyStations += station;
            cell.enemyShips += !station;
            cell.threat += strength;
            cell.value += i < _intrinsicValues.size() ? _intrinsicValues[i] : 0;
            // The hottest cell's running sum as each enemy it sees is added,
            // and that enemy's place (0x420920).
            if (cell.threat > c.hottest && sees(i)) {
                c.hottest = cell.threat;
                c.hottestAt = units[i].at;
            }
        }
    }
    c.stationsMost = -1;
    for (const Strategy::Cell &cell : cells)
        if (cell.explored)
            c.stationsMost = std::max(c.stationsMost, cell.enemyStations);
    std::erase_if(c.escortFrom, [this](const auto &e) { return _dead[e.first]; });
    _enemyStations.assign(cells.size(), 0);
    for (size_t k = 0; k < cells.size(); ++k)
        _enemyStations[k] = cells[k].enemyStations;
    const std::vector<Strategy::Goal> goals =
        Strategy::capped(Strategy::goalsOf(cells, across, down, c.personality, escorted), c.personality);
    std::erase_if(_launching, [this](const auto &l) { return _dead[l.first] || !leaving(l.first); });
    std::erase_if(_launchOut, [this](const auto &l) { return !_launching.count(l.first); });
    // A goal of the last plan done on the map just made gives the ships its
    // last walk sent a squad of their own, which pairs with every goal
    // (0x414090, 0x414ac0): an attack with no enemy ship left in its cell
    // (0x40eba0), so Assimilation's second Romulan wave, let go by the far
    // mouth, goes on to the Borg fleet; an explore goal whose cell isn't a
    // step from those seen now (0x40f590), so Call to Power's battleship,
    // sent at (5000, 1800) as it passed, raids the mining station.
    for (size_t g = 0; g < c.scheduler.goals.size(); ++g) {
        const Strategy::Goal &goal = c.scheduler.goals[g];
        const size_t cell = size_t(goal.z * across + goal.x);
        if (cell >= cells.size())
            continue;
        if ((goal.kind == Strategy::Kind::kAttack && cells[cell].enemyShips <= 0) ||
            (goal.kind == Strategy::Kind::kExplore && _seenSteps[cell] != 1))
            Strategy::finished(c.scheduler, g);
    }
    Strategy::plan(c.scheduler, goals, shipsOf(c), c.personality);
}

bool MissionView::leaving(size_t unit) const {
    auto l = _launching.find(unit);
    return l != _launching.end() && _ships[unit].goal && *_ships[unit].goal == l->second;
}

bool MissionView::held(size_t unit) const {
    auto out = _launchOut.find(unit);
    if (!leaving(unit) || out == _launchOut.end())
        return false;
    const Movement::Ship &ship = _ships[unit];
    return (out->second[0] - ship.at[0]) * std::sin(ship.heading) +
               (out->second[2] - ship.at[2]) * std::cos(ship.heading) >
           0;
}

std::vector<Strategy::Ship> MissionView::shipsOf(const Computer &c) const {
    // Every craft of its own but freighters, construction ships, and those
    // exploring; armed or not. One a script has taken (SetSpecialForcesFlag)
    // is in a squad but not sent (0x419d10, 0x4109f0), and so, by Reluva's
    // choice, is one on a script's order other than the computer's own
    // (AI_Attack); so is one its yard still pushes out (0x54b630 sets the
    // unit's 0x67c, which 0x4109f0 refuses), till the yard's order to its
    // point clears it (0x4255a0): a squad formed then is paired with no
    // goal. In Call to Power the program's third destroyer was sent
    // exploring on its way to that point. Joining a wormhole's queue sets
    // 0x67c too (0x54cba0), and it holds till the ship is out.
    const std::vector<MapScene::Unit> &units = _scene.units();
    const BznMap &map = _scene.map();
    std::vector<Strategy::Ship> ships;
    for (size_t i = 0; i < units.size() && i < _moves.size(); ++i) {
        if (_dead[i] || units[i].slot != c.slot || !_moves[i] || _classes[i] == "constructionrig" ||
            _classes[i] == "freighter" || c.explorers.count(i))
            continue;
        auto order = _scriptOrders.find(i);
        const bool refused = _scripted.count(i) || (order != _scriptOrders.end() && !order->second.byComputer) ||
                             held(i) || inWormholeQueue(i);
        const double strength = double(_vitals[i].maxShields) * (i < _attackPowers.size() ? _attackPowers[i] : 0.5f);
        ships.push_back({i, units[i].middle()[0] - map.area[0], units[i].middle()[2] - map.area[4], strength, refused});
    }
    return ships;
}

void MissionView::walk(Computer &c) {
    const std::vector<Strategy::Ship> ships = shipsOf(c);
    // An attack on a base is done where the last computer to plan has no
    // enemy station, whose ever its map: so in Unholy Alliances the
    // Klingons, planning before the Borg, never go for the Borg's base.
    const BznMap &map = _scene.map();
    const int across = std::max(1, int(std::ceil((map.area[1] - map.area[0]) / Strategy::kCell)));
    auto done = [&](const Strategy::Goal &goal) {
        const size_t cell = size_t(goal.z * across + goal.x);
        return goal.kind == Strategy::Kind::kAttackBase && cell < _enemyStations.size() && _enemyStations[cell] == 0;
    };
    const std::vector<size_t> ordered = Strategy::walk(c.scheduler, ships, done);
    const std::vector<MapScene::Unit> &units = _scene.units();
    for (size_t g : ordered) {
        const Strategy::Goal &goal = c.scheduler.goals[g];
        // In the order the walk took them, as the goal lists its ships
        // (0x413a90): the first of the slowest leads them.
        std::vector<size_t> sent;
        for (size_t unit : c.scheduler.taken)
            if (c.scheduler.committed.at(unit) == g && unit < units.size() && !_dead[unit])
                sent.push_back(unit);
        // Escorting: each follows the ship (0x40f1b0).
        if (goal.kind == Strategy::Kind::kEscort) {
            for (size_t unit : sent) {
                ScriptOrder o;
                o.kind = ScriptOrder::Kind::kFollow;
                o.target = int32_t(goal.escorted + 1);
                o.byComputer = true;
                _scriptOrders[unit] = o;
                _gotoObjects[unit] = o.target;
                c.fighting.erase(unit);
            }
            continue;
        }
        // To the cell's middle: those further than twice their sensors'
        // reach, or than it and not fighting, together; nearer, each fights
        // on the way, on the computer's attack order with no target, the
        // hunt a script's AI_Attack gives (0x4107e0, 0x4108da): Assimilation's
        // Romulan raiders, sent at the Borg fleet, flew in among it.
        const gfx::Vec3 point{map.area[0] + goal.px, Movement::kPlane, map.area[4] + goal.pz};
        std::vector<int> group;
        for (size_t unit : sent) {
            const float reach = unit < _scans.size() ? _scans[unit] : 500;
            const gfx::Vec3 at = units[unit].middle();
            const float d = std::hypot(point[0] - at[0], point[1] - at[1], point[2] - at[2]);
            // One still on that order is left to it (0x4108ce); its hunt
            // over, it's ordered again.
            auto order = _scriptOrders.find(unit);
            const bool hunting = order != _scriptOrders.end() && order->second.byComputer &&
                                 order->second.kind == ScriptOrder::Kind::kHunt && d <= 2 * reach;
            if (!hunting) {
                c.fighting.erase(unit);
                if (order != _scriptOrders.end() && order->second.byComputer)
                    _scriptOrders.erase(order);
            }
            if (d > 2 * reach || (d > reach && !c.fighting.count(unit))) {
                c.fighting.erase(unit);
                // Already on its way there: left be, a choice of Reluva's
                // own, as the program orders it again each of its five walks.
                const Movement::Ship &ship = _ships[unit];
                if (ship.goal &&
                    std::hypot((*ship.goal)[0] - point[0], (*ship.goal)[2] - point[2]) < Strategy::kCell / 2)
                    continue;
                group.push_back(int(unit));
            } else if (d <= reach && !c.fighting.count(unit)) {
                // Its move kept: the order sets only the process's own
                // fields (0x46aae0). The original's Raptor in Assimilation
                // flew on in among the Borg on its hunt, in formation.
                c.fighting.insert(unit);
                ScriptOrder hunt;
                hunt.kind = ScriptOrder::Kind::kHunt;
                hunt.byComputer = true;
                _scriptOrders[unit] = hunt;
            }
        }
        // A computer's moves are always in formation (0x47c5f0).
        if (!group.empty())
            moveGroup(group, point, true);
    }
    // A goal ordered and done now gives its ships a squad of their own
    // (0x4107e0, 0x414ac0). Only exploring and escorting can be: the other
    // kinds' tests read the map as it was made for the plan (0x40eba0),
    // where they weren't done. Exploring's is done where the steps from
    // the cells seen aren't 1, as the last computer to plan left them,
    // whose they are or not (0x40f590, 0x41ec50); escorting's, if the ship
    // escorted is lost (0x40f2d0).
    for (size_t g : ordered) {
        const Strategy::Goal &goal = c.scheduler.goals[g];
        const size_t cell = size_t(goal.z * across + goal.x);
        const bool done =
            (goal.kind == Strategy::Kind::kExplore && cell < _seenSteps.size() && _seenSteps[cell] != 1) ||
            (goal.kind == Strategy::Kind::kEscort && (goal.escorted >= _dead.size() || _dead[goal.escorted]));
        if (done)
            Strategy::finished(c.scheduler, g);
    }
}

float MissionView::specialScore(size_t unit, const Combat::Special &special, int &target, bool commanded,
                                std::optional<gfx::Vec3> *point) const {
    // The program's offensive scores (each weapon class's, else its
    // ordnance's, 0x4fe230) over a survey of the units within its
    // rangeScan (0x428530); 0, not fired.
    const std::vector<MapScene::Unit> &units = _scene.units();
    const Combat::Vitals &me = _vitals[unit];
    const double now = double(_last) / 1000;
    auto fraction = [](float a, float most) { return most > 0 ? a / most : 0.0f; };
    auto justHit = [&](size_t j) {
        auto hit = _hitAt.find(j);
        return hit != _hitAt.end() && now - hit->second <= 1;
    };
    auto far = [&](size_t j) {
        const gfx::Vec3 p = units[unit].middle();
        const gfx::Vec3 q = units[j].middle();
        return std::hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]);
    };
    auto power = [&](size_t j) { return j < _attackPowers.size() ? _attackPowers[j] : 0.5f; };
    // The survey: counts, shields and attack of each side, and the
    // candidates in the weapon's reach (0x42810e).
    int enemies = 0;
    int allies = 1;
    float enemyShields = 0;
    float allyShields = me.shields;
    float enemyAttack = 0;
    float allyAttack = 0;
    std::vector<size_t> foes;
    std::vector<size_t> friends;
    // Over the square of its rangeScan about it, not a circle: the map's
    // grid's units in that box (0x424087, 0x40e850).
    const float scan = unit < _scans.size() ? _scans[unit] : 500;
    auto inScan = [&](size_t j) {
        const gfx::Vec3 p = units[unit].middle();
        const gfx::Vec3 q = units[j].middle();
        return std::abs(p[0] - q[0]) <= scan && std::abs(p[2] - q[2]) <= scan;
    };
    for (size_t j = 0; j < units.size() && j < _dead.size(); ++j) {
        if (commanded || _dead[j] || j == unit || _classes[j] == "wormhole_obj" || !inScan(j))
            continue;
        if (hostileTo(unit, j)) {
            ++enemies;
            enemyShields += _vitals[j].shields;
            enemyAttack += power(j);
            if (far(j) <= special.range)
                foes.push_back(j);
        } else if (units[j].slot == units[unit].slot || allied(units[unit].slot, units[j].slot)) {
            ++allies;
            allyShields += _vitals[j].shields;
            allyAttack += power(j);
            if (far(j) <= special.range)
                friends.push_back(j);
        }
    }
    // The enemies its shots take: the most attack to its shields, the most
    // shields, the nearest (the survey's +0x10, +0x14, +0x18).
    std::vector<size_t> foesPicked;
    if (!foes.empty()) {
        size_t danger = foes.front();
        size_t most = foes.front();
        size_t nearest = foes.front();
        auto ratio = [&](size_t x) { return power(x) / std::max(1.0f, _vitals[x].shields); };
        for (size_t j : foes) {
            if (ratio(j) > ratio(danger))
                danger = j;
            if (_vitals[j].shields > _vitals[most].shields)
                most = j;
            if (far(j) < far(nearest))
                nearest = j;
        }
        foesPicked = {danger, most, nearest};
    }
    // The share of those three the program counts by a system (0x424480):
    // the first if the system works, the other two if it's out, a derelict
    // taken as out. All working, a third.
    auto share = [&](size_t system) {
        if (foesPicked.empty())
            return 0.0f;
        int counted = 0;
        for (size_t n = 0; n < foesPicked.size(); ++n) {
            const Combat::Vitals &v = _vitals[foesPicked[n]];
            const bool working = v.systems[system].working() && !v.derelict();
            counted += n == 0 ? working : !working;
        }
        return float(counted) / float(foesPicked.size());
    };
    const float cost = std::max(1.0f, special.energy);
    const std::string &o = special.ordnance;
    const std::string &k = special.kind;
    // Scores needing no target.
    target = -1;
    if (k == "regeneration")
        return me.energy >= 100 && justHit(unit) && fraction(me.shields, me.maxShields) <= 0.5f ? 1.0f : 0.0f;
    if (k == "reflectweapon")
        return fraction(me.energy, me.maxEnergy) >= 0.3f && justHit(unit) ? 1.0f : 0.0f;
    if (k == "pointdefenselaser")
        return allies < 3 ? 0.0f : justHit(unit) ? 0.75f : 0.5f * enemyAttack;
    if (k == "selfdestruct") {
        const bool beaten = fraction(me.shields, me.maxShields) < 0.05f || !me.systems[Combat::kEngines].working() ||
                            me.derelict() || fraction(me.crew, me.maxCrew) < 0.1f;
        return beaten && enemies > allies ? 0.25f * float(enemies) / float(allies + 1) : 0.0f;
    }
    if (o == "gravmine")
        return 0.4f;
    if (o == "chainpulsar")
        return enemies >= 3
                   ? ((float(enemies) + 1) * special.value("chainDamageModifier", 25) * 0.5f + special.damage) *
                         float(enemies) / cost
                   : 0.0f;
    if (o == "blackholecreator")
        return allyShields <= enemyShields && allyAttack <= enemyAttack
                   ? 0.5f * enemyShields / std::max(1.0f, allyShields)
                   : 0.0f;
    if (o == "deathchant")
        return allies >= 4 ? 0.25f * enemyAttack : 0.0f;
    if (o == "holoemitter" || o == "micro" || o == "utribeam")
        return enemies >= 3 ? 0.2f * enemyAttack : 0.0f;
    // The Myotron by the weapons, the Positron Jammer by the sensors
    // (0x4d9e00, 0x4dc180).
    if (o == "myotron")
        return 0.2f * float(enemies) * share(Combat::kWeapons);
    if (o == "posijammer")
        return 0.2f * float(enemies) * share(Combat::kSensors);
    if (o == "shieldh")
        return enemies >= 2 || enemyShields >= 3000 ? enemyShields * 0.00025f : 0.0f;
    if (o == "repulsionwave")
        return allies > enemies ? 0.0f : 0.5f * enemyShields / std::max(1.0f, allyShields);
    // Not made: those that give nothing to a computer (transwarp, spies,
    // repair teams, tractors).
    static const char *const kNever[] = {"transwarpdrive", "romulanspy", "fedrepairteam", "tractor_bm"};
    for (const char *never : kNever)
        if (o == never)
            return 0;
    if (k == "transwarpconduit" || k == "cloakingdevice" || k == "phasecloakdevice" || k == "detectcloak")
        return 0;
    const Computer *mine = nullptr;
    for (const Computer &c : _computers)
        if (c.slot == units[unit].slot)
            mine = &c;
    // The enemy with the most shields of those surveyed (its +0x14).
    int strongest = -1;
    gfx::Vec3 enemyMiddle{};
    int counted = 0;
    for (size_t j = 0; j < units.size() && j < _dead.size(); ++j)
        if (!commanded && !_dead[j] && j != unit && _classes[j] != "wormhole_obj" && inScan(j) && hostileTo(unit, j)) {
            if (strongest < 0 || _vitals[j].shields > _vitals[size_t(strongest)].shields)
                strongest = int(j);
            for (size_t a = 0; a < 3; ++a)
                enemyMiddle[a] += units[j].middle()[a];
            ++counted;
        }
    for (size_t a = 0; a < 3 && counted > 0; ++a)
        enemyMiddle[a] /= float(counted);
    if (o == "temporal") {
        // Hit this last second among enemies of attack above 1.5: at their
        // middle; else at the hottest threat its map saw, of 1500 and more
        // (0x4e0ff0).
        if (justHit(unit) && strongest >= 0 && enemyAttack > 1.5f) {
            if (point)
                *point = enemyMiddle;
            return fraction(me.shields, me.maxShields) < 0.25f || fraction(me.crew, me.maxCrew) < 0.25f
                       ? 3.0f
                       : 2 * (enemyAttack - 1.5f) / enemyAttack;
        }
        if (mine && mine->hottest >= 1500) {
            if (point)
                *point = gfx::Vec3{mine->hottestAt[0], Movement::kPlane, mine->hottestAt[2]};
            return float(mine->hottest * 0.0005);
        }
        return 0;
    }
    if (o == "warpcoreoverload") {
        // Among two enemies or more, by a black hole within 600: a third a
        // foe, twice that if the strongest can move and is within the hole's
        // GravityRadius (0x4e2c60).
        const BlackHole *hole = blackHoleNear(units[unit].middle(), 600);
        if (enemies < 2 || !hole)
            return 0;
        float s = 0.33f * float(enemies);
        if (strongest >= 0 && _vitals[size_t(strongest)].systems[Combat::kEngines].working() &&
            !_vitals[size_t(strongest)].derelict() &&
            distanceOf(units[size_t(strongest)].middle(), hole->at) < hole->gravity)
            s *= 2;
        return s;
    }
    if (k == "wormholegen") {
        // 2 whenever its map's most enemy stations in a cell explored isn't
        // none, which -1, nothing explored, isn't either (0x4fee80); fired
        // at a foe surveyed *(inferred)*.
        if (!mine || mine->stationsMost == 0 || foes.empty())
            return 0;
        target = int(foes.front());
        return 2.0f;
    }
    // Scores of a target: allies weakest first, then strongest; enemies the
    // most attack to their shields, the most shields, then the nearest
    // (0x428530); a score must be more than the last to take its place.
    auto scoreOf = [&](size_t t) -> float {
        const Combat::Vitals &v = _vitals[t];
        const bool station = t < _moves.size() && !_moves[t];
        const float tFraction = fraction(v.shields, v.maxShields);
        if (o == "borgbore")
            return v.maxCrew >= 1 && !v.derelict() ? 0.5f : 0.0f;
        if (o == "override")
            return power(t) >= 0.5f && !station ? power(t) : 0.0f;
        if (o == "esconverter")
            return v.maxShields - v.shields >= 100 && me.energy >= 100 ? (tFraction < 0.25f ? 1.2f : 1.0f) : 0.0f;
        if (o == "holding_bm")
            return v.maxCrew >= 0.01f && fraction(me.crew, me.maxCrew) >= me.crewRed
                       ? (1 - fraction(v.crew, v.maxCrew)) * tFraction *
                             (t < _intrinsicValues.size() ? _intrinsicValues[t] : 0)
                       : 0.0f;
        if (o == "ionstorm_tp")
            return station ? 1.0f : enemies >= 3 ? (power(t) + enemyAttack) / std::max(0.01f, 2 * allyAttack) : 0.0f;
        if (o == "klingoncommandoteam") {
            if (fraction(me.crew, me.maxCrew) < me.crewRed || tFraction < 0.01f || v.maxCrew <= 0)
                return 0;
            return special.value("partySize", 40) > v.crew
                       ? 1.0f
                       : fraction(me.crew, me.maxCrew) * (v.maxShields + v.shields) * 0.25f / cost;
        }
        if (o == "manheimeffect")
            return allies <= 2 * enemies && v.shields >= 1 && !station
                       ? (0.5f * v.maxShields + 0.25f * v.shields) / cost
                       : 0.0f;
        if (o == "nanitesordnance")
            return std::any_of(_computers.begin(), _computers.end(),
                               [&](const Computer &c) { return c.slot == units[t].slot; })
                       ? 0.25f
                       : 0.4f;
        if (o == "plasmacannon")
            return std::min(v.shields, special.damage) / cost;
        if (o == "polerontorpedo") {
            // Twice as much at a target that can move by a black hole within 400 (0x4dbbc0).
            const float s = v.derelict() ? 0.0f : 0.25f * tFraction + 0.5f * power(t);
            return v.systems[Combat::kEngines].working() && blackHoleNear(units[t].middle(), 400) ? 2 * s : s;
        }
        if (o == "psychonicblast")
            return !v.derelict() && v.maxCrew >= 15 ? 0.002f * v.crew : 0.0f;
        if (o == "rfield")
            return station ? 0.0f : tFraction * power(t);
        if (o == "shieldinv")
            return fraction(me.energy, me.maxEnergy) >= 0.3f && fraction(me.shields, me.maxShields) <= 0.7f &&
                           v.shields >= 100
                       ? 2.0f
                       : 0.0f;
        if (o == "remodulation")
            return tFraction <= 0.5f && justHit(t) ? (t < _intrinsicValues.size() ? _intrinsicValues[t] : 0) : 0.0f;
        // By default its damage for its cost, whoever it's at.
        return special.damage > 0 ? special.damage / cost : 0.0f;
    };
    const bool forAllies = o == "esconverter" || o == "manheimeffect" || o == "remodulation";
    std::vector<size_t> candidates;
    if (forAllies) {
        size_t weakest = 0;
        size_t strongest = 0;
        bool any = false;
        for (size_t j : friends) {
            if (!any || fraction(_vitals[j].shields, _vitals[j].maxShields) <
                            fraction(_vitals[weakest].shields, _vitals[weakest].maxShields))
                weakest = j;
            if (!any || _vitals[j].shields > _vitals[strongest].shields)
                strongest = j;
            any = true;
        }
        if (any)
            candidates = {weakest, strongest};
    } else {
        candidates = foesPicked;
    }
    if (!special.wantsTarget()) {
        // Fired with no target: scored as at the first candidate, if any.
        return candidates.empty() ? 0.0f : scoreOf(candidates.front());
    }
    float best = 0;
    for (size_t t : candidates) {
        const float score = scoreOf(t);
        if (score > best) {
            best = score;
            target = int(t);
        }
    }
    return best;
}

void MissionView::fireSpecials(Computer &c, double seconds) {
    // Each 5 seconds times its difficulty's modifier (2, 1 or 0.2, a
    // skirmish's medium), its ships' best special weapon is fired, scored
    // half again with its shields under a fifth (0x418b50, 0x428530). A
    // ship of a side the script lets, or of a class that always does,
    // fires its own best at once, unpaced (0x4285d7, 0x4288ee).
    c.specialsIn -= seconds;
    const bool paced = c.specialsIn <= 0;
    const bool sideAtWill = _atWillSides.count(c.slot) != 0;
    if (!paced && !sideAtWill && std::none_of(_atWill.begin(), _atWill.end(), [](bool b) { return b; }))
        return;
    const std::vector<MapScene::Unit> &units = _scene.units();
    float best = 0;
    size_t shooter = 0;
    Combat::Special *chosen = nullptr;
    int aim = -1;
    std::optional<gfx::Vec3> aimAt;
    auto fire = [&](size_t unit, Combat::Special &sp, int target, const std::optional<gfx::Vec3> &point) {
        if (sp.kind == "wormholegen" && target >= 0)
            transwarp(unit, sp, units[size_t(target)].middle());
        else
            fireSpecial(unit, sp, target, point);
    };
    for (size_t i = 0; i < units.size() && i < _specials.size(); ++i) {
        if (_dead[i] || units[i].slot != c.slot || !_vitals[i].systems[Combat::kWeapons].working() ||
            _vitals[i].derelict())
            continue;
        const bool atWill = sideAtWill || (i < _atWill.size() && _atWill[i]);
        if (!paced && !atWill)
            continue;
        // A ship attacking as the computer does (order 7): a script's
        // AI_Attack, or its scheduler's fighting where it is; or one with
        // no order, standing *(inferred: 0x42f9a0, which looks for its
        // alert's target, is taken for the idle ship's)*. With a target
        // given it, it looks round at nothing (0x4280fb). An idle ship
        // the scripts hold fires nothing (0x426e90, 0x42769d).
        auto order = _scriptOrders.find(i);
        const bool hunting = order != _scriptOrders.end() && order->second.kind == ScriptOrder::Kind::kHunt;
        const bool idle = order == _scriptOrders.end() && i < _ships.size() && !_ships[i].goal && !_scripted.count(i);
        // One flying somewhere, within 750 of its way's end, as the go-to's
        // pass (0x426e9c) and a formation's, of its place by the leader
        // (0x427628), but not one the scripts hold (0x426e90, 0x42769d):
        // the program's special ship in Assimilation fired its Holo Emitter
        // so, on its way at 908.
        const bool arriving = (order == _scriptOrders.end() || order->second.kind != ScriptOrder::Kind::kAttack) &&
                              !hunting && i < _ships.size() && _ships[i].goal && !_scripted.count(i) &&
                              distanceOf(_ships[i].at, *_ships[i].goal) < 750;
        if (!hunting && !idle && !arriving && !c.fighting.count(i))
            continue;
        // A hunter firing at something looks round at nothing either
        // (0x4280fb, its +0x68): Vendetta's Toral, hunting with his guns on
        // Worf, keeps his Ion Cannon. A toggle already on stays on, as
        // Sto'Vo'Kor's Borg cruisers' assimilators, guns on a cannon.
        const bool commanded = hunting && ((order->second.target > 0 && !order->second.found) ||
                                           (i < _targets.size() && _targets[i] >= 0));
        // One with a beam or a toggle on (+0x31; not a cloak, whose class
        // keeps no such flag) fires nor bids none, so never turns its own
        // off (0x4286a4, 0x4288c8): Sto'Vo'Kor's Borg cruisers' assimilators
        // drain a station's crew to none.
        if (std::any_of(_specials[i].begin(), _specials[i].end(), [&](const Combat::Special &sp) {
                return sp.kind != "cloakingdevice" && sp.kind != "phasecloakdevice" && on(i, sp);
            }))
            continue;
        float own = 0;
        Combat::Special *ownChosen = nullptr;
        int ownAim = -1;
        std::optional<gfx::Vec3> ownAimAt;
        for (Combat::Special &sp : _specials[i]) {
            if (!usable(i, sp))
                continue;
            int target = -1;
            std::optional<gfx::Vec3> point;
            const float score = specialScore(i, sp, target, commanded, &point);
            if (score > own) {
                own = score;
                ownChosen = &sp;
                ownAim = target;
                ownAimAt = point;
            }
        }
        if (!ownChosen)
            continue;
        if (atWill) {
            fire(i, *ownChosen, ownAim, ownAimAt);
            continue;
        }
        if (_vitals[i].shields < _vitals[i].maxShields * 0.2f)
            own *= 1.5f;
        if (own > best) {
            best = own;
            shooter = i;
            chosen = ownChosen;
            aim = ownAim;
            aimAt = ownAimAt;
        }
    }
    if (!chosen)
        return;
    fire(shooter, *chosen, aim, aimAt);
    const double modifier = !_missionScripts || _difficulty == 2 ? 1.0 : _difficulty == 1 ? 2.0 : 0.2;
    c.specialsIn = 5 * modifier;
}

void MissionView::runExplorers(Computer &c) {
    // In a skirmish an idle scout of its explores, out of the scheduler's
    // hands for good (0x428bd5); not in a campaign.
    const std::vector<MapScene::Unit> &units = _scene.units();
    const BznMap &map = _scene.map();
    const double now = double(_last) / 1000;
    std::erase_if(c.explorers, [this](const auto &e) { return _dead[e.first]; });
    if (!_missionScripts)
        for (size_t i = 0; i < units.size() && i < _scouts.size(); ++i)
            if (_scouts[i] && !_dead[i] && units[i].slot == c.slot && !_ships[i].goal && _targets[i] < 0 &&
                !c.explorers.count(i) && !c.scheduler.committed.count(i) && !_scriptOrders.count(i))
                c.explorers[i] = {500, units[i].at, units[i].at, units[i].at, now};
    const int across = std::max(1, int(std::ceil((map.area[1] - map.area[0]) / Strategy::kCell)));
    const int down = std::max(1, int(std::ceil((map.area[5] - map.area[4]) / Strategy::kCell)));
    if (c.explored.size() != size_t(across * down))
        return;
    for (auto &[unit, e] : c.explorers) {
        // Fighting what it's found, it's left to.
        if (_targets[unit] >= 0)
            continue;
        const gfx::Vec3 at = units[unit].at;
        // Stuck: not a unit further in 6 seconds (0x42a2a0).
        bool stuck = false;
        if (now - e.wasAt >= 6) {
            stuck = std::hypot(at[0] - e.was[0], at[2] - e.was[2]) < 1;
            e.was = at;
            e.wasAt = now;
        }
        if (std::hypot(at[0] - e.target[0], at[2] - e.target[2]) > 100 && !stuck)
            continue;
        auto cellAt = [&](const gfx::Vec3 &p) {
            const int x = std::clamp(int((p[0] - map.area[0]) / Strategy::kCell), 0, across - 1);
            const int z = std::clamp(int((p[2] - map.area[4]) / Strategy::kCell), 0, down - 1);
            return size_t(z * across + x);
        };
        if (stuck)
            c.explored[cellAt(e.target)] = true;
        // The cell not seen nearest it within its radius of where it began
        // (0x41ec90), the radius 500 more each time none is, to the map's
        // width times 1.414; past it, a computer's keeps its last.
        std::optional<gfx::Vec3> best;
        float bestFar = 0;
        for (int z = 0; z < down; ++z)
            for (int x = 0; x < across; ++x) {
                if (c.explored[size_t(z * across + x)])
                    continue;
                const gfx::Vec3 middle{map.area[0] + (float(x) + 0.5f) * Strategy::kCell, Movement::kPlane,
                                       map.area[4] + (float(z) + 0.5f) * Strategy::kCell};
                if (std::hypot(middle[0] - e.from[0], middle[2] - e.from[2]) >= e.radius)
                    continue;
                const float far = std::hypot(middle[0] - at[0], middle[2] - at[2]);
                if (!best || far < bestFar)
                    best = middle, bestFar = far;
            }
        if (best) {
            e.target = *best;
            _ships[unit].goal = *best;
            _ships[unit].route.clear();
        } else if (e.radius < (map.area[1] - map.area[0]) * 1.414f) {
            e.radius += 500;
        }
    }
}

float MissionView::reachOf(size_t i) const {
    // The distance between middles less both radii (0x42e591, 0x42e7e8).
    float range = 0;
    for (const Combat::Weapon &w : _weapons[i])
        range = std::max(range, w.range);
    return range - 25;
}

float MissionView::apart(size_t i, size_t j) const {
    const std::vector<MapScene::Unit> &units = _scene.units();
    const gfx::Vec3 a = units[i].middle();
    const gfx::Vec3 b = units[j].middle();
    return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]) - units[i].radius() - units[j].radius();
}

int MissionView::nearestInReach(size_t i, const std::function<bool(int, size_t)> &sees) const {
    const std::vector<MapScene::Unit> &units = _scene.units();
    // Green picks none; yellow only one firing at it (0x42e540).
    const int alert = alertOf(i);
    if (_dead[i] || disabled(i) || _weapons[i].empty() || alert == kGreenAlert)
        return -1;
    const bool computer =
        std::any_of(_computers.begin(), _computers.end(), [&](const Computer &c) { return c.slot == units[i].slot; });
    int best = -1;
    float bestDistance = reachOf(i);
    for (size_t j = 0; j < units.size(); ++j) {
        // A cloaked unit not seen by a detector isn't taken.
        // Nor a wormhole: it isn't fought *(inferred: the program's
        // wormhole_obj isn't a craft or a building)*. Nor a derelict,
        // but by a player whose flag 0x434b70 sets, taken for the
        // computer's (0x42e127).
        if (_dead[j] || !hostileTo(i, j) || (_cloaked[j] && !revealed(j, units[i].slot)) || !notVeiled(i, j) ||
            _classes[j] == "wormhole_obj" || (alert == kYellowAlert && _targets[j] != int(i)) ||
            (!computer && disabled(j)))
            continue;
        const float d = apart(i, j);
        if (d <= bestDistance && sees(units[i].slot, j)) {
            best = int(j);
            bestDistance = d;
        }
    }
    return best;
}

void MissionView::engage() {
    // An armed unit with nothing to attack takes the nearest enemy its
    // player sees in its weapons' reach (0x42e660, 0x42e070). Not
    // passing over a crowded one: that's the next-target search's
    // (0x433360), not the alert's (0x42e660).
    const std::vector<MapScene::Unit> &units = _scene.units();
    // What each player sees, worked out once a pass for those that look:
    // a unit is taken only when its mask of the players seeing it has the
    // looker's (0x42e09a, its +0xb0).
    std::map<int, std::vector<bool>> sights;
    auto sees = [&](int slot, size_t j) {
        auto [it, fresh] = sights.try_emplace(slot);
        if (fresh) {
            it->second.resize(units.size());
            for (size_t k = 0; k < units.size(); ++k)
                it->second[k] = seenBy(k, slot);
        }
        return bool(it->second[j]);
    };
    for (size_t i = 0; i < units.size() && i < _targets.size(); ++i) {
        // One it took up itself, no longer an enemy, no longer seen, out
        // of reach, or derelict but to a computer, is let go and another
        // looked for: the alert tests its own each time as it picks one
        // (0x42e5ce, 0x42e070, 0x42e633).
        if (_targets[i] >= 0) {
            const auto t = size_t(_targets[i]);
            auto picked = _picked.find(i);
            const bool computer = std::any_of(_computers.begin(), _computers.end(),
                                              [&](const Computer &c) { return c.slot == units[i].slot; });
            if (_dead[i] || picked == _picked.end() || picked->second != _targets[i] ||
                (hostileTo(i, t) && sees(units[i].slot, t) && apart(i, t) <= reachOf(i) && (computer || !disabled(t))))
                continue;
            _targets[i] = -1;
            _picked.erase(picked);
        }
        const int best = nearestInReach(i, sees);
        _targets[i] = best;
        if (best >= 0)
            _picked[i] = best;
    }
}

ConfigFile::Loader MissionView::aiLoader() const {
    return [this](std::string_view name, std::string &text) {
        std::vector<uint8_t> bytes;
        if (Error err = _files.read("AI/AIPs/" + std::string(name), bytes))
            return err;
        text.assign(bytes.begin(), bytes.end());
        return Error::success();
    };
}

void MissionView::takeStance(Computer &c, ComputerPlayer::Stance stance) {
    c.stance = stance;
    c.personality = Strategy::personalityOf(ComputerPlayer::personalityFileOf(stance), aiLoader());
    c.personalityFile = text::toLower(ComputerPlayer::personalityFileOf(stance));
    c.list = ComputerPlayer::buildListOf(ComputerPlayer::buildListFileOf(c.race, stance), aiLoader());
}

void MissionView::weighStances() {
    // A player's strength is its living units' maxHealth added up, which
    // damage doesn't lessen; the average is of the players in the game
    // that have any (0x430600, 0x4307f0).
    const std::vector<MapScene::Unit> &units = _scene.units();
    std::map<int, float> strength;
    for (size_t i = 0; i < units.size() && i < _vitals.size(); ++i)
        if (!_dead[i])
            strength[units[i].slot] += _vitals[i].maxShields;
    float sum = 0;
    int counted = 0;
    for (const Player &p : _players)
        if (strength[p.slot] > 0)
            sum += strength[p.slot], ++counted;
    if (counted == 0)
        return;
    const float average = sum / float(counted);
    for (Computer &c : _computers) {
        if (!c.stances)
            continue;
        const ComputerPlayer::Stance stance = ComputerPlayer::stanceFor(strength[c.slot], average);
        if (stance != c.stance)
            takeStance(c, stance);
    }
}

Combat::Pace MissionView::paceOf(size_t unit) const {
    return unit < _paces.size() ? _paces[unit] : Combat::Pace::kSlow;
}

void MissionView::pace() {
    for (size_t i = 0; i < _paces.size() && i < _going.size() && i < _ships.size() && i < _physics.size(); ++i) {
        if (!_physics[i])
            continue;
        const Movement::Ship &ship = _ships[i];
        // Under way it's at warp till within tooCloseForWarp of the point
        // it flies for, slow from there (0x42cbc4, 0x42cb8a); stopped when
        // the move ends (0x42ca83). Idle, it's held at its own place, and
        // within tooCloseToTurn of it it's stopped unless it flies by
        // borgPhysics (0x42cbe1, 0x42d190).
        if (ship.goal) {
            const gfx::Vec3 &to = ship.route.empty() ? *ship.goal : ship.route.front();
            const bool far =
                std::hypot(to[0] - ship.at[0], to[1] - ship.at[1], to[2] - ship.at[2]) >= _physics[i]->warpFrom;
            _paces[i] = far ? Combat::Pace::kWarp : Combat::Pace::kSlow;
        } else if (_going[i] || !_physics[i]->borg)
            _paces[i] = Combat::Pace::kStopped;
        _going[i] = ship.goal.has_value();
        // Facing its target to fight it's slow again each frame, unless
        // its engines are out or it's derelict (0x42accd).
        if (!ship.goal && i < _targets.size() && _targets[i] >= 0 && i < _vitals.size() &&
            _vitals[i].systems[Combat::kEngines].working() && !_vitals[i].derelict())
            _paces[i] = Combat::Pace::kSlow;
    }
}

void MissionView::think(double seconds) {
    _stanceClock -= seconds;
    if (_stanceClock <= 0) {
        _stanceClock += ComputerPlayer::kStanceUpdates / ComputerPlayer::kUpdatesPerSecond;
        weighStances();
    }
    // The program's updates are its ticks, one a frame: counted here at
    // the rate measured in its skirmish (0x4c59a0).
    _aiCarry += seconds * ComputerPlayer::kUpdatesPerSecond;
    const int ticks = int(_aiCarry);
    _aiCarry -= ticks;
    // The count wraps past 999,999 (0x418ea7).
    const uint32_t first = _aiTicks;
    _aiTicks = (_aiTicks + uint32_t(ticks)) % 1000000;
    const std::vector<MapScene::Unit> &units = _scene.units();
    const Odf::Loader loader = odfLoader();
    for (Computer &c : _computers) {
        // Its special weapons are paced whatever it thinks: its ships
        // attacking by order bid for them (0x4193b0, 0x428530).
        fireSpecials(c, seconds);
        // One without a personality's file does nothing at all, even
        // enabled (0x418f2e).
        if (_teamsOff.count(c.slot) || !c.personality.read || ticks == 0)
            continue;
        explore(c);
        // Its plan each recompute_strategy_period of the updates, its
        // player's own of them; its bids walked on the five from five times
        // that (0x418f6c, 0x418fff).
        for (int t = 0; t < ticks; ++t) {
            const uint32_t at = (first + uint32_t(t)) % uint32_t(c.personality.period);
            if (at == uint32_t(c.slot))
                plan(c);
            if (at / 5 == uint32_t(c.slot))
                walk(c);
        }
        runExplorers(c);
        // Its build list each update (0x418fb1): here once a frame.
        // What it has, built or on order.
        std::map<std::string, int> owned;
        for (size_t i = 0; i < units.size(); ++i)
            if (units[i].slot == c.slot && !_dead[i])
                ++owned[text::toLower(units[i].odf)];
        for (const auto &[builder, queue] : _queues)
            if (builder < units.size() && units[builder].slot == c.slot)
                for (const Order &o : queue)
                    ++owned[text::toLower(o.item)];
        for (const Site &s : _sites)
            if (s.builder < units.size() && units[s.builder].slot == c.slot)
                ++owned[text::toLower(s.order.item)];
        // A pod researched counts as had: here it's no unit, as the
        // original's is.
        for (const ComputerPlayer::Element &e : c.list) {
            auto key = _podKeys.find(e.type);
            if (key == _podKeys.end()) {
                Odf def;
                const bool pod =
                    !def.load(e.type + ".odf", loader) && text::equalsIgnoreCase(def.string("classLabel"), "pod");
                key = _podKeys.emplace(e.type, pod ? Combat::researchKeyOf(def.string("tooltip")) : "").first;
            }
            auto done = _researched.find(c.slot);
            if (!key->second.empty() && done != _researched.end() && done->second.count(key->second))
                owned[e.type] = std::max(owned[e.type], 1);
        }
        const auto next = ComputerPlayer::nextOf(c.list, owned);
        if (!next)
            continue;
        const ComputerPlayer::Element &e = c.list[*next];
        Odf def;
        if (def.load(e.type + ".odf", loader))
            continue;
        if (def.number("enginesHitPoints") > 0 || text::equalsIgnoreCase(def.string("classLabel"), "pod")) {
            // A ship, or a research station's pod: from a crewed builder
            // of its with nothing on order. Sto'Vo'Kor's Borg had their
            // first pod by 178.9 seconds, its assimilators with it.
            for (size_t i = 0; i < units.size(); ++i) {
                if (units[i].slot != c.slot || _dead[i] || disabled(i) || !_queues[i].empty())
                    continue;
                const std::vector<std::string> items = buildItemsOf(units[i].odf);
                if (std::find(items.begin(), items.end(), e.type) == items.end())
                    continue;
                // Ordered only when it can pay, so it starts at once.
                Order order = orderOf(e.type, loader);
                if (pay(c.bank, order)) {
                    order.paid = true;
                    _tallies[c.slot].spent += order.dilithium;
                    _queues[i].push_back(order);
                }
                break;
            }
            continue;
        }
        // A station: by an idle construction ship of its that can build it,
        // where there's room. Finale 6's Borg Assemblers build only the
        // transwarp gate, so they stay where they are for the player to take,
        // as in the original's save at 51 s.
        for (size_t i = 0; i < units.size(); ++i) {
            if (units[i].slot != c.slot || _dead[i] || _classes[i] != "constructionrig" || _ships[i].goal)
                continue;
            if (std::any_of(_sites.begin(), _sites.end(), [i](const Site &s) { return s.builder == i; }))
                continue;
            const std::vector<std::string> items = buildItemsOf(units[i].odf);
            if (std::find(items.begin(), items.end(), e.type) == items.end())
                continue;
            const Footprint station = footprintOf(e.type, {}, 0).value_or(Footprint{});
            if (auto at = siteFor(c, e, station))
                startSite(i, *at, e.type, station);
            break;
        }
    }
}

void MissionView::raise(const Site &site) {
    if (site.builder >= _scene.units().size())
        return;
    const MapScene::Unit &from = _scene.units()[site.builder];
    announce("FacilityConstructionComplete", site.builder);
    MapScene::StartUnit unit;
    unit.odf = site.order.item;
    unit.at = site.at;
    unit.slot = from.slot;
    unit.colour = from.colour;
    if (!_scene.addUnit(unit, 0))
        return;
    ++_tallies[from.slot].stationsCreated;
    // Its officerGain on its player's limit, as the starting units' are
    // counted (a skirmish's starbase's 20 over its 100).
    Odf built;
    if (!built.load(site.order.item + ".odf", odfLoader()))
        if (Hud::Resources *bank = bankOf(from.slot))
            bank->maxOfficers += int(built.number("officerGain"));
    _moves.push_back(false);
    _physics.emplace_back();
    addFighter(site.order.item);
    if (auto f = footprintOf(site.order.item, site.at, 0))
        _footprints.push_back(*f);
    Movement::Ship standing;
    standing.at = site.at;
    _ships.push_back(standing);
    // A mining station comes with a freighter of its race's (its letter,
    // then "freight": ffreight), as the original's did, and sets it to
    // work on the nearest moon.
    Odf def;
    if (_moons.empty() || def.load(site.order.item + ".odf", odfLoader()) ||
        !text::equalsIgnoreCase(def.string("classLabel"), "mining"))
        return;
    const size_t station = _scene.units().size() - 1;
    const std::string freighter = site.order.item.substr(0, 1) + "freight";
    if (auto unit = addShip(freighter, site.at, 0, _scene.units()[station]))
        _freighters.push_back({*unit, station});
}

void MissionView::addFighter(const std::string &odf) {
    Odf def;
    const Odf::Loader loader = odfLoader();
    const bool read = !def.load(odf + ".odf", loader);
    Combat::Vitals vitals = read ? Combat::vitalsOf(def) : Combat::Vitals{};
    // Its crew's strengths, its race's (fed.odf...) where it gives none.
    if (read) {
        Odf race;
        const std::string raceFile = Combat::raceFileOf(def.string("race"));
        if (raceFile.empty() || race.load(raceFile + ".odf", loader))
            race = Odf{};
        Combat::raceInto(vitals, def, race);
    }
    _vitals.push_back(vitals);
    _weapons.push_back(read ? Combat::weaponsOf(def, loader) : std::vector<Combat::Weapon>{});
    _targets.push_back(-1);
    _chasing.push_back(false);
    _paces.push_back(Combat::Pace::kSlow); // as the program makes a craft (0x45ebfd)
    _going.push_back(false);
    _specials.push_back(read ? Combat::specialsOf(def, loader) : std::vector<Combat::Special>{});
    _cloaked.push_back(false);
    _cloakedWith.emplace_back(0, 0);
    _effects.emplace_back();
    _dead.push_back(false);
    _scans.push_back(read ? float(def.number("rangeScan", 500)) : 500.0f);
    _aimsAtPlaces.push_back(read && Combat::aimsAtPlaces(def, loader));
    _damagedScans.push_back(read ? float(def.number("damagedScan", 100)) : 100.0f);
    _avoidanceClasses.push_back(read ? int(def.number("avoidanceClass", 5)) : 5);
    _avoidMe.push_back(!read || def.number("avoidMe", 1) != 0);
    _attackPowers.push_back(read ? float(def.number("attackPower", 0.5)) : 0.5f);
    _intrinsicValues.push_back(read ? float(def.number("intrinsicValue")) : 0.0f);
    _scouts.push_back(read && def.number("scout") != 0);
    _canAttack.push_back(!read || def.number("canAttack", 1) != 0);
    _atWill.push_back(read && def.number("alwaysUseSpecialWeapons") != 0);
    _classes.push_back(read ? text::toLower(def.string("classLabel")) : std::string());
    if (_classes.back() == "wormhole_obj")
        addWormhole(def, _classes.size() - 1, std::nullopt);
}

gfx::Mat4 MissionView::pickingViewProj() const {
    return MapScene::viewProjOf(camera(), kRange);
}

int MissionView::liveUnitAt(const gfx::Mat4 &viewProj, int x, int y, bool target) const {
    // A wormhole isn't fought (attack()), so a click aiming a weapon goes
    // through it to what's behind: an open transwarp conduit sits on its
    // gate.
    std::vector<bool> wormholes;
    if (target)
        for (const std::string &c : _classes)
            wormholes.push_back(c == "wormhole_obj");
    const int unit = unitAt(_scene.units(), viewProj, camera(), x, y, target ? &wormholes : nullptr);
    return unit >= 0 && ((size_t(unit) < _dead.size() && _dead[size_t(unit)]) || !_scene.shown(size_t(unit))) ? -1
                                                                                                              : unit;
}

void MissionView::fight(double seconds) {
    const std::vector<MapScene::Unit> &units = _scene.units();
    const size_t count = std::min({units.size(), _vitals.size(), _weapons.size(), _targets.size(), _dead.size()});
    // Its fires burn while one of its systems is out: the original's ship
    // caught fire after the first volley on its hull.
    for (size_t i = 0; i < count; ++i)
        if (!_dead[i]) {
            // No special energy back under a cloak (0x4f5d30).
            const float energy = _vitals[i].energy;
            Combat::regenerate(_vitals[i], seconds);
            if (i < _cloaked.size() && _cloaked[i])
                _vitals[i].energy = energy;
            _scene.setDamaged(i, _vitals[i].damaged());
        }
    uncloakHit();
    for (std::vector<Combat::Special> &specials : _specials)
        for (Combat::Special &sp : specials)
            sp.ready = std::max(0.0, sp.ready - seconds);
    moveMines(seconds);
    const double now = double(_last) / 1000;
    // Self-destructs counted down: the unit gone, its explosion the
    // ship's selfDestruct at the weapon's radius, whose shockwave does the
    // damage (0x50217b, 0x462c50).
    std::vector<size_t> gone;
    for (const auto &[unit, at] : _selfDestructAt)
        if (now >= at)
            gone.push_back(unit);
    for (size_t unit : gone) {
        _selfDestructAt.erase(unit);
        if (_dead[unit])
            continue;
        float radius = 0;
        for (const Combat::Special &sp : _specials[unit])
            if (sp.kind == "selfdestruct")
                radius = sp.radius;
        destroy(unit, units[unit].slot, radius);
    }
    shake(now, seconds);
    // Beams: lost when the gap between the two, less their sizes, passes
    // their reach, when the holder can't pay their cost a second, or when
    // their own rule fails (the beams' classes' updates).
    std::erase_if(_holds, [&](const Hold &h) {
        if (h.unit >= count || h.target >= count || _dead[h.unit] || _dead[h.target] || now >= h.until)
            return true;
        const gfx::Vec3 a = units[h.unit].middle();
        const gfx::Vec3 b = units[h.target].middle();
        const float gap =
            std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]) - units[h.unit].radius() - units[h.target].radius();
        if (gap > h.range)
            return true;
        const float cost = h.cost * float(seconds);
        Combat::Vitals &holder = _vitals[h.unit];
        const Combat::Vitals &held = _vitals[h.target];
        if (holder.energy < cost)
            return true;
        if (h.kind == "giveShields" && (holder.energy < 20 * float(seconds) || held.shields >= held.maxShields))
            return true;
        if (h.kind == "drainShields" && held.shields < h.rate * float(seconds))
            return true;
        if (h.kind == "assimilate" && held.derelict())
            return true;
        if (h.kind == "tow" && _moves[h.target] && held.systems[Combat::kEngines].working() && !held.derelict() &&
            !_effects[h.target].slowed())
            return true;
        holder.energy -= cost;
        return false;
    });
    runEffects(seconds);
    runCrew(seconds);
    runDecommissions(seconds);
    // Settled? Checked each frame, as the original's (0x43d6d9).
    if (!_settledAt && !_players.empty()) {
        std::set<int> standing;
        // A derelict, without crew, doesn't keep its player in (+0x4dc).
        for (size_t i = 0; i < _scene.units().size() && i < _dead.size(); ++i)
            if (!_dead[i] && !(i < _vitals.size() && _vitals[i].derelict()))
                standing.insert(_scene.units()[i].slot);
        if (settled(_players, standing, _alliedVictory))
            _settledAt = double(_last) / 1000;
    }
    detectCloaked();
    // Every weapon reloads each frame, with a target or none (0x502840), at
    // its FireModifier times the pace while Death Chant lasts (TimedHyper,
    // 0x503153): Federation 2's starbase, idle, met the last Son'a ready.
    for (size_t i = 0; i < count; ++i) {
        if (_dead[i])
            continue;
        const Effects &e = _effects[i];
        for (Combat::Weapon &w : _weapons[i])
            w.ready = std::max(0.0, w.ready - seconds * (active(e.fireFaster) ? double(e.fireBy) : 1.0));
    }
    // Each weapon fires at its unit's target when it's ready and the target
    // is in its range: the starbase's eight all at once, every 4.5 seconds.
    for (size_t i = 0; i < count; ++i) {
        const int t = _targets[i];
        if (t < 0)
            continue;
        if (_dead[i] || size_t(t) >= count || _dead[size_t(t)]) {
            _targets[i] = -1;
            continue;
        }
        // Hidden by a nebula from it, its weapons let it go (0x4e7729); its
        // order keeps it, and it's chased still, as the original's Klingons
        // went on after Vendetta's Worf in a Mutara Nebula.
        if (!notVeiled(i, size_t(t)))
            continue;
        // Its target out of reach, its guns take the nearest enemy in it
        // while it flies on at its target (0x42e160, 0x4280db): Dark Omens'
        // Borg, sent at the Enterprise, shot a crewless scout on the way.
        size_t aim = size_t(t);
        if (apart(i, aim) > reachOf(i))
            if (const int near = nearestInReach(i, [this](int slot, size_t j) { return seenBy(j, slot); }); near >= 0)
                aim = size_t(near);
        const gfx::Vec3 from = units[i].middle();
        const gfx::Vec3 to = units[aim].middle();
        // One that can't go after it lets it go once it's past all its
        // weapons' reach, to take the nearest in it again *(inferred)*:
        // Assimilation's Borg starbase kept a cruiser 4300 away while the
        // Romulans' warships sat beside it. Reach between their edges, as it
        // was taken (0x42e591): from the middles, Federation 2's starbase
        // let the last Son'a go each time it took it.
        float reach = 0;
        for (const Combat::Weapon &w : _weapons[i])
            reach = std::max(reach, w.range);
        if (!(i < _moves.size() && _moves[i]) && aim == size_t(t) && apart(i, aim) > reach) {
            _targets[i] = -1;
            continue;
        }
        for (Combat::Weapon &w : _weapons[i]) {
            const Effects &e = _effects[i];
            // Its weapons out, it doesn't fire.
            if (w.ready > 0 || !_vitals[i].systems[Combat::kWeapons].working() || _cloaked[i] || active(e.weaponsOff) ||
                active(e.frozen) || disabled(i))
                continue;
            // Each from its hardpoint nearest the target, in range from
            // there to the target's middle *(inferred)*: the original's
            // starbase's eight hits on Federation 2's last Son'a landed one
            // by one over a second as it came on, and its turret didn't fire
            // at it 310 away; Assimilation's Locutus, 300 from a Romulan
            // cruiser's middle, fought back.
            gfx::Vec3 muzzle = from;
            float off = std::hypot(to[0] - from[0], to[1] - from[1], to[2] - from[2]);
            bool first = true;
            for (const std::string &node : w.hardpoints)
                if (const std::optional<gfx::Vec3> hp = _scene.nodeAt(i, node)) {
                    const float d = std::hypot(to[0] - (*hp)[0], to[1] - (*hp)[1], to[2] - (*hp)[2]);
                    if (first || d < off) {
                        muzzle = *hp;
                        off = d;
                        first = false;
                    }
                }
            if (off > w.range)
                continue;
            // A roll from a little generator of our own, the same each game.
            _roll = _roll * 1664525u + 1013904223u;
            const float roll = float(_roll >> 8) / float(1u << 24);
            // Another roll for whether it hits, by its hit chance for how
            // it and its target move.
            _roll = _roll * 1664525u + 1013904223u;
            // One at a unit whose engines are off, a station's among them,
            // or a derelict always hits (0x5034b9).
            const Combat::SystemState &engines = _vitals[aim].systems[Combat::kEngines];
            const bool sure = engines.maxHitPoints <= 0 || !engines.working() || _vitals[aim].derelict();
            const bool miss =
                !sure && float(_roll >> 8) / float(1u << 24) > Combat::hitChanceOf(w, paceOf(i), paceOf(aim));
            _shots.push_back({aim,
                              muzzle,
                              w.speed,
                              Combat::damageOf(w, roll),
                              w.sprite,
                              muzzle,
                              units[i].slot,
                              {w.shieldCrew, w.hullCrew, w.threshold},
                              miss,
                              int(i),
                              w.glow,
                              w.blast.empty() ? std::nullopt : std::optional(to),
                              w.blast,
                              w.blastRadius});
            w.ready = w.delay;
        }
    }
    // The shots fly to their targets' middles, and hit where they reach
    // their boxes *(inferred)*: the original's starbase's on the Son'a landed
    // as if at about half its length short of its middle. An artillery
    // shell flies to its point, whatever became of its target, and leaves
    // its blast there (0x4d29d0).
    std::vector<std::pair<size_t, int>> killed; // and by whom
    for (size_t s = 0; s < _shots.size();) {
        Combat::Shot &shot = _shots[s];
        if (!shot.point && (shot.target >= count || _dead[shot.target])) {
            _shots.erase(_shots.begin() + std::ptrdiff_t(s));
            continue;
        }
        const gfx::Vec3 to = shot.point ? *shot.point : units[shot.target].middle();
        const float dx = to[0] - shot.at[0];
        const float dy = to[1] - shot.at[1];
        const float dz = to[2] - shot.at[2];
        const float left = std::hypot(dx, dy, dz);
        const float step = float(shot.speed * seconds);
        if (shot.point && (left <= step || shot.speed <= 0)) {
            if (!shot.miss)
                land(shot);
            _shots.erase(_shots.begin() + std::ptrdiff_t(s));
            continue;
        }
        const MapScene::Unit &aimed = units[shot.target];
        const gfx::Vec3 next = left > step ? gfx::Vec3{shot.at[0] + dx / left * step, shot.at[1] + dy / left * step,
                                                       shot.at[2] + dz / left * step}
                                           : to;
        const bool reached = next[0] >= aimed.lo[0] && next[0] <= aimed.hi[0] && next[1] >= aimed.lo[1] &&
                             next[1] <= aimed.hi[1] && next[2] >= aimed.lo[2] && next[2] <= aimed.hi[2];
        if (left <= step || shot.speed <= 0 || reached) {
            Combat::Vitals &v = _vitals[shot.target];
            const bool shielded = v.shields > 0;
            if (shot.miss || active(_effects[shot.target].invulnerable)) {
                _shots.erase(_shots.begin() + std::ptrdiff_t(s));
                continue;
            }
            // A reflector sends it back at whoever fired it.
            if (active(_effects[shot.target].reflecting) && shot.shooter >= 0 && size_t(shot.shooter) < count &&
                !_dead[size_t(shot.shooter)] && size_t(shot.shooter) != shot.target) {
                const size_t back = size_t(shot.shooter);
                shot.slot = units[shot.target].slot;
                shot.shooter = int(shot.target);
                shot.target = back;
                continue;
            }
            _roll = _roll * 1664525u + 1013904223u;
            Combat::hit(v, harm(shot.target, shot.damage), shot.crew, float(_roll >> 8) / float(1u << 24));
            if (shot.slot != units[shot.target].slot) {
                _hitAt[shot.target] = double(_last) / 1000;
                // An enemy's hit: a station's "under attack", another's
                // "engaged" (0x46a482).
                if (hostile(shot.slot, units[shot.target].slot))
                    announce(_moves[shot.target] ? "EnemyEngaged" : "BaseUnderAttack", shot.target);
            }
            // The shield glows where it's hit, each shot's its own, while
            // it has shields (0x4e4f24).
            if (shielded)
                _shieldHits.push_back({shot.target, shot.from, double(_last) / 1000,
                                       v.maxShields > 0 ? v.shields / v.maxShields : 0, shot.glow});

            if (!v.alive())
                killed.emplace_back(shot.target, shot.slot);
            _shots.erase(_shots.begin() + std::ptrdiff_t(s));
            continue;
        }
        shot.at = {shot.at[0] + dx / left * step, shot.at[1] + dy / left * step, shot.at[2] + dz / left * step};
        ++s;
    }
    for (const auto &[k, by] : killed)
        if (!_dead[k])
            destroy(k, by);
}

void MissionView::announce(const std::string &event, size_t unit) {
    // Alert Audio off, or a cut scene on, none of it: no voice, no text, no
    // ring and no place kept (0x5a11b0). Said only of the player's own
    // units unless it's Global.
    const Events::Event *e = _events.find(event);
    if (!_alertAudio || !e || unit >= _scene.units().size() || _cine.on())
        return;
    if (!e->global && _scene.units()[unit].slot != _slot)
        return;
    fire(*e, event, unit);
}

void MissionView::fire(const Events::Event &e, const std::string &name, size_t unit) {
    const double now = double(_last) / 1000;
    auto said = _saidAt.find(name);
    if (said != _saidAt.end() && now - said->second < e.interval)
        return;
    _saidAt[name] = now;
    const MapScene::Unit &u = _scene.units()[unit];
    const gfx::Vec3 at = u.middle();
    if (e.saveLocation) {
        _places[2] = _places[1];
        _places[1] = _places[0];
        _places[0] = at;
        _placeCount = std::min(_placeCount + 1, 3);
        _placeCursor = 0;
    }
    // One of its sounds for the unit's race, at random (0x43a1f0).
    Odf def;
    const std::string race = def.load(u.odf + ".odf", odfLoader()) ? "" : text::toLower(def.string("race"));
    auto sounds = e.sounds.find(race);
    const std::vector<std::string> &choices = sounds != e.sounds.end() ? sounds->second : e.sound;
    if (!choices.empty() && _mixer) {
        _roll = _roll * 1664525u + 1013904223u;
        const std::string path = pathByName(choices[(_roll >> 8) % choices.size()]);
        auto sound = std::make_shared<audio::Sound>();
        std::vector<uint8_t> data;
        if (!path.empty() && !_files.read(path, data) && !audio::decodeWav(data, *sound))
            _mixer->play(sound, audio::SoundType::kSpeech);
    }
    // Its ring on the minimap, only for a place inside the map (0x448020).
    const BznMap &map = _scene.map();
    if (e.marker && at[0] >= map.area[0] && at[0] <= map.area[1] && at[2] >= map.area[4] && at[2] <= map.area[5]) {
        Marker m;
        m.x = at[0];
        m.z = at[2];
        m.radius = m.now = e.marker->radius;
        m.shrink = e.marker->shrink;
        m.life = e.marker->time;
        for (size_t k = 0; k < 3; ++k)
            m.colour[k] = uint8_t(std::lround(std::clamp(e.marker->colour[k], 0.0f, 1.0f) * 255));
        _markers.push_back(m);
    }
    if (!e.text.empty())
        pushMessage(e.text);
}

void MissionView::voice(const std::vector<int> &units, Voice slot) {
    // Each unit of the player's, alive, tries; the same slot isn't said
    // again within a second, by any unit, and one not said doesn't renew
    // the second (0x5a1050), so a group's first unit speaks. A key naming
    // no block of events.odf says nothing.
    static constexpr std::array<const char *, kVoices> kKeys = {
        "eventSelect",         "eventAttack",    "eventRedAlert",    "eventYellowAlert", "eventGreenAlert",
        "eventStop",           "eventMove",      "eventRepair",      "eventTransport",   "eventCloakEngage",
        "eventCloakDisengage", "eventStandDown", "eventAcknowledge", "eventCancelBuild"};
    if (!_unitSpeech || _cine.on())
        return;
    constexpr uint64_t kAgain = 1000;
    for (int i : units) {
        if (i < 0 || size_t(i) >= _scene.units().size() || size_t(i) >= _dead.size() || _dead[size_t(i)] ||
            _scene.units()[size_t(i)].slot != _slot || disabled(size_t(i)))
            continue;
        if (slot == _voiceSaid && _last - _voiceAt < kAgain)
            continue;
        Odf def;
        if (def.load(_scene.units()[size_t(i)].odf + ".odf", odfLoader()))
            continue;
        const std::string name = def.string(kKeys[size_t(slot)]);
        const Events::Event *e = name.empty() ? nullptr : _events.find(name);
        if (!e)
            continue;
        fire(*e, name, size_t(i));
        _voiceSaid = slot;
        _voiceAt = _last;
    }
}

void MissionView::pushMessage(const std::string &line) {
    // A seventh pushes the oldest out at once; the countdown starts on the
    // first and again on an overflow (0x4a65c0).
    constexpr size_t kLines = 6;
    constexpr int kScroll = 300; // SCROLL_INTERVAL
    if (_messages.empty() || _messages.size() >= kLines)
        _scrollFrames = kScroll;
    if (_messages.size() >= kLines)
        _messages.pop_front();
    _messages.push_back(line);
}

void MissionView::sendChat() {
    _chatting = false;
    const std::string text = std::exchange(_chat, {});
    // The cheats, the whole line as written, in a game on one machine; one
    // taken isn't said (0x4a62d0, 0x4a3710). Reluva plays on one machine.
    if (text == "kobayashimaru") {
        _cheatWon = true; // the game won at once (0x43d370)
        return;
    }
    if (text == "showmethemoney") {
        if (_resources)
            _resources->dilithium += 2000; // 0x4a375c
        return;
    }
    if (!text.empty())
        pushMessage(playerName() + ": " + text);
}

std::string MissionView::playerName() const {
    for (const Player &p : _players)
        if (p.slot == _slot)
            return p.name;
    return {};
}

const MissionView::BlackHole *MissionView::blackHoleNear(const gfx::Vec3 &at, float reach) const {
    const BlackHole *found = nullptr;
    for (const BlackHole &h : _blackHoles)
        if (distanceOf(h.at, at) < reach)
            found = &h;
    return found;
}

float MissionView::harm(size_t unit, float damage) const {
    // In a campaign the player's units take RTS_CFG.h's EASY_DAMAGE (0.5)
    // on easy and HARD_DAMAGE (2) on hard (0x461cbc); a skirmish is always
    // medium (0x43f803).
    if (!_missionScripts || unit >= _scene.units().size() || _scene.units()[unit].slot != _slot)
        return damage;
    return _difficulty == 1 ? damage * 0.5f : _difficulty == 3 ? damage * 2 : damage;
}

void MissionView::shake(double now, double seconds) {
    // Each frame, every unit within the front, any player's, takes the
    // shockwave's damage give or take its variance, by how far inside the
    // front it is, as a hit (0x515580).
    const std::vector<MapScene::Unit> &units = _scene.units();
    const size_t count = std::min({units.size(), _vitals.size(), _dead.size()});
    std::vector<std::pair<size_t, int>> caught;
    for (const Explosion &e : _explosions) {
        const float radius = e.shockAt(now);
        if (e.damage <= 0 || radius <= 0)
            continue;
        for (size_t j = 0; j < count; ++j) {
            if (_dead[j] || j == e.unit)
                continue;
            const gfx::Vec3 b = units[j].middle();
            const float d = std::hypot(e.at[0] - b[0], e.at[1] - b[1], e.at[2] - b[2]);
            if (d >= radius)
                continue;
            _roll = _roll * 1664525u + 1013904223u;
            const float rolled = e.damage + e.variance * (2 * float(_roll >> 8) / float(1u << 24) - 1);
            _roll = _roll * 1664525u + 1013904223u;
            Combat::hit(_vitals[j], harm(j, rolled * (1 - d / radius) * float(seconds)), e.crew,
                        float(_roll >> 8) / float(1u << 24));
            if (!_vitals[j].alive())
                caught.emplace_back(j, e.by);
        }
    }
    for (const auto &[j, by] : caught)
        if (!_dead[j])
            destroy(j, by);
}

void MissionView::destroy(size_t unit, int by, float selfDestruct) {
    // One a mission's script keeps (CraftCannotDie, its byte 0x678) stays.
    if (_cannotDie.count(unit)) {
        _vitals[unit].destroyed = false;
        _vitals[unit].carry = 0;
        return;
    }
    _dead[unit] = true;
    _explodedAt[unit] = double(_last) / 1000;
    // Counted as the original's debriefing showed: lost by its player, and
    // destroyed in its player's row too, not its killer's, when another's
    // shots did it (two ships killed by the computer's starbase: the
    // player's row 2 and 2, the computer's 0).
    const int slot = _scene.units()[unit].slot;
    const bool ship = unit < _moves.size() && _moves[unit];
    ++(ship ? _tallies[slot].shipsLost : _tallies[slot].stationsLost);
    if (by != slot)
        ++(ship ? _tallies[slot].shipsDestroyed : _tallies[slot].stationsDestroyed);
    // It explodes where it was: its fireball's model (craft.odf's xfirebmd,
    // whose dbName is xplode) at its size; a self-destruct, its
    // selfDestruct's (xselfbal) at the weapon's radius (0x462c50).
    {
        const Odf::Loader loader = odfLoader();
        Odf def;
        Odf fireball;
        const std::string kind = selfDestruct > 0 ? "selfDestruct" : "fireball";
        if (!def.load(_scene.units()[unit].odf + ".odf", loader) && !def.string(kind).empty() &&
            !fireball.load(def.string(kind) + ".odf", loader) && !fireball.string("dbName").empty()) {
            Explosion e;
            e.model = fireball.string("dbName");
            e.at = _scene.units()[unit].middle();
            e.began = double(_last) / 1000;
            e.by = by;
            e.unit = unit;
            // Its shockwave follows, its shockwaveDelay on, out to the
            // shockwave's radiusFactor times the size; only from one bigger
            // than shockwaveMinimum (0x514229): the original's construction
            // ship, about 30, threw none.
            Odf shock;
            const float size = selfDestruct > 0 ? selfDestruct : _scene.units()[unit].radius();
            if (!fireball.string("shockwave").empty() && size > float(fireball.number("shockwaveMinimum")) &&
                !shock.load(fireball.string("shockwave") + ".odf", loader)) {
                e.shockDelay = fireball.number("shockwaveDelay");
                shockInto(e, shock, size);
            }
            _explosions.push_back(e);
        }
    }
    // And breaks up, its pieces flying out.
    _scene.breakUp(unit, double(_last) / 1000);
    _scene.hideUnit(unit);
    // Its officers go back to the count: the original's 4 of 120 became 2
    // as its construction ship went.
    releaseOfficers(unit);
    forget(unit);
}

void MissionView::shockInto(Explosion &e, const Odf &shock, float size) {
    e.shockRate = float(shock.number("rate"));
    e.shockRadius = float(shock.number("radiusFactor")) * size;
    e.shockFade = float(shock.number("fadeFactor"));
    e.shockRays = int(shock.number("rays", 16));
    e.shockTexture = shock.string("texture");
    // Only one with a damageBase over 0.1 hurts (0x5155e5): xselfd's 380,
    // not xshock.
    if (shock.number("damageBase") > 0.1) {
        e.damage = float(shock.number("damageBase"));
        e.variance = float(shock.number("damageVariance"));
        e.crew = {float(shock.number("shieldCrewModifier")), float(shock.number("hullCrewModifier")),
                  float(shock.number("damageThreshold"))};
    }
    // "1.0 0.3 0.0": its three numbers in turn.
    const std::string colour = shock.string("color");
    const char *at = colour.c_str();
    for (size_t k = 0; k < 3 && *at; ++k) {
        char *end = nullptr;
        e.shockColour[k] = std::strtof(at, &end);
        if (end == at)
            break;
        at = end;
    }
}

void MissionView::land(const Combat::Shot &shell) {
    // Its blast, a shockwave of its own (xartil's 160 a second at the
    // centre), at once and blastRadius wide, its shooter's (0x4d2aea).
    Odf shock;
    if (!shell.point || shock.load(shell.blast + ".odf", odfLoader()))
        return;
    Explosion e;
    e.at = *shell.point;
    e.began = double(_last) / 1000;
    e.by = shell.slot;
    e.unit = shell.shooter >= 0 ? size_t(shell.shooter) : std::numeric_limits<size_t>::max();
    shockInto(e, shock, shell.blastRadius);
    _explosions.push_back(e);
}

void MissionView::releaseOfficers(size_t unit) {
    const MapScene::Unit &u = _scene.units()[unit];
    if (Hud::Resources *bank = bankOf(u.slot)) {
        Odf def;
        if (!def.load(u.odf + ".odf", odfLoader()))
            bank->officers = std::max(0, bank->officers - int(def.number("officerCost")));
    }
}

void MissionView::decommission(size_t unit) {
    const std::vector<MapScene::Unit> &units = _scene.units();
    if (unit >= units.size() || _dead[unit] || _decommissioning.count(unit))
        return;
    Decommission d;
    // A ship must go to a repair bay, as its tooltip says; a station begins
    // where it stands.
    if (unit < _moves.size() && _moves[unit]) {
        d.bay = repairStationFor(unit);
        if (!d.bay)
            return;
        _ships[unit].goal = units[*d.bay].at;
        _ships[unit].route.clear();
        _targets[unit] = -1;
        _repairingAt.erase(unit);
    }
    _decommissioning[unit] = d;
    announce(unit < _moves.size() && _moves[unit] ? "ShipDecommission" : "StationDecommission", unit);
}

void MissionView::runDecommissions(double seconds) {
    // RTS_CFG.h's DECONSTRUCT_PERCENT_TIME: the original's starbase, its
    // buildTime 100, came apart in about 30 seconds.
    constexpr double kDeconstructShare = 0.3;
    const std::vector<MapScene::Unit> &units = _scene.units();
    const Odf::Loader loader = odfLoader();
    // One that loses its crew while it's taken apart is destroyed, not left
    // derelict (0x4634bf).
    std::vector<size_t> crewless;
    for (const auto &[unit, d] : _decommissioning)
        if (!_dead[unit] && unit < _vitals.size() && _vitals[unit].derelict())
            crewless.push_back(unit);
    for (size_t unit : crewless)
        destroy(unit, units[unit].slot);
    std::vector<size_t> done;
    for (auto &[unit, d] : _decommissioning) {
        if (_dead[unit] || (d.bay && _dead[*d.bay]))
            continue;
        Odf def;
        if (def.load(units[unit].odf + ".odf", loader))
            continue;
        if (d.left < 0) {
            if (d.bay) {
                const float reach = units[*d.bay].radius() + units[unit].radius() + 60;
                const gfx::Vec3 a = units[unit].middle();
                const gfx::Vec3 b = units[*d.bay].middle();
                if (std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]) > reach) {
                    if (!_ships[unit].goal)
                        _ships[unit].goal = units[*d.bay].at;
                    continue;
                }
                _ships[unit].goal.reset();
                _ships[unit].speed = 0;
            }
            d.left = kDeconstructShare * def.number("buildTime");
        }
        d.left -= seconds;
        if (d.left <= 0)
            done.push_back(unit);
    }
    for (size_t unit : done) {
        // Its decommissionValue, its dilithiumCost unless it says (0x466ab0),
        // and its crew back; its officers and the officers it gave gone. Not
        // lost, as the debriefing counts: the original's starbase wasn't.
        Odf def;
        (void)def.load(units[unit].odf + ".odf", loader);
        if (Hud::Resources *bank = bankOf(units[unit].slot)) {
            bank->dilithium += int(def.number("decommissionValue", def.number("dilithiumCost")));
            bank->crew += int(_vitals[unit].crew);
            bank->officers = std::max(0, bank->officers - int(def.number("officerCost")));
            bank->maxOfficers = std::max(0, bank->maxOfficers - int(def.number("officerGain")));
        }
        _dead[unit] = true;
        _scene.hideUnit(unit);
        forget(unit);
    }
}

void MissionView::forget(size_t unit) {
    // What it was building goes with it: Sto'Vo'Kor's Borg yard, destroyed,
    // finished its cruiser and set it out from where its gone box lies,
    // far under the map, where nothing could reach it and the Borg were
    // never all gone.
    _queues.erase(unit);
    std::erase(_selection, int(unit));
    for (int &t : _targets)
        if (t == int(unit))
            t = -1;
    if (unit < _ships.size()) {
        _ships[unit].goal.reset();
        _ships[unit].speed = 0;
    }
    std::erase_if(_freighters, [unit](const Freighter &f) { return f.unit == unit || f.station == unit; });
    std::erase_if(_sites, [unit](const Site &s) { return s.builder == unit; });
    _decommissioning.erase(unit);
    std::erase_if(_decommissioning, [unit](const auto &d) { return d.second.bay == unit; });
    _boundFor.erase(unit);
    _onward.erase(unit);
    std::erase_if(_passages, [unit](const Passage &p) { return p.unit == unit; });
    freeCells(unit);
    for (size_t i = 0; i < _wormholes.size(); ++i)
        if (_wormholes[i].unit == unit && !_wormholes[i].gone)
            loseWormhole(i);
}

const Movement::Terrain &MissionView::terrain() {
    // A pair once linked stays in the planner's list (0x409770); nothing
    // takes it out.
    if (!_openTerrain.paired)
        _openTerrain.paired =
            std::any_of(_wormholes.begin(), _wormholes.end(), [](const Wormhole &w) { return w.partner >= 0; });
    _terrain.paired = _openTerrain.paired;
    // Destroyed ones too: the program's unmarking (0x409940) asks that a
    // dearer cost be kept, so a station's cells stay at 198 after it's
    // gone. A Line in the Sand's dead turrets' cells were so in its
    // planner's tree from 139 to 253 seconds, and its first Borg force
    // planned its way to the next sensor round them.
    std::vector<size_t> standing;
    for (size_t i = 0; i < _moves.size() && i < _ships.size(); ++i)
        if (!_moves[i])
            standing.push_back(i);
    if (_terrainStations == standing)
        return _terrain;
    // Each standing unit's box at 198, not widened (0x4697c9): the planner
    // goes through a station's cells only at twice the cost of open space,
    // and round it where that's cheaper.
    constexpr int kStationCost = 198;
    _terrain = _openTerrain;
    for (size_t i : standing)
        if (const auto box = _scene.boxOf(_scene.units()[i].odf)) {
            const gfx::Vec3 &at = _ships[i].at;
            _terrain.mark(
                {at[0] + (box->first[0] + box->second[0]) / 2, at[1], at[2] + (box->first[2] + box->second[2]) / 2},
                (box->second[0] - box->first[0]) / 2, (box->second[2] - box->first[2]) / 2, kStationCost);
        }
    _terrainStations = std::move(standing);
    return _terrain;
}

void MissionView::freeCells(size_t unit) {
    // A station's cells come free with it (its destructor, 0x45ef6e): one
    // may be built where it stood, as by Assimilation's dead Klingon mine.
    // Where it stands, not its box's, gone under the map.
    if (unit >= _moves.size() || _moves[unit] || unit >= _ships.size())
        return;
    if (auto f = footprintOf(_scene.units()[unit].odf, _ships[unit].at, 0))
        if (auto it = std::find(_footprints.begin(), _footprints.end(), *f); it != _footprints.end())
            _footprints.erase(it);
}

std::optional<size_t> MissionView::addShip(const std::string &odf, const gfx::Vec3 &at, float heading,
                                           const MapScene::Unit &owner) {
    MapScene::StartUnit unit;
    unit.odf = odf;
    unit.at = at;
    unit.slot = owner.slot;
    unit.colour = owner.colour;
    if (!_scene.addUnit(unit, heading))
        return std::nullopt;
    Odf def;
    const Odf::Loader loader = odfLoader();
    std::optional<Movement::Physics> physics;
    if (!def.load(odf + ".odf", loader) && def.number("enginesHitPoints") > 0)
        physics = Movement::physicsOf(def, loader);
    _moves.push_back(physics.has_value());
    _physics.push_back(physics);
    addFighter(odf);
    Movement::Ship ship;
    ship.at = at;
    ship.heading = heading;
    _ships.push_back(ship);
    return _ships.size() - 1;
}

void MissionView::build(double seconds) {
    // The freighters, each at its nearest moon.
    for (Freighter &f : _freighters) {
        Hud::Resources *bank = f.station < _scene.units().size() ? bankOf(_scene.units()[f.station].slot) : nullptr;
        // Without a crew, it waits (a wreck, as Dark Omens' are).
        if (f.unit >= _ships.size() || f.station >= _ships.size() || _moons.empty() || !bank || disabled(f.unit))
            continue;
        // The nearest with dilithium left; it run dry, the next (0x4d9b20).
        const gfx::Vec3 &station = _ships[f.station].at;
        std::optional<size_t> moon;
        for (size_t m = 0; m < _moons.size(); ++m)
            if ((m >= _moonsLeft.size() || _moonsLeft[m] > 0) &&
                (!moon || std::hypot(_moons[m][0] - station[0], _moons[m][2] - station[2]) <
                              std::hypot(_moons[*moon][0] - station[0], _moons[*moon][2] - station[2])))
                moon = m;
        if (!moon)
            continue;
        const bool moonTaken = std::any_of(_freighters.begin(), _freighters.end(), [&](const Freighter &o) {
            return &o != &f && o.state == Freighter::State::kMining && o.unit < _ships.size() &&
                   std::hypot(_ships[o.unit].at[0] - _moons[*moon][0], _ships[o.unit].at[2] - _moons[*moon][2]) < 200;
        });
        const bool dockTaken = std::any_of(_freighters.begin(), _freighters.end(), [&](const Freighter &o) {
            return &o != &f && o.state == Freighter::State::kUnloading && o.station == f.station;
        });
        const int before = bank->dilithium;
        const Freighter::State stateBefore = f.state;
        const auto [dock, approach] = dockOf(f.station);
        work(f, _ships[f.unit], _moons[*moon], station, dock, approach, bank->dilithium, seconds, moonTaken, dockTaken,
             _physics[f.unit] ? _physics[f.unit]->cornerSpeed : 20,
             1.1f * (_scene.units()[f.station].radius() + _scene.units()[f.unit].radius()),
             _scene.units()[f.unit].radius() + (*moon < _moonSpheres.size() ? _moonSpheres[*moon] : 0));
        // Full, it's sent to its station by the program's move set-up
        // (0x42caa0), its way planned round the planner's dear cells, its
        // moon's among them (0x4505e0): Assimilation's Klingon freighter,
        // full at (9212, 9419), went round the moon's north by (9200,
        // 9450), (9000, 9450), (8900, 9400) and (8650, 9200); full further
        // south, round its south *(confirmed)*.
        if (stateBefore == Freighter::State::kMining && f.state == Freighter::State::kToStation && _ships[f.unit].goal)
            if (std::optional<std::vector<gfx::Vec3>> way =
                    Movement::plan(terrain(), _ships[f.unit].at, *_ships[f.unit].goal)) {
                if (!way->empty())
                    way->pop_back();
                _ships[f.unit].route = std::move(*way);
            }
        const int got = std::max(0, bank->dilithium - before);
        _tallies[_scene.units()[f.station].slot].collected += got;
        if (*moon < _moonsLeft.size() && _moonsLeft[*moon] > 0) {
            _moonsLeft[*moon] = std::max(0.0f, _moonsLeft[*moon] - float(got));
            if (_moonsLeft[*moon] <= 0)
                announce("MoonDepleted", f.unit);
        }
    }
    // The stations: begun, and paid for, when the builder has got there.
    for (size_t i = 0; i < _sites.size();) {
        Site &site = _sites[i];
        const Movement::Ship &ship = _ships[site.builder];
        Hud::Resources *bank = bankOf(_scene.units()[site.builder].slot);
        // There, the place is looked at again; taken meanwhile, the site's
        // given up (0x429dea).
        if (!site.started && !ship.goal && !placeable(site.at, site.footprint, _scene.units()[site.builder].slot)) {
            announce("CantBuildThere", site.builder);
            _sites.erase(_sites.begin() + std::ptrdiff_t(i));
            continue;
        }
        if (!site.started && !ship.goal && bank && pay(*bank, site.order)) {
            site.started = true;
            announce("FacilityConstructionBegin", site.builder);
            _tallies[_scene.units()[site.builder].slot].spent += site.order.dilithium;
        }
        if (site.started)
            site.order.elapsed += seconds;
        if (site.started && site.order.elapsed >= site.order.time) {
            const Site done = site;
            _sites.erase(_sites.begin() + std::ptrdiff_t(i));
            raise(done);
            continue;
        }
        ++i;
    }
    // A ship is paid for as it starts; short, it waits *(inferred: what
    // starts it again wasn't found)*. A derelict builder's systems are off
    // (0x463410), so its work waits for a crew *(inferred)*.
    std::vector<std::pair<size_t, std::string>> done;
    for (auto &[builder, queue] : _queues) {
        if (queue.empty() || disabled(builder))
            continue;
        if (!queue.front().paid) {
            Hud::Resources *bank = builder < _scene.units().size() ? bankOf(_scene.units()[builder].slot) : nullptr;
            Order &o = queue.front();
            if (!bank || !pay(*bank, o)) {
                // Said once of each item short (0x458c70).
                if (bank && !o.unpaid) {
                    o.unpaid = true;
                    announce(bank->dilithium < o.dilithium ? "InsufficientDilithium"
                             : bank->crew < o.crew         ? "InsufficientCrew"
                                                           : "InsufficientOfficers",
                             builder);
                }
                continue;
            }
            queue.front().paid = true;
            announce(o.item.size() > 3 && o.item.find("pod") != std::string::npos ? "ResearchBegin"
                                                                                  : "ShipConstructionBegin",
                     builder);
            _tallies[_scene.units()[builder].slot].spent += queue.front().dilithium;
        }
        queue.front().elapsed += seconds;
        if (queue.front().elapsed >= queue.front().time) {
            done.emplace_back(builder, queue.front().item);
            queue.erase(queue.begin());
        }
    }
    for (const auto &[builder, item] : done)
        launch(builder, item);
}

void MissionView::launch(size_t builder, const std::string &item) {
    if (builder >= _scene.units().size() || (builder < _dead.size() && _dead[builder]))
        return;
    const MapScene::Unit from = _scene.units()[builder];
    // A research station's pod isn't a ship: built, its special weapon is
    // the player's.
    Odf def;
    if (!def.load(item + ".odf", odfLoader()) && text::equalsIgnoreCase(def.string("classLabel"), "pod")) {
        _researched[from.slot].insert(Combat::researchKeyOf(def.string("tooltip")));
        announce("ResearchComplete", builder);
        // Fixed to the station's next free pod node (podHardpoints), as the
        // original's was to one of its arms.
        Odf station;
        if (!station.load(from.odf + ".odf", odfLoader())) {
            const std::vector<std::string> nodes = station.strings("podHardpoints");
            std::vector<std::string> &pods = _podsAt[builder];
            if (pods.size() < nodes.size() && _scene.attachTo(builder, nodes[pods.size()], item))
                pods.push_back(item);
        }
        return;
    }
    // Out of its builder's buildHardpoint (hp01 without), along the node's
    // own z axis (0x45ba30): three of the builder's radii on, as every
    // builder read in Call to Power's memory had it, five yards at 192.2
    // for their 64.1 and the starbase at 303 for its 98 (the code takes
    // twice the radius times an axis 1.5 long). Without the node, where
    // the original's construction ship went.
    gfx::Vec3 to = launchPointOf(from.at);
    gfx::Vec3 at = from.middle();
    at[1] = to[1];
    Odf builderDef;
    if (!builderDef.load(from.odf + ".odf", odfLoader())) {
        const std::string node =
            builderDef.string("buildHardpoint").empty() ? "hp01" : builderDef.string("buildHardpoint");
        if (auto m = _scene.nodeMatrixAt(builder, node)) {
            const gfx::Vec3 axis{(*m)[8], (*m)[9], (*m)[10]};
            const float length = std::hypot(axis[0], axis[1], axis[2]);
            if (length > 1e-6f) {
                at = {(*m)[12], (*m)[13], (*m)[14]};
                const float out = 3 * from.radius() / length;
                to = {at[0] + axis[0] * out, at[1] + axis[1] * out, at[2] + axis[2] * out};
            }
        }
    }
    const float heading = std::atan2(to[0] - at[0], to[2] - at[2]);
    const std::optional<size_t> unit = addShip(item, at, heading, from);
    if (unit)
        ++_tallies[from.slot].shipsCreated;
    if (unit)
        announce("ShipConstructionComplete", builder);
    if (unit && _physics[*unit]) {
        _ships[*unit].goal = to;
        _launching[*unit] = to;
        // Held till it's past the builder's and its own radii, and a tenth
        // more, from the builder's middle, along its heading (0x54d6a3).
        const gfx::Vec3 middle = from.middle();
        const float clear = 1.1f * (from.radius() + _scene.units()[*unit].radius());
        _launchOut[*unit] = {middle[0] + std::sin(heading) * clear, middle[1], middle[2] + std::cos(heading) * clear};
    }
    // A freighter goes to work as the map's do, for its side's nearest
    // mining station, which is where the original's takes its cargo when
    // it wasn't sent to one (0x4d9b20) *(inferred)*.
    if (unit && *unit < _classes.size() && _classes[*unit] == "freighter")
        if (auto station = nearestMiningOf(*unit))
            _freighters.push_back({*unit, *station});
}

std::optional<size_t> MissionView::nearestMiningOf(size_t unit) const {
    const std::vector<MapScene::Unit> &units = _scene.units();
    std::optional<size_t> station;
    float nearest = std::numeric_limits<float>::max();
    for (size_t j = 0; j < units.size() && j < _classes.size(); ++j)
        if (_classes[j] == "mining" && units[j].slot == units[unit].slot && (j >= _dead.size() || !_dead[j])) {
            const float d = std::hypot(units[j].at[0] - units[unit].at[0], units[j].at[2] - units[unit].at[2]);
            if (d < nearest)
                nearest = d, station = j;
        }
    return station;
}

std::vector<std::string> MissionView::ownedOdfs() const {
    // Counted while it's the player's: not once it's gone (0x46a936).
    std::vector<std::string> owned;
    for (size_t i = 0; i < _scene.units().size(); ++i)
        if (_scene.units()[i].slot == _slot && !(i < _dead.size() && _dead[i]))
            owned.push_back(_scene.units()[i].odf);
    return owned;
}

Hud::Minimap MissionView::minimapOf(const BznMap &map, const std::vector<MapScene::Unit> &units,
                                    const std::vector<bool> &moves, const MapScene::Camera &camera, float plane) {
    Hud::Minimap m;
    m.left = map.area[0];
    m.right = map.area[1];
    m.near = map.area[4];
    m.far = map.area[5];
    for (size_t i = 0; i < units.size(); ++i) {
        // In its player's colour: the original's, white (teamcolor.odf's 0.9).
        const gfx::Vec3 c = units[i].colour.value_or(gfx::Vec3{0.9f, 0.9f, 0.9f});
        Hud::Minimap::Mark mark;
        mark.x = units[i].at[0];
        mark.z = units[i].at[2];
        for (size_t k = 0; k < 3; ++k)
            mark.colour[k] = uint8_t(std::lround(std::clamp(c[k], 0.0f, 1.0f) * 255));
        mark.station = i >= moves.size() || !moves[i];
        m.marks.push_back(mark);
    }
    // The screen's corners on the plane the camera looks at: the top edge
    // as the original's, the bottom a pixel or two lower.
    for (const auto &[x, y] : {std::pair{0, 0}, {640, 0}, {640, 480}, {0, 480}})
        if (auto p = MapScene::pointOn(camera, plane, x, y))
            m.view.push_back({(*p)[0], (*p)[2]});
    if (m.view.size() != 4)
        m.view.clear();
    return m;
}

std::vector<Hud::Minimap::Icon> MissionView::mapIconsOf(const BznMap &map, const Odf::Loader &loader) {
    // Each definition's mark (mapIcon), or its patch (mapSprite, mapSize).
    std::map<std::string, Hud::Minimap::Icon> icons;
    std::vector<Hud::Minimap::Icon> out;
    for (const BznMap::Object &o : map.objects) {
        const std::string odf = text::toLower(o.odf);
        auto it = icons.find(odf);
        if (it == icons.end()) {
            Odf def;
            Hud::Minimap::Icon icon;
            if (!def.load(odf + ".odf", loader)) {
                icon.sprite = def.string("mapIcon");
                if (icon.sprite.empty() && !def.string("mapSprite").empty()) {
                    icon.sprite = def.string("mapSprite");
                    icon.size = std::max(1, int(def.number("mapSize", 5)));
                    icon.pattern = text::equalsIgnoreCase(def.string("classLabel"), "nebula_obj");
                }
            }
            it = icons.emplace(odf, icon).first;
        }
        if (!it->second.sprite.empty()) {
            Hud::Minimap::Icon icon = it->second;
            icon.x = o.position[0];
            icon.z = o.position[2];
            out.push_back(icon);
        }
    }
    return out;
}

std::string MissionView::hudRaceOf(const std::string &race) {
    static const std::map<std::string, std::string> kNames = {
        {"fed", "fed"}, {"federation", "fed"}, {"kling", "kli"}, {"klingon", "kli"},
        {"rom", "rom"}, {"romulan", "rom"},    {"borg", "bor"},  {"bor", "bor"}};
    auto it = kNames.find(race);
    return it == kNames.end() ? "fed" : it->second;
}

MissionView::Overview MissionView::startOf(const BznMap &map, int slot) {
    Overview o;
    o.target = {(map.area[0] + map.area[1]) / 2, 0, (map.area[4] + map.area[5]) / 2};
    const std::string name = "Camera_" + std::to_string(slot);
    for (const BznMap::Path &p : map.paths)
        if (p.name == name && !p.points.empty()) {
            o.target = p.points[0];
            break;
        }
    return o;
}

Error MissionView::start(gfx::Renderer3D *renderer, const std::string &map, int slot, int team, uint64_t millis) {
    stop();
    _map = map;
    _millisOffset = 0;
    BznMap parsed;
    std::vector<uint8_t> data;
    if (Error err = _files.read("bzn/" + map, data))
        return err;
    if (Error err = parsed.parse(data))
        return Error::fail(map + ": " + err.message);
    // The map's objects on a team are its units, in play, where the map
    // has them; the player's are team `slot`'s. Of those on none, a ship
    // is one too, neutral: Call to Power's Omega particle, which its
    // tractor beam tows and its goal measures (0x4e1c20). Its Ferengi
    // scavengers and a Jem'Hadar yard elsewhere, on none too, stay scenery
    // *(guessed)*.
    std::vector<MapScene::StartUnit> units;
    const Odf::Loader loader = odfLoader();
    for (size_t i = 0; i < parsed.objects.size(); ++i) {
        const BznMap::Object &o = parsed.objects[i];
        if (o.team < 0)
            continue;
        if (o.team == 0) {
            Odf def;
            if (def.load(o.odf + ".odf", loader) || def.string("classLabel") != "wingman")
                continue;
        }
        MapScene::StartUnit u;
        u.odf = o.odf;
        u.at = o.position;
        u.slot = o.team;
        u.heading = std::atan2(o.transform[6], o.transform[8]);
        u.object = i;
        units.push_back(u);
    }
    Player me;
    me.slot = slot;
    me.race = Combat::raceFileOf(parsed.race);
    if (me.race.empty())
        me.race = "fed";
    me.human = true;
    _players = {me};
    // Each side in the colours its record names: its TeamColor on its
    // ships, its MapColor on the minimap (0x446640, 0x46c0a3); a skirmish
    // sets both from the Game Setup's choice instead (0x43eda8).
    _teamColours.clear();
    _mapColours.clear();
    for (size_t p = 0; p < parsed.players.size(); ++p) {
        _teamColours[int(p)] = MapScene::teamColourAt(parsed.players[p].teamColour, _files.files());
        _mapColours[int(p)] = MapScene::teamColourAt(parsed.players[p].mapColour, _files.files());
    }
    for (MapScene::StartUnit &u : units)
        if (auto it = _teamColours.find(u.slot); it != _teamColours.end())
            u.colour = it->second;
    // A campaign covers the map, shroud and fog both, nothing seen before
    // its first look (0x43f77b).
    MapScene::Cover cover;
    cover.shroud = true;
    cover.fog = true;
    // The player's counters as the map saves them, its officers' limit
    // less what its units take (0x446640); the RTS_CFG.h start
    // (cfgStartingDilithium, cfgStartingCrew) is what the maps hold.
    Hud::Resources start;
    if (size_t(slot) < parsed.players.size()) {
        const BznMap::PlayerStart &saved = parsed.players[size_t(slot)];
        start = {int(saved.dilithium), int(saved.crew), 0, saved.officerLimit};
    }
    if (Error err = play(renderer, parsed, units, cover, start, millis, parsed.techTree))
        return err;
    // The map's limit holds its own units' officerGain already: the
    // original's Sto'Vo'Kor showed 400, the map's, with its starbase there.
    if (_resources)
        _resources->maxOfficers = start.maxOfficers;
    // The computers' freighters on the map work from the start, each for
    // its player's nearest mining station (its cargo goes to its side's
    // nearest, 0x4d9b20); one without crew waits till it has some. The
    // player's wait for an order: in the original A Good Day to Die's and
    // Call to Power's stood idle all game, and Sto'Vo'Kor's mined only
    // once its script's Mine sent it.
    for (size_t i = 0; i < _scene.units().size() && i < _classes.size(); ++i)
        if (_classes[i] == "freighter" && _scene.units()[i].slot != _slot)
            if (auto station = nearestMiningOf(i))
                _freighters.push_back({i, *station});
    // A campaign's every other player, 2 to 8, is the computer's, not
    // thinking till a script turns it on, with no personality but every
    // priority 0 and no build list; its counters the map's (0x430360,
    // 0x418c20, 0x446640). Its stance is never weighed (0x43081c).
    for (int other = 2; other <= 8; ++other) {
        if (other == slot)
            continue;
        Computer c;
        c.slot = other;
        for (const MapScene::StartUnit &u : units)
            if (u.slot == other) {
                Odf def;
                if (!def.load(u.odf + ".odf", odfLoader()))
                    c.race = Combat::raceFileOf(def.string("race"));
                break;
            }
        c.personality = Strategy::bare();
        if (size_t(other) < parsed.players.size()) {
            const BznMap::PlayerStart &saved = parsed.players[size_t(other)];
            c.bank = {int(saved.dilithium), int(saved.crew), 0, saved.officerLimit};
        }
        _computers.push_back(c);
        _teamsOff.insert(other);
    }
    if (team >= 0)
        _scene.build(parsed, units, "", _scene.sightsOf(parsed, {}, team), cover);
    for (const BznMap::Path &p : parsed.paths) {
        _paths.emplace(p.name, p.points);
        if (p.kind == 2)
            _loopPaths.insert(p.name);
    }
    for (const BznMap::Object &o : parsed.objects) {
        _mapObjects.emplace_back(o.label, o.position);
        _mapObjectOdfs.push_back(text::toLower(o.odf));
        Odf def;
        if (!def.load(o.odf + ".odf", odfLoader()) && text::equalsIgnoreCase(def.string("classLabel"), "wormhole_obj"))
            addWormhole(def, std::nullopt, _mapObjects.size() - 1);
    }
    // Its scripts, from the map's [AiMission]: the script's DLL, then the
    // rules' (formats/bzn.md).
    if (parsed.scripts.size() == 2 && text::hasSuffixIgnoreCase(parsed.scripts[0], "S.dsl")) {
        std::vector<uint8_t> script;
        std::vector<uint8_t> rules;
        if (_files.read("missions/" + parsed.scripts[0], script) || _files.read("missions/" + parsed.scripts[1], rules))
            return Error::fail(map + ": its scripts aren't in the install");
        _missionScripts = std::make_unique<MissionScripts>();
        _missionScripts->game = [this](const std::string &name, const MissionScripts::Arguments &args) {
            return scriptCall(name, args);
        };
        _missionScripts->readFile = [this](const std::string &path, std::vector<uint8_t> &data) {
            return _files.read(path, data);
        };
        const std::string name = parsed.scripts[0].substr(0, parsed.scripts[0].size() - 5);
        if (Error err = _missionScripts->load(name, script, rules))
            return Error::fail(map + ": " + err.message);
    }
    return Error::success();
}

Error MissionView::startSkirmish(gfx::Renderer3D *renderer, const std::string &map, const std::vector<Player> &players,
                                 MapScene::Cover cover, const Hud::Resources &start, uint64_t millis, int techLevel) {
    stop();
    _players = players;
    BznMap parsed;
    std::vector<uint8_t> data;
    if (Error err = _files.read("bzn/" + map, data))
        return err;
    if (Error err = parsed.parse(data))
        return Error::fail(map + ": " + err.message);
    // The tech level's tree, not the map's techTreeFile: 0x43ea06 reads
    // techlvl.odf's techfile<level>, tech1.tt failing that, for every player.
    Odf levels;
    const std::string treeFile = levels.load("techlvl.odf", odfLoader())
                                     ? std::string("tech1.tt")
                                     : levels.string("techfile" + std::to_string(techLevel), "tech1.tt");
    std::vector<MapScene::StartUnit> units;
    for (const Player &p : players)
        for (MapScene::StartUnit &u : MapScene::startUnitsOf(parsed, MapScene::standardUnitsOf(p.race, _files.files())))
            if (u.slot == p.slot) {
                u.colour = p.colour;
                units.push_back(u);
            }
    return play(renderer, parsed, units, cover, start, millis, treeFile);
}

Error MissionView::play(gfx::Renderer3D *renderer, const BznMap &parsed, const std::vector<MapScene::StartUnit> &units,
                        MapScene::Cover cover, const Hud::Resources &start, uint64_t millis,
                        const std::string &treeFile) {
    const std::vector<Player> &players = _players;
    _renderer = renderer;
    _scene.attach(renderer);
    _techTree = TechTree{};
    std::vector<uint8_t> tree;
    if (!_files.read(treeFile, tree))
        _techTree.parse(std::string_view(reinterpret_cast<const char *>(tree.data()), tree.size()));
    std::vector<MapScene::StartUnit> mine;
    int slot = 1;
    for (const Player &p : players)
        if (p.human) {
            slot = p.slot;
            for (const MapScene::StartUnit &u : units)
                if (u.slot == p.slot)
                    mine.push_back(u);
        }
    cover.slot = slot;
    _scene.build(parsed, units, "",
                 (cover.shroud || cover.fog) && !mine.empty() ? _scene.sightsOf(parsed, mine, -1)
                                                              : std::vector<MapScene::Sight>{},
                 cover);
    _overview = startOf(parsed, slot);
    _slot = slot;
    // The path planner's terrain, each object marking its square as the
    // program's do (0x4097c0), by RTS_CFG.h's settings: a nebula its
    // effectRadius times NEBULAE_PATHING_SAFETY_COEFFICIENT (1.8) each way
    // at its own pathing_cost, 199 if it says none (0x449934); a black hole impassable, its size times
    // BLACKHOLE_PATHING_SAFETY_COEFFICIENT (1.5) (0x44dd25); a wormhole at 500,
    // its size and 80 (0x451415). The holes' sizes are their models'
    // *(guessed: the program's fields for them aren't named)*. The asteroid
    // fields' and belts' are readBelts's.
    _terrain = Movement::Terrain::over(parsed.area[0], parsed.area[4], parsed.area[1], parsed.area[5]);
    readNebulae(parsed);
    readBelts(parsed);
    _blackHoles.clear();
    for (const BznMap::Object &o : parsed.objects) {
        Odf def;
        if (def.load(o.odf + ".odf", odfLoader()))
            continue;
        const std::string label = text::toLower(def.string("classLabel"));
        auto sizeOf = [this, &o]() {
            const auto box = _scene.boxOf(o.odf);
            return box ? std::hypot(box->second[0] - box->first[0], box->second[2] - box->first[2]) / 2 : 0.0f;
        };
        if (label == "nebula_obj") {
            _terrain.mark(o.position, float(def.number("effectRadius")) * 1.8f,
                          int(def.number("pathing_cost", Movement::Terrain::kCannotEnter - 1)));
        } else if (label == "blackhole_obj") {
            _terrain.mark(o.position, sizeOf() * 1.5f, Movement::Terrain::kImpassable);
            _blackHoles.push_back({o.position, float(def.number("GravityRadius", 50))});
        } else if (label == "wormhole_obj") {
            _terrain.mark(o.position, sizeOf() + 80, 500);
        } else if (label == "scrap") {
            // A moon, its sphere with its glow each way at 198 (0x4505e0):
            // Assimilation's 56.6, its cells from (9050, 9250) to (9250,
            // 9450) in the program's quadtree *(confirmed)*.
            _terrain.mark(o.position, _scene.sphereOf(o.odf), 198);
        }
    }
    _openTerrain = _terrain;
    _terrainStations.reset();
    // The pods there are: what the starting units can build, and what that
    // can, on down. A special weapon a pod gives wants it researched.
    {
        const Odf::Loader podLoader = odfLoader();
        std::set<std::string> seen;
        std::vector<std::string> open;
        for (const MapScene::Unit &u : _scene.units())
            open.push_back(text::toLower(u.odf));
        while (!open.empty()) {
            const std::string odf = open.back();
            open.pop_back();
            if (!seen.insert(odf).second)
                continue;
            Odf def;
            if (def.load(odf + ".odf", podLoader))
                continue;
            if (text::equalsIgnoreCase(def.string("classLabel"), "pod"))
                _pods.insert(Combat::researchKeyOf(def.string("tooltip")));
            for (int i = 0; !def.string("buildItem" + std::to_string(i)).empty(); ++i)
                open.push_back(text::toLower(def.string("buildItem" + std::to_string(i))));
        }
    }
    _mapIcons = mapIconsOf(parsed, odfLoader());
    std::map<std::string, std::optional<Movement::Physics>> physics;
    const Odf::Loader loader = odfLoader();
    for (const MapScene::Unit &u : _scene.units()) {
        auto it = physics.find(u.odf);
        if (it == physics.end()) {
            Odf odf;
            std::optional<Movement::Physics> p;
            if (!odf.load(u.odf + ".odf", loader) && odf.number("enginesHitPoints") > 0)
                p = Movement::physicsOf(odf, loader);
            it = physics.emplace(u.odf, p).first;
        }
        _moves.push_back(it->second.has_value());
        _physics.push_back(it->second);
        addFighter(u.odf);
        // Placed with the map's crew, not its crewCost: Federation 2's
        // starbase with 1500, its maximumCrew, as the original showed.
        // Its shields the map's too: Dark Omens' starbase starts at 2875
        // of 6000, and the original's save had it 3546 at 134 seconds.
        if (u.object && *u.object < parsed.objects.size()) {
            const BznMap::Object &object = parsed.objects[*u.object];
            if (const auto crew = parsed.crewOf(object))
                _vitals.back().crew = *crew;
            if (const auto health = parsed.healthOf(object))
                _vitals.back().shields = std::min(*health, _vitals.back().maxShields);
        }
        Movement::Ship ship;
        ship.at = u.at;
        ship.heading = u.heading;
        _ships.push_back(ship);
    }
    // What a station can't be placed on: the standing units (stations have
    // footprintBuffer 80, from station.odf), and the map's objects by their
    // class, as the program marks its placement grid (0x4097c0): a moon its
    // model's radius about its middle (0x45062b), which gives the
    // original's 3 x 3 cells; a nebula its effectRadius (0x44f410); a
    // black hole half again that (0x44dd6a); a wormhole its radius
    // (0x451468); an asteroid field 75 about each point 75 apart over it
    // (0x433073). Planets and backgrounds mark nothing.
    _footprints.clear();
    _siteBlockers.clear();
    for (size_t i = 0; i < _scene.units().size(); ++i)
        if (!_moves[i])
            if (auto f = footprintOf(_scene.units()[i].odf, _scene.units()[i].at, 0))
                _footprints.push_back(*f);
    _moons.clear();
    _planets.clear();
    _moonsLeft.clear();
    _moonSpheres.clear();
    _saidAt.clear();
    if (std::vector<uint8_t> text; !_files.read("events.odf", text))
        (void)_events.parse(std::string_view(reinterpret_cast<const char *>(text.data()), text.size()));
    // The map's objects that became units are tested where they are now.
    std::set<size_t> unitObjects;
    for (const MapScene::Unit &u : _scene.units())
        if (u.object)
            unitObjects.insert(*u.object);
    for (size_t index = 0; index < parsed.objects.size(); ++index) {
        const BznMap::Object &o = parsed.objects[index];
        Odf def;
        if (def.load(o.odf + ".odf", loader))
            continue;
        const std::string kind = text::toLower(def.string("classLabel"));
        // A model's radius: half its box's diagonal *(guessed: the program
        // copies a sphere's from the model, made it isn't known how)*.
        float radius = 0;
        if (const auto box = _scene.boxOf(o.odf))
            radius = std::hypot(box->second[0] - box->first[0], box->second[1] - box->first[1],
                                box->second[2] - box->first[2]) /
                     2;
        auto mark = [this](float x, float z, float half) {
            Footprint f;
            f.x = x, f.z = z, f.halfX = f.halfZ = half;
            _footprints.push_back(f);
        };
        if (kind == "scrap" || kind == "wormhole_obj")
            mark(o.position[0], o.position[2], radius);
        else if (kind == "nebula_obj")
            mark(o.position[0], o.position[2], float(def.number("effectRadius", 100)));
        else if (kind == "blackhole_obj")
            mark(o.position[0], o.position[2], 1.5f * float(def.number("effectRadius", 100)));
        if (kind == "planet_obj")
            _planets.push_back({o.position[0], o.position[2], radius, float(def.number("crewModifier", 1.2))});
        if (kind != "planet_obj" && kind != "background_obj" && radius > 0 && !unitObjects.count(index))
            _siteBlockers.push_back({o.position[0], o.position[2], radius});
        // The dilithium moons are the map's scrap (mdmoon's classLabel).
        // Each holds its maxHealth of dilithium *(inferred: mdmoon's 20,000)*;
        // an `infinite` one never runs dry, its health left as it is (0x450730).
        if (text::equalsIgnoreCase(def.string("classLabel"), "scrap")) {
            _moons.push_back(o.position);
            _moonSpheres.push_back(_scene.sphereOf(o.odf));
            _moonsLeft.push_back(def.number("infinite") != 0 ? std::numeric_limits<float>::infinity()
                                                             : float(def.number("maxHealth", 20000)));
        }
    }
    for (const gfx::Vec3 &at : _asteroidSquares) {
        Footprint f;
        f.x = at[0], f.z = at[2], f.halfX = f.halfZ = 75;
        _footprints.push_back(f);
    }
    std::vector<std::string> myUnits;
    std::string myRace = "fed";
    for (const Player &p : players)
        if (p.human)
            myRace = p.race;
    for (const MapScene::StartUnit &u : mine)
        myUnits.push_back(u.odf);
    if (_hud.load(_files, hudRaceOf(myRace)))
        _hud = Hud{};
    // The race's music: its track0, track1... until one's missing (0x441ff0).
    Odf raceFile;
    if (!raceFile.load(myRace + ".odf", odfLoader()))
        for (int i = 0; !raceFile.string("track" + std::to_string(i)).empty(); ++i)
            _tracks.push_back(raceFile.string("track" + std::to_string(i)));
    _resources = resourcesOf(start, myUnits, _files.files());
    _crewCarry = 0;
    // The computer players, each with its race's build list and its own
    // counters, starting as the player does.
    _computers.clear();
    _stanceClock = ComputerPlayer::kStanceUpdates / ComputerPlayer::kUpdatesPerSecond;
    for (const Player &p : players) {
        if (p.human)
            continue;
        Computer c;
        c.slot = p.slot;
        c.race = p.race;
        c.stances = p.stances;
        std::vector<std::string> theirs;
        for (const MapScene::StartUnit &u : units)
            if (u.slot == p.slot)
                theirs.push_back(u.odf);
        c.bank = resourcesOf(start, theirs, _files.files());
        // Every player starts as the program starts them (0x4313ca), not
        // with its race's personality (federation.aip...).
        takeStance(c, ComputerPlayer::Stance::kNormal);
        _computers.push_back(c);
    }
    _held.clear();
    _last = millis;
    return Error::success();
}

int MissionView::alertOf(size_t unit) const {
    auto it = _alerts.find(unit);
    return it == _alerts.end() ? kRedAlert : it->second;
}

void MissionView::setAlert(size_t unit, int level) {
    // Yellow or green drops what it was firing at (0x425ad4).
    if (level == kRedAlert)
        _alerts.erase(unit);
    else
        _alerts[unit] = level;
    if (level != kRedAlert && unit < _targets.size()) {
        _targets[unit] = -1;
        _picked.erase(unit);
    }
}

bool MissionView::friendHitNear(size_t unit, double now) const {
    // In a square 400 either way about it: a craft of its side or an ally
    // its player sees, hit by another player's in the last second (0x428a30,
    // 0x46a250, 0x46a670); the program looks in the cells of its unit grid
    // that the square covers *(inferred: taken here as the square itself)*.
    const std::vector<MapScene::Unit> &units = _scene.units();
    const int slot = units[unit].slot;
    for (const auto &[other, at] : _hitAt) {
        if (now - at >= 1 || other >= units.size() || _dead[other] ||
            std::abs(units[other].at[0] - units[unit].at[0]) > 400 ||
            std::abs(units[other].at[2] - units[unit].at[2]) > 400)
            continue;
        if ((units[other].slot == slot || stanceOf(slot, looksLike(other)) == 2) && seenBy(other, slot))
            return true;
    }
    return false;
}

void MissionView::runAlerts() {
    const std::vector<MapScene::Unit> &units = _scene.units();
    const double now = double(_last) / 1000;
    // A computer's ship standing hunts once its alert on red has taken an
    // enemy, or, on red or yellow, a friend of its within 400 (itself too)
    // is hit, held by the script or not (0x428ba0, 0x428c80, 0x428d8f):
    // the program's second wave in A Line in the Sand, out of the wormhole,
    // goes at the turrets by the far mouth before it is let go, and its
    // `attack_force3`, stopped by the turret that guards Sensor5, goes at it
    // as one when a passing friend is fired on.
    for (size_t i = 0; i < units.size() && i < _ships.size() && i < _canAttack.size(); ++i) {
        const int alert = alertOf(i);
        if (_dead[i] || !_moves[i] || !_canAttack[i] || _ships[i].goal || alert == kGreenAlert ||
            _scriptOrders.count(i) || _searching.count(i) || _specialOrders.count(i) || held(i) || inWormholeQueue(i) ||
            std::none_of(_computers.begin(), _computers.end(),
                         [&](const Computer &c) { return c.slot == units[i].slot; }))
            continue;
        if (!(alert == kRedAlert && _targets[i] >= 0 && _picked.count(i)) && !friendHitNear(i, now))
            continue;
        ScriptOrder hunt;
        hunt.kind = ScriptOrder::Kind::kHunt;
        hunt.byComputer = true;
        _scriptOrders[i] = hunt;
    }
    // A green ship standing still, it or a friend within 400 hit in the
    // last second, goes to the nearest shipyard of its player's, if there
    // is one (0x428ba0, 0x428d31); next to it *(guessed: its ring's half
    // and 50 short of its middle)*.
    for (const auto &[unit, level] : _alerts) {
        if (level != kGreenAlert || unit >= _ships.size() || _dead[unit] || !_moves[unit] || _ships[unit].goal ||
            _scripted.count(unit) || !friendHitNear(unit, now))
            continue;
        int best = -1;
        float bestDistance = std::numeric_limits<float>::max();
        for (size_t i = 0; i < units.size(); ++i)
            if (!_dead[i] && _classes[i] == "shipyard" && units[i].slot == units[unit].slot) {
                const float d = std::hypot(units[i].at[0] - _ships[unit].at[0], units[i].at[2] - _ships[unit].at[2]);
                if (d < bestDistance)
                    best = int(i), bestDistance = d;
            }
        if (best < 0)
            continue;
        const gfx::Vec3 yard = units[size_t(best)].at;
        const float off = ringHalfOf(units[size_t(best)]) + 50;
        const float d = std::max(bestDistance, 1.0f);
        _ships[unit].goal = gfx::Vec3{yard[0] + (_ships[unit].at[0] - yard[0]) / d * off, Movement::kPlane,
                                      yard[2] + (_ships[unit].at[2] - yard[2]) / d * off};
        _ships[unit].route.clear();
        _ships[unit].waiting = Movement::kSetOff;
    }
}

int MissionView::unitAt(const std::vector<MapScene::Unit> &units, const gfx::Mat4 &viewProj,
                        const MapScene::Camera &camera, int x, int y, const std::vector<bool> *passed) {
    int best = -1;
    float bestDistance = 0;
    // Right, in the game's left-handed coordinates: up × forward.
    const gfx::Vec3 &u = camera.up;
    const gfx::Vec3 &f = camera.forward;
    const gfx::Vec3 right{u[1] * f[2] - u[2] * f[1], u[2] * f[0] - u[0] * f[2], u[0] * f[1] - u[1] * f[0]};
    for (size_t i = 0; i < units.size(); ++i) {
        if (passed && i < passed->size() && (*passed)[i])
            continue;
        const gfx::Vec3 middle = units[i].middle();
        const float r = units[i].radius();
        const auto at = MapScene::project(viewProj, middle);
        const auto edge =
            MapScene::project(viewProj, {middle[0] + right[0] * r, middle[1] + right[1] * r, middle[2] + right[2] * r});
        if (!at || !edge)
            continue;
        const float reach = std::abs((*edge)[0] - (*at)[0]);
        const float dx = float(x) + 0.5f - (*at)[0];
        const float dy = float(y) + 0.5f - (*at)[1];
        const float distance = std::sqrt(dx * dx + dy * dy);
        if (distance <= reach && (best < 0 || distance < bestDistance)) {
            best = int(i);
            bestDistance = distance;
        }
    }
    return best;
}

gfx::Vec3 MissionView::ringMiddleOf(const MapScene::Unit &unit) {
    return {unit.at[0], kRingHeight, unit.at[2]};
}

gfx::Vec3 MissionView::liftOf(size_t unit) const {
    if (unit >= _scene.units().size())
        return {};
    const MapScene::Unit &u = _scene.units()[unit];
    const gfx::Vec3 middle = u.sphereAt();
    return {middle[0] - u.at[0], middle[1] - u.at[1], middle[2] - u.at[2]};
}

float MissionView::ringHalfOf(const MapScene::Unit &unit) {
    // Its box's half diagonal across: 52.6 for the starbase, 27.3 for a
    // construction ship (their draws placed back in the world).
    return std::hypot((unit.hi[0] - unit.lo[0]) / 2, (unit.hi[2] - unit.lo[2]) / 2);
}

std::array<int, 3> MissionView::healthBarOf(const MapScene::Unit &unit, const gfx::Mat4 &viewProj) {
    // Across the box as it falls on the screen, all eight corners, and a
    // little above its top: the starbase's bar spans 381 to 490 where its
    // box does 381.4 to 489.4, its top 6 above the box's 110.4.
    float left = 1e9f;
    float right = -1e9f;
    float top = 1e9f;
    for (int c = 0; c < 8; ++c) {
        const gfx::Vec3 corner{(c & 1) ? unit.hi[0] : unit.lo[0], (c & 2) ? unit.hi[1] : unit.lo[1],
                               (c & 4) ? unit.hi[2] : unit.lo[2]};
        const auto at = MapScene::project(viewProj, corner);
        if (!at)
            return {0, 0, 0};
        left = std::min(left, (*at)[0]);
        right = std::max(right, (*at)[0]);
        top = std::min(top, (*at)[1]);
    }
    return {int(std::floor(left)), int(std::floor(top)) - kBarAbove, int(std::ceil(right) - std::floor(left))};
}

MapScene::Camera MissionView::camera() const {
    if (auto cut = _cine.camera())
        return *cut;
    return MapScene::overviewOf(_overview.target, _overview.height, _overview.turn);
}

void MissionView::makeRing() {
    if (!_renderer || _ringMesh)
        return;
    // Gshadow.tga, the game's selection ring, as the original's memory has
    // the texture its draw used.
    image::Image picture;
    std::vector<uint8_t> data;
    if (_files.read("Textures/RGB/Gshadow.tga", data) || image::decode(data, picture) || picture.w <= 0)
        return;
    gfx::TextureParams params;
    params.clamp = true;
    if (_renderer->createTexture(picture.w, picture.h, picture.rgba.data(), params, _ringTexture))
        _ringTexture = 0;
    // A unit square on the plane, its texture turned a quarter, as the
    // draw's corners have it.
    std::vector<gfx::Vertex> corners(4);
    const float xs[4] = {1, 1, -1, -1};
    const float zs[4] = {1, -1, -1, 1};
    const float us[4] = {0, 1, 1, 0};
    const float vs[4] = {0, 0, 1, 1};
    for (size_t i = 0; i < 4; ++i) {
        gfx::Vertex &v = corners[i];
        v = gfx::Vertex{};
        v.pos[0] = xs[i], v.pos[2] = zs[i];
        v.normal[1] = 1;
        v.uv[0] = us[i], v.uv[1] = vs[i];
        std::fill(std::begin(v.color), std::end(v.color), uint8_t(255));
    }
    if (_renderer->createMesh(corners, {0, 1, 2, 0, 2, 3}, _ringMesh))
        _ringMesh = 0;
}

void MissionView::drawEffects(double now) {
    // The glow, Xshldx01.SOD, for its shot's shieldDuration; its texture's
    // tex4x4 flip-book runs 16 frames in half a second (tex_anim.spr), over
    // again *(inferred)* while it lasts.
    constexpr double kGlowFrame = 0.5 / 16;
    std::erase_if(_shieldHits, [&](const ShieldHit &h) { return now - h.at >= h.lasts || _dead[h.unit]; });
    for (const ShieldHit &h : _shieldHits)
        // Green full to red empty, as the info panel's shield bar: (215,
        // 40, 0) the original's at a sixth.
        _scene.drawShieldHit(h.unit, h.from, int((now - h.at) / kGlowFrame) % 16, {1 - h.left, h.left, 0}, "xshldx01");
    // A unit with a shield generator that's off, not derelict nor
    // cloaked, glows white all over (0x4635f8).
    for (size_t i = 0; i < _vitals.size() && i < _dead.size(); ++i) {
        const Combat::Vitals &v = _vitals[i];
        const Combat::SystemState &generator = v.systems[Combat::kShieldGenerator];
        if (!_dead[i] && generator.maxHitPoints > 0 && !generator.working() && !v.derelict() &&
            !(i < _cloaked.size() && _cloaked[i]) && _scene.shown(i))
            _scene.drawShieldDown(i, now);
    }
    // The explosion's sprites are drawn for 1.1 to 1.5 seconds (their
    // "draw" animations); it ends with the last.
    constexpr double kExplosion = 1.5;
    std::erase_if(_explosions, [&](const Explosion &e) {
        const double shock = e.shockRate > 0 ? e.shockDelay + e.shockRadius / (2 * e.shockRate) : 0;
        return now - e.began >= std::max(kExplosion, shock);
    });
    for (const Explosion &e : _explosions) {
        if (now - e.began < kExplosion && !e.model.empty())
            _scene.drawEffect(e.model, e.at, now - e.began);
        const float radius = e.shockAt(now);
        if (radius <= 0)
            continue;
        // Past its fadeFactor of the way, a third of its colour, down to
        // none at the end (0x51587c).
        const float fadeFrom = e.shockFade * e.shockRadius;
        const float bright =
            radius <= fadeFrom ? 1.0f : (e.shockRadius - radius) / (3 * (1 - e.shockFade) * e.shockRadius);
        _scene.drawShockwave(e.at, radius, e.shockRays, e.shockTexture,
                             {e.shockColour[0] * bright, e.shockColour[1] * bright, e.shockColour[2] * bright});
    }
    _scene.drawDebris(now);
    for (const Mine &m : _mines)
        _scene.drawEffect(m.special.model, m.at, now);
}

void MissionView::makeShotMesh() {
    if (!_renderer || _shotMesh)
        return;
    std::vector<gfx::Vertex> corners(4);
    const float xs[4] = {-1, 0, 0, -1};
    const float ys[4] = {-1, -1, 1, 1};
    const float us[4] = {0, 1, 1, 0};
    const float vs[4] = {0, 0, 1, 1};
    for (size_t i = 0; i < 4; ++i) {
        corners[i] = gfx::Vertex{};
        corners[i].pos[0] = xs[i], corners[i].pos[1] = ys[i];
        corners[i].uv[0] = us[i], corners[i].uv[1] = vs[i];
        std::fill(std::begin(corners[i].color), std::end(corners[i].color), uint8_t(255));
    }
    if (_renderer->createMesh(corners, {0, 1, 2, 0, 2, 3}, _shotMesh))
        _shotMesh = 0;
}

void MissionView::drawShots(const MapScene::Camera &view) {
    if (!_renderer || _shots.empty())
        return;
    makeShotMesh();
    if (!_shotMesh)
        return;
    // The ordnance's Length and Radius: the starbase's pulses' 50 and 8.
    constexpr float kLength = 50;
    constexpr float kRadius = 8;
    for (const Combat::Shot &shot : _shots) {
        auto look = _shotLooks.find(shot.sprite);
        if (look == _shotLooks.end()) {
            gfx::TextureId texture = 0;
            std::array<float, 4> rect{0, 0, 1, 1};
            if (const SpriteTable::Sprite *s = _hud.findSprite(shot.sprite)) {
                image::Image picture;
                std::vector<uint8_t> data;
                if (!_files.read("Textures/RGB/" + s->texture + ".tga", data) && !image::decode(data, picture) &&
                    picture.w > 0) {
                    gfx::TextureParams params;
                    params.clamp = true;
                    if (_renderer->createTexture(picture.w, picture.h, picture.rgba.data(), params, texture))
                        texture = 0;
                    const double rw = s->referenceWidth > 0 ? s->referenceWidth : picture.w;
                    const double rh = s->referenceHeight > 0 ? s->referenceHeight : picture.h;
                    rect = {float(s->u / rw), float(s->v / rh), float((s->u + s->w) / rw), float((s->v + s->h) / rh)};
                }
            }
            look = _shotLooks.emplace(shot.sprite, std::pair{texture, rect}).first;
        }
        if (!look->second.first || shot.target >= _scene.units().size())
            continue;
        // Along its way, turned to face the camera.
        const gfx::Vec3 to = _scene.units()[shot.target].middle();
        gfx::Vec3 d{to[0] - shot.at[0], to[1] - shot.at[1], to[2] - shot.at[2]};
        const float dl = std::max(1e-3f, std::hypot(d[0], d[1], d[2]));
        for (float &c : d)
            c /= dl;
        const gfx::Vec3 v{view.eye[0] - shot.at[0], view.eye[1] - shot.at[1], view.eye[2] - shot.at[2]};
        gfx::Vec3 side{d[1] * v[2] - d[2] * v[1], d[2] * v[0] - d[0] * v[2], d[0] * v[1] - d[1] * v[0]};
        const float sl = std::max(1e-3f, std::hypot(side[0], side[1], side[2]));
        for (float &c : side)
            c /= sl;
        gfx::DrawCall call;
        call.mesh = _shotMesh;
        call.indexCount = 6;
        call.model = gfx::identity();
        for (size_t k = 0; k < 3; ++k) {
            call.model[k] = d[k] * kLength;
            call.model[4 + k] = side[k] * kRadius;
            call.model[12 + k] = shot.at[k];
        }
        call.texture = look->second.first;
        // The sprite's rectangle of its texture: u0 + u (u1 - u0), and v so.
        const std::array<float, 4> &r = look->second.second;
        call.preRow0 = {r[2] - r[0], 0, r[0]};
        call.preRow1 = {0, r[3] - r[1], r[1]};
        call.state.cull = gfx::Cull::kNone;
        call.state.src = gfx::Blend::kOne;
        call.state.dst = gfx::Blend::kOne;
        call.state.depthWrite = false;
        _renderer->draw(call);
    }
}

void MissionView::drawBillboards(const MapScene::Camera &view, double now) {
    if (!_renderer)
        return;
    std::set<size_t> on = _billboards;
    for (const auto &[from, to] : _transportTo)
        on.insert({from, to});
    if (on.empty())
        return;
    // Its texture, as a shot's; a 4 x 4 sheet of 32 frames a second, round
    // and round (weapon.spr's @anim=tex4x4: 16 over 0.5 seconds).
    auto look = _shotLooks.find("xtransport");
    if (look == _shotLooks.end()) {
        gfx::TextureId texture = 0;
        std::array<float, 4> rect{0, 0, 1, 1};
        if (const SpriteTable::Sprite *s = _hud.findSprite("xtransport")) {
            image::Image picture;
            std::vector<uint8_t> data;
            if (!_files.read("Textures/RGB/" + s->texture + ".tga", data) && !image::decode(data, picture) &&
                picture.w > 0) {
                gfx::TextureParams params;
                params.clamp = true;
                if (_renderer->createTexture(picture.w, picture.h, picture.rgba.data(), params, texture))
                    texture = 0;
                rect = {float(s->u / picture.w), float(s->v / picture.h), float((s->u + s->w) / picture.w),
                        float((s->v + s->h) / picture.h)};
            }
        }
        look = _shotLooks.emplace("xtransport", std::pair{texture, rect}).first;
    }
    makeShotMesh();
    if (!look->second.first || !_shotMesh)
        return;
    const int frame = int(std::fmod(now, 0.5) / 0.5 * 16) % 16;
    const std::array<float, 4> &cell = look->second.second;
    const float cw = cell[2] - cell[0];
    const float ch = cell[3] - cell[1];
    const float u0 = cell[0] + float(frame % 4) * cw;
    const float v0 = cell[1] + float(frame / 4) * ch;
    // The camera's right and up, for a square facing it.
    const gfx::Vec3 &f = view.forward;
    const gfx::Vec3 &up = view.up;
    gfx::Vec3 right{up[1] * f[2] - up[2] * f[1], up[2] * f[0] - up[0] * f[2], up[0] * f[1] - up[1] * f[0]};
    const float rl = std::max(1e-3f, std::hypot(right[0], right[1], right[2]));
    for (float &c : right)
        c /= rl;
    const std::vector<MapScene::Unit> &units = _scene.units();
    for (size_t unit : on) {
        if (unit >= units.size() || _dead[unit] || !_scene.shown(unit))
            continue;
        // Its radius each side, moved that far towards the camera (0x5829c0).
        const float r = units[unit].radius();
        gfx::Vec3 centre = units[unit].middle();
        gfx::Vec3 toEye{view.eye[0] - centre[0], view.eye[1] - centre[1], view.eye[2] - centre[2]};
        const float el = std::max(1e-3f, std::hypot(toEye[0], toEye[1], toEye[2]));
        for (size_t k = 0; k < 3; ++k)
            centre[k] += toEye[k] / el * r;
        gfx::DrawCall call;
        call.mesh = _shotMesh;
        call.indexCount = 6;
        call.model = gfx::identity();
        for (size_t k = 0; k < 3; ++k) {
            call.model[k] = right[k] * 2 * r;
            call.model[4 + k] = up[k] * r;
            call.model[12 + k] = centre[k] + right[k] * r;
        }
        call.texture = look->second.first;
        call.preRow0 = {cw, 0, u0};
        call.preRow1 = {0, ch, v0};
        call.state.cull = gfx::Cull::kNone;
        call.state.src = gfx::Blend::kOne;
        call.state.dst = gfx::Blend::kOne;
        call.state.depthWrite = false;
        _renderer->draw(call);
    }
}

void MissionView::makeCells() {
    if (!_renderer || _cellMesh)
        return;
    // The program makes its cells' texture itself; these are like its
    // frames: a taken cell's outline in yellow; a station's square as a
    // thick frame broken in the middle of each side, green where it can go
    // and red where it can't; added on.
    constexpr int kTexels = 32;
    std::vector<uint8_t> taken(size_t(kTexels * kTexels) * 4, 0);
    std::vector<uint8_t> open(size_t(kTexels * kTexels) * 4, 0);
    std::vector<uint8_t> shut(size_t(kTexels * kTexels) * 4, 0);
    for (int y = 0; y < kTexels; ++y)
        for (int x = 0; x < kTexels; ++x) {
            const bool edge = x == 0 || y == 0 || x == kTexels - 1 || y == kTexels - 1;
            const int in = std::min(std::min(x, y), std::min(kTexels - 1 - x, kTexels - 1 - y));
            const bool middle = std::abs(x - kTexels / 2) < 2 || std::abs(y - kTexels / 2) < 2;
            const bool frame = in < 3 && !middle;
            uint8_t *t = &taken[size_t(y * kTexels + x) * 4];
            uint8_t *f = &open[size_t(y * kTexels + x) * 4];
            uint8_t *b = &shut[size_t(y * kTexels + x) * 4];
            if (edge)
                t[0] = 230, t[1] = 180, t[2] = 40;
            if (frame)
                f[1] = 230, b[0] = 230;
            t[3] = f[3] = b[3] = 255;
        }
    gfx::TextureParams params;
    params.clamp = true;
    if (_renderer->createTexture(kTexels, kTexels, taken.data(), params, _cellTaken))
        _cellTaken = 0;
    if (_renderer->createTexture(kTexels, kTexels, open.data(), params, _cellFree))
        _cellFree = 0;
    if (_renderer->createTexture(kTexels, kTexels, shut.data(), params, _cellBlocked))
        _cellBlocked = 0;
    // A cell: the unit square from its corner, on the plane.
    std::vector<gfx::Vertex> corners(4);
    const float xs[4] = {0, 1, 1, 0};
    const float zs[4] = {0, 0, 1, 1};
    for (size_t i = 0; i < 4; ++i) {
        gfx::Vertex &v = corners[i];
        v = gfx::Vertex{};
        v.pos[0] = xs[i], v.pos[2] = zs[i];
        v.normal[1] = 1;
        v.uv[0] = xs[i], v.uv[1] = zs[i];
        std::fill(std::begin(v.color), std::end(v.color), uint8_t(255));
    }
    if (_renderer->createMesh(corners, {0, 1, 2, 0, 2, 3}, _cellMesh))
        _cellMesh = 0;
    _shotMesh = 0;
    _shotLooks.clear();
}

void MissionView::drawPlacement(const MapScene::Camera &view) {
    if (!_placing || _selection.size() != 1 || size_t(_selection.front()) >= _ships.size() ||
        _hud.covers(_mouseX, _mouseY))
        return;
    const auto at = MapScene::pointOn(view, _ships[size_t(_selection.front())].at[1], _mouseX, _mouseY);
    if (!at)
        return;
    _scene.drawModelAt(*_placing, *at);
    makeCells();
    if (!_cellMesh || !_cellTaken || !_cellFree)
        return;
    const auto &taken = takenCells();
    const auto site =
        siteCellsOf(gfx::Vec3{(*at)[0] - _scene.map().area[0], 0, (*at)[2] - _scene.map().area[4]}, _placingFootprint);
    auto cell = [this](const std::pair<int, int> &c, int across, gfx::TextureId texture) {
        gfx::DrawCall d;
        d.mesh = _cellMesh;
        d.indexCount = 6;
        d.model = gfx::identity();
        d.model[0] = d.model[10] = 50.0f * float(across);
        d.model[12] = _scene.map().area[0] + float(c.first) * 50;
        d.model[14] = _scene.map().area[4] + float(c.second) * 50;
        d.texture = texture;
        d.state.cull = gfx::Cull::kNone;
        d.state.src = gfx::Blend::kOne;
        d.state.dst = gfx::Blend::kOne;
        d.state.depthWrite = false;
        _renderer->draw(d);
    };
    // On the plane y = 0, as the original's.
    for (const auto &c : taken)
        cell(c, 1, _cellTaken);
    // The station's own cells, one frame over them all: green where it can
    // go, red where it can't.
    const int across = int(std::lround(std::sqrt(double(site.size()))));
    cell(site.front(), across, placeable(*at, _placingFootprint, _slot) ? _cellFree : _cellBlocked);
}

void MissionView::stop() {
    if (_renderer) {
        if (_cellMesh)
            _renderer->destroyMesh(_cellMesh);
        if (_shotMesh)
            _renderer->destroyMesh(_shotMesh);
        for (const auto &[name, look] : _shotLooks)
            if (look.first)
                _renderer->destroyTexture(look.first);
        for (const gfx::TextureId t : {_cellTaken, _cellFree, _cellBlocked})
            if (t)
                _renderer->destroyTexture(t);
        if (_ringMesh)
            _renderer->destroyMesh(_ringMesh);
        if (_ringTexture)
            _renderer->destroyTexture(_ringTexture);
    }
    _ringMesh = 0;
    _ringTexture = 0;
    _cellMesh = 0;
    _cellTaken = _cellFree = _cellBlocked = 0;
    _selection.clear();
    _displayed.clear();
    _queues.clear();
    _building = false;
    _ordering = false;
    _placing.reset();
    _sites.clear();
    _footprints.clear();
    _moons.clear();
    _planets.clear();
    _moonsLeft.clear();
    _moonSpheres.clear();
    _freighters.clear();
    _docks.clear();
    _moves.clear();
    _physics.clear();
    _ships.clear();
    _vitals.clear();
    _classes.clear();
    _scans.clear();
    _aimsAtPlaces.clear();
    _damagedScans.clear();
    _avoidanceClasses.clear();
    _avoidMe.clear();
    _attackPowers.clear();
    _intrinsicValues.clear();
    _scouts.clear();
    _canAttack.clear();
    _atWill.clear();
    _computers.clear();
    _weapons.clear();
    _targets.clear();
    _chasing.clear();
    _paces.clear();
    _going.clear();
    _specials.clear();
    _cloaked.clear();
    _cloakedWith.clear();
    _effects.clear();
    _fields.clear();
    _expiresAt.clear();
    _takenOver.clear();
    _spies.clear();
    _transporting = false;
    _transportTo.clear();
    _nextParty.clear();
    _parties.clear();
    _repairingAt.clear();
    _decommissioning.clear();
    _terrain = {};
    _openTerrain = {};
    _terrainStations.reset();
    _missionScripts.reset();
    _scriptFault.clear();
    _paths.clear();
    _mapObjects.clear();
    _mapObjectOdfs.clear();
    _wormholes.clear();
    _waitingWormhole = -1;
    _boundFor.clear();
    _onward.clear();
    _passages.clear();
    _scripted.clear();
    _picked.clear();
    _gotoObjects.clear();
    _avoiding = true;
    _markers.clear();
    // The places and every event's last time forgotten at a mission's start (0x43a090).
    _placeCount = _placeCursor = 0;
    _saidAt.clear();
    _messages.clear();
    _chatting = false;
    _chat.clear();
    _cheatWon = false;
    _voiceSaid = kVoices;
    _voiceAt = 0;
    _fightCentres.clear();
    _duels.clear();
    _flags.clear();
    _nextFlag = 1;
    _relations.clear();
    _perceived.clear();
    _hitAt.clear();
    _scriptOrders.clear();
    _searching.clear();
    _loopPaths.clear();
    _teamsOff.clear();
    _atWillSides.clear();
    _wormholeTravel.clear();
    _paused = false;
    _allyAttacks.clear();
    _explodedAt.clear();
    _conduits.clear();
    _alerts.clear();
    _teamColours.clear();
    _mapColours.clear();
    _billboards.clear();
    _credits.reset();
    _jumps.clear();
    _scriptPasses = 0;
    _cannotDie.clear();
    _missionEnd.reset();
    for (const auto &[id, voice] : _voices)
        if (_mixer && voice.handle != audio::kNoSound)
            _mixer->stop(voice.handle);
    _voices.clear();
    _nextVoice = 0;
    _overlayTexts.clear();
    _nextOverlayText = 0;
    _objectives.clear();
    _objectivesFile.clear();
    _objectivesShown = false;
    stopMusic();
    stopBridgeMovie();
    _bridgeMovie.reset();
    _bridgeType = 0;
    _bridgeShown = _bridgeOnScreen = false;
    _tracks.clear();
    _lastTrack = -1;
    _jukeboxUpdates = 0;
    _cine = Cineractive{};
    _gridShown = true;
    _warpSpeeds.clear();
    _recrewing.clear();
    _poolCarry.clear();
    _revealedTo.clear();
    _selfDestructAt.clear();
    _cineUnit = -1;
    _cineUntil = 0;
    _holds.clear();
    _pods.clear();
    _researched.clear();
    _podsAt.clear();
    _arming.clear();
    _mines.clear();
    _dead.clear();
    _shots.clear();
    _shieldHits.clear();
    _explosions.clear();
    _players.clear();
    _tallies.clear();
    _surrendered = false;
    _settledAt.reset();
    _menuWanted = false;
    _targeting = false;
    _slot = -1;
    _dragging = false;
    _hover = -1;
    _scene.attach(nullptr);
    _renderer = nullptr;
}

void MissionView::handleEvent(const Event &ev) {
    if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
        _mouseX = ev.mouseX;
        _mouseY = ev.mouseY;
    }
    // The objectives box's OK puts it away (0x49a620); the rest of it
    // takes clicks.
    if (_objectivesShown && ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft &&
        _hud.objectivesCover(ev.mouseX, ev.mouseY)) {
        if (_hud.objectivesOkAt(ev.mouseX, ev.mouseY))
            _objectivesShown = false;
        return;
    }
    // The chat line takes the keyboard: Enter sends it, Esc only empties
    // it (0x4fae20); Enter opens it (Input.map's chat, 0x46ec9e).
    const bool keyDown = ev.type == EventType::kKeyDown;
    if (_chatting) {
        // The entry holds 279 characters (0x4fabbd).
        constexpr size_t kLongest = 279;
        if (ev.type == EventType::kTextInput)
            _chat = (_chat + ev.text).substr(0, kLongest);
        else if (keyDown && ev.key == key::kBackspace && !_chat.empty())
            _chat.pop_back();
        else if (keyDown && ev.key == key::kEscape)
            _chat.clear();
        else if (keyDown && ev.key == key::kReturn)
            sendChat();
        if (ev.type == EventType::kTextInput || keyDown || ev.type == EventType::kKeyUp)
            return;
    } else if (keyDown && ev.key == key::kReturn && ev.mods == 0 && !_cine.on()) {
        _chatting = true;
        _chat.clear();
        return;
    }
    // A cut scene takes the input: Space votes to skip it (Input.map's
    // switch_camera_shot, 0x4a49ca); Esc still opens the menu.
    if (_cine.on() && !(ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
        if (ev.type == EventType::kKeyDown && ev.key == key::kSpace)
            _cine.skip();
        return;
    }
    // Space (switch_camera_shot): the camera's look-at to the next place
    // kept, newest first, a cut keeping its distance and angles (0x4755a0).
    if (ev.type == EventType::kKeyDown && ev.key == key::kSpace && ev.mods == 0) {
        if (_placeCount > 0) {
            const int i = _placeCursor >= _placeCount ? 0 : _placeCursor;
            _placeCursor = i + 1;
            _overview.target[0] = _places[size_t(i)][0];
            _overview.target[2] = _places[size_t(i)][2];
        }
        return;
    }
    if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && _hud.covers(ev.mouseX, ev.mouseY)) {
        // On the minimap, the camera goes there; on the control panel, its
        // button.
        const BznMap &map = _scene.map();
        if (auto at = _hud.minimapPointAt(ev.mouseX, ev.mouseY, map.area[0], map.area[1], map.area[4], map.area[5])) {
            // On the plane, as the original's target was after each click.
            _overview.target = {(*at)[0], Movement::kPlane, (*at)[1]};
            return;
        }
        if (_hud.cinematicButtonAt(ev.mouseX, ev.mouseY) == 2) {
            _menuWanted = true;
            return;
        }
        // The transport button: the next unit clicked is where crew go.
        if (_hud.transportAt(ev.mouseX, ev.mouseY) && !_selection.empty()) {
            _transporting = true;
            _targeting = true;
            return;
        }
        if (const int sp = _hud.specialAt(ev.mouseX, ev.mouseY); sp >= 0 && size_t(sp) < _orders.specials.size()) {
            useSpecial(_orders.specials[size_t(sp)], -1);
            return;
        }
        pressControl(_hud.controlAt(ev.mouseX, ev.mouseY));
        return;
    }
    if (_targeting && ev.type == EventType::kMouseDown && !_hud.covers(ev.mouseX, ev.mouseY)) {
        // The unit clicked on is what the selected units attack; the right
        // button gives up.
        _targeting = false;
        if (ev.button == MouseButton::kLeft) {
            const int t = liveUnitAt(pickingViewProj(), ev.mouseX, ev.mouseY, true);
            const bool point = std::any_of(_selection.begin(), _selection.end(), [this](int i) {
                return size_t(i) < _specials.size() &&
                       std::any_of(
                           _specials[size_t(i)].begin(), _specials[size_t(i)].end(),
                           [this](const Combat::Special &sp) { return sp.button == _arming && wantsPoint(sp); });
            });
            if (_transporting) {
                if (t >= 0) {
                    for (int i : obeying(_selection))
                        transport(size_t(i), size_t(t));
                    voice(obeying(_selection), kVoiceTransport);
                }
            } else if (!_arming.empty() && point && !_selection.empty() && size_t(_selection.front()) < _ships.size()) {
                if (auto at =
                        MapScene::pointOn(camera(), _ships[size_t(_selection.front())].at[1], ev.mouseX, ev.mouseY))
                    firePoint(_arming, *at);
            } else if (!_arming.empty())
                useSpecial(_arming, t);
            else if (attack(t))
                voice(obeying(_selection), kVoiceAttack);
        }
        _arming.clear();
        _transporting = false;
        return;
    }
    if (_placing && ev.type == EventType::kMouseDown && !_hud.covers(ev.mouseX, ev.mouseY)) {
        // Placed with the left button, given up with the right.
        if (ev.button == MouseButton::kLeft)
            place(ev.mouseX, ev.mouseY);
        else
            _placing.reset();
        return;
    }
    if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && !_hud.covers(ev.mouseX, ev.mouseY)) {
        _pressX = ev.mouseX;
        _pressY = ev.mouseY;
        return;
    }
    if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight && !_hud.covers(ev.mouseX, ev.mouseY)) {
        // On another player's unit, the selected units that can attack it
        // do *(guessed: the original's right-click interface, as its
        // settings name it; there was no enemy near to try)*.
        const int unit = liveUnitAt(pickingViewProj(), ev.mouseX, ev.mouseY);
        // On one of its own mining stations, the selected freighters work
        // for it.
        if (unit >= 0 && workFor(unit)) {
            voice(obeying(_selection), kVoiceMove);
            return;
        }
        if (unit >= 0 && _scene.units()[size_t(unit)].slot != _slot && attack(unit)) {
            voice(obeying(_selection), kVoiceAttack);
            return;
        }
        // Sent to a wormhole, the ships go through it (0x425b7e): a unit's,
        // or one of the map's, its size its model's *(inferred: the
        // original's pointer named Vendetta's, a map object)*.
        std::optional<size_t> hole = unit >= 0 ? wormholeOfHandle(handleOfUnit(size_t(unit))) : std::nullopt;
        if (!hole)
            hole = wormholeOnScreen(MapScene::viewProjOf(camera(), kRange), ev.mouseX, ev.mouseY);
        if (hole) {
            for (int i : obeying(_selection))
                if (size_t(i) < _moves.size() && _moves[size_t(i)]) {
                    _targets[size_t(i)] = -1;
                    _chasing[size_t(i)] = false;
                    _transportTo.erase(size_t(i));
                    sendThrough(size_t(i), *hole);
                    _gotoObjects[size_t(i)] = handleOfWormhole(*hole);
                }
            stopWorking(obeying(_selection));
            return;
        }
        // Sent to the point under the pointer, on the plane the selected
        // units fly in.
        if (!_selection.empty() && size_t(_selection.front()) < _ships.size())
            if (auto point =
                    MapScene::pointOn(camera(), _ships[size_t(_selection.front())].at[1], ev.mouseX, ev.mouseY)) {
                sendSelected(*point, (ev.mods & keymod::kCtrl) != 0);
                voice(obeying(_selection), kVoiceMove);
            }
        return;
    }
    if (_pressX >= 0 && (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseUp)) {
        // Past a click's slop it's a box, and what it holds is selected as
        // it's dragged, as the original's frames show.
        if (std::abs(ev.mouseX - _pressX) + std::abs(ev.mouseY - _pressY) > kClickSlop)
            _dragging = true;
        const gfx::Mat4 viewProj = MapScene::viewProjOf(camera(), kRange);
        if (_dragging) {
            _selection = boxed(_scene.units(), _moves, viewProj, _slot, _pressX, _pressY, ev.mouseX, ev.mouseY);
            std::erase_if(_selection, [this](int i) { return size_t(i) < _dead.size() && _dead[size_t(i)]; });
        }
        if (ev.type == EventType::kMouseUp && ev.button == MouseButton::kLeft) {
            if (!_dragging) {
                // A click: the unit under it, or none.
                const int unit = liveUnitAt(viewProj, ev.mouseX, ev.mouseY);
                _selection = unit < 0 ? std::vector<int>{} : std::vector<int>{unit};
            }
            // Selected, each says so (0x4a7590's order 1).
            voice(_selection, kVoiceSelect);
            _pressX = _pressY = -1;
            _dragging = false;
        }
        return;
    }
    if (ev.type != EventType::kKeyDown && ev.type != EventType::kKeyUp)
        return;
    // A, the attack shortcut (Input.map's attack): the next click on a unit
    // is the target of the selected units that can attack.
    if (ev.type == EventType::kKeyDown && ev.key == 'a' && ev.mods == 0) {
        for (int i : _selection)
            if (size_t(i) < _weapons.size() && !_weapons[size_t(i)].empty())
                _targeting = true;
        return;
    }
    // Shift+G, Shift+Y and Shift+R (Input.map's alerts): the selected
    // units' alert level.
    if (ev.type == EventType::kKeyDown && (ev.mods & keymod::kShift) && !(ev.mods & (keymod::kCtrl | keymod::kAlt)) &&
        (ev.key == 'g' || ev.key == 'y' || ev.key == 'r')) {
        const int level = ev.key == 'g' ? kGreenAlert : ev.key == 'y' ? kYellowAlert : kRedAlert;
        for (int i : obeying(_selection))
            if (size_t(i) < _scene.units().size() && _scene.units()[size_t(i)].slot == _slot)
                setAlert(size_t(i), level);
        voice(obeying(_selection), level == kGreenAlert    ? kVoiceGreenAlert
                                   : level == kYellowAlert ? kVoiceYellowAlert
                                                           : kVoiceRedAlert);
        return;
    }
    // Shift+D, with Control and Alt up (Input.map's decomm): the selected
    // units of the player's decommissioned.
    if (ev.type == EventType::kKeyDown && ev.key == 'd' && (ev.mods & keymod::kShift) &&
        !(ev.mods & (keymod::kCtrl | keymod::kAlt))) {
        for (int i : obeying(_selection))
            if (size_t(i) < _scene.units().size() && _scene.units()[size_t(i)].slot == _slot)
                decommission(size_t(i));
        return;
    }
    const int action = actionOf(ev.key);
    if (action < 0)
        return;
    if (ev.type == EventType::kKeyDown)
        _held.insert(action);
    else
        _held.erase(action);
}

void MissionView::sendSelected(const gfx::Vec3 &point, bool formation) {
    // An order to go gives up their attack, and their chase with it, which
    // would otherwise drop the new goal and leave its route unflown. Their
    // transport too: Assimilation's Locutus, sent on, kept after the
    // battleship it took to crew it.
    for (int i : _selection)
        if (size_t(i) < _targets.size() && size_t(i) < _moves.size() && _moves[size_t(i)]) {
            _targets[size_t(i)] = -1;
            _chasing[size_t(i)] = false;
            _searching.erase(size_t(i));
            _transportTo.erase(size_t(i));
            _specialOrders.erase(size_t(i));
        }
    moveGroup(obeying(_selection), point, formation);
    stopWorking(obeying(_selection));
}

bool MissionView::workFor(int station) {
    // The station the original's freighter takes its cargo to is the one
    // it was sent to (0x4d9b20) *(inferred: the order's giving isn't read)*.
    if (station < 0 || _scene.units()[size_t(station)].slot != _slot || _classes[size_t(station)] != "mining")
        return false;
    bool sent = false;
    for (int i : obeying(_selection)) {
        if (_classes[size_t(i)] != "freighter")
            continue;
        // What it carries it brings in first.
        float cargo = 0;
        for (const Freighter &f : _freighters)
            if (f.unit == size_t(i))
                cargo = f.cargo;
        std::erase_if(_freighters, [i](const Freighter &f) { return f.unit == size_t(i); });
        Freighter f{size_t(i), size_t(station)};
        f.cargo = cargo;
        if (cargo > 0) {
            f.state = Freighter::State::kToStation;
            const gfx::Vec3 approach = dockOf(size_t(station)).second;
            _ships[size_t(i)].goal = gfx::Vec3{approach[0], _ships[size_t(i)].at[1], approach[2]};
        }
        _freighters.push_back(f);
        sent = true;
    }
    return sent;
}

bool MissionView::attack(int target) {
    if (target < 0 || size_t(target) >= _dead.size() || _dead[size_t(target)] ||
        _classes[size_t(target)] == "wormhole_obj")
        return false;
    bool any = false;
    for (int i : obeying(_selection))
        if (i != target && size_t(i) < _targets.size() && !_weapons[size_t(i)].empty()) {
            _targets[size_t(i)] = target;
            _searching.erase(size_t(i));
            _specialOrders.erase(size_t(i));
            _transportTo.erase(size_t(i));
            noteAttack(size_t(i), size_t(target));
            any = true;
        }
    return any;
}

std::optional<gfx::Vec3> MissionView::chasePointOf(const gfx::Vec3 &from, const gfx::Vec3 &to, float reach,
                                                   float height) {
    // The original's destroyer, its target flown from 186 to 300 away,
    // moved 93 towards it and fired from 246: just inside its reach of
    // 250; within reach it held where it was.
    constexpr float kInside = 0.95f;
    const float dx = to[0] - from[0];
    const float dz = to[2] - from[2];
    if (std::hypot(dx, to[1] - from[1], dz) <= reach)
        return std::nullopt;
    const float flat = std::max(1e-3f, std::hypot(dx, dz));
    const float keep = reach * kInside;
    return gfx::Vec3{to[0] - dx / flat * keep, height, to[2] - dz / flat * keep};
}

void MissionView::decloakToAttack(size_t unit, const gfx::Vec3 &at, float reach) {
    // Its cloak's button pressed once the goal's within reach of its edge:
    // for an attack the player or a script's Attack gave, its weapons'
    // longest reach (order 5, 0x4279aa); for the computer's, the cloak's
    // unsafeCloakDistance (order 7, 0x428041; 400 if unsaid, 0x4fcbae).
    const auto order = _scriptOrders.find(unit);
    const bool computers = order != _scriptOrders.end() && order->second.kind == ScriptOrder::Kind::kHunt;
    const MapScene::Unit &me = _scene.units()[unit];
    const gfx::Vec3 p = me.middle();
    const float edge = std::hypot(at[0] - p[0], at[1] - p[1], at[2] - p[2]) - me.radius();
    for (Combat::Special &sp : _specials[unit])
        if (sp.kind == "cloakingdevice" || sp.kind == "phasecloakdevice") {
            if (edge < (computers ? sp.value("unsafeCloakDistance", 400) : reach))
                fireSpecial(unit, sp, -1);
            return;
        }
}

void MissionView::pursue() {
    // Out of its weapons' reach, a ship flies to the edge of it on the way
    // to its target, set afresh as the target moves; within it, it stops.
    const std::vector<MapScene::Unit> &units = _scene.units();
    for (size_t i = 0; i < units.size() && i < _targets.size() && i < _chasing.size() && i < _ships.size(); ++i) {
        const int t = _targets[i];
        Movement::Ship &ship = _ships[i];
        // A derelict, without a crew, lets its target go.
        if (t >= 0 && disabled(i))
            _targets[i] = -1;
        if (t < 0 || _dead[i] || disabled(i) || !_physics[i] || _weapons[i].empty()) {
            if (_chasing[i]) {
                ship.goal.reset();
                ship.most = 0;
            }
            _chasing[i] = false;
            ship.facing.reset();
            continue;
        }
        float reach = 0;
        for (const Combat::Weapon &w : _weapons[i])
            reach = std::max(reach, w.range);
        auto picked = _picked.find(i);
        const auto order = _scriptOrders.find(i);
        const bool ordered = (order != _scriptOrders.end() && (order->second.kind == ScriptOrder::Kind::kAttack ||
                                                               order->second.kind == ScriptOrder::Kind::kHunt)) ||
                             picked == _picked.end() || picked->second != t;
        // A computer's hunt keeps the move it had (0x46aae0) until it has a
        // target: then it goes after it and fights it, the fight's movement
        // taking over, unless a weapon of its is aimed at places, when it
        // only takes the target (0x428133). A Line in the Sand's Borg
        // battleship, hunting a turret, stayed by it in the program, and
        // went on to the mining station in Reluva.
        const bool hunting =
            order != _scriptOrders.end() && order->second.byComputer && order->second.kind == ScriptOrder::Kind::kHunt;
        if (hunting && !_chasing[i] && ship.goal && !(i < _aimsAtPlaces.size() && _aimsAtPlaces[i]) &&
            !_boundFor.count(i) && !inWormholeQueue(i)) {
            ship.goal.reset();
            ship.route.clear();
        }
        if (i < _cloaked.size() && _cloaked[i] && ordered)
            decloakToAttack(i, units[size_t(t)].middle(), reach);
        // At the height of its target's sphere's middle, where the program
        // steers a ship it sent at one: A Line in the Sand's force-1
        // battleships at Sensor3's 40.4 *(confirmed)*.
        auto point = chasePointOf(units[i].middle(), units[size_t(t)].middle(), reach, units[size_t(t)].sphereAt()[1]);
        // An attack left without its target, its point reached or none,
        // has its own place for its point (0x42e29a): what its alert takes
        // it fights from there. Federation 2's last Son'a, its scout dead,
        // didn't go after the cruiser into the turret's reach.
        if (order != _scriptOrders.end() && order->second.kind == ScriptOrder::Kind::kAttack &&
            order->second.target <= 0 && (!order->second.point || order->second.atPoint))
            point.reset();
        // A target it took up itself on the way somewhere it was sent, gone
        // out of reach, is let go, not chased *(guessed)*.
        if (point && !_chasing[i] && (ship.goal || _boundFor.count(i) || inWormholeQueue(i)) &&
            picked != _picked.end() && picked->second == t) {
            _targets[i] = -1;
            _picked.erase(picked);
            continue;
        }
        // Going through a wormhole after it, left to; then on after it from
        // the far side (the order kept over the hop, 0x42c803).
        if (_boundFor.count(i) || inWormholeQueue(i))
            continue;
        if (point && _moves[i]) {
            if (auto hole = shortcutFor(i, units[size_t(t)].at)) {
                // Gone through after it: no longer one it only took up on
                // its way, which it'd let go.
                _chasing[i] = false;
                _picked.erase(i);
                sendThrough(i, *hole);
                continue;
            }
        }
        // Closing at impulse, no warp, once it's near enough to fight, taken
        // as within twice its reach *(inferred: further it goes as any
        // move)*; in reach, stopped, facing it (0x42b240).
        if (point) {
            const gfx::Vec3 a = units[i].middle();
            const gfx::Vec3 b = units[size_t(t)].middle();
            const bool near = std::hypot(a[0] - b[0], a[2] - b[2]) <= 2 * reach;
            // Further, by the path planner's way, as a move goes, planned
            // again once the target has moved its reach off the way's end:
            // the original's two Jem'Hadar sent at Federation 1's base flew
            // round the Metreon gas on an 11-point way, as its save has it,
            // where straight at it they died in the gas *(inferred: when
            // the program plans again isn't read)*.
            if (near) {
                ship.goal = point;
                ship.route.clear();
            } else if (!_chasing[i] || !ship.goal ||
                       std::hypot((*ship.goal)[0] - (*point)[0], (*ship.goal)[2] - (*point)[2]) > reach) {
                std::optional<std::vector<gfx::Vec3>> way = Movement::plan(terrain(), ship.at, *point);
                if (!way) {
                    ship.goal.reset();
                    ship.route.clear();
                } else {
                    ship.goal = way->empty() ? *point : way->back();
                    if (!way->empty())
                        way->pop_back();
                    ship.route = std::move(*way);
                }
            }
            ship.most = near ? _physics[i]->cornerSpeed : 0;
            _chasing[i] = true;
        } else if (_chasing[i]) {
            ship.goal.reset();
            ship.most = 0;
            _chasing[i] = false;
        }
        ship.facing = units[size_t(t)].middle();
    }
}

void MissionView::separateShips() {
    // Each ship that moves, against each unit near it, pushed apart along
    // the line between their middles by how far their shields' ellipsoids
    // overlap on it (0x461530, 0x460f10).
    const size_t count = std::min(_ships.size(), _scene.units().size());
    std::vector<bool> curving(count, false);
    for (const Passage &p : _passages)
        if (p.unit < count)
            curving[p.unit] = true;
    std::vector<bool> hole(count, false);
    for (const Wormhole &w : _wormholes)
        if (w.unit && *w.unit < count)
            hole[*w.unit] = true;
    auto still = [&](size_t u) { return !_physics[u]; };
    auto placeOf = [&](size_t u) { return still(u) ? _scene.units()[u].at : _ships[u].at; };
    // A shield's reach towards `towards`: the program takes the way from
    // the map's corner to that point, not from the unit's middle, and lays
    // it on the model's own axes, whichever way the unit is turned (0x460e70).
    auto reach = [&](size_t u, const gfx::Vec3 &towards) {
        const MapScene::Unit &unit = _scene.units()[u];
        const float length = std::hypot(towards[0], towards[1], towards[2]);
        if (length <= 0)
            return unit.radius();
        float sum = 0;
        for (size_t k = 0; k < 3; ++k) {
            const float d = unit.shield[k] * towards[k] / length + unit.shieldMiddle[k];
            sum += d * d;
        }
        return std::sqrt(sum);
    };
    std::vector<bool> moved(count, false);
    for (size_t i = 0; i < count; ++i) {
        if (_dead[i] || still(i) || hole[i] || leaving(i))
            continue;
        const std::optional<size_t> dock = dockingAt(i);
        for (size_t j = 0; j < count; ++j) {
            if (j == i || _dead[j] || hole[j] || dock == j || (curving[i] && curving[j]))
                continue;
            if (!still(j) && leaving(j))
                continue;
            if (curving[i] && still(j))
                continue;
            const gfx::Vec3 a = _ships[i].at;
            const gfx::Vec3 b = placeOf(j);
            const float ra = _scene.units()[i].radius();
            const float rb = _scene.units()[j].radius();
            const gfx::Vec3 line{a[0] - b[0], a[1] - b[1], a[2] - b[2]};
            const float d = std::hypot(line[0], line[1], line[2]);
            if (d > 1.5f * (ra + rb))
                continue;
            gfx::Vec3 push{0, ra, 0};
            if (d >= 0.01f) {
                const gfx::Vec3 u{line[0] / d, line[1] / d, line[2] / d};
                const float depth = reach(i, {a[0] - 4 * ra * u[0], a[1] - 4 * ra * u[1], a[2] - 4 * ra * u[2]}) +
                                    reach(j, {b[0] + 4 * rb * u[0], b[1] + 4 * rb * u[1], b[2] + 4 * rb * u[2]}) - d;
                if (depth <= 0)
                    continue;
                push = {u[0] * depth, u[1] * depth, u[2] * depth};
            }
            // Tipped up for the higher of the two, down for the lower.
            constexpr float kTip = 0.3f;
            push[1] += a[1] < b[1] ? -kTip : kTip;
            // Shared by their speeds, half each when both are still; one
            // on a wormhole's curve gives no way, and a station none.
            const float va = std::abs(_ships[i].speed);
            const float vb = still(j) ? 0.0f : std::abs(_ships[j].speed);
            float mine = 0;
            float theirs = 0;
            if (curving[i])
                theirs = 1;
            else if (curving[j])
                mine = 1;
            else if (va + vb < 0.01f)
                mine = theirs = 0.5f;
            else {
                mine = va / (va + vb);
                theirs = vb / (va + vb);
            }
            for (size_t k = 0; k < 3; ++k)
                _ships[i].at[k] += push[k] * mine;
            moved[i] = moved[i] || mine > 0;
            if (!still(j)) {
                for (size_t k = 0; k < 3; ++k)
                    _ships[j].at[k] -= push[k] * theirs;
                moved[j] = moved[j] || theirs > 0;
            }
        }
    }
    for (size_t i = 0; i < count; ++i)
        if (moved[i]) {
            if (_ships[i].kept)
                keepInside(_ships[i].at);
            _scene.moveUnit(i, _ships[i].at, _ships[i].heading);
        }
}

void MissionView::keepInside(gfx::Vec3 &p) const {
    // RTS_CFG.h's MAP_EDGE_BUFFER: ships kept 100 inside the map.
    const BznMap &area = _scene.map();
    constexpr float kEdge = 100;
    if (area.area[1] - area.area[0] > 2 * kEdge && area.area[5] - area.area[4] > 2 * kEdge) {
        p[0] = std::clamp(p[0], area.area[0] + kEdge, area.area[1] - kEdge);
        p[2] = std::clamp(p[2], area.area[4] + kEdge, area.area[5] - kEdge);
    }
}

void MissionView::directFights() {
    _fightWays.clear();
    if (!_directorsCut) {
        _fightCentres.clear();
        _duels.clear();
        return;
    }
    const std::vector<MapScene::Unit> &units = _scene.units();
    const size_t n = std::min({units.size(), _dead.size(), _ships.size(), _physics.size(), _targets.size()});
    auto alive = [this, n](int t) { return t >= 0 && size_t(t) < n && !_dead[size_t(t)]; };
    std::vector<DirectorsCut::Fighter> ships(n);
    for (size_t i = 0; i < n; ++i) {
        DirectorsCut::Fighter &f = ships[i];
        f.craft = !_dead[i] && _physics[i].has_value();
        f.target = alive(_targets[i]) ? _targets[i] : -1;
        f.at = units[i].middle();
        auto d = _duels.find(i);
        f.part = d != _duels.end() ? d->second.part : DirectorsCut::kNone;
    }
    _fightCentres.update(ships);
    for (size_t i = 0; i < n; ++i) {
        if (!ships[i].craft) {
            _duels.erase(i);
            continue;
        }
        Duel &duel = _duels[i];
        duel.part = ships[i].part;
        const int t = ships[i].target;
        Movement::Ship &ship = _ships[i];
        // Only a ship fighting is steered so: one standing, one chasing its
        // target, or one this steered whose goal no order has changed since.
        // A ship sent somewhere, by the player or a script, is moving, not
        // fighting, whatever it has picked to shoot at.
        const bool fighting = !ship.goal || _chasing[i] || (duel.steering && *ship.goal == duel.goal);
        duel.steering = false;
        if (t < 0 || i >= _weapons.size() || _weapons[i].empty() || !fighting || _boundFor.count(i) ||
            inWormholeQueue(i))
            continue;
        const gfx::Vec3 me = units[i].middle();
        const gfx::Vec3 them = units[size_t(t)].middle();
        // Further than this it follows its way to the target (0x427750).
        if (std::hypot(them[0] - me[0], them[2] - me[2]) > DirectorsCut::kEngage)
            continue;
        DirectorsCut::Steer steer;
        auto pursueIt = [&](float throttle) {
            const Movement::Ship &other = _ships[size_t(t)];
            DirectorsCut::Pursuit p;
            p.me = me;
            p.heading = ship.heading;
            p.velocity = {std::sin(ship.heading) * ship.speed, 0, std::cos(ship.heading) * ship.speed};
            p.target = them;
            p.targetHeading = other.heading;
            p.targetVelocity = {std::sin(other.heading) * other.speed, 0, std::cos(other.heading) * other.speed};
            p.climbing = duel.climbing;
            steer = DirectorsCut::pursue(p, throttle);
            duel.climbing = p.climbing;
        };
        if (!_physics[size_t(t)]) {
            // A station's circled at twice its size and half again the ship's (0x42aec1).
            const float r = 2 * ringHalfOf(units[size_t(t)]) + 1.5f * ringHalfOf(units[i]);
            steer = DirectorsCut::circle(me, them, r, DirectorsCut::kSlowDown);
        } else if (duel.part == DirectorsCut::kAnchor && ships[i].centre >= 0) {
            // Round its centre, midway between the floor and the ceiling (0x42ad3c).
            gfx::Vec3 centre = _fightCentres.centres()[size_t(ships[i].centre)].at;
            centre[1] = Movement::kPlane;
            steer = DirectorsCut::circle(me, centre, 4, DirectorsCut::kSlowDown);
        } else if (duel.part == DirectorsCut::kPath && !attackPathsOf(units[i].odf).empty()) {
            // One of its paths at random, step by step, each reached within
            // PATH_POINT_RADIUS (35); done, it pursues (0x42adef).
            const auto &paths = attackPathsOf(units[i].odf);
            if (duel.path < 0 || size_t(duel.path) >= paths.size()) {
                _roll = _roll * 1664525u + 1013904223u;
                duel.path = int((_roll >> 8) % paths.size());
                duel.step = 0;
            }
            const auto &path = paths[size_t(duel.path)];
            gfx::Vec3 point = DirectorsCut::pathPoint(them, _ships[size_t(t)].heading, path[duel.step]);
            const gfx::Vec3 off{point[0] - me[0], point[1] - me[1], point[2] - me[2]};
            constexpr float kStepReached = 35;
            if (off[0] * off[0] + off[1] * off[1] + off[2] * off[2] < kStepReached * kStepReached &&
                ++duel.step >= path.size()) {
                duel.part = DirectorsCut::kPathDone;
                duel.path = -1;
                pursueIt(1);
            } else {
                point = DirectorsCut::pathPoint(them, _ships[size_t(t)].heading, path[duel.step]);
                const gfx::Vec3 to{point[0] - me[0], point[1] - me[1], point[2] - me[2]};
                const float l = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
                if (l > 1e-6f)
                    steer = {{to[0] / l, to[1] / l, to[2] / l}, DirectorsCut::kSpeedUp};
            }
        } else {
            pursueIt(duel.part == DirectorsCut::kPursueSlow ? DirectorsCut::kSlowDown : 1);
        }
        // The way it's given, far along it so it never brakes; the throttle a
        // share of impulse speed. A way straight up or down heads it as the
        // program's atan2(-0, -0) does: to -z.
        const float flat = std::hypot(steer.way[0], steer.way[2]);
        const gfx::Vec3 heading =
            flat > 1e-6f ? gfx::Vec3{steer.way[0] / flat, 0, steer.way[2] / flat} : gfx::Vec3{0, 0, -1};
        constexpr float kFar = 1000;
        gfx::Vec3 goal{me[0] + heading[0] * kFar, ship.at[1], me[2] + heading[2] * kFar};
        keepInside(goal);
        ship.goal = goal;
        ship.route.clear();
        ship.most = std::max(0.001f, steer.throttle) * _physics[i]->cornerSpeed;
        ship.facing.reset();
        duel.steering = true;
        duel.goal = goal;
        _fightWays[i] = flat > 1e-6f ? steer.way : gfx::Vec3{0, steer.way[1], -1e-3f};
    }
}

const std::vector<std::vector<gfx::Vec3>> &MissionView::attackPathsOf(const std::string &odf) {
    auto known = _attackPaths.find(odf);
    if (known != _attackPaths.end())
        return known->second;
    // attack_path0, attack_path1 and on until one's missing (0x45d5d6), each
    // a file in 3D_Paths (0x42f470).
    std::vector<std::vector<gfx::Vec3>> paths;
    Odf def;
    if (!def.load(odf + ".odf", odfLoader()))
        for (int k = 0;; ++k) {
            const std::string name = def.string("attack_path" + std::to_string(k));
            if (name.empty())
                break;
            std::vector<uint8_t> data;
            if (_files.read("3D_Paths/" + name, data))
                continue;
            auto steps =
                DirectorsCut::parsePath(std::string_view(reinterpret_cast<const char *>(data.data()), data.size()));
            if (!steps.empty())
                paths.push_back(std::move(steps));
        }
    return _attackPaths[odf] = std::move(paths);
}

bool MissionView::yardReady(const std::string &podTooltip) const {
    // The ship a pod refits, by the class its tooltip ends with ("- Sovereign").
    const std::string key = Combat::researchKeyOf(podTooltip);
    const size_t dash = key.rfind(" - ");
    if (dash == std::string::npos)
        return true;
    const std::string ship = key.substr(dash + 3);
    const Odf::Loader loader = odfLoader();
    // The yards the player's builders can put up, and what each builds.
    std::set<std::string> yards;
    for (const std::string &o : ownedOdfs())
        for (const std::string &item : buildItemsOf(o)) {
            Odf yard;
            if (!yard.load(item + ".odf", loader) && text::equalsIgnoreCase(yard.string("classLabel"), "shipyard"))
                yards.insert(text::toLower(item));
        }
    for (const std::string &yard : yards)
        for (const std::string &item : buildItemsOf(yard)) {
            Odf unit;
            if (unit.load(item + ".odf", loader) || text::toLower(unit.string("unitName")).rfind(ship, 0) != 0)
                continue;
            // Its yard can be built now: buildMenuOf lights it.
            const Hud::Unit menu = buildMenuOf({yard}, loader, ownedOdfs(), _techTree);
            return !menu.controls.empty() && menu.controls.front().enabled;
        }
    return true;
}

float MissionView::scanOf(size_t unit) const {
    // Its sensors out or jammed, as far as its damagedScan (0x461c38).
    const bool blind = (unit < _effects.size() && active(_effects[unit].sensorsOff)) ||
                       (unit < _vitals.size() && !_vitals[unit].systems[Combat::kSensors].working());
    if (unit >= _scans.size())
        return 0;
    return blind && unit < _damagedScans.size() ? std::min(_scans[unit], _damagedScans[unit]) : _scans[unit];
}

bool MissionView::revealed(size_t unit, int slot) const {
    auto it = _revealedTo.find(unit);
    return it != _revealedTo.end() && it->second.count(slot);
}

bool MissionView::seenBy(size_t unit, int slot) const {
    // The original counts against each unit's mask of the players seeing it
    // (0x435f60, its +0xb0), kept for every player; the player's own is
    // its shroud, the others' worked out here as the player's sights are.
    if (slot == _slot)
        return _scene.shown(unit);
    const std::vector<MapScene::Unit> &units = _scene.units();
    if (unit >= units.size() || units[unit].slot == slot)
        return true;
    if (unit < _cloaked.size() && _cloaked[unit] && !revealed(unit, slot))
        return false;
    for (size_t m = 0; m < units.size() && m < _dead.size(); ++m)
        if ((units[m].slot == slot || allied(slot, units[m].slot)) && !_dead[m] &&
            std::hypot(units[m].at[0] - units[unit].at[0], units[m].at[2] - units[unit].at[2]) <= scanOf(m))
            return true;
    return std::any_of(_spies.begin(), _spies.end(), [&](const Spy &spy) {
        return spy.slot == slot && spy.target < units.size() && !_dead[spy.target] &&
               std::hypot(units[spy.target].at[0] - units[unit].at[0], units[spy.target].at[2] - units[unit].at[2]) <=
                   400;
    });
}

void MissionView::detectCloaked() {
    // Every unit with a detector of detectClass 3 its player has researched
    // shows the cloaked units within its sight to its player, always: no
    // button and no timer; classes 1 and 2 do nothing (0x500dc0, 0x4448a0).
    _revealedTo.clear();
    const std::vector<MapScene::Unit> &units = _scene.units();
    for (size_t i = 0; i < units.size() && i < _specials.size() && i < _dead.size(); ++i) {
        if (_dead[i])
            continue;
        const bool detects = std::any_of(_specials[i].begin(), _specials[i].end(), [&](const Combat::Special &sp) {
            return sp.kind == "detectcloak" && int(sp.value("detectClass", 0)) == 3 && researched(i, sp);
        });
        if (!detects)
            continue;
        const float reach = scanOf(i);
        const gfx::Vec3 a = units[i].middle();
        for (size_t j = 0; j < units.size() && j < _cloaked.size(); ++j) {
            const gfx::Vec3 b = units[j].middle();
            if (_cloaked[j] && !_dead[j] && units[j].slot != units[i].slot &&
                std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]) <= reach)
                _revealedTo[j].insert(units[i].slot);
        }
    }
    for (size_t i = 0; i < units.size() && i < _cloaked.size(); ++i)
        if (_cloaked[i])
            _scene.setCloaked(i, !revealed(i, _slot));
}

bool MissionView::usable(size_t unit, const Combat::Special &special) const {
    const std::string &kind = special.kind;
    const bool cloak = kind == "cloakingdevice" || kind == "phasecloakdevice";
    if (unit >= _vitals.size() || _dead[unit] || special.ready > 0 || _selfDestructAt.count(unit))
        return false;
    // One on comes off for nothing.
    if (!on(unit, special) && _vitals[unit].energy < special.energy)
        return false;
    if (!researched(unit, special))
        return false;
    // Those made yet: mines, shots that do damage, the cloaks,
    // self-destruct, regeneration, the holding beam, and the
    // missiles that drain energy or shields.
    const std::string &shot = special.ordnance;
    return (kind == "minelayer" && (shot == "antimine" || shot == "gravmine")) ||
           ((kind == "cannon" || kind == "launcher") && special.damage > 0) || cloak || kind == "selfdestruct" ||
           kind == "regeneration" || (kind == "toggleweapon" && shot == "holding_bm") ||
           (kind == "areamissile" && (shot == "micro" || shot == "shieldh" || shot == "myotron")) || madeKind(special);
}

bool MissionView::on(size_t unit, const Combat::Special &special) const {
    const std::string &kind = special.kind;
    const bool cloak = kind == "cloakingdevice" || kind == "phasecloakdevice";
    return (cloak && unit < _cloaked.size() && _cloaked[unit]) || _running.count(std::pair{unit, kind}) ||
           (kind == "toggleweapon" &&
            std::any_of(_holds.begin(), _holds.end(), [unit](const Hold &h) { return h.unit == unit; }));
}

bool MissionView::researched(size_t unit, const Combat::Special &special) const {
    // One a pod gives wants it researched by the unit's player; but not one
    // the tech tree has need nothing, though it shares a pod's name:
    // Assimilation's Locutus holds with `hholdbm`, listed so, while the
    // cube's `gholdbm` needs `borpod2`.
    const std::vector<std::string> *needs = _techTree.needsOf(special.weapon);
    if ((needs && needs->empty()) || !_pods.count(special.research))
        return true;
    auto it = _researched.find(_scene.units()[unit].slot);
    return it != _researched.end() && it->second.count(special.research) > 0;
}

void MissionView::runSpecialOrders() {
    // Each ship after its target, as it moves, till in reach; then fired.
    const std::vector<MapScene::Unit> &units = _scene.units();
    for (auto it = _triggered.begin(); it != _triggered.end();) {
        const size_t unit = it->first;
        Combat::Special *special = nullptr;
        if (unit < _specials.size())
            for (Combat::Special &sp : _specials[unit])
                if (sp.weapon == it->second)
                    special = &sp;
        if (!special || _dead[unit] || _vitals[unit].energy < special->energy) {
            it = _triggered.erase(it);
            continue;
        }
        const int target = unit < _targets.size() ? _targets[unit] : -1;
        if (target < 0 || size_t(target) >= units.size() || _dead[size_t(target)] ||
            distanceOf(units[unit].middle(), units[size_t(target)].middle()) - units[unit].radius() -
                    units[size_t(target)].radius() >
                special->range) {
            ++it;
            continue;
        }
        it = _triggered.erase(it);
        fireSpecial(unit, *special, target);
    }
    for (auto it = _specialOrders.begin(); it != _specialOrders.end();) {
        const size_t unit = it->first;
        const SpecialOrder order = it->second;
        Combat::Special *special = nullptr;
        if (unit < _specials.size())
            for (Combat::Special &sp : _specials[unit])
                if (sp.weapon == order.weapon)
                    special = &sp;
        if (!special || _dead[unit] || order.target >= units.size() || _dead[order.target]) {
            it = _specialOrders.erase(it);
            continue;
        }
        const float gap = distanceOf(units[unit].middle(), units[order.target].middle()) - units[unit].radius() -
                          units[order.target].radius();
        if (gap > special->range) {
            // Its target moved: the way to where it is now.
            const gfx::Vec3 to = units[order.target].middle();
            if (!_ships[unit].goal ||
                std::hypot((*_ships[unit].goal)[0] - to[0], (*_ships[unit].goal)[2] - to[2]) > special->range)
                headFor(unit, to);
            ++it;
            continue;
        }
        it = _specialOrders.erase(it);
        _ships[unit].goal.reset();
        _ships[unit].route.clear();
        fireSpecial(unit, *special, int(order.target));
    }
}

void MissionView::useSpecial(const std::string &button, int target) {
    for (int i : obeying(_selection)) {
        if (size_t(i) >= _specials.size() || _scene.units()[size_t(i)].slot != _slot)
            continue;
        for (Combat::Special &sp : _specials[size_t(i)]) {
            if (sp.button != button || !usable(size_t(i), sp))
                continue;
            // One that wants a target waits for the next click on a unit;
            // a transwarp, for a click on the map.
            if ((sp.wantsTarget() && target < 0) || wantsPoint(sp)) {
                _arming = button;
                _targeting = true;
                continue;
            }
            fireSpecial(size_t(i), sp, target);
        }
    }
}

void MissionView::fireSpecial(size_t unit, Combat::Special &special, int target,
                              const std::optional<gfx::Vec3> &point) {
    const std::vector<MapScene::Unit> &units = _scene.units();
    const double now = double(_last) / 1000;
    const std::string &kind = special.kind;
    // At a unit out of its reach, the gap between them less their sizes,
    // it closes first: the program's Special_Attack gives the ship order 6
    // with its target and weapon, and doesn't fire (0x435359) *(inferred:
    // the order's steps aren't read)*. A beam on goes off from anywhere.
    _specialOrders.erase(unit);
    if (target >= 0 && size_t(target) < units.size() && special.range > 0 && special.wantsTarget() &&
        std::none_of(_holds.begin(), _holds.end(), [unit](const Hold &h) { return h.unit == unit; }) &&
        distanceOf(units[unit].middle(), units[size_t(target)].middle()) - units[unit].radius() -
                units[size_t(target)].radius() >
            special.range) {
        if (_moves[unit]) {
            _specialOrders[unit] = {special.weapon, size_t(target)};
            _targets[unit] = -1;
            headFor(unit, units[size_t(target)].middle());
        }
        return;
    }
    special.ready = special.delay;
    if (kind == "cloakingdevice" || kind == "phasecloakdevice") {
        // On for its cost, off for nothing; it can't fire while on. A phase
        // cloak drains its energyDrainRate a second besides (0x4f6260).
        if (!_cloaked[unit]) {
            _vitals[unit].energy -= special.energy;
            _cloakedWith[unit] = {_vitals[unit].shields, _vitals[unit].crew};
            if (kind == "phasecloakdevice")
                _running[std::pair{unit, kind}] = {special.value("energyDrainRate", 15), 0};
        } else {
            _running.erase(std::pair{unit, kind});
        }
        _cloaked[unit] = !_cloaked[unit];
        _scene.setCloaked(unit, _cloaked[unit]);
        return;
    }
    if (madeKind(special) || kind == "toggleweapon") {
        fireMore(unit, special, target, point);
        return;
    }
    _vitals[unit].energy -= special.energy;
    if (kind == "selfdestruct") {
        // Pressed again, called off (0x5020e0).
        if (_selfDestructAt.erase(unit)) {
            announce("SelfDestructCancel", unit);
        } else {
            _selfDestructAt[unit] = now + special.timer;
            announce("SelfDestructBegun", unit);
        }
        return;
    }
    if (kind == "regeneration") {
        // On while the ship pays its cost a second, off when pressed again
        // (RegenerationWeapon, 0x501bf0).
        const auto key = std::pair{unit, kind};
        if (!_running.erase(key))
            _running[key] = {special.energy, special.modifier};
        return;
    }
    if (kind == "areamissile") {
        // A missile at each of its area's targets: the Energy Dissipator
        // drains its specialEnergyDrainRate of special energy over its
        // specialEnergyDelay (0x4d9550); the Shield Disruptor takes the
        // shields and their generator for its specialValue, giving the
        // shields back after (0x4df810); the Myotron, the weapons (0x4d9fa0).
        for (size_t j : areaTargetsOf(unit, special)) {
            Combat::Vitals &v = _vitals[j];
            const float lasting = special.modifier > 0 ? special.modifier : 15;
            if (special.ordnance == "micro") {
                const float over = std::max(special.value("specialEnergyDelay", 10), 0.1f);
                _effects[j].energyDrain = special.value("specialEnergyDrainRate", 1000) / over;
                _effects[j].energyDrainUntil = now + over;
            } else if (special.ordnance == "shieldh") {
                Combat::disable(v, Combat::kShieldGenerator, lasting, true);
            } else if (special.ordnance == "myotron") {
                Combat::disable(v, Combat::kWeapons, lasting);
            }
        }
        return;
    }
    if (special.kind == "minelayer") {
        // Left where the ship is, to wait for a ship of another's.
        _mines.push_back({units[unit].middle(), units[unit].slot, special, special.life});
        return;
    }
    if (target < 0 || size_t(target) >= units.size() || _dead[size_t(target)])
        return;
    _roll = _roll * 1664525u + 1013904223u;
    const float roll = float(_roll >> 8) / float(1u << 24);
    Combat::Weapon as;
    as.damage = special.damage;
    as.variance = special.variance;
    const gfx::Vec3 from = units[unit].middle();
    _shots.push_back(
        {size_t(target), from, special.speed, Combat::damageOf(as, roll), special.sprite, from, units[unit].slot});
}

void MissionView::moveMines(double seconds) {
    // Each waits, then homes on a ship it's seen, as below; spent at its
    // life's end.
    const std::vector<MapScene::Unit> &units = _scene.units();
    std::vector<std::pair<size_t, int>> killed;
    for (size_t m = 0; m < _mines.size();) {
        Mine &mine = _mines[m];
        mine.left -= seconds;
        // Waiting, it takes the first unit within its detectRadius that isn't
        // its layer's or an ally's, and homes on it; that gone, so is it
        // (0x4e6780, 0x4e6330). A station too: the program takes any with
        // orders and systems (+0xbc & 8), and Vendetta's hint has Worf's
        // mines destroy a base *(inferred)*.
        if (mine.prey >= 0 && _dead[size_t(mine.prey)]) {
            _mines.erase(_mines.begin() + std::ptrdiff_t(m));
            continue;
        }
        if (mine.prey < 0)
            for (size_t j = 0; j < units.size() && j < _dead.size() && j < _moves.size(); ++j) {
                if (_dead[j] || _classes[j] == "wormhole_obj" || units[j].slot == mine.slot ||
                    allied(mine.slot, units[j].slot))
                    continue;
                const gfx::Vec3 c = units[j].middle();
                if (std::hypot(c[0] - mine.at[0], c[1] - mine.at[1], c[2] - mine.at[2]) <= mine.special.detect) {
                    mine.prey = int(j);
                    break;
                }
            }
        const int prey = mine.prey;
        float best = 0;
        if (prey >= 0) {
            const gfx::Vec3 c = units[size_t(prey)].middle();
            best = std::hypot(c[0] - mine.at[0], c[1] - mine.at[1], c[2] - mine.at[2]);
        }
        bool spent = mine.left <= 0;
        if (prey >= 0) {
            const gfx::Vec3 c = units[size_t(prey)].middle();
            const float step = float(mine.special.speed * seconds);
            // Hit on its shields while they're up, else within a step.
            const float reach =
                _vitals[size_t(prey)].shields > 0 ? std::max(step, units[size_t(prey)].radius() * 0.5f) : step;
            if (best <= reach) {
                _roll = _roll * 1664525u + 1013904223u;
                Combat::Weapon as;
                as.damage = mine.special.damage;
                as.variance = mine.special.variance;
                // A Gravity Mine does no damage but takes its slowPercent of
                // its ship's speed above impulse, mine after mine, with no
                // end but a yard (0x4d6910, 0x5567a8).
                if (mine.special.ordnance == "gravmine") {
                    _effects[size_t(prey)].slowedTo *= mine.special.value("slowPercent", 10) / 100;
                } else {
                    const float damage = Combat::damageOf(as, float(_roll >> 8) / float(1u << 24));
                    _roll = _roll * 1664525u + 1013904223u;
                    Combat::hit(_vitals[size_t(prey)], harm(size_t(prey), damage), mine.special.crew,
                                float(_roll >> 8) / float(1u << 24));
                    if (!_vitals[size_t(prey)].alive())
                        killed.emplace_back(size_t(prey), mine.slot);
                }
                spent = true;
            } else {
                // Turned towards it at no more than its omegaTurn a second,
                // on at its shotSpeed.
                gfx::Vec3 to{(c[0] - mine.at[0]) / best, (c[1] - mine.at[1]) / best, (c[2] - mine.at[2]) / best};
                const float cosine =
                    std::clamp(to[0] * mine.facing[0] + to[1] * mine.facing[1] + to[2] * mine.facing[2], -1.0f, 1.0f);
                const float angle = std::acos(cosine);
                const float most = float(mine.special.value("omegaTurn", 1) * seconds);
                if (angle > most && angle > 1e-4f) {
                    const float t = most / angle;
                    for (size_t k = 0; k < 3; ++k)
                        to[k] = mine.facing[k] + (to[k] - mine.facing[k]) * t;
                    const float n = std::hypot(to[0], to[1], to[2]);
                    for (float &v : to)
                        v /= std::max(n, 1e-6f);
                }
                mine.facing = to;
                for (size_t k = 0; k < 3; ++k)
                    mine.at[k] += to[k] * step;
            }
        }
        if (spent)
            _mines.erase(_mines.begin() + std::ptrdiff_t(m));
        else
            ++m;
    }
    for (const auto &[k, by] : killed)
        if (!_dead[k])
            destroy(k, by);
}

bool MissionView::settled(const std::vector<Player> &players, const std::set<int> &standing, bool alliedVictory) {
    // Every two players with a unit allied both ways, each with Allied
    // Victory on; a player's team is who they're allied with.
    std::optional<int> team;
    int left = 0;
    for (const Player &p : players) {
        if (!standing.count(p.slot))
            continue;
        ++left;
        if (team && *team != p.team)
            return false;
        team = p.team;
    }
    return left <= 1 || alliedVictory;
}

MissionView::Ending MissionView::ending() const {
    if (_players.empty())
        return Ending::kNone;
    if (_cheatWon)
        return Ending::kWon;
    // A campaign mission ends when its script says, at the game time it
    // gives (0x401c00).
    if (_missionScripts) {
        if (_missionEnd && _missionScripts->clock() >= _missionEnd->first)
            return _missionEnd->second ? Ending::kLost : Ending::kWon;
        return Ending::kNone;
    }
    if (_surrendered)
        return Ending::kLost;
    // The session ends 3 seconds after (0x5bdbf4); the original's debriefing
    // came within 4 seconds of the player's last unit going.
    constexpr double kSettledDelay = 3;
    if (!_settledAt || double(_last) / 1000 < *_settledAt + kSettledDelay)
        return Ending::kNone;
    for (size_t i = 0; i < _scene.units().size() && i < _dead.size(); ++i)
        if (_scene.units()[i].slot == _slot && !_dead[i])
            return Ending::kWon;
    return Ending::kLost;
}

void MissionView::drawScreen(const Surface &screen, uint64_t millis) {
    if (!_renderer)
        return;
    millis = uint64_t(int64_t(millis) + _millisOffset);
    _renderer->beginFrame(gfx::identity(), {0, 0, 0}, kClear);
    _renderer->endFrame(&screen);
    _last = millis;
}

void MissionView::draw(uint64_t millis) {
    if (!_renderer)
        return;
    millis = uint64_t(int64_t(millis) + _millisOffset);
    double seconds = double(millis - _last) / 1000;
    _overview = moved(_overview, _held, seconds);
    _last = millis;
    runOrders();
    // A campaign's objectives box holds the world still while it's up
    // (0x43dad4); the camera and interface run on.
    if (_objectivesShown && _missionScripts)
        seconds = 0;
    // The game's speed scales the world's step, not the clock the scripts'
    // GetTime reads, and not in a cut scene (0x5442e0). Paused by a script,
    // that clock stops, though its timers run on (0x43db04).
    const double clockSeconds = _paused ? 0 : seconds;
    if (!_cine.on())
        seconds = seconds * _gameSpeed / 3;
    // Each player's crew, by the starbases it has standing.
    auto crewRateOf = [this](int slot) {
        double rate = 0;
        for (size_t i = 0; i < _scene.units().size() && i < _dead.size(); ++i)
            if (_scene.units()[i].slot == slot && !_dead[i] && _classes[i] == "starbase")
                rate += starbaseCrewRate(i);
        return rate;
    };
    // Up to the player's most, the map's (Sto'Vo'Kor's Klingons' 10000),
    // else RTS_CFG.h's cfgMaxCrew.
    auto mostCrewOf = [this](int slot) {
        const std::vector<BznMap::PlayerStart> &players = _scene.map().players;
        return size_t(slot) < players.size() && players[size_t(slot)].maxCrew >= 1 ? int(players[size_t(slot)].maxCrew)
                                                                                   : 99999;
    };
    if (_resources)
        _resources->crew = grownCrew(_resources->crew, _crewCarry, crewRateOf(_slot), seconds, mostCrewOf(_slot));
    for (Computer &c : _computers)
        c.bank.crew = grownCrew(c.bank.crew, c.crewCarry, crewRateOf(c.slot), seconds, mostCrewOf(c.slot));
    runScripts(seconds, clockSeconds);
    runScriptOrders();
    runSpecialOrders();
    runSearches();
    // Paused by a script, the world holds still; the scripts and the camera run on.
    if (_paused)
        seconds = 0;
    runMusic();
    think(seconds);
    build(seconds);
    runNebulae(seconds);
    runBelts(seconds);
    engage();
    pursue();
    directFights();
    pace();
    fight(seconds);
    runWormholes(seconds);
    runMarkers(seconds);
    runTranswarps(seconds);
    runAlerts();
    // The ships fly on, in steps of no more than a twentieth of a second.
    const int steps = std::max(1, int(std::ceil(seconds / 0.05)));
    // What each ship may keep clear of: every other unit standing whose
    // definition has avoidMe, where it's going a fifth by its velocity and
    // the rest by its speed the way it's steering (0x423540).
    std::vector<Movement::Neighbour> everyone;
    for (size_t j = 0; j < _ships.size() && j < _scene.units().size(); ++j) {
        const Movement::Ship &o = _ships[j];
        const bool moving = j < _physics.size() && _physics[j].has_value();
        Movement::Neighbour n;
        n.middle = _scene.units()[j].middle();
        n.radius = _dead[j] || (j < _avoidMe.size() && !_avoidMe[j]) ? 0.0f : ringHalfOf(_scene.units()[j]);
        n.speed = moving ? std::abs(o.speed) : 0;
        n.avoidanceClass = j < _avoidanceClasses.size() ? _avoidanceClasses[j] : 5;
        n.station = !moving;
        if (moving) {
            const gfx::Vec3 v{std::sin(o.heading) * o.speed, 0, std::cos(o.heading) * o.speed};
            const gfx::Vec3 way = Movement::wanted(o, liftOf(j));
            for (size_t k = 0; k < 3; ++k)
                n.velocity[k] = way[0] == 0 && way[2] == 0 ? v[k] : 0.2f * v[k] + 0.8f * n.speed * way[k];
        }
        everyone.push_back(n);
    }
    auto inside = [this](gfx::Vec3 &p) { keepInside(p); };
    for (size_t i = 0; i < _ships.size(); ++i) {
        // Held to the edge only once it has been inside it: until then
        // nothing pulls it in (0x46d730, 0x46d600). A Line in the Sand's
        // Borg raiders start at x -160 to -200 and flew on across x 100.
        gfx::Vec3 here = _ships[i].at;
        inside(here);
        const bool outside = here[0] != _ships[i].at[0] || here[2] != _ships[i].at[2];
        _ships[i].kept = _ships[i].kept || !outside;
        if (!_physics[i] || (!_ships[i].goal && _ships[i].speed == 0))
            continue;
        // Its way too: a planned point in the edge's 100 can't be reached,
        // and the ship would press against the edge for good. One a script
        // put past the edge goes where it's sent *(inferred)*: Finale 6
        // builds its heroes off the map to fly into a conduit there.
        if (!outside) {
            if (_ships[i].goal)
                inside(*_ships[i].goal);
            for (gfx::Vec3 &p : _ships[i].route)
                inside(p);
        }
        // Its engines out, or held by a beam, it stops where it is.
        const bool held = std::any_of(_holds.begin(), _holds.end(), [i](const Hold &h) { return h.target == i; });
        const bool stopped =
            disabled(i) || (i < _effects.size() && (active(_effects[i].enginesOff) || active(_effects[i].frozen)));
        if (held || stopped || (i < _vitals.size() && !_vitals[i].systems[Combat::kEngines].working())) {
            _ships[i].speed = 0;
            continue;
        }
        // A Gravity Mine's weight: what it has left of its speed above
        // impulse.
        Movement::Physics physics = *_physics[i];
        // A freighter flies by its own physics file until it first docks: it
        // turns at full bank at its impulse over its turnRadius. Assimilation's
        // Klingon freighter, full, turned at 0.47 to 0.49 radians a second by
        // cnstphys.odf's 20 over 40 (+0x488) *(confirmed)*.
        physics.own = std::any_of(_freighters.begin(), _freighters.end(),
                                  [i](const Freighter &f) { return f.unit == i && !f.docked; });
        if (i < _effects.size() && _effects[i].slowed())
            physics.topSpeed =
                std::max(physics.cornerSpeed,
                         physics.cornerSpeed + (physics.topSpeed - physics.cornerSpeed) * _effects[i].slowedTo);
        // Its nebulae's least coefficient on its speeds, and least limit
        // (0x456bac).
        if (i < _speedBy.size()) {
            physics.topSpeed *= _speedBy[i];
            physics.cornerSpeed *= _speedBy[i];
            if (_speedMost[i] >= 0) {
                physics.topSpeed = std::min(physics.topSpeed, _speedMost[i]);
                physics.cornerSpeed = std::min(physics.cornerSpeed, _speedMost[i]);
            }
        }
        // The way it steers round the others, none while a script has
        // turned that off (ObstacleAvoidence, 0x42d592), as through its cut
        // scenes. Fighting, not round what it fires at unless that stands
        // (0x42d66f, 0x42d783); and not round what it went to, nor a ship
        // that went to the same, nor one that went to it, when it went to
        // one (goingTo, 0x42d8ea).
        auto fightWay = _fightWays.find(i);
        const gfx::Vec3 want = fightWay != _fightWays.end() ? fightWay->second : Movement::wanted(_ships[i], liftOf(i));
        std::vector<Movement::Neighbour> others;
        // It fights, rather than flies to it, within its weapon's range
        // less 50 (0x4279af), or on a fight's way.
        int firesAt = i < _targets.size() ? _targets[i] : -1;
        if (firesAt >= 0 && fightWay == _fightWays.end() && apart(i, size_t(firesAt)) > reachOf(i) - 25)
            firesAt = -1;
        const int32_t target = goingTo(i);
        // One just built comes out at its yard's middle (kyard's build
        // node): its yard, or any station it's still inside, isn't in its
        // way, or it would be held there *(guessed)*.
        const bool out = leaving(i);
        const gfx::Vec3 me = _scene.units()[i].middle();
        // A freighter docking isn't steered round its station: the
        // original's, on its dock order (8), went in from 86 off with its
        // going-to object 0 *(inferred)*.
        const std::optional<size_t> dock = dockingAt(i);
        // The program sizes each unit by its model's sphere (+0x60,
        // 0x423dc0): the Klingon station's 46.7 in Assimilation's memory,
        // each type's within 4 percent of Reluva's *(confirmed)*. Reluva
        // sizes freighters' ways by it, the rest by their turned box's half
        // side: by the sphere for all, A Line in the Sand, Dark Omens and A
        // Good Day to Die played further from the original *(inferred)*.
        // It measures from the units' positions (+0x12c), not their models'
        // middles (0x423dc0): Assimilation's Klingon freighter's way past a
        // battleship 3 below it was blocked there by 1.4 *(confirmed)*.
        const bool hauls =
            std::any_of(_freighters.begin(), _freighters.end(), [i](const Freighter &f) { return f.unit == i; });
        for (size_t j = 0; j < everyone.size(); ++j) {
            const int32_t theirs = goingTo(j);
            const Movement::Neighbour &n = everyone[j];
            if ((out && n.station && std::hypot(n.middle[0] - me[0], n.middle[2] - me[2]) < n.radius) || dock == j)
                continue;
            if (int(j) == firesAt && j < _moves.size() && _moves[j])
                continue;
            if (j != i && n.radius > 0 &&
                (target == 0 || (handleOfUnit(j) != target && theirs != handleOfUnit(i) && theirs != target))) {
                others.push_back(n);
                if (hauls) {
                    others.back().radius = _scene.units()[j].radius();
                    others.back().middle = _scene.units()[j].at;
                }
            }
        }
        const int avoidanceClass = i < _avoidanceClasses.size() ? _avoidanceClasses[i] : 5;
        if (!_avoiding)
            _ships[i].rounding = false;
        const gfx::Vec3 steer =
            _avoiding ? Movement::avoid(_ships[i], hauls ? _ships[i].at : _scene.units()[i].middle(),
                                        hauls ? _scene.units()[i].radius() : ringHalfOf(_scene.units()[i]),
                                        avoidanceClass, want, others)
                      : want;
        // One just built, slowed within 100 of its point past its own
        // radius and with no clear way, stops there, short of those already
        // out (0x42daad): otherwise each would come to rest on the last.
        if (leaving(i) && std::abs(_ships[i].speed) < 0.5f * physics.topSpeed) {
            const float length = std::sqrt(steer[0] * steer[0] + steer[1] * steer[1] + steer[2] * steer[2]);
            const gfx::Vec3 &end = *_ships[i].goal;
            const float left =
                std::hypot(end[0] - _ships[i].at[0], end[2] - _ships[i].at[2]) - _scene.units()[i].radius();
            if (length > 0 && length < 0.9f && left < 100) {
                _ships[i].goal.reset();
                _ships[i].route.clear();
            }
        }
        // In a formation, it keeps to its leader's speed now unless it's
        // further from its end than the leader is from its own: one left
        // behind flies at its own speed (0x427628). Not while the
        // Director's Cut steers it, at its own throttle.
        Movement::Ship &self = _ships[i];
        // Its leader sent on another move without it, it stops: the
        // follower's record of its leader's command serial no longer
        // matches (0x42747e, 0x4274a8). Assimilation's third Romulan
        // destroyer stood so at the wormhole's mouth.
        if (self.leader && *self.leader < _ships.size() && _ships[*self.leader].moves != self.ledAt &&
            self.goal == self.ledTo) {
            self.goal.reset();
            self.route.clear();
        }
        // Its leader gone or its way changed, the leader's speed goes with
        // it: A Line in the Sand's Borg battleship, its cruiser leader
        // stopped as it died, stood for good by the player's mining station.
        if (self.leader && (self.goal != self.ledTo || *self.leader >= _ships.size() || _dead[*self.leader])) {
            self.leader.reset();
            self.ledTo.reset();
            if (fightWay == _fightWays.end())
                self.most = 0;
        }
        if (self.leader && self.goal && fightWay == _fightWays.end()) {
            const Movement::Ship &lead = _ships[*self.leader];
            auto left = [](const Movement::Ship &s) {
                if (!s.goal)
                    return 0.0f;
                const gfx::Vec3 &end = *s.goal;
                return std::sqrt((end[0] - s.at[0]) * (end[0] - s.at[0]) + (end[1] - s.at[1]) * (end[1] - s.at[1]) +
                                 (end[2] - s.at[2]) * (end[2] - s.at[2]));
            };
            self.most = left(self) <= left(lead) ? std::max(0.001f, std::abs(lead.speed)) : 0;
        }
        for (int s = 0; s < steps; ++s)
            Movement::step(_ships[i], physics, seconds / steps, &steer, liftOf(i));
        // Up or down only as the way chosen climbs or dives: towards the
        // plane its points are on, or 15 degrees past another.
        _ships[i].at[1] = Movement::climb(_ships[i].at[1], float(steer[1] * std::abs(_ships[i].speed) * seconds));
        // Kept out of each moon: put back from its middle, in the plane, to
        // where their spheres touch, its height, heading and speed left as
        // they are, so it slides round what it flies into (0x461530,
        // 0x4613c0). Assimilation's Klingon freighter, full and turning
        // for its way back, was held at 81.1 from its moon's middle, its
        // 24.5 and the moon's 56.6, from 22.8 to 26.8 seconds *(confirmed)*.
        const float own = _scene.units()[i].radius();
        for (size_t m = 0; m < _moons.size() && m < _moonSpheres.size(); ++m) {
            const float reach = own + _moonSpheres[m];
            const float dx = _ships[i].at[0] - _moons[m][0];
            const float dz = _ships[i].at[2] - _moons[m][2];
            const float apart = std::hypot(dx, dz);
            if (apart < reach && apart > 0) {
                _ships[i].at[0] = _moons[m][0] + dx * reach / apart;
                _ships[i].at[2] = _moons[m][2] + dz * reach / apart;
            }
        }
        if (_ships[i].kept)
            inside(_ships[i].at);
        if (!_ships[i].goal && std::abs(_ships[i].speed) < 0.01f)
            _ships[i].speed = 0;
        _scene.moveUnit(i, _ships[i].at, _ships[i].heading);
    }
    separateShips();
    logWatched();
    // What the player's units see now, after they've moved.
    std::vector<MapScene::Sight> sights;
    for (size_t i = 0; i < _scene.units().size() && i < _dead.size() && i < _scans.size(); ++i)
        if ((_scene.units()[i].slot == _slot || allied(_slot, _scene.units()[i].slot)) && !_dead[i]) {
            sights.push_back({_scene.units()[i].at, scanOf(i)});
        }
    for (const Spy &spy : _spies)
        if (spy.slot == _slot && spy.target < _scene.units().size() && !_dead[spy.target])
            sights.push_back({_scene.units()[spy.target].at, 400});
    // None in a cut scene: everything shown, and what's seen not added to
    // (0x469360); the first look after it at once.
    _scene.setCoverOff(_cine.on());
    if (!_cine.on())
        _scene.see(sights);
    std::erase_if(_selection, [this](int i) { return i < 0 || !_scene.shown(size_t(i)); });
    const MapScene::Camera view = camera();
    if (_cine.on() && _bridgeShown) {
        drawBridge(millis, view);
        return;
    }
    _scene.draw(view, double(millis) / 1000, kRange, kClear, _gridShown);
    const gfx::Mat4 viewProj = MapScene::viewProjOf(view, kRange);
    const std::vector<MapScene::Unit> &units = _scene.units();
    _hover = _hud.covers(_mouseX, _mouseY) ? -1 : liveUnitAt(viewProj, _mouseX, _mouseY);
    // The pointer resting on a player's units, the same player's frame
    // after frame, builds up a second's worth (0x496347).
    const int over = _hover >= 0 ? units[size_t(_hover)].slot : -1;
    _barLevel = over >= 0 && over == _barPlayer ? std::min(1.0, _barLevel + seconds) : 0;
    _barPlayer = over;
    std::vector<const MapScene::Unit *> chosen;
    for (int i : _selection)
        if (i >= 0 && size_t(i) < units.size())
            chosen.push_back(&units[size_t(i)]);
    makeRing();
    for (const MapScene::Unit *unit : chosen) {
        if (!_ringMesh || !_ringTexture)
            break;
        // Added on in (229, 229, 229), as the draw is.
        const gfx::Vec3 middle = ringMiddleOf(*unit);
        const float half = ringHalfOf(*unit);
        gfx::DrawCall ring;
        ring.mesh = _ringMesh;
        ring.indexCount = 6;
        ring.model = gfx::identity();
        ring.model[0] = ring.model[10] = half;
        ring.model[12] = middle[0], ring.model[13] = middle[1], ring.model[14] = middle[2];
        ring.texture = _ringTexture;
        ring.color = {0.898f, 0.898f, 0.898f, 1};
        ring.state.cull = gfx::Cull::kNone;
        ring.state.src = gfx::Blend::kOne;
        ring.state.dst = gfx::Blend::kOne;
        ring.state.depthWrite = false;
        _renderer->draw(ring);
    }
    drawShots(view);
    drawBillboards(view, double(millis) / 1000);
    drawEffects(double(millis) / 1000);
    drawPlacement(view);
    // A cut scene hides the interface (input mode 2): its fade alone over
    // the picture (0x495850).
    if (_cine.on()) {
        drawCutScene();
        drawCredits(millis);
        _renderer->endFrame(&_overlay);
        return;
    }
    // The cinematic view: the unit selected first; with none, as the
    // original's did, one of the player's units after another, each for 2
    // to 6 seconds, starting on its first ship *(inferred)*, from a run's
    // frames.
    int shown = _selection.empty() ? -1 : _selection.front();
    if (shown < 0) {
        const double now = double(millis) / 1000;
        const bool gone = _cineUnit < 0 || size_t(_cineUnit) >= units.size() || _dead[size_t(_cineUnit)] ||
                          units[size_t(_cineUnit)].slot != _slot;
        if (gone || now >= _cineUntil) {
            std::vector<int> mine;
            for (size_t i = 0; i < units.size() && i < _dead.size(); ++i)
                if (units[i].slot == _slot && !_dead[i])
                    mine.push_back(int(i));
            auto roll = [this] {
                _cineRoll = _cineRoll * 1664525u + 1013904223u;
                return double(_cineRoll >> 8) / double(1u << 24);
            };
            if (_cineUnit < 0) {
                for (size_t i = 0; _cineUnit < 0 && i < units.size(); ++i)
                    if (i < _moves.size() && _moves[i] && units[i].slot == _slot && !_dead[i])
                        _cineUnit = int(i);
            } else if (!mine.empty()) {
                _cineUnit = mine[std::min(mine.size() - 1, size_t(roll() * double(mine.size())))];
            }
            _cineUntil = now + 2 + 4 * roll();
        }
        shown = _cineUnit;
    }
    _hud.setCinematicShown(shown >= 0);
    if (shown >= 0) {
        const std::array<int, 4> area = _hud.cinematicArea();
        _scene.drawInset(closeUpOf(units[size_t(shown)]), double(millis) / 1000, kRange, area[0], area[1], area[2],
                         area[3]);
    }
    if (_overlay.w != 640)
        _overlay.create(640, 480, PixelFormat::kRGBA32);
    std::fill(_overlay.pixels.begin(), _overlay.pixels.end(), uint8_t(0));
    drawBridgeMovie(millis, false);
    // Bars as the original draws them (0x4977a6): the unit under the
    // pointer's, and once the pointer has rested half a second on a
    // player's units, all of theirs, fading in over the next half second
    // (drawn whole here); not the selection's as such. The bar is the
    // shields'.
    std::set<int> barred;
    if (_hover >= 0)
        barred.insert(_hover);
    if (_barLevel > 0.5)
        for (size_t i = 0; i < units.size(); ++i)
            if (units[i].slot == _barPlayer)
                barred.insert(int(i));
    for (int b : barred) {
        if (b < 0 || size_t(b) >= units.size() || _dead[size_t(b)] || !_scene.shown(size_t(b)))
            continue;
        const std::array<int, 3> bar = healthBarOf(units[size_t(b)], viewProj);
        const Combat::Vitals &v = _vitals[size_t(b)];
        if (bar[2] > 0)
            _hud.drawHealthBar(_overlay, bar[0], bar[1], bar[2], v.maxShields > 0 ? v.shields / v.maxShields : 1);
    }
    if (_dragging)
        Hud::drawBox(_overlay, _pressX, _pressY, _mouseX, _mouseY);
    Hud::Minimap minimap = minimapOf(_scene.map(), units, _moves, view, _overview.target[1]);
    for (size_t i = 0; i < minimap.marks.size() && i < units.size(); ++i)
        if (auto it = _mapColours.find(units[i].slot); it != _mapColours.end())
            for (size_t k = 0; k < 3; ++k)
                minimap.marks[i].colour[k] = uint8_t(std::lround(std::clamp(it->second[k], 0.0f, 1.0f) * 255));
    for (const Marker &m : _markers)
        minimap.rings.push_back({m.x, m.z, m.now, m.colour});
    // What the cover hides isn't on the minimap either: the original's
    // showed neither the computer's units nor its moon's mark under the fog.
    for (size_t i = minimap.marks.size(); i-- > 0;)
        if ((i < _dead.size() && _dead[i]) || !_scene.shown(i))
            minimap.marks.erase(minimap.marks.begin() + std::ptrdiff_t(i));
    for (const Hud::Minimap::Icon &icon : _mapIcons)
        if (icon.size > 0 || !_scene.covered({icon.x, 0, icon.z}))
            minimap.icons.push_back(icon);
    _hud.draw(_overlay, _resources.value_or(Hud::Resources{}),
              _scene.cover().shroud ? _scene.seen() : std::vector<bool>{},
              _scene.cover().fog ? _scene.seenNow() : std::vector<bool>{}, _resources.has_value(), minimap);
    if (_displayed != _selection) {
        _display.clear();
        // The game picks a name at random; any one of them will do.
        for (int i : _selection)
            _display.push_back(displayOf(units[size_t(i)].odf, odfLoader(), _hud, size_t(i)));
        _orders = ordersOf(_display);
        _displayed = _selection;
        _building = false;
        _ordering = false;
        _placing.reset();
    }
    // Their shields, as they are now.
    for (size_t k = 0; k < _display.size() && k < _selection.size(); ++k) {
        const size_t i = size_t(_selection[k]);
        if (i < _vitals.size() && _vitals[i].maxShields > 0)
            _display[k].shields = _vitals[i].shields / _vitals[i].maxShields;
        if (i < _vitals.size()) {
            const Combat::Vitals &v = _vitals[i];
            _display[k].energy = v.maxEnergy > 0 ? v.energy / v.maxEnergy : 0;
            if (v.maxCrew > 0)
                _display[k].crew = int(std::lround(v.crew));
            for (size_t n = 0; n < v.systems.size(); ++n)
                _display[k].systemHealth[n] =
                    v.systems[n].maxHitPoints > 0 ? v.systems[n].hitPoints / v.systems[n].maxHitPoints : 1;
        }
    }
    Hud::Unit orders = _orders;
    // A special weapon's button lit while any unit selected could fire it.
    orders.specialsReady.assign(orders.specials.size(), false);
    for (size_t b = 0; b < orders.specials.size(); ++b)
        for (int i : _selection)
            if (size_t(i) < _specials.size())
                for (const Combat::Special &sp : _specials[size_t(i)])
                    if (sp.button == orders.specials[b] && usable(size_t(i), sp))
                        orders.specialsReady[b] = true;
    if (!_display.empty())
        orders.energy = _display.front().energy;
    // Repair and Recrew lit for one ship short of hull, systems or crew,
    // with a shipyard or starbase to go to: dark on the original's whole
    // construction ship *(inferred)*.
    if (_selection.size() == 1 && size_t(_selection.front()) < _vitals.size()) {
        const size_t one = size_t(_selection.front());
        const Combat::Vitals &v = _vitals[one];
        const bool needs = v.shields < v.maxShields || v.crew < v.maxCrew || v.damaged();
        for (Hud::Unit::Button &b : orders.controls)
            if (b.sprite == "b_repair")
                b.enabled = needs && repairStationFor(one).has_value();
    }
    if (_ordering && _selection.size() == 1) {
        const size_t one = size_t(_selection.front());
        orders.controls = orderPanelOf(one < _moves.size() && _moves[one]);
        // The level it's at, lit as one being built is *(guessed: the
        // original's is drawn pressed)*.
        const int alert = alertOf(one);
        for (Hud::Unit::Button &b : orders.controls)
            b.active = b.slot == (alert == kGreenAlert ? 1 : alert == kYellowAlert ? 2 : 3);
    }
    if (_building) {
        orders.controls = _buildMenu.controls;
        // The item being placed in orange; all dark while the ship builds,
        // with cancel lit.
        bool busy = false;
        for (const Site &site : _sites)
            busy = busy || (_selection.size() == 1 && site.builder == size_t(_selection.front()));
        for (Hud::Unit::Button &b : orders.controls) {
            b.placing = b.active = _placing && b.sprite == "b_" + text::toLower(*_placing);
            if (busy && b.slot != 12)
                b.enabled = false;
        }
        if (busy)
            orders.controls.push_back({11, "b_cancel", "bb_standard", true});
    }
    // What the one unit selected is building: on the rail, its button in
    // orange, its construction bar.
    if (_selection.size() == 1 && !_display.empty()) {
        const auto queue = _queues.find(size_t(_selection.front()));
        _display.front().construction = 0;
        for (const Site &site : _sites)
            if (site.started && site.builder == size_t(_selection.front()) && site.order.time > 0)
                _display.front().construction = float(site.order.elapsed / site.order.time);
        if (queue != _queues.end() && !queue->second.empty()) {
            const Order &first = queue->second.front();
            const float progress = first.time > 0 ? float(first.elapsed / first.time) : 1;
            _display.front().construction = progress;
            orders.progress = progress;
            for (const Order &o : queue->second)
                orders.queue.push_back("b_" + text::toLower(o.item));
            for (Hud::Unit::Button &b : orders.controls)
                b.active = _building && b.sprite == "b_" + text::toLower(first.item);
            if (_building)
                orders.controls.push_back({11, "b_cancel", "bb_standard", true});
        }
    }
    _hud.drawSelection(_overlay, _display, orders);
    // Over a unit, the select cursor; over the map with ships selected,
    // the move cursor (the original's, with a construction ship).
    bool sending = false;
    for (int i : _selection)
        sending = sending || (size_t(i) < _moves.size() && _moves[size_t(i)]);
    const bool onMap = !_hud.covers(_mouseX, _mouseY);
    const char *cursor = _transporting && onMap ? "c_transport"
                         : _targeting && onMap  ? "c_attack"
                         : _hover >= 0          ? "c_select"
                         : sending && onMap     ? "c_move"
                                                : "c_arrow";
    // The top line goes each SCROLL_INTERVAL frames drawn, not seconds (0x4a6680).
    if (!_messages.empty() && --_scrollFrames <= 0) {
        _messages.pop_front();
        _scrollFrames = 300;
    }
    _hud.drawMessages(_overlay, _messages);
    if (_chatting) {
        _hud.drawChat(_overlay, playerName() + ": " + _chat);
    }
    if (_objectivesShown)
        _hud.drawObjectives(_overlay, _objectives);
    _hud.drawCursor(_overlay, _mouseX, _mouseY, double(millis) / 1000, cursor);
    drawCredits(millis);
    _renderer->endFrame(&_overlay);
}

void MissionView::drawBridge(uint64_t millis, const MapScene::Camera &view) {
    // The world isn't drawn whole while the bridge is up (0x5ac97a): only
    // into its view screen, unless that shows the movie.
    _renderer->beginFrame(gfx::identity(), {0, 0, 0}, kClear);
    const std::array<int, 4> screen = bridgeScreen();
    if (!_bridgeOnScreen)
        _scene.drawInset(view, double(millis) / 1000, kRange, screen[0], screen[1], screen[2], screen[3]);
    // The movie, by its clock, counted through its plays; its frame under
    // the picture, showing through the screen.
    if (_overlay.w != 640)
        _overlay.create(640, 480, PixelFormat::kRGBA32);
    std::fill(_overlay.pixels.begin(), _overlay.pixels.end(), uint8_t(0));
    // Its frame under the picture, showing through the screen; the last
    // one held there once it's done.
    drawBridgeMovie(millis, _bridgeOnScreen);
    _hud.drawBridge(_overlay, bridgePrefix(), double(millis) / 1000 - _bridgeLightsFrom);
    // The titles and fade over the bridge (priorities 9 and 1).
    drawCutScene(false);
    drawCredits(millis);
    _renderer->endFrame(&_overlay);
}

void MissionView::drawBridgeMovie(uint64_t millis, bool held) {
    // By its clock, counted through its plays, closed at the end of its
    // last (0x47a410); drawn wherever it is while it's open, in the
    // rectangle it was given, even over play once its cut scene is
    // skipped without stopping it.
    if (!_bridgeMovie)
        return;
    if (_bridgeMoviePlaying) {
        _bridgeMovie->update(millis);
        if (_bridgeMoviePasses > 0 && _bridgeMovie->shown() >= _bridgeMovie->frames() * _bridgeMoviePasses)
            stopBridgeMovie();
    }
    if ((!_bridgeMoviePlaying && !held) || _bridgeMovie->rgba().empty())
        return;
    const std::array<int, 4> &r = _bridgeMovieRect;
    const int w = _bridgeMovie->width();
    const int h = _bridgeMovie->height();
    for (int y = 0; y < r[3]; ++y)
        for (int x = 0; x < r[2]; ++x) {
            const int px = r[0] + x;
            const int py = r[1] + y;
            if (px < 0 || py < 0 || px >= _overlay.w || py >= _overlay.h)
                continue;
            const uint8_t *from = &_bridgeMovie->rgba()[(size_t(y * h / r[3]) * size_t(w) + size_t(x * w / r[2])) * 4];
            uint8_t *to = _overlay.row(py) + size_t(px) * 4;
            std::copy(from, from + 3, to);
            to[3] = 255;
        }
}

} // namespace reluva::storm3d
