// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Constants are the A3D 3.0 SDK's header's (ia3dapi.h), and what methods do
// its guide's. Every method LEGO Alpha Team calls was checked against its
// call sites: the slot it calls and the words it pushes
// (docs/engines/netimmerse/games/legoalphateam/systems/sound.md).

#include "emulation/x86/a3d.h"

#include "audio/binaural.h"
#include "audio/mixer.h"
#include "common/log.h"
#include "common/maths.h"
#include "common/riff.h"
#include "emulation/x86/a3d_echoes.h"
#include "emulation/x86/a3d_geometry.h"
#include "emulation/x86/a3d_interfaces.h"
#include "emulation/x86/com.h"
#include "emulation/x86/com_values.h"
#include "emulation/x86/sound_lines.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

const char *const kClsidA3dApi = "{92fa2c24-253c-11d2-90fb-006008a1f441}";
constexpr double kSoundSpeed = 340; // in air, in metres a second, as A3D has it
// A source's distances where the program sets none, in metres.
constexpr float kNearest = 1;
constexpr float kFarthest = 5000;
constexpr uint32_t kLooped = 1;
constexpr uint32_t kStatusPlaying = 0x1;
constexpr uint32_t kStatusLooping = 0x4;
// Lock's flags.
constexpr uint32_t kFromWriteCursor = 0x1;
constexpr uint32_t kEntireBuffer = 0x2;

// A source's type: made to play as it is, not placed.
constexpr uint32_t kMadeNative = 0x1;
// Its render mode.
constexpr uint32_t kModeMono = 0x1;
constexpr uint32_t kModeReflections = 0x4;
constexpr uint32_t kModeOcclusions = 0x8;
constexpr uint32_t kModeNative = 0x20;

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
    std::optional<A3dGeometry::Matrix> bound; // BindListener's or BindSource's: what the above is relative to

    // As it is once moved by a matrix.
    Placement by(const A3dGeometry::Matrix &m) const {
        const auto moved = [&m](const std::array<float, 3> &v, bool direction) {
            const auto to = A3dGeometry::transformed(m, {double(v[0]), double(v[1]), double(v[2])}, direction);
            return std::array<float, 3>{float(to[0]), float(to[1]), float(to[2])};
        };
        Placement out;
        out.position = moved(position, false);
        out.velocity = moved(velocity, true);
        out.front = moved(front, true);
        out.top = moved(top, true);
        return out;
    }
    Placement inWorld() const { return bound ? by(*bound) : *this; }
    // To its right: front x top points there in a right-handed system, left in a left-handed one.
    std::array<float, 3> right(bool leftHanded) const {
        const float side = leftHanded ? -1.0f : 1.0f;
        return {side * (front[1] * top[2] - front[2] * top[1]), side * (front[2] * top[0] - front[0] * top[2]),
                side * (front[0] * top[1] - front[1] * top[0])};
    }
    // What takes places relative to it into the world.
    A3dGeometry::Matrix frame(bool leftHanded) const {
        const std::array<float, 3> x = right(leftHanded);
        const float ahead = leftHanded ? 1.0f : -1.0f; // the way it faces, along z
        return {x[0],
                x[1],
                x[2],
                0,
                top[0],
                top[1],
                top[2],
                0,
                ahead * front[0],
                ahead * front[1],
                ahead * front[2],
                0,
                position[0],
                position[1],
                position[2],
                1};
    }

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
        if (byAddress && !c.valid(at, 4 * uint32_t(count)))
            return true;
        if (sets) {
            for (int i = 0; i < count; ++i)
                v[size_t(i)] = asFloat(byAddress ? c.read32(at + 4 * uint32_t(i)) : c.arg(1 + i));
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
            put32(c, byAddress ? at + 4 * uint32_t(i) : c.arg(1 + i), bits(v[size_t(i)]));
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
        front = {float(ahead * maths::cos(p) * maths::sin(h)), float(-ahead * maths::sin(p)),
                 float(ahead * maths::cos(p) * maths::cos(h))};
        top = {float(maths::cos(r) * maths::sin(p) * maths::sin(h) - maths::sin(r) * maths::cos(h)),
               float(maths::cos(r) * maths::cos(p)),
               float(maths::cos(r) * maths::sin(p) * maths::cos(h) + maths::sin(r) * maths::sin(h))};
    }
    std::array<float, 3> angles(bool leftHanded) const {
        const double ahead = leftHanded ? 1 : -1;
        const double x = ahead * double(front[0]);
        const double y = ahead * double(front[1]);
        const double z = ahead * double(front[2]);
        const double rightY = double(top[2]) * x - double(top[0]) * z;
        return {float(maths::atan2(x, z) / kDegree), float(maths::asin(std::clamp(-y, -1.0, 1.0)) / kDegree),
                float(maths::atan2(rightY, double(top[1])) / kDegree)};
    }
};

constexpr uint32_t kGeometryFeatures = A3dGeometry::kReflections | A3dGeometry::kOcclusions;

// A method that sets or gets what does nothing here: kept as it was set,
// zeros before. Nothing if it's neither.
std::optional<uint32_t> keep(std::map<std::string, std::vector<uint32_t>, std::less<>> &kept,
                             const ComInterface::Method &method, Cpu &c) {
    const std::string_view m = method.name;
    const std::string_view what = m.substr(std::min<size_t>(m.size(), 3));
    if (m.substr(0, 3) == "Set") {
        std::vector<uint32_t> &values = kept[std::string(what)];
        values.clear();
        for (int i = 1; i <= method.args; ++i)
            values.push_back(c.arg(i));
        return kSOk;
    }
    if (m.substr(0, 3) != "Get")
        return std::nullopt;
    const auto it = kept.find(what);
    for (int i = 1; i <= method.args; ++i)
        put32(c, c.arg(i), it != kept.end() && size_t(i) <= it->second.size() ? it->second[size_t(i) - 1] : 0);
    return kSOk;
}

} // namespace

struct A3d::State {
    Win32Process &process;
    Cpu &cpu;
    ComHost com;
    std::array<ComInterface, 3> roots{a3dRoot(A3dVersion::k2Beta), a3dRoot(A3dVersion::k2), a3dRoot(A3dVersion::k3)};
    ComInterface listener = a3dListener();
    ComInterface list = a3dList();
    ComInterface material = a3dMaterial();
    // A3D 2's, then A3D 3's.
    std::array<ComInterface, 2> geometries{a3dGeometry(false), a3dGeometry(true)};
    std::array<ComInterface, 2> sourceKinds{a3dSource(false), a3dSource(true)};
    audio::Mixer *mixer = nullptr;
    Placement listenerAt;
    float outputGain = 1;
    float unitsPerMeter = 1;
    float distanceModelScale = 1;
    float dopplerScale = 1;
    float eq = 1;
    A3dGeometry geometry;
    uint32_t requested = 0; // the features Init was asked for
    uint32_t enabled = 0;
    float reflectionGain = 1;
    float reflectionDelay = 1;
    float maxReflectionDelay = 0.3f; // seconds
    // What's set and does nothing here, by its method's name after "Set", to be asked for again.
    std::map<std::string, std::vector<uint32_t>, std::less<>> kept;
    bool leftHanded = false; // SetCoordinateSystem: A3D_RIGHT_HANDED_CS 0, A3D_LEFT_HANDED_CS 1
    bool offersGeometry = false;
    bool headphones = false;
    size_t made = 0;
    std::vector<std::weak_ptr<ComObject>> sources;
    std::shared_ptr<SoundLines> lines;
    State(Win32Process &p, std::shared_ptr<SoundLines> l) : process(p), cpu(p.cpu()), com(p), lines(std::move(l)) {}
    // The features there are: those offered that Init was asked for.
    uint32_t features() const { return offersGeometry ? requested & kGeometryFeatures : 0; }
    // Every source's volume and pan set again.
    void heard() const;
    // The frame's polygons, for every source.
    void trace();
    // The distances of sources the program has set none for.
    void unitsChanged() const;
    Placement ears() const { return listenerAt.inWorld(); }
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
    bool headRelative = false; // placed from the listener, not the world's origin
    uint32_t mode = kModeReflections | kModeOcclusions;
    float dopplerScale = 1;
    float eq = 1;
    std::array<float, 2> sides{1, 1}; // SetPanValues: left and right, of one that's native
    // What the frame's polygons do to it, and how much of its high part is heard as it's handed over.
    A3dGeometry::Occlusion occlusion;
    std::vector<A3dGeometry::Reflection> reflections;
    double high = 1;
    std::array<std::optional<A3dTone>, 2> tones;
    std::optional<audio::Binaural> head; // its ears, on headphones
    float reflectionGain = 1;
    float reflectionDelay = 1;
    std::unique_ptr<A3dEchoes> echoes;
    std::shared_ptr<audio::SoundStream> echoStream;
    audio::SoundHandle echoSound = audio::kNoSound;
    std::map<std::string, std::vector<uint32_t>, std::less<>> kept;
    // Its cone: full gain up to the inner angle from its front, coneGain
    // past the outer, in degrees; none when the outer is 0.
    float coneInner = 0;
    float coneOuter = 0;
    float coneGain = 1;
    float minDistance = kNearest;
    float maxDistance = kFarthest;
    bool distancesSet = false; // not A3D's own, which are in metres whatever the units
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

    const ComInterface *query(const std::string &iid) override {
        for (const ComInterface &f : s->sourceKinds)
            if (iid == f.iid)
                return &f;
        return nullptr;
    }
    // In the world, by its head's or its matrix's frame.
    Placement here() const {
        const Placement p = placed.inWorld();
        return headRelative ? p.by(s->ears().frame(s->leftHanded)) : p;
    }
    void standardDistances() {
        if (distancesSet)
            return;
        minDistance = kNearest * s->unitsPerMeter;
        maxDistance = kFarthest * s->unitsPerMeter;
    }
    // Has the same sound and the same settings as another.
    void copy(const Source &from) {
        type = from.type;
        formatTag = from.formatTag;
        channels = from.channels;
        rate = from.rate;
        bytesPerSecond = from.bytesPerSecond;
        blockAlign = from.blockAlign;
        bitsPerSample = from.bitsPerSample;
        formatSet = from.formatSet;
        size = from.size;
        data = size ? s->process.memory().alloc(size) : 0;
        if (data)
            std::memcpy(s->cpu.memory().data() + data, s->cpu.memory().data() + from.data, size);
        else
            size = 0;
        gain = from.gain;
        pitch = from.pitch;
        priority = from.priority;
        placed = from.placed;
        headRelative = from.headRelative;
        mode = from.mode;
        dopplerScale = from.dopplerScale;
        eq = from.eq;
        sides = from.sides;
        reflectionGain = from.reflectionGain;
        reflectionDelay = from.reflectionDelay;
        coneInner = from.coneInner;
        coneOuter = from.coneOuter;
        coneGain = from.coneGain;
        minDistance = from.minDistance;
        maxDistance = from.maxDistance;
        distancesSet = from.distancesSet;
        muteBeyondMax = from.muteBeyondMax;
        distanceScale = from.distanceScale;
        kept = from.kept;
    }
    // Whether its place counts at all.
    bool isPlaced() const { return !(mode & (kModeMono | kModeNative)); }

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
            endEchoes();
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
        if (echoes)
            pushEchoes(out.data(), out.size() / channels);
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = int16_t(tones[i % channels]->pass(double(out[i]), high));
        if (head)
            out = toEars(out);
        stream->push(out.data(), out.size());
    }
    // Frames in its own channels as two sides: a placed source's through its
    // ears, another's as it is, one channel to both.
    std::vector<int16_t> toEars(const std::vector<int16_t> &in) {
        const size_t frames = in.size() / channels;
        std::vector<int16_t> out(frames * 2);
        for (size_t f = 0; f < frames; ++f) {
            const double l = in[f * channels];
            const double r = in[f * channels + channels - 1];
            double left = l;
            double right = r;
            if (isPlaced())
                head->run((l + r) / 2, left, right);
            out[f * 2] = int16_t(std::clamp(left, -32768.0, 32767.0));
            out[f * 2 + 1] = int16_t(std::clamp(right, -32768.0, 32767.0));
        }
        return out;
    }
    void pushEchoes(const int16_t *samples, size_t frames) {
        const std::vector<int16_t> out = echoes->pass(samples, frames, channels);
        echoStream->push(out.data(), out.size());
    }
    // The last of the reflections, after the sound's end.
    void endEchoes() {
        if (!echoes)
            return;
        const std::vector<int16_t> nothing(echoes->tail() * channels);
        pushEchoes(nothing.data(), nothing.size() / channels);
        echoStream->end();
        echoes.reset();
        echoStream.reset();
        echoSound = audio::kNoSound;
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
            tones.fill(A3dTone(int(rate)));
            high = highHeard();
            // On headphones, in stereo whatever it is: its ears are the two sides.
            stream = std::make_shared<audio::SoundStream>(int(rate), s->headphones ? 2 : int(channels));
            if (s->headphones) {
                head.emplace(int(rate));
                head->place(across());
                head->reset();
            }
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
        if (echoSound != audio::kNoSound && s->mixer)
            s->mixer->stop(echoSound);
        echoSound = audio::kNoSound;
        echoStream.reset();
        echoes.reset();
    }
    // The vector to the listener, and how long it is.
    std::pair<std::array<double, 3>, double> toListener() const {
        std::array<double, 3> to{};
        const Placement ears = s->ears();
        const Placement from = here();
        for (size_t i = 0; i < 3; ++i)
            to[i] = double(ears.position[i] - from.position[i]);
        return {to, std::sqrt(dot(to, to))};
    }
    template<class A, class B>
    static double dot(const A &a, const B &b) {
        return double(a[0]) * double(b[0]) + double(a[1]) * double(b[1]) + double(a[2]) * double(b[2]);
    }
    // Its pitch and its Doppler shift together, as a factor on its rate.
    double pitchHeard() const {
        constexpr double kMostShift = 4;
        constexpr double kMostPitch = 20;
        double shift = 1;
        const double scale = double(dopplerScale) * double(s->dopplerScale);
        const auto [to, distance] = toListener();
        if (isPlaced() && scale > 0 && distance > 0) {
            const double sound = kSoundSpeed * double(s->unitsPerMeter) / scale;
            const double coming = dot(here().velocity, to) / distance;
            const double going = dot(s->ears().velocity, to) / distance;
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
        const Placement from = here();
        const double length = std::sqrt(dot(from.front, from.front));
        if (coneOuter <= 0 || coneGain == 1 || distance <= 0 || length <= 0)
            return 1;
        constexpr double kDegrees = 180 / 3.14159265358979323846;
        const double angle = maths::acos(std::clamp(dot(from.front, to) / (distance * length), -1.0, 1.0)) * kDegrees;
        if (angle <= double(coneInner))
            return 1;
        if (angle >= double(coneOuter))
            return double(coneGain);
        return 1 + (double(coneGain) - 1) * (angle - double(coneInner)) / double(coneOuter - coneInner);
    }
    // How much is left at a distance. Beyond its minimum it fades as
    // A3D's distance model says: in inverse proportion to the distance,
    // which the distance model's scale stretches.
    double faded(double distance) const {
        if (muteBeyondMax && distance > double(maxDistance))
            return 0;
        const double nearest = double(minDistance);
        const double d = std::min(distance, std::max(double(maxDistance), nearest));
        const double scale = std::max(0.0, double(distanceScale) * double(s->distanceModelScale));
        return d > nearest && nearest > 0 ? nearest / (nearest + scale * (d - nearest)) : 1;
    }
    double highHeard() const {
        const double heard = double(eq) * double(s->eq) * (isPlaced() ? occlusion.passed.high : 1);
        return std::isfinite(heard) ? std::clamp(heard, 0.0, 1.0) : 1;
    }
    // The gain heard, 0..256: the source's own, its cone's, the output's,
    // what's in its way, and its distance from the listener.
    int volume() const {
        double g = double(gain) * double(s->outputGain);
        if (isPlaced())
            g *= faded(toListener().second) * cone() * occlusion.passed.gain;
        else if (mode & kModeNative)
            g *= double(std::max(sides[0], sides[1]));
        const auto [left, right] = s->lines->gains(SoundLines::kWave);
        return int(std::clamp(g, 0.0, 1.0) * std::max(left, right) * audio::kMaxVolume);
    }
    // -1 straight to the left to 1 straight to the right, for sound that
    // comes from `to` away from the listener.
    double across(const std::array<double, 3> &to, double distance) const {
        return distance > 0 ? std::clamp(-dot(to, s->ears().right(s->leftHanded)) / distance, -1.0, 1.0) : 0;
    }
    double across() const {
        const auto [to, distance] = toListener();
        return across(to, distance);
    }
    // The speakers' pan, -1 left to 1 right.
    double side(const std::array<double, 3> &to, double distance) const {
        constexpr double kWidest = 0.8; // the other ear hears it too
        return across(to, distance) * kWidest;
    }
    // Left -127 .. right 127, from where it is across the listener.
    int pan() const {
        if (mode & kModeNative) {
            const double most = double(std::max(sides[0], sides[1]));
            return most > 0 ? int(double(sides[1] - sides[0]) / most * audio::kMaxPan) : 0;
        }
        if (!isPlaced() || head) // on headphones, its ears place it
            return 0;
        const auto [to, distance] = toListener();
        return int(side(to, distance) * audio::kMaxPan);
    }
    // Has it heard as it now is.
    void heard() {
        retune();
        if (sound == audio::kNoSound || !s->mixer)
            return;
        s->mixer->setVolume(sound, volume());
        s->mixer->setPan(sound, pan());
        if (head)
            head->place(across());
        high = highHeard();
        hearReflections();
    }
    // The frame's polygons, once they've all been sent.
    void trace(uint32_t features) {
        occlusion = {};
        reflections.clear();
        if (!playing || !isPlaced())
            return;
        const auto place = [](const Placement &p) {
            return A3dGeometry::Vector{double(p.position[0]), double(p.position[1]), double(p.position[2])};
        };
        const A3dGeometry::Vector from = place(here());
        const A3dGeometry::Vector to = place(s->ears());
        const bool occludes = features & A3dGeometry::kOcclusions && mode & kModeOcclusions;
        if (occludes)
            occlusion = s->geometry.between(from, to);
        if (features & A3dGeometry::kReflections && mode & kModeReflections)
            reflections = s->geometry.reflections(from, to, occludes);
    }
    void hearReflections() {
        if (!echoes) {
            if (reflections.empty() || !stream)
                return;
            echoes = std::make_unique<A3dEchoes>(int(rate));
            echoStream = std::make_shared<audio::SoundStream>(int(rate), 2);
            // As far behind as the sound itself, which some of is still to be played.
            const std::vector<int16_t> nothing(2 * stream->queued());
            echoStream->push(nothing.data(), nothing.size());
            echoSound = s->mixer->playStream(echoStream, audio::SoundType::kEffects, audio::kMaxVolume, 0, 200);
        }
        s->lines->apply(*s->mixer, echoSound, SoundLines::kWave);
        const double direct = toListener().second;
        const double gains = double(gain) * double(s->outputGain) * double(reflectionGain) * double(s->reflectionGain);
        const double seconds =
            double(reflectionDelay) * double(s->reflectionDelay) / (kSoundSpeed * double(s->unitsPerMeter));
        const std::array<float, 3> ears = s->ears().position;
        std::vector<A3dEchoes::Echo> out;
        for (const A3dGeometry::Reflection &r : reflections) {
            A3dEchoes::Echo e;
            e.tag = r.tag;
            e.gain = std::clamp(gains * r.passed.gain * faded(r.distance), 0.0, 1.0);
            e.high = std::clamp(double(eq) * double(s->eq) * r.passed.high, 0.0, 1.0);
            e.delay = std::clamp((r.distance - direct) * seconds, 0.0, double(s->maxReflectionDelay));
            e.side = side({double(ears[0]) - r.from[0], double(ears[1]) - r.from[1], double(ears[2]) - r.from[2]},
                          r.distance);
            if (std::isfinite(e.gain) && std::isfinite(e.delay) && std::isfinite(e.high))
                out.push_back(e);
        }
        echoes->set(out);
    }

    // The number a Set and a Get are of, by their names after that.
    float *scalar(std::string_view what) {
        if (what == "Gain")
            return &gain;
        if (what == "Pitch")
            return &pitch;
        if (what == "Priority")
            return &priority;
        if (what == "Eq")
            return &eq;
        if (what == "DistanceModelScale")
            return &distanceScale;
        if (what == "DopplerScale")
            return &dopplerScale;
        if (what == "ReflectionGainScale")
            return &reflectionGain;
        return what == "ReflectionDelayScale" ? &reflectionDelay : nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = a3dSourceMethod(iface.methods[size_t(index)].name);
        s->update();
        auto out = [&](int arg, uint32_t v) { put32(c, c.arg(arg), v); };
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
        if (m == "LoadWaveFile" || m == "LoadFile") // (file); (file, format), of which only a wave's is read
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
        float *value = scalar(m.substr(std::min<size_t>(m.size(), 3)));
        if (value && m[0] == 'S') {
            *value = asFloat(c.arg(1));
            heard();
            return kSOk;
        }
        if (value) {
            outF(1, *value);
            return kSOk;
        }
        if (m == "SetMinMaxDistance") { // (min, max, mode): A3D_AUDIBLE 0, A3D_MUTE 1
            distancesSet = true;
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
            mode = c.arg(1);
            heard();
            return kSOk;
        }
        if (m == "GetRenderMode") {
            out(1, mode);
            return kSOk;
        }
        if (m == "SetTransformMode") {
            headRelative = c.arg(1) == 1;
            heard();
            return kSOk;
        }
        if (m == "GetTransformMode") {
            out(1, headRelative ? 1 : 0);
            return kSOk;
        }
        if (m == "SetPanValues" || m == "GetPanValues") { // (count, gains*): left and right
            for (uint32_t i = 0; i < std::min<uint32_t>(c.arg(1), 2); ++i) {
                const uint32_t at = c.arg(2) + 4 * i;
                if (m[0] == 'G')
                    put32(c, at, bits(sides[i]));
                else if (c.valid(at, 4))
                    sides[i] = std::max(0.0f, asFloat(c.read32(at)));
            }
            heard();
            return kSOk;
        }
        if (m == "GetAudibility") {
            outF(1, playing ? float(double(volume()) / audio::kMaxVolume * high) : 0.0f);
            return kSOk;
        }
        if (m == "GetOcclusionFactor") {
            outF(1, playing ? float(occlusion.blocked) : 0.0f);
            return kSOk;
        }
        if (m == "NewManualReflection") {
            out(1, 0);
            return kA3dFeatureNotSupported;
        }
        if (m == "FreeManualReflections")
            return kSOk;
        if (m == "GetNumManualReflections") {
            out(1, 0);
            return kSOk;
        }
        if (m == "GetCaps")
            return kA3dUnimplemented;
        if (const auto done = keep(kept, iface.methods[size_t(index)], c))
            return done;
        return std::nullopt;
    }
};

// What a surface does to sound, from when it's next bound.
class Material : public ComObject {
public:
    A3d::State *s = nullptr;
    A3dGeometry::Material surface;
    std::map<std::string, std::vector<uint32_t>, std::less<>> kept;

    const ComInterface *query(const std::string &iid) override {
        return iid == s->material.iid ? &s->material : nullptr;
    }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        if (m == "SetReflectance" || m == "SetTransmittance") { // (gain, high frequencies)
            const auto share = [&c](int arg) {
                const auto v = double(asFloat(c.arg(arg)));
                return std::isfinite(v) ? std::clamp(v, 0.0, 1.0) : 0;
            };
            (m == "SetReflectance" ? surface.reflected : surface.transmitted) = A3dGeometry::Passed{share(1), share(2)};
            return kSOk;
        }
        if (m == "GetReflectance" || m == "GetTransmittance") {
            const A3dGeometry::Passed &p = m == "GetReflectance" ? surface.reflected : surface.transmitted;
            put32(c, c.arg(1), bits(float(p.gain)));
            put32(c, c.arg(2), bits(float(p.high)));
            return kSOk;
        }
        if (m == "Duplicate") { // (out)
            auto copy = std::make_shared<Material>();
            copy->s = s;
            copy->surface = surface;
            if (!c.valid(c.arg(1), 4))
                return kEInvalidArg;
            c.write32(c.arg(1), s->com.pointer(copy, s->material));
            return kSOk;
        }
        // The guide has these as not implemented, and says neither what the
        // presets are nor what a material is as a file or as bytes.
        if (m == "Load" || m == "Save" || m == "Serialize" || m == "UnSerialize" || m == "SelectPreset" ||
            m == "GetClosestPreset")
            return kA3dUnimplemented;
        if (m == "GetNameID") { // (out, its size)
            put32(c, c.arg(1), 0);
            return kSOk;
        }
        return keep(kept, iface.methods[size_t(index)], c);
    }
};

// Polygons recorded, to be added to any frame.
class List : public ComObject {
public:
    A3d::State *s = nullptr;
    std::vector<A3dGeometry::Polygon> polygons;
    enum class Stage : uint8_t { kNew, kRecording, kClosed } stage = Stage::kNew;

    ~List() override {
        if (stage == Stage::kRecording)
            s->geometry.stopRecording();
    }
    const ComInterface *query(const std::string &iid) override { return iid == s->list.iid ? &s->list : nullptr; }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu & /*c*/) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        if (m == "Begin") {
            if (stage != Stage::kNew)
                return kA3dListClosed;
            if (s->geometry.recording()) // one at a time
                return kEFail;
            stage = Stage::kRecording;
            s->geometry.record(&polygons);
            return kSOk;
        }
        if (m == "End") {
            if (stage != Stage::kRecording)
                return kA3dEndBeforeBegin;
            s->geometry.stopRecording();
            stage = Stage::kClosed;
            return kSOk;
        }
        if (m == "Call") { // how many polygons it has
            if (stage != Stage::kClosed || s->geometry.recording())
                return 0u;
            s->geometry.add(polygons);
            return uint32_t(polygons.size());
        }
        return kSOk; // EnableBoundingVol, which only saves time
    }
};

// The A3D object: also its listener and its geometry.
class Api : public ComObject {
public:
    A3d::State *s = nullptr;
    const ComInterface *query(const std::string &iid) override {
        if (iid == s->listener.iid)
            return &s->listener;
        for (const ComInterface &f : s->geometries)
            if (iid == f.iid)
                return &f;
        for (const ComInterface &f : s->roots)
            if (iid == f.iid)
                return &f;
        return nullptr;
    }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const ComInterface::Method &method = iface.methods[size_t(index)];
        const std::string_view m = method.name;
        s->update();
        if (&iface == &s->listener)
            return s->listenerAt.call(m, c, s->leftHanded) ? std::optional<uint32_t>(kSOk) : std::nullopt;
        auto done = &iface == s->geometries.data() || &iface == &s->geometries[1] ? geometry(m, c) : root(iface, m, c);
        if (done)
            return done;
        if (float *value = scalar(m.substr(std::min<size_t>(m.size(), 3)))) {
            if (m[0] == 'S')
                *value = asFloat(c.arg(1));
            else
                put32(c, c.arg(1), bits(*value));
            if (m == "SetUnitsPerMeter")
                s->unitsChanged();
            return kSOk;
        }
        return keep(s->kept, method, c);
    }

private:
    // The number a Set and a Get are of, by their names after that.
    float *scalar(std::string_view what) const {
        if (what == "OutputGain")
            return &s->outputGain;
        if (what == "UnitsPerMeter")
            return &s->unitsPerMeter;
        if (what == "DopplerScale")
            return &s->dopplerScale;
        if (what == "DistanceModelScale")
            return &s->distanceModelScale;
        if (what == "Eq")
            return &s->eq;
        if (what == "MaxReflectionDelayTime")
            return &s->maxReflectionDelay;
        if (what == "ReflectionGainScale")
            return &s->reflectionGain;
        return what == "ReflectionDelayScale" ? &s->reflectionDelay : nullptr;
    }

    // IA3d3 to IA3d5's own methods; nothing for those that only set or get a number.
    std::optional<uint32_t> root(const ComInterface &iface, std::string_view m, Cpu &c) const {
        if (m == "Init" || m == "InitEx") { // (device, features, preferences...)
            s->requested = c.arg(2);
            return kSOk;
        }
        if (m == "IsFeatureAvailable")
            return s->features() & c.arg(1) ? 1u : 0u;
        if (m == "Clear") {
            s->geometry.clear();
            return kSOk;
        }
        if (m == "Flush") {
            // What moved is heard from here.
            s->geometry.finish();
            s->trace();
            s->heard();
            return kSOk;
        }
        if (m == "RegisterVersion" || m == "RegisterApp" || m == "Compat" || m == "Shutdown" || m == "DisableViewer")
            return kSOk;
        if (m == "SetCoordinateSystem") {
            s->leftHanded = c.arg(1) == 1;
            return kSOk;
        }
        if (m == "GetCoordinateSystem") {
            put32(c, c.arg(1), s->leftHanded ? 1 : 0);
            return kSOk;
        }
        if (m == "SetCooperativeLevel") { // (window, level)
            s->kept["CooperativeLevel"] = {c.arg(2)};
            return kSOk;
        }
        if (m == "GetSoftwareCaps" || m == "GetHardwareCaps") {
            caps(c, m == "GetSoftwareCaps");
            return kSOk;
        }
        if (m == "NewReverb") {
            put32(c, c.arg(1), 0);
            return kA3dFeatureNotSupported;
        }
        if (m == "BindReverb") // none, which there always is
            return c.arg(1) ? kEInvalidArg : kSOk;
        if (m == "A3dEnumerate" || m == "UnlockFallbackAC3Decoder")
            return kA3dUnimplemented;
        if (m != "NewSource" && m != "DuplicateSource") // (type, out); (source, out)
            return std::nullopt;
        auto source = std::make_shared<Source>();
        source->s = s;
        if (m == "NewSource") {
            source->type = c.arg(1);
            if (source->type & kMadeNative)
                source->mode = kModeNative;
            source->standardDistances();
        } else if (auto from = s->com.shared<Source>(c.arg(1))) {
            source->copy(*from);
        } else {
            return kEInvalidArg;
        }
        s->sources.push_back(source);
        ++s->made;
        put32(c, c.arg(2), s->com.pointer(source, s->sourceKinds[&iface == &s->roots.back() ? 1 : 0]));
        return kSOk;
    }

    // A3DCAPS_SOFTWARE or A3DCAPS_HARDWARE, as much as it says it has room for.
    static void caps(Cpu &c, bool software) {
        constexpr uint32_t kDirectPathA3d = 0x8;
        constexpr uint32_t kMostRate = 96000; // the guide's, for most cards with A3D
        constexpr uint32_t kBuffers = 64;     // no source here has to wait for one
        const uint32_t at = c.arg(1);
        if (!c.valid(at, 4))
            return;
        std::vector<uint32_t> values{kDirectPathA3d, 0, 0, 2, 0, kMostRate, kBuffers, kBuffers};
        if (software)
            values.insert(values.begin(), kA3dNewestVersion);
        const uint32_t room = c.read32(at) / 4;
        for (uint32_t i = 0; i < values.size() && i + 1 < room; ++i)
            put32(c, at + 4 * (i + 1), values[i]);
    }

    // `count` floats, given as they are from an argument on, or by the address that's there.
    static std::vector<float> floats(std::string_view m, Cpu &c, int arg, uint32_t count) {
        std::vector<float> out(count);
        const uint32_t at = c.arg(arg);
        const bool byAddress = m.back() == 'v' || m.find("Matrix") != std::string_view::npos;
        for (uint32_t i = 0; i < count; ++i)
            if (!byAddress)
                out[i] = asFloat(c.arg(arg + int(i)));
            else if (c.valid(at + 4 * i, 4))
                out[i] = asFloat(c.read32(at + 4 * i));
        return out;
    }
    static A3dGeometry::Vector vector(std::string_view m, Cpu &c, int arg) {
        const std::vector<float> v = floats(m, c, arg, 3);
        return {double(v[0]), double(v[1]), double(v[2])};
    }

    // IA3dGeom's own methods; nothing for those that only set or get a number.
    std::optional<uint32_t> geometry(std::string_view m, Cpu &c) {
        A3dGeometry &g = s->geometry;
        const auto is = [m](std::string_view start) { return m.substr(0, start.size()) == start; };
        if (is("Vertex3")) {
            g.corner(vector(m, c, 1));
            return kSOk;
        }
        if (is("Normal3")) // the corners give the plane itself
            return kSOk;
        if (is("Translate3")) {
            g.translate(vector(m, c, 1));
            return kSOk;
        }
        if (is("Scale3")) {
            g.scale(vector(m, c, 1));
            return kSOk;
        }
        if (is("Rotate3")) { // (degrees, axis)
            g.rotate(double(asFloat(c.arg(1))), vector(m, c, 2));
            return kSOk;
        }
        if (m == "Begin")
            return g.begin(c.arg(1)) ? kSOk : kA3dInvalidBeginMode;
        if (m == "End") {
            g.end();
            return kSOk;
        }
        if (m == "Tag") {
            g.setTag(c.arg(1));
            return kSOk;
        }
        if (m == "SetOpeningFactorf") {
            g.setOpening([open = double(asFloat(c.arg(1)))] { return open; });
            return kSOk;
        }
        if (m == "SetOpeningFactorfv") { // where it's kept, to be read as it's needed
            g.setOpening([&c, at = c.arg(1)] { return c.valid(at, 4) ? double(asFloat(c.read32(at))) : 0; });
            return kSOk;
        }
        if (m == "PushMatrix")
            return g.push() ? kSOk : kEFail;
        if (m == "PopMatrix")
            return g.pop() ? kSOk : kEFail;
        if (m == "LoadIdentity") {
            g.load(A3dGeometry::kIdentity);
            return kSOk;
        }
        if (m == "LoadMatrix" || m == "MultMatrix") {
            if (!c.valid(c.arg(1), 64))
                return kEInvalidArg;
            A3dGeometry::Matrix by{};
            const std::vector<float> v = floats(m, c, 1, 16);
            std::copy(v.begin(), v.end(), by.begin());
            if (m == "LoadMatrix")
                g.load(by);
            else
                g.multiply(by);
            return kSOk;
        }
        if (m == "GetMatrix") {
            for (uint32_t i = 0; i < 16; ++i)
                put32(c, c.arg(1) + 4 * i, bits(g.matrix()[i]));
            return kSOk;
        }
        if (m == "BindListener") {
            s->listenerAt.bound = g.matrix();
            return kSOk;
        }
        if (m == "BindSource") {
            const auto source = s->com.shared<Source>(c.arg(1));
            if (!source)
                return kEInvalidArg;
            source->placed.bound = g.matrix();
            return kSOk;
        }
        if (m == "BindMaterial") {
            const auto material = s->com.shared<Material>(c.arg(1));
            if (!material)
                return kEInvalidArg;
            g.setMaterial(material->surface);
            return kSOk;
        }
        if (m == "NewMaterial") {
            auto material = std::make_shared<Material>();
            material->s = s;
            put32(c, c.arg(1), s->com.pointer(material, s->material));
            return kSOk;
        }
        if (m == "NewList") {
            auto list = std::make_shared<List>();
            list->s = s;
            put32(c, c.arg(1), s->com.pointer(list, s->list));
            return kSOk;
        }
        if (m == "NewEnvironment" || m == "BindEnvironment") {
            if (m == "NewEnvironment")
                put32(c, c.arg(1), 0);
            return kA3dUnimplemented;
        }
        return state(m, c);
    }
    std::optional<uint32_t> state(std::string_view m, Cpu &c) const {
        A3dGeometry &g = s->geometry;
        const uint32_t v = c.arg(1);
        if (m == "Enable") {
            if (!(s->features() & v))
                return s->requested & v ? kA3dFeatureNotSupported : kA3dFeatureNotRequested;
            s->enabled |= s->features() & v;
            return kSOk;
        }
        if (m == "Disable") {
            s->enabled &= ~v;
            return kSOk;
        }
        if (m == "IsEnabled")
            return s->enabled & v ? 1u : 0u;
        if (m == "SetRenderMode") {
            g.setUses(v);
            return kSOk;
        }
        if (m == "GetRenderMode") {
            put32(c, v, g.uses());
            return kSOk;
        }
        if (m == "SetPolygonBloatFactor") {
            g.bloat = double(asFloat(v));
            return kSOk;
        }
        if (m == "GetPolygonBloatFactor") {
            put32(c, v, bits(float(g.bloat)));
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

void A3d::State::trace() {
    for (const auto &w : sources)
        if (auto source = w.lock())
            static_cast<Source *>(source.get())->trace(features() & enabled);
}

void A3d::State::unitsChanged() const {
    for (const auto &w : sources)
        if (auto source = w.lock())
            static_cast<Source *>(source.get())->standardDistances();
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
    for (ComInterface &f : s->roots)
        s->com.define(f);
    for (ComInterface *f : {&s->listener, &s->list, &s->material, s->geometries.data(), &s->geometries[1],
                            s->sourceKinds.data(), &s->sourceKinds[1]})
        s->com.define(*f);
    // Called for each sound every frame, and writing no memory: the
    // instruction cache needn't check its code after each (Cpu::setWritesTracked).
    for (const char *m : {"SetPosition3f", "SetVelocity3f", "SetOrientation6f", "SetGain", "SetPitch"})
        for (const ComInterface &f : s->sourceKinds)
            process.cpu().setWritesTracked(f.name + "::" + m);
    auto earlier = process.createComObject;
    process.createComObject = [s, this, earlier](const std::string &clsid, const std::string &iid, uint32_t out) {
        if (clsid != kClsidA3dApi)
            return earlier ? earlier(clsid, iid, out) : kClassNotRegistered;
        s->mixer = mixer;
        s->offersGeometry = geometry;
        s->headphones = headphones;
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
