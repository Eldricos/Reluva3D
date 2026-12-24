// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectInput, as the DirectX 7 documentation describes it, and DirectInput
// 8 as Microsoft's documentation of that does. Interface method orders,
// GUIDs and structure layouts are the SDK's dinput.h.

#include "emulation/x86/directx/dinput.h"

#include "emulation/x86/com.h"
#include "emulation/x86/directx/force_effects.h"
#include "emulation/x86/joystick.h"

#include <algorithm>
#include <array>
#include <cmath>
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
const char *const kClsidDirectInput8 = "{25e609e4-b259-11cf-bfc7-444553540000}";
const char *const kIidDirectInput8A = "{bf798030-483a-4da2-aa99-5d64ed369700}";
const char *const kIidDirectInput8W = "{bf798031-483a-4da2-aa99-5d64ed369700}";
const char *const kIidDevice8A = "{54d41080-dc15-4833-a41b-748f73a38179}";
const char *const kIidDevice8W = "{54d41081-dc15-4833-a41b-748f73a38179}";
const char *const kSysMouse = "{6f1d2b60-d5a0-11cf-bfc7-444553540000}";
const char *const kSysKeyboard = "{6f1d2b61-d5a0-11cf-bfc7-444553540000}";
const char *const kXAxis = "{a36d02e0-c9f3-11cf-bfc7-444553540000}";
const char *const kYAxis = "{a36d02e1-c9f3-11cf-bfc7-444553540000}";
const char *const kZAxis = "{a36d02e2-c9f3-11cf-bfc7-444553540000}";
const char *const kRxAxis = "{a36d02f4-c9f3-11cf-bfc7-444553540000}";
const char *const kRyAxis = "{a36d02f5-c9f3-11cf-bfc7-444553540000}";
const char *const kPov = "{a36d02f2-c9f3-11cf-bfc7-444553540000}";
const char *const kButton = "{a36d02f0-c9f3-11cf-bfc7-444553540000}";
const char *const kKey = "{55728220-d33c-11cf-bfc7-444553540000}";

// GUID_Joystick: whichever joystick is the first.
const char *const kAnyJoystick = "{6f1d2b70-d5a0-11cf-bfc7-444553540000}";
// The controllers' own GUIDs, Reluva's.
constexpr int kPads = Joysticks::kConnectable;
const char *const kPadInstances[kPads] = {"{52e1a000-c9f3-11cf-bfc7-444553540000}",
                                          "{52e1a003-c9f3-11cf-bfc7-444553540000}"};
const char *const kPadProduct = "{52e1a001-c9f3-11cf-bfc7-444553540000}";

constexpr uint32_t kOk = 0;
constexpr uint32_t kNotAttached = 1;  // DI_NOTATTACHED
constexpr uint32_t kPolledDevice = 2; // DI_POLLEDDEVICE
constexpr uint32_t kNoEffect = 1;
constexpr uint32_t kBufferOverflow = 1;
constexpr uint32_t kErrInvalidParam = 0x80070057u;
constexpr uint32_t kErrNotAcquired = 0x8007000cu;
constexpr uint32_t kErrDeviceNotReg = 0x80040154u;
constexpr uint32_t kErrNotFound = 0x80070002u;
constexpr uint32_t kErrUnsupported = 0x80004001u;
constexpr uint32_t kErrInputLost = 0x8007001eu;
constexpr uint32_t kErrUnplugged = 0x80040209u;
constexpr uint32_t kErrOldVersion = 0x8007047eu;  // DIERR_OLDDIRECTINPUTVERSION
constexpr uint32_t kErrBetaVersion = 0x80070481u; // DIERR_BETADIRECTINPUTVERSION
// Data format object types (DIDFT_).
constexpr uint32_t kTypeRelativeAxis = 0x1;
constexpr uint32_t kTypeAbsoluteAxis = 0x2;
constexpr uint32_t kTypeAxis = 0x3;
constexpr uint32_t kTypePushButton = 0x4;
constexpr uint32_t kTypePov = 0x10;
// What EnumObjects is asked for: kinds of object, any of which will do
// (with DIDFT_VENDORDEFINED, ALIAS and OUTPUT), and force feedback's, which
// all have to be there (DIDFT_FFACTUATOR, FFEFFECTTRIGGER).
constexpr uint32_t kTypeKinds = 0x1c0000ffu;
constexpr uint32_t kTypeForces = 0x03000000u;
constexpr uint32_t kTypeButton = 0xc;
constexpr uint32_t kTypeAnyInstance = 0xffff;
constexpr uint32_t kTypeOptional = 0x80000000u;
constexpr uint32_t kRelativeAxes = 2; // DIDF_RELAXIS
// An object's aspect (DIDOI_ASPECTMASK): its position, velocity...
constexpr uint32_t kAspectMask = 0xf00;
constexpr uint32_t kAspectPosition = 0x100;
constexpr uint32_t kDevTypeMouse = 2;
constexpr uint32_t kDevTypeKeyboard = 3;
constexpr uint32_t kDevTypeJoystick = 4;
constexpr uint32_t kDevTypeStick = kDevTypeJoystick | 2 << 8; // DIDEVTYPEJOYSTICK_TRADITIONAL
constexpr uint32_t kDevTypeWheel = kDevTypeJoystick | 6 << 8; // DIDEVTYPEJOYSTICK_WHEEL
// DirectInput 8's device types, a subtype in the second byte, and the
// classes EnumDevices takes besides them.
constexpr uint32_t kDev8TypeMouse = 0x12 | 2 << 8;    // DI8DEVTYPEMOUSE_TRADITIONAL
constexpr uint32_t kDev8TypeKeyboard = 0x13 | 4 << 8; // DI8DEVTYPEKEYBOARD_PCENH
constexpr uint32_t kDev8TypeGamepad = 0x15 | 2 << 8;  // DI8DEVTYPEGAMEPAD_STANDARD
constexpr uint32_t kDev8TypeWheel = 0x16 | 2 << 8;    // DI8DEVTYPEDRIVING_COMBINEDPEDALS
constexpr uint32_t kClassAll = 0;
constexpr uint32_t kClassPointer = 2;
constexpr uint32_t kClassKeyboard = 3;
constexpr uint32_t kClassGameController = 4;
constexpr uint32_t kForceFeedbackOnly = 0x100; // DIEDFL_FORCEFEEDBACK
constexpr uint32_t kVersion8 = 0x800;
// Properties (DIPROP_), and how one names its object (DIPH_).
constexpr uint32_t kPropBufferSize = 1;
constexpr uint32_t kPropAxisMode = 2;
constexpr uint32_t kPropGranularity = 3;
constexpr uint32_t kPropRange = 4;
constexpr uint32_t kPropDeadZone = 5;
constexpr uint32_t kPropSaturation = 6;
constexpr uint32_t kPropInstanceName = 13;
constexpr uint32_t kPropProductName = 14;
constexpr uint32_t kPropJoystickId = 15;
constexpr uint32_t kPropPhysicalRange = 18;
constexpr uint32_t kPropLogicalRange = 19;
constexpr uint32_t kWholeDevice = 0;
constexpr uint32_t kByOffset = 1;
constexpr uint32_t kById = 2;
constexpr uint32_t kPropFull = 10000; // a dead zone's or saturation's whole range
constexpr uint32_t kNameSize = 260;   // MAX_PATH, in characters

constexpr uint32_t kStartNow = 0x20000000; // DIEP_START
// Reluva's own: the force joystick as an instance, as a product, and its force driver.
const char *const kForceJoystick = "{52654c76-0001-11d0-8000-52654c757661}";
const char *const kForceProduct = "{52654c76-0002-11d0-8000-52654c757661}";
const char *const kForceDriver = "{52654c76-0003-11d0-8000-52654c757661}";
const char *const kIidEffect = "{e7e1f7c0-88d2-11d0-9ad0-00a0c9a06e35}";

// A controller's objects, as Joysticks::stateOf gives them.
constexpr int kPadAxes = 5;
constexpr int kPadButtons = 10;
constexpr int kAxisEnd = 65535;
constexpr uint32_t kPovCentred = 0xffffffffu;

void writeWide(Cpu &c, uint32_t at, std::string_view text) {
    for (uint32_t i = 0; i < kNameSize; ++i)
        c.write16(at + 2 * i, i < text.size() && i + 1 < kNameSize ? uint16_t(uint8_t(text[i])) : 0);
}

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

// DirectInput 8's: 7's methods but CreateDeviceEx, and action mapping's.
const std::vector<ComInterface::Method> kDirectInput8 = [] {
    std::vector<ComInterface::Method> m = first(kDirectInput7, 9);
    m.push_back({"EnumDevicesBySemantics", 5});
    m.push_back({"ConfigureDevices", 4});
    return m;
}();
const std::vector<ComInterface::Method> kDevice8 = [] {
    std::vector<ComInterface::Method> m = kDevice7;
    m.push_back({"BuildActionMap", 3});
    m.push_back({"SetActionMap", 3});
    m.push_back({"GetImageInfo", 1});
    return m;
}();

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
    ComInterface directInput8A{"IDirectInput8A", kIidDirectInput8A, kDirectInput8};
    ComInterface directInput8W{"IDirectInput8W", kIidDirectInput8W, kDirectInput8};
    ComInterface device8A{"IDirectInputDevice8A", kIidDevice8A, kDevice8};
    ComInterface device8W{"IDirectInputDevice8W", kIidDevice8W, kDevice8};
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
    // The controllers, set on any thread.
    struct Pad {
        bool connected = false;
        bool wheel = false;
        std::string name;
        Joysticks::State state;
    };
    std::mutex padLock;
    std::array<Pad, kPads> pads;
    Pad pad(int index) {
        std::lock_guard<std::mutex> guard(padLock);
        return pads[size_t(index)];
    }
    explicit State(Win32Process &p) : process(p), cpu(p.cpu()), com(p) {}
};

namespace {

// The system mouse (3 axes, 4 buttons), the keyboard (256 keys by scan code)
// or a controller (5 axes, 10 buttons, a hat).
class Device : public ComObject {
public:
    DirectInput::State *s = nullptr;
    bool mouse = false;
    int pad = -1;          // the controller's index, or -1 for the mouse or keyboard
    bool version8 = false; // made by an IDirectInput8
    bool acquired = false;
    bool exclusive = false; // DISCL_EXCLUSIVE
    bool counted = false;   // in State::miceHeld
    // The data format: each object's place in the program's data.
    struct Object {
        enum class Kind { kAxis, kButton, kKey, kPov } kind;
        int index;       // axis 0-4, button 0-9, key scan code
        uint32_t offset; // in the data
    };
    std::vector<Object> objects;
    uint32_t dataSize = 0;
    bool relative = true;
    // The device's state: each axis's position, and its movement since the
    // last read.
    int axes[kPadAxes]{};
    int motion[kPadAxes]{};
    bool buttons[kPadButtons]{};
    bool keys[256]{};
    uint32_t pov = kPovCentred;
    std::vector<uint32_t> absentPovs; // offsets of the hats the format has and the controller hasn't
    // How a controller's axis is given: DIPROP_RANGE, DEADZONE, SATURATION.
    struct Scale {
        int32_t low = 0;
        int32_t high = kAxisEnd;
        uint32_t deadZone = 0;
        uint32_t saturation = kPropFull;
        int32_t of(uint16_t position) const {
            const int from = int(position) - Joysticks::kCentre;
            const double reach = from < 0 ? Joysticks::kCentre : kAxisEnd - Joysticks::kCentre;
            const double way = std::abs(from) / reach;
            const double dead = double(deadZone) / kPropFull;
            const double full = double(saturation) / kPropFull;
            const double part = way <= dead ? 0 : way >= full ? 1 : (way - dead) / (full - dead);
            const int64_t centre = low + (int64_t(high) - low) / 2;
            return int32_t(centre + std::llround(part * double(from < 0 ? low - centre : high - centre)));
        }
    };
    Scale scales[kPadAxes];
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
        if (version8)
            return iid == kIidDevice8A ? &s->device8A : iid == kIidDevice8W ? &s->device8W : nullptr;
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
    // Reads the controller, recording what changed if asked to; false if it's
    // unplugged.
    bool sample(bool recording) {
        const DirectInput::State::Pad now = s->pad(pad);
        if (!now.connected)
            return false;
        for (int a = 0; a < kPadAxes; ++a) {
            const int value = scales[a].of(now.state.axes[size_t(a)]);
            if (recording)
                change(Object::Kind::kAxis, a, value - axes[a]);
            axes[a] = value;
        }
        for (int b = 0; b < kPadButtons; ++b) {
            const bool down = now.state.buttons >> b & 1;
            if (recording && down != buttons[b])
                record(Object::Kind::kButton, b, down ? 0x80 : 0);
            buttons[b] = down;
        }
        const uint32_t direction = now.state.pov == Joysticks::kPovCentred ? kPovCentred : now.state.pov;
        if (recording && direction != pov)
            record(Object::Kind::kPov, 0, direction);
        pov = direction;
        return true;
    }
    // Reads an acquired controller for Poll and the data methods: kOk, or
    // why there's nothing to read. An unplugged one has to be acquired again.
    uint32_t poll() {
        if (!acquired)
            return kErrNotAcquired;
        if (sample(true))
            return kOk;
        acquired = false;
        return kErrInputLost;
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

    // An object as EnumObjects and GetObjectInfo tell of it. Its `offset`
    // among the device's own data is Reluva's choice: where the SDK's usual
    // format (DIMOUSESTATE, DIJOYSTATE) has it, as some programs take it to be.
    struct Item {
        Object::Kind kind;
        int index;
        const char *guid;
        uint32_t offset;
        uint32_t type; // DIDFT_, and which of its kind in the middle 16 bits
        std::string name;
    };
    std::vector<Item> items() const {
        struct Axis {
            const char *guid;
            const char *name;
        };
        static const Axis kMouseAxes[] = {{kXAxis, "X-axis"}, {kYAxis, "Y-axis"}, {kZAxis, "Wheel"}};
        static const Axis kStickAxes[kPadAxes] = {{kXAxis, "X Axis"},
                                                  {kYAxis, "Y Axis"},
                                                  {kZAxis, "Z Axis"},
                                                  {kRxAxis, "X Rotation"},
                                                  {kRyAxis, "Y Rotation"}};
        std::vector<Item> list;
        if (pad < 0 && !mouse) {
            for (int k = 0; k < 256; ++k)
                list.push_back({Object::Kind::kKey, k, kKey, uint32_t(k), kTypePushButton | uint32_t(k) << 8,
                                "Key " + std::to_string(k)});
            return list;
        }
        const uint32_t axisType = pad >= 0 ? kTypeAbsoluteAxis : kTypeRelativeAxis;
        for (int a = 0; a < (pad >= 0 ? kPadAxes : 3); ++a) {
            const Axis &axis = pad >= 0 ? kStickAxes[a] : kMouseAxes[a];
            const uint32_t n = uint32_t(a);
            list.push_back({Object::Kind::kAxis, a, axis.guid, 4 * n, axisType | n << 8, axis.name});
        }
        for (int b = 0; b < (pad >= 0 ? kPadButtons : 4); ++b) {
            const uint32_t n = uint32_t(b);
            list.push_back({Object::Kind::kButton, b, kButton, (pad >= 0 ? 48 : 12) + n, kTypePushButton | n << 8,
                            "Button " + std::to_string(b)});
        }
        if (pad >= 0)
            list.push_back({Object::Kind::kPov, 0, kPov, 32, kTypePov, "Hat Switch"});
        return list;
    }
    // Whether EnumObjects, asked for `flags`, lists an object of `type`.
    static bool asked(uint32_t type, uint32_t flags) {
        const uint32_t kinds = flags & kTypeKinds;
        const uint32_t collection = flags >> 8 & 0xffff; // 0xffff: those in none, as all here are
        return !(flags & kTypeForces) && (!collection || collection == 0xffff) && (!kinds || (type & kinds));
    }
    // The object named by a DIPH_ `how`: its place in the data format, or
    // its type and instance.
    std::optional<Item> item(uint32_t object, uint32_t how) const {
        for (const Item &i : items()) {
            if (how == kById && (object & i.type & 0xff) && (object >> 8 & 0xffff) == (i.type >> 8))
                return i;
            if (how != kByOffset)
                continue;
            for (const Object &o : objects)
                if (o.offset == object && o.kind == i.kind && o.index == i.index)
                    return i;
        }
        return std::nullopt;
    }
    // The bytes of a DIDEVICEOBJECTINSTANCE filled in, by the size given:
    // DirectX 5's, or DirectX 3's without its last members.
    static uint32_t objectSize(uint32_t given, bool wide) {
        const uint32_t names = 32 + (wide ? 2 : 1) * kNameSize;
        return given >= names + 24 ? names + 24 : names;
    }
    // DIDEVICEOBJECTINSTANCEA, or W with `wide`: size, GUID, offset, type,
    // flags, name.
    static void writeObject(Cpu &c, uint32_t p, const Item &i, bool wide) {
        const uint32_t size = objectSize(c.read32(p), wide);
        std::memset(c.memory().data() + p + 4, 0, size - 4);
        c.write32(p, size);
        ComHost::writeGuid(c, p + 4, i.guid);
        c.write32(p + 20, i.offset);
        c.write32(p + 24, i.type);
        c.write32(p + 28, i.kind == Object::Kind::kAxis ? kAspectPosition : 0);
        if (wide)
            writeWide(c, p + 32, i.name);
        else
            c.writeString(p + 32, i.name, kNameSize);
    }

    // The controller's object for one of a data format's: the first not
    // `taken` of its GUID, if it gives one, its kind and its instance.
    std::optional<Item> padObject(const std::string &guid, uint32_t type, uint32_t flags,
                                  const std::vector<Object> &taken) const {
        const uint32_t aspect = flags & kAspectMask;
        if (aspect && aspect != kAspectPosition)
            return std::nullopt;
        const uint32_t instance = type >> 8 & 0xffff;
        for (const Item &i : items()) {
            if (!(type & i.type & 0xff) || (!guid.empty() && guid != i.guid))
                continue;
            if (instance != kTypeAnyInstance && instance != i.type >> 8)
                continue;
            if (std::none_of(taken.begin(), taken.end(),
                             [&i](const Object &o) { return o.kind == i.kind && o.index == i.index; }))
                return i;
        }
        return std::nullopt;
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
        std::vector<uint32_t> absent;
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
            if (pad >= 0) {
                const std::optional<Item> i = padObject(guid, type, objSize >= 16 ? c.read32(o + 12) : 0, found);
                kind = i ? i->kind : Object::Kind::kAxis;
                index = i ? i->index : -1;
                if (!i && (type & kTypePov))
                    absent.push_back(offset);
            } else if (mouse &&
                       (guid == kXAxis || guid == kYAxis || guid == kZAxis || (guid.empty() && (type & kTypeAxis)))) {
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
        absentPovs = std::move(absent);
        dataSize = c.read32(p + 12);
        relative = (mouse || pad >= 0) && (flags & kRelativeAxes);
        return kOk;
    }

    uint32_t deviceType() const {
        if (pad >= 0) {
            // A pad is a joystick to the older versions, not their gamepad:
            // a program may read a gamepad's axes as on or off, as
            // Need for Speed III does.
            const bool wheel = s->pad(pad).wheel;
            return version8 ? (wheel ? kDev8TypeWheel : kDev8TypeGamepad) : (wheel ? kDevTypeWheel : kDevTypeStick);
        }
        if (version8)
            return mouse ? kDev8TypeMouse : kDev8TypeKeyboard;
        return mouse ? kDevTypeMouse : kDevTypeKeyboard;
    }

    std::string name() const { return pad >= 0 ? s->pad(pad).name : mouse ? "Mouse" : "Keyboard"; }

    // The bytes of a DIDEVICEINSTANCE writeInstance fills in, by the size the
    // program gives: DirectX 5's, or DirectX 3's without its last members.
    static uint32_t instanceSize(uint32_t given, bool wide) {
        const uint32_t names = wide ? 1040 : 520;
        return given >= names + 60 ? names + 60 : names + 40;
    }
    // DIDEVICEINSTANCEA, or W with `wide`: size, instance and product GUIDs,
    // type, names (260 characters each).
    void writeInstance(Cpu &c, uint32_t p, bool wide = false) const {
        const uint32_t size = instanceSize(c.read32(p), wide);
        std::memset(c.memory().data() + p + 4, 0, size - 4);
        c.write32(p, size);
        const char *const system = mouse ? kSysMouse : kSysKeyboard;
        ComHost::writeGuid(c, p + 4, pad >= 0 ? kPadInstances[pad] : system);
        ComHost::writeGuid(c, p + 20, pad >= 0 ? kPadProduct : system);
        c.write32(p + 36, deviceType());
        const std::string text = name();
        if (wide) {
            writeWide(c, p + 40, text);
            writeWide(c, p + 40 + 2 * kNameSize, text);
            return;
        }
        c.writeString(p + 40, text, kNameSize);
        c.writeString(p + 40 + kNameSize, text, kNameSize);
    }

    // A controller's properties; std::nullopt for those every device has.
    std::optional<uint32_t> padProperty(Cpu &c, bool set, uint32_t which, uint32_t p) {
        const uint32_t object = c.read32(p + 8);
        const uint32_t how = c.read32(p + 12);
        switch (which) {
        case kPropRange:
        case kPropDeadZone:
        case kPropSaturation:
        case kPropGranularity:
        case kPropPhysicalRange:
        case kPropLogicalRange:
            break;
        case kPropInstanceName:
        case kPropProductName:
            if (set)
                return kOk;
            if (!c.valid(p, 16 + 2 * kNameSize))
                return kErrInvalidParam;
            writeWide(c, p + 16, name());
            return kOk;
        case kPropJoystickId:
            if (!set)
                c.write32(p + 16, uint32_t(pad));
            return set ? kErrUnsupported : kOk;
        default:
            return std::nullopt;
        }
        // For one axis, or all of them (reading them, the first).
        int first = 0;
        int last = set ? kPadAxes - 1 : 0;
        if (how != kWholeDevice) {
            const std::optional<Item> i = item(object, how);
            if (!i || i->kind != Object::Kind::kAxis)
                return kErrNotFound;
            first = last = i->index;
        }
        const bool range = which == kPropRange || which == kPropPhysicalRange || which == kPropLogicalRange;
        if (range && !c.valid(p, 24))
            return kErrInvalidParam;
        if (!set) {
            const Scale scale = which == kPropPhysicalRange || which == kPropLogicalRange ? Scale() : scales[first];
            if (range) {
                c.write32(p + 16, uint32_t(scale.low));
                c.write32(p + 20, uint32_t(scale.high));
            } else {
                c.write32(p + 16, which == kPropGranularity ? 1
                                  : which == kPropDeadZone  ? scale.deadZone
                                                            : scale.saturation);
            }
            return kOk;
        }
        const uint32_t value = c.read32(p + 16);
        if (which == kPropRange) {
            const int32_t high = int32_t(c.read32(p + 20));
            if (high <= int32_t(value))
                return kErrInvalidParam;
            for (int a = first; a <= last; ++a) {
                scales[a].low = int32_t(value);
                scales[a].high = high;
            }
        } else if (which == kPropDeadZone || which == kPropSaturation) {
            if (value > kPropFull)
                return kErrInvalidParam;
            for (int a = first; a <= last; ++a)
                (which == kPropDeadZone ? scales[a].deadZone : scales[a].saturation) = value;
        } else {
            return kErrUnsupported; // the rest can only be read
        }
        sample(false); // the axes on their new scale, not as movement
        return kOk;
    }

    // EnumObjects(callback(DIDEVICEOBJECTINSTANCE*, context), context, flags)
    uint32_t enumObjects(Cpu &c, bool wide) const {
        const uint32_t callback = c.arg(1);
        const uint32_t context = c.arg(2);
        const uint32_t flags = c.arg(3);
        if (!callback)
            return kErrInvalidParam;
        const uint32_t size = objectSize(~0u, wide);
        const uint32_t desc = s->process.memory().alloc(size);
        if (!desc)
            return kEOutOfMemory;
        for (const Item &i : items()) {
            if (!asked(i.type, flags))
                continue;
            c.write32(desc, size);
            writeObject(c, desc, i, wide);
            uint32_t keepGoing = 0;
            if (Error e = c.call(callback, {desc, context}, keepGoing))
                break;
            if (!keepGoing) // DIENUM_STOP
                break;
        }
        s->process.memory().free(desc);
        return kOk;
    }
    // GetObjectInfo(DIDEVICEOBJECTINSTANCE*, object, how it's named)
    uint32_t objectInfo(Cpu &c, bool wide) const {
        const uint32_t p = c.arg(1);
        const uint32_t how = c.arg(3);
        if (!c.valid(p, 4) || c.read32(p) != objectSize(c.read32(p), wide) || !c.valid(p, c.read32(p)) ||
            (how != kByOffset && how != kById))
            return kErrInvalidParam;
        const std::optional<Item> i = item(c.arg(2), how);
        if (!i)
            return kErrNotFound;
        writeObject(c, p, *i, wide);
        return kOk;
    }
    // No device gives forces: no effects to list or make, and no state
    // of theirs.
    static std::optional<uint32_t> forces(std::string_view m, Cpu &c) {
        if (m == "CreateEffect") { // (effect, DIEFFECT*, out, outer)
            if (c.valid(c.arg(3), 4))
                c.write32(c.arg(3), 0);
            return kErrDeviceNotReg;
        }
        if (m == "GetEffectInfo")
            return kErrDeviceNotReg;
        if (m == "EnumEffects" || m == "EnumCreatedEffectObjects")
            return kOk;
        if (m == "SendDeviceData" && c.valid(c.arg(3), 4))
            c.write32(c.arg(3), 0); // none of it sent
        if (m == "GetForceFeedbackState" || m == "SendForceFeedbackCommand" || m == "Escape" || m == "SendDeviceData" ||
            m == "EnumEffectsInFile" || m == "WriteEffectToFile")
            return kErrUnsupported;
        return std::nullopt;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        if (m == "EnumObjects")
            return enumObjects(c, &iface == &s->device8W);
        if (m == "GetObjectInfo")
            return objectInfo(c, &iface == &s->device8W);
        if (m == "RunControlPanel")
            return kOk; // none is shown
        if (std::optional<uint32_t> r = forces(m, c))
            return r;
        if (m == "SetDataFormat")
            return setFormat(c, c.arg(1));
        if (m == "SetCooperativeLevel") { // (window, flags)
            exclusive = c.arg(2) & 1;
            held();
            return kOk;
        }
        if (m == "SetEventNotification" || m == "Initialize")
            return pad >= 0 && m == "SetEventNotification" ? kPolledDevice : kOk;
        if (m == "Acquire") {
            if (pad >= 0 && !acquired && !sample(false))
                return kErrUnplugged;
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
            return pad >= 0 ? poll() : kNoEffect; // the mouse and keyboard aren't polled
        if (m == "GetCapabilities") {             // DIDEVCAPS: size, flags, type, axes, buttons, POVs
            const uint32_t p = c.arg(1);
            const uint32_t size = std::min<uint32_t>(c.read32(p), 44);
            if (size < 24 || !c.valid(p, size))
                return kErrInvalidParam;
            std::memset(c.memory().data() + p + 4, 0, size - 4);
            c.write32(p + 4, 1); // DIDC_ATTACHED
            c.write32(p + 8, deviceType());
            if (pad >= 0) {
                c.write32(p + 4, (s->pad(pad).connected ? 1 : 0) | 2); // DIDC_POLLEDDEVICE
                c.write32(p + 12, kPadAxes);
                c.write32(p + 16, kPadButtons);
                c.write32(p + 20, 1);
                return kOk;
            }
            c.write32(p + 12, mouse ? 3 : 0);
            c.write32(p + 16, mouse ? 4 : 256);
            return kOk;
        }
        if (m == "GetDeviceInfo") {
            const bool wide = &iface == &s->device8W;
            const uint32_t p = c.arg(1);
            if (!c.valid(p, 4) || !c.valid(p, instanceSize(c.read32(p), wide)))
                return kErrInvalidParam;
            writeInstance(c, p, wide);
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
            if (pad >= 0)
                if (const uint32_t failed = poll())
                    return failed;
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
                case Object::Kind::kPov:
                    c.write32(p + o.offset, pov);
                    break;
                }
            }
            for (const uint32_t offset : absentPovs) // 0 would be a hat held ahead
                c.write32(p + offset, kPovCentred);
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
            if (pad >= 0)
                if (const uint32_t failed = poll())
                    return failed;
            const uint32_t want = c.read32(countAt);
            uint32_t n = 0;
            for (; n < want && n < buffer.size(); ++n) {
                if (!p)
                    continue;
                const Event &e = buffer[n];
                const uint32_t at = p + n * objSize;
                const bool appData = version8 && objSize >= 20;
                if (!c.valid(at, appData ? 20 : 16))
                    return kErrInvalidParam;
                c.write32(at, e.offset);
                c.write32(at + 4, e.data);
                c.write32(at + 8, e.time);
                c.write32(at + 12, e.sequence);
                if (appData) // uAppData: an action map's, and none is ever set
                    c.write32(at + 16, 0);
            }
            c.write32(countAt, n);
            if (!(flags & 1))
                buffer.erase(buffer.begin(), buffer.begin() + long(n));
            const bool over = overflowed;
            overflowed = false;
            return over ? kBufferOverflow : kOk;
        }
        // Properties: the buffer's size, the axes' mode, and a controller's.
        if (m == "SetProperty" || m == "GetProperty") {
            const uint32_t which = c.arg(1);
            const uint32_t p = c.arg(2);
            if (!c.valid(p, 20))
                return kErrInvalidParam;
            const bool set = m == "SetProperty";
            if (which == kPropBufferSize) {
                if (set) {
                    bufferSize = c.read32(p + 16);
                    while (buffer.size() > bufferSize)
                        buffer.pop_front();
                } else {
                    c.write32(p + 16, bufferSize);
                }
                return kOk;
            }
            if (pad >= 0)
                if (const std::optional<uint32_t> result = padProperty(c, set, which, p))
                    return result;
            if (which == kPropAxisMode) {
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
        if (m == "GetParameters" || m == "Escape")
            return kErrUnsupported;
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
        c.write32(p + 36, kDevTypeStick);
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
            c.write32(p + 8, kDevTypeStick);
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
        // It gives forces only: its axes and buttons aren't read by it.
        if (m == "GetDeviceState" || m == "GetDeviceData" || m == "EnumObjects" || m == "GetObjectInfo" ||
            m == "RunControlPanel" || m == "EnumCreatedEffectObjects" || m == "Escape" || m == "SendDeviceData" ||
            m == "EnumEffectsInFile" || m == "WriteEffectToFile")
            return kErrUnsupported;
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
    bool version8 = false; // an IDirectInput8, which has none of the older interfaces, nor they it
    const ComInterface *query(const std::string &iid) override {
        if (version8)
            return iid == kIidDirectInput8A   ? &s->directInput8A
                   : iid == kIidDirectInput8W ? &s->directInput8W
                                              : nullptr;
        for (ComInterface *f : {&s->directInput7, &s->directInput2, &s->directInput})
            if (iid == f->iid)
                return f;
        return nullptr;
    }
    // The controller of a GUID, or -1.
    static int padOf(const std::string &guid) {
        if (guid == kAnyJoystick)
            return 0;
        for (int i = 0; i < kPads; ++i)
            if (guid == kPadInstances[i])
                return i;
        return -1;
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
        const int pad = padOf(guid);
        if (guid != kSysMouse && guid != kSysKeyboard && (pad < 0 || !s->pad(pad).connected))
            return nullptr;
        auto d = std::make_shared<Device>();
        d->s = s;
        d->mouse = guid == kSysMouse;
        d->pad = pad;
        d->version8 = version8;
        if (pad >= 0) {
            d->relative = false;
            return d;
        }
        std::weak_ptr<Device> weak = d;
        s->process.rawInput.push_back([weak](const Win32Process::RawInput &r) {
            if (auto device = weak.lock())
                device->hear(r);
        });
        return d;
    }
    // EnumDevices for devices with force feedback: the force joystick, if there's one.
    uint32_t enumForceJoystick(Cpu &c, uint32_t type, uint32_t callback, uint32_t context) const {
        const std::string joystick = [this] {
            std::lock_guard<std::mutex> lock(s->forceLock);
            return s->forceJoystick;
        }();
        if (joystick.empty() || ((type & 0xff) && (type & 0xff) != kDevTypeJoystick))
            return kOk;
        const uint32_t desc = s->process.memory().alloc(580);
        if (!desc)
            return kEOutOfMemory;
        c.write32(desc, 580);
        ForceJoystick::writeInstance(c, desc, joystick);
        uint32_t ignored = 0;
        if (Error e = c.call(callback, {desc, context}, ignored))
            c.abort(e.message);
        s->process.memory().free(desc);
        return kOk;
    }
    // Whether EnumDevices, asked for `type` with `flags`, lists a controller
    // of type `padType`.
    bool listsPad(uint32_t padType, uint32_t type, uint32_t flags) const {
        if (flags & kForceFeedbackOnly)
            return false;
        return !(type & 0xff) || (type & 0xff) == (padType & 0xff) || (version8 && type == kClassGameController);
    }
    // The same of the mouse (or the keyboard).
    bool lists(bool isMouse, uint32_t type, uint32_t flags) const {
        if (!version8) // 0: every kind of device
            return !(type & 0xff) || (type & 0xff) == (isMouse ? kDevTypeMouse : kDevTypeKeyboard);
        if (flags & kForceFeedbackOnly)
            return false;
        return type == kClassAll || type == (isMouse ? kClassPointer : kClassKeyboard) ||
               (type & 0xff) == ((isMouse ? kDev8TypeMouse : kDev8TypeKeyboard) & 0xff);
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
            const ComInterface *f = ex                            ? d->query(ComHost::guid(c, c.arg(2)))
                                    : &iface == &s->directInput8A ? &s->device8A
                                    : &iface == &s->directInput8W ? &s->device8W
                                    : &iface == &s->directInput7  ? &s->device7
                                    : &iface == &s->directInput2  ? &s->device2
                                                                  : &s->device;
            if (!f)
                return kErrInvalidParam;
            c.write32(out, s->com.pointer(d, *f));
            return kOk;
        }
        // EnumDevices(type, callback(DIDEVICEINSTANCE*, context), context, flags)
        if (m == "EnumDevices") {
            const bool wide = &iface == &s->directInput8W;
            const uint32_t callback = c.arg(2);
            const uint32_t context = c.arg(3);
            const uint32_t type = c.arg(1);
            const uint32_t flags = c.arg(4);
            if (!version8 && (flags & kForceFeedbackOnly))
                return enumForceJoystick(c, type, callback, context);
            const uint32_t size = Device::instanceSize(~0u, wide);
            const uint32_t desc = s->process.memory().alloc(size);
            if (!desc)
                return kEOutOfMemory;
            for (int i = 0; i < 2 + kPads; ++i) { // the mouse, the keyboard, the controllers
                Device d;
                d.s = s;
                d.mouse = i == 0;
                d.pad = i < 2 ? -1 : i - 2;
                d.version8 = version8;
                if (d.pad < 0 ? !lists(d.mouse, type, flags)
                              : !s->pad(d.pad).connected || !listsPad(d.deviceType(), type, flags))
                    continue;
                c.write32(desc, size);
                d.writeInstance(c, desc, wide);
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
            if (const int pad = padOf(guid); pad >= 0)
                return s->pad(pad).connected ? kOk : kNotAttached;
            return guid == kSysMouse || guid == kSysKeyboard ? kOk : kErrNotFound;
        }
        if (m == "FindDevice") // (class, name, out): a plug and play device's name, and there are none
            return kErrDeviceNotReg;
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

void DirectInput::setGamepad(int index, const GamepadState *pad) {
    if (index < 0 || index >= kPads)
        return;
    State::Pad now;
    if (pad) {
        now.connected = true;
        now.wheel = pad->wheel;
        now.name = pad->name.empty() ? "Joystick" : pad->name;
        for (char &c : now.name)
            if (uint8_t(c) >= 0x80) // the program's code page isn't UTF-8
                c = '?';
        now.state = Joysticks::stateOf(*pad);
    }
    std::lock_guard<std::mutex> guard(_s->padLock);
    _s->pads[size_t(index)] = std::move(now);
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

void DirectInput::provideVersion8() {
    State *s = _s.get();
    Win32Process &process = s->process;
    for (ComInterface *f : {&s->directInput8A, &s->directInput8W, &s->device8A, &s->device8W})
        s->com.define(*f);
    const auto create = [s](const std::string &iid, uint32_t out) {
        if (!s->cpu.valid(out, 4))
            return kErrInvalidParam;
        s->cpu.write32(out, 0);
        auto input = std::make_shared<Input>();
        input->s = s;
        input->version8 = true;
        const ComInterface *f = input->query(iid);
        if (!f)
            return kENoInterface;
        s->cpu.write32(out, s->com.pointer(input, *f));
        return kOk;
    };
    // DirectInput8Create(instance, version, iid, out, outer)
    process.provideStdcall("DINPUT8.dll", "DirectInput8Create", 5, [create](Cpu &c) {
        if (c.arg(1) != kVersion8)
            return c.arg(1) > kVersion8 ? kErrOldVersion : kErrBetaVersion;
        if (!c.valid(c.arg(2), 16))
            return kErrInvalidParam;
        return create(ComHost::guid(c, c.arg(2)), c.arg(3));
    });
    auto earlier = process.createComObject;
    process.createComObject = [create, earlier](const std::string &clsid, const std::string &iid, uint32_t out) {
        if (clsid != kClsidDirectInput8)
            return earlier ? earlier(clsid, iid, out) : kClassNotRegistered;
        return create(iid, out);
    };
}

} // namespace reluva::x86
