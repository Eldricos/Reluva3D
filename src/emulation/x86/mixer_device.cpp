// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The structures and numbers are mmeapi.h's (Windows SDK); what each
// function does is from Microsoft's documentation.

#include "emulation/x86/mixer_device.h"

#include "emulation/x86/multimedia_device.h"
#include "emulation/x86/sound_lines.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kOk = 0;
constexpr uint32_t kBadDevice = 2;
constexpr uint32_t kInvalidHandle = 5;
constexpr uint32_t kNoDriver = 6;
constexpr uint32_t kNotSupported = 8;
constexpr uint32_t kInvalidFlag = 10;
constexpr uint32_t kInvalidParameter = 11;
constexpr uint32_t kInvalidLine = 1024;
constexpr uint32_t kInvalidControl = 1025;

// What a mixer may be named by: these kinds' numbers, or handles.
constexpr uint32_t kByHandle = 0x80000000;
constexpr uint32_t kObjectKind = 0x70000000;
constexpr uint32_t kMixerObject = 0;
constexpr uint32_t kWaveInObject = 0x20000000;
constexpr uint32_t kMidiInObject = 0x40000000;

constexpr uint32_t kSpeakersId = 0xffff0000; // the destination's line; a source's is its number
constexpr uint32_t kLineSize = 168;
constexpr uint32_t kControlSize = 148;

constexpr uint32_t kVolumeControl = 0x50030001;
constexpr uint32_t kMuteControl = 0x20010002;

constexpr uint32_t kWindowCallback = 0x10000;
constexpr uint32_t kLineChanged = 0x3d0;
constexpr uint32_t kControlChanged = 0x3d1;

struct LineKind {
    SoundLines::Line line;
    const char *shortName;
    const char *name;
    uint32_t component; // MIXERLINE_COMPONENTTYPE_*
    uint32_t target;    // MIXERLINE_TARGETTYPE_*
    const char *product;
};
constexpr LineKind kKinds[] = {
    {SoundLines::kSpeakers, "Volume", "Volume Control", 4, 0, ""},
    {SoundLines::kWave, "Wave", "Wave Output", 0x1008, 1, "Reluva PCM output"},
    {SoundLines::kMidi, "Synth", "MIDI Synthesizer", 0x1004, 3, "Reluva MIDI synthesizer"},
    {SoundLines::kCd, "CD", "CD Audio", 0x1005, 5, "CD Audio"},
};

struct OpenMixer : KernelObject {
    DeviceCallback callback;
};

} // namespace

struct MixerDevice::State {
    Win32Process &process;
    std::shared_ptr<SoundLines> lines;
    bool present;
    std::vector<const LineKind *> all; // the speakers, then what comes into them
    std::map<uint32_t, std::shared_ptr<OpenMixer>> open;

    State(Win32Process &p, std::shared_ptr<SoundLines> l, const Card &card)
        : process(p), lines(std::move(l)), present(card.present) {
        for (const LineKind &k : kKinds)
            if ((k.line != SoundLines::kWave || card.wave) && (k.line != SoundLines::kMidi || card.midi))
                all.push_back(&k);
        lines->onChange([this](SoundLines::Line line, bool mute) {
            for (const auto &[handle, mixer] : open)
                if (mixer->callback.kind == kWindowCallback) {
                    if (mute)
                        process.postMessage(mixer->callback.target, kLineChanged, handle, lineId(line));
                    process.postMessage(mixer->callback.target, kControlChanged, handle, controlId(line, mute));
                }
        });
    }

    uint32_t lineId(SoundLines::Line line) const {
        for (size_t i = 1; i < all.size(); ++i)
            if (all[i]->line == line)
                return uint32_t(i - 1);
        return kSpeakersId;
    }
    static uint32_t controlId(SoundLines::Line line, bool mute) { return uint32_t(line) * 2 + (mute ? 1 : 0); }
    const LineKind *lineById(uint32_t id) const {
        return id == kSpeakersId ? all[0] : id + 1 < all.size() ? all[id + 1] : nullptr;
    }

    // Whether what a function was given names the mixer.
    uint32_t check(uint32_t object, uint32_t flags) const {
        if (!present)
            return kNoDriver;
        const uint32_t kind = flags & kObjectKind;
        if (kind == kWaveInObject || kind == kMidiInObject)
            return kNoDriver;
        if (kind != kMixerObject)
            return flags & kByHandle || object == 0 || object == 0xffffffff ? kOk : kBadDevice;
        // A handle is taken for one with or without its flag.
        if (open.count(object))
            return kOk;
        return flags & kByHandle ? kInvalidHandle : object == 0 ? kOk : kBadDevice;
    }

    void writeLine(Cpu &c, uint32_t at, const LineKind &k) const {
        std::fill_n(c.memory().data() + at + 4, kLineSize - 4, uint8_t(0));
        const bool source = &k != all[0];
        const uint32_t id = lineId(k.line);
        c.write32(at + 8, source ? id : 0xffffffff);
        c.write32(at + 12, id);
        c.write32(at + 16, 1 | (source ? 0x80000000 : 0)); // MIXERLINE_LINEF_ACTIVE and _SOURCE
        c.write32(at + 24, k.component);
        c.write32(at + 28, 2); // channels
        c.write32(at + 32, source ? 0 : uint32_t(all.size() - 1));
        c.write32(at + 36, 2); // controls
        c.writeString(at + 40, k.shortName, 16);
        c.writeString(at + 56, k.name, 64);
        c.write32(at + 120, k.target);
        c.write32(at + 132, 0x0100); // with the maker and product before it 0, as the devices' own capabilities say
        c.writeString(at + 136, k.product, 32);
    }

    uint32_t lineInfo(Cpu &c) const {
        const uint32_t at = c.arg(1);
        if (!at || !c.valid(at, kLineSize) || c.read32(at) < kLineSize)
            return kInvalidParameter;
        if (const uint32_t error = check(c.arg(0), c.arg(2)))
            return error;
        const LineKind *found = nullptr;
        switch (c.arg(2) & 0xf) {
        case 0: // the destination
            if (c.read32(at + 4))
                return kInvalidParameter;
            found = all[0];
            break;
        case 1: // a source of a destination
            if (c.read32(at + 4) || c.read32(at + 8) + 1 >= all.size())
                return kInvalidParameter;
            found = all[c.read32(at + 8) + 1];
            break;
        case 2:
            found = lineById(c.read32(at + 12));
            break;
        case 3:
            for (const LineKind *k : all)
                if (k->component == c.read32(at + 24))
                    found = k;
            break;
        case 4:
            for (const LineKind *k : all)
                if (k->target && k->target == c.read32(at + 120))
                    found = k;
            break;
        default:
            return kInvalidFlag;
        }
        if (!found)
            return kInvalidLine;
        writeLine(c, at, *found);
        return kOk;
    }

    static void writeControl(Cpu &c, uint32_t at, const LineKind &k, bool mute) {
        std::fill_n(c.memory().data() + at, kControlSize, uint8_t(0));
        c.write32(at, kControlSize);
        c.write32(at + 4, controlId(k.line, mute));
        c.write32(at + 8, mute ? kMuteControl : kVolumeControl);
        c.write32(at + 12, mute ? 1 : 0); // MIXERCONTROL_CONTROLF_UNIFORM
        c.writeString(at + 20, mute ? "Mute" : "Volume", 16);
        c.writeString(at + 36, mute ? "Mute" : "Volume", 64);
        c.write32(at + 104, mute ? 1 : 0xffff);
        c.write32(at + 124, mute ? 0 : 0xffff); // steps
    }

    uint32_t lineControls(Cpu &c) const {
        // MIXERLINECONTROLS: its size, line, control (or kind), how many, the size of each, where.
        const uint32_t at = c.arg(1);
        if (!at || !c.valid(at, 24) || c.read32(at) < 24 || c.read32(at + 16) < kControlSize)
            return kInvalidParameter;
        if (const uint32_t error = check(c.arg(0), c.arg(2)))
            return error;
        const uint32_t each = c.read32(at + 16);
        const uint32_t to = c.read32(at + 20);
        const uint32_t which = c.read32(at + 8);
        const uint32_t query = c.arg(2) & 0xf;
        if (query > 2)
            return kInvalidFlag;
        if (!to || each > 0x1000 || !c.valid(to, query ? each : 2 * each))
            return kInvalidParameter;
        if (query == 1) {
            const LineKind *k = lineOfControl(which);
            if (!k)
                return kInvalidControl;
            writeControl(c, to, *k, which & 1);
            c.write32(at + 4, lineId(k->line));
            return kOk;
        }
        const LineKind *k = lineById(c.read32(at + 4));
        if (!k)
            return kInvalidLine;
        if (query == 0) {
            if (c.read32(at + 12) != 2)
                return kInvalidParameter;
            writeControl(c, to, *k, false);
            writeControl(c, to + each, *k, true);
            return kOk;
        }
        if (which != kVolumeControl && which != kMuteControl)
            return kInvalidControl;
        writeControl(c, to, *k, which == kMuteControl);
        return kOk;
    }

    const LineKind *lineOfControl(uint32_t control) const {
        for (const LineKind *k : all)
            if (uint32_t(k->line) == control / 2)
                return k;
        return nullptr;
    }

    uint32_t details(Cpu &c, bool set) const {
        // MIXERCONTROLDETAILS: its size, control, channels, items, the size of each value, where.
        const uint32_t at = c.arg(1);
        if (!at || !c.valid(at, 24) || c.read32(at) < 24)
            return kInvalidParameter;
        if (const uint32_t error = check(c.arg(0), c.arg(2)))
            return error;
        if (c.arg(2) & 0xf)
            return kNotSupported; // lists' names, or a driver's own window
        const uint32_t control = c.read32(at + 4);
        const LineKind *k = lineOfControl(control);
        if (!k)
            return kInvalidControl;
        const uint32_t channels = c.read32(at + 8);
        const uint32_t values = c.read32(at + 20);
        const bool mute = control & 1;
        // One value is both channels' together.
        if (c.read32(at + 16) != 4 || channels < 1 || channels > (mute ? 1u : 2u) || !values ||
            !c.valid(values, 4 * channels))
            return kInvalidParameter;
        const uint32_t first = c.read32(values);
        if (mute) {
            if (set)
                lines->setMuted(k->line, first != 0);
            else
                c.write32(values, lines->muted(k->line));
            return kOk;
        }
        if (set) {
            const uint32_t left = std::min(first, 0xffffu);
            const uint32_t right = channels > 1 ? std::min(c.read32(values + 4), 0xffffu) : left;
            lines->setVolume(k->line, left | right << 16);
            return kOk;
        }
        const uint32_t volume = lines->volume(k->line);
        const uint32_t left = volume & 0xffff;
        const uint32_t right = volume >> 16;
        c.write32(values, channels > 1 ? left : std::max(left, right));
        if (channels > 1)
            c.write32(values + 4, right);
        return kOk;
    }

    uint32_t openMixer(Cpu &c) {
        // mixerOpen(where, mixer, callback window, instance, flags)
        const uint32_t out = c.arg(0);
        auto mixer = std::make_shared<OpenMixer>();
        if (!mixer->callback.set(c.arg(4) & 0x70000, c.arg(2), c.arg(3)) ||
            (mixer->callback.kind && mixer->callback.kind != kWindowCallback))
            return kInvalidFlag;
        if (const uint32_t error = check(c.arg(1), c.arg(4)))
            return error;
        // Without anywhere to put the handle, it's to ask whether it would open.
        if (!out)
            return kOk;
        if (!c.valid(out, 4))
            return kInvalidParameter;
        const uint32_t handle = process.addHandle(mixer);
        open.emplace(handle, std::move(mixer));
        c.write32(out, handle);
        return kOk;
    }
};

MixerDevice::MixerDevice(Win32Process &process, std::shared_ptr<SoundLines> lines, const Card &card)
    : _s(std::make_unique<State>(process, std::move(lines), card)) {
    State *s = _s.get();
    const auto add = [&process](const char *name, int arguments, Cpu::Native function) {
        process.provideStdcall("WINMM.dll", name, arguments, std::move(function));
    };
    add("mixerGetNumDevs", 0, [s](Cpu &) { return s->present ? 1u : 0u; });
    add("mixerGetDevCapsA", 3, [s](Cpu &c) {
        constexpr uint32_t kSize = 48;
        if (const uint32_t error = s->check(c.arg(0), 0))
            return error;
        if (!c.arg(1) || c.arg(2) < kSize || !c.valid(c.arg(1), kSize))
            return kInvalidParameter;
        std::fill_n(c.memory().data() + c.arg(1), kSize, uint8_t(0));
        c.write32(c.arg(1) + 4, 0x0100);
        c.writeString(c.arg(1) + 8, "Reluva mixer", 32);
        c.write32(c.arg(1) + 44, 1); // destinations
        return kOk;
    });
    add("mixerOpen", 5, [s](Cpu &c) { return s->openMixer(c); });
    add("mixerClose", 1, [s](Cpu &c) {
        if (!s->open.erase(c.arg(0)))
            return kInvalidHandle;
        s->process.closeHandle(c.arg(0));
        return kOk;
    });
    add("mixerGetID", 3, [s](Cpu &c) { // of an object, where, flags
        if (!c.arg(1) || !c.valid(c.arg(1), 4))
            return kInvalidParameter;
        const uint32_t error = s->check(c.arg(0), c.arg(2));
        c.write32(c.arg(1), error ? 0xffffffff : 0);
        return error;
    });
    add("mixerGetLineInfoA", 3, [s](Cpu &c) { return s->lineInfo(c); });
    add("mixerGetLineControlsA", 3, [s](Cpu &c) { return s->lineControls(c); });
    add("mixerGetControlDetailsA", 3, [s](Cpu &c) { return s->details(c, false); });
    add("mixerSetControlDetails", 3, [s](Cpu &c) { return s->details(c, true); });
    add("mixerMessage", 4, [](Cpu &) { return kNotSupported; });
}

MixerDevice::~MixerDevice() = default;

} // namespace reluva::x86
