// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MCI's command strings, as Microsoft's documentation of them has it: each
// is made into the command it stands for.

#include "common/text.h"
#include "emulation/x86/mci_state.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace reluva::x86 {

using namespace mci;

namespace {

// A command's words; one in quotes may hold spaces.
class Words {
public:
    explicit Words(const std::string &line) {
        size_t at = 0;
        while (true) {
            at = line.find_first_not_of(" \t\r\n", at);
            if (at == std::string::npos)
                return;
            const bool quoted = line[at] == '"';
            const size_t from = quoted ? at + 1 : at;
            const size_t end = std::min(line.find_first_of(quoted ? "\"" : " \t\r\n", from), line.size());
            _words.push_back(line.substr(from, end - from));
            at = quoted ? end + 1 : end;
            if (at >= line.size())
                return;
        }
    }
    bool done() const { return _at >= _words.size(); }
    std::string next() { return done() ? std::string() : _words[_at++]; }
    // Takes these words ("time format") if they come next, in any case.
    bool take(std::string_view phrase) {
        const std::vector<std::string> wanted = text::split(phrase, ' ');
        if (_at + wanted.size() > _words.size())
            return false;
        for (size_t i = 0; i < wanted.size(); ++i)
            if (!text::equalsIgnoreCase(_words[_at + i], wanted[i]))
                return false;
        _at += wanted.size();
        return true;
    }
    // Takes "wait", "notify" and the like from wherever they stand after here.
    bool takeAnywhere(std::string_view word) {
        for (size_t i = _at; i < _words.size(); ++i)
            if (text::equalsIgnoreCase(_words[i], word)) {
                _words.erase(_words.begin() + std::ptrdiff_t(i));
                return true;
            }
        return false;
    }

private:
    std::vector<std::string> _words;
    size_t _at = 0;
};

// A number, or parts between colons, the first in the lowest byte ("2:0:30:0").
bool readValue(const std::string &word, uint32_t &out) {
    out = 0;
    const std::vector<std::string> parts = text::split(word, ':');
    if (word.empty() || parts.size() > 4)
        return false;
    for (size_t i = 0; i < parts.size(); ++i) {
        uint32_t part = 0;
        const char *end = parts[i].data() + parts[i].size();
        const auto [stopped, error] = std::from_chars(parts[i].data(), end, part);
        if (error != std::errc() || stopped != end || (parts.size() > 1 && part > 0xff))
            return false;
        out |= part << (8 * i);
    }
    return true;
}

// `count` bytes, the lowest first, as "02:00:30".
std::string colons(uint32_t value, int count) {
    std::string out;
    for (int i = 0; i < count; ++i)
        out += text::format(i ? ":%02u" : "%02u", unsigned(value >> (8 * i) & 0xff));
    return out;
}

constexpr std::pair<const char *, uint32_t> kFormats[] = {
    {"milliseconds", kMilliseconds},
    {"ms", kMilliseconds},
    {"hms", kHms},
    {"msf", kMsf},
    {"tmsf", kTmsf},
    {"frames", kFrames},
    {"bytes", kBytes},
    {"samples", kSamples},
    {"song pointer", kSongPointer},
    {"smpte 24", kSmpte24},
    {"smpte 25", kSmpte25},
    {"smpte 30 drop", kSmpte30Drop},
    {"smpte 30", kSmpte30},
};

// How a number answered is put in words.
enum class Answer { kNumber, kTruth, kMode, kFormat, kPlace, kLength, kTrackType, kDivision, kKind };

std::string answerText(Answer how, uint32_t value, uint32_t format) {
    switch (how) {
    case Answer::kTruth:
        return value ? "true" : "false";
    case Answer::kMode:
        return value == kModePlay    ? "playing"
               : value == kModePause ? "paused"
               : value == kModeStop  ? "stopped"
                                     : "not ready";
    case Answer::kFormat:
        for (const auto &[name, number] : kFormats)
            if (number == value)
                return name;
        break;
    case Answer::kPlace:
    case Answer::kLength:
        if (format == kTmsf && how == Answer::kPlace)
            return colons(value, 4);
        if (format == kMsf || format == kTmsf)
            return colons(value, 3);
        if (format >= kSmpte24 && format <= kSmpte30Drop)
            return colons(value, 4);
        break;
    case Answer::kTrackType:
        return value == 0x440 ? "audio" : "other"; // MCI_CDA_TRACK_AUDIO
    case Answer::kDivision: {
        constexpr const char *kNames[] = {"PPQN", "SMPTE 24 frame", "SMPTE 25 frame", "SMPTE 30 drop frame",
                                          "SMPTE 30 frame"};
        const uint32_t first = 1216; // MCI_SEQ_DIV_PPQN
        return value >= first && value < first + std::size(kNames) ? kNames[value - first] : "";
    }
    case Answer::kKind:
        return value == kCdAudio     ? "cdaudio"
               : value == kWaveAudio ? "waveaudio"
               : value == kSequencer ? "sequencer"
                                     : "digitalvideo";
    default:
        break;
    }
    return std::to_string(value);
}

struct Item {
    const char *name;
    uint32_t kind; // the only kind of device that has it; 0 for all
    uint32_t item;
    Answer answer;
};
constexpr Item kStatusItems[] = {
    {"length", 0, kItemLength, Answer::kLength},
    {"position", 0, kItemPosition, Answer::kPlace},
    {"number of tracks", 0, kItemTracks, Answer::kNumber},
    {"mode", 0, kItemMode, Answer::kMode},
    {"media present", 0, kItemMediaPresent, Answer::kTruth},
    {"time format", 0, kItemTimeFormat, Answer::kFormat},
    {"ready", 0, kItemReady, Answer::kTruth},
    {"current track", 0, kItemCurrentTrack, Answer::kNumber},
    {"type", kCdAudio, kItemTrackType, Answer::kTrackType},
    {"format tag", kWaveAudio, kWaveFormatTag, Answer::kNumber},
    {"channels", kWaveAudio, kWaveChannels, Answer::kNumber},
    {"samplespersec", kWaveAudio, kWaveSamplesPerSecond, Answer::kNumber},
    {"bytespersec", kWaveAudio, kWaveBytesPerSecond, Answer::kNumber},
    {"alignment", kWaveAudio, kWaveBlockAlign, Answer::kNumber},
    {"bitspersample", kWaveAudio, kWaveBitsPerSample, Answer::kNumber},
    {"tempo", kSequencer, kSequenceTempo, Answer::kNumber},
    {"port", kSequencer, kSequencePort, Answer::kNumber},
    {"division type", kSequencer, kSequenceDivision, Answer::kDivision},
    {"window handle", kDigitalVideo, kMovieWindow, Answer::kNumber},
    {"nominal frame rate", kDigitalVideo, kMovieFrameRate, Answer::kNumber},
    {"volume", kDigitalVideo, kMovieVolume, Answer::kNumber},
};
constexpr Item kCapabilities[] = {
    {"can record", 0, 1, Answer::kTruth}, {"has audio", 0, 2, Answer::kTruth},
    {"has video", 0, 3, Answer::kTruth},  {"device type", 0, 4, Answer::kKind},
    {"uses files", 0, 5, Answer::kTruth}, {"compound device", 0, 6, Answer::kTruth},
    {"can eject", 0, 7, Answer::kTruth},  {"can play", 0, 8, Answer::kTruth},
    {"can save", 0, 9, Answer::kTruth},
};

constexpr std::pair<const char *, uint32_t> kCommands[] = {
    {"open", kOpen},   {"close", kClose},     {"play", kPlay},       {"seek", kSeek},
    {"stop", kStop},   {"pause", kPause},     {"info", kInfo},       {"capability", kGetDevCaps},
    {"set", kSet},     {"step", kStep},       {"sysinfo", kSysInfo}, {"status", kStatus},
    {"cue", kCue},     {"realize", kRealize}, {"window", kWindow},   {"put", kPut},
    {"where", kWhere}, {"update", kUpdate},   {"resume", kResume},   {"setaudio", kSetAudio},
};

// A command's parameters in the program's memory, freed with this.
class Parameters {
public:
    Parameters(Win32Process &process, Cpu &cpu) : _process(process), _cpu(cpu) { _at = block(kSize); }
    ~Parameters() {
        for (const uint32_t b : _blocks)
            _process.memory().free(b);
    }
    Parameters(const Parameters &) = delete;
    Parameters &operator=(const Parameters &) = delete;

    uint32_t address() const { return _at; }
    void set(uint32_t offset, uint32_t value) { _cpu.write32(_at + offset, value); }
    void set(uint32_t offset, const std::string &value) {
        const uint32_t to = block(uint32_t(value.size()) + 1);
        _cpu.writeString(to, value, uint32_t(value.size()) + 1);
        set(offset, to);
    }
    uint32_t get(uint32_t offset) const { return _cpu.read32(_at + offset); }
    uint32_t block(uint32_t size) {
        _blocks.push_back(_process.memory().alloc(size));
        for (uint32_t i = 0; i < size; ++i)
            _cpu.memory().data()[_blocks.back() + i] = 0;
        return _blocks.back();
    }

private:
    static constexpr uint32_t kSize = 32;
    Win32Process &_process;
    Cpu &_cpu;
    std::vector<uint32_t> _blocks;
    uint32_t _at;
};

// What follows a command's device, read into its flags and parameters.
struct Command {
    Words &words;
    Parameters &p;
    uint32_t kind; // the device's
    uint32_t flags = 0;
    Answer answer = Answer::kNumber;

    uint32_t value(uint32_t offset, uint32_t flag) {
        uint32_t v = 0;
        if (words.done())
            return kMissingParameter;
        if (!readValue(words.next(), v))
            return kBadInteger;
        p.set(offset, v);
        flags |= flag;
        return kOk;
    }

    uint32_t open(const std::string &name) {
        std::string type;
        std::string element = name;
        while (!words.done()) {
            if (words.take("type")) {
                type = words.next();
            } else if (words.take("alias")) {
                p.set(16, words.next());
                flags |= kOpenAlias;
            } else if (words.take("shareable") || words.take("sharable")) {
                flags |= kOpenShareable;
            } else if (words.take("parent")) {
                if (const uint32_t error = value(24, kOpenParent))
                    return error;
            } else if (words.take("style")) {
                constexpr uint32_t kChild = 0x40000000;
                constexpr uint32_t kPopup = 0x80000000;
                if (words.take("child"))
                    p.set(20, kChild);
                else if (words.take("popup"))
                    p.set(20, kPopup);
                else if (!words.take("overlapped"))
                    if (const uint32_t error = value(20, 0))
                        return error;
                flags |= kOpenStyle;
            } else if (words.take("buffer")) {
                words.next();
            } else {
                return kUnrecognizedKeyword;
            }
        }
        const bool typed = !type.empty();
        if (!typed && (Mci::State::kindNamed(name) || name.find('!') != std::string::npos))
            std::swap(type, element);
        if (!type.empty()) {
            p.set(8, type);
            flags |= kOpenType;
        }
        if (!element.empty() && !(typed && text::equalsIgnoreCase(element, "new"))) {
            p.set(12, element);
            flags |= kOpenElement;
        }
        return kOk;
    }

    uint32_t play() {
        while (!words.done()) {
            uint32_t error = kOk;
            if (words.take("from"))
                error = value(4, kFrom);
            else if (words.take("to"))
                error = value(8, kTo);
            else if (words.take("repeat"))
                flags |= kPlayRepeat;
            else if (words.take("reverse"))
                flags |= kPlayReverse;
            else if (!words.take("window") && !words.take("fullscreen"))
                error = kUnrecognizedKeyword;
            if (error)
                return error;
        }
        return kOk;
    }

    uint32_t seek() {
        if (!words.take("to"))
            return kMissingParameter;
        if (words.take("start"))
            flags |= kSeekToStart;
        else if (words.take("end"))
            flags |= kSeekToEnd;
        else
            return value(4, kTo);
        return kOk;
    }

    uint32_t set() {
        while (!words.done()) {
            if (words.take("time format")) {
                const auto *format = std::find_if(std::begin(kFormats), std::end(kFormats),
                                                  [this](const auto &f) { return words.take(f.first); });
                if (format == std::end(kFormats))
                    return kBadTimeFormat;
                p.set(4, format->second);
                flags |= kSetTimeFormat;
            } else if (words.take("door open")) {
                flags |= kSetDoorOpen;
            } else if (words.take("door closed")) {
                flags |= kSetDoorClosed;
            } else if (words.take("audio")) {
                flags |= kSetAudioChannel;
                p.set(8, words.take("left") ? 1 : words.take("right") ? 2 : 0);
                words.take("all");
                if (!onOrOff())
                    return kUnrecognizedKeyword;
            } else if (words.take("video")) {
                flags |= kSetVideo;
                if (!onOrOff())
                    return kUnrecognizedKeyword;
            } else {
                return kUnrecognizedKeyword;
            }
        }
        return kOk;
    }
    bool onOrOff() {
        const uint32_t flag = words.take("on") ? kSetOn : words.take("off") ? kSetOff : 0u;
        flags |= flag;
        return flag;
    }

    uint32_t item(const Item *first, const Item *last) {
        if (words.done())
            return kMissingParameter;
        if (words.take("start"))
            flags |= kStatusStart;
        const Item *found = std::find_if(
            first, last, [this](const Item &i) { return (!i.kind || i.kind == kind) && words.take(i.name); });
        if (found == last)
            return kUnrecognizedKeyword;
        p.set(8, found->item);
        flags |= kItem;
        answer = found->answer;
        if (words.take("track"))
            return value(12, kTrack);
        return kOk;
    }

    uint32_t window() {
        while (!words.done()) {
            uint32_t error = kOk;
            if (words.take("handle default")) {
                flags |= kWindowHandle;
            } else if (words.take("handle")) {
                error = value(4, kWindowHandle);
            } else if (words.take("state")) {
                // ShowWindow's.
                constexpr std::pair<const char *, uint32_t> kStates[] = {
                    {"hide", 0},           {"minimize", 6},       {"restore", 9},
                    {"show maximized", 3}, {"show minimized", 2}, {"show", 5},
                };
                const auto *state = std::find_if(std::begin(kStates), std::end(kStates),
                                                 [this](const auto &s) { return words.take(s.first); });
                if (state == std::end(kStates))
                    return kUnrecognizedKeyword;
                p.set(8, state->second);
                flags |= kWindowState;
            } else if (words.take("text")) {
                p.set(12, words.next());
                flags |= kWindowText;
            } else {
                error = kUnrecognizedKeyword;
            }
            if (error)
                return error;
        }
        return kOk;
    }

    // Where a picture goes, or is: put and where.
    uint32_t place() {
        flags |= words.take("source")                        ? kSource
                 : words.take("window")                      ? kOwnWindow
                 : words.take("destination") || words.done() ? kDestination
                                                             : 0u;
        words.take("client");
        if (words.take("at"))
            for (uint32_t i = 0; i < 4; ++i)
                if (const uint32_t error = value(4 + 4 * i, kRect))
                    return error;
        return words.done() ? kOk : kUnrecognizedKeyword;
    }

    uint32_t setAudio() {
        if (words.take("volume")) {
            words.take("to");
            p.set(4, 0x4002); // MCI_DGV_SETAUDIO_VOLUME
            return value(8, kAudioItem | kAudioValue);
        }
        return onOrOff() ? kOk : kUnrecognizedKeyword;
    }

    uint32_t step() {
        while (!words.done()) {
            if (words.take("by")) {
                if (const uint32_t error = value(4, kStepFrames))
                    return error;
            } else if (words.take("reverse")) {
                flags |= kStepReverse;
            } else {
                return kUnrecognizedKeyword;
            }
        }
        return kOk;
    }

    uint32_t read(uint32_t message) {
        switch (message) {
        case kPlay:
            return play();
        case kSeek:
            return seek();
        case kSet:
            return set();
        case kStatus:
            return item(std::begin(kStatusItems), std::end(kStatusItems));
        case kGetDevCaps:
            return item(std::begin(kCapabilities), std::end(kCapabilities));
        case kWindow:
            return window();
        case kPut:
        case kWhere:
            return place();
        case kSetAudio:
            return setAudio();
        case kStep:
            return step();
        case kInfo:
            flags |= words.take("file") ? kInfoFile : words.take("product") ? kInfoProduct : 0u;
            return flags & (kInfoFile | kInfoProduct) ? kOk : kUnrecognizedKeyword;
        default:
            return kOk;
        }
    }
};

constexpr std::pair<uint32_t, const char *> kErrors[] = {
    {kOk, "There was no error."},
    {kInvalidDeviceId, "No open device has that ID."},
    {kUnrecognizedKeyword, "The command has a word the device doesn't know."},
    {kUnrecognizedCommand, "The device doesn't know that command."},
    {kInvalidDeviceName, "The device isn't open, or isn't one there is."},
    {kDeviceOpen, "The program has the device open already."},
    {kMissingCommand, "There's no command."},
    {kMissingString, "The command needs a device, a file or an alias."},
    {kBadInteger, "The command needs a number there."},
    {kMissingParameter, "The command needs a parameter that's missing."},
    {kUnsupported, "The device can't do that."},
    {kFileNotFound, "The file isn't there."},
    {kDeviceNotReady, "The device isn't ready."},
    {kExtensionNotFound, "No device plays files with that extension."},
    {kOutOfRange, "A parameter is out of range."},
    {kDuplicateAlias, "The program uses that alias already."},
    {kBadTimeFormat, "The device doesn't have that time format."},
    {kInvalidFile, "The device can't play that file."},
    {kNullParameters, "The command's parameters aren't there."},
    {kNotifyOnAutoOpen, "Only a device that's been opened can notify."},
    {kIllegalForAutoOpen, "Only a device that's been opened takes that command."},
    {kNoWaveDevice, "There's no device to play that sound."},
    {kNoMidiDevice, "There's no MIDI device."},
};

} // namespace

const char *Mci::State::errorText(uint32_t error) {
    for (const auto &[number, said] : kErrors)
        if (number == error)
            return said;
    return nullptr;
}

uint32_t Mci::State::text(Cpu &c, const std::string &line, uint32_t window, std::string &answer) {
    thread.work(c);
    Words words(line);
    if (words.done())
        return kMissingCommand;
    const auto *known =
        std::find_if(std::begin(kCommands), std::end(kCommands), [&](const auto &k) { return words.take(k.first); });
    if (known == std::end(kCommands))
        return kUnrecognizedCommand;
    const uint32_t message = known->second;
    const std::string name = words.next();
    if (name.empty())
        return kMissingString;

    Parameters p(process, c);
    p.set(0, window);
    Command read{words, p, 0};
    if (words.takeAnywhere("wait"))
        read.flags |= kWait;
    if (words.takeAnywhere("notify"))
        read.flags |= kNotify;
    constexpr uint32_t kTextSize = 260;
    if (message == kOpen) {
        uint32_t error = read.open(name);
        if (!error)
            error = command(c, 0, kOpen, read.flags, p.address());
        if (!error)
            answer = std::to_string(p.get(4));
        return error;
    }
    if (message == kSysInfo) { // for a kind of device, or all
        p.set(16, kindNamed(name));
        p.set(4, p.block(kTextSize));
        p.set(8, kTextSize);
        read.flags |= words.takeAnywhere("open") ? uint32_t(kSysInfoOpen) : 0;
        uint32_t error = kOk;
        const bool quantity = words.take("quantity");
        if (quantity)
            read.flags |= kSysInfoQuantity;
        else
            error = words.take("name") ? read.value(12, kSysInfoName) : uint32_t(kMissingParameter);
        if (!error)
            error = command(c, text::equalsIgnoreCase(name, "all") ? kAll : 0, kSysInfo, read.flags, p.address());
        if (!error)
            answer = quantity ? std::to_string(c.read32(p.get(4))) : c.string(p.get(4));
        return error;
    }
    if (text::equalsIgnoreCase(name, "all"))
        return command(c, kAll, message, read.flags, p.address());

    // A file's name, or a kind of device, that isn't open is for just this command.
    DevicePtr d = find(name);
    const bool forThis = !d;
    if (forThis) {
        if (!kindNamed(name) && !kindOfFile(name))
            return kInvalidDeviceName;
        if (message != kPlay && message != kStatus && message != kGetDevCaps && message != kInfo)
            return kIllegalForAutoOpen;
        if (read.flags & kNotify)
            return kNotifyOnAutoOpen;
        std::string id;
        if (const uint32_t error = text(c, "open \"" + name + "\"", 0, id))
            return error;
        d = find(name);
        if (!d)
            return kInvalidDeviceName;
        d->autoOpened = message == kPlay;
    }
    read.kind = d->kind;
    uint32_t error = read.read(message);
    if (message == kInfo) {
        p.set(4, p.block(kTextSize));
        p.set(8, kTextSize);
    }
    if (!error)
        error = command(c, d->id, message, read.flags, p.address());
    if (!error && (message == kStatus || message == kGetDevCaps)) {
        const uint32_t value = p.get(4);
        uint32_t format = d->timeFormat;
        if (d->kind == kCdAudio && message == kStatus) {
            p.set(8, uint32_t(kItemTimeFormat));
            command(c, d->id, kStatus, kItem, p.address());
            format = p.get(4);
        }
        answer = answerText(read.answer, value, format);
    } else if (!error && message == kInfo) {
        answer = c.string(p.get(4));
    } else if (!error && message == kWhere) {
        answer = text::format("%d %d %d %d", int(p.get(4)), int(p.get(8)), int(p.get(12)), int(p.get(16)));
    }
    if (forThis && (error || message != kPlay) && devices.count(d->id))
        close(c, *d);
    return error;
}

} // namespace reluva::x86
