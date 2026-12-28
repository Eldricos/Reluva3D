// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/pic.h"

namespace reluva::pc {

void Pic::setLine(int line, bool high) {
    const auto bit = uint8_t(1u << (line & 7));
    const bool was = (_levels & bit) != 0;
    _levels = high ? uint8_t(_levels | bit) : uint8_t(_levels & ~bit);
    if (_level) {
        // In level mode the request is the line's: it goes when the line does.
        _irr = high ? uint8_t(_irr | bit) : uint8_t(_irr & ~bit);
    } else if (high && !was) {
        _irr |= bit;
    } else if (!high) {
        // An edge request the line drops before INTA is lost too (the
        // data sheet: the request must stay high until the acknowledge).
        _irr &= uint8_t(~bit);
    }
    changed();
}

int Pic::pending() const {
    const uint8_t asked = _irr & uint8_t(~_imr);
    if (!asked)
        return -1;
    for (int r = 0; r < 8; ++r) {
        const int line = (_lowest + 1 + r) & 7;
        const auto bit = uint8_t(1u << line);
        // In service blocks its own level and every one below it; in
        // special mask mode, one that's masked blocks only its own.
        if (_isr & bit) {
            if (_specialMask && (_imr & bit))
                continue;
            return -1;
        }
        if (asked & bit)
            return line;
    }
    return -1;
}

int Pic::acknowledge() {
    const int line = pending();
    if (line < 0)
        return 7; // spurious: IR7's vector, nothing set in service
    const auto bit = uint8_t(1u << line);
    if (!_level)
        _irr &= uint8_t(~bit);
    if (_autoEoi) {
        if (_rotateInAutoEoi)
            _lowest = line;
    } else {
        _isr |= bit;
    }
    changed();
    return line;
}

void Pic::endOfInterrupt(int line, bool rotate) {
    if (line < 0) { // non-specific: the highest-priority one in service
        for (int r = 0; r < 8 && line < 0; ++r) {
            const int l = (_lowest + 1 + r) & 7;
            if (_isr >> l & 1)
                line = l;
        }
        if (line < 0)
            return;
    }
    _isr &= uint8_t(~(1u << line));
    if (rotate)
        _lowest = line;
}

uint8_t Pic::in(uint16_t port) {
    if (port & 1)
        return _imr;
    if (_poll) {
        // A poll command's read is the acknowledge: bit 7 if one was asked for, and its IR.
        _poll = false;
        const bool asked = pending() >= 0;
        const int line = acknowledge();
        return asked ? uint8_t(0x80 | line) : 0;
    }
    return _readIsr ? _isr : _irr;
}

void Pic::out(uint16_t port, uint8_t value) {
    if (!(port & 1)) {
        if (value & 0x10) { // ICW1
            _step = 2;
            _needIcw4 = (value & 0x01) != 0;
            _single = (value & 0x02) != 0;
            _level = (value & 0x08) != 0;
            // Reset as the data sheet says, the request edges with it; and
            // what ICW4 sets, when it won't come *(inferred)*.
            _imr = 0;
            _irr = _level ? _levels : 0;
            _isr = 0;
            _lowest = 7;
            _specialMask = false;
            _readIsr = false;
            _poll = false;
            if (!_needIcw4) {
                _autoEoi = false;
                _rotateInAutoEoi = false;
            }
        } else if (value & 0x08) { // OCW3
            if (value & 0x04)
                _poll = true;
            if (value & 0x02)
                _readIsr = (value & 0x01) != 0;
            if (value & 0x40)
                _specialMask = (value & 0x20) != 0;
        } else { // OCW2: R, SL and EOI in bits 7-5, the level in 2-0
            const int line = value & 7;
            switch (value >> 5) {
            case 1: // non-specific EOI
                endOfInterrupt(-1, false);
                break;
            case 3: // specific EOI
                endOfInterrupt(line, false);
                break;
            case 5: // rotate on non-specific EOI
                endOfInterrupt(-1, true);
                break;
            case 7: // rotate on specific EOI
                endOfInterrupt(line, true);
                break;
            case 4: // rotate in automatic EOI mode: set
                _rotateInAutoEoi = true;
                break;
            case 0: // and clear
                _rotateInAutoEoi = false;
                break;
            case 6: // set priority: `line` the lowest
                _lowest = line;
                break;
            default: // 2: no operation
                break;
            }
        }
        changed();
        return;
    }
    switch (_step) {
    case 2:
        _vectorBase = value;
        _step = _single ? (_needIcw4 ? 4 : 0) : 3;
        break;
    case 3:
        _cascade = value;
        _step = _needIcw4 ? 4 : 0;
        break;
    case 4:
        // The processor mode (bit 0) and buffering (bits 2-3) change
        // nothing a program sees here; special fully nested mode (bit 4)
        // isn't kept.
        _autoEoi = (value & 0x02) != 0;
        _step = 0;
        break;
    default: // OCW1
        _imr = value;
        break;
    }
    changed();
}

PicPair::PicPair() {
    master.onChange = [this] {
        if (onChange)
            onChange();
    };
    slave.onChange = [this] { slaveChanged(); };
}

void PicPair::slaveChanged() {
    master.setLine(2, slave.output());
}

void PicPair::setIrq(int irq, bool high) {
    if (irq >= 8)
        slave.setLine(irq - 8, high);
    else
        master.setLine(irq, high);
}

uint8_t PicPair::acknowledge() {
    const int line = master.acknowledge();
    if (master.cascaded(line))
        return slave.vector(slave.acknowledge());
    return master.vector(line);
}

void PicPair::map(PortBus &bus) {
    bus.map(0x20, 2, &master);
    bus.map(0xa0, 2, &slave);
}

void Pic::sync(SavedState &s) {
    s.io(_irr);
    s.io(_isr);
    s.io(_imr);
    s.io(_levels);
    s.io(_step);
    s.io(_needIcw4);
    s.io(_single);
    s.io(_level);
    s.io(_autoEoi);
    s.io(_rotateInAutoEoi);
    s.io(_specialMask);
    s.io(_readIsr);
    s.io(_poll);
    s.io(_vectorBase);
    s.io(_cascade);
    s.io(_lowest);
}

void PicPair::sync(SavedState &s) {
    s.part("pics");
    master.sync(s);
    slave.sync(s);
}

} // namespace reluva::pc
