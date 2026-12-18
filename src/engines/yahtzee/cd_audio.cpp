// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/cd_audio.h"

#include "audio/mixer.h"
#include "audio/decode.h"
#include "common/fs.h"
#include "common/stream.h"
#include "emulation/x86/win32.h"
#include "engines/yahtzee/host.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <set>
#include <utility>

namespace reluva::yahtzee {

namespace {

constexpr uint32_t kOpen = 0x0803;
constexpr uint32_t kClose = 0x0804;
constexpr uint32_t kPlay = 0x0806;
constexpr uint32_t kStop = 0x0808;
constexpr uint32_t kSet = 0x080d;
constexpr uint32_t kStatus = 0x0814;
constexpr uint32_t kFrom = 4;
constexpr uint32_t kTo = 8;
constexpr uint32_t kStatusTrack = 0x10;
constexpr uint32_t kSetTimeFormat = 0x400;
constexpr uint32_t kInvalidDeviceId = 257;
constexpr uint32_t kUnsupportedFunction = 274;
constexpr uint32_t kOutOfRange = 282;
constexpr uint32_t kInvalidParameter = 305;
constexpr uint32_t kDeviceNotInstalled = 306;

struct Track {
    std::filesystem::path file;
    uint32_t start = 0;
    uint32_t length = 0;
};

std::shared_ptr<audio::Sound> readTrack(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    auto sound = std::make_shared<audio::Sound>();
    if (!readFile(path, bytes) || audio::decodeSound(bytes, *sound) || sound->rate <= 0 || !sound->frames())
        return {};
    return sound;
}

class CdAudio {
public:
    CdAudio(audio::Mixer *mixer, const x86::Win32Process &process, std::function<void(const std::string &)> log)
        : _mixer(mixer), _process(process), _log(std::move(log)) {}
    ~CdAudio() {
        if (_handle)
            _mixer->stop(_handle);
    }

    uint32_t command(x86::Cpu &cpu) {
        const uint32_t id = cpu.arg(0);
        const uint32_t message = cpu.arg(1);
        const uint32_t flags = cpu.arg(2);
        const uint32_t data = cpu.arg(3);
        if (message == kOpen) {
            if (!data || !cpu.valid(data, 12))
                return kInvalidParameter;
            constexpr uint32_t kOpenTypeId = 0x1000;
            constexpr uint32_t kCdAudio = 516;
            if (!_mixer || !(flags & kOpenTypeId) || cpu.read32(data + 8) != kCdAudio)
                return kDeviceNotInstalled;
            if (!_scanned)
                scanTracks();
            if (!_duration)
                return kDeviceNotInstalled;
            const uint32_t device = _nextId++;
            _open.insert(device);
            cpu.write32(data + 4, device);
            return 0;
        }
        if (!_open.contains(id))
            return kInvalidDeviceId;
        switch (message) {
        case kClose:
            if (id == _playingDevice)
                stop();
            _open.erase(id);
            return 0;
        case kStop:
            stop();
            return 0;
        case kSet:
            // Miles requests MCI_FORMAT_MILLISECONDS (MSS32.DLL+0x118bc).
            if (!(flags & kSetTimeFormat))
                return kUnsupportedFunction;
            if (!data || !cpu.valid(data, 8))
                return kInvalidParameter;
            return cpu.read32(data + 4) == 0 ? 0 : kUnsupportedFunction;
        case kStatus:
            return status(cpu, data, flags);
        case kPlay:
            if (!data || !cpu.valid(data, 12))
                return kInvalidParameter;
            return play(id, flags & kFrom ? cpu.read32(data + 4) : position(),
                        flags & kTo ? cpu.read32(data + 8) : _duration);
        default:
            return kUnsupportedFunction;
        }
    }

private:
    void scanTracks() {
        _scanned = true;
        // Track 1 is the data track. Ripped audio keeps the disc's numbering.
        for (unsigned number = 2; number < _tracks.size(); ++number) {
            Track &track = _tracks[number];
            track.start = _duration;
            std::shared_ptr<audio::Sound> sound;
            for (const char drive : {'C', 'D'}) {
                for (const std::string &name : cdTrackNames(number)) {
                    const auto path = retailFile(_process, name, std::string_view(&drive, 1));
                    if (path.empty())
                        continue;
                    sound = readTrack(path);
                    if (sound) {
                        track.file = path;
                        break;
                    }
                }
                if (sound)
                    break;
            }
            if (!sound)
                continue;
            track.length = uint32_t((uint64_t(sound->frames()) * 1000 + uint32_t(sound->rate) - 1) / sound->rate);
            _duration += track.length;
            _lastTrack = number;
        }
    }

    uint32_t position() const {
        if (!_handle)
            return _from;
        if (!_mixer->isPlaying(_handle))
            return _to;
        return std::min(_to, _from + uint32_t(_mixer->position(_handle) * 1000 / _rate));
    }

    uint32_t status(x86::Cpu &cpu, uint32_t data, uint32_t flags) const {
        if (!data || !cpu.valid(data, 16))
            return kInvalidParameter;
        const uint32_t track = (flags & kStatusTrack) ? cpu.read32(data + 12) : 0;
        if (track > _lastTrack)
            return kOutOfRange;
        uint32_t value = 0;
        switch (cpu.read32(data + 8)) {
        case 1: // MCI_STATUS_LENGTH
            value = track ? _tracks[track].length : _duration;
            break;
        case 2: // MCI_STATUS_POSITION
            value = track ? _tracks[track].start : position();
            break;
        case 3: // MCI_STATUS_NUMBER_OF_TRACKS
            value = _lastTrack;
            break;
        case 4: // MCI_STATUS_MODE
            value = _mixer->isPlaying(_handle) ? 0x20e : 0x20d;
            break;
        case 5: // MCI_STATUS_MEDIA_PRESENT
        case 7: // MCI_STATUS_READY
            value = 1;
            break;
        default:
            return kUnsupportedFunction;
        }
        cpu.write32(data + 4, value);
        return 0;
    }

    uint32_t play(uint32_t device, uint32_t from, uint32_t to) {
        const auto track = std::find_if(_tracks.begin(), _tracks.end(), [from](const Track &item) {
            return item.length && from >= item.start && from < item.start + item.length;
        });
        if (track == _tracks.end() || to <= from || to > track->start + track->length)
            return kOutOfRange;
        const auto sound = readTrack(track->file);
        if (!sound)
            return kDeviceNotInstalled;
        const auto frame = [&](uint32_t ms) {
            return std::min(sound->frames(), size_t(uint64_t(ms - track->start) * uint32_t(sound->rate) / 1000));
        };
        const size_t first = frame(from) * size_t(sound->channels);
        const size_t last = frame(to) * size_t(sound->channels);
        if (first >= last)
            return kOutOfRange;
        stop();
        sound->samples.resize(last);
        sound->samples.erase(sound->samples.begin(), sound->samples.begin() + std::ptrdiff_t(first));
        _handle = _mixer->play(sound, audio::SoundType::kMusic);
        _playingDevice = device;
        _from = from;
        _to = to;
        _rate = sound->rate;
        if (_log && _handle)
            _log("CD music track " + std::to_string(track - _tracks.begin()) + " from " +
                 track->file.filename().string() + "\n");
        return _handle ? 0 : kDeviceNotInstalled;
    }

    void stop() {
        _from = position();
        _mixer->stop(_handle);
        _handle = audio::kNoSound;
        _playingDevice = 0;
    }

    audio::Mixer *_mixer;
    const x86::Win32Process &_process;
    std::function<void(const std::string &)> _log;
    std::array<Track, 100> _tracks;
    std::set<uint32_t> _open;
    bool _scanned = false;
    uint32_t _nextId = 1;
    uint32_t _lastTrack = 1;
    uint32_t _duration = 0;
    audio::SoundHandle _handle = audio::kNoSound;
    uint32_t _playingDevice = 0;
    uint32_t _from = 0;
    uint32_t _to = 0;
    int _rate = 1;
};

} // namespace

std::string cdTrackStem(unsigned number) {
    return (number < 10 ? "track0" : "track") + std::to_string(number);
}

std::vector<std::string> cdTrackNames(unsigned number) {
    std::vector<std::string> names;
    const std::string padded = cdTrackStem(number);
    const std::string unpadded = "track" + std::to_string(number);
    for (std::string_view subdir : {"", "MUSIC/"}) {
        for (std::string_view extension : {".wav", ".mp3"}) {
            names.push_back(std::string(subdir) + padded + std::string(extension));
            if (padded != unpadded)
                names.push_back(std::string(subdir) + unpadded + std::string(extension));
        }
    }
    return names;
}

std::vector<std::filesystem::path> cdTrackFiles(const std::filesystem::path &folder, unsigned number) {
    std::vector<std::filesystem::path> found;
    if (folder.empty())
        return found;
    for (const std::string &name : cdTrackNames(number))
        if (const auto path = fs::findFile(folder, name))
            found.push_back(*path);
    return found;
}

void addCdAudio(x86::Win32Process &process, audio::Mixer *mixer) {
    const auto cd = std::make_shared<CdAudio>(mixer, process, process.output);
    process.provideStdcall("WINMM.dll", "mciSendCommandA", 4, [cd](x86::Cpu &cpu) { return cd->command(cpu); });
}

} // namespace reluva::yahtzee
