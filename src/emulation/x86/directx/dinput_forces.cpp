// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectInput's force feedback, as Microsoft's documentation of
// IDirectInputEffect and IDirectInputDevice describes it; the GUIDs,
// structures and flags are the SDK's dinput.h.

#include "emulation/x86/directx/dinput_forces.h"

#include "common/maths.h"
#include "emulation/x86/directx/force_effects.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <string>
#include <utility>

namespace reluva::x86 {

namespace {

const char *const kIidEffect = "{e7e1f7c0-88d2-11d0-9ad0-00a0c9a06e35}";
// GUID_ConstantForce's, and with the first part one more each, the others'.
constexpr uint32_t kFirstEffect = 0x13541c20;
const char *const kEffectGuidRest = "-8e33-11d0-9ad0-00a0c9a06e35}";

constexpr uint32_t kDownloadSkipped = 3; // DI_DOWNLOADSKIPPED
constexpr uint32_t kErrDeviceNotReg = 0x80040154u;
constexpr uint32_t kErrUnsupported = 0x80004001u;
constexpr uint32_t kErrMoreData = 0x80040202u;
constexpr uint32_t kErrNotExclusive = 0x80040205u; // DIERR_NOTEXCLUSIVEACQUIRED
constexpr uint32_t kErrIncomplete = 0x80040206u;   // DIERR_INCOMPLETEEFFECT

// DIEFFECT's parts (DIEP_), and what SetParameters is to do besides.
constexpr uint32_t kDuration = 0x1;
constexpr uint32_t kSamplePeriod = 0x2;
constexpr uint32_t kGain = 0x4;
constexpr uint32_t kTrigger = 0x8;
constexpr uint32_t kTriggerRepeat = 0x10;
constexpr uint32_t kAxes = 0x20;
constexpr uint32_t kDirection = 0x40;
constexpr uint32_t kEnvelope = 0x80;
constexpr uint32_t kTypeSpecific = 0x100;
constexpr uint32_t kStartDelay = 0x200;
constexpr uint32_t kAllParts = 0x3ff;
constexpr uint32_t kStart = 0x20000000;
constexpr uint32_t kNoDownload = 0x80000000u;
// Its size, DirectX 5's and with the start delay DirectX 6 added.
constexpr uint32_t kSize5 = 52;
constexpr uint32_t kSize6 = 56;
constexpr uint32_t kEnvelopeSize = 20;
// Its flags (DIEFF_): how its axes are named, and its direction given.
constexpr uint32_t kById = 1;
constexpr uint32_t kByOffset = 2;
constexpr uint32_t kCartesian = 0x10;
constexpr uint32_t kPolar = 0x20;
constexpr uint32_t kSpherical = 0x40;
constexpr uint32_t kCoordinates = kCartesian | kPolar | kSpherical;
constexpr double kDegree = 3.14159265358979 / 180;

constexpr uint32_t kPropGain = 7;
constexpr uint32_t kPropLoad = 8;
constexpr uint32_t kPropAutoCentre = 9;
constexpr uint32_t kFull = 10000;

constexpr uint32_t kNameSize = 260;

std::string guidOf(DiEffect::Kind kind) {
    static const char kDigits[] = "0123456789ab";
    return std::string("{13541c2") + kDigits[kind] + kEffectGuidRest;
}

// The kind of a GUID in memory; nothing for one that can't be made: a
// custom force needs samples no controller here takes.
std::optional<DiEffect::Kind> kindAt(Cpu &c, uint32_t at) {
    DiEffect::Kind kind = DiEffect::kConstant;
    if (!c.valid(at, 16) || !DiEffect::kindOf(c.read32(at), kind) || kind == DiEffect::kCustom ||
        ComHost::guid(c, at) != guidOf(kind))
        return std::nullopt;
    return kind;
}

// The bytes of a kind's own parameters, for effects on `axes` axes: a
// condition has them for each, or once for all.
bool rightSize(DiEffect::Kind kind, uint32_t bytes, size_t axes) {
    if (kind == DiEffect::kConstant)
        return bytes == 4;
    if (kind == DiEffect::kRamp)
        return bytes == 8;
    if (kind < DiEffect::kSpring)
        return bytes == 16;
    return bytes == 24 || bytes == 24 * axes;
}

// DIEFFECTINFOA, or W with `wide`: size, GUID, type (DIEFT_), the parts
// that can be set, and while it plays, name.
uint32_t infoSize(bool wide) {
    return 32 + (wide ? 2 : 1) * kNameSize;
}
uint32_t typeOf(DiEffect::Kind kind) {
    // Both have a start delay; a force an envelope, a condition its own
    // strength and limit each way.
    constexpr uint32_t kForce = 0x8000 | 0x600;
    constexpr uint32_t kCondition = 0x8000 | 0x3800;
    return kind == DiEffect::kConstant ? 1 | kForce
           : kind == DiEffect::kRamp   ? 2 | kForce
           : kind < DiEffect::kSpring  ? 3 | kForce
                                       : 4 | kCondition;
}
void writeInfo(Cpu &c, uint32_t at, DiEffect::Kind kind, bool wide) {
    static const std::array<std::string_view, DiEffect::kCustom> kNames = {
        "Constant Force", "Ramp Force", "Square", "Sine",    "Triangle", "Sawtooth Up",
        "Sawtooth Down",  "Spring",     "Damper", "Inertia", "Friction"};
    std::memset(c.memory().data() + at, 0, infoSize(wide));
    c.write32(at, infoSize(wide));
    ComHost::writeGuid(c, at + 4, guidOf(kind));
    c.write32(at + 20, typeOf(kind));
    c.write32(at + 24, kAllParts);
    c.write32(at + 28, kAllParts);
    const std::string_view name = kNames[kind];
    for (uint32_t i = 0; i < name.size(); ++i)
        if (wide)
            c.write16(at + 32 + 2 * i, uint8_t(name[i]));
        else
            c.write8(at + 32 + i, uint8_t(name[i]));
}

// A direction on two axes as another of DIEFFECT's coordinates.
std::array<int32_t, 2> direction(const DiEffect &e, uint32_t coordinates) {
    if (coordinates == e.coordinates)
        return {e.direction[0], e.direction[1]};
    const double x = e.alongX();
    const double y = e.alongY();
    if (coordinates == kCartesian)
        return {int32_t(std::lround(x * kFull)), int32_t(std::lround(y * kFull))};
    const double angle = (coordinates == kPolar ? maths::atan2(x, -y) : maths::atan2(y, x)) / kDegree;
    const auto hundredths = int32_t(std::lround(angle * 100));
    return {hundredths < 0 ? hundredths + 36000 : hundredths, 0};
}

} // namespace

/** An IDirectInputEffect: what the program gave it, and what's played of it. */
class ForceFeedback::Effect : public ComObject {
public:
    ForceFeedback *owner = nullptr;
    std::weak_ptr<ForceDevice> device;
    std::shared_ptr<DiEffect> played = std::make_shared<DiEffect>(); // guarded by the owner's lock
    // What's only kept to be given back.
    uint32_t samplePeriod = 0;
    uint32_t trigger = 0xffffffffu; // DIEB_NOTRIGGER
    uint32_t triggerRepeat = 0;
    std::vector<int> axes; // force axes, in the program's order
    std::vector<uint8_t> typeSpecific;

    const ComInterface *query(const std::string &iid) override {
        return iid == kIidEffect ? &owner->_interface : nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        if (m == "Initialize")
            return kSOk;
        if (m == "Escape")
            return kErrUnsupported;
        if (m == "GetEffectGuid") {
            if (!c.valid(c.arg(1), 16))
                return kEInvalidArg;
            ComHost::writeGuid(c, c.arg(1), guidOf(played->kind));
            return kSOk;
        }
        if (m == "GetParameters")
            return get(c, c.arg(1), c.arg(2));
        if (m == "SetParameters")
            return set(c, c.arg(1), c.arg(2));
        if (m == "GetEffectStatus") {
            if (!c.valid(c.arg(1), 4))
                return kEInvalidArg;
            std::lock_guard<std::mutex> lock(owner->_mutex);
            c.write32(c.arg(1), played->active(owner->_process.now()) ? 1 : 0); // DIEGES_PLAYING
            return kSOk;
        }
        // The rest take the device.
        if (!held())
            return kErrNotExclusive;
        if (m == "Start")
            return start(c.arg(1), c.arg(2));
        if (m == "Download")
            return complete() ? kSOk : kErrIncomplete;
        std::lock_guard<std::mutex> lock(owner->_mutex); // Stop, Unload
        played->playing = false;
        return kSOk;
    }

    // GetParameters(DIEFFECT*, DIEP_): what's asked for, where the caller
    // has room for it.
    uint32_t get(Cpu &c, uint32_t p, uint32_t which) const {
        if (!sized(c, p))
            return kEInvalidArg;
        const auto d = device.lock();
        std::lock_guard<std::mutex> lock(owner->_mutex);
        const DiEffect &e = *played;
        if (which & kDuration)
            c.write32(p + 8, e.durationUs);
        if (which & kSamplePeriod)
            c.write32(p + 12, samplePeriod);
        if (which & kGain)
            c.write32(p + 16, e.gain);
        if (which & kTrigger)
            c.write32(p + 20, trigger);
        if (which & kTriggerRepeat)
            c.write32(p + 24, triggerRepeat);
        if (which & kStartDelay && c.read32(p) >= kSize6)
            c.write32(p + 52, e.startDelayUs);
        bool more = false;
        if (which & (kAxes | kDirection)) {
            const uint32_t flags = c.read32(p + 4);
            const auto n = uint32_t(axes.size());
            const bool room = c.read32(p + 28) >= n;
            more = !room;
            c.write32(p + 28, n);
            if (room && which & kAxes) {
                const uint32_t to = c.read32(p + 32);
                const uint32_t how = flags & kById ? kById : kByOffset;
                if (!c.valid(to, 4 * n))
                    return kEInvalidArg;
                for (uint32_t i = 0; i < n; ++i)
                    c.write32(to + 4 * i, d ? d->forceAxisName(axes[i], how == kById ? 2 : 1).value_or(0) : 0);
                c.write32(p + 4, (c.read32(p + 4) & ~(kById | kByOffset)) | how);
            }
            if (room && which & kDirection) {
                const uint32_t to = c.read32(p + 36);
                if (!c.valid(to, 4 * n))
                    return kEInvalidArg;
                // One axis has only a sign, which is cartesian.
                const uint32_t as = n != 2 || flags & e.coordinates ? e.coordinates
                                    : flags & kPolar                ? kPolar
                                    : flags & kSpherical            ? kSpherical
                                                                    : kCartesian;
                const std::array<int32_t, 2> values = direction(e, as);
                for (uint32_t i = 0; i < n; ++i)
                    c.write32(to + 4 * i, uint32_t(values[i]));
                c.write32(p + 4, (c.read32(p + 4) & ~kCoordinates) | as);
            }
        }
        if (which & kEnvelope) {
            const uint32_t to = c.read32(p + 40);
            if (!e.envelope) {
                c.write32(p + 40, 0);
            } else {
                if (!c.valid(to, kEnvelopeSize) || c.read32(to) != kEnvelopeSize)
                    return kEInvalidArg;
                c.write32(to + 4, e.attackLevel);
                c.write32(to + 8, e.attackUs);
                c.write32(to + 12, e.fadeLevel);
                c.write32(to + 16, e.fadeUs);
            }
        }
        if (which & kTypeSpecific) {
            const auto size = uint32_t(typeSpecific.size());
            const bool room = c.read32(p + 44) >= size;
            const uint32_t to = c.read32(p + 48);
            more = more || !room;
            c.write32(p + 44, size);
            if (room && !c.valid(to, size))
                return kEInvalidArg;
            if (room)
                std::copy(typeSpecific.begin(), typeSpecific.end(), c.memory().begin() + long(to));
        }
        return more ? kErrMoreData : kSOk;
    }

    // SetParameters(DIEFFECT*, DIEP_)
    uint32_t set(Cpu &c, uint32_t p, uint32_t which) {
        if (const uint32_t failed = take(c, p, which))
            return failed;
        if (which & kNoDownload)
            return kSOk;
        if (which & kStart)
            return held() ? start(1, 0) : kErrNotExclusive;
        return held() ? kSOk : kDownloadSkipped;
    }

    // Reads what a DIEFFECT gives for the parts in `which`; changes nothing
    // if any of it is wrong.
    uint32_t take(Cpu &c, uint32_t p, uint32_t which) {
        if (!sized(c, p))
            return kEInvalidArg;
        const uint32_t flags = c.read32(p + 4);
        std::vector<int> given = axes;
        if (which & kAxes) {
            const uint32_t n = c.read32(p + 28);
            const uint32_t from = c.read32(p + 32);
            const auto d = device.lock();
            if (!d || n < 1 || n > 2 || !c.valid(from, 4 * n) || !(flags & (kById | kByOffset)))
                return kEInvalidArg;
            given.clear();
            for (uint32_t i = 0; i < n; ++i) {
                const int axis = d->forceAxis(c.read32(from + 4 * i), flags & kById ? 2 : 1);
                if (axis < 0 || std::count(given.begin(), given.end(), axis))
                    return kEInvalidArg;
                given.push_back(axis);
            }
        }
        const uint32_t coordinates = flags & kCoordinates;
        if (which & kDirection && (given.empty() || !c.valid(c.read32(p + 36), uint32_t(4 * given.size())) ||
                                   (coordinates != kCartesian && coordinates != kPolar && coordinates != kSpherical) ||
                                   (coordinates == kPolar && given.size() != 2)))
            return kEInvalidArg;
        const uint32_t envelope = c.read32(p + 40);
        if (which & kEnvelope && envelope && (!c.valid(envelope, kEnvelopeSize) || c.read32(envelope) != kEnvelopeSize))
            return kEInvalidArg;
        const uint32_t bytes = c.read32(p + 44);
        const uint32_t specific = c.read32(p + 48);
        if (which & kTypeSpecific && (!rightSize(played->kind, bytes, given.size()) || !c.valid(specific, bytes)))
            return kEInvalidArg;

        const auto read = [&c](uint32_t at) { return c.read32(at); };
        std::lock_guard<std::mutex> lock(owner->_mutex);
        if (which & kAxes) {
            played->set(read, p, kAxes);
            axes = std::move(given);
            const auto x = std::find(axes.begin(), axes.end(), 0);
            played->xAxis = x == axes.end() ? -1 : int(x - axes.begin());
        }
        played->set(read, p, which & ~kAxes);
        if (which & kSamplePeriod)
            samplePeriod = c.read32(p + 12);
        if (which & kTrigger)
            trigger = c.read32(p + 20);
        if (which & kTriggerRepeat)
            triggerRepeat = c.read32(p + 24);
        if (which & kTypeSpecific)
            typeSpecific.assign(c.memory().begin() + long(specific), c.memory().begin() + long(specific + bytes));
        return kSOk;
    }

    uint32_t start(uint32_t iterations, uint32_t flags) {
        if (!complete())
            return kErrIncomplete;
        if (flags & 1) // DIES_SOLO: the others stop
            owner->stopAll();
        std::lock_guard<std::mutex> lock(owner->_mutex);
        played->playing = iterations > 0;
        played->startedMs = owner->_process.now();
        played->iterations = iterations;
        return kSOk;
    }

private:
    static bool sized(Cpu &c, uint32_t p) {
        return c.valid(p, 4) && (c.read32(p) == kSize5 || c.read32(p) == kSize6) && c.valid(p, c.read32(p));
    }
    bool complete() const { return !axes.empty() && !typeSpecific.empty(); }
    bool held() const {
        const auto d = device.lock();
        return d && d->holdsForces();
    }
};

ForceFeedback::ForceFeedback(Win32Process &process, ComHost &com)
    : _process(process), _com(com), _interface{"IDirectInputEffect",
                                               kIidEffect,
                                               {{"QueryInterface", 2},
                                                {"AddRef", 0},
                                                {"Release", 0},
                                                {"Initialize", 3},
                                                {"GetEffectGuid", 1},
                                                {"GetParameters", 2},
                                                {"SetParameters", 2},
                                                {"Start", 2},
                                                {"Stop", 0},
                                                {"GetEffectStatus", 1},
                                                {"Download", 0},
                                                {"Unload", 0},
                                                {"Escape", 1}}} {
}

ForceFeedback::~ForceFeedback() = default;

std::optional<uint32_t> ForceFeedback::invoke(std::string_view m, Cpu &c, const std::shared_ptr<ForceDevice> &device,
                                              bool wide) {
    if (m == "CreateEffect")
        return create(c, device);
    if (m == "EnumEffects")
        return list(c, wide);
    if (m == "EnumCreatedEffectObjects")
        return listCreated(c);
    if (m == "GetEffectInfo") { // (DIEFFECTINFO*, guid)
        const uint32_t p = c.arg(1);
        if (!c.valid(p, infoSize(wide)) || c.read32(p) != infoSize(wide))
            return kEInvalidArg;
        const auto kind = kindAt(c, c.arg(2));
        if (!kind)
            return kErrDeviceNotReg;
        writeInfo(c, p, *kind, wide);
        return kSOk;
    }
    if (m == "GetForceFeedbackState") {
        if (!c.valid(c.arg(1), 4))
            return kEInvalidArg;
        std::lock_guard<std::mutex> lock(_mutex);
        bool any = false;
        bool playing = false;
        for (const auto &weak : _effects)
            if (const auto e = weak.lock()) {
                any = true;
                playing = playing || e->active(_process.now());
            }
        // DIGFFS_: empty, stopped, paused, the actuators off or on, powered.
        c.write32(c.arg(1), (any ? 0u : 0x1u) | (playing ? 0u : 0x2u) | (_paused ? 0x4u : 0u) |
                                (_actuatorsOff ? 0x20u : 0x10u) | 0x40u);
        return kSOk;
    }
    if (m == "SendForceFeedbackCommand")
        return device->holdsForces() ? command(c.arg(1)) : kErrNotExclusive;
    return std::nullopt;
}

// CreateEffect(guid, DIEFFECT*, out, outer)
uint32_t ForceFeedback::create(Cpu &c, const std::shared_ptr<ForceDevice> &device) {
    const uint32_t out = c.arg(3);
    if (!c.valid(out, 4))
        return kEInvalidArg;
    c.write32(out, 0);
    const auto kind = kindAt(c, c.arg(1));
    if (!kind)
        return kErrDeviceNotReg;
    auto effect = std::make_shared<Effect>();
    effect->owner = this;
    effect->device = device;
    effect->played->kind = *kind;
    if (const uint32_t p = c.arg(2))
        if (const uint32_t failed = effect->take(c, p, kAllParts))
            return failed;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        std::erase_if(_effects, [](const std::weak_ptr<DiEffect> &e) { return e.expired(); });
        _effects.push_back(effect->played);
    }
    _com.define(_interface);
    c.write32(out, _com.pointer(effect, _interface));
    return kSOk;
}

// EnumEffects(callback(DIEFFECTINFO*, context), context, DIEFT_)
uint32_t ForceFeedback::list(Cpu &c, bool wide) {
    const uint32_t callback = c.arg(1);
    const uint32_t context = c.arg(2);
    const uint32_t type = c.arg(3) & 0xff; // 0: all
    if (!callback)
        return kEInvalidArg;
    const uint32_t info = _process.memory().alloc(infoSize(wide));
    if (!info)
        return kEOutOfMemory;
    for (int k = 0; k < DiEffect::kCustom; ++k) {
        const auto kind = DiEffect::Kind(k);
        if (type && type != (typeOf(kind) & 0xff))
            continue;
        writeInfo(c, info, kind, wide);
        uint32_t keepGoing = 0;
        if (Error e = c.call(callback, {info, context}, keepGoing))
            break;
        if (!keepGoing) // DIENUM_STOP
            break;
    }
    _process.memory().free(info);
    return kSOk;
}

// EnumCreatedEffectObjects(callback(IDirectInputEffect*, context), context, flags)
uint32_t ForceFeedback::listCreated(Cpu &c) {
    // No game has been seen to ask; answering that there are none would be
    // wrong for one that has made some.
    std::lock_guard<std::mutex> lock(_mutex);
    const bool none = std::all_of(_effects.begin(), _effects.end(), [](const auto &e) { return e.expired(); });
    return !c.arg(1) ? kEInvalidArg : none ? kSOk : kErrUnsupported;
}

// SendForceFeedbackCommand(DISFFC_): one of reset, stop all, pause,
// continue, the actuators on, or off.
uint32_t ForceFeedback::command(uint32_t flags) {
    if (flags == 0x1 || flags == 0x2)
        stopAll();
    std::lock_guard<std::mutex> lock(_mutex);
    switch (flags) {
    case 0x1:
        _paused = _actuatorsOff = false;
        return kSOk;
    case 0x2:
        return kSOk;
    case 0x4:
    case 0x8:
        _paused = flags == 0x4;
        return kSOk;
    case 0x10:
    case 0x20:
        _actuatorsOff = flags == 0x20;
        return kSOk;
    default:
        return kEInvalidArg;
    }
}

std::optional<uint32_t> ForceFeedback::property(Cpu &c, bool set, uint32_t which, uint32_t p) {
    if (which != kPropGain && which != kPropLoad && which != kPropAutoCentre)
        return std::nullopt;
    std::lock_guard<std::mutex> lock(_mutex);
    if (!set) {
        c.write32(p + 16, which == kPropGain ? _gain : which == kPropAutoCentre ? uint32_t(_autoCentre) : 0);
        return kSOk;
    }
    const uint32_t value = c.read32(p + 16);
    if (which == kPropLoad)
        return kErrUnsupported; // it can only be read
    if (value > (which == kPropGain ? kFull : 1))
        return kEInvalidArg;
    if (which == kPropGain)
        _gain = value;
    else
        _autoCentre = value != 0;
    return kSOk;
}

void ForceFeedback::setAcquired(bool acquired) {
    if (!acquired)
        stopAll();
    std::lock_guard<std::mutex> lock(_mutex);
    _acquired = acquired;
}

void ForceFeedback::stopAll() {
    std::lock_guard<std::mutex> lock(_mutex);
    for (const auto &weak : _effects)
        if (const auto e = weak.lock())
            e->playing = false;
}

GamepadForce ForceFeedback::sum(bool anyDirection) const {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_acquired || _actuatorsOff)
        return {};
    GamepadForce f;
    if (!_paused) {
        std::vector<std::shared_ptr<DiEffect>> kept;
        std::vector<const DiEffect *> playing;
        for (const auto &weak : _effects)
            if (auto e = weak.lock()) {
                playing.push_back(e.get());
                kept.push_back(std::move(e));
            }
        f = sumForces(playing, _gain, _process.now(), anyDirection);
    }
    f.autoCentre = _autoCentre;
    return f;
}

} // namespace reluva::x86
