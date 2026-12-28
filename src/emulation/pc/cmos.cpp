// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/cmos.h"

#include <algorithm>

namespace reluva::pc {

namespace {

// Register A's UIP is high from 244 µs before each update until its 1984
// µs end, at the 32.768 kHz time base (Motorola's data sheet).
constexpr uint64_t kBeforeUpdate = kClockRate * 244 / 1000000;
constexpr uint64_t kUpdateLength = kClockRate * 1984 / 1000000;

// Register B's bits.
constexpr uint8_t kSet = 0x80;
constexpr uint8_t kPeriodicOn = 0x40;
constexpr uint8_t kAlarmOn = 0x20;
constexpr uint8_t kUpdateOn = 0x10;
constexpr uint8_t kBinary = 0x04;
constexpr uint8_t k24Hour = 0x02;

// Register C's.
constexpr uint8_t kIrqFlag = 0x80;
constexpr uint8_t kPeriodicFlag = 0x40;
constexpr uint8_t kAlarmFlag = 0x20;
constexpr uint8_t kUpdateFlag = 0x10;

constexpr uint64_t kDay = 86400;

bool leap(int year) {
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

int daysIn(int year, int month) {
    static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month == 2 && leap(year) ? 29 : kDays[month - 1];
}

// Days from 1 January 1900 to the date.
uint64_t daysTo(int year, int month, int day) {
    uint64_t days = 0;
    for (int y = 1900; y < year; ++y)
        days += leap(y) ? 366 : 365;
    for (int m = 1; m < month; ++m)
        days += uint64_t(daysIn(year, m));
    return days + uint64_t(day - 1);
}

uint8_t bcd(int v) {
    return uint8_t((v / 10 % 10) << 4 | v % 10);
}

int fromBcd(uint8_t v) {
    return (v >> 4) * 10 + (v & 15);
}

} // namespace

Cmos::Cmos(Scheduler &scheduler, const DateTime &start, uint32_t memoryKiB) : _scheduler(scheduler) {
    _ram[0x0a] = 0x26; // the 32.768 kHz time base, a periodic rate of 1024 Hz
    _ram[0x0b] = k24Hour;
    _ram[0x0d] = 0x80; // the battery good
    // As a setup program leaves an AT with one 1.44 MB drive A, a
    // coprocessor and a VGA *(guessed: the IBM AT's technical reference's
    // layout, these values a typical 1990s machine's)*.
    _ram[0x10] = 0x40;
    _ram[0x14] = 0x03;
    _ram[0x15] = 0x80; // 640 KiB of base memory
    _ram[0x16] = 0x02;
    const uint32_t extended = std::min<uint32_t>(memoryKiB > 1024 ? memoryKiB - 1024 : 0, 0xffff);
    _ram[0x17] = uint8_t(extended);
    _ram[0x18] = uint8_t(extended >> 8);
    _ram[0x30] = _ram[0x17];
    _ram[0x31] = _ram[0x18];
    unsigned sum = 0;
    for (int i = 0x10; i <= 0x2d; ++i)
        sum += _ram[size_t(i)];
    _ram[0x2e] = uint8_t(sum >> 8);
    _ram[0x2f] = uint8_t(sum);
    setTime(start);
}

void Cmos::map(PortBus &bus) {
    bus.map(0x70, 2, this);
}

uint64_t Cmos::secondsNow() const {
    if (_set)
        return _seconds;
    return _seconds + (_scheduler.now() - _base) / kClockRate;
}

uint64_t Cmos::fractionNow() const {
    return _set ? 0 : (_scheduler.now() - _base) % kClockRate;
}

Cmos::DateTime Cmos::now() const {
    uint64_t s = secondsNow();
    uint64_t days = s / kDay;
    s %= kDay;
    DateTime t;
    t.hour = int(s / 3600);
    t.minute = int(s / 60 % 60);
    t.second = int(s % 60);
    t.year = 1900;
    while (days >= uint64_t(leap(t.year) ? 366 : 365)) {
        days -= leap(t.year) ? 366 : 365;
        ++t.year;
    }
    t.month = 1;
    while (days >= uint64_t(daysIn(t.year, t.month))) {
        days -= uint64_t(daysIn(t.year, t.month));
        ++t.month;
    }
    t.day = int(days) + 1;
    return t;
}

void Cmos::setTime(const DateTime &t) {
    const uint64_t s =
        daysTo(t.year, t.month, t.day) * kDay + uint64_t(t.hour) * 3600 + uint64_t(t.minute) * 60 + uint64_t(t.second);
    if (!_set) // the second goes on where it was
        _base = _scheduler.now() - fractionNow();
    _seconds = s;
    scheduleUpdate();
}

uint8_t Cmos::encode(int value) const {
    return (_ram[0x0b] & kBinary) ? uint8_t(value) : bcd(value);
}

int Cmos::decode(uint8_t value) const {
    return (_ram[0x0b] & kBinary) ? value : fromBcd(value);
}

uint8_t Cmos::readRegister(int index) const {
    const DateTime t = now();
    switch (index) {
    case 0x00:
        return encode(t.second);
    case 0x02:
        return encode(t.minute);
    case 0x04:
        if (_ram[0x0b] & k24Hour)
            return encode(t.hour);
        return uint8_t(encode(t.hour % 12 ? t.hour % 12 : 12) | (t.hour >= 12 ? 0x80 : 0));
    case 0x06: { // 1 for Sunday; 1 January 1900 was a Monday
        const uint64_t days = daysTo(t.year, t.month, t.day);
        return encode(int((days + 1) % 7) + 1);
    }
    case 0x07:
        return encode(t.day);
    case 0x08:
        return encode(t.month);
    case 0x09:
        return encode(t.year % 100);
    case 0x32: // the century, in BCD whatever register B says
        return bcd(t.year / 100);
    case 0x0a: {
        const uint64_t f = fractionNow();
        const bool updating = !_set && (f >= kClockRate - kBeforeUpdate || f < kUpdateLength);
        return uint8_t((_ram[0x0a] & 0x7f) | (updating ? 0x80 : 0));
    }
    case 0x0d:
        return 0x80;
    default:
        return _ram[size_t(index)];
    }
}

void Cmos::writeRegister(int index, uint8_t value) {
    DateTime t = now();
    switch (index) {
    case 0x00:
        t.second = decode(value);
        break;
    case 0x02:
        t.minute = decode(value);
        break;
    case 0x04:
        if (_ram[0x0b] & k24Hour) {
            t.hour = decode(value);
        } else {
            const int h = decode(uint8_t(value & 0x7f)) % 12;
            t.hour = (value & 0x80) ? h + 12 : h;
        }
        break;
    case 0x06:
        return; // worked out from the date
    case 0x07:
        t.day = decode(value);
        break;
    case 0x08:
        t.month = decode(value);
        break;
    case 0x09:
        t.year = t.year / 100 * 100 + decode(value);
        break;
    case 0x32:
        t.year = fromBcd(value) * 100 + t.year % 100;
        break;
    case 0x0a: // UIP can't be written
        _ram[0x0a] = value & 0x7f;
        schedulePeriodic();
        return;
    case 0x0b: {
        const bool set = (value & kSet) != 0;
        if (set && !_set) {
            _seconds = secondsNow();
            _set = true;
        } else if (!set && _set) {
            _base = _scheduler.now();
            _set = false;
        }
        // SET stops the updates and clears UIE, as the data sheet says.
        _ram[0x0b] = set ? uint8_t(value & ~kUpdateOn) : value;
        scheduleUpdate();
        schedulePeriodic();
        updateIrq();
        return;
    }
    case 0x0c:
    case 0x0d:
        return; // read only
    default:
        _ram[size_t(index)] = value;
        return;
    }
    // A time out of range is kept as the nearest the clock can count.
    t.year = std::clamp(t.year, 1900, 2099);
    t.month = std::clamp(t.month, 1, 12);
    t.day = std::clamp(t.day, 1, daysIn(t.year, t.month));
    t.hour = std::clamp(t.hour, 0, 23);
    t.minute = std::clamp(t.minute, 0, 59);
    t.second = std::clamp(t.second, 0, 59);
    setTime(t);
}

uint32_t Cmos::periodicRate() const {
    const int rate = _ram[0x0a] & 0x0f;
    if (rate == 0)
        return 0;
    if (rate < 3) // 1 and 2 are 256 and 128 Hz at this time base
        return 256 >> (rate - 1);
    return 32768u >> (rate - 1);
}

uint64_t Cmos::periodsBy(uint64_t cycle) const {
    const uint64_t hz = periodicRate();
    return hz ? cycle / kClockRate * hz + cycle % kClockRate * hz / kClockRate : 0;
}

void Cmos::scheduleUpdate() {
    if (_updateSet) {
        _scheduler.cancel(_update);
        _updateSet = false;
    }
    if (_set)
        return;
    const uint64_t now = _scheduler.now();
    const uint64_t into = (now - _base) % kClockRate;
    // The next update's end: the second's start, and the update's length.
    uint64_t at = now - into + kUpdateLength;
    if (at <= now)
        at += kClockRate;
    _update = _scheduler.schedule(at, [this](uint64_t) { updateDue(); });
    _updateSet = true;
}

void Cmos::updateEnded() {
    _flags |= kUpdateFlag;
    // An alarm byte with its top two bits set matches any value.
    const auto matches = [this](int index, uint8_t v) {
        const uint8_t alarm = _ram[size_t(index)];
        return (alarm & 0xc0) == 0xc0 || alarm == v;
    };
    if (matches(0x01, readRegister(0x00)) && matches(0x03, readRegister(0x02)) && matches(0x05, readRegister(0x04)))
        _flags |= kAlarmFlag;
    updateIrq();
    scheduleUpdate();
}

void Cmos::schedulePeriodic() {
    if (_periodicSet) {
        _scheduler.cancel(_periodic);
        _periodicSet = false;
    }
    const uint64_t hz = periodicRate();
    if (!hz || !(_ram[0x0b] & kPeriodicOn))
        return;
    // The first cycle of the next period, the periods counted from cycle 0.
    const uint64_t k = periodsBy(_scheduler.now()) + 1;
    const uint64_t at = k / hz * kClockRate + (k % hz * kClockRate + hz - 1) / hz;
    _periodic = _scheduler.schedule(at, [this](uint64_t) { periodicDue(); });
    _periodicSet = true;
}

void Cmos::updateDue() {
    _updateSet = false;
    updateEnded();
}

void Cmos::periodicDue() {
    _periodicSet = false;
    _flags |= kPeriodicFlag;
    updateIrq();
    schedulePeriodic();
}

void Cmos::updateIrq() {
    const uint8_t b = _ram[0x0b];
    const bool irq = ((_flags & kPeriodicFlag) && (b & kPeriodicOn)) || ((_flags & kAlarmFlag) && (b & kAlarmOn)) ||
                     ((_flags & kUpdateFlag) && (b & kUpdateOn));
    if (irq != _irq) {
        _irq = irq;
        if (onIrq8)
            onIrq8(irq);
    }
}

uint8_t Cmos::in(uint16_t port) {
    if (port == 0x70)
        return 0xff; // the index can't be read back *(guessed)*
    if (_index != 0x0c)
        return readRegister(_index);
    // Register C: the flags since the last read, which it clears with the interrupt.
    const uint64_t now = _scheduler.now();
    uint8_t flags = _flags;
    if (periodsBy(now) > periodsBy(_clearedAt))
        flags |= kPeriodicFlag;
    const uint8_t v = uint8_t(flags | (_irq ? kIrqFlag : 0));
    _flags = 0;
    _clearedAt = now;
    updateIrq();
    return v;
}

void Cmos::out(uint16_t port, uint8_t value) {
    if (port == 0x70) {
        _index = value & 0x7f;
        _nmiMasked = (value & 0x80) != 0;
        return;
    }
    writeRegister(_index, value);
}

// The clock goes on from where it was saved, not from the host's time:
// a game that times itself by it sees no jump.
void Cmos::sync(SavedState &s) {
    s.part("cmos");
    s.io(_ram);
    s.io(_index);
    s.io(_nmiMasked);
    s.io(_seconds);
    s.io(_base);
    s.io(_set);
    s.io(_flags);
    s.io(_clearedAt);
    s.io(_irq);
    _scheduler.sync(s, _update, [this](uint64_t) { updateDue(); });
    _scheduler.sync(s, _periodic, [this](uint64_t) { periodicDue(); });
    if (s.isLoading()) {
        _updateSet = _scheduler.waiting(_update);
        _periodicSet = _scheduler.waiting(_periodic);
    }
}

} // namespace reluva::pc
