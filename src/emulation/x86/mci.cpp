// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MCI's commands as Microsoft's documentation describes them.

#include "emulation/x86/mci.h"

#include "audio/decode.h"
#include "common/text.h"
#include "emulation/x86/cdaudio.h"
#include "emulation/x86/mci_state.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::x86 {

using namespace mci;

namespace {

constexpr const char *kClass = "ReluvaMovie"; // the windows movies get of their own
constexpr uint32_t kNotifyMessage = 0x3b9;    // MM_MCINOTIFY
constexpr uint32_t kSuccessful = 1;
constexpr uint32_t kSuperseded = 2;
constexpr uint32_t kAborted = 4;

struct Kind {
    uint32_t kind;
    const char *name;
    const char *product;
};
constexpr Kind kKinds[] = {{kCdAudio, "cdaudio", "CD Audio"},
                           {kWaveAudio, "waveaudio", "Sound"},
                           {kSequencer, "sequencer", "MIDI Sequencer"},
                           {kDigitalVideo, "avivideo", "Video for Windows"}};

bool isSmpte(uint32_t format) {
    return format >= kSmpte24 && format <= kSmpte30Drop;
}
int smpteFrames(uint32_t format) {
    return format == kSmpte24 ? 24 : format == kSmpte25 ? 25 : 30;
}

} // namespace

double Mci::State::Device::length() const {
    if (wave)
        return double(wave->frames()) * 1000 / wave->rate;
    if (sequence)
        return sequence->lengthMs;
    return movie ? movie->frames() * movie->frameMs() : 0;
}

uint32_t Mci::State::kindNamed(const std::string &name) {
    for (const Kind &k : kKinds)
        if (text::toLower(name) == k.name)
            return k.kind;
    return text::toLower(name) == "digitalvideo" ? uint32_t(kDigitalVideo) : 0;
}

const char *Mci::State::kindName(uint32_t kind) {
    for (const Kind &k : kKinds)
        if (k.kind == kind)
            return k.name;
    return "other";
}

// The registry's "MCI Extensions" as Windows sets them up.
uint32_t Mci::State::kindOfFile(const std::string &file) {
    const size_t dot = file.rfind('.');
    const std::string extension = dot == std::string::npos ? "" : text::toLower(file.substr(dot + 1));
    if (extension == "wav")
        return kWaveAudio;
    if (extension == "mid" || extension == "rmi")
        return kSequencer;
    return extension == "avi" ? uint32_t(kDigitalVideo) : 0;
}

Mci::State::State(Win32Process &p, Machine m, std::shared_ptr<SoundLines> l)
    : process(p), machine(std::move(m)), lines(std::move(l)), thread(p, "MCI") {
    lines->onChange([this](SoundLines::Line, bool) {
        for (const auto &[id, d] : devices)
            applyVolume(*d);
    });
    thread.due = [this] {
        return std::any_of(devices.begin(), devices.end(), [this](const auto &d) { return due(*d.second); });
    };
    thread.work = [this](Cpu &c) {
        const std::map<uint32_t, DevicePtr> all = devices;
        for (const auto &[id, d] : all)
            update(c, d);
    };
}

Mci::State::DevicePtr Mci::State::find(const std::string &name) const {
    for (const auto &[id, d] : devices)
        if (text::toLower(d->alias) == text::toLower(name))
            return d;
    return nullptr;
}

double Mci::State::position(const Device &d) const {
    return d.playing ? std::min(d.at + now() - d.startedAt, d.to) : d.at;
}

bool Mci::State::ended(const Device &d) const {
    if (!d.playing)
        return true;
    if (d.kind == kCdAudio)
        return !machine.cd->playing();
    return now() - d.startedAt >= d.to - d.at;
}

bool Mci::State::due(const Device &d) const {
    if (!d.playing)
        return false;
    return ended(d) || (d.movie && int(position(d) / d.movie->frameMs()) > d.movie->shown() &&
                        d.movie->shown() + 1 < d.movie->frames());
}

// Brings a device up to the clock.
void Mci::State::update(Cpu &c, const DevicePtr &d) {
    if (!d->playing)
        return;
    if (d->movie)
        showMovie(*d, false);
    if (!ended(*d))
        return;
    if (d->repeats) {
        start(c, *d, 0, d->to);
        return;
    }
    stop(*d);
    notify(*d, kSuccessful);
    if (d->autoOpened)
        close(c, *d);
}

void Mci::State::notify(Device &d, uint32_t how) {
    if (const uint32_t window = std::exchange(d.notifies, 0))
        process.postMessage(window, kNotifyMessage, how, d.id);
}

uint32_t Mci::State::callUser(Cpu &c, const char *name, const std::vector<uint32_t> &arguments) const {
    uint32_t result = 0;
    if (Error error = c.call(process.provided("USER32.dll", name), arguments, result))
        c.abort(error.message);
    return result;
}

// --- opening and closing ---

uint32_t Mci::State::open(Cpu &c, uint32_t flags, uint32_t parms) {
    // MCI_OPEN_PARMS: window to notify, ID (given back), type, element,
    // alias; and for a movie, its window's style and parent.
    if (!c.valid(parms, 20))
        return kNullParameters;
    auto d = std::make_shared<Device>();
    const auto name = [&](uint32_t at) { return c.read32(parms + at) ? c.string(c.read32(parms + at)) : ""; };
    if (flags & kOpenElement)
        d->element = name(12);
    if ((flags & kOpenTypeId) == kOpenTypeId) {
        d->kind = c.read32(parms + 8) & 0xffff;
        if (std::none_of(std::begin(kKinds), std::end(kKinds), [&](const Kind &k) { return k.kind == d->kind; }))
            return kInvalidDeviceName;
    } else if (flags & kOpenType) {
        // The type may have the element behind it, or be a file itself.
        std::string type = name(8);
        if (const size_t mark = type.find('!'); mark != std::string::npos) {
            d->element = type.substr(mark + 1);
            type.resize(mark);
        }
        d->kind = kindNamed(type);
        if (!d->kind && d->element.empty()) {
            d->element = type;
            d->kind = kindOfFile(type);
        }
        if (!d->kind)
            return kInvalidDeviceName;
    } else {
        d->kind = kindOfFile(d->element);
        if (!d->kind)
            return d->element.empty() ? kInvalidDeviceName : kExtensionNotFound;
    }
    d->alias = flags & kOpenAlias ? name(16) : !d->element.empty() ? d->element : kindName(d->kind);
    if (flags & kOpenAlias && find(d->alias))
        return kDuplicateAlias;
    // The disc may be open more than once, shared or not: a program that
    // left it open is better off with its music.
    if (d->kind != kCdAudio && find(d->alias))
        return kDeviceOpen;
    if (const uint32_t error = load(*d))
        return error;
    d->id = 1;
    while (devices.count(d->id))
        ++d->id;
    if (d->movie)
        makeWindow(c, *d, flags & kOpenStyle && c.valid(parms, 28) ? c.read32(parms + 20) : 0xcf0000,
                   flags & kOpenParent && c.valid(parms, 28) ? c.read32(parms + 24) : 0);
    devices.emplace(d->id, d);
    c.write32(parms + 4, d->id);
    // The CD has nothing to do as it plays but what a play is to tell.
    if (d->kind != kCdAudio)
        thread.start(c);
    return kOk;
}

// What the device plays, read in.
uint32_t Mci::State::load(Device &d) const {
    if (d.kind == kCdAudio) {
        if (!machine.cd)
            return kInvalidDeviceName;
        machine.cd->open();
        return kOk;
    }
    if (d.kind == kWaveAudio && !machine.waveMixer)
        return kNoWaveDevice;
    if (d.kind == kSequencer && !machine.midiMixer)
        return kNoMidiDevice;
    d.mixer = d.kind == kSequencer ? machine.midiMixer : machine.waveMixer;
    if (d.element.empty())
        return kUnsupported; // a device with no file: only to record with
    std::vector<uint8_t> file;
    if (!readProgramFile(process, d.element, file))
        return kFileNotFound;
    if (d.kind == kWaveAudio) {
        auto wave = std::make_shared<audio::Sound>();
        if (audio::decodeSound(file, *wave) || wave->rate <= 0 || !wave->frames())
            return kInvalidFile;
        d.wave = std::move(wave);
    } else if (d.kind == kSequencer) {
        auto sequence = std::make_shared<audio::MidiSequence>();
        if (audio::readMidiFile(file, *sequence))
            return kInvalidFile;
        // The file decides: sixteenth notes, or its frames.
        const double perSecond = sequence->ticksPerQuarter ? 0 : 1000 / sequence->msPerTick;
        d.timeFormat = sequence->ticksPerQuarter           ? kSongPointer
                       : std::fmod(perSecond, 25) < 0.01   ? kSmpte25
                       : std::fmod(perSecond, 24) < 0.01   ? kSmpte24
                       : std::fmod(perSecond, 29.97) < 0.1 ? kSmpte30Drop
                                                           : kSmpte30;
        d.sequence = std::move(sequence);
    } else {
        d.movie = std::make_unique<AviMovie>();
        if (!d.movie->open(std::move(file)))
            return kInvalidFile;
        d.timeFormat = kFrames;
    }
    return kOk;
}

// A movie has a window of its own, shown once it plays, unless it's given another.
void Mci::State::makeWindow(Cpu &c, Device &d, uint32_t style, uint32_t parent) const {
    constexpr uint32_t kChild = 0x40000000;
    constexpr uint32_t kFrame = 0xc40000; // WS_CAPTION and WS_THICKFRAME
    const uint32_t name = process.memory().alloc(uint32_t(std::char_traits<char>::length(kClass)) + 1);
    c.writeString(name, kClass, uint32_t(std::char_traits<char>::length(kClass)) + 1);
    const auto width = uint32_t(d.movie->width());
    const auto height = uint32_t(d.movie->height());
    const uint32_t rect = process.memory().alloc(16);
    c.write32(rect + 8, width);
    c.write32(rect + 12, height);
    if (style & kFrame && !(style & kChild))
        callUser(c, "AdjustWindowRect", {rect, style, 0});
    const uint32_t w = c.read32(rect + 8) - c.read32(rect);
    const uint32_t h = c.read32(rect + 12) - c.read32(rect + 4);
    process.memory().free(rect);
    d.ownWindow = d.window = callUser(c, "CreateWindowExA", {0, name, name, style, 0, 0, w, h, parent, 0, 0, 0});
    process.memory().free(name);
}

void Mci::State::close(Cpu &c, Device &d) {
    stop(d);
    notify(d, kAborted);
    const uint32_t kind = d.kind;
    const uint32_t window = d.ownWindow;
    devices.erase(d.id);
    if (kind == kCdAudio &&
        std::none_of(devices.begin(), devices.end(), [](const auto &o) { return o.second->kind == kCdAudio; }))
        machine.cd->close();
    if (window && process.window(window))
        callUser(c, "DestroyWindow", {window});
}

// --- playing ---

void Mci::State::silence(Device &d) {
    if (d.output != audio::kNoSound)
        d.mixer->stop(d.output);
    d.output = audio::kNoSound;
}

void Mci::State::applyVolume(const Device &d) const {
    if (d.output != audio::kNoSound)
        lines->apply(*d.mixer, d.output, d.sequence ? SoundLines::kMidi : SoundLines::kWave,
                     d.audible ? d.volume / 1000.0 : 0);
}

void Mci::State::start(Cpu &c, Device &d, double from, double to) {
    silence(d);
    d.at = from;
    d.to = std::max(from, to);
    d.startedAt = now();
    d.playing = true;
    d.paused = false;
    if (d.sequence) {
        d.output = d.mixer->playOutput(std::make_shared<audio::MidiSong>(d.sequence, machine.instruments, from, d.to),
                                       audio::SoundType::kMusic);
    } else if (const std::shared_ptr<const audio::Sound> sound = d.movie ? d.movie->sound() : d.wave;
               sound && d.mixer) {
        const size_t first = std::min(size_t(from * sound->rate / 1000), sound->frames());
        const size_t last = std::min(size_t(std::ceil(d.to * sound->rate / 1000)), sound->frames());
        if (last > first) {
            auto part = std::make_shared<audio::Sound>();
            part->rate = sound->rate;
            part->channels = sound->channels;
            const auto channels = std::ptrdiff_t(sound->channels);
            part->samples.assign(sound->samples.begin() + std::ptrdiff_t(first) * channels,
                                 sound->samples.begin() + std::ptrdiff_t(last) * channels);
            d.output = d.mixer->play(std::move(part), audio::SoundType::kEffects);
        }
    }
    applyVolume(d);
    if (!d.movie)
        return;
    if (d.window && d.window == d.ownWindow)
        callUser(c, "ShowWindow", {d.window, 5}); // SW_SHOW
    showMovie(d, true);
}

void Mci::State::stop(Device &d) {
    d.at = position(d);
    d.playing = false;
    silence(d);
}

void Mci::State::showMovie(Device &d, bool always) const {
    const bool changed = d.movie->show(int(position(d) / d.movie->frameMs() + 1e-6));
    if ((!changed && !always) || !d.window)
        return;
    if (d.destination) {
        d.movie->draw(process, d.window, *d.destination);
    } else if (d.window == d.ownWindow) {
        // Its own window's picture is as large as the window has been made.
        const auto area = process.clientArea(d.window);
        d.movie->draw(process, d.window,
                      area ? std::array{0, 0, (*area)[2], (*area)[3]}
                           : std::array{0, 0, d.movie->width(), d.movie->height()});
    } else {
        d.movie->draw(process, d.window);
    }
}

void Mci::State::repaint(uint32_t window) const {
    for (const auto &[id, d] : devices)
        if (d->movie && d->ownWindow == window)
            showMovie(*d, true);
}

uint32_t Mci::State::play(Cpu &c, const DevicePtr &d, uint32_t flags, uint32_t parms) {
    // MCI_PLAY_PARMS: window to notify, from, to.
    if (flags & (kNotify | kFrom | kTo) && !c.valid(parms, flags & (kFrom | kTo) ? 12 : 4))
        return kNullParameters;
    const bool was = d->playing;
    if (d->kind == kCdAudio) {
        if (const uint32_t error = machine.cd->command(c, kPlay, flags, parms))
            return error;
        if (was)
            notify(*d, kAborted);
        d->playing = true;
    } else {
        if (flags & kPlayReverse)
            return kUnsupported;
        const double length = d->length();
        double from = position(*d);
        // A movie that has ended starts again; a sound has nothing left.
        if (d->movie && from >= length)
            from = 0;
        if (flags & kFrom)
            from = fromUnits(*d, c.read32(parms + 4));
        double to = length;
        if (flags & kTo)
            to = fromUnits(*d, c.read32(parms + 8));
        if (from > length + 0.5 || to > length + 0.5 || to < from)
            return kOutOfRange;
        // Going on to the same end, what was waited for may still come.
        if (was && to == d->to) {
            if (flags & kNotify)
                notify(*d, kSuperseded);
        } else {
            notify(*d, kAborted);
        }
        d->repeats = flags & kPlayRepeat;
        start(c, *d, from, to);
    }
    if (flags & kNotify) {
        d->notifies = c.read32(parms);
        thread.start(c);
    }
    if (flags & kWait && !d->repeats && process.currentThread()) {
        if (!process.wait([this, d] { return ended(*d); }, 0xffffffff)) {
            c.abort("ended while MCI played");
            return kOk;
        }
        update(c, d);
    }
    return kOk;
}

uint32_t Mci::State::seek(Cpu &c, Device &d, uint32_t flags, uint32_t parms) {
    double to = 0;
    if (flags & kSeekToEnd) {
        to = d.length();
    } else if (!(flags & kSeekToStart)) {
        if (!(flags & kTo) || !c.valid(parms, 8))
            return kMissingParameter;
        to = fromUnits(d, c.read32(parms + 4));
        if (to > d.length() + 0.5)
            return kOutOfRange;
    }
    stop(d);
    notify(d, kAborted);
    d.paused = false;
    d.at = to;
    if (d.movie)
        showMovie(d, false);
    return kOk;
}

// --- asking and setting ---

bool Mci::State::takesFormat(const Device &d, uint32_t format) {
    if (format == kMilliseconds)
        return true;
    if (d.wave)
        return format == kBytes || format == kSamples;
    if (d.sequence)
        return isSmpte(format) || (format == kSongPointer && d.sequence->ticksPerQuarter);
    return format == kFrames;
}

uint32_t Mci::State::toUnits(const Device &d, double ms) {
    constexpr double kEdge = 1e-6; // a whole number of units that came out just short
    if (d.timeFormat == kSamples || d.timeFormat == kBytes) {
        const double frame = d.timeFormat == kBytes ? d.wave->channels * d.wave->sourceBits / 8.0 : 1;
        return uint32_t(std::floor(ms * d.wave->rate / 1000 + kEdge) * frame);
    }
    if (d.timeFormat == kFrames)
        return uint32_t(ms / d.movie->frameMs() + kEdge);
    if (d.timeFormat == kSongPointer)
        return uint32_t(d.sequence->tickAt(ms) * 4 / d.sequence->ticksPerQuarter + kEdge);
    if (isSmpte(d.timeFormat)) {
        const auto seconds = uint32_t(ms / 1000 + kEdge);
        const auto frames = uint32_t((ms / 1000 - seconds) * smpteFrames(d.timeFormat) + kEdge);
        return (seconds / 3600 & 0xff) | (seconds / 60 % 60) << 8 | (seconds % 60) << 16 | frames << 24;
    }
    return uint32_t(ms + kEdge);
}

double Mci::State::fromUnits(const Device &d, uint32_t value) {
    if (d.timeFormat == kSamples)
        return value * 1000.0 / d.wave->rate;
    if (d.timeFormat == kBytes)
        return value * 8000.0 / (d.wave->channels * d.wave->sourceBits) / d.wave->rate;
    if (d.timeFormat == kFrames)
        return value * d.movie->frameMs();
    if (d.timeFormat == kSongPointer)
        return d.sequence->msAt(value * double(d.sequence->ticksPerQuarter) / 4);
    if (isSmpte(d.timeFormat))
        return ((value & 0xff) * 3600 + (value >> 8 & 0xff) * 60 + (value >> 16 & 0xff)) * 1000.0 +
               (value >> 24) * 1000.0 / smpteFrames(d.timeFormat);
    return value;
}

uint32_t Mci::State::set(Cpu &c, Device &d, uint32_t flags, uint32_t parms) const {
    // MCI_SET_PARMS: window to notify, time format, channel.
    if (flags & (kSetDoorOpen | kSetDoorClosed))
        return kUnsupported;
    if (flags & (kSetTimeFormat | kSetAudioChannel) && !c.valid(parms, 12))
        return kNullParameters;
    if (flags & kSetTimeFormat) {
        const uint32_t format = c.read32(parms + 4);
        if (!takesFormat(d, format))
            return kBadTimeFormat;
        d.timeFormat = format;
    }
    // Both channels go together: one alone stays as it is.
    if (flags & kSetAudioChannel && c.read32(parms + 8) == 0) {
        d.audible = !(flags & kSetOff);
        applyVolume(d);
    }
    return kOk;
}

// The items that are the kind's own.
std::optional<uint32_t> Mci::State::ownStatus(const Device &d, uint32_t item, double ms) {
    if (d.wave) {
        const auto channels = uint32_t(d.wave->channels);
        const auto rate = uint32_t(d.wave->rate);
        const auto bits = uint32_t(d.wave->sourceBits);
        switch (item) {
        case kWaveFormatTag:
            return uint32_t(d.wave->format);
        case kWaveChannels:
            return channels;
        case kWaveSamplesPerSecond:
            return rate;
        case kWaveBytesPerSecond:
            return rate * channels * bits / 8;
        case kWaveBlockAlign:
            return channels * bits / 8;
        case kWaveBitsPerSample:
            return bits;
        default:
            return std::nullopt;
        }
    }
    if (d.sequence) {
        const bool quarters = d.sequence->ticksPerQuarter > 0;
        if (item == kSequenceTempo) {
            if (!quarters)
                return uint32_t(std::lround(1000 / d.sequence->msPerTick));
            const double tick = std::floor(d.sequence->tickAt(ms));
            const double beat = (d.sequence->msAt(tick + 1) - d.sequence->msAt(tick)) * d.sequence->ticksPerQuarter;
            return uint32_t(std::lround(60000 / std::max(beat, 1e-3)));
        }
        if (item == kSequencePort)
            return 0u;
        constexpr uint32_t kDivision = 1216; // MCI_SEQ_DIV_PPQN, then SMPTE's 24, 25, 30 drop and 30
        if (item == kSequenceDivision)
            return kDivision + (quarters                       ? 0u
                                : d.timeFormat == kSmpte24     ? 1u
                                : d.timeFormat == kSmpte25     ? 2u
                                : d.timeFormat == kSmpte30Drop ? 3u
                                                               : 4u);
        return std::nullopt;
    }
    switch (item) {
    case kMovieWindow:
        return d.window;
    case kMovieFrameRate:
        return uint32_t(std::lround(1e6 / d.movie->frameMs())); // frames in a thousand seconds
    case kMovieVolume:
        return uint32_t(d.volume);
    default:
        return std::nullopt;
    }
}

uint32_t Mci::State::status(Cpu &c, Device &d, uint32_t flags, uint32_t parms) const {
    // MCI_STATUS_PARMS: window to notify, what's answered, item, track.
    if (!c.valid(parms, 16))
        return kNullParameters;
    if (!(flags & kItem))
        return kMissingParameter;
    if (flags & kTrack && c.read32(parms + 12) != 1)
        return kOutOfRange;
    const uint32_t item = c.read32(parms + 8);
    uint32_t answer = 0;
    switch (item) {
    case kItemLength:
        answer = toUnits(d, d.length());
        break;
    case kItemPosition:
        answer = flags & (kStatusStart | kTrack) ? 0 : toUnits(d, position(d));
        break;
    case kItemTracks:
    case kItemCurrentTrack:
    case kItemMediaPresent:
    case kItemReady:
        answer = 1;
        break;
    case kItemMode:
        answer = d.playing && !ended(d) ? kModePlay : d.paused ? kModePause : kModeStop;
        break;
    case kItemTimeFormat:
        answer = d.timeFormat;
        break;
    default:
        if (const auto own = ownStatus(d, item, position(d)))
            answer = *own;
        else
            return kUnsupported;
    }
    c.write32(parms + 4, answer);
    return kOk;
}

uint32_t Mci::State::capability(Cpu &c, const Device &d, uint32_t flags, uint32_t parms) const {
    // MCI_GETDEVCAPS_PARMS: window to notify, what's answered, item.
    if (!c.valid(parms, 12))
        return kNullParameters;
    if (!(flags & kItem))
        return kMissingParameter;
    const bool cd = d.kind == kCdAudio;
    uint32_t answer = 0;
    switch (c.read32(parms + 8)) {
    case 1: // can record
    case 9: // can save
        break;
    case 2: // has audio
    case 8: // can play
        answer = 1;
        break;
    case 3: // has video
        answer = d.kind == kDigitalVideo;
        break;
    case 4: // device type
        answer = d.kind;
        break;
    case 5: // uses files
    case 6: // compound device
        answer = !cd;
        break;
    case 7: // can eject
        answer = cd;
        break;
    default:
        return kUnsupported;
    }
    c.write32(parms + 4, answer);
    return kOk;
}

uint32_t Mci::State::info(Cpu &c, const Device &d, uint32_t flags, uint32_t parms) const {
    // MCI_INFO_PARMS: window to notify, where the text goes, its size.
    if (!c.valid(parms, 12) || !c.valid(c.read32(parms + 4), c.read32(parms + 8)))
        return kNullParameters;
    std::string answer;
    if (flags & kInfoFile && d.kind != kCdAudio)
        answer = process.fullPath(d.element);
    else if (flags & kInfoProduct)
        answer = std::find_if(std::begin(kKinds), std::end(kKinds), [&](const Kind &k) {
                     return k.kind == d.kind;
                 })->product;
    else
        return kUnsupported;
    if (c.read32(parms + 8))
        c.writeString(c.read32(parms + 4), answer, c.read32(parms + 8));
    return kOk;
}

uint32_t Mci::State::systemInfo(Cpu &c, uint32_t id, uint32_t flags, uint32_t parms) const {
    // MCI_SYSINFO_PARMS: window to notify, where the answer goes, its size,
    // a number from 1, a kind of device (0 with every ID: any).
    if (!c.valid(parms, 20) || !c.valid(c.read32(parms + 4), c.read32(parms + 8)))
        return kNullParameters;
    const uint32_t kind = id == kAll ? 0 : c.read32(parms + 16) & 0xffff;
    std::vector<std::string> names;
    if (flags & kSysInfoOpen) {
        for (const auto &[number, d] : devices)
            if (!kind || d->kind == kind)
                names.push_back(d->alias);
    } else {
        for (const Kind &k : kKinds) {
            const bool there = k.kind == kCdAudio     ? machine.cd != nullptr
                               : k.kind == kWaveAudio ? machine.waveMixer != nullptr
                               : k.kind == kSequencer ? machine.midiMixer != nullptr
                                                      : true;
            if (there && (!kind || k.kind == kind))
                names.emplace_back(k.name);
        }
    }
    const uint32_t out = c.read32(parms + 4);
    if (flags & kSysInfoQuantity) {
        if (c.read32(parms + 8) < 4)
            return kNullParameters;
        c.write32(out, uint32_t(names.size()));
        return kOk;
    }
    const uint32_t number = c.read32(parms + 12);
    if (!(flags & kSysInfoName) || number < 1 || number > names.size())
        return kOutOfRange;
    if (c.read32(parms + 8))
        c.writeString(out, names[number - 1], c.read32(parms + 8));
    return kOk;
}

// --- commands ---

uint32_t Mci::State::commandMovie(Cpu &c, Device &d, uint32_t message, uint32_t flags, uint32_t parms) const {
    switch (message) {
    case kWindow: { // window to notify, handle, how to show it, title
        if (!c.valid(parms, 16))
            return kNullParameters;
        if (flags & kWindowHandle) {
            const uint32_t given = c.read32(parms + 4);
            d.window = given ? given : d.ownWindow;
            if (given && d.ownWindow)
                callUser(c, "ShowWindow", {d.ownWindow, 0}); // SW_HIDE
            showMovie(d, true);
        }
        if (flags & kWindowState)
            callUser(c, "ShowWindow", {d.window, c.read32(parms + 8)});
        if (flags & kWindowText)
            callUser(c, "SetWindowTextA", {d.window, c.read32(parms + 12)});
        return kOk;
    }
    case kPut: { // window to notify, and left, top, width, height
        std::optional<std::array<int, 4>> place;
        if (flags & kRect) {
            if (!c.valid(parms, 20))
                return kNullParameters;
            place = {int(c.read32(parms + 4)), int(c.read32(parms + 8)), int(c.read32(parms + 12)),
                     int(c.read32(parms + 16))};
        }
        if (flags & kSource)
            return place ? kUnsupported : kOk;
        if (flags & kOwnWindow) {
            if (place)
                process.moveWindow(d.window, (*place)[0], (*place)[1], (*place)[2], (*place)[3]);
        } else {
            d.destination = place;
        }
        showMovie(d, true);
        return kOk;
    }
    case kWhere: {
        if (!c.valid(parms, 20))
            return kNullParameters;
        std::array<int, 4> place = {0, 0, d.movie->width(), d.movie->height()};
        if (flags & kOwnWindow) {
            const Win32Process::Window *w = process.window(d.window);
            if (!w)
                return kUnsupported;
            place = {w->x, w->y, w->width, w->height};
        } else if (flags & kDestination && d.destination) {
            place = *d.destination;
        }
        for (uint32_t i = 0; i < 4; ++i)
            c.write32(parms + 4 + 4 * i, uint32_t(place[i]));
        return kOk;
    }
    case kStep: { // window to notify, frames
        const int frames = flags & kStepFrames && c.valid(parms, 8) ? int(c.read32(parms + 4)) : 1;
        const double to = d.at + (flags & kStepReverse ? -frames : frames) * d.movie->frameMs();
        if (to < 0 || to > d.length())
            return kOutOfRange;
        d.at = to;
        showMovie(d, false);
        return kOk;
    }
    case kUpdate:
        showMovie(d, true);
        return kOk;
    case kRealize:
        return kOk;
    default:
        return kUnsupported;
    }
}

uint32_t Mci::State::commandMedia(Cpu &c, const DevicePtr &d, uint32_t message, uint32_t flags, uint32_t parms) {
    switch (message) {
    case kSeek:
        return seek(c, *d, flags, parms);
    case kStop:
        stop(*d);
        notify(*d, kAborted);
        d->paused = false;
        return kOk;
    case kPause:
        if (d->playing) {
            stop(*d);
            d->paused = true;
        }
        return kOk;
    case kResume:
        if (d->paused)
            start(c, *d, d->at, d->to);
        return kOk;
    case kSet:
        return set(c, *d, flags, parms);
    case kStatus:
        return status(c, *d, flags, parms);
    case kCue:
        return kOk;
    case kSetAudio: { // window to notify, item, value
        constexpr uint32_t kVolumeItem = 0x4002;
        if (flags & (kSetOn | kSetOff))
            d->audible = !(flags & kSetOff);
        if (flags & kAudioItem) {
            if (!c.valid(parms, 12) || c.read32(parms + 4) != kVolumeItem || !(flags & kAudioValue))
                return kUnsupported;
            d->volume = int(std::min(c.read32(parms + 8), 1000u));
        }
        applyVolume(*d);
        return kOk;
    }
    case kStep:
        stop(*d);
        [[fallthrough]];
    default:
        return d->movie ? commandMovie(c, *d, message, flags, parms) : kUnsupported;
    }
}

uint32_t Mci::State::command(Cpu &c, uint32_t id, uint32_t message, uint32_t flags, uint32_t parms) {
    thread.work(c);
    if (message == kOpen) {
        const uint32_t error = open(c, flags, parms);
        if (!error && flags & kNotify)
            process.postMessage(c.read32(parms), kNotifyMessage, kSuccessful, c.read32(parms + 4));
        return error;
    }
    if (message == kSysInfo)
        return systemInfo(c, id, flags, parms);
    if (id == kAll) {
        if (message != kClose && message != kStop && message != kPause && message != kResume)
            return kUnsupported;
        uint32_t error = kOk;
        const std::map<uint32_t, DevicePtr> all = devices;
        for (const auto &[each, d] : all)
            if (const uint32_t e = command(c, each, message, flags, parms); !error)
                error = e;
        return error;
    }
    const auto found = devices.find(id);
    if (found == devices.end())
        return kInvalidDeviceId;
    const DevicePtr d = found->second;
    if (message == kPlay)
        return play(c, d, flags, parms);
    uint32_t error = kOk;
    if (message == kClose) {
        close(c, *d);
    } else if (message == kGetDevCaps) {
        error = capability(c, *d, flags, parms);
    } else if (message == kInfo) {
        error = info(c, *d, flags, parms);
    } else if (d->kind == kCdAudio) {
        error = machine.cd->command(c, message, flags, parms);
        d->playing = d->playing && machine.cd->playing();
        if (!error && (message == kStop || message == kSeek)) {
            d->playing = false;
            notify(*d, kAborted);
        }
        // A pause keeps what a play is to tell for when it has gone on to its end.
        if (!error && message == kResume)
            d->playing = machine.cd->playing();
    } else {
        error = commandMedia(c, d, message, flags, parms);
    }
    if (!error && flags & kNotify && c.valid(parms, 4))
        process.postMessage(c.read32(parms), kNotifyMessage, kSuccessful, id);
    return error;
}

Mci::Mci(Win32Process &process, Machine machine, std::shared_ptr<SoundLines> lines)
    : _s(std::make_unique<State>(process, std::move(machine), orOwnLines(std::move(lines)))) {
    State *s = _s.get();
    const auto add = [&process](const char *name, int arguments, std::function<uint32_t(Cpu &)> function) {
        process.provideStdcall("WINMM.dll", name, arguments, std::move(function));
    };
    // mciSendCommandA(device, message, flags, parameters)
    add("mciSendCommandA", 4, [s](Cpu &c) { return s->command(c, c.arg(0), c.arg(1) & 0xffff, c.arg(2), c.arg(3)); });
    // mciSendStringA(command, answer, its size, window to notify)
    add("mciSendStringA", 4, [s](Cpu &c) {
        std::string answer;
        const uint32_t error = c.arg(0) ? s->text(c, c.string(c.arg(0)), c.arg(3), answer) : uint32_t(kMissingCommand);
        if (c.arg(1) && c.arg(2) && c.valid(c.arg(1), c.arg(2)))
            c.writeString(c.arg(1), answer, c.arg(2));
        return error;
    });
    // mciExecute(command): a message box says what went wrong.
    add("mciExecute", 1, [s](Cpu &c) {
        std::string answer;
        const uint32_t error = s->text(c, c.string(c.arg(0)), 0, answer);
        if (error && s->process.messageBox)
            s->process.messageBox("MCI", c.string(c.arg(0)) + "\n" + State::errorText(error));
        return uint32_t(!error);
    });
    add("mciGetDeviceIDA", 1, [s](Cpu &c) {
        const State::DevicePtr d = s->find(c.string(c.arg(0)));
        return d ? d->id : 0;
    });
    add("mciGetErrorStringA", 3, [](Cpu &c) {
        const char *said = State::errorText(c.arg(0) & 0xffff);
        if (!said || !c.arg(1) || !c.arg(2) || !c.valid(c.arg(1), c.arg(2)))
            return 0u;
        c.writeString(c.arg(1), said, c.arg(2));
        return 1u;
    });
    // A movie's own window: its picture is drawn again when it's uncovered.
    const uint32_t defaultProc = process.provided("USER32.dll", "DefWindowProcA");
    add("ReluvaMovieProc", 4, [s, defaultProc](Cpu &c) {
        constexpr uint32_t kPaint = 0xf; // WM_PAINT
        const uint32_t window = c.arg(0);
        const uint32_t message = c.arg(1);
        uint32_t result = 0;
        if (Error error = c.call(defaultProc, {window, message, c.arg(2), c.arg(3)}, result))
            c.abort(error.message);
        if (message == kPaint)
            s->repaint(window);
        return result;
    });
    process.registerWindowClass(kClass, process.provided("WINMM.dll", "ReluvaMovieProc"));
}

Mci::~Mci() {
    for (const auto &[id, d] : _s->devices)
        if (d->output != audio::kNoSound)
            d->mixer->stop(d->output);
}

} // namespace reluva::x86
