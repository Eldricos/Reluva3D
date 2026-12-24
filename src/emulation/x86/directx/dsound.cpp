// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IDirectSound, IDirectSoundBuffer, IDirectSoundNotify,
// IDirectSound3DBuffer and IDirectSound3DListener, as the DirectX 5 SDK's
// dsound.h declares them and its documentation describes them; capture, as
// a machine with nothing to record from.

#include "emulation/x86/directx/dsound.h"

#include "audio/environment.h"
#include "audio/mixer.h"
#include "common/log.h"
#include "common/maths.h"
#include "emulation/x86/a3d_interfaces.h"
#include "emulation/x86/sound_lines.h"
#include "emulation/x86/com.h"
#include "emulation/x86/com_values.h"
#include "emulation/x86/directx/eax.h"
#include "emulation/x86/directx/sound3d.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <mutex>
#include <optional>
#include <set>
#include <string_view>
#include <vector>

namespace reluva::x86 {

namespace {

const char *const kClsidA3d = "{d8f1eee0-f634-11cf-8700-00a0245d918b}";
const char *const kClsidDirectSound = "{47d4d946-62e8-11cf-93bc-444553540000}";
const char *const kClsidCapture = "{b0210780-89cd-11d0-af08-00a0c925cd16}";
const char *const kIidCapture = "{b0210781-89cd-11d0-af08-00a0c925cd16}";
const char *const kIidNotify = "{b0210783-89cd-11d0-af08-00a0c925cd16}";
const char *const kIidDsPropertySet = "{48d09e80-7b0c-11d0-9294-444553540000}";
const char *const kIidKsPropertySet = "{31efac30-515c-11d0-a9aa-00aa0061be93}";
const char *const kIidDirectSound = "{279afa83-4981-11ce-a521-0020af0be560}";
const char *const kIidBuffer = "{279afa85-4981-11ce-a521-0020af0be560}";
const char *const kIidListener = "{279afa84-4981-11ce-a521-0020af0be560}";
const char *const kIid3DBuffer = "{279afa86-4981-11ce-a521-0020af0be560}";

constexpr uint32_t kOk = 0;
constexpr uint32_t kErrInvalidParam = 0x80070057u;
constexpr uint32_t kErrInvalidCall = 0x88780032u;
constexpr uint32_t kErrBadFormat = 0x88780064u;
constexpr uint32_t kErrAllocated = 0x8878000au;
constexpr uint32_t kErrUnsupported = 0x80004001u;
constexpr uint32_t kErrControlUnavailable = 0x8878001eu;
constexpr uint32_t kErrPriorityNeeded = 0x88780046u;
constexpr uint32_t kErrNoDriver = 0x88780078u;
constexpr uint32_t kErrBufferLost = 0x88780096u;
// KSPROPERTY_SUPPORT_GET and _SET.
constexpr uint32_t kSupportGet = 1;
constexpr uint32_t kSupportSet = 2;
constexpr uint32_t kErrUninitialized = 0x887800aau;

// DSBUFFERDESC's flags.
constexpr uint32_t kPrimary = 0x1;
constexpr uint32_t kCtrl3d = 0x10;
constexpr uint32_t kCtrlFrequency = 0x20;
constexpr uint32_t kCtrlPan = 0x40;
constexpr uint32_t kCtrlVolume = 0x80;
constexpr uint32_t kCtrlPositionNotify = 0x100;
constexpr uint32_t kMuteAtMaxDistance = 0x20000;
// Where a buffer is to be mixed: by the card (DSBCAPS_LOCHARDWARE, which a
// card that says it can't is let off), or not.
constexpr uint32_t kLocHardware = 0x4;
constexpr uint32_t kLocSoftware = 0x8;
// The 3D methods' last argument: applied now, or at CommitDeferredSettings.
constexpr uint32_t kDeferred = 1;
// How far the write cursor runs ahead of the play cursor, as a card's
// does: what's being played can't be written.
constexpr uint32_t kWriteAheadMs = 15;
// The blocks DirectSound::silenceStale goes by, in bytes, and the loudest
// sample that counts as silence.
constexpr uint32_t kFreshBlock = 256;
constexpr int kQuiet = 64;
// DSSCL_WRITEPRIMARY: the primary buffer's samples are the program's own.
constexpr uint32_t kWritePrimary = 4;
// The primary buffer's size when they are, which the card chooses: a tenth
// to a fifth of a second at the usual formats.
constexpr uint32_t kPrimaryBytes = 16384;
// DSBPN_OFFSETSTOP: notified when the buffer stops.
constexpr uint32_t kOffsetStop = 0xffffffffu;

const std::vector<ComInterface::Method> kDirectSoundMethods = {
    {"QueryInterface", 2},      {"AddRef", 0},     {"Release", 0},
    {"CreateSoundBuffer", 3},   {"GetCaps", 1},    {"DuplicateSoundBuffer", 2},
    {"SetCooperativeLevel", 2}, {"Compact", 0},    {"GetSpeakerConfig", 1},
    {"SetSpeakerConfig", 1},    {"Initialize", 1},
};
const std::vector<ComInterface::Method> kBufferMethods = {
    {"QueryInterface", 2},
    {"AddRef", 0},
    {"Release", 0},
    {"GetCaps", 1},
    {"GetCurrentPosition", 2},
    {"GetFormat", 3},
    {"GetVolume", 1},
    {"GetPan", 1},
    {"GetFrequency", 1},
    {"GetStatus", 1},
    {"Initialize", 2},
    {"Lock", 7},
    {"Play", 3},
    {"SetCurrentPosition", 1},
    {"SetFormat", 1},
    {"SetVolume", 1},
    {"SetPan", 1},
    {"SetFrequency", 1},
    {"Stop", 0},
    {"Unlock", 4},
    {"Restore", 0},
};
const std::vector<ComInterface::Method> kNotifyMethods = {
    {"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}, {"SetNotificationPositions", 2}};
// The card's own properties, as DirectX 5 had them and as DirectX 6 did.
const std::vector<ComInterface::Method> kDsPropertyMethods = {
    {"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}, {"GetProperty", 4}, {"SetProperty", 4}, {"QuerySupport", 3},
};
const std::vector<ComInterface::Method> kKsPropertyMethods = {
    {"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}, {"Get", 7}, {"Set", 6}, {"QuerySupport", 3},
};
const std::vector<ComInterface::Method> kCaptureMethods = {
    {"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}, {"CreateCaptureBuffer", 3}, {"GetCaps", 1}, {"Initialize", 1},
};
const std::vector<ComInterface::Method> k3DBufferMethods = {
    {"QueryInterface", 2},
    {"AddRef", 0},
    {"Release", 0},
    {"GetAllParameters", 1},
    {"GetConeAngles", 2},
    {"GetConeOrientation", 1},
    {"GetConeOutsideVolume", 1},
    {"GetMaxDistance", 1},
    {"GetMinDistance", 1},
    {"GetMode", 1},
    {"GetPosition", 1},
    {"GetVelocity", 1},
    {"SetAllParameters", 2},
    {"SetConeAngles", 3},
    {"SetConeOrientation", 4},
    {"SetConeOutsideVolume", 2},
    {"SetMaxDistance", 2},
    {"SetMinDistance", 2},
    {"SetMode", 2},
    {"SetPosition", 4},
    {"SetVelocity", 4},
};
const std::vector<ComInterface::Method> kListenerMethods = {
    {"QueryInterface", 2},    {"AddRef", 0},
    {"Release", 0},           {"GetAllParameters", 1},
    {"GetDistanceFactor", 1}, {"GetDopplerFactor", 1},
    {"GetOrientation", 2},    {"GetPosition", 1},
    {"GetRolloffFactor", 1},  {"GetVelocity", 1},
    {"SetAllParameters", 2},  {"SetDistanceFactor", 2},
    {"SetDopplerFactor", 2},  {"SetOrientation", 7},
    {"SetPosition", 4},       {"SetRolloffFactor", 2},
    {"SetVelocity", 4},       {"CommitDeferredSettings", 0},
};

float asFloat(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t asBits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
// Hundredths of a decibel (0 down to -10000) as a gain.
double decibels(int32_t hundredths) {
    return hundredths <= -10000 ? 0.0 : maths::pow(10.0, double(hundredths) / 2000.0);
}

// A PCM format, as WAVEFORMATEX gives it.
struct WaveFormat {
    uint16_t tag = 1;
    uint16_t channels = 2;
    uint32_t rate = 22050;
    uint16_t bits = 16;
    uint16_t blockAlign() const { return uint16_t(channels * (bits / 8)); }
    bool usable() const { return tag == 1 && (channels == 1 || channels == 2) && (bits == 8 || bits == 16); }
    static WaveFormat read(Cpu &c, uint32_t p) {
        WaveFormat f;
        f.tag = c.read16(p);
        f.channels = c.read16(p + 2);
        f.rate = c.read32(p + 4);
        f.bits = c.read16(p + 14);
        return f;
    }
    void write(Cpu &c, uint32_t p) const {
        c.write16(p, tag);
        c.write16(p + 2, channels);
        c.write32(p + 4, rate);
        c.write32(p + 8, rate * blockAlign());
        c.write16(p + 12, blockAlign());
        c.write16(p + 14, bits);
    }
};

class Buffer;

} // namespace

struct DirectSound::State {
    Win32Process &process;
    Cpu &cpu;
    std::unique_ptr<ComHost> com;
    std::shared_ptr<SoundLines> lines;
    ComInterface directSound{"IDirectSound", kIidDirectSound, kDirectSoundMethods};
    ComInterface buffer{"IDirectSoundBuffer", kIidBuffer, kBufferMethods};
    ComInterface notify{"IDirectSoundNotify", kIidNotify, kNotifyMethods};
    ComInterface dsProperties{"IDirectSoundPropertySet", kIidDsPropertySet, kDsPropertyMethods};
    ComInterface ksProperties{"IKsPropertySet", kIidKsPropertySet, kKsPropertyMethods};
    ComInterface capture{"IDirectSoundCapture", kIidCapture, kCaptureMethods};
    ComInterface buffer3d{"IDirectSound3DBuffer", kIid3DBuffer, k3DBufferMethods};
    ComInterface listener{"IDirectSound3DListener", kIidListener, kListenerMethods};
    // A3D 1's, of a card that has it (offerA3d).
    std::array<ComInterface, 2> a3d{a3dRoot(A3dVersion::k1), a3dRoot(A3dVersion::k12)};
    bool offersA3d = false;
    // What the mixer's thread reads, under `mutex`: the buffers, the
    // listener, the primary buffer's volume; nothing once `open` is false.
    std::mutex mutex;
    bool open = true;
    std::set<Buffer *> buffers;
    Ds3dListener listenerNow;
    Ds3dListener listenerDeferred;
    Rolloff rolloff = Rolloff::kInverse;
    bool listenerPending = false; // listenerDeferred holds settings to commit
    int32_t masterVolume = 0;
    // The program mixes into the primary buffer itself (SetCooperativeLevel):
    // the other buffers are lost and not heard.
    bool writePrimary = false;
    // Events play has passed, set at the next wait: the mixer's thread may
    // find a buffer at its end, and mustn't touch the process's objects.
    std::vector<uint32_t> dueEvents;
    size_t made = 0;
    std::vector<int32_t> mix;
    // How many buffers the card mixes itself, and how many of them are used.
    uint32_t hardwareBuffers = 0;
    uint32_t hardwareUsed = 0;
    // The listener's surroundings, and the 3D buffers' sound in them.
    std::optional<audio::Environment> environment;
    EaxProperties eaxListener{EaxProperties::Set::kListener};
    bool eaxUsed = false;
    std::set<std::string> unknownSets; // asked for, and reported
    audio::EnvironmentReverb reverb;
    std::vector<double> reflecting;
    std::vector<double> reflected;
    bool silencesStale = false;
    DirectSound::Freshness freshness;
    State(Win32Process &p, std::shared_ptr<SoundLines> l)
        : process(p), cpu(p.cpu()), com(std::make_unique<ComHost>(p)), lines(std::move(l)) {}
    uint64_t now() const { return process.milliseconds ? process.milliseconds() : 0; }
    void read(int16_t *out, int frames, int rate);
    // Sets the events of the notifications play has passed.
    void setDueEvents();
};

namespace {

// The process memory a buffer's sound is in, shared by its duplicates.
struct Memory {
    Win32Process &process;
    uint32_t address;
    uint32_t size;
    Memory(Win32Process &p, uint32_t a, uint32_t n) : process(p), address(a), size(n) {}
    Memory(const Memory &) = delete;
    Memory &operator=(const Memory &) = delete;
    ~Memory() {
        if (address)
            process.memory().free(address);
    }
};

// A DSBPOSITIONNOTIFY: the event to set as play passes an offset.
struct Notification {
    uint32_t offset;
    uint32_t event;
};

// A sound buffer: its memory, format and controls, its playing, and its
// place in 3D; also the primary buffer, which holds the listener.
class Buffer : public ComObject {
public:
    DirectSound::State *s = nullptr;
    std::shared_ptr<Memory> memory;
    WaveFormat format;
    uint32_t flags = 0;
    bool primary = false;
    bool hardware = false; // one of those the card mixes
    // Its playing, by the process's clock: from where, since when, at what
    // frequency (frames a second).
    bool playing = false;
    bool looping = false;
    uint64_t startMs = 0;
    uint32_t startPosition = 0;
    uint32_t frequency = 0;
    // What play tells the program as it passes, and how far it has been
    // told: bytes from the buffer's start, on past its end as it loops.
    std::vector<Notification> notifications;
    uint64_t notified = 0;
    int32_t volume = 0; // hundredths of a decibel
    int32_t pan = 0;    // -10000 left to 10000 right
    Ds3dSource place;
    Ds3dSource deferredPlace;
    // The mixer's own place in it (frames), kept to the play position.
    double outCursor = 0;
    bool outSynced = false;
    EaxProperties eax{EaxProperties::Set::kSource};
    // Whether each block was written since it was last played, and how much
    // was written in all (DirectSound::silenceStale).
    std::vector<bool> fresh;
    uint64_t bytesWritten = 0;
    uint32_t lastBlock = 0xffffffffu;
    bool staleBlock = false; // the one playing is to be silent
    double rearLow[2]{};
    double directLow[2]{};
    double roomLow = 0;

    explicit Buffer(DirectSound::State *state) : s(state) {}
    // Heard from here on: once its memory and format are set.
    void attach() {
        std::lock_guard<std::mutex> lock(s->mutex);
        s->buffers.insert(this);
        ++s->made;
    }
    // Takes one of the buffers the card mixes, if it's to have one and there
    // is one; false if it has to and there's none.
    bool takeHardware() {
        std::lock_guard<std::mutex> lock(s->mutex);
        if (!s->hardwareBuffers || (flags & kLocSoftware))
            return true;
        hardware = s->hardwareUsed < s->hardwareBuffers;
        s->hardwareUsed += hardware;
        return hardware || !(flags & kLocHardware);
    }
    ~Buffer() override {
        std::lock_guard<std::mutex> lock(s->mutex);
        s->buffers.erase(this);
        s->hardwareUsed -= hardware;
    }

    uint32_t size() const { return memory ? memory->size : 0; }
    uint32_t block() const { return std::max<uint32_t>(format.blockAlign(), 1); }

    // The play position (bytes, a whole block) by the clock; a buffer
    // played once stops at its end. Under the mutex.
    uint32_t position(uint64_t nowMs) {
        if (!playing || !size())
            return startPosition;
        const uint64_t played = (nowMs - startMs) * frequency / 1000 * block();
        const uint64_t at = startPosition + played;
        if (!looping && at >= size()) {
            notifyTo(size());
            notifyStop();
            playing = false;
            startPosition = 0;
            return 0;
        }
        notifyTo(at);
        return uint32_t(at % size()) / block() * block();
    }
    // Starts the clock again from where it is, for a change of frequency.
    void rebase() {
        const uint64_t now = s->now();
        moveTo(position(now), now);
    }
    void moveTo(uint32_t at, uint64_t nowMs) {
        startPosition = at;
        startMs = nowMs;
        notified = at;
    }
    // Queues the events of the offsets after `notified` up to `to`. An
    // offset is reached by play arriving at it, not by starting on it.
    void notifyTo(uint64_t to) {
        for (const Notification &n : notifications) {
            if (n.offset == kOffsetStop)
                continue;
            uint64_t next = n.offset;
            if (looping && next <= notified)
                next += ((notified - next) / size() + 1) * size();
            if (next > notified && next <= to)
                s->dueEvents.push_back(n.event);
        }
        notified = to;
    }
    void notifyStop() const {
        for (const Notification &n : notifications)
            if (n.offset == kOffsetStop)
                s->dueEvents.push_back(n.event);
    }
    // Gives the primary buffer samples of its own, once the program is to
    // write them.
    void prepare() {
        if (!primary || !s->writePrimary || memory)
            return;
        const uint32_t address = s->process.memory().alloc(kPrimaryBytes);
        if (!address)
            return;
        memory = std::make_shared<Memory>(s->process, address, kPrimaryBytes);
        frequency = format.rate;
        silence();
    }
    void silence() const {
        std::memset(s->cpu.memory().data() + memory->address, format.bits == 8 ? 0x80 : 0, memory->size);
    }
    // Whether the program has the primary buffer to itself, so that this
    // one can't play.
    bool lost() const { return !primary && s->writePrimary; }

    const ComInterface *query(const std::string &iid) override {
        if (iid == kIidBuffer)
            return &s->buffer;
        if (iid == kIid3DBuffer && !primary && (flags & kCtrl3d))
            return &s->buffer3d;
        if (iid == kIidListener && primary)
            return &s->listener;
        if (iid == kIidNotify && (flags & kCtrlPositionNotify))
            return &s->notify;
        // "The call will succeed only if the 3D buffer is hardware-accelerated."
        if (hardware && (flags & kCtrl3d)) {
            if (iid == kIidDsPropertySet)
                return &s->dsProperties;
            if (iid == kIidKsPropertySet)
                return &s->ksProperties;
        }
        return nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        // The 3D methods' last argument says when a setting applies.
        const bool deferred = m.rfind("Set", 0) == 0 && (c.arg(iface.methods[size_t(index)].args) & kDeferred);
        std::lock_guard<std::mutex> lock(s->mutex);
        if (&iface == &s->buffer3d)
            return invoke3d(m, c, deferred);
        if (&iface == &s->listener)
            return invokeListener(m, c, deferred);
        prepare();
        if (&iface == &s->notify)
            return setNotifications(c);
        if (&iface == &s->dsProperties || &iface == &s->ksProperties)
            return invokeProperties(m, c, &iface == &s->ksProperties);
        return invokeBuffer(m, c);
    }

    // The card's property sets, EAX 2.0's: (set, property, instance[, its
    // size], value[, its size][, size out]), the sizes IKsPropertySet's
    // only. EAX has no use for instances.
    uint32_t invokeProperties(std::string_view m, Cpu &c, bool sized) {
        const std::string name = ComHost::guid(c, c.arg(1));
        const std::optional<EaxProperties::Set> set = EaxProperties::named(name);
        if (!set) {
            if (s->unknownSets.insert(name).second)
                log::warning("DirectSound: the program asks for property set %s, which the card hasn't", name.c_str());
            return kErrUnsupported;
        }
        const bool listens = *set == EaxProperties::Set::kListener;
        EaxProperties &properties = listens ? s->eaxListener : eax;
        const uint32_t property = c.arg(2);
        if (m == "QuerySupport") {
            if (property && !properties.has(property))
                return kErrUnsupported;
            // IDirectSoundPropertySet's result is the answer.
            if (sized && c.valid(c.arg(3), 4))
                c.write32(c.arg(3), kSupportSet | (property ? kSupportGet : 0));
            return kOk;
        }
        const bool setting = m == "Set" || m == "SetProperty";
        if (setting && EaxProperties::commits(property)) {
            properties.commit();
            if (listens)
                commitListener();
            else
                commitPlace();
            useEax();
            return kOk;
        }
        if (!properties.has(property))
            return kErrUnsupported;
        const uint32_t p = c.arg(sized ? 5 : 4);
        const uint32_t count = properties.valuesOf(property);
        if ((sized && c.arg(6) < 4 * count) || !c.valid(p, 4 * count))
            return kErrInvalidParam;
        if (setting) {
            std::vector<uint32_t> values;
            for (uint32_t i = 0; i < count; ++i)
                values.push_back(c.read32(p + 4 * i));
            properties.set(property, values);
            useEax();
            return kOk;
        }
        const std::vector<uint32_t> values = properties.get(property);
        for (uint32_t i = 0; i < count; ++i)
            c.write32(p + 4 * i, values[i]);
        if (sized && c.valid(c.arg(7), 4))
            c.write32(c.arg(7), 4 * count);
        return kOk;
    }
    // The program's environment is the listener's from its first setting of
    // EAX's: one that sets nothing is heard without it.
    void useEax() const {
        s->eaxUsed = true;
        s->environment = s->eaxListener.environment();
    }
    void commitListener() const {
        if (s->listenerPending)
            s->listenerNow = s->listenerDeferred;
        s->listenerPending = false;
    }
    void commitPlace() {
        if (pending)
            place = deferredPlace;
        pending = false;
    }

    // SetNotificationPositions(count, DSBPOSITIONNOTIFY*), in place of any
    // set before.
    uint32_t setNotifications(Cpu &c) {
        const uint32_t count = c.arg(1);
        const uint32_t p = c.arg(2);
        if (count > 0x10000 || (count && !c.valid(p, 8 * count)))
            return kErrInvalidParam;
        std::vector<Notification> asked;
        for (uint32_t i = 0; i < count; ++i) {
            const Notification n{c.read32(p + 8 * i), c.read32(p + 8 * i + 4)};
            if (n.offset != kOffsetStop && n.offset >= size())
                return kErrInvalidParam;
            asked.push_back(n);
        }
        position(s->now()); // those passed until now are the old ones'
        notifications = std::move(asked);
        for (const Notification &n : notifications)
            s->process.trackEvent(n.event);
        return kOk;
    }

    std::optional<uint32_t> invokeBuffer(std::string_view m, Cpu &c) {
        auto out = [&](int arg, uint32_t v) {
            if (c.arg(arg) && c.valid(c.arg(arg), 4))
                c.write32(c.arg(arg), v);
        };
        if (m == "GetCaps") { // DSBCAPS: size, flags, bytes, transfer rate, overhead
            const uint32_t p = c.arg(1);
            if (!c.valid(p, 20))
                return kErrInvalidParam;
            c.write32(p + 4, (flags & ~(kLocHardware | kLocSoftware)) | (hardware ? kLocHardware : kLocSoftware));
            c.write32(p + 8, size());
            c.write32(p + 12, 0);
            c.write32(p + 16, 0);
            return kOk;
        }
        if (m == "GetCurrentPosition") { // (play out, write out)
            const uint32_t at = position(s->now());
            const uint32_t ahead = playing ? format.rate * block() * kWriteAheadMs / 1000 / block() * block() : 0;
            out(1, at);
            out(2, size() ? (at + ahead) % size() : 0);
            return kOk;
        }
        if (m == "SetCurrentPosition") {
            if (primary || c.arg(1) >= std::max(size(), 1u))
                return kErrInvalidParam;
            const uint64_t now = s->now();
            position(now);
            moveTo(c.arg(1) / block() * block(), now);
            outSynced = false;
            return kOk;
        }
        if (m == "GetFormat") { // (WAVEFORMATEX*, size, written out)
            const uint32_t p = c.arg(1);
            if (!p) {
                out(3, 18);
                return kOk;
            }
            if (c.arg(2) < 16 || !c.valid(p, std::min(c.arg(2), 18u)))
                return kErrInvalidParam;
            format.write(c, p);
            if (c.arg(2) >= 18)
                c.write16(p + 16, 0);
            out(3, std::min(c.arg(2), 18u));
            return kOk;
        }
        if (m == "SetFormat") { // the primary buffer's only
            if (!primary)
                return kErrInvalidCall;
            if (!c.valid(c.arg(1), 16))
                return kErrInvalidParam;
            const WaveFormat f = WaveFormat::read(c, c.arg(1));
            if (!f.usable())
                return kErrBadFormat;
            if (memory && playing)
                return kErrInvalidCall; // stopped first, when the samples are the program's
            format = f;
            frequency = f.rate;
            if (memory)
                silence();
            return kOk;
        }
        if (m == "GetVolume" || m == "GetPan" || m == "GetFrequency") {
            out(1, m == "GetVolume" ? uint32_t(volume) : m == "GetPan" ? uint32_t(pan) : frequency);
            return kOk;
        }
        if (m == "SetVolume") {
            if (!(flags & kCtrlVolume) && !primary)
                return kErrControlUnavailable;
            volume = std::clamp(int32_t(c.arg(1)), -10000, 0);
            if (primary)
                s->masterVolume = volume;
            return kOk;
        }
        if (m == "SetPan") {
            if (!(flags & kCtrlPan) && !primary)
                return kErrControlUnavailable;
            pan = std::clamp(int32_t(c.arg(1)), -10000, 10000);
            return kOk;
        }
        if (m == "SetFrequency") { // 0: the format's own
            if (!(flags & kCtrlFrequency) || primary)
                return kErrControlUnavailable;
            if (c.arg(1) && (c.arg(1) < 100 || c.arg(1) > 100000))
                return kErrInvalidParam;
            rebase();
            frequency = c.arg(1) ? c.arg(1) : format.rate;
            return kOk;
        }
        if (m == "GetStatus") { // DSBSTATUS_PLAYING 1, _BUFFERLOST 2, _LOOPING 4
            position(s->now());
            out(1, (playing ? 1u : 0u) | (lost() ? 2u : 0u) | (playing && looping ? 4u : 0u));
            return kOk;
        }
        if (m == "Play") { // (reserved, priority, flags): DSBPLAY_LOOPING 1
            if (lost())
                return kErrBufferLost;
            if (primary && !memory) {
                playing = true;
                looping = true;
                return kOk;
            }
            const uint64_t now = s->now();
            if (!playing) {
                moveTo(startPosition, now);
                outSynced = false;
            } else {
                rebase();
            }
            playing = size() > 0;
            looping = c.arg(3) & 1;
            return kOk;
        }
        if (m == "Stop") {
            rebase();
            if (playing)
                notifyStop();
            playing = false;
            return kOk;
        }
        // Lock(offset, bytes, &p1, &n1, &p2, &n2, flags): the part asked for,
        // in two pieces when it wraps round the end. DSBLOCK_FROMWRITECURSOR
        // 1, DSBLOCK_ENTIREBUFFER 2.
        if (m == "Lock") {
            if (primary && !memory)
                return kErrPriorityNeeded; // its mix isn't the program's to write
            if (lost())
                return kErrBufferLost;
            uint32_t offset = c.arg(1);
            uint32_t bytes = c.arg(2);
            if (c.arg(7) & 1) {
                const uint32_t at = position(s->now());
                const uint32_t ahead = playing ? format.rate * block() * kWriteAheadMs / 1000 / block() * block() : 0;
                offset = (at + ahead) % std::max(size(), 1u);
            }
            if (c.arg(7) & 2)
                bytes = size();
            if (!size() || offset >= size() || bytes > size() || !bytes)
                return kErrInvalidParam;
            const uint32_t first = std::min(bytes, size() - offset);
            out(3, memory->address + offset);
            out(4, first);
            out(5, first < bytes ? memory->address : 0);
            out(6, bytes - first);
            return kOk;
        }
        if (m == "Restore")
            return lost() ? kErrPriorityNeeded : kOk;
        if (m == "Unlock") { // (p1, n1, p2, n2)
            if (s->silencesStale && memory && !primary) {
                written(c.arg(1), c.arg(2));
                written(c.arg(3), c.arg(4));
            }
            return kOk;
        }
        if (m == "Initialize")
            return kOk;
        return std::nullopt;
    }

    void written(uint32_t address, uint32_t bytes) {
        if (!bytes || address < memory->address || address - memory->address >= size())
            return;
        const uint32_t from = address - memory->address;
        const uint32_t to = from + std::min(bytes, size() - from);
        fresh.resize((size() + kFreshBlock - 1) / kFreshBlock);
        for (uint32_t block = from / kFreshBlock; block <= (to - 1) / kFreshBlock; ++block)
            fresh[block] = true;
        bytesWritten += to - from;
    }
    // As play enters a block: counts it, and says whether it's stale.
    void enter(uint32_t block, uint64_t at) {
        if (block == lastBlock || block >= fresh.size() || (flags & kCtrl3d))
            return;
        lastBlock = block;
        DirectSound::Freshness &f = s->freshness;
        ++f.blocks;
        const bool stale = !fresh[block];
        fresh[block] = false;
        staleBlock = stale && bytesWritten > size();
        if (!stale)
            return;
        ++f.stale;
        const uint32_t from = memory->address + block * kFreshBlock;
        const uint32_t to = std::min(from + kFreshBlock, memory->address + size());
        const bool eight = format.bits == 8;
        for (uint32_t p = from; p + (eight ? 1 : 2) <= to; p += eight ? 1 : 2) {
            const int v = eight ? (int(s->cpu.read8(p)) - 128) << 8 : int16_t(s->cpu.read16(p));
            if (std::abs(v) > kQuiet) {
                ++f.staleAudible;
                if (f.staleAudibleMs.size() < 1000)
                    f.staleAudibleMs.push_back(at);
                return;
            }
        }
    }

    // DS3DBUFFER: size, position, velocity, inside and outside cone angles,
    // cone orientation, outside volume, minimum and maximum distance, mode.
    std::optional<uint32_t> invoke3d(std::string_view m, Cpu &c, bool deferred) {
        Ds3dSource &to = deferred ? deferredPlace : place;
        if (deferred && !pending)
            deferredPlace = place;
        pending |= deferred;
        auto vec = [&](int arg, float *v) {
            for (int i = 0; i < 3; ++i)
                v[i] = asFloat(c.arg(arg + i));
        };
        auto putVec = [&](uint32_t p, const float *v) {
            if (c.valid(p, 12))
                for (uint32_t i = 0; i < 3; ++i)
                    c.write32(p + 4 * i, asBits(v[i]));
        };
        auto out = [&](uint32_t p, uint32_t v) {
            if (c.valid(p, 4))
                c.write32(p, v);
        };
        if (m == "SetPosition") {
            vec(1, to.position);
            return kOk;
        }
        if (m == "SetVelocity") {
            vec(1, to.velocity);
            return kOk;
        }
        if (m == "SetConeOrientation") {
            vec(1, to.coneOrientation);
            return kOk;
        }
        if (m == "SetConeAngles") {
            to.insideCone = c.arg(1);
            to.outsideCone = c.arg(2);
            return kOk;
        }
        if (m == "SetConeOutsideVolume") {
            to.coneOutsideVolume = int32_t(c.arg(1));
            return kOk;
        }
        if (m == "SetMinDistance") {
            to.minDistance = asFloat(c.arg(1));
            return kOk;
        }
        if (m == "SetMaxDistance") {
            to.maxDistance = asFloat(c.arg(1));
            return kOk;
        }
        if (m == "SetMode") {
            to.mode = c.arg(1);
            return kOk;
        }
        if (m == "SetAllParameters" || m == "GetAllParameters") {
            const uint32_t p = c.arg(1);
            if (!c.valid(p, 64))
                return kErrInvalidParam;
            if (m == "GetAllParameters") {
                c.write32(p, 64);
                putVec(p + 4, place.position);
                putVec(p + 16, place.velocity);
                c.write32(p + 28, place.insideCone);
                c.write32(p + 32, place.outsideCone);
                putVec(p + 36, place.coneOrientation);
                c.write32(p + 48, uint32_t(place.coneOutsideVolume));
                c.write32(p + 52, asBits(place.minDistance));
                c.write32(p + 56, asBits(place.maxDistance));
                c.write32(p + 60, place.mode);
                return kOk;
            }
            for (int i = 0; i < 3; ++i) {
                to.position[i] = asFloat(c.read32(p + 4 + 4 * uint32_t(i)));
                to.velocity[i] = asFloat(c.read32(p + 16 + 4 * uint32_t(i)));
                to.coneOrientation[i] = asFloat(c.read32(p + 36 + 4 * uint32_t(i)));
            }
            to.insideCone = c.read32(p + 28);
            to.outsideCone = c.read32(p + 32);
            to.coneOutsideVolume = int32_t(c.read32(p + 48));
            to.minDistance = asFloat(c.read32(p + 52));
            to.maxDistance = asFloat(c.read32(p + 56));
            to.mode = c.read32(p + 60);
            return kOk;
        }
        if (m == "GetPosition") {
            putVec(c.arg(1), place.position);
            return kOk;
        }
        if (m == "GetVelocity") {
            putVec(c.arg(1), place.velocity);
            return kOk;
        }
        if (m == "GetConeOrientation") {
            putVec(c.arg(1), place.coneOrientation);
            return kOk;
        }
        if (m == "GetConeAngles") {
            out(c.arg(1), place.insideCone);
            out(c.arg(2), place.outsideCone);
            return kOk;
        }
        if (m == "GetConeOutsideVolume") {
            out(c.arg(1), uint32_t(place.coneOutsideVolume));
            return kOk;
        }
        if (m == "GetMinDistance" || m == "GetMaxDistance") {
            out(c.arg(1), asBits(m == "GetMinDistance" ? place.minDistance : place.maxDistance));
            return kOk;
        }
        if (m == "GetMode") {
            out(c.arg(1), place.mode);
            return kOk;
        }
        return std::nullopt;
    }

    // DS3DLISTENER: size, position, velocity, front, top, distance, rolloff
    // and Doppler factors.
    std::optional<uint32_t> invokeListener(std::string_view m, Cpu &c, bool deferred) const {
        Ds3dListener &to = deferred ? s->listenerDeferred : s->listenerNow;
        if (deferred && !s->listenerPending)
            s->listenerDeferred = s->listenerNow;
        s->listenerPending |= deferred;
        const Ds3dListener &l = s->listenerNow;
        auto vec = [&](int arg, float *v) {
            for (int i = 0; i < 3; ++i)
                v[i] = asFloat(c.arg(arg + i));
        };
        auto putVec = [&](uint32_t p, const float *v) {
            if (c.valid(p, 12))
                for (uint32_t i = 0; i < 3; ++i)
                    c.write32(p + 4 * i, asBits(v[i]));
        };
        auto outF = [&](uint32_t p, float v) {
            if (c.valid(p, 4))
                c.write32(p, asBits(v));
        };
        if (m == "SetPosition") {
            vec(1, to.position);
            return kOk;
        }
        if (m == "SetVelocity") {
            vec(1, to.velocity);
            return kOk;
        }
        if (m == "SetOrientation") {
            vec(1, to.front);
            vec(4, to.top);
            return kOk;
        }
        if (m == "SetDistanceFactor") {
            to.distanceFactor = asFloat(c.arg(1));
            return kOk;
        }
        if (m == "SetRolloffFactor") {
            to.rolloffFactor = asFloat(c.arg(1));
            return kOk;
        }
        if (m == "SetDopplerFactor") {
            to.dopplerFactor = asFloat(c.arg(1));
            return kOk;
        }
        if (m == "SetAllParameters" || m == "GetAllParameters") {
            const uint32_t p = c.arg(1);
            if (!c.valid(p, 64))
                return kErrInvalidParam;
            if (m == "GetAllParameters") {
                c.write32(p, 64);
                putVec(p + 4, l.position);
                putVec(p + 16, l.velocity);
                putVec(p + 28, l.front);
                putVec(p + 40, l.top);
                c.write32(p + 52, asBits(l.distanceFactor));
                c.write32(p + 56, asBits(l.rolloffFactor));
                c.write32(p + 60, asBits(l.dopplerFactor));
                return kOk;
            }
            for (int i = 0; i < 3; ++i) {
                to.position[i] = asFloat(c.read32(p + 4 + 4 * uint32_t(i)));
                to.velocity[i] = asFloat(c.read32(p + 16 + 4 * uint32_t(i)));
                to.front[i] = asFloat(c.read32(p + 28 + 4 * uint32_t(i)));
                to.top[i] = asFloat(c.read32(p + 40 + 4 * uint32_t(i)));
            }
            to.distanceFactor = asFloat(c.read32(p + 52));
            to.rolloffFactor = asFloat(c.read32(p + 56));
            to.dopplerFactor = asFloat(c.read32(p + 60));
            return kOk;
        }
        if (m == "GetPosition") {
            putVec(c.arg(1), l.position);
            return kOk;
        }
        if (m == "GetVelocity") {
            putVec(c.arg(1), l.velocity);
            return kOk;
        }
        if (m == "GetOrientation") {
            putVec(c.arg(1), l.front);
            putVec(c.arg(2), l.top);
            return kOk;
        }
        if (m == "GetDistanceFactor" || m == "GetRolloffFactor" || m == "GetDopplerFactor") {
            outF(c.arg(1), m == "GetDistanceFactor"  ? l.distanceFactor
                           : m == "GetRolloffFactor" ? l.rolloffFactor
                                                     : l.dopplerFactor);
            return kOk;
        }
        // Every setting made with DS3D_DEFERRED, the listener's and the
        // buffers', applied at once, and EAX's.
        if (m == "CommitDeferredSettings") {
            commitListener();
            s->eaxListener.commit();
            for (Buffer *b : s->buffers) {
                b->commitPlace();
                b->eax.commit();
            }
            if (s->eaxUsed)
                useEax();
            return kOk;
        }
        return std::nullopt;
    }

    bool pending = false; // deferredPlace holds settings to commit
};

// The IDirectSound object: it makes the buffers.
class Device : public ComObject {
public:
    DirectSound::State *s = nullptr;
    uint32_t level = 0; // SetCooperativeLevel's: DSSCL_NORMAL 1 .. WRITEPRIMARY 4
    // Made by A3D's class, and what the program set of A3D, only to be asked
    // for again: `absorption` scales how the air muffles far sounds, and
    // Aureal's documents don't say how much it does.
    bool a3d = false;
    std::array<uint32_t, 3> outputMode{2, 2, 1}; // wide speakers, twice; stereo
    uint32_t resourceMode = 0;
    uint32_t absorption = asBits(1);

    const ComInterface *query(const std::string &iid) override {
        if (a3d)
            for (const ComInterface &f : s->a3d)
                if (iid == f.iid)
                    return &f;
        return iid == kIidDirectSound ? &s->directSound : nullptr;
    }

    // IA3d's and IA3d2's methods.
    std::optional<uint32_t> invokeA3d(std::string_view m, Cpu &c) {
        constexpr uint32_t kLastResourceMode = 3;
        if (m == "SetOutputMode") {
            outputMode = {c.arg(1), c.arg(2), c.arg(3)};
            return kOk;
        }
        if (m == "GetOutputMode") {
            for (int i = 0; i < 3; ++i)
                put32(c, c.arg(1 + i), outputMode[size_t(i)]);
            return kOk;
        }
        if (m == "SetResourceManagerMode") {
            if (c.arg(1) > kLastResourceMode)
                return kErrInvalidParam;
            resourceMode = c.arg(1);
            return kOk;
        }
        if (m == "SetHFAbsorbFactor") {
            if (!(asFloat(c.arg(1)) >= 0))
                return kErrInvalidParam;
            absorption = c.arg(1);
            return kOk;
        }
        if (m == "GetResourceManagerMode" || m == "GetHFAbsorbFactor") {
            put32(c, c.arg(1), m == "GetHFAbsorbFactor" ? absorption : resourceMode);
            return kOk;
        }
        if (m == "RegisterVersion") { // A3D 1.0, 1.2, 2.0 and 3.0
            const uint32_t v = c.arg(1);
            return v == 10 || v == 12 || v == 20 || v == kA3dNewestVersion ? kOk : kErrInvalidParam;
        }
        if (m == "GetSoftwareCaps") { // (A3DCAPS_SOFTWARE*), of which only the version is given
            put32(c, c.arg(1) + 4, kA3dNewestVersion);
            return kOk;
        }
        if (m == "GetHardwareCaps") // nothing's given
            return kOk;
        return std::nullopt;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        if (&iface != &s->directSound)
            return invokeA3d(m, c);
        if (m == "SetCooperativeLevel") {
            level = c.arg(2);
            std::lock_guard<std::mutex> lock(s->mutex);
            s->writePrimary = level == kWritePrimary;
            return kOk;
        }
        if (m == "Initialize" || m == "Compact" || m == "SetSpeakerConfig")
            return kOk;
        if (m == "GetSpeakerConfig") { // DSSPEAKER_STEREO 4
            if (c.valid(c.arg(1), 4))
                c.write32(c.arg(1), 4);
            return kOk;
        }
        // GetCaps(DSCAPS*): a card mixing 8 and 16 bits, mono and stereo, at
        // any rate (DSCAPS_PRIMARYMONO to CONTINUOUSRATE, and the secondary
        // ones), in software but for the buffers it's said to have.
        if (m == "GetCaps") {
            const uint32_t p = c.arg(1);
            if (!c.valid(p, 96))
                return kErrInvalidParam;
            std::memset(c.memory().data() + p + 4, 0, 92);
            c.write32(p + 4, 0x1 | 0x2 | 0x4 | 0x8 | 0x10 | 0x100 | 0x200 | 0x400 | 0x800);
            c.write32(p + 8, 100);
            c.write32(p + 12, 100000);
            c.write32(p + 16, 1); // primary buffers
            // The most it can mix and those free, then the same of 3D ones:
            // each in all, static and streaming.
            std::lock_guard<std::mutex> lock(s->mutex);
            for (uint32_t i = 0; i < 12; ++i)
                c.write32(p + 20 + 4 * i, s->hardwareBuffers - (i / 3 % 2 ? s->hardwareUsed : 0));
            return kOk;
        }
        // CreateSoundBuffer(DSBUFFERDESC*, out, outer): size, flags, bytes,
        // reserved, format.
        if (m == "CreateSoundBuffer") {
            const uint32_t desc = c.arg(1);
            const uint32_t out = c.arg(2);
            if (!c.valid(desc, 20) || !c.valid(out, 4))
                return kErrInvalidParam;
            const uint32_t flags = c.read32(desc + 4);
            auto b = std::make_shared<Buffer>(s);
            b->flags = flags;
            if (flags & kPrimary) {
                b->primary = true;
            } else {
                const uint32_t bytes = c.read32(desc + 8);
                const uint32_t fmt = c.read32(desc + 16);
                if (!bytes || bytes > (16u << 20) || !c.valid(fmt, 16))
                    return kErrInvalidParam;
                b->format = WaveFormat::read(c, fmt);
                if (!b->format.usable() || b->format.rate < 100 || b->format.rate > 100000)
                    return kErrBadFormat;
                const uint32_t address = s->process.memory().alloc(bytes);
                if (!address)
                    return kEOutOfMemory;
                std::memset(c.memory().data() + address, b->format.bits == 8 ? 0x80 : 0, bytes);
                b->memory = std::make_shared<Memory>(s->process, address, bytes);
                b->frequency = b->format.rate;
                if (!b->takeHardware())
                    return kErrAllocated;
            }
            b->attach();
            c.write32(out, s->com->pointer(b, s->buffer));
            return kOk;
        }
        // DuplicateSoundBuffer(buffer, out): the same sound, its own playing.
        if (m == "DuplicateSoundBuffer") {
            auto from = s->com->shared<Buffer>(c.arg(1));
            if (!from || from->primary || !c.valid(c.arg(2), 4))
                return kErrInvalidParam;
            auto b = std::make_shared<Buffer>(s);
            {
                std::lock_guard<std::mutex> lock(s->mutex);
                b->memory = from->memory;
                b->format = from->format;
                b->flags = from->flags;
                b->frequency = from->format.rate;
                b->volume = from->volume;
                b->pan = from->pan;
                b->place = from->place;
                b->eax = from->eax;
            }
            if (!b->takeHardware())
                return kErrAllocated;
            b->attach();
            c.write32(c.arg(2), s->com->pointer(b, s->buffer));
            return kOk;
        }
        return std::nullopt;
    }
};

// The IDirectSoundCapture object a program makes by its class: it finds no
// device to be initialized with.
class Capture : public ComObject {
public:
    DirectSound::State *s = nullptr;

    const ComInterface *query(const std::string &iid) override { return iid == kIidCapture ? &s->capture : nullptr; }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        return m == "Initialize" ? kErrNoDriver : kErrUninitialized;
    }
};

class Output : public audio::OutputStream {
public:
    explicit Output(std::shared_ptr<DirectSound::State> s) : _s(std::move(s)) {}
    void read(int16_t *out, int frames, int rate) override { _s->read(out, frames, rate); }

private:
    std::shared_ptr<DirectSound::State> _s;
};

} // namespace

void DirectSound::State::read(int16_t *out, int frames, int rate) {
    std::fill(out, out + size_t(std::max(frames, 0)) * 2, int16_t(0));
    std::lock_guard<std::mutex> lock(mutex);
    if (!open || frames <= 0 || rate <= 0)
        return;
    mix.assign(size_t(frames) * 2, 0);
    const uint64_t at = now();
    const uint8_t *bytes = cpu.memory().data();
    const double master = decibels(masterVolume);
    if (environment)
        reflecting.assign(size_t(frames), 0);
    for (Buffer *b : buffers) {
        // The primary buffer alone, when the program mixes into it itself.
        if (b->primary != writePrimary || !b->memory)
            continue;
        const uint32_t position = b->position(at);
        if (!b->playing)
            continue;
        const uint32_t block = b->block();
        const uint32_t count = b->size() / block;
        if (!count || !cpu.valid(b->memory->address, b->size()))
            continue;
        // Follow the play position the program sees; within a tenth of a
        // second, keep to the mixer's own steady pace instead.
        const double target = double(position / block);
        const double drift = std::fmod(target - b->outCursor + 1.5 * count, double(count)) - 0.5 * count;
        if (!b->outSynced || std::fabs(drift) > b->frequency / 10.0) {
            b->outCursor = target;
            b->outSynced = true;
        }
        const double gain = b->primary ? master : master * decibels(b->volume);
        double left = gain * (b->pan > 0 ? decibels(-b->pan) : 1.0);
        double right = gain * (b->pan < 0 ? decibels(b->pan) : 1.0);
        double step = double(b->frequency) / double(rate);
        audio::EnvironmentSends sends;
        double toRoom = 0; // how much of it the surroundings reflect
        double muffle = 1; // the rear's low-pass coefficient: 1 passes all
        if ((b->flags & kCtrl3d) && !b->primary) {
            const Ds3dResult placed = spatialize(listenerNow, b->place, rolloff);
            const bool muted = (b->flags & kMuteAtMaxDistance) && placed.beyond;
            left = muted ? 0 : gain * placed.left;
            right = muted ? 0 : gain * placed.right;
            step *= placed.doppler;
            if (environment && !muted) {
                const double metres = listenerNow.distanceFactor;
                const audio::SourcePlace at3d{placed.distance * metres,
                                              b->place.minDistance * metres,
                                              listenerNow.rolloffFactor,
                                              placed.attenuation,
                                              placed.outside,
                                              double(b->place.insideCone),
                                              double(b->place.outsideCone),
                                              b->place.coneOutsideVolume};
                const bool disabled = b->place.mode == 2; // DS3DMODE_DISABLE
                sends = audio::sendsOf(*environment, b->eax.source(), disabled ? nullptr : &at3d);
                left *= sends.direct;
                right *= sends.direct;
                toRoom = gain * sends.room;
            }
            if (placed.behind > 0)
                muffle = lowPassCoefficient(rearCutoff(placed.behind), rate);
        }
        const double directPole = audio::highPole(sends.directHigh, rate);
        const double roomPole = audio::highPole(sends.roomHigh, rate);
        const uint8_t *data = bytes + b->memory->address;
        const bool eight = b->format.bits == 8;
        const int channels = b->format.channels;
        auto sample = [&](uint32_t frame, int channel) {
            const uint8_t *p = data + frame * block + uint32_t(channel * (eight ? 1 : 2));
            return eight ? double((int(p[0]) - 128) << 8) : double(int16_t(p[0] | p[1] << 8));
        };
        for (int i = 0; i < frames; ++i) {
            if (b->outCursor >= double(count)) {
                if (!b->looping)
                    break;
                b->outCursor = std::fmod(b->outCursor, double(count));
            }
            const uint32_t f = uint32_t(b->outCursor);
            b->enter(f * block / kFreshBlock, at);
            if (b->staleBlock) {
                b->outCursor += step;
                continue;
            }
            double l = sample(f, 0);
            double r = channels > 1 ? sample(f, 1) : l;
            if (toRoom > 0)
                reflecting[size_t(i)] += toRoom * (b->roomLow += (1 - roomPole) * ((l + r) / 2 - b->roomLow));
            if (directPole > 0) {
                l = b->directLow[0] += (1 - directPole) * (l - b->directLow[0]);
                r = b->directLow[1] += (1 - directPole) * (r - b->directLow[1]);
            }
            if (muffle < 1) {
                l = b->rearLow[0] += muffle * (l - b->rearLow[0]);
                r = b->rearLow[1] += muffle * (r - b->rearLow[1]);
            } else { // where it starts from once it's behind
                b->rearLow[0] = l;
                b->rearLow[1] = r;
            }
            mix[size_t(i) * 2] += int32_t(l * left);
            mix[size_t(i) * 2 + 1] += int32_t(r * right);
            b->outCursor += step;
        }
    }
    if (environment) {
        reflected.assign(mix.size(), 0);
        reverb.set(*environment, rate);
        reverb.add(reflecting.data(), reflected.data(), size_t(frames));
        for (size_t i = 0; i < mix.size(); ++i)
            mix[i] += int32_t(reflected[i]);
    }
    const auto [left, right] = lines->gains(SoundLines::kWave);
    for (size_t i = 0; i < mix.size(); ++i)
        out[i] = int16_t(std::clamp(mix[i], -32768, 32767) * (i % 2 ? right : left));
}

void DirectSound::State::setDueEvents() {
    std::vector<uint32_t> due;
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (!open)
            return;
        const uint64_t at = now();
        for (Buffer *b : buffers)
            if (!b->notifications.empty())
                b->position(at);
        due.swap(dueEvents);
    }
    for (const uint32_t event : due)
        process.setEvent(event);
}

DirectSound::DirectSound(Win32Process &process, std::shared_ptr<SoundLines> lines)
    : _s(std::make_shared<State>(process, orOwnLines(std::move(lines)))) {
    State *s = _s.get();
    for (ComInterface *f : {&s->directSound, &s->buffer, &s->notify, &s->buffer3d, &s->listener, &s->dsProperties,
                            &s->ksProperties, &s->capture})
        s->com->define(*f);
    for (ComInterface &f : s->a3d)
        s->com->define(f);
    // Called for each sound, many times a frame, writing no memory but
    // through Cpu::write32: the instruction cache needn't check its code
    // after each (Cpu::setWritesTracked).
    for (const char *m : {"SetPosition", "SetVelocity", "SetMinDistance", "SetMaxDistance", "SetMode"})
        process.cpu().setWritesTracked(s->buffer3d.name + "::" + m);
    for (const char *m : {"SetVolume", "SetPan", "SetFrequency", "GetStatus", "GetCurrentPosition"})
        process.cpu().setWritesTracked(s->buffer.name + "::" + m);
    const char *dll = "DSOUND.dll";
    // DirectSoundCreate(guid, out, outer): the one card.
    const auto create = [s](Cpu &c) {
        if (!c.valid(c.arg(1), 4))
            return kErrInvalidParam;
        auto device = std::make_shared<Device>();
        device->s = s;
        c.write32(c.arg(1), s->com->pointer(device, s->directSound));
        return kOk;
    };
    process.provideStdcall(dll, "DirectSoundCreate", 3, create);
    // Programs linked to it by number import it as DSOUND's first export.
    process.provideStdcall(dll, "#1", 3, create);
    // DirectSoundEnumerateA(callback(guid, description, module, context), context)
    const uint32_t names = process.memory().alloc(64);
    process.cpu().writeString(names, "Primary Sound Driver", 32);
    process.cpu().writeString(names + 32, "", 32);
    process.provideStdcall(dll, "DirectSoundEnumerateA", 2, [names](Cpu &c) {
        uint32_t keepGoing = 0;
        c.call(c.arg(0), {0, names, names + 32, c.arg(1)}, keepGoing);
        return kOk;
    });
    const uint32_t wideNames = process.memory().alloc(128);
    for (uint32_t i = 0; i < 64; ++i)
        process.cpu().write16(wideNames + 2 * i, process.cpu().read8(names + i));
    process.provideStdcall(dll, "DirectSoundEnumerateW", 2, [wideNames](Cpu &c) {
        uint32_t keepGoing = 0;
        c.call(c.arg(0), {0, wideNames, wideNames + 64, c.arg(1)}, keepGoing);
        return kOk;
    });

    // Nothing to record from: no device is listed, and none made.
    process.provideStdcall(dll, "DirectSoundCaptureCreate", 3, [](Cpu &c) {
        if (!c.valid(c.arg(1), 4))
            return kErrInvalidParam;
        c.write32(c.arg(1), 0);
        return kErrNoDriver;
    });
    for (const char *name : {"DirectSoundCaptureEnumerateA", "DirectSoundCaptureEnumerateW"})
        process.provideStdcall(dll, name, 2, [](Cpu &c) { return c.arg(0) ? kOk : kErrInvalidParam; });

    process.addEventSource([weak = std::weak_ptr<State>(_s)] {
        if (const auto state = weak.lock())
            state->setDueEvents();
    });

    auto earlier = process.createComObject;
    process.createComObject = [weak = std::weak_ptr<State>(_s), earlier](const std::string &clsid,
                                                                         const std::string &iid, uint32_t out) {
        const auto state = weak.lock();
        const bool a3d = state && state->offersA3d && clsid == kClsidA3d;
        if (!state || !state->com || (clsid != kClsidDirectSound && clsid != kClsidCapture && !a3d))
            return earlier ? earlier(clsid, iid, out) : kClassNotRegistered;
        const auto give = [&](auto object) {
            object->s = state.get();
            const ComInterface *f = object->query(iid);
            if (!f)
                return kENoInterface;
            if (state->cpu.valid(out, 4))
                state->cpu.write32(out, state->com->pointer(object, *f));
            return kOk;
        };
        if (clsid == kClsidCapture)
            return give(std::make_shared<Capture>());
        auto device = std::make_shared<Device>();
        device->a3d = a3d;
        return give(device);
    };
}

DirectSound::~DirectSound() {
    {
        std::lock_guard<std::mutex> lock(_s->mutex);
        _s->open = false;
    }
    _s->com.reset();
}

std::shared_ptr<audio::OutputStream> DirectSound::output() {
    return std::make_shared<Output>(_s);
}

size_t DirectSound::buffersMade() const {
    std::lock_guard<std::mutex> lock(_s->mutex);
    return _s->made;
}

void DirectSound::setRolloff(Rolloff rolloff) {
    std::lock_guard<std::mutex> lock(_s->mutex);
    _s->rolloff = rolloff;
}

void DirectSound::offerHardware(uint32_t buffers) {
    std::lock_guard<std::mutex> lock(_s->mutex);
    _s->hardwareBuffers = buffers;
}

void DirectSound::offerA3d() {
    _s->offersA3d = true;
}

void DirectSound::silenceStale() {
    std::lock_guard<std::mutex> lock(_s->mutex);
    _s->silencesStale = true;
}

DirectSound::Freshness DirectSound::freshness() const {
    std::lock_guard<std::mutex> lock(_s->mutex);
    return _s->freshness;
}

void DirectSound::setEnvironment(const audio::Environment *environment) {
    std::lock_guard<std::mutex> lock(_s->mutex);
    if (environment)
        _s->environment = *environment;
    else
        _s->environment.reset();
}

size_t DirectSound::buffersPlaying() const {
    std::lock_guard<std::mutex> lock(_s->mutex);
    const uint64_t now = _s->now();
    size_t n = 0;
    for (Buffer *b : _s->buffers) {
        b->position(now);
        n += !b->primary && b->playing;
    }
    return n;
}

} // namespace reluva::x86
