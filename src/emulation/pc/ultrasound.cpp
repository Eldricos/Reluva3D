// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/ultrasound.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace reluva::pc {

namespace {

// The GF1 serves a voice every 1.619695497 microseconds, so 14 voices
// are each served 44100 times a second *(published)*.
constexpr uint64_t kTurnsTimesVoices = 44100 * 14;
constexpr int kFewestVoices = 14;
constexpr uint64_t kPollHz = 1000;             // how often it looks for interrupts between accesses *(guessed)*
constexpr uint32_t kPositionMask = 0x1fffffff; // 20 address lines over 9 bits of fraction
constexpr uint32_t kBank = 0x40000;
// Its DMA's fastest, about 650 kHz *(published)*, over the divider.
constexpr uint64_t kDmaRate = 650000;
// The timers' steps *(published)*, in microseconds.
constexpr std::array<uint64_t, 2> kTimerStep = {80, 320};

// Voice control's and volume control's bits *(published)*.
constexpr uint8_t kStopped = 0x01;
constexpr uint8_t kStop = 0x02;
constexpr uint8_t kSixteen = 0x04;  // voice control
constexpr uint8_t kRollover = 0x04; // volume control
constexpr uint8_t kLoop = 0x08;
constexpr uint8_t kBidirectional = 0x10;
constexpr uint8_t kIrqEnable = 0x20;
constexpr uint8_t kDecreasing = 0x40;
constexpr uint8_t kIrqPending = 0x80;
// The reset register's.
constexpr uint8_t kRun = 0x01;
constexpr uint8_t kDac = 0x02;
constexpr uint8_t kMasterIrq = 0x04;
// The DMA control register's.
constexpr uint8_t kDmaGo = 0x01;
constexpr uint8_t kDmaRead = 0x02;
constexpr uint8_t kDmaIrq = 0x20;
constexpr uint8_t kDmaSixteen = 0x40; // the data's size, written
constexpr uint8_t kDmaInvert = 0x80;

// The latches' IRQs and DMA channels, by their numbers *(published)*;
// IRQ 2 is 9 on an AT's second controller.
constexpr std::array<int, 8> kLatchIrq = {0, 9, 5, 3, 7, 11, 12, 15};
constexpr std::array<int, 8> kLatchDma = {-1, 1, 3, 5, 6, 7, -1, -1};

bool sixteenBit(uint8_t index) {
    switch (index) {
    case 0x01:
    case 0x02:
    case 0x03:
    case 0x04:
    case 0x05:
    case 0x09:
    case 0x0a:
    case 0x0b:
    case 0x42:
    case 0x43:
        return true;
    default:
        return false;
    }
}

// A volume's 12 bits, 4 of exponent over 8 of mantissa, as a gain in
// 65536ths: each exponent's step twice the last, 6 dB *(inferred)*.
const std::array<uint32_t, 4096> &gains() {
    static const std::array<uint32_t, 4096> kTable = [] {
        std::array<uint32_t, 4096> t{};
        for (uint32_t v = 0; v < t.size(); ++v)
            t[v] = ((256 + (v & 0xff)) << (v >> 8)) >> 8;
        t[0] = 0;
        return t;
    }();
    return kTable;
}

// A 16-bit sample's byte: its address counts samples within its 256K
// bank, as 16-bit data can't cross one *(inferred)*.
uint32_t sixteenBitAddress(uint32_t address) {
    return (address & 0xc0000) | ((address & 0x1ffff) << 1);
}

} // namespace

UltraSound::UltraSound(Scheduler &scheduler, Dma &dma, const Settings &settings)
    : _scheduler(scheduler), _dma(dma), _settings(settings) {
    const uint32_t kib = std::clamp<uint32_t>(settings.memoryKiB / 256 * 256, 256, 1024);
    _memory.assign(size_t(kib) * 1024, 0);
    // The latches as ULTRINIT sets them at boot, from ULTRASND *(published)*.
    const auto irq = std::find(kLatchIrq.begin(), kLatchIrq.end(), settings.irq == 2 ? 9 : settings.irq);
    _irqLine = irq != kLatchIrq.end() ? *irq : 0;
    _dmaChannel =
        std::find(kLatchDma.begin() + 1, kLatchDma.end(), settings.dma) != kLatchDma.end() ? settings.dma : -1;
    _origin = scheduler.now();
    _outputOrigin = scheduler.now();
    reset();
    schedulePoll();
}

UltraSound::~UltraSound() {
    if (_pollSet)
        _scheduler.cancel(_poll);
    for (Timer &t : _timers)
        if (t.eventSet)
            _scheduler.cancel(t.event);
}

void UltraSound::map(PortBus &bus) {
    const uint16_t b = _settings.base;
    bus.map(b, 1, this);
    bus.map(b + 0x6, 1, this);
    bus.map(b + 0x8, 3, this);
    bus.map(b + 0xb, 1, this);
    bus.map(b + 0xf, 1, this);
    bus.map(b + 0x100, 6, this);
    bus.map(b + 0x107, 1, this);
}

std::string UltraSound::ultrasnd() const {
    char text[32];
    std::snprintf(text, sizeof text, "%X,%d,%d,%d,%d", _settings.base, _settings.dma, _settings.recordDma,
                  _settings.irq, _settings.midiIrq);
    return text;
}

void UltraSound::addEnvironment(std::vector<std::string> &environment, const std::string &ultradir) const {
    const auto add = [&](const std::string &name, const std::string &value) {
        const bool there = std::any_of(environment.begin(), environment.end(), [&](const std::string &s) {
            if (s.size() <= name.size() || s[name.size()] != '=')
                return false;
            for (size_t i = 0; i < name.size(); ++i)
                if (std::toupper(uint8_t(s[i])) != name[i])
                    return false;
            return true;
        });
        if (!there)
            environment.push_back(name + "=" + value);
    };
    add("ULTRASND", ultrasnd());
    if (!ultradir.empty())
        add("ULTRADIR", ultradir);
}

// A reset's: every voice stopped and silent, 14 active, the interrupts
// and the DMA off *(guessed)*. The memory keeps what it had.
void UltraSound::reset() {
    advance(_scheduler.now());
    _voices.fill({});
    setActive(kFewestVoices);
    _timerControl = 0;
    for (int i = 0; i < 2; ++i) {
        stopTimer(i);
        _timers[size_t(i)].expired = false;
        _timers[size_t(i)].pending = false;
    }
    _dmaRunning = false;
    _dmaControlWritten = 0;
    _dmaPending = false;
    _sampling = 0;
    updateIrq(false);
}

void UltraSound::report(const std::string &what) {
    if (std::find(_told.begin(), _told.end(), what) != _told.end())
        return;
    _told.push_back(what);
    if (onUnsupported)
        onUnsupported(what);
}

uint8_t UltraSound::peek(uint32_t address) const {
    address &= 0xfffff;
    return address < _memory.size() ? _memory[address] : 0;
}

uint64_t UltraSound::turnCycle(uint64_t turn) const {
    return _origin + turn * uint64_t(_active) * kClockRate / kTurnsTimesVoices;
}

uint64_t UltraSound::outputCycle(uint64_t frame) const {
    return _outputOrigin + frame * kClockRate / kOutputRate;
}

// From the next turn on, at the new count's pace.
void UltraSound::setActive(int voices) {
    voices = std::clamp(voices, kFewestVoices, kVoices);
    if (voices == _active && _turns)
        return;
    _origin = std::max(turnCycle(_turns), _scheduler.now());
    _turns = 0;
    _active = voices;
}

void UltraSound::schedulePoll() {
    _pollSet = true;
    _poll = _scheduler.schedule(_scheduler.now() + kClockRate / kPollHz, [this](uint64_t at) { pollDue(at); });
}

void UltraSound::pollDue(uint64_t at) {
    _pollSet = false;
    advance(at);
    schedulePoll();
}

// The DACs hold each turn's output till the next, which is what the
// output's frames between them take *(guessed)*.
void UltraSound::advance(uint64_t cycle) {
    moveDma(cycle);
    bool fresh = false;
    const auto emitTo = [&](uint64_t until) {
        while (outputCycle(_frames) < until) {
            _pending.push_back(int16_t(std::clamp(_heldLeft, -32768, 32767)));
            _pending.push_back(int16_t(std::clamp(_heldRight, -32768, 32767)));
            ++_frames;
        }
    };
    while (turnCycle(_turns) <= cycle) {
        emitTo(turnCycle(_turns));
        serve();
        fresh = fresh || _raised;
        _raised = false;
        ++_turns;
        ++_allTurns;
    }
    emitTo(cycle);
    if (fresh)
        updateIrq(true);
}

void UltraSound::serve() {
    const bool running = _resetRegister & kRun;
    int32_t left = 0;
    int32_t right = 0;
    for (int i = 0; i < _active; ++i) {
        Voice &v = _voices[size_t(i)];
        // A voice is heard while it has a volume, running or not *(published)*.
        if (v.volume >> 4) {
            const int64_t s = int64_t(sample(v)) * gains()[v.volume >> 4] >> 16;
            left += int32_t(s * (15 - v.pan) / 15);
            right += int32_t(s * v.pan / 15);
        }
        if (!running)
            continue;
        moveVoice(v);
        rampVolume(v);
    }
    const bool heard = running && (_resetRegister & kDac);
    _heldLeft = heard ? left : 0;
    _heldRight = heard ? right : 0;
}

// The data at its position, between the two samples it's between, to 16 bits *(published)*.
int32_t UltraSound::sample(const Voice &v) const {
    const uint32_t address = v.current >> 9;
    const int32_t fraction = int32_t(v.current & 0x1ff);
    int32_t a = 0;
    int32_t b = 0;
    if (v.control & kSixteen) {
        const uint32_t at = sixteenBitAddress(address);
        const uint32_t next = sixteenBitAddress(address + 1);
        a = int16_t(peek(at) | peek(at + 1) << 8);
        b = int16_t(peek(next) | peek(next + 1) << 8);
    } else {
        a = int8_t(peek(address)) * 256;
        b = int8_t(peek(address + 1)) * 256;
    }
    return a + (b - a) * fraction / 512;
}

// Its position on by its frequency, and what it does at its end: stop,
// loop to the start, turn back, or with rollover go on, an IRQ at each
// if asked *(published)*. It turns on reaching its end, so a loop is
// the end less the start long, the end's sample left to interpolate
// with; going down, the start is the end it reaches *(inferred)*.
void UltraSound::moveVoice(Voice &v) {
    if (v.control & (kStopped | kStop))
        return;
    const int64_t step = v.frequency >> 1;
    const bool down = v.control & kDecreasing;
    const int64_t from = v.current;
    int64_t to = down ? from - step : from + step;
    const int64_t start = v.start;
    const int64_t end = v.end;
    const bool hit = down ? to <= start : to >= end;
    if (!hit) {
        v.current = uint32_t(to) & kPositionMask;
        return;
    }
    const bool rollover = v.volumeControl & kRollover;
    if ((v.control & kLoop) || !rollover || (down ? from > start : from < end))
        if (v.control & kIrqEnable) {
            v.control |= kIrqPending;
            _raised = true;
        }
    if (v.control & kLoop) {
        if (v.control & kBidirectional) {
            v.control ^= kDecreasing;
            to = down ? start + (start - to) : end - (to - end);
        } else {
            to = down ? end - (start - to) : start + (to - end);
        }
    } else if (!rollover) {
        v.control |= kStopped;
        to = down ? start : end;
    }
    v.current = uint32_t(std::max<int64_t>(to, 0)) & kPositionMask;
}

// The volume ramp: the rate's increment, every turn, 8th, 64th or 512th
// *(published)*, to its end, where it stops, loops or turns back.
void UltraSound::rampVolume(Voice &v) {
    if (v.volumeControl & (kStopped | kStop))
        return;
    const int every = 1 << (3 * (v.rampRate >> 6));
    if (_allTurns % uint64_t(every))
        return;
    const int step = (v.rampRate & 0x3f) << 4;
    const int low = v.rampStart << 8;
    const int high = v.rampEnd << 8;
    const bool down = v.volumeControl & kDecreasing;
    int volume = down ? v.volume - step : v.volume + step;
    const bool hit = down ? volume <= low : volume >= high;
    if (hit) {
        if (v.volumeControl & kIrqEnable) {
            v.volumeControl |= kIrqPending;
            _raised = true;
        }
        if (v.volumeControl & kLoop) {
            if (v.volumeControl & kBidirectional) {
                v.volumeControl ^= kDecreasing;
                volume = down ? low : high;
            } else {
                volume = down ? high : low;
            }
        } else {
            v.volumeControl |= kStopped;
            volume = down ? low : high;
        }
    }
    v.volume = uint16_t(std::clamp(volume, 0, 0xfff0));
}

void UltraSound::updateIrq(bool fresh) {
    bool level = false;
    if (_resetRegister & kMasterIrq) {
        level = _dmaPending || _timers[0].pending || _timers[1].pending;
        for (const Voice &v : _voices)
            level = level || (v.control & kIrqPending) || (v.volumeControl & kIrqPending);
    }
    if (!_irqLine)
        level = false;
    // A new cause while the line is already up gives the controller
    // another edge, so it isn't lost *(guessed)*.
    if (level && fresh && _line && onIrq)
        onIrq(_irqLine, false);
    if (level != _line || (level && fresh)) {
        _line = level;
        if (onIrq)
            onIrq(_irqLine, level);
    }
}

void UltraSound::produce(std::vector<int16_t> &out) {
    advance(_scheduler.now());
    out.insert(out.end(), _pending.begin(), _pending.end());
    _pending.clear();
}

// The first voice with an IRQ, its wave and ramp bits 0 where they're
// pending, which a read takes; E0h with none *(published)*.
uint8_t UltraSound::takeIrqSource() {
    for (int i = 0; i < kVoices; ++i) {
        Voice &v = _voices[size_t(i)];
        const bool wave = v.control & kIrqPending;
        const bool ramp = v.volumeControl & kIrqPending;
        if (!wave && !ramp)
            continue;
        v.control &= ~kIrqPending;
        v.volumeControl &= ~kIrqPending;
        updateIrq(false);
        return uint8_t(0x20 | (wave ? 0 : 0x80) | (ramp ? 0 : 0x40) | i);
    }
    return 0xe0;
}

uint8_t UltraSound::in(uint16_t port) {
    advance(_scheduler.now());
    const uint16_t offset = uint16_t(port - _settings.base);
    switch (offset) {
    case 0x6: { // IRQ status
        bool wave = false;
        bool ramp = false;
        for (const Voice &v : _voices) {
            wave = wave || (v.control & kIrqPending);
            ramp = ramp || (v.volumeControl & kIrqPending);
        }
        return uint8_t((_timers[0].pending ? 0x04 : 0) | (_timers[1].pending ? 0x08 : 0) | (wave ? 0x20 : 0) |
                       (ramp ? 0x40 : 0) | (_dmaPending ? 0x80 : 0));
    }
    case 0x8: { // the AdLib's status: bit 7 either timer *(inferred)*
        const bool one = _timers[0].expired;
        const bool two = _timers[1].expired;
        return uint8_t((one || two ? 0x80 : 0) | (one ? 0x40 : 0) | (two ? 0x20 : 0));
    }
    case 0xa: // what 2X8 was given: Quake's probe writes 55h there and reads it here *(seen, not traced)*
        return _adlibIndex;
    case 0x100: // MIDI status: nothing received, ready to send
        return 0x02;
    case 0x101:
        return 0;
    case 0x102:
        return _page;
    case 0x103:
        return _select;
    case 0x104:
        return uint8_t(readRegister(_select));
    case 0x105:
        if (_select == 0x8f)
            return takeIrqSource();
        {
            const uint16_t v = readRegister(_select);
            return uint8_t(sixteenBit(uint8_t(_select & 0x7f)) ? v >> 8 : v);
        }
    case 0x107: {
        const uint32_t at = (uint32_t(_dramAddressHigh & 0x0f) << 16) | _dramAddressLow;
        return peek(at);
    }
    default:
        return 0xff;
    }
}

void UltraSound::out(uint16_t port, uint8_t value) {
    advance(_scheduler.now());
    const uint16_t offset = uint16_t(port - _settings.base);
    switch (offset) {
    case 0x0:
        _mixControl = value;
        break;
    case 0x8:
        _adlibIndex = value;
        break;
    case 0x9:
        if (_adlibIndex == 4)
            timerData(value);
        break;
    case 0xb: // the latches, or on a 3.4 board's 2XF's other registers nothing
        if (_registerControl != 0)
            break;
        if (_mixControl & 0x40) {
            const int line = kLatchIrq[value & 7];
            if (line != _irqLine) {
                if (_line && onIrq)
                    onIrq(_irqLine, false);
                _line = false;
                _irqLine = line;
                updateIrq(false);
            }
        } else {
            _dmaChannel = kLatchDma[value & 7];
        }
        break;
    case 0xf:
        _registerControl = value & 7;
        break;
    case 0x100: // MIDI control
        break;
    case 0x101:
        report("MIDI");
        break;
    case 0x102:
        _page = value & 0x1f;
        break;
    case 0x103:
        _select = value;
        break;
    case 0x104:
        writeRegister(_select, value, false);
        break;
    case 0x105:
        writeRegister(_select, value, true);
        break;
    case 0x107: {
        const uint32_t at = (uint32_t(_dramAddressHigh & 0x0f) << 16) | _dramAddressLow;
        if (at < _memory.size())
            _memory[at] = value;
        break;
    }
    default:
        break;
    }
}

uint16_t UltraSound::readRegister(uint8_t index) {
    const Voice &v = _voices[_page];
    switch (index) {
    case 0x80:
        return v.control;
    case 0x81:
        return v.frequency;
    case 0x82:
        return uint16_t(v.start >> 16 & 0x1fff);
    case 0x83:
        return uint16_t(v.start);
    case 0x84:
        return uint16_t(v.end >> 16 & 0x1fff);
    case 0x85:
        return uint16_t(v.end);
    case 0x86:
        return v.rampRate;
    case 0x87:
        return v.rampStart;
    case 0x88:
        return v.rampEnd;
    case 0x89:
        return v.volume;
    case 0x8a:
        return uint16_t(v.current >> 16 & 0x1fff);
    case 0x8b:
        return uint16_t(v.current);
    case 0x8c:
        return v.pan;
    case 0x8d:
        return v.volumeControl;
    case 0x8e:
        return uint16_t(0xc0 | (_active - 1));
    case 0x41: { // the terminal count's IRQ, which reading takes *(inferred)*
        const uint8_t r = uint8_t((_dmaControlWritten & 0x3e) | (_dmaRunning ? kDmaGo : 0) | (_dmaPending ? 0x40 : 0));
        if (_dmaPending) {
            _dmaPending = false;
            updateIrq(false);
        }
        return r;
    }
    case 0x45:
        return _timerControl;
    case 0x49:
        return uint8_t(_sampling & 0xbf);
    case 0x4c:
        return _resetRegister;
    default:
        return 0;
    }
}

// Each byte written takes effect as it comes: 3X4 a 16-bit register's
// low byte, 3X5 its high byte or an 8-bit register *(published)*.
void UltraSound::writeRegister(uint8_t index, uint16_t value, bool high) {
    const bool wide = sixteenBit(index);
    if (!wide && !high)
        return;
    uint16_t merged = uint8_t(value);
    if (wide) {
        const uint16_t old = readRegister(uint8_t(index | 0x80));
        const uint16_t globalOld = index == 0x42 ? _dmaStart : index == 0x43 ? _dramAddressLow : old;
        merged = high ? uint16_t((globalOld & 0x00ff) | value << 8) : uint16_t((globalOld & 0xff00) | value);
    }
    Voice &v = _voices[_page];
    const auto control = [](uint8_t was, uint16_t written) {
        // The pending IRQ stays till taken, unless its IRQ is turned off *(guessed)*.
        uint8_t c = uint8_t((written & 0x7f) | (was & kIrqPending & (written & kIrqEnable ? 0xff : 0)));
        if (written & kStop)
            c |= kStopped;
        return c;
    };
    switch (index) {
    case 0x00:
        v.control = control(v.control, merged);
        updateIrq(false);
        break;
    case 0x01:
        v.frequency = merged;
        break;
    case 0x02:
        v.start = (v.start & 0xffff) | uint32_t(merged & 0x1fff) << 16;
        break;
    case 0x03:
        v.start = (v.start & 0x1fff0000) | (merged & 0xffe0);
        break;
    case 0x04:
        v.end = (v.end & 0xffff) | uint32_t(merged & 0x1fff) << 16;
        break;
    case 0x05:
        v.end = (v.end & 0x1fff0000) | (merged & 0xffe0);
        break;
    case 0x06:
        v.rampRate = uint8_t(merged);
        break;
    case 0x07:
        v.rampStart = uint8_t(merged);
        break;
    case 0x08:
        v.rampEnd = uint8_t(merged);
        break;
    case 0x09:
        v.volume = uint16_t(merged & 0xfff0);
        break;
    case 0x0a:
        v.current = (v.current & 0xffff) | uint32_t(merged & 0x1fff) << 16;
        break;
    case 0x0b:
        v.current = (v.current & 0x1fff0000) | merged;
        break;
    case 0x0c:
        v.pan = uint8_t(merged & 0x0f);
        break;
    case 0x0d:
        v.volumeControl = control(v.volumeControl, merged);
        updateIrq(false);
        break;
    case 0x0e:
        setActive((merged & 0x3f) + 1);
        break;
    case 0x41:
        dmaControl(uint8_t(merged));
        break;
    case 0x42:
        _dmaStart = merged;
        break;
    case 0x43:
        _dramAddressLow = merged;
        break;
    case 0x44:
        _dramAddressHigh = uint8_t(merged);
        break;
    case 0x45:
        _timerControl = uint8_t(merged);
        // Turning a timer's IRQ off takes one that's pending *(inferred)*.
        for (int i = 0; i < 2; ++i)
            if (!(merged & (0x04 << i)))
                _timers[size_t(i)].pending = false;
        updateIrq(false);
        break;
    case 0x46:
    case 0x47:
        _timers[size_t(index - 0x46)].count = uint8_t(merged);
        break;
    case 0x48:
        _samplingRate = uint8_t(merged);
        break;
    case 0x49:
        _sampling = uint8_t(merged);
        if (merged & 1)
            report("recording");
        break;
    case 0x4c: {
        const uint8_t was = _resetRegister;
        _resetRegister = uint8_t(merged & 7);
        if (!(merged & kRun) && (was & kRun))
            reset();
        updateIrq(false);
        break;
    }
    default:
        break;
    }
}

// 2X9 after 4 at 2X8, as the AdLib's timers: bit 7 takes the IRQ, else
// the masks and the starts *(published)*.
void UltraSound::timerData(uint8_t value) {
    if (value & 0x80) {
        for (Timer &t : _timers) {
            t.expired = false;
            t.pending = false;
        }
        updateIrq(false);
        return;
    }
    for (int i = 0; i < 2; ++i) {
        Timer &t = _timers[size_t(i)];
        t.masked = value & (i == 0 ? 0x40 : 0x20);
        if (value & (1 << i)) {
            if (!t.running)
                startTimer(i);
        } else {
            stopTimer(i);
        }
    }
}

// From its count up to FFh, a step each 80 or 320 microseconds, then
// again from its count *(published)*.
void UltraSound::startTimer(int i) {
    Timer &t = _timers[size_t(i)];
    stopTimer(i);
    t.running = true;
    const uint64_t cycles = (256 - t.count) * kTimerStep[size_t(i)] * kClockRate / 1000000;
    t.eventSet = true;
    t.event = _scheduler.schedule(_scheduler.now() + std::max<uint64_t>(cycles, 1),
                                  [this, i](uint64_t at) { timerDue(i, at); });
}

void UltraSound::timerDue(int i, uint64_t at) {
    Timer &timer = _timers[size_t(i)];
    timer.eventSet = false;
    advance(at);
    if (!timer.masked) {
        timer.expired = true;
        if (_timerControl & (0x04 << i)) {
            timer.pending = true;
            updateIrq(true);
        }
    }
    timer.running = false;
    startTimer(i);
}

void UltraSound::stopTimer(int i) {
    Timer &t = _timers[size_t(i)];
    if (t.eventSet)
        _scheduler.cancel(t.event);
    t.eventSet = false;
    t.running = false;
}

// For a 16-bit channel the program gives the address in words within
// its bank, which the card turns to bytes *(inferred)*.
uint32_t UltraSound::dmaAddress() const {
    const uint32_t a = uint32_t(_dmaStart) << 4;
    return _dmaChannel >= 4 ? sixteenBitAddress(a) : a;
}

// The PC's DMA moves the bytes at the GF1's pace: its rate over the
// divider, a byte or a word each *(guessed)*, as time reaches them.
void UltraSound::dmaControl(uint8_t value) {
    moveDma(_scheduler.now());
    const bool was = _dmaControlWritten & kDmaGo;
    _dmaControlWritten = value;
    if (!(value & kDmaGo)) {
        _dmaRunning = false;
        return;
    }
    if (was && _dmaRunning)
        return;
    if (_dmaChannel < 0) {
        report("DMA with no channel");
        return;
    }
    _dmaRunning = true;
    _dmaAt = dmaAddress();
    _dmaFrom = _scheduler.now();
    _dmaDone = 0;
    _dmaBytes = 0;
}

// At the PC's terminal count the GF1 stops, its IRQ if asked; but if the
// PC's channel starts again, so does it, from its start address: Quake
// enables it once and has it copy its auto-initialising buffer for good
// *(inferred)*.
void UltraSound::moveDma(uint64_t cycle) {
    if (!_dmaRunning || cycle <= _dmaFrom)
        return;
    const int channel = _dmaChannel;
    const uint64_t per = channel >= 4 ? 2 : 1;
    const uint64_t rate = kDmaRate / ((_dmaControlWritten >> 3 & 3) + 1);
    const uint64_t due = (cycle - _dmaFrom) * rate / kClockRate;
    uint64_t bytes = (due - std::min(due, _dmaDone)) * per;
    _dmaDone = std::max(_dmaDone, due);
    const bool sixteen = _dmaControlWritten & kDmaSixteen;
    const bool invert = _dmaControlWritten & kDmaInvert;
    const bool toPc = _dmaControlWritten & kDmaRead;
    std::vector<uint8_t> data;
    while (bytes && _dmaRunning) {
        const size_t left = _dma.remaining(channel);
        if (!left || _dma.masked(channel))
            return; // the PC's side isn't ready: the GF1 waits *(guessed)*
        data.resize(size_t(std::min<uint64_t>(bytes, left)));
        const uint32_t bank = _dmaAt & ~(kBank - 1);
        // A transfer doesn't leave its 256K bank *(published)*: it comes round in it.
        const auto next = [&](uint32_t at) { return bank | ((at + 1) & (kBank - 1)); };
        if (toPc) {
            uint32_t at = _dmaAt;
            for (uint8_t &b : data) {
                b = peek(at);
                at = next(at);
            }
            data.resize(_dma.write(channel, data.data(), data.size()));
        } else {
            data.resize(_dma.read(channel, data.data(), data.size()));
        }
        if (data.empty())
            return;
        for (uint8_t b : data) {
            // The sign bit flipped for two's complement: an 8-bit sample's, a 16-bit one's high byte *(published)*.
            if (!toPc) {
                if (invert && (!sixteen || (_dmaBytes & 1)))
                    b ^= 0x80;
                if (_dmaAt < _memory.size())
                    _memory[_dmaAt] = b;
            }
            _dmaAt = next(_dmaAt);
            ++_dmaBytes;
        }
        bytes -= data.size();
        if (data.size() < left)
            continue;
        if (_dmaControlWritten & kDmaIrq) {
            _dmaPending = true;
            updateIrq(true);
        }
        if (_dma.remaining(channel)) {
            _dmaAt = dmaAddress();
            _dmaBytes = 0;
        } else {
            _dmaRunning = false;
            _dmaControlWritten &= ~kDmaGo;
        }
    }
}

void UltraSound::sync(SavedState &s) {
    s.part("ultrasound");
    s.memory(_memory.data(), _memory.size());
    s.io(_registerControl);
    s.io(_mixControl);
    s.io(_irqLine);
    s.io(_dmaChannel);
    s.io(_page);
    _page &= 0x1f; // a voice's, as its port takes it
    s.io(_select);
    s.io(_dramAddressLow);
    s.io(_dramAddressHigh);
    s.io(_resetRegister);
    s.io(_dmaControlWritten);
    s.io(_dmaPending);
    s.io(_dmaRunning);
    s.io(_dmaAt);
    s.io(_dmaFrom);
    s.io(_dmaDone);
    s.io(_dmaBytes);
    s.io(_dmaStart);
    s.io(_sampling);
    s.io(_samplingRate);
    s.io(_timerControl);
    s.io(_adlibIndex);
    for (int i = 0; i < 2; ++i) {
        Timer &t = _timers[size_t(i)];
        s.io(t.count);
        s.io(t.running);
        s.io(t.masked);
        s.io(t.expired);
        s.io(t.pending);
        _scheduler.sync(s, t.event, [this, i](uint64_t at) { timerDue(i, at); });
        if (s.isLoading())
            t.eventSet = _scheduler.waiting(t.event);
    }
    for (Voice &v : _voices) {
        s.io(v.control);
        s.io(v.frequency);
        s.io(v.start);
        s.io(v.end);
        s.io(v.current);
        s.io(v.rampRate);
        s.io(v.rampStart);
        s.io(v.rampEnd);
        s.io(v.volume);
        s.io(v.pan);
        s.io(v.volumeControl);
    }
    s.io(_active);
    s.io(_line);
    s.io(_raised);
    s.io(_told);
    s.io(_origin);
    s.io(_outputOrigin);
    s.io(_turns);
    s.io(_allTurns);
    s.io(_frames);
    s.io(_heldLeft);
    s.io(_heldRight);
    s.io(_pending);
    _scheduler.sync(s, _poll, [this](uint64_t at) { pollDue(at); });
    if (s.isLoading())
        _pollSet = _scheduler.waiting(_poll);
}

} // namespace reluva::pc
