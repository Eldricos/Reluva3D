// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero fight: puts every class of soldier on a map, moves it
// about, and has it use each of its weapons on an enemy.

#include "common/fs.h"
#include "common/maths.h"
#include "devtools/tool.h"
#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/battlefield.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/render/map_scene.h"
#include "engines/zero/render/soldier_animator.h"
#include "engines/zero/swbf/files.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <set>
#include <string>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

namespace stdfs = std::filesystem;

constexpr float kStep = 1.0f / 30;
constexpr float kApart = 12;
constexpr uint32_t kSeed = 1;

const char *nameOf(SoldierState state) {
    static constexpr const char *kNames[] = {"standing", "crouching",    "prone",   "dead",         "jumping",
                                             "thrown",   "falling",      "flying",  "landing hard", "landing",
                                             "rolling",  "rolling left", "folding", "a ball",       "unfolding"};
    return kNames[size_t(state)];
}

/** One class's turn on the map. */
class Trial {
public:
    /** `bones` are the class's model's. */
    Trial(ClassBook &book, const AnimationBook &animations, const Skeleton &bones, const Battlefield &field,
          const StartPlace &start)
        : _book(book), _animations(animations), _bones(bones), _field(field), _start(start) {}

    /** Whether it moved as it should. */
    bool move(const SoldierClass &type);
    /** Whether each weapon did what it's for. */
    bool fight(const SoldierClass &type);

private:
    struct Tally {
        int shots = 0;
        int hits = 0;
        int explosions = 0;
        float damage = 0;
        bool died = false;
        bool picked = false;
    };

    void begin(const SoldierClass &type);
    void run(float seconds, const std::function<void(Controls &)> &hold);
    bool use(const SoldierClass &type, size_t weapon);
    std::string enemyOf(const SoldierClass &type) const;
    Fighter &self() { return *_battle->fighter(_self); }
    // How high the head is over the ground, by the pose.
    float headHeight() const;

    ClassBook &_book;
    const AnimationBook &_animations;
    const Skeleton &_bones;
    const Battlefield &_field;
    StartPlace _start;
    std::unique_ptr<Battle> _battle;
    std::unique_ptr<SoldierAnimator> _animator;
    int _steps = 0;
    int _self = -1;
};

void Trial::begin(const SoldierClass &type) {
    _battle = std::make_unique<Battle>(_book, _field.world(), kSeed);
    _battle->setWater(_field.water());
    _self = _battle->spawn(type.name, type.file, 1, _start.place, _start.yaw);
    _animator = std::make_unique<SoldierAnimator>(_animations, _bones);
    _steps = 0;
}

float Trial::headHeight() const {
    const int head = _bones.find("bone_head");
    return head >= 0 && size_t(head) < _animator->pose().size() ? _animator->pose()[size_t(head)][13] : 0;
}

void Trial::run(float seconds, const std::function<void(Controls &)> &hold) {
    for (float t = 0; t < seconds - kStep / 2; t += kStep) {
        self().controls = {};
        if (hold)
            hold(self().controls);
        _battle->update(kStep);
        _animator->update(kStep, self().body, self().shown());
        _steps += _animator->step() != SoldierAnimator::Step::kNone;
    }
}

bool Trial::move(const SoldierClass &type) {
    begin(type);
    run(1, {});
    const gfx::Vec3 from = self().body.place();
    const bool stood = self().body.onGround() && self().body.state() == SoldierState::kStand;
    const float standing = headHeight();
    run(1, [](Controls &controls) { controls.forward = 1; });
    const int steps = _steps;
    const float ran = length(minus(self().body.place(), from));
    run(1, {});
    const float left = length(self().body.velocity());
    std::printf("  stands %s, runs %.1f m in a second, stops at %.1f m/s;", stood ? "on the ground" : "in the air", ran,
                left);
    bool right = stood && ran > 1 && left < 0.1f;
    if (type.kind == SoldierClass::Kind::kDroideka) {
        const auto press = [](Controls &controls) { controls.posture = true; };
        run(0.2f, press);
        run(1.2f, {});
        const gfx::Vec3 rolledFrom = self().body.place();
        const SoldierState ball = self().body.state();
        run(1, [](Controls &controls) { controls.forward = 1; });
        std::printf(" is %s, rolls %.1f m in a second,", nameOf(ball), length(minus(self().body.place(), rolledFrom)));
        run(0.2f, press);
        run(1.2f, {});
        std::printf(" and ends %s\n", nameOf(self().body.state()));
        return right && ball == SoldierState::kBall && self().body.state() == SoldierState::kStand;
    }

    const float floor = self().body.place()[1];
    float top = floor;
    int air = 0;
    const auto rise = [&](float seconds, const std::function<void(Controls &)> &hold) {
        run(seconds, [&](Controls &controls) {
            top = std::max(top, self().body.place()[1]);
            air += self().body.onGround() ? 0 : 1;
            hold(controls);
        });
    };
    rise(0.1f, [](Controls &controls) { controls.jump = true; });
    rise(1.9f, [](Controls &) {});
    std::printf(" jumps %.1f m high for %.1f s,", top - floor, float(air) * kStep);
    right = right && top - floor > 0.5f && self().body.state() == SoldierState::kStand;

    run(0.1f, [](Controls &controls) { controls.posture = true; });
    run(0.6f, {});
    const SoldierState low = self().body.state();
    const float crouching = headHeight();
    run(0.6f, [](Controls &controls) { controls.posture = true; });
    run(2, {});
    const SoldierState lowest = self().body.state();
    const float lying = headHeight();
    run(0.1f, [](Controls &controls) { controls.jump = true; });
    run(1, {});
    const SoldierState up = self().body.state();
    std::printf(" goes %s, %s, %s,", nameOf(low), nameOf(lowest), nameOf(up));
    right = right && low == SoldierState::kCrouch && lowest == SoldierState::kProne && up == SoldierState::kStand;

    std::printf(" the head at %.1f, %.1f and %.1f m, %d steps in the second,", standing, crouching, lying, steps);
    right = right && standing > crouching && crouching > lying && steps > 1;

    const gfx::Vec3 rollFrom = self().body.place();
    run(0.1f, [](Controls &controls) { controls.strafe = 1; });
    run(0.1f, [](Controls &controls) {
        controls.strafe = 1;
        controls.jump = true;
    });
    const SoldierState rolling = self().body.state();
    run(1.5f, {});
    std::printf(" %s %.1f m", nameOf(rolling), length(minus(self().body.place(), rollFrom)));
    right = right && rolling == SoldierState::kRollRight && self().body.state() == SoldierState::kStand;

    if (type.jet != SoldierClass::Jet::kNone) {
        top = self().body.place()[1];
        const float ground = top;
        rise(0.1f, [](Controls &controls) { controls.jump = true; });
        rise(0.3f, [](Controls &) {});
        rise(0.1f, [](Controls &controls) { controls.jump = true; });
        air = 0;
        rise(8, [](Controls &) {});
        std::printf(", flies %.1f m high for %.1f s", top - ground, float(air) * kStep);
        right = right && top - ground > 2;
    }
    std::printf("%s\n", right ? "" : " (wrong)");
    return right;
}

std::string Trial::enemyOf(const SoldierClass &type) const {
    return type.name.starts_with("imp") ? "all_inf_soldier" : "imp_inf_storm_trooper";
}

bool Trial::use(const SoldierClass &type, size_t weapon) {
    begin(type);
    const Weapon &held = self().weapons[weapon].weapon;
    const int channel = self().weapons[weapon].channel;
    self().held[size_t(channel)] = int(weapon);
    const WeaponClass &what = held.type();
    const OrdnanceClass *ordnance = _book.ordnance(what.ordnance, what.file);
    if (what.kind == WeaponKind::kRemote || (ordnance && ordnance->kind == OrdnanceKind::kDroid)) {
        std::printf("  %s: sends a droid, which isn't here yet\n", what.name.c_str());
        return true;
    }
    const bool waits = ordnance && ordnance->kind == OrdnanceKind::kMine;
    const bool ticks = waits && ordnance->life > 0;
    // Blades and bombs that go off by themselves are for what's near.
    const float apart = what.kind == WeaponKind::kMelee ? 1.5f : (ticks ? 3 : kApart);
    const gfx::Vec3 ahead = axisOf(self().body.frame(), 2);
    const bool gives = ordnance && ordnance->kind == OrdnanceKind::kPowerup;
    int enemy = -1;
    if (!gives && what.kind != WeaponKind::kRepair)
        enemy = _battle->spawn(enemyOf(type), type.file, 2, along(_start.place, ahead, apart), _start.yaw + 3.14159f);
    if (gives)
        self().body.hurt(self().body.health() * 0.5f);
    const float before = self().body.health();

    Tally tally;
    float t = 0;
    constexpr float kLongest = 20;
    const float hold = std::max(0.2f, what.pressedTime);
    for (float pulled = 0; t < kLongest && !tally.died && !tally.picked; t += kStep) {
        Controls controls;
        // Pulled, or held as long as it takes, then let go a moment. A mine is put
        // down once and left.
        const bool pull = pulled < hold;
        pulled = pull ? pulled + kStep : (waits && tally.shots > 0 ? hold : 0);
        (channel == 0 ? controls.fire : controls.fireOther) = pull && t > 0.5f;
        if (tally.shots > 0)
            controls.forward = waits ? -1.0f : (gives ? 1.0f : 0.0f);
        self().controls = controls;
        if (Fighter *other = _battle->fighter(enemy)) {
            other->controls = {};
            other->controls.forward = waits && !ticks && tally.shots > 0 ? 1 : 0;
            // Aimed at the body, by the soldier's own eyes.
            const gfx::Vec3 to = minus(other->body.place(), self().body.eye());
            const float far = maths::hypot(to[0], to[2]);
            float wanted = maths::atan2(to[1] + 1, far);
            if (what.kind == WeaponKind::kGrenade && ordnance) // it falls on its way
                wanted += 4.9f * ordnance->gravity * far / (ordnance->speed * ordnance->speed) - what.elevation;
            self().controls.look = wanted - self().body.pitch();
        }
        _battle->update(kStep);
        for (const BattleEvent &event : _battle->takeEvents()) {
            using Kind = BattleEvent::Kind;
            const bool shot = event.kind == Kind::kWeapon && event.fighter == _self && event.weapon->name == what.name;
            tally.shots +=
                shot && (event.weaponEvent == WeaponEvent::kShot || event.weaponEvent == WeaponEvent::kSwing);
            tally.explosions += event.kind == Kind::kExplosion;
            if (event.fighter == enemy && enemy >= 0 && (event.kind == Kind::kHurt || event.kind == Kind::kDeath)) {
                ++tally.hits;
                tally.damage += event.amount;
                tally.died = tally.died || event.kind == Kind::kDeath;
            }
            tally.picked = tally.picked || event.kind == Kind::kPickup;
        }
        if (what.kind == WeaponKind::kRepair || what.kind == WeaponKind::kShield)
            if (t > 2)
                break;
    }
    std::printf("  %s: ", what.name.c_str());
    if (what.kind == WeaponKind::kShield) {
        std::printf("a shield of %.0f, %s\n", self().shield()->shield(), self().shield()->shieldOn() ? "on" : "off");
        return tally.shots > 0;
    }
    if (what.kind == WeaponKind::kRepair) {
        std::printf("used %d times, with nothing to repair\n", tally.shots);
        return tally.shots > 0;
    }
    if (gives) {
        std::printf("%d dropped, %s in %.1f s: health %.0f, then %.0f\n", tally.shots,
                    tally.picked ? "one taken" : "none taken", t, before, self().body.health());
        return tally.picked;
    }
    std::printf("%d shots, %d hits, %d explosions, %.0f damage, the enemy %s after %.1f s\n", tally.shots, tally.hits,
                tally.explosions, tally.damage, tally.died ? "dead" : "alive", t);
    return tally.damage > 0;
}

bool Trial::fight(const SoldierClass &type) {
    begin(type);
    const size_t count = self().weapons.size();
    bool right = count > 0;
    for (size_t i = 0; i < count; ++i)
        right = use(type, i) && right;
    return right;
}

int cmdFight(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero fight <game folder> [map] [class]\n");
        return 2;
    }
    const std::string map = argc > 3 ? fs::toLower(argv[3]) : "nab1";
    const std::string only = argc > 4 ? fs::toLower(argv[4]) : "";
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2]);
    Battlefield field;
    if (!err) {
        err = Error::fail("no map " + map);
        for (const size_t file : mapFiles(catalog))
            if (fs::toLower(stdfs::path(catalog.files()[file]).stem().string()) == map)
                err = field.load(catalog, file);
    }
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const std::optional<StartPlace> start = field.start(kApart + 2);
    if (!start) {
        std::fprintf(stderr, "no open ground near a command post\n");
        return 1;
    }
    std::printf("%s: %zu things to bump into; from %.1f %.1f %.1f\n", map.c_str(), field.world().size(),
                start->place[0], start->place[1], start->place[2]);
    ClassBook book(catalog);
    std::set<std::string> done;
    size_t count = 0;
    size_t wrong = 0;
    for (const CatalogEntry &entry : catalog.entries()) {
        if (entry.tag != tag("entc") || !fs::toLower(catalog.files()[entry.file]).starts_with("side"))
            continue;
        LoadedChunk loaded;
        ObjectClass type;
        if (catalog.load(entry, loaded) || readClass(loaded.chunk(), type))
            continue;
        const std::string base = fs::toLower(type.base);
        if ((base != "soldier" && base != "walkerdroid") || (!only.empty() && fs::toLower(type.name) != only))
            continue;
        const SoldierClass *soldier = book.soldier(type.name, entry.file);
        // Sides have some of them again for each kind of map.
        if (!done.insert(fs::toLower(type.name)).second)
            continue;
        ++count;
        std::printf("%s, %.0f health\n", type.name.c_str(), soldier->maxHealth);
        const CatalogEntry *bones = catalog.find(tag("skel"), soldier->geometry, soldier->file);
        Skeleton skeleton;
        if (!bones || catalog.load(*bones, loaded) || readSkeleton(loaded.chunk(), skeleton)) {
            std::printf("  no bones: %s\n", soldier->geometry.c_str());
            ++wrong;
            continue;
        }
        AnimationBook animations(catalog);
        animations.addPeople(entry.file);
        if (!soldier->animations.empty())
            animations.add(soldier->animations, soldier->file);
        Trial trial(book, animations, skeleton, field, *start);
        const bool moved = trial.move(*soldier);
        const bool fought = trial.fight(*soldier);
        wrong += moved && fought ? 0 : 1;
    }
    std::printf("%zu classes of soldier fought, %zu of them wrong\n", count, wrong);
    return count > 0 && wrong == 0 ? 0 : 1;
}

const Commands kCommands("zero", {{"fight", "<game folder> [map] [class]",
                                   "put each class of soldier on a map, move it about, and use its weapons on an enemy",
                                   cmdFight}});

} // namespace
