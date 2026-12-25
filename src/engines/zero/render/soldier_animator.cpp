// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/soldier_animator.h"

#include "common/fs.h"
#include "common/maths.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/formats/ucfb.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <type_traits>
#include <numbers>

namespace reluva::zero {

namespace {

constexpr float kHalfTurn = std::numbers::pi_v<float>;
constexpr float kStill = 0.3f;       // metres a second (0x4a512f)
constexpr float kRuns = 5;           // (0x4a54f3)
constexpr float kStartsToRun = 5.5f; // when it isn't running yet
constexpr float kAlertFor = 2.25f;   // seconds after a shot
constexpr float kShortBlend = 0.15f;
constexpr float kProneBlend = 0.4f;
constexpr float kMostPart = 0.05f; // of a playback rate, that it's always at least

gfx::Mat4 aboutX(float angle) {
    const float s = maths::sin(angle);
    const float c = maths::cos(angle);
    return {1, 0, 0, 0, 0, c, s, 0, 0, -s, c, 0, 0, 0, 0, 1};
}

gfx::Mat4 aboutY(float angle) {
    const float s = maths::sin(angle);
    const float c = maths::cos(angle);
    return {c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 0, 0, 1};
}

const char *postureName(Posture posture) {
    static constexpr std::array<const char *, kPostures> kNames{"stand", "crouch", "prone"};
    return kNames[size_t(posture)];
}

} // namespace

float groundSpeed(const Animation &animation) {
    static const uint32_t kRoot = hashAnimationName("DummyRoot");
    for (const BoneTrack &track : animation.tracks)
        if (track.bone == kRoot && animation.frames > 1) {
            const gfx::Vec3 way = minus(track.moves.back(), track.moves.front());
            return maths::hypot(way[0], way[2]) * kAnimationRate / float(animation.frames - 1);
        }
    return 0;
}

namespace {

// Gives an animation the tracks it doesn't have from another, which lasts as
// long there.
void fill(Animation &animation, const Animation &from) {
    const size_t own = animation.tracks.size();
    for (const BoneTrack &track : from.tracks) {
        const auto end = animation.tracks.begin() + std::ptrdiff_t(own);
        if (std::any_of(animation.tracks.begin(), end, [&](const BoneTrack &has) { return has.bone == track.bone; }))
            continue;
        const auto fit = [&](const auto &keys) {
            std::decay_t<decltype(keys)> out;
            for (size_t i = 0; i < animation.frames && !keys.empty(); ++i)
                out.push_back(keys[i * (keys.size() - 1) / std::max<size_t>(1, animation.frames - 1)]);
            return out;
        };
        animation.tracks.push_back({track.bone, fit(track.turns), fit(track.moves)});
    }
}

} // namespace

void blendInto(std::vector<gfx::Mat4> &locals, const std::vector<gfx::Mat4> &other, float share) {
    for (size_t i = 0; i < locals.size() && i < other.size(); ++i) {
        gfx::Mat4 &m = locals[i];
        for (size_t k = 0; k < 16; ++k)
            m[k] += (other[i][k] - m[k]) * share;
        // Between two turns, made square again.
        const gfx::Vec3 x = unit(axisOf(m, 0), {1, 0, 0});
        const gfx::Vec3 z = unit(cross(x, axisOf(m, 1)), {0, 0, 1});
        m = frameOf(x, cross(z, x), z, originOf(m));
    }
}

void AnimationBook::addPeople(size_t file) {
    // As the program loads them (0x4a6000).
    for (const char *set : {"human_animation_0", "human_animation_1", "human_animation_2", "human_animation_3",
                            "human_animation_4", "human_animation_alert", "human_animation_fp"})
        add(set, file);
}

void AnimationBook::add(const std::string &set, size_t file) {
    if (!_added.insert(fs::toLower(set)).second)
        return;
    const CatalogEntry *entry = _catalog.find(tag("zaa_"), set, file);
    LoadedChunk loaded;
    auto read = std::make_unique<AnimationSet>();
    if (!entry || _catalog.load(*entry, loaded) || readAnimations(loaded.chunk(), *read))
        return;
    for (const Animation &animation : read->animations)
        _byName.emplace(animation.name, &animation);
    _sets.push_back(std::move(read));
}

const Animation *AnimationBook::find(std::string_view name) const {
    const auto it = _byName.find(hashAnimationName(name));
    return it != _byName.end() ? it->second : nullptr;
}

bool AnimationBook::has(const std::string &bank, const std::string &move) const {
    return find("human_" + bank + "_" + move) != nullptr;
}

// The program loads the rifle's first and the others over them (0x4a6000):
// many have the arms and the back only.
const Animation *AnimationBook::find(const std::string &bank, const std::string &move) const {
    const Animation *own = find("human_" + bank + "_" + move);
    const Animation *under = find("human_rifle_" + move);
    if (!own || !under || own == under)
        return own ? own : under;
    const auto [it, added] = _filled.try_emplace(own, *own);
    if (added)
        fill(it->second, *under);
    return &it->second;
}

void SoldierAnimator::hit(int from) {
    _sinceHit = 0;
    _hitFrom = from;
}

void SoldierAnimator::play(const Animation *animation, bool loops, float blend, float roll) {
    if (!animation || (animation == _lower.animation && loops == _lower.loops && roll == _lower.roll))
        return;
    // From one way of walking to another, in step.
    const float step = _lower.animation && _lower.loops && loops && _lower.animation->frames > 1
                           ? _lower.frame / float(_lower.animation->frames - 1)
                           : 0;
    if (_lower.animation) {
        std::vector<gfx::Mat4> now = localsOf(_lower);
        if (_blend > 0)
            blendInto(now, _before, _blend / _blendLength);
        _before = std::move(now);
        _blend = _blendLength = blend;
    }
    _lower = {animation, step * float(animation->frames - 1), 1, loops, roll};
}

// Its root stays where it is over the ground: the soldier's place moves it.
std::vector<gfx::Mat4> SoldierAnimator::localsOf(const Playing &playing) const {
    std::vector<gfx::Mat4> out = playing.animation->locals(_skeleton, playing.frame);
    const int root = _skeleton.find("DummyRoot");
    if (root >= 0) {
        gfx::Mat4 &m = out[size_t(root)];
        m[12] = _skeleton.bones[size_t(root)].local[12];
        m[14] = _skeleton.bones[size_t(root)].local[14];
        if (playing.roll != 0) {
            const gfx::Vec3 at = originOf(m);
            m = gfx::multiply(aboutY(playing.roll), m);
            std::copy(at.begin(), at.end(), m.begin() + 12);
        }
    }
    return out;
}

// Which way they go, and how fast, over the ground (0x4a5090).
void SoldierAnimator::chooseMove(const Soldier &body, const std::string &bank, float seconds) {
    const Posture posture = body.posture();
    const std::string name = postureName(posture);
    const float s = maths::sin(body.yaw());
    const float c = maths::cos(body.yaw());
    const gfx::Vec3 &velocity = body.velocity();
    const float ahead = velocity[0] * s + velocity[2] * c;
    const float left = velocity[0] * c - velocity[2] * s;
    const float speed = maths::hypot(ahead, left);
    const float blend = posture == Posture::kProne ? kProneBlend : kShortBlend;
    const bool alert = _sinceShot < kAlertFor;
    const auto find = [&](const std::string &move) {
        const std::string own = name + "_" + move;
        return _book.find(bank, alert && _book.has(bank, own + "_alert") ? own + "_alert" : own);
    };
    float travel = 0;
    if (speed < kStill) {
        constexpr float kTurnsFrom = 1; // radians a second
        const Animation *turn =
            std::abs(_turning) > kTurnsFrom ? find(_turning > 0 ? "turnleft" : "turnright") : nullptr;
        play(turn ? turn : find("idle_emote"), true, blend);
    } else {
        const Animation *move = nullptr;
        if (posture == Posture::kProne && std::abs(left) > std::abs(ahead)) {
            move = find(left > 0 ? "walkleft" : "walkright");
        } else {
            const bool back = ahead < -0.1f * std::abs(left);
            const std::string way = back ? "backward" : "forward";
            const bool runs = _lower.animation && _lower.animation == find("run" + way);
            if (posture == Posture::kStand && speed > (runs ? kRuns : kStartsToRun))
                move = find("run" + way);
            if (!move)
                move = find("walk" + way);
            travel = back ? maths::atan2(-left, -ahead) : maths::atan2(left, ahead);
        }
        play(move, true, blend);
        const float own = move ? groundSpeed(*move) : 0;
        if (own > 0)
            _lower.rate = kMostPart + (1 - kMostPart) * speed / own;
    }
    constexpr float kTurnsIn = 0.1f; // seconds, nearly there
    _bend.travel += (travel - _bend.travel) * std::min(1.0f, seconds / kTurnsIn);
}

void SoldierAnimator::chooseThrown(const Soldier &body) {
    static constexpr std::array<const char *, 4> kWays{"front", "back", "left", "right"};
    const size_t way = size_t(std::clamp(body.fellTowards(), 0, 3));
    if (_state != SoldierState::kThrown)
        _landed = false;
    // Hit from the front they fall on their back.
    const std::string side = way == 0 ? "back" : "front";
    if (!body.onGround() && !_landed) {
        play(_book.find("rifle", std::string("thrown_flying") + kWays[way]), true, 0.1f);
    } else if (!_landed) {
        _landed = true;
        play(_book.find("rifle", "thrown_land" + side + "soft"), false, 0.1f);
    } else if (_lower.frame >= float(_lower.animation->frames - 1)) {
        play(_book.find("rifle", "stand_getup" + side), false, 0.1f);
    }
}

void SoldierAnimator::choose(const Soldier &body, const std::string &bank, float seconds) {
    const SoldierState state = body.state();
    const SoldierState before = _state;
    const bool entered = state != before;
    if (state != SoldierState::kStand && state != SoldierState::kCrouch && state != SoldierState::kProne)
        _bend.travel = 0;
    switch (state) {
    case SoldierState::kJump:
        play(_book.find(bank, "jump"), false, kShortBlend);
        break;
    case SoldierState::kFall:
        play(_book.find(bank, "fall"), false, kShortBlend);
        break;
    case SoldierState::kJet:
        play(_book.find("rifle", "jetpack_hover"), true, 0.3f);
        break;
    case SoldierState::kLandHard:
        play(_book.find(bank, "landhard"), false, 0.05f);
        break;
    case SoldierState::kLandLight:
        play(_book.find(bank, "landsoft"), false, 0.05f);
        break;
    case SoldierState::kRollLeft:
        play(_book.find(bank, "diveforward"), false, 0.1f, kHalfTurn / 2);
        break;
    case SoldierState::kRollRight:
        play(_book.find(bank, "diveforward"), false, 0.1f, -kHalfTurn / 2);
        break;
    case SoldierState::kThrown:
        chooseThrown(body);
        break;
    case SoldierState::kDead: {
        static constexpr std::array<const char *, 4> kDeaths{"backward", "forward", "right", "left"};
        if (entered)
            play(_book.find("rifle",
                            std::string("stand_death_") + kDeaths[size_t(std::clamp(body.fellTowards(), 0, 3))]),
                 false, 0.1f);
        break;
    }
    default: {
        // On the way between standing and lying, unless they start to move.
        if (entered) {
            const char *between = nullptr;
            if (state == SoldierState::kProne)
                between = before == SoldierState::kCrouch ? "crouch_getdown_prone" : "stand_getdown_prone";
            else if (before == SoldierState::kProne)
                between = state == SoldierState::kCrouch ? "prone_getup_crouch" : "prone_getup_stand";
            if (between)
                play(_book.find(bank, between), false, kShortBlend);
        }
        const bool busy = _lower.animation && !_lower.loops && _lower.frame < float(_lower.animation->frames - 1);
        const bool between =
            body.stateTime() < 1.6f && busy &&
            (state == SoldierState::kProne || state == SoldierState::kStand || state == SoldierState::kCrouch);
        constexpr float kMoves = 1;
        const bool moves = maths::hypot(body.velocity()[0], body.velocity()[2]) > kMoves;
        if (!between || (moves && !entered))
            chooseMove(body, bank, seconds);
        break;
    }
    }
    _state = state;
}

// Its set has names of its own: steps from one foot to the other, and
// folding up to roll.
void SoldierAnimator::chooseDroideka(const Soldier &body) {
    const SoldierState state = body.state();
    const float speed = length({body.velocity()[0], 0, body.velocity()[2]});
    const bool over = !_lower.animation || _lower.frame >= float(_lower.animation->frames - 1);
    switch (state) {
    case SoldierState::kFold:
        play(_book.find("fold"), false, 0);
        break;
    case SoldierState::kUnfold:
        play(_book.find("unfold"), false, 0);
        break;
    case SoldierState::kBall: {
        play(_book.find("roll"), true, 0);
        const float own = 2 * kHalfTurn * body.type().ballRadius;
        if (_lower.animation && _lower.loops)
            _lower.rate = speed / own * float(_lower.animation->frames - 1) / kAnimationRate;
        break;
    }
    case SoldierState::kDead:
        play(_book.find("death01"), false, 0.1f);
        break;
    default:
        if (speed < kStill) {
            constexpr float kTurnsFrom = 0.3f;
            const char *turn = _turning > 0 ? "turnl" : "turnr";
            play(_book.find(std::abs(_turning) > kTurnsFrom ? turn : "idle"), true, 0.2f);
        } else {
            const Animation *steps[] = {_book.find("walk_leftfoot_rightfoot"), _book.find("walk_rightfoot_leftfoot")};
            const bool walks = _lower.animation == steps[0] || _lower.animation == steps[1];
            if (!walks || over) {
                _leftFoot = !_leftFoot;
                play(steps[_leftFoot ? 0 : 1], false, walks ? 0 : 0.2f);
            }
            if (const float own = _lower.animation ? groundSpeed(*_lower.animation) : 0; own > 0)
                _lower.rate = speed / own;
        }
        break;
    }
    _state = state;
}

bool SoldierAnimator::hangsFrom(int bone, int from) const {
    for (size_t n = 0; bone >= 0 && n < _skeleton.bones.size(); ++n) {
        if (bone == from)
            return true;
        bone = _skeleton.bones[size_t(bone)].parent;
    }
    return false;
}

// Turns a bone and all that hangs from it about where it is.
void SoldierAnimator::turnFrom(int bone, const gfx::Mat4 &turn) {
    if (bone < 0)
        return;
    const gfx::Vec3 at = originOf(_pose[size_t(bone)]);
    for (size_t i = 0; i < _pose.size(); ++i) {
        if (!hangsFrom(int(i), bone))
            continue;
        const gfx::Vec3 place = plus(at, turned(turn, minus(originOf(_pose[i]), at)));
        _pose[i] = gfx::multiply(turn, _pose[i]);
        std::copy(place.begin(), place.end(), _pose[i].begin() + 12);
    }
}

void SoldierAnimator::playUpper(const Animation *animation, float frame) {
    if (!animation)
        return;
    _upper = {animation, std::min(frame, float(animation->frames - 1)), 1, false, 0};
    _upperShare = 1;
}

// A foot has come down when it becomes the lower one.
void SoldierAnimator::findStep(const Soldier &body) {
    _step = Step::kNone;
    const int left = _skeleton.find("bone_l_foot");
    const int right = _skeleton.find("bone_r_foot");
    const gfx::Vec3 &velocity = body.velocity();
    constexpr float kMoves = 0.5f; // metres a second
    const bool walks = body.onGround() && body.canFire() && maths::hypot(velocity[0], velocity[2]) > kMoves;
    if (left < 0 || right < 0 || size_t(std::max(left, right)) >= _pose.size() || !walks)
        return;
    const float between = _pose[size_t(left)][13] - _pose[size_t(right)][13];
    constexpr float kSame = 0.02f;
    if (std::abs(between) < kSame || (between < 0) == _leftLower)
        return;
    _leftLower = between < 0;
    _step = _leftLower ? Step::kLeft : Step::kRight;
}

void SoldierAnimator::ride(float seconds, const Animation &pose) {
    _state = SoldierState::kRide;
    _step = Step::kNone;
    _lower.frame = _lower.animation == &pose ? _lower.frame + seconds * kAnimationRate : 0;
    _lower = {.animation = &pose, .frame = std::fmod(_lower.frame, float(std::max<size_t>(pose.frames, 2) - 1))};
    _pose = _skeleton.pose(pose.locals(_skeleton, _lower.frame));
}

void SoldierAnimator::hold(const Animation &pose, float across, float up) {
    _state = SoldierState::kRide;
    _step = Step::kNone;
    _lower = {};
    const float column = std::floor(std::clamp(across, 0.0f, 1.999f));
    const float row = std::floor(std::clamp(up, 0.0f, 1.999f));
    const auto at = [&](float right, float down) {
        return pose.locals(_skeleton, std::min((row + down) * 3 + column + right, float(pose.frames - 1)));
    };
    std::vector<gfx::Mat4> upper = at(0, 0);
    blendInto(upper, at(1, 0), std::clamp(across - column, 0.0f, 1.0f));
    std::vector<gfx::Mat4> lower = at(0, 1);
    blendInto(lower, at(1, 1), std::clamp(across - column, 0.0f, 1.0f));
    blendInto(upper, lower, std::clamp(up - row, 0.0f, 1.0f));
    _pose = _skeleton.pose(upper);
}

void SoldierAnimator::update(float seconds, const Soldier &body, const Weapon *weapon) {
    const bool droideka = body.type().kind == SoldierClass::Kind::kDroideka;
    const float turn = std::remainder(body.yaw() - _lastYaw, 2 * kHalfTurn);
    _lastYaw = body.yaw();
    if (seconds > 0)
        _turning += (turn / seconds - _turning) * std::min(1.0f, seconds * 10);
    _sinceShot += seconds;
    _sinceHit += seconds;
    _blend = std::max(0.0f, _blend - seconds);

    const std::string bank = weapon && !weapon->type().bank.empty() ? fs::toLower(weapon->type().bank) : "rifle";
    if (_lower.animation) {
        _lower.frame += seconds * kAnimationRate * _lower.rate;
        const float last = float(_lower.animation->frames - 1);
        if (_lower.loops && last > 0)
            _lower.frame = std::fmod(_lower.frame, last);
        else
            _lower.frame = std::min(_lower.frame, last);
    }
    if (droideka)
        chooseDroideka(body);
    else
        choose(body, bank, seconds);
    if (!_lower.animation) {
        _pose = _skeleton.restPose();
        return;
    }

    std::vector<gfx::Mat4> locals = localsOf(_lower);
    if (_blend > 0)
        blendInto(locals, _before, _blend / _blendLength);
    if (droideka) {
        _pose = _skeleton.pose(locals);
        return;
    }

    // The arms' own: a shot, a reload, or a hit taken.
    constexpr float kArmsBack = 6; // how fast they go back to the rest's, a second
    _upperShare = std::max(0.0f, _upperShare - seconds * kArmsBack);
    const std::string posture = postureName(body.posture());
    if (weapon && weapon->state() == WeaponState::kReload && body.canFire()) {
        const Animation *reload = _book.find(bank, posture + "_reload");
        // As long as the weapon takes.
        if (reload && weapon->type().reloadTime > 0)
            playUpper(reload, weapon->stateTime() / weapon->type().reloadTime * float(reload->frames - 1));
    } else if (body.canFire()) {
        const Animation *shoot = _book.find(bank, posture + "_shoot");
        const Animation *hurt =
            _book.find("rifle", std::string("stand_hit") +
                                    std::array{"front", "back", "left", "right"}[size_t(std::clamp(_hitFrom, 0, 3))]);
        if (shoot && _sinceShot * kAnimationRate < float(shoot->frames))
            playUpper(shoot, _sinceShot * kAnimationRate);
        else if (hurt && _sinceHit * kAnimationRate < float(hurt->frames))
            playUpper(hurt, _sinceHit * kAnimationRate);
    } else {
        _upperShare = 0;
    }
    const int spine = _skeleton.find("bone_a_spine");
    if (_upperShare > 0 && _upper.animation && spine >= 0) {
        std::vector<gfx::Mat4> mixed = locals;
        blendInto(mixed, _upper.animation->locals(_skeleton, _upper.frame), _upperShare);
        for (size_t i = 0; i < locals.size(); ++i)
            if (hangsFrom(int(i), spine))
                locals[i] = mixed[i];
    }
    _pose = _skeleton.pose(locals);
    findStep(body);

    // The legs go one way and the arms point another, the back between them.
    _bend.pitch = body.canFire() ? body.pitch() : _bend.pitch * std::max(0.0f, 1 - seconds * kArmsBack);
    turnFrom(_skeleton.find("DummyRoot"), aboutY(_bend.travel));
    const std::array<int, 3> back{spine, _skeleton.find("bone_b_spine"), _skeleton.find("bone_ribcage")};
    for (const int bone : back)
        turnFrom(bone, aboutY(-_bend.travel / float(back.size())));
    for (const int bone : back)
        turnFrom(bone, aboutX(-_bend.pitch / float(back.size())));
}

} // namespace reluva::zero
