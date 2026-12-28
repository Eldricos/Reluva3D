// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/pit.h"

#include <algorithm>

namespace reluva::pc {

namespace {

constexpr uint64_t kNever = ~uint64_t(0);

uint32_t fromBcd(uint32_t v) {
    return (v >> 12 & 15) * 1000 + (v >> 8 & 15) * 100 + (v >> 4 & 15) * 10 + (v & 15);
}

uint32_t toBcd(uint32_t v) {
    return (v / 1000 % 10) << 12 | (v / 100 % 10) << 8 | (v / 10 % 10) << 4 | v % 10;
}

// Modes 2 and 3 can't count a period of 1, which the data sheet calls
// illegal; it's taken as 2 *(guessed)*, so a period is never 0 clocks.
uint32_t period(uint32_t n) {
    return n < 2 ? 2 : n;
}

} // namespace

void Pit::map(PortBus &bus) {
    bus.map(0x40, 4, this);
    bus.map(0x61, 1, this);
}

int64_t Pit::elapsed(const Counter &c, uint64_t t) const {
    const uint64_t at = c.paused ? c.pausedAt : t;
    return int64_t(at) - int64_t(c.start);
}

void Pit::settle(Counter &c, uint64_t t) {
    if (c.hasPending && t >= c.pendingAt) {
        c.n = c.written;
        c.start = c.pendingAt;
        c.hasPending = false;
    }
}

bool Pit::outputAt(Counter &c, uint64_t t) {
    settle(c, t);
    if (!c.loaded)
        return c.mode != 0; // as the control word left it: low in mode 0, high in the others
    const int64_t e = elapsed(c, t);
    const auto n = int64_t(c.n);
    switch (c.mode) {
    case 0:
        return c.running && e >= n;
    case 1:
        return !c.running || e < 0 || e >= n;
    case 2: {
        if (c.paused || e < 0)
            return true;
        const auto p = int64_t(period(c.n));
        return e % p != p - 1; // low for the clock before each reload
    }
    case 3: {
        if (c.paused || e < 0)
            return true;
        const auto p = int64_t(period(c.n));
        return e % p < (p + 1) / 2; // an odd count's high half a clock longer
    }
    default: // 4 and 5: low for the one clock at the count's end
        return !c.running || e != n;
    }
}

uint32_t Pit::valueAt(Counter &c, uint64_t t) {
    settle(c, t);
    const uint32_t modulus = c.bcd ? 10000 : 65536;
    const int64_t e = elapsed(c, t);
    if (!c.loaded || !c.running || e < 0)
        return c.n % modulus;
    switch (c.mode) {
    case 2: {
        const uint32_t p = period(c.n);
        return (p - uint32_t(e % p)) % modulus;
    }
    case 3: {
        // Two a clock, each half from the count (an odd one from one less
        // *(inferred)*).
        const uint32_t p = period(c.n);
        const uint32_t high = (p + 1) / 2;
        const auto at = uint32_t(e % p);
        const uint32_t q = at < high ? at : at - high;
        return ((p & ~1u) - 2 * q) % modulus;
    }
    default: // 0, 1, 4 and 5 count on past 0, round from the top
        return (c.n % modulus + modulus - uint32_t(uint64_t(e) % modulus)) % modulus;
    }
}

uint64_t Pit::nextChange(Counter &c, uint64_t t) {
    settle(c, t);
    if (!c.loaded || !c.running)
        return kNever;
    const int64_t e = elapsed(c, t);
    uint64_t at = kNever;
    switch (c.mode) {
    case 0:
        if (!c.paused && e < int64_t(c.n))
            at = c.start + c.n;
        break;
    case 1:
        if (e < 0)
            at = c.start;
        else if (e < int64_t(c.n))
            at = c.start + c.n;
        break;
    case 2:
    case 3: {
        if (c.paused)
            break;
        const uint64_t p = period(c.n);
        const uint64_t high = c.mode == 2 ? p - 1 : (p + 1) / 2; // where the output falls
        if (e < 0) {
            at = c.start + high;
        } else {
            const uint64_t q = uint64_t(e) % p;
            at = t + (q < high ? high - q : p - q);
        }
        if (c.hasPending && at > c.pendingAt)
            at = c.pendingAt;
        break;
    }
    default:
        if (!c.paused && e < int64_t(c.n))
            at = c.start + c.n;
        else if (!c.paused && e == int64_t(c.n))
            at = c.start + c.n + 1;
        break;
    }
    return at;
}

bool Pit::output(int n) {
    return outputAt(_counters[size_t(n)], tick());
}

uint32_t Pit::count(int n) {
    return valueAt(_counters[size_t(n)], tick());
}

void Pit::changed0() {
    _event0Set = false;
    update0();
}

void Pit::update0() {
    Counter &c = _counters[0];
    const uint64_t t = tick();
    const bool out = outputAt(c, t);
    if (out != _out0) {
        _out0 = out;
        if (onOutput0)
            onOutput0(out);
    }
    if (_event0Set) {
        _scheduler.cancel(_event0);
        _event0Set = false;
    }
    const uint64_t at = nextChange(c, t);
    if (at != kNever) {
        _event0 = _scheduler.schedule(at * kDivisor, [this](uint64_t) { changed0(); });
        _event0Set = true;
    }
}

void Pit::load(int n, uint32_t count) {
    Counter &c = _counters[size_t(n)];
    const uint64_t t = tick();
    settle(c, t);
    if (c.bcd)
        count = fromBcd(count);
    if (count == 0)
        count = c.bcd ? 10000 : 65536;
    c.written = count;
    const bool first = !c.loaded;
    c.loaded = true;
    // A count is taken into the counting element at the input's next clock.
    switch (c.mode) {
    case 1:
    case 5:
        break; // used from the gate's next rising edge
    case 2:
    case 3:
        if (first || !c.running) {
            c.n = count;
            c.start = t + 1;
            c.running = true;
            c.paused = !c.gate;
            c.pausedAt = c.start;
        } else {
            // At the end of the period counting now *(inferred: mode 3's
            // data sheet says its half)*.
            const int64_t e = elapsed(c, t);
            const uint64_t p = period(c.n);
            const uint64_t done = e < 0 ? 0 : uint64_t(e) / p + 1;
            c.hasPending = true;
            c.pendingAt = c.start + done * p;
        }
        break;
    default: // 0 and 4: at once
        c.n = count;
        c.start = t + 1;
        c.running = true;
        c.paused = !c.gate;
        c.pausedAt = c.start;
        break;
    }
    if (n == 0)
        update0();
}

void Pit::writeCount(int n, uint8_t value) {
    Counter &c = _counters[size_t(n)];
    switch (c.access) {
    case 1:
        load(n, value);
        break;
    case 2:
        load(n, uint32_t(value) << 8);
        break;
    default:
        if (!c.writeHigh) {
            c.lowWritten = value;
            c.writeHigh = true;
            if (c.mode == 0) { // the first byte stops mode 0's counting, the output low
                c.running = false;
                if (n == 0)
                    update0();
            }
        } else {
            c.writeHigh = false;
            load(n, c.lowWritten | uint32_t(value) << 8);
        }
        break;
    }
}

void Pit::writeControl(uint8_t value) {
    const int select = value >> 6;
    const uint64_t t = tick();
    if (select == 3) { // read-back: bits 5 and 4 low latch the count and the status
        for (int n = 0; n < 3; ++n) {
            if (!(value >> (n + 1) & 1))
                continue;
            Counter &c = _counters[size_t(n)];
            if (!(value & 0x10) && !c.statusLatched) {
                settle(c, t);
                const bool null = !c.loaded || c.hasPending || !c.running || elapsed(c, t) < 0;
                c.status = uint8_t((outputAt(c, t) ? 0x80 : 0) | (null ? 0x40 : 0) | c.control);
                c.statusLatched = true;
            }
            if (!(value & 0x20) && !c.latched) {
                c.latch = uint16_t(c.bcd ? toBcd(valueAt(c, t)) : valueAt(c, t));
                c.latched = true;
                c.readHigh = false;
            }
        }
        return;
    }
    Counter &c = _counters[size_t(select)];
    const int access = value >> 4 & 3;
    if (access == 0) { // the counter latch command; again before it's read, nothing
        if (!c.latched) {
            c.latch = uint16_t(c.bcd ? toBcd(valueAt(c, t)) : valueAt(c, t));
            c.latched = true;
            c.readHigh = false;
        }
        return;
    }
    const bool gate = c.gate;
    c = Counter{};
    c.gate = gate;
    c.control = value & 0x3f;
    c.access = access;
    c.mode = value >> 1 & 7;
    if (c.mode > 5) // 6 and 7 are 2 and 3
        c.mode -= 4;
    c.bcd = (value & 1) != 0;
    if (select == 0)
        update0();
}

uint8_t Pit::readCounter(int n) {
    Counter &c = _counters[size_t(n)];
    if (c.statusLatched) {
        c.statusLatched = false;
        return c.status;
    }
    uint32_t v = 0;
    if (c.latched) {
        v = c.latch;
    } else {
        v = valueAt(c, tick());
        if (c.bcd)
            v = toBcd(v);
    }
    bool high = false;
    bool done = true;
    switch (c.access) {
    case 1:
        break;
    case 2:
        high = true;
        break;
    default:
        high = c.readHigh;
        done = c.readHigh;
        c.readHigh = !c.readHigh;
        break;
    }
    if (done)
        c.latched = false;
    return uint8_t(high ? v >> 8 : v);
}

void Pit::setGate(int n, bool high) {
    Counter &c = _counters[size_t(n)];
    if (c.gate == high)
        return;
    const uint64_t t = tick();
    settle(c, t);
    c.gate = high;
    if (!c.loaded)
        return;
    switch (c.mode) {
    case 1:
    case 5:
        if (high) { // a trigger: the count from its next clock
            c.n = c.written;
            c.start = t + 1;
            c.running = true;
        }
        break;
    case 2:
    case 3:
        if (high) { // counting again from the count, the output high
            c.n = c.written;
            c.start = t + 1;
            c.hasPending = false;
            c.paused = false;
        } else {
            c.paused = true;
            c.pausedAt = t;
        }
        break;
    default: // 0 and 4: the gate pauses counting
        if (high && c.paused) {
            c.start += t - c.pausedAt;
            c.paused = false;
        } else if (!high && !c.paused) {
            c.paused = true;
            c.pausedAt = t;
        }
        break;
    }
    if (n == 0)
        update0();
}

uint8_t Pit::in(uint16_t port) {
    if (port == 0x61) {
        uint8_t v = _portB & 0x0f;
        // Bit 4 toggles at each of counter 1's periods, the refresh the BIOS
        // sets it to (about 15 µs).
        Counter &r = _counters[1];
        const uint64_t t = tick();
        settle(r, t);
        if (r.loaded && r.running && (r.mode == 2 || r.mode == 3)) {
            const int64_t e = elapsed(r, t);
            if (e >= 0 && (uint64_t(e) / period(r.n) & 1))
                v |= 0x10;
        }
        if (outputAt(_counters[2], t))
            v |= 0x20;
        return v;
    }
    if (port == 0x43)
        return 0xff; // the control word can't be read
    return readCounter(port - 0x40);
}

uint64_t Pit::speakerHigh(uint64_t from, uint64_t to) {
    if (!speakerData())
        return 0;
    Counter &c = _counters[2];
    uint64_t high = 0;
    for (uint64_t t = from; t < to;) {
        const bool level = outputAt(c, t);
        const uint64_t next = std::clamp<uint64_t>(nextChange(c, t), t + 1, to);
        if (level)
            high += next - t;
        t = next;
    }
    return high;
}

void Pit::out(uint16_t port, uint8_t value) {
    if ((port == 0x61 || port == 0x42 || (port == 0x43 && value >> 6 == 2)) && beforeSpeaker)
        beforeSpeaker();
    if (port == 0x61) {
        _portB = value & 0x0f;
        setGate(2, (value & 0x01) != 0);
        return;
    }
    if (port == 0x43)
        writeControl(value);
    else
        writeCount(port - 0x40, value);
}

void Pit::sync(SavedState &s) {
    s.part("pit");
    for (Counter &c : _counters) {
        s.io(c.mode);
        s.io(c.bcd);
        s.io(c.access);
        s.io(c.n);
        s.io(c.written);
        s.io(c.loaded);
        s.io(c.running);
        s.io(c.gate);
        s.io(c.start);
        s.io(c.pausedAt);
        s.io(c.paused);
        s.io(c.hasPending);
        s.io(c.pendingAt);
        s.io(c.writeHigh);
        s.io(c.lowWritten);
        s.io(c.readHigh);
        s.io(c.latched);
        s.io(c.latch);
        s.io(c.statusLatched);
        s.io(c.status);
        s.io(c.control);
    }
    s.io(_portB);
    s.io(_out0);
    _scheduler.sync(s, _event0, [this](uint64_t) { changed0(); });
    if (s.isLoading())
        _event0Set = _scheduler.waiting(_event0);
}

} // namespace reluva::pc
