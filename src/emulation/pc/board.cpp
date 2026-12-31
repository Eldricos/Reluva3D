// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/board.h"

#include "audio/opl_chip.h"

#include <algorithm>
#include <thread>

namespace reluva::pc {

// An OPL chip's ports, its time the machine's: the chip counts its timers
// and makes its samples only when told.
class Board::OplPorts : public PortDevice {
public:
    OplPorts(audio::OPLChip &chip, Scheduler &scheduler, uint16_t base)
        : _chip(chip), _scheduler(scheduler), _base(base), _last(scheduler.now()) {}

    uint8_t in(uint16_t port) override {
        advance();
        return _chip.read(port - _base);
    }
    void out(uint16_t port, uint8_t value) override {
        advance();
        _chip.write(port - _base, value);
    }

    void sync(SavedState &s) { s.io(_last); }

private:
    void advance() {
        const uint64_t now = _scheduler.now();
        _chip.advance(now - _last);
        _last = now;
    }

    audio::OPLChip &_chip;
    Scheduler &_scheduler;
    uint16_t _base;
    uint64_t _last;
};

// What the board needs of either processor: its count, its runs and its interrupt line.
class Board::Processor {
public:
    virtual ~Processor() = default;
    virtual uint64_t executed() const = 0;
    virtual void endRun() = 0;
    virtual Error run(uint64_t instructions, x86::Cpu::RunEnd &end) = 0;
    virtual bool halted() const = 0;
    virtual void setInterruptLine(bool raised) = 0;
};

class Board::Processor32 : public Processor {
public:
    explicit Processor32(x86::Cpu &cpu) : _cpu(cpu) {}
    uint64_t executed() const override { return _cpu.executed(); }
    void endRun() override { _cpu.endRun(); }
    Error run(uint64_t instructions, x86::Cpu::RunEnd &end) override { return _cpu.run(instructions, end); }
    bool halted() const override { return _cpu.halted(); }
    void setInterruptLine(bool raised) override { _cpu.setInterruptLine(raised); }

private:
    x86::Cpu &_cpu;
};

class Board::Processor16 : public Processor {
public:
    explicit Processor16(x86::Cpu16 &cpu) : _cpu(cpu) {}
    uint64_t executed() const override { return _cpu.executed(); }
    void endRun() override { _cpu.endRun(); }
    Error run(uint64_t instructions, x86::Cpu::RunEnd &end) override {
        x86::Cpu16::RunEnd its = x86::Cpu16::RunEnd::kSlice;
        const Error e = _cpu.run(instructions, its);
        end = its == x86::Cpu16::RunEnd::kHalted  ? x86::Cpu::RunEnd::kHalted
              : its == x86::Cpu16::RunEnd::kYield ? x86::Cpu::RunEnd::kYield
                                                  : x86::Cpu::RunEnd::kSlice;
        return e;
    }
    bool halted() const override { return _cpu.halted(); }
    void setInterruptLine(bool raised) override { _cpu.setInterruptLine(raised); }

private:
    x86::Cpu16 &_cpu;
};

Board::Board(const Settings &settings)
    : pit(scheduler), keyboard(scheduler), cmos(scheduler, settings.start, settings.memoryKiB),
      _pace(settings.instructionsPerSecond ? Pace::fixed(settings.instructionsPerSecond)
                                           : Pace::wallClock(settings.speedLimit)) {
    pics.map(bus);
    pit.map(bus);
    keyboard.map(bus);
    cmos.map(bus);
    dma.map(bus);
    pics.onChange = [this] {
        if (_cpu)
            _cpu->setInterruptLine(pics.output());
    };
    pit.onOutput0 = [this](bool high) { pics.setIrq(0, high); };
    keyboard.onIrq1 = [this](bool high) { pics.setIrq(1, high); };
    keyboard.onIrq12 = [this](bool high) { pics.setIrq(12, high); };
    cmos.onIrq8 = [this](bool high) { pics.setIrq(8, high); };

    // As an AT's BIOS leaves them, by the same writes: the master's vectors
    // at 08h, the slave's at 70h on its IR2, the timer, keyboard and slave
    // unmasked; counter 0 at 18.2 Hz in mode 3, counter 1 the 15 µs
    // refresh (IBM's AT technical reference).
    static constexpr uint8_t kBios[][2] = {
        {0x20, 0x11}, {0x21, 0x08}, {0x21, 0x04}, {0x21, 0x01}, {0x21, 0xf8}, //
        {0xa0, 0x11}, {0xa1, 0x70}, {0xa1, 0x02}, {0xa1, 0x01}, {0xa1, 0xff}, //
        {0x43, 0x36}, {0x40, 0x00}, {0x40, 0x00}, {0x43, 0x54}, {0x41, 0x12},
    };
    for (const auto &w : kBios)
        bus.out(w[0], w[1], 1);
}

Board::~Board() = default;

void Board::attach(x86::Cpu &cpu, x86::Cpu::Dos dos) {
    dma.setMemory(cpu.memory());
    dos.ports = &bus;
    dos.acknowledge = [this](x86::Cpu &) { return pics.acknowledge(); };
    cpu.setDos(std::move(dos));
    attachProcessor(std::make_unique<Processor32>(cpu));
}

void Board::attach(x86::Cpu16 &cpu) {
    dma.setMemory(cpu.memory());
    cpu.portIn = [this](x86::Cpu16 &, uint16_t port, int size) { return bus.in(port, size); };
    cpu.portOut = [this](x86::Cpu16 &, uint16_t port, uint32_t value, int size) { bus.out(port, value, size); };
    cpu.acknowledge = [this](x86::Cpu16 &) { return pics.acknowledge(); };
    attachProcessor(std::make_unique<Processor16>(cpu));
}

void Board::attachProcessor(std::unique_ptr<Processor> processor) {
    _cpu = std::move(processor);
    _pace.skip(_cpu->executed());
    bus.beforeAccess = [this](uint16_t) { catchUp(); };
    // A write may bring an event nearer than the slice's end: the run
    // ends, to start again with a slice to it.
    bus.afterWrite = [this](uint16_t) {
        if (_running && scheduler.next() < _runEndsAt)
            _cpu->endRun();
    };
    _cpu->setInterruptLine(pics.output());
}

void Board::catchUp() {
    if (_cpu)
        scheduler.advanceTo(scheduler.now() + _pace.elapsed(_cpu->executed()));
}

uint64_t Board::now() {
    catchUp();
    return scheduler.now();
}

Error Board::run(uint64_t cycles, x86::Cpu::RunEnd &end) {
    end = x86::Cpu::RunEnd::kSlice;
    if (!_cpu)
        return Error::fail("no processor attached to the board");
    catchUp();
    const uint64_t target = scheduler.now() + cycles;
    while (scheduler.now() < target) {
        const uint64_t now = scheduler.now();
        const uint64_t to = std::min(target, scheduler.next());
        if (to <= now) { // an event due
            scheduler.advanceTo(now);
            continue;
        }
        _running = true;
        _runEndsAt = to;
        // A twentieth of a second's at most, so a stall doesn't come back
        // as a burst.
        const uint64_t owed = _pace.limit() ? std::min(_owed, kClockRate / 20) : 0;
        _owed -= owed;
        const Error e = _cpu->run(_pace.instructionsFor(to - now + owed), end);
        _running = false;
        catchUp();
        // A run the host took longer over than its time (CI's Macs do, for a
        // short slice) took time its instructions must still have, as a
        // sleep that ran over does.
        if (_pace.limit() && scheduler.now() > to)
            _owed = std::min(_owed + (scheduler.now() - to), kClockRate / 20);
        if (e)
            return e;
        if (end == x86::Cpu::RunEnd::kYield)
            return Error::success();
        // A processor held to a limit that ran its instructions early waits,
        // as a halted one does, for the wall clock to reach them.
        const bool early = end == x86::Cpu::RunEnd::kSlice && _pace.limit() && scheduler.now() < to;
        if ((end == x86::Cpu::RunEnd::kHalted || early) && scheduler.now() < to) {
            if (_pace.isFixed()) {
                _pace.skip(_cpu->executed());
                scheduler.advanceTo(to);
            } else {
                // Not past an event the run itself set sooner.
                const uint64_t until = std::min(to, scheduler.next());
                if (until > scheduler.now())
                    std::this_thread::sleep_until(_pace.wallTimeIn(until - scheduler.now()));
                catchUp();
                // A sleep that ran over (macOS's often do, by milliseconds)
                // took time the instructions must still have.
                if (scheduler.now() > until)
                    _owed = std::min(_owed + (scheduler.now() - until), kClockRate / 20);
            }
        }
    }
    // What a sleep or a run past the target left owed is run before the
    // run ends: its time has passed, so the next run doesn't have to.
    if (_pace.limit() && _owed && !_cpu->halted()) {
        const uint64_t owed = std::min(_owed, kClockRate / 20);
        _owed -= owed;
        _running = true;
        _runEndsAt = scheduler.now();
        const Error e = _cpu->run(_pace.instructionsFor(owed), end);
        _running = false;
        catchUp();
        if (e)
            return e;
        if (end == x86::Cpu::RunEnd::kYield)
            return Error::success();
    }
    end = _cpu->halted() ? x86::Cpu::RunEnd::kHalted : x86::Cpu::RunEnd::kSlice;
    return Error::success();
}

void Board::placeOpl(audio::OPLChip &chip, uint16_t base, int ports) {
    _opls.push_back(std::make_unique<OplPorts>(chip, scheduler, base));
    bus.map(base, uint32_t(ports ? ports : chip.kind() == audio::OPLChip::kOPL3 ? 4 : 2), _opls.back().get());
}

void Board::sync(SavedState &s) {
    s.part("board");
    scheduler.sync(s);
    pics.sync(s);
    pit.sync(s);
    keyboard.sync(s);
    cmos.sync(s);
    dma.sync(s);
    _pace.sync(s);
    uint64_t opls = _opls.size();
    s.io(opls);
    if (opls != _opls.size())
        s.fail("a board with other FM chips");
    for (const auto &o : _opls)
        o->sync(s);
}

} // namespace reluva::pc
