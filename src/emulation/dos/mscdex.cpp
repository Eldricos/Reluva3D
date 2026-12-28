// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/mscdex.h"

#include "audio/sound.h"
#include "common/cue.h"
#include "common/fs.h"
#include "emulation/pc/clock.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace reluva::dos {

namespace {

using x86::Cpu;

constexpr uint32_t kSector = 2048;
constexpr uint32_t kLeadIn = 150; // the 2 seconds before a disc's first sector, in Red Book frames
constexpr uint64_t kAudioRate = 44100;
constexpr uint32_t kFramesPerSector = 588; // 2352 bytes of 16-bit stereo

// A device request's status word: done, or an error with its code *(published)*.
constexpr uint16_t kDone = 0x0100;
constexpr uint16_t kError = 0x8000;
constexpr uint16_t kUnknownCommand = 0x03;
constexpr uint16_t kNotReady = 0x02;
constexpr uint16_t kSectorNotFound = 0x08;
constexpr uint16_t kBusy = 0x0200; // with the done bit, while audio plays

void setLow(Cpu &cpu, int r, uint16_t v) {
    cpu.reg[size_t(r)] = (cpu.reg[size_t(r)] & 0xffff0000u) | v;
}

uint8_t *at(Cpu &cpu, uint32_t address, uint32_t size) {
    if (uint64_t(address) + size > cpu.memory().size())
        return nullptr;
    return cpu.memory().data() + address;
}

uint16_t read16(Cpu &cpu, uint32_t address) {
    const uint8_t *p = at(cpu, address, 2);
    return p ? uint16_t(p[0] | p[1] << 8) : 0;
}

uint32_t read32(Cpu &cpu, uint32_t address) {
    return uint32_t(read16(cpu, address)) | uint32_t(read16(cpu, address + 2)) << 16;
}

void write16(Cpu &cpu, uint32_t address, uint16_t v) {
    if (uint8_t *p = at(cpu, address, 2)) {
        p[0] = uint8_t(v);
        p[1] = uint8_t(v >> 8);
    }
}

void write32(Cpu &cpu, uint32_t address, uint32_t v) {
    write16(cpu, address, uint16_t(v));
    write16(cpu, address + 2, uint16_t(v >> 16));
}

// A real-mode far pointer's linear address.
uint32_t linear(uint32_t far) {
    return (far >> 16) * 16 + (far & 0xffff);
}

// A sector as Red Book's minutes, seconds and frames, in a doubleword's
// bytes from the lowest: frame, second, minute.
uint32_t redBook(uint32_t sector) {
    const uint32_t f = sector + kLeadIn;
    return (f / 4500) << 16 | (f / 75 % 60) << 8 | (f % 75);
}

uint32_t fromRedBook(uint32_t address) {
    const uint32_t frames = (address >> 16 & 0xff) * 4500 + (address >> 8 & 0xff) * 75 + (address & 0xff);
    return frames >= kLeadIn ? frames - kLeadIn : 0;
}

} // namespace

Error Mscdex::insert(char drive, const IsoTrack &track) {
    auto disc = std::make_unique<Disc>();
    if (Error e = disc->reader.open(track))
        return e;
    uint64_t size = track.size;
    if (!size) {
        std::error_code e;
        const uint64_t file = std::filesystem::file_size(track.file, e);
        size = file > track.offset ? file - track.offset : 0;
    }
    disc->sectors = uint32_t(size / uint64_t(track.sectorSize));
    Track data;
    data.length = disc->sectors;
    disc->tracks.push_back(std::move(data));
    _discs[drive] = std::move(disc);
    return {};
}

// Each track's first sector on the disc from where it is in its file:
// in the same file as the last, as far on as its bytes are; in a file of
// its own, after the whole of the last's. A cue sheet's PREGAP isn't in
// the files and isn't counted *(inferred)*.
Error Mscdex::insertImage(char drive, const std::filesystem::path &cueOrIso) {
    if (fs::toLower(cueOrIso.extension().string()) != ".cue") {
        IsoTrack track;
        track.file = cueOrIso;
        return insert(drive, track);
    }
    std::vector<CueTrack> cue;
    if (Error e = readCueSheet(cueOrIso, cue))
        return e;
    auto disc = std::make_unique<Disc>();
    bool data = false;
    uint32_t next = 0;
    const CueTrack *last = nullptr;
    for (const CueTrack &t : cue) {
        Track track;
        track.number = t.number;
        track.audio = t.audio;
        if (last && t.file == last->file)
            track.start = disc->tracks.back().start + uint32_t((t.offset - last->offset) / uint64_t(last->sectorSize));
        else
            track.start = next;
        track.length = uint32_t(t.size / uint64_t(t.sectorSize));
        track.file = t.file;
        track.offset = t.offset;
        track.bigEndian = t.bigEndian;
        if (t.audio && t.sectorSize != 2352)
            return Error::fail(cueOrIso.filename().string() + "'s track " + std::to_string(t.number) + " is audio of " +
                               std::to_string(t.sectorSize) + "-byte sectors");
        if (!t.audio && !data) {
            IsoTrack iso;
            if (t.size == 0)
                return Error::fail(cueOrIso.filename().string() + "'s data track, " + t.file.filename().string() +
                                   ", isn't beside it");
            if (Error e = isoTrackOf(t, iso))
                return Error::fail(cueOrIso.filename().string() + ": " + e.message);
            if (Error e = disc->reader.open(iso))
                return e;
            disc->sectors = track.length;
            data = true;
        }
        next = track.start + track.length;
        disc->tracks.push_back(track);
        last = &t;
    }
    if (disc->tracks.empty())
        return Error::fail(cueOrIso.filename().string() + " has no tracks");
    _discs[drive] = std::move(disc);
    return {};
}

void Mscdex::addAudioTracks(char drive, std::vector<AudioTrack> tracks) {
    const auto found = _discs.find(drive);
    if (found == _discs.end())
        return;
    Disc &disc = *found->second;
    for (AudioTrack &t : tracks) {
        Track track;
        track.number = disc.tracks.empty() ? 1 : disc.tracks.back().number + 1;
        track.audio = true;
        track.start = disc.leadOut();
        track.length = t.sectors;
        track.load = std::move(t.load);
        disc.tracks.push_back(std::move(track));
    }
}

uint32_t Mscdex::Disc::leadOut() const {
    return tracks.empty() ? sectors : tracks.back().start + tracks.back().length;
}

const Mscdex::Track *Mscdex::Disc::trackAt(uint32_t sector) const {
    for (const Track &t : tracks)
        if (sector >= t.start && sector < t.start + t.length)
            return &t;
    return nullptr;
}

Mscdex::Track *Mscdex::Disc::trackAt(uint32_t sector) {
    for (Track &t : tracks)
        if (sector >= t.start && sector < t.start + t.length)
            return &t;
    return nullptr;
}

uint64_t Mscdex::nowFrame() const {
    const uint64_t cycles = clock ? clock() : 0;
    return cycles / pc::kClockRate * kAudioRate + cycles % pc::kClockRate * kAudioRate / pc::kClockRate;
}

bool Mscdex::playing() const {
    return _play.active && !_play.paused && nowFrame() < _play.to;
}

// Where the play has reached, or where it stopped.
uint32_t Mscdex::audioSector() const {
    if (!_play.active)
        return _lastSector;
    if (_play.paused)
        return _play.resumeAt;
    const uint64_t now = std::clamp(nowFrame(), _play.from, _play.to);
    return uint32_t((_play.discFrom + (now - _play.from)) / kFramesPerSector);
}

void Mscdex::play(char drive, uint32_t start, uint32_t end) {
    _play.drive = drive;
    _play.active = true;
    _play.paused = false;
    _play.start = start;
    _play.end = end;
    _play.from = nowFrame();
    _play.discFrom = uint64_t(start) * kFramesPerSector;
    _play.to = _play.from + uint64_t(end - start) * kFramesPerSector;
}

void Mscdex::pause() {
    const uint64_t now = std::clamp(nowFrame(), _play.from, _play.to);
    _play.resumeAt = uint32_t((_play.discFrom + (now - _play.from)) / kFramesPerSector);
    _play.to = now;
    _play.paused = true;
}

// The play's frames as the disc's samples, each output channel from its
// input at its volume, the data track's sectors silent.
void Mscdex::addAudio(uint64_t first, int32_t *mix, size_t frames) {
    if (!_play.active)
        return;
    const auto found = _discs.find(_play.drive);
    if (found == _discs.end())
        return;
    Disc &disc = *found->second;
    const uint64_t begin = std::max(first, _play.from);
    const uint64_t end = std::min(first + frames, _play.to);
    std::vector<int16_t> samples;
    for (uint64_t f = begin; f < end;) {
        const uint64_t discFrame = _play.discFrom + (f - _play.from);
        Track *track = disc.trackAt(uint32_t(discFrame / kFramesPerSector));
        const uint64_t trackEnd = track ? uint64_t(track->start + track->length) * kFramesPerSector
                                        : (discFrame / kFramesPerSector + 1) * kFramesPerSector;
        const uint64_t run = std::min(end - f, trackEnd - discFrame);
        const uint64_t within = track ? discFrame - uint64_t(track->start) * kFramesPerSector : 0;
        if (track && track->audio && track->load) {
            if (!track->sound)
                track->sound = track->load();
            // At its own rate, the nearest of its frames to each of the disc's; one channel as both.
            const audio::Sound *s = track->sound.get();
            const int channels = s ? s->channels : 0;
            int32_t *out = mix + (f - first) * 2;
            for (size_t i = 0; channels > 0 && s->rate > 0 && i < size_t(run); ++i) {
                const uint64_t at = (within + i) * uint64_t(s->rate) / kAudioRate;
                if (at >= s->frames())
                    break;
                const int16_t in[2] = {s->samples[at * size_t(channels)],
                                       s->samples[at * size_t(channels) + size_t(channels - 1)]};
                for (int c = 0; c < 2; ++c) {
                    const uint8_t input = _channels[size_t(c) * 2];
                    if (input < 2)
                        out[i * 2 + size_t(c)] += in[input] * _channels[size_t(c) * 2 + 1] / 255;
                }
            }
        } else if (track && track->audio) {
            if (_samplesFile != track->file) {
                _samples = std::ifstream(track->file, std::ios::binary);
                _samplesFile = track->file;
            }
            samples.assign(size_t(run) * 2, 0);
            _samples.clear();
            _samples.seekg(std::streamoff(track->offset + within * 4));
            _samples.read(reinterpret_cast<char *>(samples.data()), std::streamsize(run * 4));
            for (int16_t &s : samples)
                if (track->bigEndian)
                    s = int16_t(uint16_t(s) >> 8 | uint16_t(s) << 8);
            int32_t *out = mix + (f - first) * 2;
            for (size_t i = 0; i < size_t(run); ++i)
                for (int c = 0; c < 2; ++c) {
                    const uint8_t input = _channels[size_t(c) * 2];
                    if (input < 2)
                        out[i * 2 + size_t(c)] += samples[i * 2 + input] * _channels[size_t(c) * 2 + 1] / 255;
                }
        }
        f += run;
    }
}

// ECMA-119's volume descriptors *(published)*: the primary one's
// identifiers, sizes and version, its numbers both little- and big-endian.
void Mscdex::insertVolume(char drive, const std::string &label, uint32_t sectors) {
    auto disc = std::make_unique<Disc>();
    disc->sectors = std::max<uint32_t>(sectors, 18);
    std::vector<uint8_t> &d = disc->descriptors;
    d.assign(2 * kSector, 0);
    const auto both32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            d[at + size_t(i)] = uint8_t(v >> (8 * i));
            d[at + 7 - size_t(i)] = uint8_t(v >> (8 * i));
        }
    };
    const auto both16 = [&](size_t at, uint16_t v) {
        d[at] = d[at + 3] = uint8_t(v);
        d[at + 1] = d[at + 2] = uint8_t(v >> 8);
    };
    d[0] = 1;
    std::memcpy(d.data() + 1, "CD001", 5);
    d[6] = 1;
    std::fill(d.begin() + 8, d.begin() + 72, uint8_t(' '));
    std::memcpy(d.data() + 40, label.data(), std::min<size_t>(label.size(), 32));
    both32(80, disc->sectors);
    both16(120, 1); // the set's size and this disc's number in it
    both16(124, 1);
    both16(128, uint16_t(kSector));
    d[881] = 1;
    d[kSector] = 0xff;
    std::memcpy(d.data() + kSector + 1, "CD001", 5);
    d[kSector + 6] = 1;
    Track data;
    data.length = disc->sectors;
    disc->tracks.push_back(std::move(data));
    _discs[drive] = std::move(disc);
}

Error Mscdex::Disc::read(uint32_t first, uint32_t count, uint8_t *to) {
    if (uint64_t(first) + count > sectors)
        return Error::fail("past the disc's end");
    if (descriptors.empty())
        return reader.read(first, 0, to, size_t(count) * kSector);
    for (uint32_t s = first; s < first + count; ++s, to += kSector) {
        if (s == 16 || s == 17)
            std::memcpy(to, descriptors.data() + size_t(s - 16) * kSector, kSector);
        else
            std::memset(to, 0, kSector);
    }
    return {};
}

// The driver's header as a CD driver's: no next, a character device
// with IOCTL, its name, and MSCDEX's drive letter and unit count after.
void Mscdex::start(Cpu &cpu) const {
    uint8_t *p = at(cpu, _header, 22);
    if (!p)
        return;
    std::memset(p, 0, 22);
    write32(cpu, _header, 0xffffffff);
    write16(cpu, _header + 4, 0xc800);
    std::memcpy(p + 10, "MSCD001 ", 8);
    p[20] = _drives.empty() ? 0 : uint8_t(_drives[0] - 'A' + 1);
    p[21] = uint8_t(_drives.size());
}

uint16_t Mscdex::ioctlInput(Cpu &cpu, Disc *disc, uint32_t block) const {
    uint8_t *p = at(cpu, block, 11);
    if (!p)
        return kError | kUnknownCommand;
    switch (p[0]) {
    case 0x00: // the driver's header, as a far pointer
        write32(cpu, block + 1, (_header >> 4) << 16 | (_header & 0xf));
        return kDone;
    case 0x01: // the head's place, by HSG or Red Book address
        write32(cpu, block + 2, p[1] == 1 ? redBook(audioSector()) : audioSector());
        return kDone;
    case 0x04: // each output channel's input and volume
        std::copy(_channels.begin(), _channels.end(), p + 1);
        return kDone;
    case 0x06: // the drive's status: closed and locked, cooked and raw, plays audio, its channels, Red Book addresses
        write32(cpu, block + 1, (1u << 2 | 1u << 4 | 1u << 8 | 1u << 9) | (disc ? 0 : 1u << 11));
        return kDone;
    case 0x07: // the sector's size, cooked or raw
        write16(cpu, block + 2, p[1] ? 2352 : 2048);
        return kDone;
    case 0x08:
        write32(cpu, block + 1, disc ? disc->sectors : 0);
        return kDone;
    case 0x09: // the media: unchanged
        p[1] = 1;
        return kDone;
    case 0x0a: // the disc's tracks: the first's and last's numbers, and where its lead-out is
        if (!disc)
            return kError | kNotReady;
        p[1] = uint8_t(disc->tracks.front().number);
        p[2] = uint8_t(disc->tracks.back().number);
        write32(cpu, block + 3, redBook(disc->leadOut()));
        return kDone;
    case 0x0b: { // a track's start, and its control: 40h data, 00h two channels of audio
        if (!disc)
            return kError | kNotReady;
        const auto t = std::find_if(disc->tracks.begin(), disc->tracks.end(),
                                    [&](const Track &track) { return track.number == p[1]; });
        if (t == disc->tracks.end())
            return kError | kSectorNotFound;
        write32(cpu, block + 2, redBook(t->start));
        p[6] = t->audio ? 0x00 : 0x40;
        return kDone;
    }
    case 0x0c: { // the Q channel: where the head is, in its track and on the disc, in binary *(guessed)*
        if (!disc)
            return kError | kNotReady;
        const uint32_t sector = audioSector();
        const Track *t = disc->trackAt(sector);
        const uint32_t within = t ? sector - t->start : 0;
        p[1] = t && !t->audio ? 0x41 : 0x01; // the control, and ADR 1: the position
        p[2] = uint8_t(t ? t->number : 0);
        p[3] = 1; // index 1
        p[4] = uint8_t(within / 4500);
        p[5] = uint8_t(within / 75 % 60);
        p[6] = uint8_t(within % 75);
        p[7] = 0;
        const uint32_t absolute = redBook(sector);
        p[8] = uint8_t(absolute >> 16);
        p[9] = uint8_t(absolute >> 8);
        p[10] = uint8_t(absolute);
        return kDone;
    }
    case 0x0f: // the audio's status: paused, and the last play's start and end, as Red Book addresses *(guessed)*
        write16(cpu, block + 1, _play.active && _play.paused ? 1 : 0);
        write32(cpu, block + 3, redBook(_play.active && _play.paused ? _play.resumeAt : _play.start));
        write32(cpu, block + 7, redBook(_play.end));
        return kDone;
    default:
        if (onUnsupported)
            onUnsupported(uint16_t(0x0300 | p[0]));
        return kError | kUnknownCommand;
    }
}

uint16_t Mscdex::ioctlOutput(Cpu &cpu, uint32_t block) {
    uint8_t *p = at(cpu, block, 9);
    if (!p)
        return kError | kUnknownCommand;
    switch (p[0]) {
    case 0x00: // eject and reset stop what plays
    case 0x02:
        _play = Play{};
        return kDone;
    case 0x03: // each output channel's input and volume
        std::copy(p + 1, p + 9, _channels.begin());
        return kDone;
    default: // locking, the door and the rest: taken
        return kDone;
    }
}

// A device request at `header` *(published)*: its command at 02h, its
// status written at 03h.
void Mscdex::request(Cpu &cpu, char drive, uint32_t header) {
    const auto found = _discs.find(drive);
    Disc *disc = found == _discs.end() ? nullptr : found->second.get();
    uint8_t *p = at(cpu, header, 0x1b);
    if (!p)
        return;
    uint16_t status = kDone;
    switch (p[2]) {
    case 0x03: // IOCTL input, its block by the far pointer at 0Eh
        status = ioctlInput(cpu, disc, linear(read32(cpu, header + 0x0e)));
        break;
    case 0x0c:
        status = ioctlOutput(cpu, linear(read32(cpu, header + 0x0e)));
        break;
    case 0x83: // seeking: taken
        break;
    case 0x84: { // playing from a sector, by HSG or Red Book address, for a count of them
        if (!disc) {
            status = kError | kNotReady;
            break;
        }
        uint32_t start = read32(cpu, header + 0x0e);
        if (p[0x0d] == 1)
            start = fromRedBook(start);
        const uint32_t count = read32(cpu, header + 0x12);
        if (start >= disc->leadOut()) {
            status = kError | kSectorNotFound;
            break;
        }
        if (count)
            play(drive, start, std::min(disc->leadOut(), start + count));
        break;
    }
    case 0x85: // stopping: what plays is paused; a pause is forgotten
        if (playing())
            pause();
        else
            _play = Play{};
        break;
    case 0x88: // resuming a pause
        if (_play.active && _play.paused)
            play(_play.drive, _play.resumeAt, _play.end);
        else
            status = kError | 0x0c; // general failure: nothing to resume
        break;
    case 0x80: // reading sectors, cooked
    case 0x82: {
        if (!disc) {
            status = kError | kNotReady;
            break;
        }
        const uint32_t count = read16(cpu, header + 0x12);
        uint32_t first = read32(cpu, header + 0x14);
        if (p[0x0d] == 1)
            first = fromRedBook(first);
        if (p[2] == 0x82 || count == 0)
            break;
        if (p[0x18] != 0) { // raw: not read
            status = kError | kUnknownCommand;
            break;
        }
        uint8_t *to = at(cpu, linear(read32(cpu, header + 0x0e)), count * kSector);
        if (!to || disc->read(first, count, to))
            status = kError | kSectorNotFound;
        _lastSector = first + count;
        break;
    }
    default:
        if (onUnsupported)
            onUnsupported(uint16_t(0x1510));
        status = kError | kUnknownCommand;
        break;
    }
    if (playing())
        status |= kBusy;
    write16(cpu, header + 3, status);
}

bool Mscdex::interrupt(Cpu &cpu, bool real) {
    const uint16_t ax = uint16_t(cpu.reg[Cpu::EAX]);
    if ((ax >> 8) != 0x15 || _drives.empty())
        return false;
    const uint32_t mask = real ? 0xffffu : 0xffffffffu;
    const uint32_t buffer = cpu.segmentBase(Cpu::kEs) + (cpu.reg[Cpu::EBX] & mask);
    const char drive = char('A' + uint16_t(cpu.reg[Cpu::ECX]));
    const bool cd = _drives.find(drive) != std::string::npos;
    switch (ax) {
    case 0x1500: // the drives: how many, and the first, from A: as 0
        setLow(cpu, Cpu::EBX, uint16_t(_drives.size()));
        setLow(cpu, Cpu::ECX, uint16_t(_drives[0] - 'A'));
        return true;
    case 0x150b: // whether drive CX is a CD's
        setLow(cpu, Cpu::EAX, cd ? 0x5ad8 : 0);
        setLow(cpu, Cpu::EBX, 0xadad);
        return true;
    case 0x150c: // the version: 2.21
        setLow(cpu, Cpu::EBX, 0x0215);
        return true;
    case 0x150d: // the drives' numbers at ES:BX, a byte each
        for (size_t i = 0; i < _drives.size(); ++i)
            if (uint8_t *p = at(cpu, buffer + uint32_t(i), 1))
                *p = uint8_t(_drives[i] - 'A');
        return true;
    case 0x1505: { // a volume descriptor, from sector 16: its type in AX
        const auto found = _discs.find(drive);
        uint8_t *to = at(cpu, buffer, kSector);
        if (!cd) {
            cpu.eflags |= Cpu::CF;
            setLow(cpu, Cpu::EAX, 15);
        } else if (found == _discs.end() || !to || found->second->read(16 + uint16_t(cpu.reg[Cpu::EDX]), 1, to)) {
            cpu.eflags |= Cpu::CF;
            setLow(cpu, Cpu::EAX, 21);
        } else {
            cpu.eflags &= ~Cpu::CF;
            setLow(cpu, Cpu::EAX, to[0] == 1 || to[0] == 0xff ? to[0] : 0);
        }
        return true;
    }
    case 0x1510:
        if (!cd) {
            cpu.eflags |= Cpu::CF;
            setLow(cpu, Cpu::EAX, 15);
            return true;
        }
        cpu.eflags &= ~Cpu::CF;
        request(cpu, drive, buffer);
        return true;
    default:
        if (onUnsupported)
            onUnsupported(ax);
        cpu.eflags |= Cpu::CF;
        setLow(cpu, Cpu::EAX, 0x0001); // invalid function
        return true;
    }
}

void Mscdex::sync(SavedState &s) {
    s.part("mscdex");
    s.io(_header);
    s.io(_play.drive);
    s.io(_play.active);
    s.io(_play.paused);
    s.io(_play.start);
    s.io(_play.end);
    s.io(_play.from);
    s.io(_play.discFrom);
    s.io(_play.to);
    s.io(_play.resumeAt);
    s.io(_lastSector);
    s.io(_channels);
    if (s.isLoading()) {
        _samples.close();
        _samplesFile.clear();
    }
}

} // namespace reluva::dos
