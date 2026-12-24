// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// mciSendString: a command in words, made into the numbers mciSendCommand
// takes, and its answer into words, by the command strings Microsoft's
// multimedia documentation lists.

#include "emulation/x86/mci_device.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <span>
#include <utility>

namespace reluva::x86::mci {

namespace {

// The largest of the parameter structures, with room.
constexpr uint32_t kParametersSize = 64;

struct Token {
    std::string text;
    std::string key; // in lower case
    bool quoted = false;
};

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
    return s;
}

uint32_t split(const std::string &text, std::vector<Token> &out) {
    size_t at = 0;
    while (true) {
        while (at < text.size() && std::isspace(static_cast<unsigned char>(text[at])))
            ++at;
        if (at >= text.size())
            return 0;
        Token t;
        // Quotes may also be round a file's name after a device's ("waveaudio!").
        bool quoted = false;
        for (; at < text.size() && (quoted || !std::isspace(static_cast<unsigned char>(text[at]))); ++at) {
            if (text[at] == '"') {
                quoted = !quoted;
                t.quoted = true;
            } else {
                t.text += text[at];
            }
        }
        if (quoted)
            return kErrQuote;
        t.key = lower(t.text);
        out.push_back(std::move(t));
    }
}

// A number, or up to four with colons between ("2:01:30:00"), the first in
// the lowest byte.
bool readNumber(const std::string &text, uint32_t &out) {
    const char *p = text.data();
    const char *const end = p + text.size();
    out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        int64_t part = 0;
        const auto [next, error] = std::from_chars(p, end, part);
        if (error != std::errc())
            return false;
        if (next == end && shift == 0) {
            out = uint32_t(part);
            return part >= INT32_MIN && part <= INT64_C(0xffffffff);
        }
        if (part < 0 || part > 0xff)
            return false;
        out |= uint32_t(part) << shift;
        if (next == end)
            return true;
        if (*next != ':')
            return false;
        p = next + 1;
    }
    return false;
}

// A word or words of a command: the flags they set, what follows them and
// where it goes in the parameters, and a value of their own to put there.
struct Word {
    enum class Takes { kNothing, kNumber, kText, kRect };
    const char *text;
    uint32_t flags;
    Takes takes = Takes::kNothing;
    uint32_t offset = 0;
    uint32_t valueOffset = 0; // 0: no value
    uint32_t value = 0;
};
constexpr auto kNumber = Word::Takes::kNumber;
constexpr auto kText = Word::Takes::kText;
constexpr auto kFour = Word::Takes::kRect;
constexpr auto kNone = Word::Takes::kNothing;

constexpr Word kOpenWords[] = {{"type", kOpenType, kText, 8},
                               {"alias", kOpenAlias, kText, 16},
                               {"shareable", kOpenShareable},
                               {"buffer", 0, kNumber, 20},
                               {"style child", kOpenStyle, kNone, 0, 20, 0x40000000},
                               {"style overlapped", kOpenStyle, kNone, 0, 20, 0x00cf0000},
                               {"style popup", kOpenStyle, kNone, 0, 20, 0x80880000},
                               {"style", kOpenStyle, kNumber, 20},
                               {"parent", kOpenParent, kNumber, 24}};
constexpr Word kPlayWords[] = {{"from", kFrom, kNumber, 4},
                               {"to", kTo, kNumber, 8},
                               {"repeat", kPlayRepeat},
                               {"fullscreen", 0x2000000},
                               {"window", 0x1000000}};
constexpr Word kSeekWords[] = {{"to start", kSeekToStart}, {"to end", kSeekToEnd}, {"to", kTo, kNumber, 4}};
constexpr Word kStepWords[] = {{"by", kStepFrames, kNumber, 4}, {"reverse", kStepReverse}};
constexpr Word kSetWords[] = {{"time format milliseconds", kSetTimeFormat, kNone, 0, 4, kMilliseconds},
                              {"time format ms", kSetTimeFormat, kNone, 0, 4, kMilliseconds},
                              {"time format hms", kSetTimeFormat, kNone, 0, 4, kHms},
                              {"time format msf", kSetTimeFormat, kNone, 0, 4, kMsf},
                              {"time format tmsf", kSetTimeFormat, kNone, 0, 4, kTmsf},
                              {"time format frames", kSetTimeFormat, kNone, 0, 4, kFrames},
                              {"time format smpte 24", kSetTimeFormat, kNone, 0, 4, kSmpte24},
                              {"time format smpte 25", kSetTimeFormat, kNone, 0, 4, kSmpte25},
                              {"time format smpte 30", kSetTimeFormat, kNone, 0, 4, kSmpte30},
                              {"time format smpte 30 drop", kSetTimeFormat, kNone, 0, 4, kSmpte30Drop},
                              {"time format bytes", kSetTimeFormat, kNone, 0, 4, kBytes},
                              {"time format samples", kSetTimeFormat, kNone, 0, 4, kSamples},
                              {"time format song pointer", kSetTimeFormat, kNone, 0, 4, kSongPointer},
                              {"door open", 0x100},
                              {"door closed", 0x200},
                              {"audio all", kSetAudioFlag, kNone, 0, 8, 0},
                              {"audio left", kSetAudioFlag, kNone, 0, 8, 1},
                              {"audio right", kSetAudioFlag, kNone, 0, 8, 2},
                              {"audio", kSetAudioFlag},
                              {"video", kSetVideoFlag},
                              {"on", kSetOn},
                              {"off", kSetOff},
                              {"tempo", kSetTempo, kNumber, 12},
                              {"speed", kSetSpeed, kNumber, 12},
                              // There's one port, and movies always seek exactly.
                              {"port mapper", 0},
                              {"port", 0, kNumber, 16},
                              {"seek exactly", 0}};
constexpr Word kStatusWords[] = {{"length", kItem, kNone, 0, 8, kLength},
                                 {"start position", kItem | kStatusStart, kNone, 0, 8, kPosition},
                                 {"position", kItem, kNone, 0, 8, kPosition},
                                 {"number of tracks", kItem, kNone, 0, 8, kTracks},
                                 {"mode", kItem, kNone, 0, 8, kMode},
                                 {"media present", kItem, kNone, 0, 8, kMediaPresent},
                                 {"time format", kItem, kNone, 0, 8, kTimeFormat},
                                 {"ready", kItem, kNone, 0, 8, kReady},
                                 {"current track", kItem, kNone, 0, 8, kCurrentTrack},
                                 {"track", kTrack, kNumber, 12}};
constexpr Word kCdStatusWords[] = {{"type", kItem, kNone, 0, 8, kTrackType}};
constexpr Word kWaveStatusWords[] = {
    {"format tag", kItem, kNone, 0, 8, kWaveFormatTag}, {"channels", kItem, kNone, 0, 8, kWaveChannels},
    {"samplespersec", kItem, kNone, 0, 8, kWaveRate},   {"bytespersec", kItem, kNone, 0, 8, kWaveBytesPerSecond},
    {"alignment", kItem, kNone, 0, 8, kWaveAlignment},  {"bitspersample", kItem, kNone, 0, 8, kWaveBits}};
constexpr Word kSequencerStatusWords[] = {{"tempo", kItem, kNone, 0, 8, kSequencerTempo},
                                          {"port", kItem, kNone, 0, 8, kSequencerPort},
                                          {"division type", kItem, kNone, 0, 8, kSequencerDivision}};
constexpr Word kVideoStatusWords[] = {{"window handle", kItem, kNone, 0, 8, kVideoWindow},
                                      {"speed", kItem, kNone, 0, 8, kVideoSpeed},
                                      {"nominal frame rate", kItem, kNone, 0, 8, kVideoFrameRate},
                                      {"audio", kItem, kNone, 0, 8, kVideoAudio},
                                      {"volume", kItem, kNone, 0, 8, kVideoVolume}};
constexpr Word kCapabilityWords[] = {{"can record", kItem, kNone, 0, 8, 1}, {"has audio", kItem, kNone, 0, 8, 2},
                                     {"has video", kItem, kNone, 0, 8, 3},  {"device type", kItem, kNone, 0, 8, 4},
                                     {"uses files", kItem, kNone, 0, 8, 5}, {"compound device", kItem, kNone, 0, 8, 6},
                                     {"can eject", kItem, kNone, 0, 8, 7},  {"can play", kItem, kNone, 0, 8, 8},
                                     {"can save", kItem, kNone, 0, 8, 9}};
constexpr Word kInfoWords[] = {{"product", 0x100}, {"file", 0x200}};
constexpr Word kWindowWords[] = {
    {"handle default", kWindowHandle, kNone, 0, 4, 0},      {"handle", kWindowHandle, kNumber, 4},
    {"state hide", kWindowState, kNone, 0, 8, 0},           {"state show normal", kWindowState, kNone, 0, 8, 1},
    {"state show minimized", kWindowState, kNone, 0, 8, 2}, {"state show maximized", kWindowState, kNone, 0, 8, 3},
    {"state show", kWindowState, kNone, 0, 8, 5},           {"state minimize", kWindowState, kNone, 0, 8, 6},
    {"state restore", kWindowState, kNone, 0, 8, 9},        {"text", kWindowText, kText, 12}};
constexpr Word kPutWords[] = {{"source", kRectSource},
                              {"destination", kRectDestination},
                              {"window", kRectWindow},
                              {"max", kRectMost},
                              {"at", kRect, kFour, 4}};
constexpr Word kSetAudioWords[] = {
    {"volume to", kAudioItem | kAudioValue, kNumber, 8, 4, 0x4002}, {"on", kSetOn}, {"off", kSetOff}};
constexpr Word kUpdateWords[] = {{"hdc", 0, kNumber, 20}, {"at", 0, kFour, 4}};
constexpr Word kRealizeWords[] = {{"normal", 0x10000}, {"background", 0x20000}};
constexpr Word kSysInfoWords[] = {
    {"quantity", 0x100}, {"open", 0x200}, {"name", 0x400, kNumber, 12}, {"installname", 0x800}};

struct Command {
    const char *name;
    uint32_t message;
    std::span<const Word> words;
};
constexpr Command kCommands[] = {{"open", kOpen, kOpenWords},
                                 {"close", kClose, {}},
                                 {"play", kPlay, kPlayWords},
                                 {"stop", kStop, {}},
                                 {"pause", kPause, {}},
                                 {"resume", kResume, {}},
                                 {"seek", kSeek, kSeekWords},
                                 {"step", kStep, kStepWords},
                                 {"set", kSet, kSetWords},
                                 {"status", kStatus, kStatusWords},
                                 {"capability", kGetDevCaps, kCapabilityWords},
                                 {"info", kInfo, kInfoWords},
                                 {"window", kWindow, kWindowWords},
                                 {"put", kPut, kPutWords},
                                 {"where", kWhere, kPutWords},
                                 {"setaudio", kSetAudio, kSetAudioWords},
                                 {"update", kUpdate, kUpdateWords},
                                 {"realize", kRealize, kRealizeWords},
                                 {"cue", kCue, {}},
                                 {"sysinfo", kSysInfo, kSysInfoWords}};

std::span<const Word> statusWords(uint32_t type) {
    switch (type) {
    case kCdAudio:
        return kCdStatusWords;
    case kWaveAudio:
        return kWaveStatusWords;
    case kSequencer:
        return kSequencerStatusWords;
    default:
        return kVideoStatusWords;
    }
}

// How many tokens from `at` a word's text is; 0 if they aren't it.
size_t matches(const Word &word, const std::vector<Token> &tokens, size_t at) {
    const std::string_view text = word.text;
    size_t count = 0;
    for (size_t start = 0; start <= text.size(); ++count) {
        const size_t end = std::min(text.find(' ', start), text.size());
        if (at + count >= tokens.size() || tokens[at + count].quoted ||
            tokens[at + count].key != text.substr(start, end - start))
            return 0;
        start = end + 1;
    }
    return count;
}

const char *modeName(uint32_t mode) {
    switch (mode) {
    case kStopped:
        return "stopped";
    case kPlaying:
        return "playing";
    case kPaused:
        return "paused";
    default:
        return "not ready";
    }
}

const char *formatName(uint32_t format) {
    switch (format) {
    case kMilliseconds:
        return "milliseconds";
    case kHms:
        return "hms";
    case kMsf:
        return "msf";
    case kTmsf:
        return "tmsf";
    case kFrames:
        return "frames";
    case kSmpte24:
        return "smpte 24";
    case kSmpte25:
        return "smpte 25";
    case kSmpte30:
        return "smpte 30";
    case kSmpte30Drop:
        return "smpte 30 drop";
    case kBytes:
        return "bytes";
    case kSamples:
        return "samples";
    default:
        return "song pointer";
    }
}

const char *typeName(uint32_t type) {
    switch (type) {
    case kCdAudio:
        return "cdaudio";
    case kWaveAudio:
        return "waveaudio";
    case kSequencer:
        return "sequencer";
    default:
        return "digitalvideo";
    }
}

// A place, or a length, in a time format: two figures to each byte in use.
std::string timeText(uint32_t value, uint32_t format, bool isLength) {
    const bool smpte = format >= kSmpte24 && format <= kSmpte30Drop;
    const int parts = smpte || (format == kTmsf && !isLength)               ? 4
                      : format == kTmsf || format == kMsf || format == kHms ? 3
                                                                            : 0;
    if (!parts)
        return std::to_string(value);
    std::string text;
    for (int i = 0; i < parts; ++i) {
        char part[8];
        std::snprintf(part, sizeof part, "%s%02u", i ? ":" : "", unsigned(value >> 8 * i & 0xff));
        text += part;
    }
    return text;
}

// What a device's answer to MCI_STATUS is called.
std::string statusText(uint32_t type, uint32_t item, uint32_t value, uint32_t format) {
    const auto yes = [&] { return std::string(value ? "true" : "false"); };
    switch (item) {
    case kLength:
    case kPosition:
        return timeText(value, format, item == kLength);
    case kMode:
        return modeName(value);
    case kMediaPresent:
    case kReady:
        return yes();
    case kTimeFormat:
        return formatName(value);
    default:
        break;
    }
    if (type == kCdAudio && item == kTrackType)
        return value == 0x440 ? "audio" : "other";
    if (type == kSequencer && item == kSequencerPort)
        return "mapper";
    if (type == kSequencer && item == kSequencerDivision) {
        constexpr const char *kNames[] = {"PPQN", "SMPTE 24 frame", "SMPTE 25 frame", "SMPTE 30 drop frame",
                                          "SMPTE 30 frame"};
        const uint32_t which = value - kDivisionPpqn;
        return which < std::size(kNames) ? kNames[which] : "";
    }
    if (type == kDigitalVideo && item == kVideoAudio)
        return value ? "on" : "off";
    return std::to_string(value);
}

// The program's memory for a command's parameters and texts, given back after.
class Scratch {
public:
    explicit Scratch(Host &host) : _host(host) {}
    ~Scratch() {
        for (const uint32_t block : _blocks)
            _host.free(block);
    }
    Scratch(const Scratch &) = delete;
    Scratch &operator=(const Scratch &) = delete;
    uint32_t zeroed(uint32_t size) {
        const uint32_t at = _host.allocate(size);
        if (at) {
            _blocks.push_back(at);
            for (uint32_t i = 0; i < size; ++i)
                _host.write8(at + i, 0);
        }
        return at;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = zeroed(uint32_t(s.size()) + 1);
        if (at)
            _host.writeString(at, s, uint32_t(s.size()) + 1);
        return at;
    }

private:
    Host &_host;
    std::vector<uint32_t> _blocks;
};

// The rest of a command's words, into its flags and parameters.
uint32_t readWords(Host &host, Scratch &scratch, const std::vector<Token> &tokens, size_t at,
                   std::span<const Word> words, std::span<const Word> more, uint32_t parameters, uint32_t &flags) {
    while (at < tokens.size()) {
        if (!tokens[at].quoted && (tokens[at].key == "wait" || tokens[at].key == "notify")) {
            flags |= tokens[at].key == "wait" ? kWait : kNotify;
            ++at;
            continue;
        }
        const Word *word = nullptr;
        size_t used = 0;
        for (const std::span<const Word> list : {words, more})
            for (const Word &w : list)
                if (const size_t n = matches(w, tokens, at); n > used) {
                    word = &w;
                    used = n;
                }
        if (!word)
            return kErrKeyword;
        at += used;
        flags |= word->flags;
        if (word->valueOffset)
            host.write32(parameters + word->valueOffset, word->value);
        if (word->takes == kText) {
            if (at >= tokens.size())
                return kErrMissingString;
            host.write32(parameters + word->offset, scratch.text(tokens[at++].text));
            continue;
        }
        const uint32_t numbers = word->takes == kNumber ? 1 : word->takes == kFour ? 4 : 0;
        for (uint32_t i = 0; i < numbers; ++i) {
            uint32_t value = 0;
            if (at >= tokens.size() || !readNumber(tokens[at++].text, value))
                return kErrInteger;
            host.write32(parameters + word->offset + i * 4, value);
        }
    }
    return 0;
}

} // namespace

uint32_t State::string(const std::string &text, uint32_t out, uint32_t outSize, uint32_t window) {
    std::vector<Token> tokens;
    if (const uint32_t error = split(text, tokens))
        return error;
    if (tokens.empty())
        return kErrMissingCommand;
    const auto *const known = std::find_if(std::begin(kCommands), std::end(kCommands),
                                           [&](const Command &each) { return tokens[0].key == each.name; });
    if (known == std::end(kCommands))
        return kErrCommand;
    if (tokens.size() < 2)
        return kErrMissingDevice;
    const uint32_t message = known->message;
    const Token &name = tokens[1];

    Scratch scratch(_host);
    const uint32_t parameters = scratch.zeroed(kParametersSize);
    const uint32_t opening = scratch.zeroed(kParametersSize);
    if (!parameters || !opening)
        return kErrMemory;
    const auto answer = [&](const std::string &s) {
        if (!out || !outSize)
            return 0u;
        return s.size() < outSize && _host.writeString(out, s, outSize) ? 0u : kErrOverflow;
    };

    uint32_t flags = 0;
    if (message == kOpen) {
        if (name.key == "new")
            return kErrUnsupported;
        if (const uint32_t error = readWords(_host, scratch, tokens, 2, known->words, {}, parameters, flags))
            return error;
        // The name is a kind of device, unless that's given besides.
        const uint32_t at = scratch.text(name.text);
        flags |= flags & kOpenType ? kOpenElement : kOpenType;
        _host.write32(parameters + (flags & kOpenElement ? 12 : 8), at);
        _host.write32(parameters, window);
        if (const uint32_t error = command(0, kOpen, flags, parameters))
            return error;
        return answer(std::to_string(_host.read32(parameters + 4)));
    }

    uint32_t id = name.key == "all" ? 0xffffffff : find(name.key);
    if (message == kSysInfo) {
        if (const uint32_t error = readWords(_host, scratch, tokens, 2, known->words, {}, parameters, flags))
            return error;
        for (const uint32_t type : {kCdAudio, kWaveAudio, kSequencer, kDigitalVideo})
            if (name.key == typeName(type) || (type == kDigitalVideo && name.key == "avivideo"))
                _host.write32(parameters + 16, type);
        if (!id && !_host.read32(parameters + 16))
            return kErrDeviceName;
        const uint32_t room = scratch.zeroed(256);
        _host.write32(parameters + 4, room);
        _host.write32(parameters + 8, 256);
        if (const uint32_t error = systemInfo(id, flags, parameters))
            return error;
        return answer(flags & 0x100 ? std::to_string(_host.read32(room)) : _host.string(room));
    }

    bool opened = false;
    if (!id) {
        if (!typeOf(name.text))
            return kErrDeviceName;
        if (message != kPlay && message != kStatus && message != kGetDevCaps && message != kInfo)
            return kErrIllegalAutoOpen;
        // A file, or a kind of device, that isn't open is opened for the
        // one command, or until it has played.
        _host.write32(opening + 8, scratch.text(name.text));
        if (const uint32_t error = open(kOpenType, opening))
            return error;
        id = _host.read32(opening + 4);
        opened = true;
    }
    const auto device = [&]() -> std::shared_ptr<Device> {
        const auto found = _entries.find(id);
        return found == _entries.end() ? nullptr : found->second.device;
    }();
    const uint32_t type = device ? device->type() : 0;
    uint32_t error = readWords(_host, scratch, tokens, 2, known->words,
                               message == kStatus ? statusWords(type) : std::span<const Word>(), parameters, flags);
    if (!error && opened && flags & kNotify)
        error = kErrNotifyAutoOpen;
    const uint32_t room = message == kInfo ? scratch.zeroed(1024) : 0;
    if (room) {
        _host.write32(parameters + 4, room);
        _host.write32(parameters + 8, 1024);
    }
    if (flags & kNotify)
        _host.write32(parameters, window);
    if (!error)
        error = command(id, message, flags, parameters);
    if (opened) {
        const auto found = _entries.find(id);
        if (found != _entries.end() && (error || found->second.device->mode() != kPlaying))
            close(id);
        else if (found != _entries.end())
            found->second.closeAtEnd = true;
    }
    if (error || !device)
        return error;
    switch (message) {
    case kStatus: {
        const uint32_t item = _host.read32(parameters + 8);
        const uint32_t value = _host.read32(parameters + 4);
        _host.write32(parameters + 8, kTimeFormat);
        device->command(kStatus, kItem, parameters);
        return answer(statusText(type, item, value, _host.read32(parameters + 4)));
    }
    case kGetDevCaps: {
        const uint32_t value = _host.read32(parameters + 4);
        return answer(_host.read32(parameters + 8) == 4 ? typeName(value) : value ? "true" : "false");
    }
    case kInfo:
        return answer(_host.string(room));
    case kWhere: {
        std::string rect;
        for (uint32_t i = 0; i < 4; ++i)
            rect += (i ? " " : "") + std::to_string(int32_t(_host.read32(parameters + 4 + i * 4)));
        return answer(rect);
    }
    default:
        return 0;
    }
}

} // namespace reluva::x86::mci
