// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/sound_blaster.h"

#include "common/maths.h"

#include <algorithm>

namespace reluva::pc {

namespace {

// Each command's parameter bytes, after it (Creative's hardware programming guide).
size_t parameters(uint8_t command) {
    if (command >= 0xb0 && command <= 0xcf)
        return 3; // the mode, then the length less 1, low byte first
    switch (command) {
    case 0x10:
    case 0x38:
    case 0x40:
    case 0xe0:
    case 0xe2:
    case 0xe4:
    case 0xf9:
        return 1;
    case 0x14:
    case 0x16:
    case 0x17:
    case 0x24:
    case 0x41:
    case 0x42:
    case 0x48:
    case 0x74:
    case 0x75:
    case 0x76:
    case 0x77:
    case 0x80:
        return 2;
    default:
        return 0;
    }
}

// A level of the 16's mixer, 0 to 31 in 2 dB steps from -62 dB, as a gain in 4096ths.
int levelGain(int level) {
    static const std::array<int, 32> kGains = [] {
        std::array<int, 32> g{};
        for (int l = 0; l < 32; ++l)
            g[size_t(l)] = int(maths::pow(10.0, double(l - 31) * 2.0 / 20.0) * 4096.0 + 0.5);
        return g;
    }();
    return kGains[size_t(std::clamp(level, 0, 31))];
}

// The Pro's 4-bit levels on the 16's scale, 15 its loudest *(guessed)*.
int proLevel(uint8_t nibble) {
    return (nibble & 15) * 2 + 1;
}

constexpr uint8_t kResetReply = 0xaa;

} // namespace

SoundBlaster::SoundBlaster(Scheduler &scheduler, Dma &dma, const Settings &settings)
    : _scheduler(scheduler), _dma(dma), _settings(settings), _origin(scheduler.now()) {
    mixerReset();
    // As its setup leaves it at the machine's start, the volumes up *(guessed)*:
    // the card's own reset levels are left for a program's mixer reset.
    if (_settings.model == Model::kSb16)
        for (uint8_t r = 0x30; r <= 0x35; ++r)
            _mixer[r] = 0xf8;
    else
        _mixer[0x04] = _mixer[0x22] = _mixer[0x26] = 0xff;
}

void SoundBlaster::map(PortBus &bus) {
    const uint16_t b = _settings.base;
    if (_settings.model != Model::kSb20)
        bus.map(b + 0x4, 2, this);
    bus.map(b + 0x6, 1, this);
    bus.map(b + 0xa, 1, this);
    bus.map(b + 0xc, 1, this);
    bus.map(b + 0xe, 1, this);
    if (_settings.model == Model::kSb16)
        bus.map(b + 0xf, 1, this);
}

std::string SoundBlaster::blaster(uint16_t midiPort) const {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string s = "A";
    s += kHex[(_settings.base >> 8) & 15];
    s += kHex[(_settings.base >> 4) & 15];
    s += kHex[_settings.base & 15];
    s += " I" + std::to_string(_settings.irq) + " D" + std::to_string(_settings.dma);
    // The type: 1 the 1.0 and 2.0, 3 the 2.0, 2 the Pro, 4 the Pro 2, 6 the 16 (Creative's setup).
    if (_settings.model == Model::kSb16) {
        s += " H" + std::to_string(_settings.highDma);
        if (midiPort)
            s += std::string(" P") + kHex[(midiPort >> 8) & 15] + kHex[(midiPort >> 4) & 15] + kHex[midiPort & 15];
        s += " T6";
    } else
        s += _settings.model == Model::kSb20 ? " T3" : _settings.model == Model::kSbPro ? " T2" : " T4";
    return s;
}

uint8_t SoundBlaster::in(uint16_t port) {
    switch (port - _settings.base) {
    case 0x5:
        return mixerRead();
    case 0xa: {
        if (_replies.empty())
            return 0xff;
        const uint8_t v = _replies.front();
        _replies.pop_front();
        return v;
    }
    case 0xc:
        return 0x7f; // bit 7 clear: ready for a byte; it takes them as fast as they come
    case 0xe:
        if (_irq8) {
            _irq8 = false;
            updateIrq();
        }
        return _replies.empty() ? 0x7f : 0xff;
    case 0xf:
        if (_irq16) {
            _irq16 = false;
            updateIrq();
        }
        return 0xff;
    default:
        return 0xff;
    }
}

void SoundBlaster::out(uint16_t port, uint8_t value) {
    switch (port - _settings.base) {
    case 0x4:
        _mixerIndex = value;
        return;
    case 0x5:
        mixerWrite(value);
        return;
    case 0x6:
        // 1 then 0: the DSP resets, and says so with AAh.
        if (value & 1)
            _resetHigh = true;
        else if (_resetHigh) {
            _resetHigh = false;
            reset();
            reply(kResetReply);
        }
        return;
    case 0xc:
        write(value);
        return;
    default:
        return;
    }
}

void SoundBlaster::reset() {
    stop();
    _replies.clear();
    _inCommand = false;
    _parameters.clear();
    _speaker = false;
    _irq8 = _irq16 = false;
    _direct = 0;
    _blockUnits = 0x7ff;
    updateIrq();
}

void SoundBlaster::write(uint8_t value) {
    if (!_inCommand) {
        _command = value;
        _needs = parameters(value);
        _parameters.clear();
        _inCommand = true;
    } else {
        _parameters.push_back(value);
    }
    if (_parameters.size() >= _needs) {
        _inCommand = false;
        command();
    }
}

void SoundBlaster::command() {
    const bool sb16 = _settings.model == Model::kSb16;
    const auto word = [this](size_t at) { return uint32_t(_parameters[at] | (_parameters[at + 1] << 8)); };
    const uint8_t c = _command;
    if ((c >= 0xb0 && c <= 0xcf) && sb16) {
        // Bit 3 recording, bit 2 auto-initialise; the mode's bit 4 signed, 5 stereo.
        const uint8_t mode = _parameters[0];
        start(c < 0xc0, (c & 0x04) != 0, (c & 0x08) != 0, word(1) + 1, (mode & 0x20) != 0, (mode & 0x10) != 0);
        _transfer.frameRate = legacyRate();
        startBlock(_scheduler.now());
        return;
    }
    const bool proStereo = _settings.model != Model::kSb20 && !sb16 && (_mixer[0x0e] & 0x02);
    switch (c) {
    case 0x10:
        _direct = int16_t((int(_parameters[0]) - 128) * 256);
        return;
    case 0x14:
    case 0x24:
        start(false, false, c == 0x24, word(0) + 1, proStereo, false);
        _transfer.frameRate = legacyRate() / (proStereo ? 2 : 1);
        startBlock(_scheduler.now());
        return;
    case 0x1c:
    case 0x2c:
    case 0x90:
    case 0x98:
    case 0x91:
    case 0x99:
        start(false, c != 0x91 && c != 0x99, c == 0x2c || c >= 0x98, uint32_t(_blockUnits) + 1, proStereo, false);
        _transfer.frameRate = legacyRate() / (proStereo ? 2 : 1);
        startBlock(_scheduler.now());
        return;
    case 0x20:
        reply(0x80); // silence, from a microphone that isn't there
        return;
    case 0x38:
        return; // a MIDI byte to nowhere: the card's MIDI port isn't here
    case 0x40:
        _timeConstant = _parameters[0];
        _rate = 0;
        return;
    case 0x41:
    case 0x42:
        if (!sb16)
            break;
        _rate = std::clamp(uint32_t((_parameters[0] << 8) | _parameters[1]), 5000u, 45000u);
        return;
    case 0x45:
    case 0x47:
        if (!sb16)
            break;
        _transfer.lastBlock = false;
        return;
    case 0x48:
        _blockUnits = uint16_t(word(0));
        return;
    case 0x80:
        start(false, false, false, word(0) + 1, false, false);
        _transfer.silence = true;
        _transfer.frameRate = legacyRate();
        startBlock(_scheduler.now());
        return;
    case 0xa0:
    case 0xa8:
        return; // the Pro's recording in mono or stereo: it records silence either way
    case 0xd0:
    case 0xd5:
        if (_transfer.active && _transfer.sixteen == (c == 0xd5) && !_transfer.paused) {
            produceTo(_scheduler.now());
            if (_transfer.endSet)
                _scheduler.cancel(_transfer.end);
            _transfer.endSet = false;
            _transfer.paused = true;
        }
        return;
    case 0xd4:
    case 0xd6:
        if (_transfer.active && _transfer.sixteen == (c == 0xd6) && _transfer.paused) {
            _transfer.paused = false;
            startBlock(_scheduler.now());
        }
        return;
    case 0xd1:
        _speaker = true;
        return;
    case 0xd3:
        _speaker = false;
        return;
    case 0xd8:
        reply(_speaker ? 0xff : 0x00);
        return;
    case 0xd9:
    case 0xda:
        if (_transfer.active && _transfer.sixteen == (c == 0xd9))
            _transfer.lastBlock = true;
        return;
    case 0xe0:
        reply(uint8_t(~_parameters[0]));
        return;
    case 0xe1: { // the DSP's version, major then minor
        static constexpr uint8_t kVersions[][2] = {{2, 1}, {3, 0}, {3, 2}, {4, 5}};
        const auto &v = kVersions[size_t(_settings.model)];
        reply(v[0]);
        reply(v[1]);
        return;
    }
    case 0xe4:
        _test = _parameters[0];
        return;
    case 0xe8:
        reply(_test);
        return;
    case 0xf2:
        raise(false);
        return;
    case 0xf3:
        if (!sb16)
            break;
        raise(true);
        return;
    default:
        break;
    }
    if (std::find(_told.begin(), _told.end(), c) == _told.end()) {
        _told.push_back(c);
        if (onUnsupported)
            onUnsupported(c);
    }
}

uint32_t SoundBlaster::legacyRate() const {
    // 41h's rate on the 16 if it was set last; else the time constant's,
    // all channels' samples together: 256 - 1000000 / rate.
    if (_rate && _settings.model == Model::kSb16)
        return _rate;
    return 1000000u / uint32_t(256 - _timeConstant);
}

void SoundBlaster::start(bool sixteen, bool autoInit, bool input, uint32_t units, bool stereo, bool isSigned) {
    stop();
    Transfer &t = _transfer;
    t.active = true;
    t.sixteen = sixteen;
    t.autoInit = autoInit;
    t.input = input;
    t.units = units;
    t.stereo = stereo;
    t.isSigned = isSigned;
}

uint64_t SoundBlaster::frameCycle(uint64_t frame) const {
    const Transfer &t = _transfer;
    return t.start + (frame - t.startFrame) * kClockRate / std::max<uint32_t>(t.frameRate, 1);
}

uint64_t SoundBlaster::blockFrames() const {
    const uint64_t frames = _transfer.units / (_transfer.stereo ? 2 : 1);
    return std::max<uint64_t>(frames, 1);
}

void SoundBlaster::startBlock(uint64_t at) {
    Transfer &t = _transfer;
    t.start = at;
    t.startFrame = t.played;
    t.end = _scheduler.schedule(frameCycle(blockFrames()), [this](uint64_t when) { blockEnded(when); });
    t.endSet = true;
}

void SoundBlaster::blockEnded(uint64_t at) {
    Transfer &t = _transfer;
    t.endSet = false;
    produceTo(at);
    advanceDsp(at);
    raise(t.sixteen);
    if (t.autoInit && !t.lastBlock) {
        t.played = 0;
        startBlock(at);
    } else {
        stop();
    }
}

void SoundBlaster::stop() {
    if (_transfer.endSet)
        _scheduler.cancel(_transfer.end);
    _transfer = Transfer{};
    _left = _right = _lastLeft = _lastRight = 0;
}

void SoundBlaster::advanceDsp(uint64_t cycle) {
    Transfer &t = _transfer;
    while (t.active && !t.paused && t.played < blockFrames() && frameCycle(t.played) <= cycle) {
        takeFrame();
        ++t.played;
    }
}

void SoundBlaster::takeFrame() {
    const Transfer &t = _transfer;
    if (t.silence) {
        _lastLeft = _left = _right = _lastRight = 0;
        return;
    }
    const int channel = t.sixteen ? _settings.highDma : _settings.dma;
    const size_t size = t.sixteen ? 2 : 1;
    const size_t bytes = size * (t.stereo ? 2 : 1);
    std::array<uint8_t, 4> raw{};
    if (t.input) {
        // Silence recorded: 80h in an unsigned byte, 0 otherwise.
        raw.fill(!t.sixteen && !t.isSigned ? 0x80 : 0x00);
        _dma.write(channel, raw.data(), bytes);
        _left = _right = 0;
        return;
    }
    const size_t got = _dma.read(channel, raw.data(), bytes);
    const auto sample = [&](size_t i) -> int16_t {
        if ((i + 1) * size > got)
            return 0;
        if (t.sixteen) {
            const uint16_t w = uint16_t(raw[i * 2] | (raw[i * 2 + 1] << 8));
            return int16_t(t.isSigned ? w : w ^ 0x8000);
        }
        return int16_t((t.isSigned ? int(int8_t(raw[i])) : int(raw[i]) - 128) * 256);
    };
    _lastLeft = _left;
    _lastRight = _right;
    _left = sample(0);
    _right = t.stereo ? sample(1) : _left;
}

void SoundBlaster::raise(bool sixteen) {
    (sixteen ? _irq16 : _irq8) = true;
    updateIrq();
}

void SoundBlaster::updateIrq() {
    const bool line = _irq8 || _irq16;
    if (line == _line)
        return;
    _line = line;
    if (onIrq)
        onIrq(_settings.irq, line);
}

void SoundBlaster::produceTo(uint64_t cycle) {
    const bool muted = !_speaker && _settings.model != Model::kSb16; // the 16's speaker is always on
    const int64_t left = int64_t(voiceGain(false)) * masterGain(false);
    const int64_t right = int64_t(voiceGain(true)) * masterGain(true);
    while (true) {
        const uint64_t at = _origin + _frames * kClockRate / kOutputRate;
        if (at > cycle)
            break;
        advanceDsp(at);
        int l = _direct;
        int r = _direct;
        if (_transfer.active && _transfer.played) {
            // A line from the last sample to this one over its time *(guessed:
            // as the card's output filter smooths the steps)*.
            const uint64_t from = frameCycle(_transfer.played - 1);
            const uint64_t period = std::max<uint64_t>(frameCycle(_transfer.played) - from, 1);
            const int64_t f = int64_t(std::min<uint64_t>(at - from, period) * 4096 / period);
            l = int(_lastLeft + ((_left - _lastLeft) * f >> 12));
            r = int(_lastRight + ((_right - _lastRight) * f >> 12));
        } else if (_transfer.active) {
            l = _left;
            r = _right;
        }
        if (muted)
            l = r = 0;
        _pending.push_back(int16_t(std::clamp<int64_t>((l * left) >> 24, -32768, 32767)));
        _pending.push_back(int16_t(std::clamp<int64_t>((r * right) >> 24, -32768, 32767)));
        ++_frames;
    }
}

void SoundBlaster::produce(std::vector<int16_t> &out) {
    produceTo(_scheduler.now());
    out.insert(out.end(), _pending.begin(), _pending.end());
    _pending.clear();
}

int SoundBlaster::voiceGain(bool right) const {
    switch (_settings.model) {
    case Model::kSb20:
        return 4096;
    case Model::kSb16:
        return levelGain(_mixer[right ? 0x33 : 0x32] >> 3);
    default:
        return levelGain(proLevel(uint8_t(right ? _mixer[0x04] : _mixer[0x04] >> 4)));
    }
}

int SoundBlaster::masterGain(bool right) const {
    switch (_settings.model) {
    case Model::kSb20:
        return 4096;
    case Model::kSb16:
        return levelGain(_mixer[right ? 0x31 : 0x30] >> 3);
    default:
        return levelGain(proLevel(uint8_t(right ? _mixer[0x22] : _mixer[0x22] >> 4)));
    }
}

std::pair<int, int> SoundBlaster::fmGain() const {
    switch (_settings.model) {
    case Model::kSb20:
        return {4096, 4096};
    case Model::kSb16:
        return {int(int64_t(levelGain(_mixer[0x34] >> 3)) * masterGain(false) >> 12),
                int(int64_t(levelGain(_mixer[0x35] >> 3)) * masterGain(true) >> 12)};
    default:
        return {int(int64_t(levelGain(proLevel(_mixer[0x26] >> 4))) * masterGain(false) >> 12),
                int(int64_t(levelGain(proLevel(_mixer[0x26]))) * masterGain(true) >> 12)};
    }
}

void SoundBlaster::mixerReset() {
    _mixer.fill(0);
    if (_settings.model == Model::kSb16) {
        // The 16's reset levels (Creative's hardware programming guide): -14 dB for
        // the master, voice and FM, the others off.
        for (uint8_t r = 0x30; r <= 0x35; ++r)
            _mixer[r] = 0xc0;
        _mixer[0x3c] = 0x1f;
        _mixer[0x3d] = 0x15;
        _mixer[0x3e] = 0x0b;
        for (uint8_t r = 0x44; r <= 0x47; ++r)
            _mixer[r] = 0x80;
    } else {
        _mixer[0x04] = _mixer[0x22] = _mixer[0x26] = 0x99; // *(guessed)*
        _mixer[0x28] = _mixer[0x2e] = 0x11;
    }
}

void SoundBlaster::mixerWrite(uint8_t value) {
    const uint8_t r = _mixerIndex;
    if (r == 0x00) {
        mixerReset();
        return;
    }
    if (_settings.model != Model::kSb16) {
        _mixer[r] = value;
        return;
    }
    // The 16 keeps the Pro's registers as its own: each nibble the high 4 bits of a level.
    const auto pair = [&](uint8_t left) {
        _mixer[left] = uint8_t((value & 0xf0) | 0x08);
        _mixer[left + 1] = uint8_t((value << 4) | 0x08);
    };
    switch (r) {
    case 0x04:
        pair(0x32);
        break;
    case 0x22:
        pair(0x30);
        break;
    case 0x26:
        pair(0x34);
        break;
    case 0x28:
        pair(0x36);
        break;
    case 0x2e:
        pair(0x38);
        break;
    case 0x80:
    case 0x81:
    case 0x82:
        return; // the IRQ and DMA set by its jumpers here, and the status read-only
    default:
        break;
    }
    _mixer[r] = value;
}

uint8_t SoundBlaster::mixerRead() const {
    const uint8_t r = _mixerIndex;
    if (_settings.model != Model::kSb16)
        return _mixer[r];
    const auto pair = [&](uint8_t left) { return uint8_t((_mixer[left] & 0xf0) | (_mixer[left + 1] >> 4)); };
    switch (r) {
    case 0x04:
        return pair(0x32);
    case 0x22:
        return pair(0x30);
    case 0x26:
        return pair(0x34);
    case 0x28:
        return pair(0x36);
    case 0x2e:
        return pair(0x38);
    case 0x80: { // the IRQ: bit 0 IRQ 2, 1 IRQ 5, 2 IRQ 7, 3 IRQ 10
        static constexpr std::array<std::pair<int, uint8_t>, 4> kIrqs = {{{2, 1}, {5, 2}, {7, 4}, {10, 8}}};
        for (const auto &[irq, bit] : kIrqs)
            if (irq == _settings.irq)
                return bit;
        return 0;
    }
    case 0x81: { // the DMA channels: a bit for each, 0 to 7 but 2 and 4
        uint8_t bits = uint8_t(1 << _settings.dma);
        if (_settings.highDma >= 5)
            bits = uint8_t(bits | (1 << _settings.highDma));
        return bits;
    }
    case 0x82:
        return uint8_t((_irq8 ? 1 : 0) | (_irq16 ? 2 : 0));
    default:
        return _mixer[r];
    }
}

void SoundBlaster::sync(SavedState &s) {
    s.part("sound blaster");
    s.io(_resetHigh);
    std::vector<uint8_t> replies(_replies.begin(), _replies.end());
    s.io(replies);
    if (s.isLoading())
        _replies.assign(replies.begin(), replies.end());
    s.io(_command);
    s.io(_parameters);
    s.io(_needs);
    s.io(_inCommand);
    s.io(_timeConstant);
    s.io(_rate);
    s.io(_blockUnits);
    s.io(_speaker);
    s.io(_test);
    s.io(_irq8);
    s.io(_irq16);
    s.io(_line);
    s.io(_told);
    Transfer &t = _transfer;
    s.io(t.active);
    s.io(t.sixteen);
    s.io(t.stereo);
    s.io(t.isSigned);
    s.io(t.autoInit);
    s.io(t.input);
    s.io(t.silence);
    s.io(t.paused);
    s.io(t.lastBlock);
    s.io(t.frameRate);
    s.io(t.units);
    s.io(t.start);
    s.io(t.startFrame);
    s.io(t.played);
    _scheduler.sync(s, t.end, [this](uint64_t when) { blockEnded(when); });
    if (s.isLoading())
        t.endSet = _scheduler.waiting(t.end);
    s.io(_left);
    s.io(_right);
    s.io(_lastLeft);
    s.io(_lastRight);
    s.io(_direct);
    s.io(_frames);
    s.io(_origin);
    s.io(_pending);
    s.io(_mixerIndex);
    s.io(_mixer);
}

} // namespace reluva::pc
