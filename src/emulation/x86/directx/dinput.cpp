// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectInput, as the DirectX 7 documentation describes it. Interface
// method orders, GUIDs and structure layouts are the SDK's dinput.h.

#include "emulation/x86/directx/dinput.h"

#include "emulation/x86/com.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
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
const char *const kRxAxis = "{a36d02f4-c9f3-11cf-bfc7-444553540000}";
const char *const kRyAxis = "{a36d02f5-c9f3-11cf-bfc7-444553540000}";
const char *const kRzAxis = "{a36d02e3-c9f3-11cf-bfc7-444553540000}";
const char *const kPov = "{a36d02f2-c9f3-11cf-bfc7-444553540000}";
// A joystick's axes as DirectInput names them: X, Y, Z, then the
// rotations about them, Joysticks::State's X, Y, Z, R, U and V.
const char *const kJoystickAxes[6] = {kXAxis, kYAxis, kZAxis, kRxAxis, kRyAxis, kRzAxis};
const char *const kAxisNames[6] = {"X Axis", "Y Axis", "Z Axis", "X Rotation", "Y Rotation", "Z Rotation"};
// The joysticks' instance and product GUIDs are Reluva's own: Windows
// makes up an instance GUID for each joystick it finds. The last byte is
// the joystick's number.
constexpr const char *kJoystickInstance = "{52454c55-5641-4a53-8000-0000000000%02x}";
constexpr const char *kJoystickProduct = "{52454c55-5641-4a50-8000-0000000000%02x}";
std::string joystickGuid(const char *pattern, int id) {
    char out[40];
    std::snprintf(out, sizeof out, pattern, id);
    return out;
}

constexpr uint32_t kOk = 0;
constexpr uint32_t kNoEffect = 1;
constexpr uint32_t kBufferOverflow = 1;
constexpr uint32_t kErrInvalidParam = 0x80070057u;
constexpr uint32_t kErrNotAcquired = 0x8007000cu;
constexpr uint32_t kErrDeviceNotReg = 0x80040154u;
constexpr uint32_t kErrNotFound = 0x80070002u;
constexpr uint32_t kErrUnsupported = 0x80004001u;
constexpr uint32_t kErrInputLost = 0x8007001eu;
// Data format object types (DIDFT_).
constexpr uint32_t kTypeAxis = 0x3;
constexpr uint32_t kTypeAbsAxis = 0x2;
constexpr uint32_t kTypeButton = 0xc;
constexpr uint32_t kTypePushButton = 0x4;
constexpr uint32_t kTypePov = 0x10;
constexpr uint32_t kTypeAnyInstance = 0xffff;
constexpr uint32_t kTypeOptional = 0x80000000u;
constexpr uint32_t kRelativeAxes = 2; // DIDF_RELAXIS
constexpr uint32_t kDevTypeMouse = 2;
constexpr uint32_t kDevTypeKeyboard = 3;
// DIDEVTYPE_JOYSTICK with its subtype DIDEVTYPEJOYSTICK_GAMEPAD.
constexpr uint32_t kDevTypeJoystick = 4;
constexpr uint32_t kDevTypeGamepad = kDevTypeJoystick | 8 << 8;
constexpr uint32_t kDevInstanceSize = 580;
constexpr uint32_t kObjectInstanceSize = 316; // DIDEVICEOBJECTINSTANCEA, DirectX 5's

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
    int miceHeld = 0; // mice acquired exclusively
    // The joysticks the engine has plugged in; `changes` counts their
    // plugging, so that a device made for one unplugged stays lost.
    struct Pad {
        bool connected = false;
        Joysticks::Device device;
        Joysticks::State state;
        uint32_t changes = 0;
    };
    std::array<Pad, Joysticks::kConnectable> pads;
    explicit State(Win32Process &p) : process(p), cpu(p.cpu()), com(p) {}
};

namespace {

// The system mouse (3 axes, 4 buttons), the keyboard (256 keys by scan
// code), or a joystick the engine has plugged in (Joysticks::Device's axes,
// buttons and hat).
class Device : public ComObject {
public:
    enum class Type { kMouse, kKeyboard, kJoystick };
    DirectInput::State *s = nullptr;
    Type type = Type::kKeyboard;
    int pad = -1;        // the joystick's number
    uint32_t madeAt = 0; // State::Pad::changes when it was made
    bool acquired = false;
    bool exclusive = false; // DISCL_EXCLUSIVE
    bool counted = false;   // in State::miceHeld
    // The data format: each object's place in the program's data. A
    // joystick's hat it hasn't still reads as centred.
    struct Object {
        enum class Kind { kAxis, kButton, kKey, kPov, kNoPov } kind;
        int index;       // axis 0-5, button 0-31, key scan code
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
    // A joystick's axes' properties (DIPROP_RANGE, DEADZONE, SATURATION),
    // and its state as last read.
    struct Axis {
        int32_t min = 0;
        int32_t max = 65535;
        uint32_t deadZone = 0;
        uint32_t saturation = 10000;
    };
    Axis axisProps[6];
    Joysticks::State last;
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

    bool mouse() const { return type == Type::kMouse; }
    bool joystick() const { return type == Type::kJoystick; }
    uint32_t devType() const {
        return type == Type::kMouse ? kDevTypeMouse : type == Type::kKeyboard ? kDevTypeKeyboard : kDevTypeGamepad;
    }
    // The joystick as plugged in, or nullptr if it has been unplugged since
    // this device was made for it.
    const DirectInput::State::Pad *padNow() const {
        if (!joystick())
            return nullptr;
        const DirectInput::State::Pad &p = s->pads[size_t(pad)];
        return p.connected && p.changes == madeAt ? &p : nullptr;
    }
    int axisCount() const { return std::clamp(s->pads[size_t(pad)].device.axes, 0, 6); }
    int buttonCount() const {
        return joystick() ? std::clamp(s->pads[size_t(pad)].device.buttons, 0, 32) : mouse() ? 8 : 256;
    }
    bool hat() const { return s->pads[size_t(pad)].device.hat; }

    const ComInterface *query(const std::string &iid) override {
        for (ComInterface *f : {&s->device7, &s->device2, &s->device})
            if (iid == f->iid)
                return f;
        return nullptr;
    }

    void hear(const Win32Process::RawInput &r) {
        using Kind = Win32Process::RawInput::Kind;
        if (mouse()) {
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
            keys[code] = r.b != 0;
            record(Object::Kind::kKey, code, r.b ? 0x80 : 0);
        }
    }
    // Counts the mouse as held by the program while it's acquired exclusively.
    void held() {
        const bool now = acquired && mouse() && exclusive;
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

    // A joystick axis's position (0-65535) as its properties give it: in
    // its range, the dead zone around the centre reading as the centre, and
    // the saturation's distance from it and beyond as the range's end
    // (both in ten-thousandths of the way from the centre to an end).
    uint32_t axisValue(int index, uint16_t position) const {
        const Axis &a = axisProps[index];
        const double from = (position - 32767.5) / 32767.5;
        double d = std::min(std::abs(from), 1.0);
        const double dead = a.deadZone / 10000.0;
        const double full = std::max(a.saturation / 10000.0, dead);
        d = d <= dead ? 0 : d >= full ? 1 : (d - dead) / (full - dead);
        const double t = (std::copysign(d, from) + 1) / 2;
        return uint32_t(int32_t(std::lround(a.min + t * (double(a.max) - a.min))));
    }
    // What an object of a joystick reads in its state.
    uint32_t value(const Object &o, const Joysticks::State &st) const {
        switch (o.kind) {
        case Object::Kind::kAxis:
            return axisValue(o.index, st.axes[size_t(o.index)]);
        case Object::Kind::kButton:
            return st.buttons & (1u << o.index) ? 0x80 : 0;
        case Object::Kind::kPov:
            return st.pov == Joysticks::kPovCentred ? 0xffffffffu : st.pov;
        default:
            return 0xffffffffu;
        }
    }
    // Takes a joystick's state now, buffering what changed.
    void readJoystick() {
        const DirectInput::State::Pad *p = padNow();
        if (!p)
            return;
        if (acquired && bufferSize)
            for (const Object &o : objects)
                if (o.kind != Object::Kind::kNoPov && value(o, p->state) != value(o, last)) {
                    if (buffer.size() >= bufferSize) {
                        buffer.pop_front();
                        overflowed = true;
                    }
                    buffer.push_back({o.offset, value(o, p->state),
                                      s->process.milliseconds ? s->process.milliseconds() : 0, ++sequence});
                }
        last = p->state;
    }

    // Which of a joystick's axes a data format's object names, by its GUID
    // or, without one, the first not taken (or its instance's).
    int joystickAxis(const std::string &guid, bool any, uint32_t instance, const bool *used) const {
        for (int a = 0; a < 6; ++a)
            if (guid == kJoystickAxes[a])
                return a < axisCount() ? a : -1;
        if (!guid.empty())
            return -1; // a slider, which these joysticks haven't
        if (!any)
            return int(instance) < axisCount() ? int(instance) : -1;
        for (int a = 0; a < axisCount(); ++a)
            if (!used[a])
                return a;
        return -1;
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
        bool usedAxes[6]{};
        bool usedButtons[256]{};
        bool usedPov = false;
        // The first of `n` objects not taken, or the instance's.
        auto pick = [](bool any, uint32_t instance, bool *used, int n) {
            int index = any ? -1 : int(instance);
            for (int i = 0; i < n && index < 0; ++i)
                if (!used[i])
                    index = i;
            if (index >= n)
                index = -1;
            if (index >= 0)
                used[index] = true;
            return index;
        };
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t o = list + i * objSize;
            const uint32_t guidPtr = c.read32(o);
            const uint32_t offset = c.read32(o + 4);
            const uint32_t objType = c.read32(o + 8);
            const std::string guid = guidPtr ? ComHost::guid(c, guidPtr) : std::string();
            const uint32_t instance = (objType >> 8) & 0xffff;
            const bool any = instance == kTypeAnyInstance;
            const bool isAxis = guid == kXAxis || guid == kYAxis || guid == kZAxis || guid == kRxAxis ||
                                guid == kRyAxis || guid == kRzAxis || (guid.empty() && (objType & kTypeAxis));
            const bool isButton = guid == kButton || (guid.empty() && (objType & kTypeButton));
            const bool isPov = guid == kPov || (guid.empty() && (objType & kTypePov));
            int index = -1;
            Object::Kind kind = Object::Kind::kKey;
            if (joystick() && isAxis) {
                kind = Object::Kind::kAxis;
                index = joystickAxis(guid, any, instance, usedAxes);
                if (index >= 0)
                    usedAxes[index] = true;
            } else if (joystick() && isPov) {
                kind = Object::Kind::kPov;
                if (hat() && !usedPov && (any || instance == 0)) {
                    index = 0;
                    usedPov = true;
                } else if (objType & kTypeOptional) {
                    found.push_back({Object::Kind::kNoPov, 0, offset});
                    continue;
                }
            } else if (mouse() && isAxis && guid != kRxAxis && guid != kRyAxis && guid != kRzAxis) {
                kind = Object::Kind::kAxis;
                if (guid == kXAxis || guid == kYAxis || guid == kZAxis) {
                    index = guid == kXAxis ? 0 : guid == kYAxis ? 1 : 2;
                    usedAxes[index] = true;
                } else {
                    index = pick(any, instance, usedAxes, 3);
                }
            } else if (type != Type::kKeyboard && isButton) {
                kind = Object::Kind::kButton;
                index = pick(any, instance, usedButtons, buttonCount());
            } else if (type == Type::kKeyboard && (guid == kKey || (guid.empty() && (objType & kTypeButton)))) {
                kind = Object::Kind::kKey;
                index = pick(any, instance, usedButtons, 256);
            }
            if (index < 0) {
                if (objType & kTypeOptional)
                    continue;
                return kErrInvalidParam;
            }
            found.push_back({kind, index, offset});
        }
        objects = std::move(found);
        dataSize = c.read32(p + 12);
        relative = mouse() && (flags & kRelativeAxes);
        return kOk;
    }

    // DIDEVICEINSTANCEA: size, instance and product GUIDs, type, names.
    void writeInstance(Cpu &c, uint32_t p) const {
        const uint32_t size = c.read32(p) >= kDevInstanceSize ? kDevInstanceSize : 560;
        std::memset(c.memory().data() + p + 4, 0, size - 4);
        c.write32(p, size);
        const std::string name = joystick() ? s->pads[size_t(pad)].device.name
                                 : mouse()  ? std::string("Mouse")
                                            : std::string("Keyboard");
        const std::string instance = joystick() ? joystickGuid(kJoystickInstance, pad)
                                     : mouse()  ? std::string(kSysMouse)
                                                : std::string(kSysKeyboard);
        ComHost::writeGuid(c, p + 4, instance.c_str());
        ComHost::writeGuid(c, p + 20, joystick() ? joystickGuid(kJoystickProduct, pad).c_str() : instance.c_str());
        c.write32(p + 36, devType());
        c.writeString(p + 40, name, 260);
        c.writeString(p + 300, name, 260);
    }

    // A joystick object's identifier (DIDFT_MAKEINSTANCE with its type), and
    // its place in the data: in the format set, or else in DIJOYSTATE.
    struct Found {
        Object::Kind kind;
        int index;
    };
    static uint32_t identifier(Found f) {
        const uint32_t kind = f.kind == Object::Kind::kAxis     ? kTypeAbsAxis
                              : f.kind == Object::Kind::kButton ? kTypePushButton
                                                                : kTypePov;
        return kind | uint32_t(f.index) << 8;
    }
    uint32_t offsetOf(Found f) const {
        for (const Object &o : objects)
            if (o.kind == f.kind && o.index == f.index)
                return o.offset;
        return f.kind == Object::Kind::kAxis ? uint32_t(f.index) * 4 : f.kind == Object::Kind::kPov ? 32 : 48 + f.index;
    }
    std::vector<Found> joystickObjects() const {
        std::vector<Found> all;
        for (int a = 0; a < axisCount(); ++a)
            all.push_back({Object::Kind::kAxis, a});
        if (hat())
            all.push_back({Object::Kind::kPov, 0});
        for (int b = 0; b < buttonCount(); ++b)
            all.push_back({Object::Kind::kButton, b});
        return all;
    }
    // The axes a property names (DIPROPHEADER's object and how): the
    // device's (DIPH_DEVICE), or one by its offset or identifier.
    std::vector<int> propertyAxes(uint32_t object, uint32_t how) const {
        std::vector<int> out;
        if (how == 0) {
            for (int a = 0; a < axisCount(); ++a)
                out.push_back(a);
        } else if (how == 1) {
            for (const Object &o : objects)
                if (o.kind == Object::Kind::kAxis && o.offset == object)
                    out.push_back(o.index);
        } else if (how == 2 && (object & kTypeAxis)) {
            const int a = int((object >> 8) & 0xffff);
            if (a < axisCount())
                out.push_back(a);
        }
        return out;
    }

    // Properties: the buffer's size (1) and the axes' mode (2); a
    // joystick's axes' granularity (3), range (4), dead zone (5) and
    // saturation (6).
    uint32_t property(Cpu &c, bool set, uint32_t which, uint32_t p) {
        if (!c.valid(p, 20))
            return kErrInvalidParam;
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
                relative = mouse() && c.read32(p + 16) == 1; // DIPROPAXISMODE_REL
            else
                c.write32(p + 16, relative ? 1 : 0);
            return kOk;
        }
        if (!joystick() || which < 3 || which > 6)
            return set ? kOk : kErrUnsupported;
        const std::vector<int> named = propertyAxes(c.read32(p + 8), c.read32(p + 12));
        if (named.empty() || (!set && named.size() > 1 && c.read32(p + 12) == 0))
            return kErrNotFound;
        if (which == 4 && !c.valid(p, 24))
            return kErrInvalidParam;
        for (int a : named) {
            Axis &axis = axisProps[a];
            if (which == 3 && !set) {
                c.write32(p + 16, 1);
            } else if (which == 4) {
                if (set) {
                    axis.min = int32_t(c.read32(p + 16));
                    axis.max = int32_t(c.read32(p + 20));
                } else {
                    c.write32(p + 16, uint32_t(axis.min));
                    c.write32(p + 20, uint32_t(axis.max));
                }
            } else if (which == 5 || which == 6) {
                uint32_t &v = which == 5 ? axis.deadZone : axis.saturation;
                if (set)
                    v = std::min<uint32_t>(c.read32(p + 16), 10000);
                else
                    c.write32(p + 16, v);
            }
        }
        return kOk;
    }

    // EnumObjects(callback(DIDEVICEOBJECTINSTANCEA*, context), context,
    // types): a joystick's axes, hat and buttons.
    uint32_t enumObjects(Cpu &c) const {
        const uint32_t callback = c.arg(1);
        const uint32_t context = c.arg(2);
        const uint32_t types = c.arg(3) & 0xff; // DIDFT_ALL: 0
        const uint32_t desc = s->process.memory().alloc(kObjectInstanceSize);
        for (const Found &f : joystickObjects()) {
            const uint32_t id = identifier(f);
            if (types && !(id & types & 0x1f))
                continue;
            std::memset(c.memory().data() + desc, 0, kObjectInstanceSize);
            c.write32(desc, kObjectInstanceSize);
            ComHost::writeGuid(c, desc + 4,
                               f.kind == Object::Kind::kAxis     ? kJoystickAxes[f.index]
                               : f.kind == Object::Kind::kButton ? kButton
                                                                 : kPov);
            c.write32(desc + 20, offsetOf(f));
            c.write32(desc + 24, id);
            c.write32(desc + 28, f.kind == Object::Kind::kAxis ? 0x100 : 0); // DIDOI_ASPECTPOSITION
            const std::string name = f.kind == Object::Kind::kAxis     ? kAxisNames[f.index]
                                     : f.kind == Object::Kind::kButton ? "Button " + std::to_string(f.index)
                                                                       : "Hat Switch";
            c.writeString(desc + 32, name, 260);
            uint32_t keepGoing = 0;
            if (Error e = c.call(callback, {desc, context}, keepGoing))
                break;
            if (!keepGoing) // DIENUM_STOP
                break;
        }
        s->process.memory().free(desc);
        return kOk;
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
            if (joystick() && !padNow())
                return kErrInputLost;
            acquired = true;
            held();
            return kOk;
        }
        if (m == "Unacquire") {
            acquired = false;
            held();
            return kOk;
        }
        // Not one of these needs polling, but a joystick takes its state.
        if (m == "Poll") {
            if (!acquired)
                return kErrNotAcquired;
            if (joystick() && !padNow())
                return kErrInputLost;
            readJoystick();
            return kNoEffect;
        }
        if (m == "GetCapabilities") { // DIDEVCAPS: size, flags, type, axes, buttons, POVs
            const uint32_t p = c.arg(1);
            const uint32_t size = std::min<uint32_t>(c.read32(p), 44);
            std::memset(c.memory().data() + p + 4, 0, size - 4);
            c.write32(p + 4, joystick() && !padNow() ? 0 : 1); // DIDC_ATTACHED
            c.write32(p + 8, devType());
            c.write32(p + 12, joystick() ? uint32_t(axisCount()) : mouse() ? 3 : 0);
            c.write32(p + 16, joystick() ? uint32_t(buttonCount()) : mouse() ? 4 : 256);
            c.write32(p + 20, joystick() && hat() ? 1 : 0);
            return kOk;
        }
        if (m == "GetDeviceInfo") {
            writeInstance(c, c.arg(1));
            return kOk;
        }
        if (m == "EnumObjects" && joystick())
            return enumObjects(c);
        // GetDeviceState(size, data): the objects' state at their offsets;
        // relative axes give the movement since the last read.
        if (m == "GetDeviceState") {
            const uint32_t size = c.arg(1);
            const uint32_t p = c.arg(2);
            if (!acquired)
                return kErrNotAcquired;
            if (!c.valid(p, size) || size < dataSize)
                return kErrInvalidParam;
            if (joystick() && !padNow())
                return kErrInputLost;
            readJoystick();
            std::memset(c.memory().data() + p, 0, size);
            for (const Object &o : objects) {
                switch (o.kind) {
                case Object::Kind::kAxis:
                    c.write32(p + o.offset, joystick() ? value(o, last)
                                            : relative ? uint32_t(motion[o.index])
                                                       : uint32_t(axes[o.index]));
                    break;
                case Object::Kind::kButton:
                    c.write8(p + o.offset, joystick() ? uint8_t(value(o, last)) : buttons[o.index] ? 0x80 : 0);
                    break;
                case Object::Kind::kKey:
                    c.write8(p + o.offset, keys[o.index] ? 0x80 : 0);
                    break;
                case Object::Kind::kPov:
                case Object::Kind::kNoPov:
                    c.write32(p + o.offset, value(o, last));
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
            readJoystick();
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
        if (m == "SetProperty" || m == "GetProperty")
            return property(c, m == "SetProperty", c.arg(1), c.arg(2));
        return std::nullopt;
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
    // The joystick plugged in whose instance GUID this is, or -1.
    int joystickOf(const std::string &guid) const {
        for (int i = 0; i < Joysticks::kConnectable; ++i)
            if (s->pads[size_t(i)].connected && guid == joystickGuid(kJoystickInstance, i))
                return i;
        return -1;
    }
    // NOLINTNEXTLINE(readability-make-member-function-const): creates a device and registers it
    std::shared_ptr<Device> make(const std::string &guid) {
        const int pad = joystickOf(guid);
        if (guid != kSysMouse && guid != kSysKeyboard && pad < 0)
            return nullptr;
        auto d = std::make_shared<Device>();
        d->s = s;
        if (pad >= 0) {
            d->type = Device::Type::kJoystick;
            d->pad = pad;
            d->madeAt = s->pads[size_t(pad)].changes;
            d->last = s->pads[size_t(pad)].state;
            return d;
        }
        d->type = guid == kSysMouse ? Device::Type::kMouse : Device::Type::kKeyboard;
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
        // EnumDevices(type, callback(DIDEVICEINSTANCEA*, context), context,
        // flags): the mouse, the keyboard and the joysticks plugged in, none
        // of which gives forces (DIEDFL_FORCEFEEDBACK 0x100).
        if (m == "EnumDevices") {
            const uint32_t type = c.arg(1) & 0xff; // 0: every kind of device
            const uint32_t callback = c.arg(2);
            const uint32_t context = c.arg(3);
            if (c.arg(4) & 0x100)
                return kOk;
            std::vector<Device> listed(2);
            listed[0].type = Device::Type::kMouse;
            for (int i = 0; i < Joysticks::kConnectable; ++i)
                if (s->pads[size_t(i)].connected) {
                    listed.emplace_back();
                    listed.back().type = Device::Type::kJoystick;
                    listed.back().pad = i;
                }
            const uint32_t desc = s->process.memory().alloc(kDevInstanceSize);
            for (Device &d : listed) {
                d.s = s;
                if (type && type != (d.devType() & 0xff))
                    continue;
                c.write32(desc, kDevInstanceSize);
                d.writeInstance(c, desc);
                uint32_t keepGoing = 0;
                if (Error e = c.call(callback, {desc, context}, keepGoing))
                    break;
                if (!keepGoing) // DIENUM_STOP
                    break;
            }
            s->process.memory().free(desc);
            for (Device &d : listed)
                d.s = nullptr; // never held, so not counted
            return kOk;
        }
        if (m == "GetDeviceStatus") {
            const std::string guid = ComHost::guid(c, c.arg(1));
            return guid == kSysMouse || guid == kSysKeyboard || joystickOf(guid) >= 0 ? kOk : kErrNotFound;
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

void DirectInput::connectJoystick(int id, const Joysticks::Device *device) {
    if (id < 0 || id >= Joysticks::kConnectable)
        return;
    State::Pad &p = _s->pads[size_t(id)];
    p.connected = device != nullptr;
    if (device)
        p.device = *device;
    p.state = Joysticks::State();
    ++p.changes;
}

void DirectInput::setJoystick(int id, const Joysticks::State &state) {
    if (id >= 0 && id < Joysticks::kConnectable)
        _s->pads[size_t(id)].state = state;
}

DirectInput::DirectInput(Win32Process &process) : _s(std::make_unique<State>(process)) {
    State *s = _s.get();
    for (ComInterface *f : {&s->directInput, &s->directInput2, &s->directInput7, &s->device, &s->device2, &s->device7})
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
    // CoCreateInstance(CLSID_DirectInput, ..., iid): an object of any of its
    // interfaces, to be Initialize()d before use.
    auto earlier = process.createComObject;
    process.createComObject = [s, make, earlier, &process](const std::string &clsid, const std::string &iid,
                                                           uint32_t out) {
        constexpr const char *kClsidDirectInput = "{25e609e0-b259-11cf-bfc7-444553540000}";
        if (clsid != kClsidDirectInput)
            return earlier ? earlier(clsid, iid, out) : kClassNotRegistered;
        auto input = make();
        const ComInterface *f = input->query(iid);
        if (!f)
            return kENoInterface;
        if (!process.cpu().valid(out, 4))
            return kErrInvalidParam;
        process.cpu().write32(out, s->com.pointer(input, *f));
        return kOk;
    };
}

} // namespace reluva::x86
