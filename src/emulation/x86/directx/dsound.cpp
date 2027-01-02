// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IDirectSound, IDirectSoundBuffer, IDirectSoundNotify,
// IDirectSound3DBuffer and IDirectSound3DListener, as the DirectX 5 SDK's
// dsound.h declares them and its documentation describes them; capture, as
// a machine with nothing to record from; IDirectSound8 and
// IDirectSoundBuffer8, by the Windows SDK's dsound.h and Microsoft's
// published reference.

#include "emulation/x86/directx/dsound.h"

#include "audio/binaural.h"
#include "audio/environment.h"
#include "audio/mixer.h"
#include "common/log.h"
#include "common/maths.h"
#include "emulation/x86/a3d_interfaces.h"
#include "emulation/x86/sound_lines.h"
#include "emulation/x86/com.h"
#include "emulation/x86/com_values.h"
#include "emulation/x86/directx/eax.h"
#include "emulation/x86/sound_card.h"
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

const char *const kIidDirectSound8 = "{c50a7e93-f395-4834-9ef6-7fa99de50966}";
const char *const kIidBuffer8 = "{6825a449-7524-4d82-920f-50e36ab3ab1e}";
const char *const kClsidDirectSound8 = "{3901cc3f-84b5-4fa4-ba35-aa8172b8a09b}";
const char *const kSubtypePcm = "{00000001-0000-0010-8000-00aa00389b71}";
const char *const kSubtypeFloat = "{00000003-0000-0010-8000-00aa00389b71}"; // KSDATAFORMAT_SUBTYPE_IEEE_FLOAT
// DSDEVID_: the defaults a program may name in place of a device's own.
const char *const kDefaultPlayback = "{def00000-9c6d-47ed-aaf1-4dda8f2b5c03}";
const char *const kDefaultCapture = "{def00001-9c6d-47ed-aaf1-4dda8f2b5c03}";
const char *const kDefaultVoicePlayback = "{def00002-9c6d-47ed-aaf1-4dda8f2b5c03}";
const char *const kDefaultVoiceCapture = "{def00003-9c6d-47ed-aaf1-4dda8f2b5c03}";
// The card's own, Reluva's: a real card's is its driver's.
const char *const kCardGuid = "{2b81caeb-2038-45a2-8543-e2d9d9d5b7bc}";
const char *const kNoGuid = "{00000000-0000-0000-0000-000000000000}";
const char *const kNoVirtualization = "{c241333f-1c1b-11d2-94f5-00c04fc28aca}"; // DS3DALG_

constexpr uint32_t kOk = 0;
constexpr uint32_t kPannedInstead = 0x0878000au; // DS_NO_VIRTUALIZATION
constexpr uint32_t kErrInvalidParam = 0x80070057u;
constexpr uint32_t kErrInvalidCall = 0x88780032u;
constexpr uint32_t kErrBadFormat = 0x88780064u;
constexpr uint32_t kErrAllocated = 0x8878000au;
constexpr uint32_t kErrUnsupported = 0x80004001u;
constexpr uint32_t kErrControlUnavailable = 0x8878001eu;
constexpr uint32_t kErrPriorityNeeded = 0x88780046u;
constexpr uint32_t kErrNoDriver = 0x88780078u;
constexpr uint32_t kErrAlreadyInitialized = 0x88780082u;
constexpr uint32_t kErrBufferLost = 0x88780096u;
constexpr uint32_t kErrUninitialized = 0x887800aau;
constexpr uint32_t kErrBufferTooSmall = 0x887800b4u;
constexpr uint32_t kErrEffectsUnavailable = 0x887800dcu;
constexpr uint32_t kErrObjectNotFound = 0x88781161u;
// KSPROPERTY_SUPPORT_GET and _SET.
constexpr uint32_t kSupportGet = 1;
constexpr uint32_t kSupportSet = 2;

// DSBUFFERDESC's flags.
constexpr uint32_t kPrimary = 0x1;
constexpr uint32_t kCtrl3d = 0x10;
constexpr uint32_t kCtrlFrequency = 0x20;
constexpr uint32_t kCtrlPan = 0x40;
constexpr uint32_t kCtrlVolume = 0x80;
constexpr uint32_t kCtrlPositionNotify = 0x100;
constexpr uint32_t kCtrlEffects = 0x200;
constexpr uint32_t kMuteAtMaxDistance = 0x20000;
constexpr uint32_t kLocDefer = 0x40000;
// Where a buffer is to be mixed: by the card (DSBCAPS_LOCHARDWARE, which a
// card that says it can't is let off), or not.
constexpr uint32_t kLocHardware = 0x4;
constexpr uint32_t kLocSoftware = 0x8;
// The 3D methods' last argument: applied now, or at CommitDeferredSettings.
constexpr uint32_t kDeferred = 1;
// Play's flags (DSBPLAY_): hardware asked for, and all those that choose a
// voice or whose to take, for buffers of DSBCAPS_LOCDEFER only.
constexpr uint32_t kPlayHardware = 0x2;
constexpr uint32_t kPlayVoice = 0x3e;
constexpr uint32_t kEffectsMinMs = 150;        // DSBSIZE_FX_MIN
constexpr uint32_t kEffectUnknown = 5;         // DSFXR_UNKNOWN
constexpr uint32_t kUncertified = 1;           // DS_UNCERTIFIED
constexpr uint32_t kNotificationsMax = 100000; // DSBNOTIFICATIONS_MAX
constexpr uint16_t kFormatPcm = 1;
constexpr uint16_t kFormatFloat = 3; // WAVE_FORMAT_IEEE_FLOAT
constexpr uint16_t kFormatExtensible = 0xfffe;
// The most channels DirectSound 8's buffers are let have, Reluva's limit:
// 7.1's.
constexpr uint16_t kChannelsMax = 8;
// SPEAKER_FRONT_LEFT and the rest of WAVEFORMATEXTENSIBLE's positions, by
// their bits; those past them are reserved.
constexpr int kPositions = 18;
// DSSPEAKER_: the configurations, the last 5POINT1_SURROUND, and stereo's
// geometries, the arc its speakers span in degrees.
constexpr uint32_t kSpeakerStereo = 4;
constexpr uint32_t kSpeakerLast = 9;
constexpr std::array<uint32_t, 4> kGeometries = {5, 10, 20, 180};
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
// DirectSound 8's: the older interfaces' methods and a few after them.
const std::vector<ComInterface::Method> kDirectSound8Methods = [] {
    std::vector<ComInterface::Method> m = kDirectSoundMethods;
    m.push_back({"VerifyCertification", 1});
    return m;
}();
const std::vector<ComInterface::Method> kBuffer8Methods = [] {
    std::vector<ComInterface::Method> m = kBufferMethods;
    m.push_back({"SetFX", 3});
    m.push_back({"AcquireResources", 3});
    m.push_back({"GetObjectInPath", 4});
    return m;
}();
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

// A format, as WAVEFORMATEX gives it: PCM, or with DirectSound 8 also
// floating point and WAVEFORMATEXTENSIBLE's.
struct WaveFormat {
    uint16_t tag = kFormatPcm; // an extensible one's by its subtype
    uint16_t channels = 2;
    uint32_t rate = 22050;
    uint16_t bits = 16; // the container's
    // Given as a WAVEFORMATEXTENSIBLE: its precision and speakers.
    bool extensible = false;
    uint16_t validBits = 0;
    uint32_t channelMask = 0;
    uint16_t blockAlign() const { return uint16_t(channels * (bits / 8)); }
    bool usable() const {
        return tag == kFormatPcm && !extensible && (channels == 1 || channels == 2) && (bits == 8 || bits == 16);
    }
    // DirectSound 8's: WAVEFORMATEX alone can say only mono and stereo, and
    // PCM's 8 and 16 bits.
    bool usable8() const {
        if (!extensible)
            return usable() || (tag == kFormatFloat && (channels == 1 || channels == 2) && bits == 32);
        if (!channels || channels > kChannelsMax || validBits > bits)
            return false;
        return tag == kFormatFloat ? bits == 32 : tag == kFormatPcm && bits % 8 == 0 && bits >= 8 && bits <= 32;
    }
    static WaveFormat read(Cpu &c, uint32_t p) {
        WaveFormat f;
        f.tag = c.read16(p);
        f.channels = c.read16(p + 2);
        f.rate = c.read32(p + 4);
        f.bits = c.read16(p + 14);
        return f;
    }
    // The same, or a WAVEFORMATEXTENSIBLE, as later programs give; one of
    // another subtype keeps its tag, which isn't usable.
    static WaveFormat readExtensible(Cpu &c, uint32_t p) {
        WaveFormat f = read(c, p);
        if (f.tag != kFormatExtensible || !c.valid(p, 40) || c.read16(p + 16) < 22)
            return f;
        f.extensible = true;
        f.validBits = c.read16(p + 18);
        f.channelMask = c.read32(p + 20);
        const std::string subtype = ComHost::guid(c, p + 24);
        if (subtype == kSubtypePcm)
            f.tag = kFormatPcm;
        else if (subtype == kSubtypeFloat)
            f.tag = kFormatFloat;
        return f;
    }
    uint32_t size() const { return extensible ? 40 : 18; }
    // As WAVEFORMATEX's first 16 bytes, or the whole of an extensible one.
    void write(Cpu &c, uint32_t p) const {
        c.write16(p, extensible ? kFormatExtensible : tag);
        c.write16(p + 2, channels);
        c.write32(p + 4, rate);
        c.write32(p + 8, rate * blockAlign());
        c.write16(p + 12, blockAlign());
        c.write16(p + 14, bits);
        if (!extensible)
            return;
        c.write16(p + 16, 22);
        c.write16(p + 18, validBits);
        c.write32(p + 20, channelMask);
        ComHost::writeGuid(c, p + 24, tag == kFormatFloat ? kSubtypeFloat : kSubtypePcm);
    }
    // A sample, as 16 bits would have it: more bits are finer, floating
    // point's -1 to 1 is the whole range, and beyond it is clipped.
    double sample(const uint8_t *p) const {
        if (bits == 8)
            return double((int(p[0]) - 128) << 8);
        if (bits == 16)
            return double(int16_t(p[0] | p[1] << 8));
        if (tag == kFormatFloat) {
            float f;
            std::memcpy(&f, p, 4);
            return f >= -1 && f <= 1 ? f * 32768.0 : f > 1 ? 32768.0 : f < -1 ? -32768.0 : 0.0;
        }
        const uint32_t top = bits == 24
                                 ? uint32_t(p[0]) << 8 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 24
                                 : uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
        return double(int32_t(top)) / 65536.0;
    }
};

// How a buffer of more than two channels, or of named speakers, is heard on
// the card's two, Reluva's own: front left and right as they are; the
// centres at -3 dB in both; the others at -3 dB on their side; the
// low-frequency channel left out. A channel with no speaker is silent.
struct Downmix {
    bool used = false;
    std::array<double, kChannelsMax> left{};
    std::array<double, kChannelsMax> right{};

    explicit Downmix(const WaveFormat &f) {
        constexpr double kHalf = 0.70710678118654752; // -3 dB
        // Each position's side: -1 left, 1 right, 0 both, 2 neither.
        constexpr std::array<int, kPositions> kSides = {-1, 1, 0, 2, -1, 1, -1, 1, 0, -1, 1, 0, -1, 0, 1, -1, 0, 1};
        const bool stereoMask = f.channelMask == 0 || f.channelMask == 0x3;
        used = f.channels > 2 || (f.channels == 2 && f.extensible && !stereoMask);
        if (!used)
            return;
        // No mask: the positions in their order, as many as there are channels.
        const uint32_t mask = f.channelMask ? f.channelMask : (1u << f.channels) - 1;
        int channel = 0;
        for (int at = 0; at < kPositions && channel < f.channels; ++at) {
            if (!(mask & (1u << at)))
                continue;
            const int side = kSides[size_t(at)];
            const double gain = at < 2 ? 1.0 : kHalf;
            left[size_t(channel)] = side == -1 || side == 0 ? gain : 0.0;
            right[size_t(channel)] = side == 1 || side == 0 ? gain : 0.0;
            ++channel;
        }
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
    ComInterface directSound8{"IDirectSound8", kIidDirectSound8, kDirectSound8Methods};
    ComInterface buffer8{"IDirectSoundBuffer8", kIidBuffer8, kBuffer8Methods};
    bool version8 = false; // provideVersion8's interfaces are there
    // SetSpeakerConfig's, with DirectSound 8: the system's, not a device's.
    uint32_t speakers = kSpeakerStereo;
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
    bool headphones = false;
    bool listenerPending = false; // listenerDeferred holds settings to commit
    int32_t masterVolume = 0;
    // Between a buffer's samples: the nearest, as this mixer has always
    // heard them, unless the player chose (audio::Mixer::setResampling).
    audio::Resampling resampling = audio::Resampling::kNearest;
    // The program mixes into the primary buffer itself (SetCooperativeLevel):
    // the other buffers are lost and not heard.
    bool writePrimary = false;
    // Events play has passed, set at the next wait: the mixer's thread may
    // find a buffer at its end, and mustn't touch the process's objects.
    std::vector<uint32_t> dueEvents;
    size_t made = 0;
    std::vector<int32_t> mix;
    // How many buffers the card mixes itself, and how many of them are used;
    // then the same of those of them that are 3D.
    uint32_t hardwareBuffers = 0;
    uint32_t hardwareUsed = 0;
    uint32_t hardware3d = 0;
    uint32_t hardware3dUsed = 0;
    // The secondary buffers' rates GetCaps gives, in Hz.
    uint32_t lowestRate = 100;
    uint32_t highestRate = 100000;
    bool offersEax = true;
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
    bool hardware = false;   // one of those the card mixes
    bool hardware3d = false; // and one of its 3D ones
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
    std::optional<audio::Binaural> head; // its ears, placed for headphones
    int headRate = 0;
    double directLow[2]{};
    double roomLow = 0;
    bool version8 = false; // made by an IDirectSound8
    bool acquired = false; // a DSBCAPS_LOCDEFER buffer has its voice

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
        hardware = s->hardwareUsed < s->hardwareBuffers && (!(flags & kCtrl3d) || s->hardware3dUsed < s->hardware3d);
        hardware3d = hardware && (flags & kCtrl3d);
        s->hardwareUsed += hardware;
        s->hardware3dUsed += hardware3d;
        return hardware || !(flags & kLocHardware);
    }
    ~Buffer() override {
        std::lock_guard<std::mutex> lock(s->mutex);
        s->buffers.erase(this);
        s->hardwareUsed -= hardware;
        s->hardware3dUsed -= hardware3d;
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
            stopped();
            startPosition = 0;
            return 0;
        }
        notifyTo(at);
        return uint32_t(at % size()) / block() * block();
    }
    void stopped() {
        if (playing)
            notifyStop();
        playing = false;
        acquired = false;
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
        if (iid == kIidBuffer8 && version8 && !primary)
            return &s->buffer8;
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
        const std::optional<EaxProperties::Set> set =
            s->offersEax ? EaxProperties::named(name) : std::optional<EaxProperties::Set>();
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
        position(s->now()); // those passed until now are the old ones'
        if ((version8 && playing) || count > kNotificationsMax || (count && !c.valid(p, 8 * count)))
            return kErrInvalidParam;
        std::vector<Notification> asked;
        for (uint32_t i = 0; i < count; ++i) {
            const Notification n{c.read32(p + 8 * i), c.read32(p + 8 * i + 4)};
            if (n.offset != kOffsetStop && n.offset >= size())
                return kErrInvalidParam;
            asked.push_back(n);
        }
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
                out(3, format.size());
                return kOk;
            }
            // An extensible one whole, as the documentation asks room for.
            if (format.extensible) {
                if (c.arg(2) < 40 || !c.valid(p, 40))
                    return kErrInvalidParam;
                format.write(c, p);
                out(3, 40);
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
            const WaveFormat f = version8 ? WaveFormat::readExtensible(c, c.arg(1)) : WaveFormat::read(c, c.arg(1));
            if (!(version8 ? f.usable8() : f.usable()))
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
        if (m == "GetStatus") { // DSBSTATUS_PLAYING 1, _BUFFERLOST 2, _LOOPING 4, _LOCSOFTWARE 0x10
            position(s->now());
            out(1, (playing ? 1u : 0u) | (lost() ? 2u : 0u) | (playing && looping ? 4u : 0u) | (acquired ? 0x10u : 0u));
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
            if (version8) {
                const bool defers = flags & kLocDefer;
                if (!defers && (c.arg(2) || (c.arg(3) & kPlayVoice)))
                    return kErrInvalidParam;
                if (c.arg(3) & kPlayHardware)
                    return kErrInvalidCall;
                acquired = defers;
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
            stopped();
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
        // SetFX(count, DSEFFECTDESC*, results): no effect is stood in for,
        // so none is found; none can still be asked for.
        if (m == "SetFX") {
            const uint32_t count = c.arg(1);
            const uint32_t results = c.arg(3);
            if (!(flags & kCtrlEffects))
                return kErrControlUnavailable;
            position(s->now());
            if (playing)
                return kErrInvalidCall;
            if (!count)
                return c.arg(2) ? kErrInvalidParam : kOk;
            if (!c.arg(2) || (results && !c.valid(results, 4 * count)))
                return kErrInvalidParam;
            for (uint32_t i = 0; results && i < count; ++i)
                c.write32(results + 4 * i, kEffectUnknown);
            return kErrEffectsUnavailable;
        }
        if (m == "AcquireResources") { // (Play's flags, effects, results)
            if (c.arg(2))              // as many as SetFX was given
                return kErrInvalidParam;
            if (c.arg(1) & kPlayHardware)
                return kErrControlUnavailable;
            acquired = flags & kLocDefer;
            return kOk;
        }
        if (m == "GetObjectInPath") { // (class, index, iid, out): an effect
            out(4, 0);
            return flags & kCtrlEffects ? kErrObjectNotFound : kErrControlUnavailable;
        }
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
        // From the first sample that starts in the block: 24 bits' cross
        // the blocks' edges.
        const uint32_t width = format.bits / 8;
        const uint32_t start = (block * kFreshBlock + width - 1) / width * width;
        const uint32_t to = std::min(block * kFreshBlock + kFreshBlock, size());
        const uint8_t *data = s->cpu.memory().data() + memory->address;
        for (uint32_t p = start; p + width <= to; p += width) {
            if (std::abs(format.sample(data + p)) > kQuiet) {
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

// Whether a device's GUID, as a program gives it, is the card's: none, a
// default playback device's or its own.
bool namesCard(Cpu &c, uint32_t guid) {
    if (!guid)
        return true;
    if (!c.valid(guid, 16))
        return false;
    const std::string g = ComHost::guid(c, guid);
    return g == kDefaultPlayback || g == kDefaultVoicePlayback || g == kCardGuid;
}

// A DSSPEAKER_ configuration in its low byte, and for stereo one of its
// geometries in the third (DSSPEAKER_COMBINED); nothing else.
bool speakersValid(uint32_t v) {
    const uint32_t config = v & 0xff;
    const uint32_t geometry = v >> 16 & 0xff;
    if ((v & 0xff00ff00u) || config > kSpeakerLast)
        return false;
    return !geometry || (config == kSpeakerStereo &&
                         std::find(kGeometries.begin(), kGeometries.end(), geometry) != kGeometries.end());
}

// The IDirectSound object: it makes the buffers.
class Device : public ComObject {
public:
    DirectSound::State *s = nullptr;
    uint32_t level = 0;    // SetCooperativeLevel's: DSSCL_NORMAL 1 .. WRITEPRIMARY 4
    bool version8 = false; // an IDirectSound8
    bool ready = true;     // false for CoCreateInstance's, until Initialize
    // Made by A3D's class, and what the program set of A3D, only to be asked
    // for again: `absorption` scales how the air muffles far sounds, and
    // Aureal's documents don't say how much it does.
    bool a3d = false;
    std::array<uint32_t, 3> outputMode{2, 2, 1}; // wide speakers, twice; stereo
    uint32_t resourceMode = 0;
    uint32_t absorption = asBits(1);

    const ComInterface *query(const std::string &iid) override {
        if (version8 && iid == kIidDirectSound8)
            return &s->directSound8;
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
        if (&iface != &s->directSound && &iface != &s->directSound8)
            return invokeA3d(m, c);
        if (version8 && ready && m == "Initialize")
            return kErrAlreadyInitialized;
        if (s->version8 && m == "Initialize" && !namesCard(c, c.arg(1)))
            return kErrNoDriver;
        if (m == "Initialize")
            ready = true;
        if (!ready)
            return kErrUninitialized;
        if (m == "VerifyCertification") {
            if (!c.valid(c.arg(1), 4))
                return kErrInvalidParam;
            c.write32(c.arg(1), kUncertified);
            return kOk;
        }
        if (m == "SetCooperativeLevel") {
            level = c.arg(2);
            std::lock_guard<std::mutex> lock(s->mutex);
            s->writePrimary = level == kWritePrimary;
            return kOk;
        }
        if (s->version8 && m == "SetSpeakerConfig") {
            if (!speakersValid(c.arg(1)))
                return kErrInvalidParam;
            s->speakers = c.arg(1);
            return kOk;
        }
        if (s->version8 && m == "GetSpeakerConfig") {
            if (!c.valid(c.arg(1), 4))
                return kErrInvalidParam;
            c.write32(c.arg(1), s->speakers);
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
            std::lock_guard<std::mutex> lock(s->mutex);
            c.write32(p + 8, s->lowestRate);
            c.write32(p + 12, s->highestRate);
            c.write32(p + 16, 1); // primary buffers
            // The most it can mix and those free, then the same of 3D ones:
            // each in all, static and streaming.
            for (uint32_t i = 0; i < 12; ++i) {
                const bool is3d = i >= 6;
                const bool free = i / 3 % 2;
                c.write32(p + 20 + 4 * i, is3d ? s->hardware3d - (free ? s->hardware3dUsed : 0)
                                               : s->hardwareBuffers - (free ? s->hardwareUsed : 0));
            }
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
            b->version8 = version8;
            uint32_t made = kOk;
            if (flags & kPrimary) {
                b->primary = true;
            } else {
                const uint32_t bytes = c.read32(desc + 8);
                const uint32_t fmt = c.read32(desc + 16);
                if (!bytes || bytes > (16u << 20) || !c.valid(fmt, 16))
                    return kErrInvalidParam;
                b->format = version8 ? WaveFormat::readExtensible(c, fmt) : WaveFormat::read(c, fmt);
                if (!(version8 ? b->format.usable8() : b->format.usable()) || b->format.rate < 100 ||
                    b->format.rate > 100000)
                    return kErrBadFormat;
                if (version8) {
                    made = check8(c, desc, b->format);
                    if (made & 0x80000000u)
                        return made;
                }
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
            return made;
        }
        // DuplicateSoundBuffer(buffer, out): the same sound, its own playing.
        if (m == "DuplicateSoundBuffer") {
            auto from = s->com->shared<Buffer>(c.arg(1));
            if (!from || from->primary || !c.valid(c.arg(2), 4))
                return kErrInvalidParam;
            if (version8 && (from->flags & kCtrlEffects))
                return kErrInvalidCall;
            auto b = std::make_shared<Buffer>(s);
            b->version8 = version8;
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

    // What DirectSound 8 asks of a secondary buffer's DSBUFFERDESC besides:
    // an error, or what making it returns.
    static uint32_t check8(Cpu &c, uint32_t desc, const WaveFormat &format) {
        const uint32_t flags = c.read32(desc + 4);
        if (flags & kLocHardware)
            return kErrControlUnavailable;
        if ((flags & kCtrl3d) && (format.channels != 1 || (flags & kCtrlPan)))
            return kErrInvalidParam;
        if ((flags & kCtrlEffects) &&
            uint64_t(c.read32(desc + 8)) * 1000 < uint64_t(format.rate) * format.blockAlign() * kEffectsMinMs)
            return kErrBufferTooSmall;
        // The 3D algorithm (the older structure ends before it): a head's
        // response is asked for, and the speakers panned instead.
        if (c.read32(desc) < 36 || !c.valid(desc, 36))
            return kOk;
        const std::string algorithm = ComHost::guid(c, desc + 20);
        if (algorithm == kNoGuid)
            return kOk;
        if (!(flags & kCtrl3d))
            return kErrInvalidParam;
        return algorithm == kNoVirtualization ? kOk : kPannedInstead;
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
    void resample(std::optional<audio::Resampling> kind) override {
        std::lock_guard<std::mutex> lock(_s->mutex);
        _s->resampling = kind.value_or(audio::Resampling::kNearest);
    }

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
        audio::Binaural *ears = nullptr;
        if ((b->flags & kCtrl3d) && !b->primary) {
            const Ds3dResult placed = spatialize(listenerNow, b->place, rolloff);
            const bool muted = (b->flags & kMuteAtMaxDistance) && placed.beyond;
            left = muted ? 0 : gain * (headphones ? placed.both : placed.left);
            right = muted ? 0 : gain * (headphones ? placed.both : placed.right);
            if (headphones) {
                const bool fresh = !b->head || b->headRate != rate;
                if (fresh) {
                    b->head.emplace(rate);
                    b->headRate = rate;
                }
                b->head->place(placed.side);
                if (fresh) // its ears where it is from the first sample
                    b->head->reset();
                ears = &*b->head;
            }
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
        const WaveFormat &format = b->format;
        const int channels = format.channels;
        const uint32_t width = format.bits / 8;
        const Downmix down(format);
        auto sample = [&](uint32_t frame, int channel) {
            return format.sample(data + frame * block + uint32_t(channel) * width);
        };
        // A frame's two sides, through the downmix where it has more.
        auto sides = [&](uint32_t frame, double &l, double &r) {
            l = 0;
            r = 0;
            if (down.used) {
                for (int ch = 0; ch < channels; ++ch) {
                    const double v = sample(frame, ch);
                    l += v * down.left[size_t(ch)];
                    r += v * down.right[size_t(ch)];
                }
            } else {
                l = sample(frame, 0);
                r = channels > 1 ? sample(frame, 1) : l;
            }
        };
        // A looping buffer's neighbours go round; another's ends are held.
        auto neighbour = [&](uint32_t frame, int by) {
            const int64_t n = int64_t(frame) + by;
            if (b->looping)
                return uint32_t((n % int64_t(count) + int64_t(count)) % int64_t(count));
            return uint32_t(std::clamp<int64_t>(n, 0, int64_t(count) - 1));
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
            double l = 0;
            double r = 0;
            sides(f, l, r);
            if (resampling != audio::Resampling::kNearest) {
                const double t = b->outCursor - double(f);
                double nl[3];
                double nr[3];
                sides(neighbour(f, 1), nl[1], nr[1]);
                if (resampling == audio::Resampling::kCubic) {
                    sides(neighbour(f, -1), nl[0], nr[0]);
                    sides(neighbour(f, 2), nl[2], nr[2]);
                } else {
                    nl[0] = nl[2] = nr[0] = nr[2] = 0;
                }
                l = audio::interpolate(resampling, nl[0], l, nl[1], nl[2], t);
                r = audio::interpolate(resampling, nr[0], r, nr[1], nr[2], t);
            }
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
            if (ears)
                ears->run((l + r) / 2, l, r);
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
        if (s->version8 && !namesCard(c, c.arg(0))) {
            c.write32(c.arg(1), 0);
            return kErrNoDriver;
        }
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

void DirectSound::provideVersion8() {
    State *s = _s.get();
    Win32Process &process = s->process;
    for (ComInterface *f : {&s->directSound8, &s->buffer8})
        s->com->define(*f);
    s->version8 = true;
    // As the older buffer's.
    for (const char *m : {"SetVolume", "SetPan", "SetFrequency", "GetStatus", "GetCurrentPosition"})
        process.cpu().setWritesTracked(s->buffer8.name + "::" + m);
    // By name and by number: the SDK's DSOUND.lib imports each by number.
    const auto provide = [&process](const char *name, int number, int args, const std::function<uint32_t(Cpu &)> &fn) {
        process.provideStdcall("DSOUND.dll", name, args, fn);
        process.provideStdcall("DSOUND.dll", "#" + std::to_string(number), args, fn);
    };
    const auto make = [s](uint32_t out, const ComInterface &iface, bool version8, bool ready) {
        auto device = std::make_shared<Device>();
        device->s = s;
        device->version8 = version8;
        device->ready = ready;
        s->cpu.write32(out, s->com->pointer(device, iface));
        return kOk;
    };
    // DirectSoundCreate8(guid, out, outer): the one card, by any of its
    // GUIDs; DirectSoundCreate's are the same (DirectSound's constructor).
    provide("DirectSoundCreate8", 11, 3, [s, make](Cpu &c) {
        if (!c.valid(c.arg(1), 4))
            return kErrInvalidParam;
        if (!namesCard(c, c.arg(0))) {
            c.write32(c.arg(1), 0);
            return kErrNoDriver;
        }
        return make(c.arg(1), s->directSound8, true, true);
    });
    // GetDeviceID(from, to): the card for a default playback device, as
    // for its own; no capture device.
    provide("GetDeviceID", 9, 2, [](Cpu &c) {
        if (!c.valid(c.arg(0), 16) || !c.valid(c.arg(1), 16))
            return kErrInvalidParam;
        const std::string from = ComHost::guid(c, c.arg(0));
        if (from == kDefaultCapture || from == kDefaultVoiceCapture)
            return kErrNoDriver;
        if (!namesCard(c, c.arg(0)))
            return kErrInvalidParam;
        ComHost::writeGuid(c, c.arg(1), kCardGuid);
        return kOk;
    });
    // DirectSoundEnumerateA and W(callback(guid, description, module,
    // context), context): the primary driver, which has no GUID, then the
    // card by its own, as long as the callback answers TRUE.
    const uint32_t names = process.memory().alloc(128);
    const std::string_view name = "Primary Sound Driver";
    process.cpu().writeString(names, name, 32);
    for (uint32_t i = 0; i < 32; ++i)
        process.cpu().write16(names + 32 + 2 * i, i < name.size() ? uint16_t(name[i]) : 0);
    process.cpu().write32(names + 96, 0); // the module's, empty in either
    const uint32_t card = process.memory().alloc(112);
    ComHost::writeGuid(process.cpu(), card, kCardGuid);
    const std::string_view cardName = "Reluva Sound";
    process.cpu().writeString(card + 16, cardName, 32);
    for (uint32_t i = 0; i < 32; ++i)
        process.cpu().write16(card + 48 + 2 * i, i < cardName.size() ? uint16_t(cardName[i]) : 0);
    for (const bool wide : {false, true})
        provide(wide ? "DirectSoundEnumerateW" : "DirectSoundEnumerateA", wide ? 3 : 2, 2, [names, card, wide](Cpu &c) {
            if (!c.arg(0))
                return kErrInvalidParam;
            uint32_t keepGoing = 0;
            c.call(c.arg(0), {0, names + (wide ? 32 : 0), names + 96, c.arg(1)}, keepGoing);
            if (keepGoing)
                c.call(c.arg(0), {card, card + (wide ? 48 : 16), names + 96, c.arg(1)}, keepGoing);
            return kOk;
        });
    // Recording: no device to record with, so none is listed or made.
    provide("DirectSoundCaptureEnumerateA", 7, 2, [](Cpu &) { return kOk; });
    provide("DirectSoundCaptureEnumerateW", 8, 2, [](Cpu &) { return kOk; });
    const auto noCapture = [](int out) {
        return [out](Cpu &c) {
            if (c.valid(c.arg(out), 4))
                c.write32(c.arg(out), 0);
            return kErrNoDriver;
        };
    };
    provide("DirectSoundCaptureCreate", 6, 3, noCapture(1));
    provide("DirectSoundCaptureCreate8", 12, 3, noCapture(1));
    provide("DirectSoundFullDuplexCreate", 10, 10, noCapture(6));

    auto earlier = process.createComObject;
    process.createComObject = [s, make, earlier](const std::string &clsid, const std::string &iid, uint32_t out) {
        const bool version8 = clsid == kClsidDirectSound8;
        if (!version8 && clsid != kClsidDirectSound)
            return earlier ? earlier(clsid, iid, out) : kClassNotRegistered;
        if (!s->cpu.valid(out, 4))
            return kErrInvalidParam;
        if (version8 && iid == kIidDirectSound8)
            return make(out, s->directSound8, true, false);
        if (iid == kIidDirectSound)
            return make(out, s->directSound, version8, false);
        s->cpu.write32(out, 0);
        return kENoInterface;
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

void DirectSound::useHeadphones(bool on) {
    std::lock_guard<std::mutex> lock(_s->mutex);
    _s->headphones = on;
}

void DirectSound::offerHardware(uint32_t buffers) {
    std::lock_guard<std::mutex> lock(_s->mutex);
    _s->hardwareBuffers = buffers;
    _s->hardware3d = buffers;
}

void DirectSound::useCard(const SoundCard *card) {
    if (!card)
        return;
    {
        std::lock_guard<std::mutex> lock(_s->mutex);
        _s->hardwareBuffers = card->mixingBuffers;
        _s->hardware3d = card->buffers3d;
        _s->lowestRate = card->lowestRate;
        _s->highestRate = card->highestRate;
        _s->offersEax = card->eax;
    }
    if (card->a3d)
        offerA3d();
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
