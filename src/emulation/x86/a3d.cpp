// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Interface layouts and constants are Aureal's A3D 3.0 SDK documentation's
// (ia3dapi.h, freely distributed by Aureal). Every method a program
// calls was checked against its call sites: the slot it calls and the words
// it pushes (docs/engines/netimmerse/games/legoalphateam/systems/sound.md).

#include "emulation/x86/a3d.h"

#include "audio/mixer.h"
#include "emulation/x86/sound_lines.h"
#include "common/log.h"
#include "common/riff.h"
#include "emulation/x86/com.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace reluva::x86 {

namespace {

const char *const kClsidA3dApi = "{92fa2c24-253c-11d2-90fb-006008a1f441}";
const char *const kIidA3d = "{9ae07221-8ac4-11d3-b6aa-00600879f3ee}";  // the A3D object (version 4)
const char *const kIidGeom = "{4730c6c2-b797-11d3-a33d-00104b67d10e}"; // its geometry
// The listener's is the one NiA3dSound asks the A3D object for
// (NiA3dListener::Startup). The source's and the material's are never asked
// for (NewSource and NewMaterial hand them out); they follow on from it.
const char *const kIidListener = "{c398e563-d90b-11d1-90fb-006008a1f441}"; // its listener

// Play modes; GetStatus's bits.
constexpr uint32_t kLooped = 1;
constexpr uint32_t kStatusPlaying = 0x1;
constexpr uint32_t kStatusLooping = 0x4;
// Lock's flags.
constexpr uint32_t kFromWriteCursor = 0x1;
constexpr uint32_t kEntireBuffer = 0x2;

const std::vector<ComInterface::Method> kUnknown = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};
std::vector<ComInterface::Method> with(std::vector<ComInterface::Method> m) {
    m.insert(m.begin(), kUnknown.begin(), kUnknown.end());
    return m;
}

ComInterface makeA3d() {
    return {"IA3d4", kIidA3d,
            with({{"SetOutputMode", 3},
                  {"GetOutputMode", 3},
                  {"SetResourceManagerMode", 1},
                  {"GetResourceManagerMode", 1},
                  {"SetHFAbsorbFactor", 1},
                  {"GetHFAbsorbFactor", 1},
                  {"RegisterVersion", 1},
                  {"GetSoftwareCaps", 1},
                  {"GetHardwareCaps", 1},
                  {"Clear", 0},
                  {"Flush", 0},
                  {"Compat", 2},
                  {"Init", 3},
                  {"IsFeatureAvailable", 1},
                  {"NewSource", 2},
                  {"DuplicateSource", 2},
                  {"SetCooperativeLevel", 2},
                  {"GetCooperativeLevel", 1},
                  {"SetMaxReflectionDelayTime", 1},
                  {"GetMaxReflectionDelayTime", 1},
                  {"SetCoordinateSystem", 1},
                  {"GetCoordinateSystem", 1},
                  {"SetOutputGain", 1},
                  {"GetOutputGain", 1},
                  {"SetNumFallbackSources", 1},
                  {"GetNumFallbackSources", 1},
                  {"SetRMPriorityBias", 1},
                  {"GetRMPriorityBias", 1},
                  {"DisableViewer", 0},
                  {"SetUnitsPerMeter", 1},
                  {"GetUnitsPerMeter", 1},
                  {"SetDopplerScale", 1},
                  {"GetDopplerScale", 1},
                  {"SetDistanceModelScale", 1},
                  {"GetDistanceModelScale", 1},
                  {"SetEq", 1},
                  {"GetEq", 1},
                  {"Shutdown", 0},
                  {"RegisterApp", 1}}),
            0};
}

ComInterface makeListener() {
    return {"IA3dListener", kIidListener,
            with({{"SetPosition3f", 3},
                  {"GetPosition3f", 3},
                  {"SetPosition3fv", 1},
                  {"GetPosition3fv", 1},
                  {"SetOrientationAngles3f", 3},
                  {"GetOrientationAngles3f", 3},
                  {"SetOrientationAngles3fv", 1},
                  {"GetOrientationAngles3fv", 1},
                  {"SetOrientation6f", 6},
                  {"GetOrientation6f", 6},
                  {"SetOrientation6fv", 1},
                  {"GetOrientation6fv", 1},
                  {"SetVelocity3f", 3},
                  {"GetVelocity3f", 3},
                  {"SetVelocity3fv", 1},
                  {"GetVelocity3fv", 1}}),
            0};
}

// Geometry (occlusions and reflections), drawn in an OpenGL-like way. It's
// heard as nothing: no record is kept of the program's surfaces and
// materials.
ComInterface makeGeom() {
    return {"IA3dGeom", kIidGeom,
            with({{"Enable", 1},
                  {"Disable", 1},
                  {"IsEnabled", 1},
                  {"SetOcclusionMode", 1},
                  {"GetOcclusionMode", 1},
                  {"SetReflectionMode", 1},
                  {"GetReflectionMode", 1},
                  {"SetReflectionGainScale", 1},
                  {"GetReflectionGainScale", 1},
                  {"SetReflectionDelayScale", 1},
                  {"GetReflectionDelayScale", 1},
                  {"PushMatrix", 0},
                  {"PopMatrix", 0},
                  {"LoadIdentity", 0},
                  {"LoadMatrix", 1},
                  {"GetMatrix", 1},
                  {"MultMatrix", 1},
                  {"Translate3f", 3},
                  {"Translate3fv", 1},
                  {"Rotate3f", 4},
                  {"Rotate3fv", 2},
                  {"Scale3f", 3},
                  {"Scale3fv", 1},
                  {"Begin", 1},
                  {"End", 0},
                  {"Vertex3f", 3},
                  {"Vertex3fv", 1},
                  {"Normal3f", 3},
                  {"Normal3fv", 1},
                  {"Tag", 1},
                  {"SetOpeningFactorf", 1},
                  {"SetOpeningFactorfv", 1},
                  {"NewMaterial", 1},
                  {"BindMaterial", 1},
                  {"NewList", 1},
                  {"NewEnvironment", 1},
                  {"BindListener", 0},
                  {"BindSource", 1},
                  {"BindEnvironment", 1},
                  {"Method42", 1},
                  {"Method43", 1},
                  {"Method44", 1},
                  {"Method45", 1},
                  {"Method46", 1},
                  {"Method47", 1},
                  {"Method48", 1},
                  {"Method49", 1}}),
            0};
}

ComInterface makeMaterial() {
    return {"IA3dMaterial", "{c398e565-d90b-11d1-90fb-006008a1f441}",
            with({{"Load", 1},
                  {"Save", 1},
                  {"UnSerialize", 2},
                  {"Serialize", 2},
                  {"Duplicate", 1},
                  {"SetNameID", 1},
                  {"GetNameID", 1},
                  {"SelectPreset", 1},
                  {"GetClosestPreset", 1},
                  {"SetReflectance", 2},
                  {"GetReflectance", 2},
                  {"SetTransmittance", 2},
                  {"GetTransmittance", 2}}),
            0};
}

ComInterface makeSource() {
    return {"IA3dSource", "{c398e564-d90b-11d1-90fb-006008a1f441}",
            with({{"LoadWaveFile", 1},
                  {"LoadWaveData", 2},
                  {"AllocateWaveData", 1},
                  {"FreeWaveData", 0},
                  {"SetWaveFormat", 1},
                  {"GetWaveFormat", 1},
                  {"GetWaveSize", 0},
                  {"GetType", 1},
                  {"Lock", 7},
                  {"Unlock", 4},
                  {"Play", 1},
                  {"Stop", 0},
                  {"Rewind", 0},
                  {"SetWaveTime", 1},
                  {"GetWaveTime", 1},
                  {"SetWavePosition", 1},
                  {"GetWavePosition", 1},
                  {"SetPosition3f", 3},
                  {"GetPosition3f", 3},
                  {"SetPosition3fv", 1},
                  {"GetPosition3fv", 1},
                  {"SetOrientationAngles3f", 3},
                  {"GetOrientationAngles3f", 3},
                  {"SetOrientationAngles3fv", 1},
                  {"GetOrientationAngles3fv", 1},
                  {"SetOrientation6f", 6},
                  {"GetOrientation6f", 6},
                  {"SetOrientation6fv", 1},
                  {"GetOrientation6fv", 1},
                  {"SetVelocity3f", 3},
                  {"GetVelocity3f", 3},
                  {"SetVelocity3fv", 1},
                  {"GetVelocity3fv", 1},
                  {"SetCone", 3},
                  {"GetCone", 3},
                  {"SetMinMaxDistance", 3},
                  {"GetMinMaxDistance", 3},
                  {"SetGain", 1},
                  {"GetGain", 1},
                  {"SetPitch", 1},
                  {"GetPitch", 1},
                  {"SetDopplerScale", 1},
                  {"GetDopplerScale", 1},
                  {"SetDistanceModelScale", 1},
                  {"GetDistanceModelScale", 1},
                  {"SetEq", 1},
                  {"GetEq", 1},
                  {"SetPriority", 1},
                  {"GetPriority", 1},
                  {"SetRenderMode", 1},
                  {"GetRenderMode", 1},
                  {"GetAudibility", 1},
                  {"GetOcclusionFactor", 1},
                  {"GetStatus", 1},
                  {"SetPanValues", 2},
                  {"GetPanValues", 2},
                  {"SetWaveEvent", 2},
                  {"ClearWaveEvents", 0},
                  {"SetTransformMode", 1},
                  {"GetTransformMode", 1},
                  {"SetReflectionDelayScale", 1},
                  {"GetReflectionDelayScale", 1},
                  {"SetReflectionGainScale", 1},
                  {"GetReflectionGainScale", 1}}),
            0};
}

float asFloat(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

/** Where something is, how it moves and which way it faces, by methods the listener and the sources share. */
struct Placement {
    std::array<float, 3> position{};
    std::array<float, 3> velocity{};
    std::array<float, 3> front{0, 0, -1};
    std::array<float, 3> top{0, 1, 0};

    // Whether the method `m` was one of these, which it then did.
    bool call(std::string_view m, Cpu &c, bool leftHanded) {
        const bool sets = m.substr(0, 3) == "Set";
        const bool byAddress = m.back() == 'v';
        const std::string_view what = m.substr(3, m.find_first_of("36") - 3);
        const bool isAngles = what == "OrientationAngles";
        if (what != "Position" && what != "Velocity" && what != "Orientation" && !isAngles)
            return false;
        std::array<float, 6> v{};
        const int count = what == "Orientation" ? 6 : 3;
        const uint32_t at = c.arg(1);
        if (sets) {
            for (int i = 0; i < count; ++i)
                v[size_t(i)] = asFloat(byAddress ? c.read32(at + 4 * uint32_t(i)) : c.arg(1 + i));
            if (byAddress && !c.valid(at, 4 * uint32_t(count)))
                return true;
            if (isAngles)
                turn(v, leftHanded);
            else if (count == 6)
                std::copy(v.begin(), v.begin() + 3, front.begin()), std::copy(v.begin() + 3, v.end(), top.begin());
            else
                std::copy(v.begin(), v.begin() + 3, (what == "Position" ? position : velocity).begin());
            return true;
        }
        if (isAngles) {
            const std::array<float, 3> turned = angles(leftHanded);
            std::copy(turned.begin(), turned.end(), v.begin());
        } else {
            const std::array<float, 3> &first = count == 6 ? front : what == "Position" ? position : velocity;
            std::copy(first.begin(), first.end(), v.begin());
            std::copy(top.begin(), top.end(), v.begin() + 3);
        }
        for (int i = 0; i < count; ++i)
            c.write32(byAddress ? at + 4 * uint32_t(i) : c.arg(1 + i), bits(v[size_t(i)]));
        return true;
    }

private:
    static constexpr double kDegree = 3.14159265358979323846 / 180;

    // Heading about y, then pitch about x, then roll about z, in degrees.
    void turn(const std::array<float, 6> &by, bool leftHanded) {
        const double h = double(by[0]) * kDegree;
        const double p = double(by[1]) * kDegree;
        const double r = double(by[2]) * kDegree;
        const double ahead = leftHanded ? 1 : -1; // along z
        front = {float(ahead * std::cos(p) * std::sin(h)), float(-ahead * std::sin(p)),
                 float(ahead * std::cos(p) * std::cos(h))};
        top = {float(std::cos(r) * std::sin(p) * std::sin(h) - std::sin(r) * std::cos(h)),
               float(std::cos(r) * std::cos(p)),
               float(std::cos(r) * std::sin(p) * std::cos(h) + std::sin(r) * std::sin(h))};
    }
    std::array<float, 3> angles(bool leftHanded) const {
        const double ahead = leftHanded ? 1 : -1;
        const double x = ahead * double(front[0]);
        const double y = ahead * double(front[1]);
        const double z = ahead * double(front[2]);
        const double rightY = double(top[2]) * x - double(top[0]) * z;
        return {float(std::atan2(x, z) / kDegree), float(std::asin(std::clamp(-y, -1.0, 1.0)) / kDegree),
                float(std::atan2(rightY, double(top[1])) / kDegree)};
    }
};

} // namespace

struct A3d::State {
    Win32Process &process;
    Cpu &cpu;
    ComHost com;
    ComInterface a3d = makeA3d();
    ComInterface listener = makeListener();
    ComInterface geom = makeGeom();
    ComInterface material = makeMaterial();
    ComInterface source = makeSource();
    audio::Mixer *mixer = nullptr;
    Placement listenerAt;
    float outputGain = 1;
    float unitsPerMeter = 1;
    float distanceModelScale = 1;
    float dopplerScale = 1;
    bool leftHanded = false; // SetCoordinateSystem: A3D_RIGHT_HANDED_CS 0, A3D_LEFT_HANDED_CS 1
    size_t made = 0;
    std::vector<std::weak_ptr<ComObject>> sources;
    std::shared_ptr<SoundLines> lines;
    State(Win32Process &p, std::shared_ptr<SoundLines> l) : process(p), cpu(p.cpu()), com(p), lines(std::move(l)) {}
    // Every source's volume and pan set again.
    void heard() const;
    uint32_t now() const { return process.milliseconds ? process.milliseconds() : 0; }
    void update();
};

namespace {

// A sound source: its wave data in the process's memory, and its playing.
class Source : public ComObject {
public:
    A3d::State *s = nullptr;
    uint32_t type = 0;
    // WAVEFORMATEX.
    uint16_t formatTag = 1;
    uint16_t channels = 1;
    uint16_t blockAlign = 2;
    uint16_t bitsPerSample = 16;
    uint32_t rate = 22050;
    uint32_t bytesPerSecond = 44100;
    // in the process's memory
    uint32_t data = 0;
    uint32_t size = 0;
    bool playing = false;
    bool looped = false;
    bool formatSet = false; // SetWaveFormat called, or the format copied (DuplicateSource)
    // where it was when last started, or stopped
    uint32_t startMs = 0;
    uint32_t startPos = 0;
    double movedBefore = 0; // bytes played from startPos by startMs, at pitches it had before
    uint32_t stoppedPos = 0;
    uint32_t fed = 0; // how far it's been handed to the mixer
    float gain = 1;
    float pitch = 1;
    double step = 1;  // frames passed for each at the wave's own rate: its pitch and its Doppler shift
    double taken = 0; // how far into what's handed over next its next frame is
    std::array<int16_t, 2> last{};
    Placement placed;
    float dopplerScale = 1;
    // Its cone: full gain up to the inner angle from its front, coneGain
    // past the outer, in degrees; none when the outer is 0.
    float coneInner = 0;
    float coneOuter = 0;
    float coneGain = 1;
    float minDistance = 1;
    float maxDistance = 1e9f;
    float priority = 0.5f;
    bool muteBeyondMax = false; // past its maximum distance: silent, or kept at the level there
    float distanceScale = 1;    // how fast it fades with distance: 1 as in the world, 2 twice as fast
    std::vector<std::pair<uint32_t, uint32_t>> events; // wave events: offset, event handle
    std::shared_ptr<audio::SoundStream> stream;
    audio::SoundHandle sound = audio::kNoSound;

    ~Source() override {
        silence();
        if (data)
            s->process.memory().free(data);
    }

    const ComInterface *query(const std::string &iid) override { return iid == s->source.iid ? &s->source : nullptr; }

    // A WAVE file's format and data.
    uint32_t loadFile(const std::string &path) {
        std::vector<uint8_t> bytes;
        const uint32_t handle = s->process.openFile(path, "rb");
        if (!handle)
            return kEFail;
        uint8_t buffer[65536];
        for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, s->process.file(handle)->file)) > 0;)
            bytes.insert(bytes.end(), buffer, buffer + n);
        s->process.closeFile(handle);
        RiffChunk riff;
        if (readRiff(bytes, riff))
            return kEFail;
        const RiffChunk *format = riff.find("fmt ");
        const RiffChunk *wave = riff.find("data");
        if (riff.type != "WAVE" || !format || format->size < 16 || !wave || format->u16(0) != 1) {
            log::warning("A3D: %s isn't a WAVE file of PCM", path.c_str());
            return kEFail;
        }
        const uint32_t to = wave->size ? s->process.memory().alloc(uint32_t(wave->size)) : 0;
        if (!to)
            return kEOutOfMemory;
        stop();
        if (data)
            s->process.memory().free(data);
        data = to;
        size = uint32_t(wave->size);
        std::memcpy(s->cpu.memory().data() + data, wave->data, size);
        formatSet = true;
        formatTag = 1;
        channels = std::max<uint16_t>(format->u16(2), 1);
        rate = format->u32(4);
        blockAlign = std::max<uint16_t>(format->u16(12), 1);
        bitsPerSample = format->u16(14);
        bytesPerSecond = rate * blockAlign;
        stoppedPos = fed = 0;
        return kSOk;
    }

    // How far it's played since startPos, in bytes, as of the process's clock.
    double movedNow() const {
        return movedBefore + double(s->now() - startMs) / 1000.0 * double(bytesPerSecond) * step;
    }
    // The play position (bytes, a whole block), as of the process's clock.
    uint32_t cursor() {
        if (!playing || !size)
            return stoppedPos;
        uint64_t moved = uint64_t(movedNow());
        moved -= moved % std::max<uint32_t>(blockAlign, 1);
        const uint64_t at = uint64_t(startPos) + moved;
        if (looped)
            return uint32_t(at % size);
        if (at >= size) { // played to its end
            feedTo(size);
            playing = false;
            stoppedPos = 0;
            if (stream)
                stream->end();
            stream.reset();
            sound = audio::kNoSound;
            return 0;
        }
        return uint32_t(at);
    }
    // Moves the play position along: what it passes goes to the mixer, and
    // its wave events are passed.
    void advance() {
        if (!playing)
            return;
        const uint32_t to = cursor();
        if (playing)
            feedTo(to);
    }
    // Hands the mixer what's between `fed` and `to` (wrapping round).
    void feedTo(uint32_t to) {
        if (to == fed)
            return;
        auto span = [&](uint32_t from, uint32_t end) {
            for (const auto &[offset, event] : events)
                if (offset >= from && (offset < end || (end == size && offset >= size)))
                    s->process.setEvent(event); // one at or past the end is passed at the end
            if (stream && end > from)
                push(from, end);
        };
        if (to > fed) {
            span(fed, to);
        } else {
            span(fed, size);
            span(0, to);
        }
        fed = to;
    }
    void push(uint32_t from, uint32_t end) {
        if (formatTag != 1 || !s->cpu.valid(data + from, end - from))
            return;
        const uint8_t *p = s->cpu.memory().data() + data + from;
        std::vector<int16_t> out;
        if (bitsPerSample == 8) {
            out.resize(end - from);
            for (size_t i = 0; i < out.size(); ++i)
                out[i] = int16_t((int(p[i]) - 128) << 8);
        } else {
            out.resize((end - from) / 2);
            std::memcpy(out.data(), p, out.size() * 2);
        }
        out.resize(out.size() - out.size() % channels);
        if (step != 1)
            out = shifted(out);
        else
            taken = 0;
        stream->push(out.data(), out.size());
    }
    // Frames as many times fewer as `step` says, between which it goes in a
    // straight line, carrying on from those handed over before.
    std::vector<int16_t> shifted(const std::vector<int16_t> &in) {
        const size_t frames = in.size() / channels;
        std::vector<int16_t> out;
        if (!frames || step <= 0)
            return out;
        for (; taken < double(frames); taken += step) {
            const auto at = size_t(taken);
            const double part = taken - double(at);
            for (size_t i = 0; i < channels; ++i) {
                const double from = at ? in[(at - 1) * channels + i] : last[i];
                out.push_back(int16_t(from + (in[at * channels + i] - from) * part));
            }
        }
        taken -= double(frames);
        std::copy(in.end() - channels, in.end(), last.begin());
        return out;
    }
    void start(bool loop) {
        silence();
        looped = loop;
        startPos = stoppedPos;
        fed = startPos;
        startMs = s->now();
        movedBefore = 0;
        taken = 0;
        last = {};
        step = pitchHeard();
        playing = size > 0;
        if (playing && s->mixer && formatTag == 1 && (bitsPerSample == 8 || bitsPerSample == 16) && channels >= 1 &&
            channels <= 2) {
            stream = std::make_shared<audio::SoundStream>(int(rate), int(channels));
            sound = s->mixer->playStream(stream, audio::SoundType::kEffects, volume(), pan(), 200);
        }
    }
    void stop() {
        stoppedPos = cursor();
        playing = false;
        silence();
    }
    void silence() {
        if (sound != audio::kNoSound && s->mixer)
            s->mixer->stop(sound);
        sound = audio::kNoSound;
        stream.reset();
    }
    // The vector to the listener, and how long it is.
    std::pair<std::array<double, 3>, double> toListener() const {
        std::array<double, 3> to{};
        for (size_t i = 0; i < 3; ++i)
            to[i] = double(s->listenerAt.position[i] - placed.position[i]);
        return {to, std::sqrt(dot(to, to))};
    }
    template<class A, class B>
    static double dot(const A &a, const B &b) {
        return double(a[0]) * double(b[0]) + double(a[1]) * double(b[1]) + double(a[2]) * double(b[2]);
    }
    // Its pitch and its Doppler shift together, as a factor on its rate.
    double pitchHeard() const {
        constexpr double kSoundSpeed = 340; // in air, in metres a second, as A3D has it
        constexpr double kMostShift = 4;
        constexpr double kMostPitch = 20;
        double shift = 1;
        const double scale = double(dopplerScale) * double(s->dopplerScale);
        const auto [to, distance] = toListener();
        if (!(type & 0x1) && scale > 0 && distance > 0) {
            const double sound = kSoundSpeed * double(s->unitsPerMeter) / scale;
            const double coming = dot(placed.velocity, to) / distance;
            const double going = dot(s->listenerAt.velocity, to) / distance;
            // One that outruns its sound has no pitch of its own.
            shift = coming < sound ? std::clamp((sound - going) / (sound - coming), 1 / kMostShift, kMostShift)
                                   : kMostShift;
        }
        const double heard = double(pitch) * shift;
        return std::isfinite(heard) ? std::clamp(heard, 0.0, kMostPitch) : 1;
    }
    // Passes on a change of pitch from where it's playing now.
    void retune() {
        const double next = pitchHeard();
        if (next == step)
            return;
        advance();
        if (playing) {
            movedBefore = movedNow();
            startMs = s->now();
        }
        step = next;
    }
    // The part of its gain that goes the listener's way.
    double cone() const {
        const auto [to, distance] = toListener();
        const double length = std::sqrt(dot(placed.front, placed.front));
        if (coneOuter <= 0 || coneGain == 1 || distance <= 0 || length <= 0)
            return 1;
        constexpr double kDegrees = 180 / 3.14159265358979323846;
        const double angle = std::acos(std::clamp(dot(placed.front, to) / (distance * length), -1.0, 1.0)) * kDegrees;
        if (angle <= double(coneInner))
            return 1;
        if (angle >= double(coneOuter))
            return double(coneGain);
        return 1 + (double(coneGain) - 1) * (angle - double(coneInner)) / double(coneOuter - coneInner);
    }
    // The gain heard, 0..256: the source's own, its cone's, the output's,
    // and its distance from the listener. Beyond its minimum distance it fades as
    // min / (min + scale * (distance - min)), the distance going no further
    // than its maximum, the scale being its own and the A3D object's
    // distance model scales (1: inverse distance).
    int volume() const {
        double g = double(gain) * double(s->outputGain);
        if (!(type & 0x1)) { // 3D unless A3DSOURCE_INITIAL_RENDERMODE_NATIVE (bit 0)
            double d = toListener().second;
            if (muteBeyondMax && d > maxDistance)
                return 0;
            d = std::min<double>(d, std::max<double>(maxDistance, minDistance));
            const double scale = std::max(0.0, double(distanceScale) * double(s->distanceModelScale));
            if (d > minDistance && minDistance > 0)
                g *= double(minDistance) / (double(minDistance) + scale * (d - double(minDistance)));
            g *= cone();
        }
        const auto [left, right] = s->lines->gains(SoundLines::kWave);
        return int(std::clamp(g, 0.0, 1.0) * std::max(left, right) * audio::kMaxVolume);
    }
    // Left -127 .. right 127, from where it is across the listener.
    int pan() const {
        if (type & 0x1)
            return 0;
        const std::array<float, 3> &f = s->listenerAt.front;
        const std::array<float, 3> &u = s->listenerAt.top;
        // Front x top points right in a right-handed system, left in a
        // left-handed one.
        const float side = s->leftHanded ? -1.0f : 1.0f;
        const float right[3] = {side * (f[1] * u[2] - f[2] * u[1]), side * (f[2] * u[0] - f[0] * u[2]),
                                side * (f[0] * u[1] - f[1] * u[0])};
        const auto [to, distance] = toListener();
        if (distance <= 0)
            return 0;
        return int(std::clamp(-dot(to, right) / distance, -1.0, 1.0) * audio::kMaxPan * 0.8);
    }
    // Has it heard as it now is.
    void heard() {
        retune();
        if (sound != audio::kNoSound && s->mixer) {
            s->mixer->setVolume(sound, volume());
            s->mixer->setPan(sound, pan());
        }
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        s->update();
        auto out = [&](int arg, uint32_t v) {
            if (c.valid(c.arg(arg), 4))
                c.write32(c.arg(arg), v);
        };
        auto outF = [&](int arg, float v) { out(arg, bits(v)); };
        if (m == "AllocateWaveData") { // (bytes)
            if (data)
                s->process.memory().free(data);
            size = c.arg(1);
            data = size ? s->process.memory().alloc(size) : 0;
            if (data)
                std::memset(c.memory().data() + data, bitsPerSample == 8 ? 0x80 : 0, size);
            playing = false;
            stoppedPos = fed = 0;
            return data || !size ? kSOk : kEOutOfMemory;
        }
        if (m == "FreeWaveData") {
            stop();
            if (data)
                s->process.memory().free(data);
            data = size = 0;
            return kSOk;
        }
        if (m == "LoadWaveFile") // (file)
            return loadFile(c.string(c.arg(1)));
        if (m == "LoadWaveData") { // (data, bytes): a copy of it
            const uint32_t from = c.arg(1);
            const uint32_t bytes = c.arg(2);
            if (data)
                s->process.memory().free(data);
            size = bytes;
            data = size ? s->process.memory().alloc(size) : 0;
            if (data && c.valid(from, size))
                std::memcpy(c.memory().data() + data, c.memory().data() + from, size);
            stoppedPos = fed = 0;
            return kSOk;
        }
        if (m == "SetWaveFormat" || m == "GetWaveFormat") { // WAVEFORMATEX*
            const uint32_t p = c.arg(1);
            if (!c.valid(p, 16))
                return kEInvalidArg;
            if (m == "GetWaveFormat") {
                // A source with no wave yet has no format: NiA3dSound asks
                // this to tell whether a source still needs its file loaded.
                if (!formatSet && !size)
                    return kEFail;
                c.write16(p, formatTag);
                c.write16(p + 2, channels);
                c.write32(p + 4, rate);
                c.write32(p + 8, bytesPerSecond);
                c.write16(p + 12, blockAlign);
                c.write16(p + 14, bitsPerSample);
                return kSOk;
            }
            formatSet = true;
            formatTag = c.read16(p);
            channels = std::max<uint16_t>(c.read16(p + 2), 1);
            rate = c.read32(p + 4);
            bytesPerSecond = c.read32(p + 8);
            blockAlign = std::max<uint16_t>(c.read16(p + 12), 1);
            bitsPerSample = c.read16(p + 14);
            if (!bytesPerSecond)
                bytesPerSecond = rate * blockAlign;
            return kSOk;
        }
        if (m == "GetWaveSize")
            return size;
        if (m == "GetType") {
            out(1, type);
            return kSOk;
        }
        // Lock(offset, bytes, &p1, &n1, &p2, &n2, flags): the part asked
        // for, in two pieces when it wraps round the end.
        if (m == "Lock") {
            uint32_t offset = c.arg(1);
            uint32_t bytes = c.arg(2);
            const uint32_t flags = c.arg(7);
            if (flags & kFromWriteCursor)
                offset = cursor();
            if (flags & kEntireBuffer)
                bytes = size;
            if (!size || offset >= size || bytes > size)
                return kEInvalidArg;
            const uint32_t first = std::min(bytes, size - offset);
            out(3, data + offset);
            out(4, first);
            out(5, first < bytes ? data : 0);
            out(6, bytes - first);
            return kSOk;
        }
        if (m == "Unlock")
            return kSOk;
        if (m == "Play") { // (mode): A3D_SINGLE 0, A3D_LOOPED 1
            if (playing)
                stop();
            start(c.arg(1) == kLooped);
            return kSOk;
        }
        if (m == "Stop") {
            stop();
            return kSOk;
        }
        if (m == "Rewind") {
            const bool was = playing;
            stop();
            stoppedPos = 0;
            if (was)
                start(looped);
            return kSOk;
        }
        if (m == "SetWavePosition" || m == "SetWaveTime") {
            uint32_t at =
                m == "SetWavePosition" ? c.arg(1) : uint32_t(double(asFloat(c.arg(1))) * double(bytesPerSecond));
            at -= at % blockAlign;
            at = size ? std::min(at, size - 1 - (size - 1) % blockAlign) : 0;
            const bool was = playing;
            stop();
            stoppedPos = at;
            if (was)
                start(looped);
            return kSOk;
        }
        if (m == "GetWavePosition") {
            out(1, cursor());
            return kSOk;
        }
        if (m == "GetWaveTime") {
            outF(1, bytesPerSecond ? float(double(cursor()) / double(bytesPerSecond)) : 0.0f);
            return kSOk;
        }
        if (m == "GetStatus") {
            const uint32_t at = cursor();
            (void)at;
            out(1, playing ? kStatusPlaying | (looped ? kStatusLooping : 0) : 0);
            return kSOk;
        }
        if (m == "SetWaveEvent") { // (offset, event): set as play passes it
            events.push_back({c.arg(1), c.arg(2)});
            s->process.trackEvent(c.arg(2));
            return kSOk;
        }
        if (m == "ClearWaveEvents") {
            events.clear();
            return kSOk;
        }
        if (placed.call(m, c, s->leftHanded)) {
            if (m.substr(0, 3) == "Set")
                heard();
            return kSOk;
        }
        if (m == "SetCone") {
            coneInner = asFloat(c.arg(1));
            coneOuter = asFloat(c.arg(2));
            coneGain = asFloat(c.arg(3));
            heard();
            return kSOk;
        }
        if (m == "GetCone") {
            outF(1, coneInner);
            outF(2, coneOuter);
            outF(3, coneGain);
            return kSOk;
        }
        if (m == "SetDopplerScale") {
            dopplerScale = std::max(0.0f, asFloat(c.arg(1)));
            heard();
            return kSOk;
        }
        if (m == "GetDopplerScale") {
            outF(1, dopplerScale);
            return kSOk;
        }
        if (m == "SetGain" || m == "SetPitch" || m == "SetPriority" || m == "SetDistanceModelScale") {
            const float v = asFloat(c.arg(1));
            (m == "SetGain" ? gain : m == "SetPitch" ? pitch : m == "SetPriority" ? priority : distanceScale) = v;
            heard();
            return kSOk;
        }
        if (m == "GetDistanceModelScale") {
            outF(1, distanceScale);
            return kSOk;
        }
        if (m == "GetGain" || m == "GetPitch" || m == "GetPriority") {
            outF(1, m == "GetGain" ? gain : m == "GetPitch" ? pitch : priority);
            return kSOk;
        }
        if (m == "SetMinMaxDistance") { // (min, max, mode): A3D_AUDIBLE 0, A3D_MUTE 1
            minDistance = asFloat(c.arg(1));
            maxDistance = asFloat(c.arg(2));
            muteBeyondMax = c.arg(3) == 1;
            heard();
            return kSOk;
        }
        if (m == "GetMinMaxDistance") {
            outF(1, minDistance);
            outF(2, maxDistance);
            out(3, muteBeyondMax ? 1 : 0);
            return kSOk;
        }
        if (m == "SetRenderMode") {
            type = (type & ~0x1u) | (c.arg(1) & 0x1);
            heard();
            return kSOk;
        }
        if (m == "GetRenderMode") {
            out(1, type & 0x1);
            return kSOk;
        }
        if (m == "GetAudibility") {
            outF(1, playing ? float(volume()) / audio::kMaxVolume : 0.0f);
            return kSOk;
        }
        if (m == "GetOcclusionFactor") {
            outF(1, 0.0f);
            return kSOk;
        }
        // The rest is kept as nothing: EQ, reflections. A Get gives zeros.
        if (m.substr(0, 3) == "Set")
            return kSOk;
        if (m.substr(0, 3) == "Get") {
            for (int i = 1; i <= iface.methods[size_t(index)].args; ++i)
                out(i, 0);
            return kSOk;
        }
        return std::nullopt;
    }
};

// A geometry material: nothing heard of it.
class Material : public ComObject {
public:
    A3d::State *s = nullptr;
    const ComInterface *query(const std::string &iid) override {
        return iid == s->material.iid ? &s->material : nullptr;
    }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        if (m.substr(0, 3) == "Get") {
            for (int i = 1; i <= iface.methods[size_t(index)].args; ++i)
                if (c.valid(c.arg(i), 4))
                    c.write32(c.arg(i), 0);
            return kSOk;
        }
        if (m.substr(0, 3) == "Set" || m == "SelectPreset")
            return kSOk;
        if (m == "Duplicate") { // (out)
            auto copy = std::make_shared<Material>();
            copy->s = s;
            if (!c.valid(c.arg(1), 4))
                return kEInvalidArg;
            c.write32(c.arg(1), s->com.pointer(copy, s->material));
            return kSOk;
        }
        // No documentation found gives what a material is as a file or as
        // bytes, so none is read or written.
        if (m == "Load" || m == "Save" || m == "Serialize" || m == "UnSerialize")
            return kEFail;
        return std::nullopt;
    }
};

// The A3D object: also its listener and its geometry.
class Api : public ComObject {
public:
    A3d::State *s = nullptr;
    const ComInterface *query(const std::string &iid) override {
        for (ComInterface *f : {&s->a3d, &s->listener, &s->geom})
            if (iid == f->iid)
                return f;
        return nullptr;
    }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        s->update();
        auto out = [&](int arg, uint32_t v) {
            if (c.valid(c.arg(arg), 4))
                c.write32(c.arg(arg), v);
        };
        if (m == "SetCoordinateSystem") {
            s->leftHanded = c.arg(1) == 1;
            return kSOk;
        }
        if (&iface == &s->listener) {
            if (s->listenerAt.call(m, c, s->leftHanded))
                return kSOk;
            if (m.substr(0, 3) == "Set")
                return kSOk;
            if (m.substr(0, 3) == "Get") {
                for (int i = 1; i <= iface.methods[size_t(index)].args; ++i)
                    out(i, 0);
                return kSOk;
            }
            return std::nullopt;
        }
        if (&iface == &s->geom) {
            if (m == "NewMaterial") { // (out)
                auto material = std::make_shared<Material>();
                material->s = s;
                out(1, s->com.pointer(material, s->material));
                return kSOk;
            }
            if (m == "IsEnabled")
                return 0u; // FALSE
            if (m.substr(0, 3) == "Get") {
                for (int i = 1; i <= iface.methods[size_t(index)].args; ++i)
                    out(i, 0);
                return kSOk;
            }
            // Drawing, binding, enabling: nothing heard.
            return kSOk;
        }
        // IA3d4.
        if (m == "Init" || m == "SetCooperativeLevel" || m == "SetCoordinateSystem" || m == "Clear" ||
            m == "RegisterVersion" || m == "RegisterApp" || m == "SetOutputMode" || m == "SetResourceManagerMode" ||
            m == "Compat" || m == "Shutdown" || m == "DisableViewer")
            return kSOk;
        if (m == "Flush") {
            // What moved is heard from here.
            s->heard();
            return kSOk;
        }
        if (m == "IsFeatureAvailable")
            return 0u; // FALSE: no reflections, occlusions or other features
        // NewSource(type, out); DuplicateSource(source, out)
        if (m == "NewSource" || m == "DuplicateSource") {
            auto source = std::make_shared<Source>();
            source->s = s;
            if (m == "NewSource") {
                source->type = c.arg(1);
            } else if (auto from = s->com.shared<Source>(c.arg(1))) {
                source->type = from->type;
                source->formatTag = from->formatTag, source->channels = from->channels;
                source->rate = from->rate, source->bytesPerSecond = from->bytesPerSecond;
                source->blockAlign = from->blockAlign, source->bitsPerSample = from->bitsPerSample;
                source->size = from->size;
                source->formatSet = from->formatSet;
                source->data = from->size ? s->process.memory().alloc(from->size) : 0;
                if (source->data)
                    std::memcpy(c.memory().data() + source->data, c.memory().data() + from->data, from->size);
                source->gain = from->gain, source->pitch = from->pitch;
                source->placed = from->placed;
                source->minDistance = from->minDistance, source->maxDistance = from->maxDistance;
                source->muteBeyondMax = from->muteBeyondMax, source->distanceScale = from->distanceScale;
                source->dopplerScale = from->dopplerScale;
                source->coneInner = from->coneInner, source->coneOuter = from->coneOuter;
                source->coneGain = from->coneGain;
            }
            s->sources.push_back(source);
            ++s->made;
            out(2, s->com.pointer(source, s->source));
            return kSOk;
        }
        float *value = m == "SetOutputGain" || m == "GetOutputGain"                   ? &s->outputGain
                       : m == "SetUnitsPerMeter" || m == "GetUnitsPerMeter"           ? &s->unitsPerMeter
                       : m == "SetDopplerScale" || m == "GetDopplerScale"             ? &s->dopplerScale
                       : m == "SetDistanceModelScale" || m == "GetDistanceModelScale" ? &s->distanceModelScale
                                                                                      : nullptr;
        if (value && m.substr(0, 3) == "Set") {
            *value = asFloat(c.arg(1));
            return kSOk;
        }
        if (value) {
            out(1, bits(*value));
            return kSOk;
        }
        if (m.substr(0, 3) == "Set")
            return kSOk;
        if (m.substr(0, 3) == "Get") {
            for (int i = 1; i <= iface.methods[size_t(index)].args; ++i)
                out(i, 0);
            return kSOk;
        }
        return std::nullopt;
    }
};

} // namespace

// Every source brought up to date with the clock (on each call into A3D).
void A3d::State::update() {
    sources.erase(std::remove_if(sources.begin(), sources.end(), [](const auto &w) { return w.expired(); }),
                  sources.end());
    for (const auto &w : sources)
        if (auto source = w.lock())
            static_cast<Source *>(source.get())->advance();
}

void A3d::State::heard() const {
    for (const auto &w : sources)
        if (auto source = w.lock())
            static_cast<Source *>(source.get())->heard();
}

A3d::~A3d() = default;

A3d::A3d(Win32Process &process, std::shared_ptr<SoundLines> lines)
    : _s(std::make_unique<State>(process, orOwnLines(std::move(lines)))) {
    State *s = _s.get();
    s->lines->onChange([s](SoundLines::Line, bool) { s->heard(); });
    for (ComInterface *f : {&s->a3d, &s->listener, &s->geom, &s->material, &s->source})
        s->com.define(*f);
    // Called for each sound every frame, and writing no memory: the
    // instruction cache needn't check its code after each (Cpu::setWritesTracked).
    for (const char *m : {"SetPosition3f", "SetVelocity3f", "SetOrientation6f", "SetGain", "SetPitch"})
        process.cpu().setWritesTracked(s->source.name + "::" + m);
    auto earlier = process.createComObject;
    process.createComObject = [s, this, earlier](const std::string &clsid, const std::string &iid, uint32_t out) {
        if (clsid != kClsidA3dApi)
            return earlier ? earlier(clsid, iid, out) : kClassNotRegistered;
        s->mixer = mixer;
        auto api = std::make_shared<Api>();
        api->s = s;
        const ComInterface *f = api->query(iid);
        if (!f)
            return kENoInterface;
        if (s->cpu.valid(out, 4))
            s->cpu.write32(out, s->com.pointer(api, *f));
        return kSOk;
    };
}

size_t A3d::sourcesMade() const {
    return _s->made;
}

size_t A3d::sourcesPlaying() const {
    size_t n = 0;
    for (const auto &w : _s->sources)
        if (auto source = w.lock())
            n += static_cast<Source *>(source.get())->playing;
    return n;
}

} // namespace reluva::x86
