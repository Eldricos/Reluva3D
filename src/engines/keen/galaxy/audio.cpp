// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/audio.h"

#include "audio/pc_speaker.h"
#include "common/bytes.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

using Bytes = std::vector<uint8_t>;

constexpr size_t kSoundHeader = 6;
constexpr size_t kInstrumentBytes = 16;
constexpr uint16_t kNoteDivisor = 60; // 0x19035

// An AdLib's registers, for its first voice, which the sounds are played on.
constexpr uint8_t kLastRegister = 0xf5;
constexpr uint8_t kWaveforms = 0x01; // may be chosen if bit 5 is set
constexpr uint8_t kFrequency = 0xa0;
constexpr uint8_t kKey = 0xb0;
constexpr uint8_t kKeyOn = 0x20;
constexpr uint8_t kRhythm = 0xbd;
constexpr std::array<uint8_t, 5> kOperatorRegisters = {0x20, 0x40, 0x60, 0x80, 0xe0};
constexpr uint8_t kCarrier = 3; // the second operator's, after the first's

Error unpack(std::span<const uint8_t> file, const Program &program, size_t chunk, Bytes &out) {
    const auto &offsets = program.audioOffsets();
    const Error damaged = Error::fail("part " + std::to_string(chunk) + " is damaged");
    const auto data = file.subspan(offsets[chunk], offsets[chunk + 1] - offsets[chunk]);
    const size_t size = data.size() < 4 ? 0 : readLE32(data.data());
    if (size < 2 || size > 0x1'0000)
        return damaged;
    return program.audioDictionary().unpack(data.subspan(4), size, out) ? Error::success() : damaged;
}

// A sound's notes after `header` bytes, and one byte more that isn't played.
bool readNotes(const Bytes &chunk, size_t header, Bytes &out) {
    if (chunk.size() < header)
        return false;
    const size_t count = readLE32(chunk.data());
    if (count != chunk.size() - header - 1)
        return false;
    out.assign(chunk.begin() + ptrdiff_t(header), chunk.end() - 1);
    return true;
}

Error readSong(const Bytes &chunk, Song &out) {
    const size_t size = readLE16(chunk.data());
    if (size % 4 || size + 2 != chunk.size())
        return Error::fail("");
    for (size_t at = 2; at < chunk.size(); at += 4)
        out.writes.push_back({chunk[at], chunk[at + 1], readLE16(&chunk[at + 2])});
    return Error::success();
}

} // namespace

Error readAudio(std::span<const uint8_t> file, const Program &program, Audio &out) {
    out = {};
    const auto &offsets = program.audioOffsets();
    const size_t sounds = program.sounds();
    // The songs start before the end given to the sounds, which is from a
    // file with more in it.
    const auto songs = offsets.begin() + ptrdiff_t(3 * sounds);
    if (!std::is_sorted(offsets.begin(), songs) || !std::is_sorted(songs, offsets.end()) ||
        *(songs - 1) > file.size() || offsets.back() != file.size())
        return Error::fail("it doesn't match the program");
    Bytes chunk;
    const auto fault = [](size_t number) { return Error::fail("part " + std::to_string(number) + " is damaged"); };
    for (size_t i = 0; i < sounds; ++i) {
        if (Error err = unpack(file, program, i, chunk))
            return err;
        SpeakerSound &sound = out.speaker.emplace_back();
        if (!readNotes(chunk, kSoundHeader, sound.notes))
            return fault(i);
        sound.priority = readLE16(&chunk[4]);
    }
    for (size_t i = sounds; i < 2 * sounds; ++i) {
        if (Error err = unpack(file, program, i, chunk))
            return err;
        AdLibSound &sound = out.adLib.emplace_back();
        if (!readNotes(chunk, kSoundHeader + kInstrumentBytes + 1, sound.notes))
            return fault(i);
        sound.priority = readLE16(&chunk[4]);
        std::copy_n(chunk.begin() + kSoundHeader, sound.instrument.size(), sound.instrument.begin());
        sound.block = chunk[kSoundHeader + kInstrumentBytes] & 7;
    }
    // A third of each sound, recorded, was planned for: every one is empty.
    for (size_t i = 2 * sounds; i + 1 < 3 * sounds; ++i)
        if (offsets[i + 1] != offsets[i])
            return fault(i);
    for (size_t i = 3 * sounds; i + 1 < offsets.size(); ++i) {
        if (Error err = unpack(file, program, i, chunk))
            return err;
        if (readSong(chunk, out.songs.emplace_back()))
            return fault(i);
    }
    return Error::success();
}

void startAdLib(audio::AdLib &chip) {
    for (int reg = 1; reg <= kLastRegister; ++reg)
        chip.write(uint8_t(reg), 0);
    chip.write(kWaveforms, 0x20);
}

audio::Sound toSound(const SpeakerSound &sound, int rate) {
    // The speaker is turned off as the last note is given to it (0x1885f).
    std::vector<uint16_t> divisors;
    for (size_t i = 0; i + 1 < sound.notes.size(); ++i)
        divisors.push_back(uint16_t(sound.notes[i] * kNoteDivisor));
    // It's left alone while a note stays the same (0x18820).
    return audio::speakerSound(divisors, {kSoundClocks, false}, rate);
}

audio::Sound toSound(const AdLibSound &sound, int rate) {
    audio::AdLib chip(rate);
    startAdLib(chip);
    // Each register for the first operator, then for the second (0x18901).
    for (const uint8_t carrier : {uint8_t(0), kCarrier})
        for (size_t i = 0; i < kOperatorRegisters.size(); ++i)
            chip.write(uint8_t(kOperatorRegisters[i] + carrier), sound.instrument[i * 2 + (carrier ? 1 : 0)]);
    audio::Sound out;
    out.rate = chip.rate();
    out.channels = 1;
    const auto playTo = [&](size_t step) {
        const size_t start = out.samples.size();
        const auto end = size_t(uint64_t(step) * kSoundClocks * uint64_t(out.rate) / audio::kPcTimerClock);
        if (end > start) {
            out.samples.resize(end);
            chip.read(&out.samples[start], end - start);
        }
    };
    for (size_t i = 0; i < sound.notes.size(); ++i) {
        if (sound.notes[i] == 0) {
            chip.write(kKey, 0);
        } else {
            chip.write(kFrequency, sound.notes[i]);
            chip.write(kKey, uint8_t(kKeyOn | sound.block << 2));
        }
        if (i + 1 < sound.notes.size())
            playTo(i + 1);
    }
    // The key's let go as the last note is played (0x18ae4), and the sound fades as its instrument does.
    chip.write(kKey, 0);
    constexpr size_t kFade = 70; // steps: half a second, more than any of theirs takes
    playTo(sound.notes.size() + kFade);
    while (!out.samples.empty() && out.samples.back() == 0)
        out.samples.pop_back();
    return out;
}

SongStream::SongStream(std::shared_ptr<const Song> song, int rate, int times)
    : _song(std::move(song)), _chip(rate), _times(times) {
    startAdLib(_chip);
}

void SongStream::tick() {
    // As the games do it (0x18b1e): the wait after a song's last write
    // isn't kept, and it starts over at the next tick.
    const auto &writes = _song->writes;
    while (_next < writes.size() && _due <= _clock) {
        const Song::Write &write = writes[_next++];
        _chip.write(write.reg, write.value);
        _due = _clock + write.ticks;
    }
    ++_clock;
    if (_next == writes.size()) {
        _next = 0;
        _clock = 0;
        _due = 0;
        ++_played;
    }
}

int SongStream::read(int16_t *out, int samples) {
    int done = 0;
    while (done < samples && !ended()) {
        if (_left <= 0) {
            tick();
            _left += int64_t(kSongClocks) * _chip.rate();
            continue;
        }
        const int count = std::min(samples - done, int((_left + audio::kPcTimerClock - 1) / audio::kPcTimerClock));
        _chip.read(out + done, size_t(count));
        _left -= int64_t(count) * audio::kPcTimerClock;
        done += count;
    }
    return done;
}

uint32_t songTicks(const Song &song) {
    uint32_t ticks = 1;
    for (size_t i = 0; i + 1 < song.writes.size(); ++i)
        ticks += song.writes[i].ticks;
    return ticks;
}

} // namespace reluva::keen::galaxy
