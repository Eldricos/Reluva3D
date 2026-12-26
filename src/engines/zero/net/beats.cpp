// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/net/beats.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero {

namespace {

enum Button : uint16_t {
    kJump = 1,
    kPosture = 2,
    kFire = 4,
    kFireOther = 8,
    kReload = 16,
    kZoom = 32,
    kUse = 64,
    kFirstPerson = 128,
    kReady = 256,
    kDying = 512,
};

// What's written of moves.
enum Part : uint8_t {
    kHasWays = 1,
    kHasTurn = 2,
    kHasLook = 4,
    kHasButtons = 8,
    kHasChanges = 16,
    kHasChoice = 32,
};

enum BeatFlag : uint8_t { kStill = 1, kHasPeople = 2 };

constexpr size_t kLongestName = 64;

int16_t partsOf(float value, int parts) {
    const float whole = std::round(value * float(parts));
    return int16_t(std::clamp(whole, -32767.0f, 32767.0f));
}

int8_t wayOf(float value) {
    return int8_t(partsOf(std::clamp(value, -1.0f, 1.0f), Moves::kWays));
}

int8_t signOf(int value) {
    return int8_t(std::clamp(value, -1, 1));
}

} // namespace

Moves Moves::of(const Orders &orders) {
    const Controls &c = orders.controls;
    Moves out;
    out.forward = wayOf(c.forward);
    out.strafe = wayOf(c.strafe);
    out.turn = partsOf(c.turn, kTurns);
    out.look = partsOf(c.look, kTurns);
    const auto button = [&](bool down, Button bit) { out.buttons = uint16_t(out.buttons | (down ? bit : 0)); };
    button(c.jump, kJump);
    button(c.posture, kPosture);
    button(c.fire, kFire);
    button(c.fireOther, kFireOther);
    button(c.reload, kReload);
    button(c.zoom, kZoom);
    button(c.use, kUse);
    button(orders.firstPerson, kFirstPerson);
    button(orders.ready, kReady);
    button(orders.dying, kDying);
    out.change = signOf(c.change);
    out.changeOther = signOf(c.changeOther);
    out.changeSeat = signOf(c.changeSeat);
    out.team = uint8_t(orders.team);
    out.unit = uint8_t(std::max(orders.unit, 0));
    out.post = orders.post < 0 || orders.post >= kNoPost ? kNoPost : uint8_t(orders.post);
    return out;
}

Orders Moves::ordersFor(int step) const {
    return ordersFor(1.0f / kBeatSteps, step == 0);
}

Orders Moves::ordersFor(float share, bool first) const {
    Orders out;
    Controls &c = out.controls;
    c.forward = float(forward) / kWays;
    c.strafe = float(strafe) / kWays;
    c.turn = float(turn) / kTurns * share;
    c.look = float(look) / kTurns * share;
    c.jump = (buttons & kJump) != 0;
    c.posture = (buttons & kPosture) != 0;
    c.fire = (buttons & kFire) != 0;
    c.fireOther = (buttons & kFireOther) != 0;
    c.reload = (buttons & kReload) != 0;
    c.zoom = (buttons & kZoom) != 0;
    c.use = (buttons & kUse) != 0;
    if (first) {
        c.change = change;
        c.changeOther = changeOther;
        c.changeSeat = changeSeat;
    }
    out.firstPerson = (buttons & kFirstPerson) != 0;
    out.ready = (buttons & kReady) != 0;
    out.dying = (buttons & kDying) != 0;
    out.team = team;
    out.unit = unit;
    out.post = post == kNoPost ? -1 : int(post);
    return out;
}

Moves Moves::held() const {
    Moves out = *this;
    out.turn = out.look = 0;
    out.change = out.changeOther = out.changeSeat = 0;
    out.buttons = uint16_t(out.buttons & ~kDying);
    return out;
}

Moves Moves::with(const Moves &next) const {
    Moves out = next;
    const auto sum = [](int16_t a, int16_t b) { return int16_t(std::clamp(int(a) + b, -32767, 32767)); };
    out.turn = sum(turn, next.turn);
    out.look = sum(look, next.look);
    // Something pressed in either was pressed.
    constexpr uint16_t kPresses = kJump | kPosture | kFire | kFireOther | kReload | kZoom | kUse | kDying;
    out.buttons = uint16_t(out.buttons | (buttons & kPresses));
    out.change = signOf(change + next.change);
    out.changeOther = signOf(changeOther + next.changeOther);
    out.changeSeat = signOf(changeSeat + next.changeSeat);
    return out;
}

void Moves::write(MemoryWriteStream &out, const Moves &before) const {
    const Moves was = before.held();
    uint8_t parts = 0;
    const auto mark = [&](bool has, Part part) { parts = uint8_t(parts | (has ? part : 0)); };
    mark(forward != was.forward || strafe != was.strafe, kHasWays);
    mark(turn != 0, kHasTurn);
    mark(look != 0, kHasLook);
    mark(buttons != was.buttons, kHasButtons);
    mark(change != 0 || changeOther != 0 || changeSeat != 0, kHasChanges);
    mark(team != was.team || unit != was.unit || post != was.post, kHasChoice);
    out.writeByte(parts);
    if (parts & kHasWays)
        out.writeByte(uint8_t((forward & 15) | (strafe & 15) << 4));
    if (parts & kHasTurn)
        out.writeUint16LE(uint16_t(turn));
    if (parts & kHasLook)
        out.writeUint16LE(uint16_t(look));
    if (parts & kHasButtons)
        out.writeUint16LE(buttons);
    if (parts & kHasChanges)
        out.writeByte(uint8_t((change & 3) | (changeOther & 3) << 2 | (changeSeat & 3) << 4));
    if (parts & kHasChoice) {
        out.writeByte(team);
        out.writeByte(unit);
        out.writeByte(post);
    }
}

bool Moves::read(ReadStream &in, const Moves &before) {
    *this = before.held();
    const uint8_t parts = in.readByte();
    // A few bits as a number with a sign.
    const auto small = [](int bits, int size) { return int8_t(bits >= 1 << (size - 1) ? bits - (1 << size) : bits); };
    if (parts & kHasWays) {
        const uint8_t both = in.readByte();
        forward = std::max<int8_t>(small(both & 15, 4), -kWays);
        strafe = std::max<int8_t>(small(both >> 4, 4), -kWays);
    }
    if (parts & kHasTurn)
        turn = in.readSint16LE();
    if (parts & kHasLook)
        look = in.readSint16LE();
    if (parts & kHasButtons)
        buttons = in.readUint16LE();
    if (parts & kHasChanges) {
        const uint8_t all = in.readByte();
        change = signOf(small(all & 3, 2));
        changeOther = signOf(small(all >> 2 & 3, 2));
        changeSeat = signOf(small(all >> 4 & 3, 2));
    }
    if (parts & kHasChoice) {
        team = in.readByte();
        unit = in.readByte();
        post = in.readByte();
    }
    return !in.eos();
}

std::vector<uint8_t> BeatCoder::write(const Beat &beat) {
    MemoryWriteStream out;
    out.writeByte(uint8_t((beat.isStill ? kStill : 0) | (beat.changes.empty() ? 0 : kHasPeople)));
    if (!beat.changes.empty()) {
        out.writeByte(uint8_t(beat.changes.size()));
        for (const Beat::Change &change : beat.changes) {
            out.writeByte(change.seat);
            out.writeByte(change.comes ? change.team : 0);
            if (change.comes) {
                const std::string name = change.name.substr(0, kLongestName);
                out.writeByte(uint8_t(name.size()));
                out.writeString(name);
            }
            _last[change.seat] = {};
        }
    }
    // Most do what they did a beat ago.
    for (size_t seat = 0; seat < kMostPeople; ++seat) {
        if (beat.moves[seat] == _last[seat].held())
            continue;
        out.writeByte(uint8_t(seat));
        beat.moves[seat].write(out, _last[seat]);
    }
    _last = beat.moves;
    return out.data();
}

bool BeatCoder::read(const std::vector<uint8_t> &data, Beat &beat) {
    MemoryReadStream in(data);
    beat.changes.clear();
    const uint8_t flags = in.readByte();
    beat.isStill = (flags & kStill) != 0;
    for (int left = flags & kHasPeople ? in.readByte() : 0; left > 0 && !in.eos(); --left) {
        Beat::Change change;
        change.seat = in.readByte();
        change.team = in.readByte();
        change.comes = change.team != 0;
        if (change.comes)
            change.name = in.readFixedString(in.readByte());
        if (change.seat >= kMostPeople || change.team > 2)
            return false;
        _last[change.seat] = {};
        beat.changes.push_back(std::move(change));
    }
    for (Moves &moves : _last)
        moves = moves.held();
    while (!in.eos() && in.pos() < in.size()) {
        const uint8_t seat = in.readByte();
        if (seat >= kMostPeople || !_last[seat].read(in, _last[seat]))
            return false;
    }
    beat.moves = _last;
    return !in.eos();
}

} // namespace reluva::zero
