// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectInput, as the DirectX 7 documentation describes it. Interface
// method orders, GUIDs and structure layouts are the SDK's dinput.h.

#include "emulation/x86/directx/dinput.h"

#include "emulation/x86/com.h"
#include "emulation/x86/directx/force_effects.h"

#include <algorithm>
#include <cstring>
#include <deque>
#include <mutex>
#include <string_view>

namespace reluva::x86 {

namespace {

const char *const kIidDirectInput = "{89521360-aa8a-11cf-bfc7-444553540000}";
const char *const kIidDirectInput2 = "{5944e662-aa8a-11cf-bfc7-444553540000}";
const char *const kIidDirectInput7 = "{9a4cb684-236d-11d3-8e9d-00c04f6844ae}";
const char *const kIidDevice = "{5944e680-c92e-11cf-bfc7-444553540000}";
const char *const kIidDevice2 = "{5944e682-c92e-11cf-bfc7-444553540000}";
const char *const kIidDevice7 = "{57d7c6bc-2356-11d3-8e9d-00c04f6844ae}";
const char *const kSysMouse = "{6f1d2b60-d5a0-11cf-bfc7-444553540000}";
const char *const kSysKeyboard = "{6f1d2b61-d5a0-11cf-bfc7-444553540000}";
const char *const kXAxis = "{a36d02e0-c9f3-11cf-bfc7-444553540000}";
const char *const kYAxis = "{a36d02e1-c9f3-11cf-bfc7-444553540000}";
const char *const kZAxis = "{a36d02e2-c9f3-11cf-bfc7-444553540000}";
const char *const kButton = "{a36d02f0-c9f3-11cf-bfc7-444553540000}";
const char *const kKey = "{55728220-d33c-11cf-bfc7-444553540000}";

constexpr uint32_t kOk = 0;
constexpr uint32_t kNoEffect = 1;
constexpr uint32_t kBufferOverflow = 1;
constexpr uint32_t kErrInvalidParam = 0x80070057u;
constexpr uint32_t kErrNotAcquired = 0x8007000cu;
constexpr uint32_t kErrDeviceNotReg = 0x80040154u;
constexpr uint32_t kErrNotFound = 0x80070002u;
constexpr uint32_t kErrUnsupported = 0x80004001u;
// Data format object types (DIDFT_).
constexpr uint32_t kTypeAxis = 0x3;
constexpr uint32_t kTypeButton = 0xc;
constexpr uint32_t kTypeAnyInstance = 0xffff;
constexpr uint32_t kTypeOptional = 0x80000000u;
constexpr uint32_t kRelativeAxes = 2; // DIDF_RELAXIS
constexpr uint32_t kDevTypeMouse = 2;
constexpr uint32_t kDevTypeKeyboard = 3;
constexpr uint32_t kDevTypeJoystick = 0x204; // DIDEVTYPE_JOYSTICK, DIDEVTYPEJOYSTICK_TRADITIONAL
constexpr uint32_t kForcesOnly = 0x100;      // DIEDFL_FORCEFEEDBACK
constexpr uint32_t kStartNow = 0x20000000;   // DIEP_START
// Reluva's own: the force joystick as an instance, as a product, and its force driver.
const char *const kForceJoystick = "{52654c76-0001-11d0-8000-52654c757661}";
const char *const kForceProduct = "{52654c76-0002-11d0-8000-52654c757661}";
const char *const kForceDriver = "{52654c76-0003-11d0-8000-52654c757661}";
const char *const kIidEffect = "{e7e1f7c0-88d2-11d0-9ad0-00a0c9a06e35}";

const std::vector<ComInterface::Method> kUnknown = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};
std::vector<ComInterface::Method> with(std::vector<ComInterface::Method> m) {
    m.insert(m.begin(), kUnknown.begin(), kUnknown.end());
    return m;
}
std::vector<ComInterface::Method> first(const std::vector<ComInterface::Method> &m, size_t n) {
    return {m.begin(), m.begin() + long(n)};
}

const std::vector<ComInterface::Method> kDirectInput7 = with({
    {"CreateDevice", 3},
    {"EnumDevices", 4},
    {"GetDeviceStatus", 1},
    {"RunControlPanel", 2},
    {"Initialize", 2},
    {"FindDevice", 3},     // 2
    {"CreateDeviceEx", 4}, // 7
});
const std::vector<ComInterface::Method> kDevice7 = with({
    {"GetCapabilities", 1},
    {"EnumObjects", 3},
    {"GetProperty", 2},
    {"SetProperty", 2},
    {"Acquire", 0},
    {"Unacquire", 0},
    {"GetDeviceState", 2},
    {"GetDeviceData", 4},
    {"SetDataFormat", 1},
    {"SetEventNotification", 1},
    {"SetCooperativeLevel", 2},
    {"GetObjectInfo", 3},
    {"GetDeviceInfo", 1},
    {"RunControlPanel", 2},
    {"Initialize", 3},
    {"CreateEffect", 4},
    {"EnumEffects", 3},
    {"GetEffectInfo", 2},
    {"GetForceFeedbackState", 1},
    {"SendForceFeedbackCommand", 1},
    {"EnumCreatedEffectObjects", 3},
    {"Escape", 1},
    {"Poll", 0},
    {"SendDeviceData", 4}, // 2
    {"EnumEffectsInFile", 4},
    {"WriteEffectToFile", 4}, // 7
});

const std::vector<ComInterface::Method> kEffect = with({
    {"Initialize", 3},
    {"GetEffectGuid", 1},
    {"GetParameters", 2},
    {"SetParameters", 2},
    {"Start", 2},
    {"Stop", 0},
    {"GetEffectStatus", 1},
    {"Download", 0},
    {"Unload", 0},
    {"Escape", 1},
});

} // namespace

struct DirectInput::State {
    Win32Process &process;
    Cpu &cpu;
    ComHost com;
    ComInterface directInput{"IDirectInputA", kIidDirectInput, first(kDirectInput7, 8)};
    ComInterface directInput2{"IDirectInput2A", kIidDirectInput2, first(kDirectInput7, 9)};
    ComInterface directInput7{"IDirectInput7A", kIidDirectInput7, kDirectInput7};
    ComInterface device{"IDirectInputDeviceA", kIidDevice, first(kDevice7, 18)};
    ComInterface device2{"IDirectInputDevice2A", kIidDevice2, first(kDevice7, 27)};
    ComInterface device7{"IDirectInputDevice7A", kIidDevice7, kDevice7};
    ComInterface effect{"IDirectInputEffect", kIidEffect, kEffect};
    int miceHeld = 0; // mice acquired exclusively
    // Force feedback: the joystick attached, by name; the effects the
    // program has made, its device's gain (DIPROP_FFGAIN) and centring
    // (DIPROP_AUTOCENTER), and what SendForceFeedbackCommand has set.
    mutable std::mutex forceLock; // guards what follows
    std::string forceJoystick;
    std::vector<std::weak_ptr<DiEffect>> effects;
    uint32_t forceGain = 10000;
    bool autoCentre = false;
    bool forcePaused = false;
    bool actuatorsOff = false;
    // Every effect made and not released. With forceLock held.
    std::vector<std::shared_ptr<DiEffect>> allEffects() {
        std::vector<std::shared_ptr<DiEffect>> all;
        std::erase_if(effects, [&](const std::weak_ptr<DiEffect> &e) {
            if (auto held = e.lock())
                all.push_back(std::move(held));
            return e.expired();
        });
        return all;
    }
    explicit State(Win32Process &p) : process(p), cpu(p.cpu()), com(p) {}
};

namespace {

// The system mouse (3 axes, 4 buttons) or keyboard (256 keys by scan code).
class Device : public ComObject {
public:
    DirectInput::State *s = nullptr;
    bool mouse = false;
    bool acquired = false;
    bool exclusive = false; // DISCL_EXCLUSIVE
    bool counted = false;   // in State::miceHeld
    // The data format: each object's place in the program's data.
    struct Object {
        enum class Kind { kAxis, kButton, kKey } kind;
        int index;       // axis 0-2, button 0-7, key scan code
        uint32_t offset; // in the data
    };
    std::vector<Object> objects;
    uint32_t dataSize = 0;
    bool relative = true;
    // The device's state: each axis's position, and its movement since the
    // last read.
    int axes[3]{};
    int motion[3]{};
    bool buttons[8]{};
    bool keys[256]{};
    // Buffered changes (DIDEVICEOBJECTDATA's offset, data, time, sequence).
    struct Event {
        uint32_t offset;
        uint32_t data;
        uint32_t time;
        uint32_t sequence;
    };
    std::deque<Event> buffer;
    uint32_t bufferSize = 0;
    uint32_t sequence = 0;
    bool overflowed = false;

    const ComInterface *query(const std::string &iid) override {
        for (ComInterface *f : {&s->device7, &s->device2, &s->device})
            if (iid == f->iid)
                return f;
        return nullptr;
    }

    void hear(const Win32Process::RawInput &r) {
        using Kind = Win32Process::RawInput::Kind;
        if (mouse) {
            if (r.kind == Kind::kMotion) {
                change(Object::Kind::kAxis, 0, r.a);
                change(Object::Kind::kAxis, 1, r.b);
            } else if (r.kind == Kind::kWheel) {
                change(Object::Kind::kAxis, 2, r.a);
            } else if (r.kind == Kind::kButton && r.a >= 0 && r.a < 8) {
                buttons[r.a] = r.b != 0;
                record(Object::Kind::kButton, r.a, r.b ? 0x80 : 0);
            }
        } else if (r.kind == Kind::kKey && r.a >= 0 && r.a < 0x200) {
            // DirectInput's key codes are scan codes, an extended key's with
            // 0x80 (DIK_UP 0xc8 for the arrow's 0x48).
            const int code = (r.a & 0x7f) | (r.a & 0x100 ? 0x80 : 0);
            const bool down = r.b != 0;
            if (keys[code] == down)
                return; // a held key's repeats are Windows' messages' alone
            keys[code] = down;
            record(Object::Kind::kKey, code, down ? 0x80 : 0);
        }
    }
    // Counts the mouse as held by the program while it's acquired exclusively.
    void held() {
        const bool now = acquired && mouse && exclusive;
        s->miceHeld += int(now) - int(counted);
        counted = now;
    }
    ~Device() override {
        acquired = false;
        if (s)
            held();
    }
    void change(Object::Kind kind, int axis, int by) {
        if (!by)
            return;
        axes[axis] += by;
        motion[axis] += by;
        record(kind, axis, uint32_t(relative ? by : axes[axis]));
    }
    void record(Object::Kind kind, int index, uint32_t data) {
        if (!acquired || !bufferSize)
            return;
        for (const Object &o : objects)
            if (o.kind == kind && o.index == index) {
                if (buffer.size() >= bufferSize) {
                    buffer.pop_front();
                    overflowed = true;
                }
                buffer.push_back({o.offset, data, s->process.milliseconds ? s->process.milliseconds() : 0, ++sequence});
            }
    }

    // SetDataFormat(DIDATAFORMAT*): size, object size, flags, data size,
    // object count, objects (GUID*, offset, type, flags).
    uint32_t setFormat(Cpu &c, uint32_t p) {
        if (!c.valid(p, 24))
            return kErrInvalidParam;
        const uint32_t objSize = c.read32(p + 4);
        const uint32_t flags = c.read32(p + 8);
        const uint32_t count = c.read32(p + 16);
        const uint32_t list = c.read32(p + 20);
        if (!c.valid(list, objSize * count))
            return kErrInvalidParam;
        std::vector<Object> found;
        bool usedAxes[3]{};
        bool usedButtons[8]{};
        bool usedKeys[256]{};
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t o = list + i * objSize;
            const uint32_t guidPtr = c.read32(o);
            const uint32_t offset = c.read32(o + 4);
            const uint32_t type = c.read32(o + 8);
            const std::string guid = guidPtr ? ComHost::guid(c, guidPtr) : std::string();
            const uint32_t instance = (type >> 8) & 0xffff;
            const bool any = instance == kTypeAnyInstance;
            int index = -1;
            Object::Kind kind;
            if (mouse && (guid == kXAxis || guid == kYAxis || guid == kZAxis || (guid.empty() && (type & kTypeAxis)))) {
                kind = Object::Kind::kAxis;
                index = guid == kXAxis ? 0 : guid == kYAxis ? 1 : guid == kZAxis ? 2 : any ? -1 : int(instance);
                if (index < 0)
                    for (int a = 0; a < 3 && index < 0; ++a)
                        if (!usedAxes[a])
                            index = a;
                if (index >= 3)
                    index = -1;
                if (index >= 0)
                    usedAxes[index] = true;
            } else if (mouse && (guid == kButton || (guid.empty() && (type & kTypeButton)))) {
                kind = Object::Kind::kButton;
                index = any ? -1 : int(instance);
                if (index < 0)
                    for (int b = 0; b < 8 && index < 0; ++b)
                        if (!usedButtons[b])
                            index = b;
                if (index >= 8)
                    index = -1;
                if (index >= 0)
                    usedButtons[index] = true;
            } else if (!mouse && (guid == kKey || (guid.empty() && (type & kTypeButton)))) {
                kind = Object::Kind::kKey;
                index = any ? -1 : int(instance);
                if (index < 0)
                    for (int k = 0; k < 256 && index < 0; ++k)
                        if (!usedKeys[k])
                            index = k;
                if (index >= 256)
                    index = -1;
                if (index >= 0)
                    usedKeys[index] = true;
            } else {
                kind = Object::Kind::kKey;
            }
            if (index < 0) {
                if (type & kTypeOptional)
                    continue;
                return kErrInvalidParam;
            }
            found.push_back({kind, index, offset});
        }
        objects = std::move(found);
        dataSize = c.read32(p + 12);
        relative = mouse && (flags & kRelativeAxes);
        return kOk;
    }

    // DIDEVICEINSTANCEA: size, instance and product GUIDs, type, names.
    void writeInstance(Cpu &c, uint32_t p) const {
        const uint32_t size = c.read32(p) >= 580 ? 580 : 560;
        std::memset(c.memory().data() + p + 4, 0, size - 4);
        c.write32(p, size);
        ComHost::writeGuid(c, p + 4, mouse ? kSysMouse : kSysKeyboard);
        ComHost::writeGuid(c, p + 20, mouse ? kSysMouse : kSysKeyboard);
        c.write32(p + 36, mouse ? kDevTypeMouse : kDevTypeKeyboard);
        c.writeString(p + 40, mouse ? "Mouse" : "Keyboard", 260);
        c.writeString(p + 300, mouse ? "Mouse" : "Keyboard", 260);
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        if (m == "SetDataFormat")
            return setFormat(c, c.arg(1));
        if (m == "SetCooperativeLevel") { // (window, flags)
            exclusive = c.arg(2) & 1;
            held();
            return kOk;
        }
        if (m == "SetEventNotification" || m == "Initialize")
            return kOk;
        if (m == "Acquire") {
            acquired = true;
            held();
            return kOk;
        }
        if (m == "Unacquire") {
            acquired = false;
            held();
            return kOk;
        }
        if (m == "Poll")
            return kNoEffect;         // these devices aren't polled
        if (m == "GetCapabilities") { // DIDEVCAPS: size, flags, type, axes, buttons, POVs
            const uint32_t p = c.arg(1);
            const uint32_t size = std::min<uint32_t>(c.read32(p), 44);
            std::memset(c.memory().data() + p + 4, 0, size - 4);
            c.write32(p + 4, 1); // DIDC_ATTACHED
            c.write32(p + 8, mouse ? kDevTypeMouse : kDevTypeKeyboard);
            c.write32(p + 12, mouse ? 3 : 0);
            c.write32(p + 16, mouse ? 4 : 256);
            return kOk;
        }
        if (m == "GetDeviceInfo") {
            writeInstance(c, c.arg(1));
            return kOk;
        }
        // GetDeviceState(size, data): the objects' state at their offsets;
        // relative axes give the movement since the last read.
        if (m == "GetDeviceState") {
            const uint32_t size = c.arg(1);
            const uint32_t p = c.arg(2);
            if (!acquired)
                return kErrNotAcquired;
            if (!c.valid(p, size) || size < dataSize)
                return kErrInvalidParam;
            std::memset(c.memory().data() + p, 0, size);
            for (const Object &o : objects) {
                switch (o.kind) {
                case Object::Kind::kAxis:
                    c.write32(p + o.offset, uint32_t(relative ? motion[o.index] : axes[o.index]));
                    break;
                case Object::Kind::kButton:
                    c.write8(p + o.offset, buttons[o.index] ? 0x80 : 0);
                    break;
                case Object::Kind::kKey:
                    c.write8(p + o.offset, keys[o.index] ? 0x80 : 0);
                    break;
                }
            }
            std::fill(std::begin(motion), std::end(motion), 0);
            return kOk;
        }
        // GetDeviceData(object data size, data, count in/out, flags): the
        // oldest changes, removed unless DIGDD_PEEK (1); with no data, as
        // many as the count says are dropped.
        if (m == "GetDeviceData") {
            const uint32_t objSize = c.arg(1);
            const uint32_t p = c.arg(2);
            const uint32_t countAt = c.arg(3);
            const uint32_t flags = c.arg(4);
            if (!acquired)
                return kErrNotAcquired;
            if (!c.valid(countAt, 4) || (p && objSize < 16))
                return kErrInvalidParam;
            const uint32_t want = c.read32(countAt);
            uint32_t n = 0;
            for (; n < want && n < buffer.size(); ++n) {
                if (!p)
                    continue;
                const Event &e = buffer[n];
                const uint32_t at = p + n * objSize;
                if (!c.valid(at, 16))
                    return kErrInvalidParam;
                c.write32(at, e.offset);
                c.write32(at + 4, e.data);
                c.write32(at + 8, e.time);
                c.write32(at + 12, e.sequence);
            }
            c.write32(countAt, n);
            if (!(flags & 1))
                buffer.erase(buffer.begin(), buffer.begin() + long(n));
            const bool over = overflowed;
            overflowed = false;
            return over ? kBufferOverflow : kOk;
        }
        // Properties: the buffer's size (1) and the axes' mode (2).
        if (m == "SetProperty" || m == "GetProperty") {
            const uint32_t which = c.arg(1);
            const uint32_t p = c.arg(2);
            if (!c.valid(p, 20))
                return kErrInvalidParam;
            const bool set = m == "SetProperty";
            if (which == 1) {
                if (set) {
                    bufferSize = c.read32(p + 16);
                    while (buffer.size() > bufferSize)
                        buffer.pop_front();
                } else {
                    c.write32(p + 16, bufferSize);
                }
                return kOk;
            }
            if (which == 2) {
                if (set)
                    relative = c.read32(p + 16) == 1; // DIPROPAXISMODE_REL
                else
                    c.write32(p + 16, relative ? 1 : 0);
                return kOk;
            }
            return set ? kOk : kErrUnsupported;
        }
        return std::nullopt;
    }
};

uint32_t readKind(Cpu &c, uint32_t guid, DiEffect::Kind &kind) {
    if (!c.valid(guid, 16))
        return kErrInvalidParam;
    return DiEffect::kindOf(c.read32(guid), kind) && kind != DiEffect::kCustom ? kOk : kErrDeviceNotReg;
}

// A force feedback effect (DiEffect). Its last release ends it.
class Effect : public ComObject {
public:
    DirectInput::State *s = nullptr;
    std::shared_ptr<DiEffect> effect = std::make_shared<DiEffect>();

    const ComInterface *query(const std::string &iid) override { return iid == kIidEffect ? &s->effect : nullptr; }

    void start(uint32_t iterations, bool alone) {
        if (alone)
            for (const auto &e : s->allEffects())
                e->playing = false;
        effect->playing = true;
        effect->startedMs = s->process.now();
        effect->iterations = iterations;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        std::lock_guard<std::mutex> lock(s->forceLock);
        if (m == "Initialize" || m == "Download")
            return kOk;
        if (m == "GetEffectGuid") {
            if (!c.valid(c.arg(1), 16))
                return kErrInvalidParam;
            writeEffectGuid(c, c.arg(1), effect->kind);
            return kOk;
        }
        if (m == "SetParameters") { // (DIEFFECT*, DIEP_ flags)
            if (!c.valid(c.arg(1), 52))
                return kErrInvalidParam;
            effect->set([&c](uint32_t a) { return c.valid(a, 4) ? c.read32(a) : 0; }, c.arg(1), c.arg(2));
            if (c.arg(2) & kStartNow)
                start(1, false);
            return kOk;
        }
        if (m == "Start") { // (iterations, DIES_ flags: 1 alone)
            start(c.arg(1), c.arg(2) & 1);
            return kOk;
        }
        if (m == "Stop" || m == "Unload") {
            effect->playing = false;
            return kOk;
        }
        if (m == "GetEffectStatus") { // DIEGES_PLAYING, 1
            if (!c.valid(c.arg(1), 4))
                return kErrInvalidParam;
            c.write32(c.arg(1), effect->active(s->process.now()) ? 1 : 0);
            return kOk;
        }
        return std::nullopt;
    }
};

// The joystick given for its forces.
class ForceJoystick : public ComObject {
public:
    DirectInput::State *s = nullptr;

    const ComInterface *query(const std::string &iid) override {
        for (ComInterface *f : {&s->device7, &s->device2, &s->device})
            if (iid == f->iid)
                return f;
        return nullptr;
    }

    static void writeInstance(Cpu &c, uint32_t p, const std::string &name) {
        const uint32_t size = c.read32(p) >= 580 ? 580 : 560;
        std::memset(c.memory().data() + p + 4, 0, size - 4);
        c.write32(p, size);
        ComHost::writeGuid(c, p + 4, kForceJoystick);
        ComHost::writeGuid(c, p + 20, kForceProduct);
        c.write32(p + 36, kDevTypeJoystick);
        c.writeString(p + 40, name, 260);
        c.writeString(p + 300, name, 260);
        if (size == 580)
            ComHost::writeGuid(c, p + 560, kForceDriver);
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        if (m == "EnumEffects")
            return enumEffects(c);
        std::lock_guard<std::mutex> lock(s->forceLock);
        if (m == "SetDataFormat" || m == "SetCooperativeLevel" || m == "SetEventNotification" || m == "Initialize" ||
            m == "Acquire" || m == "Unacquire" || m == "Poll")
            return kOk;
        // DIDEVCAPS: attached, with force feedback (0x100); two axes, four
        // buttons; samples and timing by the millisecond.
        if (m == "GetCapabilities") {
            const uint32_t p = c.arg(1);
            if (!c.valid(p, 4) || c.read32(p) < 24 || !c.valid(p, c.read32(p)))
                return kErrInvalidParam;
            const uint32_t size = std::min<uint32_t>(c.read32(p), 44);
            std::memset(c.memory().data() + p + 4, 0, size - 4);
            c.write32(p + 4, 0x101);
            c.write32(p + 8, kDevTypeJoystick);
            c.write32(p + 12, 2);
            c.write32(p + 16, 4);
            if (size >= 32) {
                c.write32(p + 24, 1000);
                c.write32(p + 28, 1000);
            }
            return kOk;
        }
        if (m == "GetDeviceInfo") {
            if (!c.valid(c.arg(1), 560))
                return kErrInvalidParam;
            writeInstance(c, c.arg(1), s->forceJoystick);
            return kOk;
        }
        if (m == "SetProperty" || m == "GetProperty") { // DIPROPDWORD: the gain (7), centring (9)
            const uint32_t which = c.arg(1);
            const uint32_t p = c.arg(2);
            if (!c.valid(p, 20))
                return kErrInvalidParam;
            const bool set = m == "SetProperty";
            if (which != 7 && which != 9)
                return set ? kOk : kErrUnsupported;
            if (!set)
                c.write32(p + 16, which == 7 ? s->forceGain : uint32_t(s->autoCentre));
            else if (which == 7)
                s->forceGain = std::min<uint32_t>(c.read32(p + 16), 10000);
            else
                s->autoCentre = c.read32(p + 16) != 0;
            return kOk;
        }
        if (m == "CreateEffect") { // (guid, DIEFFECT*, effect**, outer)
            DiEffect::Kind kind = DiEffect::kConstant;
            if (const uint32_t e = readKind(c, c.arg(1), kind))
                return e;
            if (!c.valid(c.arg(3), 4) || (c.arg(2) && !c.valid(c.arg(2), 52)))
                return kErrInvalidParam;
            auto made = std::make_shared<Effect>();
            made->s = s;
            made->effect->kind = kind;
            if (c.arg(2))
                made->effect->set([&c](uint32_t a) { return c.valid(a, 4) ? c.read32(a) : 0; }, c.arg(2), 0x3ff);
            s->effects.push_back(made->effect);
            c.write32(c.arg(3), s->com.pointer(made, s->effect));
            return kOk;
        }
        if (m == "GetEffectInfo") { // (DIEFFECTINFOA*, guid)
            DiEffect::Kind kind = DiEffect::kConstant;
            if (const uint32_t e = readKind(c, c.arg(2), kind))
                return e;
            if (!c.valid(c.arg(1), 292))
                return kErrInvalidParam;
            writeEffectInfo(c, c.arg(1), kind);
            return kOk;
        }
        // DIGFFS_: no effects (1), none playing (2), paused (4), the motors
        // on (0x10) or off (0x20), powered (0x40).
        if (m == "GetForceFeedbackState") {
            if (!c.valid(c.arg(1), 4))
                return kErrInvalidParam;
            const auto all = s->allEffects();
            const bool playing =
                std::any_of(all.begin(), all.end(), [&](const auto &e) { return e->active(s->process.now()); });
            c.write32(c.arg(1), (all.empty() ? 1 : 0) | (playing ? 0 : 2) | (s->forcePaused ? 4 : 0) |
                                    (s->actuatorsOff ? 0x20 : 0x10) | 0x40);
            return kOk;
        }
        // DISFFC_: reset (1), stop all (2), pause (4), go on (8), the motors
        // on (0x10) or off (0x20).
        if (m == "SendForceFeedbackCommand") {
            const uint32_t command = c.arg(1);
            if (command & 3)
                for (const auto &e : s->allEffects())
                    e->playing = false;
            if (command & 1)
                s->forcePaused = s->actuatorsOff = false;
            if (command & 0xc)
                s->forcePaused = command & 4;
            if (command & 0x30)
                s->actuatorsOff = command & 0x20;
            return kOk;
        }
        return std::nullopt;
    }

private:
    // EnumEffects(callback(DIEFFECTINFOA*, context), context, type: 0 any).
    uint32_t enumEffects(Cpu &c) const {
        const uint32_t info = s->process.memory().alloc(292);
        for (uint32_t k = 0; k < DiEffect::kCustom; ++k) {
            const uint32_t type = writeEffectInfo(c, info, DiEffect::Kind(k));
            if ((c.arg(3) & 0xff) && (c.arg(3) & 0xff) != (type & 0xff))
                continue;
            uint32_t keepGoing = 0;
            if (c.call(c.arg(1), {info, c.arg(2)}, keepGoing) || !keepGoing)
                break;
        }
        s->process.memory().free(info);
        return kOk;
    }
};

// The DirectInput object.
class Input : public ComObject {
public:
    DirectInput::State *s = nullptr;
    const ComInterface *query(const std::string &iid) override {
        for (ComInterface *f : {&s->directInput7, &s->directInput2, &s->directInput})
            if (iid == f->iid)
                return f;
        return nullptr;
    }
    // NOLINTNEXTLINE(readability-make-member-function-const): creates a device and registers it
    std::shared_ptr<ComObject> make(const std::string &guid) {
        if (guid == kForceJoystick) {
            std::lock_guard<std::mutex> lock(s->forceLock);
            if (s->forceJoystick.empty())
                return nullptr;
            s->forceGain = 10000;
            s->autoCentre = true; // as a device is until told otherwise
            s->forcePaused = s->actuatorsOff = false;
            auto joystick = std::make_shared<ForceJoystick>();
            joystick->s = s;
            return joystick;
        }
        if (guid != kSysMouse && guid != kSysKeyboard)
            return nullptr;
        auto d = std::make_shared<Device>();
        d->s = s;
        d->mouse = guid == kSysMouse;
        std::weak_ptr<Device> weak = d;
        s->process.rawInput.push_back([weak](const Win32Process::RawInput &r) {
            if (auto device = weak.lock())
                device->hear(r);
        });
        return d;
    }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        // CreateDevice(guid, out, outer); CreateDeviceEx(guid, iid, out, outer)
        if (m == "CreateDevice" || m == "CreateDeviceEx") {
            const bool ex = m == "CreateDeviceEx";
            const uint32_t out = c.arg(ex ? 3 : 2);
            auto d = make(ComHost::guid(c, c.arg(1)));
            if (!c.valid(out, 4))
                return kErrInvalidParam;
            if (!d) {
                c.write32(out, 0);
                return kErrDeviceNotReg;
            }
            const ComInterface *f = ex                           ? d->query(ComHost::guid(c, c.arg(2)))
                                    : &iface == &s->directInput7 ? &s->device7
                                    : &iface == &s->directInput2 ? &s->device2
                                                                 : &s->device;
            if (!f)
                return kErrInvalidParam;
            c.write32(out, s->com.pointer(d, *f));
            return kOk;
        }
        // EnumDevices(type, callback(DIDEVICEINSTANCEA*, context), context, flags)
        if (m == "EnumDevices") {
            const uint32_t type = c.arg(1) & 0xff;
            const uint32_t callback = c.arg(2);
            const uint32_t context = c.arg(3);
            const uint32_t desc = s->process.memory().alloc(580);
            const std::string joystick = [this] {
                std::lock_guard<std::mutex> lock(s->forceLock);
                return s->forceJoystick;
            }();
            if (c.arg(4) & kForcesOnly) {
                if ((!type || type == (kDevTypeJoystick & 0xff)) && !joystick.empty()) {
                    c.write32(desc, 580);
                    ForceJoystick::writeInstance(c, desc, joystick);
                    uint32_t ignored = 0;
                    if (Error e = c.call(callback, {desc, context}, ignored))
                        c.abort(e.message);
                }
                s->process.memory().free(desc);
                return kOk;
            }
            for (bool isMouse : {true, false}) {
                const uint32_t devType = isMouse ? kDevTypeMouse : kDevTypeKeyboard;
                if (type && type != devType) // 0: every kind of device
                    continue;
                Device d;
                d.mouse = isMouse;
                c.write32(desc, 580);
                d.writeInstance(c, desc);
                uint32_t keepGoing = 0;
                if (Error e = c.call(callback, {desc, context}, keepGoing))
                    break;
                if (!keepGoing) // DIENUM_STOP
                    break;
            }
            s->process.memory().free(desc);
            return kOk;
        }
        if (m == "GetDeviceStatus") {
            const std::string guid = ComHost::guid(c, c.arg(1));
            if (guid == kForceJoystick) {
                std::lock_guard<std::mutex> lock(s->forceLock);
                return s->forceJoystick.empty() ? kNoEffect : kOk; // DI_NOTATTACHED
            }
            return guid == kSysMouse || guid == kSysKeyboard ? kOk : kErrNotFound;
        }
        if (m == "Initialize" || m == "RunControlPanel")
            return kOk;
        return std::nullopt;
    }
};

} // namespace

DirectInput::~DirectInput() = default;

bool DirectInput::mouseHeld() const {
    return _s->miceHeld > 0;
}

void DirectInput::setForceJoystick(const std::string &name) {
    std::lock_guard<std::mutex> lock(_s->forceLock);
    _s->forceJoystick = name;
}

GamepadForce DirectInput::force() const {
    std::lock_guard<std::mutex> lock(_s->forceLock);
    if (_s->forceJoystick.empty() || _s->actuatorsOff)
        return {};
    GamepadForce f;
    const auto all = _s->allEffects();
    if (!_s->forcePaused) {
        std::vector<const DiEffect *> playing;
        for (const auto &e : all)
            playing.push_back(e.get());
        f = sumForces(playing, _s->forceGain, _s->process.now());
    }
    f.autoCentre = _s->autoCentre;
    return f;
}

DirectInput::DirectInput(Win32Process &process) : _s(std::make_unique<State>(process)) {
    State *s = _s.get();
    for (ComInterface *f :
         {&s->directInput, &s->directInput2, &s->directInput7, &s->device, &s->device2, &s->device7, &s->effect})
        s->com.define(*f);
    auto make = [s] {
        auto input = std::make_shared<Input>();
        input->s = s;
        return input;
    };
    // DirectInputCreateA(instance, version, out, outer): an IDirectInputA.
    process.provideStdcall("DINPUT.dll", "DirectInputCreateA", 4, [s, make](Cpu &c) {
        if (!c.valid(c.arg(2), 4))
            return kErrInvalidParam;
        c.write32(c.arg(2), s->com.pointer(make(), s->directInput));
        return kOk;
    });
    // DirectInputCreateEx(instance, version, iid, out, outer)
    process.provideStdcall("DINPUT.dll", "DirectInputCreateEx", 5, [s, make](Cpu &c) {
        if (!c.valid(c.arg(3), 4))
            return kErrInvalidParam;
        auto input = make();
        const ComInterface *f = input->query(ComHost::guid(c, c.arg(2)));
        if (!f) {
            c.write32(c.arg(3), 0);
            return 0x80004002u; // E_NOINTERFACE
        }
        c.write32(c.arg(3), s->com.pointer(input, *f));
        return kOk;
    });
}

} // namespace reluva::x86
