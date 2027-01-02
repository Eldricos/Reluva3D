// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// RenderD3D.dll's block fits, natively: how they were worked out, and how
// sure that is, in docs/engines/nightfire/research/texture-blocks.md. Each
// follows its routine an x87 operation at a time, as the emulator does
// them (in doubles, each result rounded to a float where the precision
// control asks, each store to memory a float), so that the registers, the
// stack and the results are the emulator's, bit for bit. The counts added
// up as they go are the instructions of each stretch of the routine that
// runs without a branch, counted from its code.

#include "engines/nightfire/host/texture_blocks.h"

#include "emulation/x86/disasm.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace reluva::nightfire {

namespace {

using x86::Cpu;

// Where the routines are in RenderD3D.dll as built (it's moved as loaded),
// and the hashes of their bytes there.
constexpr uint32_t kAlphaAt = 0x440453e9;
constexpr uint32_t kAlphaSize = 0x305;
constexpr uint64_t kAlphaHash = 0xae999d974ece935full;
constexpr uint32_t kColourAt = 0x440456ee;
constexpr uint32_t kColourSize = 0x56b;
constexpr uint64_t kColourHash = 0xa2b4aa331da19bc7ull;
// What both call to set the rounding to chop, the control word kept.
constexpr uint32_t kChopAt = 0x440452ad;
constexpr uint32_t kChopSize = 0x23;
constexpr uint64_t kChopHash = 0x580195f97ab58e50ull;
constexpr uint32_t kChopInstructions = 12;
constexpr uint32_t kSavedControl = 0x4409f020; // where that keeps it

constexpr uint16_t kC0 = 1u << 8;
constexpr uint16_t kC1 = 1u << 9;
constexpr uint16_t kC2 = 1u << 10;
constexpr uint16_t kC3 = 1u << 14;

// The x87 unit as the emulator has it (fpu.cpp): its stack, its results
// rounded by the precision control, its compares' condition codes.
class X87 {
public:
    explicit X87(Cpu::Fpu &fpu) : _f(fpu), _single((fpu.control & 0x300) == 0) {}
    void push(double v) {
        _f.top = uint8_t((_f.top - 1) & 7);
        _f.regs[_f.top] = v;
        _f.tags &= uint8_t(~(1u << _f.top));
        _f.exactValid &= uint8_t(~(1u << _f.top));
    }
    // FLD ST(i): what it copies is never an exact integer here, as the
    // routines push all they use.
    void pushCopy(int i) { push(st(i)); }
    double pop() {
        const double v = _f.regs[_f.top];
        _f.tags |= uint8_t(1u << _f.top);
        _f.top = uint8_t((_f.top + 1) & 7);
        return v;
    }
    float popFloat() { return float(pop()); }
    double &st(int i) { return _f.regs[size_t((_f.top + i) & 7)]; }
    double add(double x, double y) const { return round(x86::x87Sum(x + y, x, y)); }
    double sub(double x, double y) const { return round(x86::x87Sum(x - y, x, y)); }
    double subr(double x, double y) const { return round(x86::x87Sum(y - x, x, y)); }
    double mul(double x, double y) const { return round(x86::x87Sum(x * y, x, y)); }
    double div(double x, double y) const { return round(x86::x87Sum(x / y, x, y)); }
    double divr(double x, double y) const { return round(x86::x87Sum(y / x, x, y)); }
    // Unordered by the compares themselves, as Cpu::fpuCompare: a call of
    // std::isnan is one into the C library with some (Visual Studio's
    // before 2022's 17.12, for Clang too), and the fits make hundreds.
    void compare(double a, double b) {
        uint16_t c = 0;
        if (a < b)
            c = kC0;
        else if (a == b)
            c = kC3;
        else if (!(a > b))
            c = kC3 | kC2 | kC0;
        _f.status = uint16_t((_f.status & ~(kC3 | kC2 | kC1 | kC0)) | c);
    }

private:
    double round(double v) const { return _single ? double(float(v)) : v; }
    Cpu::Fpu &_f;
    bool _single;
};

// FISTP with the rounding chopped (the routines set it): the integer
// indefinite for what doesn't fit.
int32_t chopped(double v) {
    return v > -2147483649.0 && v < 2147483648.0 ? int32_t(v) : INT32_MIN;
}

uint32_t bitsOf(float f) {
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}

float floatAt(const Cpu &cpu, uint32_t address) {
    const uint32_t bits = cpu.read32(address);
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

} // namespace

bool fitAlpha(const AlphaFitInput &in, Cpu::Fpu &fpu, AlphaFitOutput &out) {
    const uint32_t steps = in.steps;
    if (steps != 6 && steps != 8)
        return false;
    const bool six = steps == 6;
    X87 x(fpu);
    uint64_t n = 9 + (six ? 3 : 2) + 7;
    float low;
    float high;
    x.push(1);
    low = x.popFloat();
    x.push(0);
    high = x.popFloat();
    for (const float a : in.alphas) {
        // Six steps leave 0 and 1 to steps of their own: the ends are
        // the least and most between them.
        n += 7;
        x.push(a);
        x.compare(a, low);
        x.pop();
        if (a < low) {
            if (six) {
                n += 5;
                x.push(a);
                x.compare(a, in.zero);
                x.pop();
                if (a > in.zero)
                    n += 2, low = a;
            } else {
                n += 2, low = a;
            }
        }
        n += 5;
        x.push(a);
        x.compare(a, high);
        x.pop();
        if (a > high) {
            if (six) {
                n += 5;
                x.push(a);
                x.compare(a, in.one);
                x.pop();
                if (a < in.one)
                    n += 2, high = a;
            } else {
                n += 2, high = a;
            }
        }
        n += 3;
    }
    if (!six)
        n += 1;
    n += 5;
    const int32_t last = int32_t(steps - 1);
    x.push(double(last));
    if (last < 0)
        n += 1, x.st(0) = x.add(x.st(0), in.wrap);
    n += 3 + kChopInstructions;
    const float span = x.popFloat();
    std::array<float, 8> palette{};
    bool fitted = false;
    for (uint32_t pass = 0;;) {
        n += 6;
        x.push(high);
        x.st(0) = x.sub(x.st(0), low);
        x.compare(x.st(0), in.narrowest);
        if (x.st(0) < in.narrowest) {
            n += 1;
            x.pop();
            break;
        }
        n += 6 + 5;
        x.push(span);
        x.st(0) = x.div(x.st(0), x.st(1));
        const float scale = x.popFloat();
        x.pop();
        for (uint32_t k = 0; k < steps; ++k) {
            n += 9;
            x.push(high);
            x.st(0) = x.mul(x.st(0), in.toHigh[k]);
            x.push(low);
            x.st(0) = x.mul(x.st(0), in.fromLow[k]);
            x.st(1) = x.add(x.st(1), x.st(0));
            x.pop();
            palette[k] = x.popFloat();
        }
        n += 1 + 2;
        if (six) {
            n += 4;
            x.push(0);
            palette[6] = x.popFloat();
            x.push(1);
            palette[7] = x.popFloat();
        }
        n += 9;
        float sumLow;
        float sumHigh;
        float weightLow;
        float weightHigh;
        x.push(0);
        sumLow = x.popFloat();
        x.push(0);
        sumHigh = x.popFloat();
        x.push(0);
        weightLow = x.popFloat();
        x.push(0);
        weightHigh = x.popFloat();
        for (uint32_t i = 0; i < 16; ++i) {
            const float a = in.alphas[i];
            n += 9;
            x.push(a);
            x.st(0) = x.sub(x.st(0), low);
            x.st(0) = x.mul(x.st(0), scale);
            x.compare(x.st(0), in.zero);
            const double t = x.st(0);
            int32_t step = 0;
            bool counted = true;
            if (t <= in.zero) {
                n += 3;
                x.pop();
                if (six) {
                    // Left to the mode's 0 if nearer it than the low end.
                    n += 6;
                    x.push(low);
                    x.st(0) = x.mul(x.st(0), in.half);
                    x.compare(x.st(0), a);
                    counted = !(x.pop() >= a);
                }
                if (counted)
                    n += 2, step = 0;
            } else {
                n += 4;
                x.compare(t, span);
                if (t >= span) {
                    n += 3;
                    x.pop();
                    if (six) {
                        n += 7;
                        x.push(high);
                        x.st(0) = x.add(x.st(0), in.one);
                        x.st(0) = x.mul(x.st(0), in.half);
                        x.compare(x.st(0), a);
                        counted = !(x.pop() <= a);
                    }
                    if (counted)
                        n += 2, step = last;
                } else {
                    n += 5;
                    x.st(0) = x.add(x.st(0), in.half);
                    x.push(x.popFloat());
                    step = chopped(x.pop());
                }
            }
            bool fit = false;
            if (counted) {
                n += 2;
                if (uint32_t(step) < steps) {
                    fit = true;
                    n += 24;
                    x.push(a);
                    x.st(0) = x.sub(x.st(0), palette[size_t(step)]);
                    x.pushCopy(0);
                    x.st(0) = x.mul(x.st(0), in.fromLow[size_t(step)]);
                    x.st(0) = x.add(x.st(0), sumLow);
                    sumLow = x.popFloat();
                    x.push(in.fromLow[size_t(step)]);
                    x.pushCopy(0);
                    x.st(0) = x.mul(x.st(0), x.st(1));
                    x.st(0) = x.add(x.st(0), weightLow);
                    weightLow = x.popFloat();
                    x.pop();
                    x.st(0) = x.mul(x.st(0), in.toHigh[size_t(step)]);
                    x.st(0) = x.add(x.st(0), sumHigh);
                    sumHigh = x.popFloat();
                    x.push(in.toHigh[size_t(step)]);
                    x.pushCopy(0);
                    x.st(0) = x.mul(x.st(0), x.st(1));
                    x.st(0) = x.add(x.st(0), weightHigh);
                    weightHigh = x.popFloat();
                    x.pop();
                }
            }
            if (i == 15)
                fitted = fit;
            n += 3;
        }
        // Each end moved by its least-squares step, and kept in order.
        n += 5;
        x.push(weightLow);
        x.compare(weightLow, in.zero);
        x.pop();
        if (weightLow > in.zero) {
            n += 4;
            x.push(sumLow);
            x.st(0) = x.div(x.st(0), weightLow);
            x.st(0) = x.subr(x.st(0), low);
            low = x.popFloat();
        }
        n += 5;
        x.push(weightHigh);
        x.compare(weightHigh, in.zero);
        x.pop();
        if (weightHigh > in.zero) {
            n += 4;
            x.push(sumHigh);
            x.st(0) = x.div(x.st(0), weightHigh);
            x.st(0) = x.subr(x.st(0), high);
            high = x.popFloat();
        }
        n += 5;
        x.push(low);
        x.compare(low, high);
        x.pop();
        if (low > high) {
            n += 4;
            x.push(low);
            const float was = high;
            high = x.popFloat();
            low = was;
        }
        // Done when both steps were small.
        n += 6;
        x.push(sumLow);
        x.st(0) = x.mul(x.st(0), sumLow);
        x.compare(x.st(0), in.settled);
        bool again = !(x.pop() < in.settled);
        if (!again) {
            n += 6;
            x.push(sumHigh);
            x.st(0) = x.mul(x.st(0), sumHigh);
            x.compare(x.st(0), in.settled);
            again = !(x.pop() < in.settled);
        }
        if (!again)
            break;
        n += 3;
        if (++pass >= 8) {
            n += 1;
            break;
        }
    }
    // The control word restored, and the ends held to 0 to 1.
    n += 11;
    const auto held = [&](float v) {
        x.push(v);
        x.compare(v, in.zero);
        x.pop();
        if (v < in.zero) {
            n += 2;
            x.push(0);
            return;
        }
        n += 5;
        x.push(v);
        x.compare(v, in.one);
        x.pop();
        if (v > in.one)
            n += 2, x.push(1);
        else
            n += 1, x.push(v);
    };
    held(low);
    n += 7;
    out.low = x.popFloat();
    held(high);
    n += 4;
    out.high = x.popFloat();
    out.lastPointFitted = fitted;
    out.instructions = n;
    return true;
}

bool fitColour(const ColourFitInput &in, Cpu::Fpu &fpu, ColourFitOutput &out) {
    const uint32_t steps = in.steps;
    if (steps != 3 && steps != 4)
        return false;
    X87 x(fpu);
    uint64_t n = 5 + (steps == 3 ? 3 : 2) + 21;
    std::array<float, 3> low = in.lowStart;
    std::array<float, 3> high{};
    x.push(0);
    high[0] = x.popFloat();
    x.push(0);
    high[1] = float(x.st(0));
    x.push(0);
    high[2] = x.popFloat();
    // The box around the colours; its green top is kept on the stack.
    for (const auto &c : in.colours) {
        for (int k = 0; k < 3; ++k) {
            n += 5;
            x.push(c[size_t(k)]);
            x.compare(c[size_t(k)], low[size_t(k)]);
            x.pop();
            if (c[size_t(k)] < low[size_t(k)])
                n += 2, low[size_t(k)] = c[size_t(k)];
        }
        n += 5;
        x.push(c[0]);
        x.compare(c[0], high[0]);
        x.pop();
        if (c[0] > high[0])
            n += 2, high[0] = c[0];
        n += 4;
        x.compare(x.st(0), c[1]);
        if (x.st(0) < c[1]) {
            n += 2;
            x.pop();
            x.push(c[1]);
        }
        n += 5;
        x.push(c[2]);
        x.compare(c[2], high[2]);
        x.pop();
        if (c[2] > high[2])
            n += 2, high[2] = c[2];
        n += 3;
    }
    n += 22;
    high[1] = float(x.st(0));
    x.push(high[0]);
    x.st(0) = x.sub(x.st(0), low[0]);
    const float dr = x.popFloat();
    x.push(low[1]);
    x.st(0) = x.subr(x.st(0), x.st(1));
    float dg = x.popFloat();
    x.push(high[2]);
    x.st(0) = x.sub(x.st(0), low[2]);
    x.pushCopy(0);
    x.st(0) = x.mul(x.st(0), x.st(1));
    x.push(dg);
    x.st(0) = x.mul(x.st(0), dg);
    x.st(1) = x.add(x.st(1), x.st(0));
    x.pop();
    x.push(dr);
    x.st(0) = x.mul(x.st(0), dr);
    x.st(1) = x.add(x.st(1), x.st(0));
    x.pop();
    x.compare(x.st(0), in.tiny);
    const float length = float(x.st(0));
    const auto finish = [&](ColourFitOutput::End end) {
        out.low = low;
        out.high = high;
        out.end = end;
        out.instructions = n;
        return true;
    };
    if (x.st(0) < in.tiny) {
        // All one colour.
        n += 14 + 7;
        x.pop();
        x.pop();
        high[1] = x.popFloat();
        return finish(ColourFitOutput::End::kFlat);
    }
    // Which diagonal of the box the colours lie along: the one whose
    // spread across it is least.
    n += 34;
    x.push(1);
    x.st(1) = x.divr(x.st(1), x.st(0));
    x.pop();
    x.push(dr);
    x.st(0) = x.mul(x.st(0), x.st(1));
    const float nr = x.popFloat();
    x.push(dg);
    x.st(0) = x.mul(x.st(0), x.st(1));
    const float ng = x.popFloat();
    x.st(0) = x.mul(x.st(0), x.st(1));
    const float nb = x.popFloat();
    x.pop();
    x.push(in.half);
    x.push(high[0]);
    x.st(0) = x.add(x.st(0), low[0]);
    x.st(0) = x.mul(x.st(0), x.st(1));
    const float cr = x.popFloat();
    x.pushCopy(1);
    x.st(0) = x.add(x.st(0), low[1]);
    x.st(0) = x.mul(x.st(0), x.st(1));
    const float cg = x.popFloat();
    x.push(high[2]);
    x.st(0) = x.add(x.st(0), low[2]);
    x.st(0) = x.mul(x.st(0), x.st(1));
    const float cb = x.popFloat();
    x.pop();
    std::array<float, 4> spread{}; // [0] the stack's, then three kept
    x.push(0);
    spread[3] = x.popFloat();
    x.push(0);
    spread[2] = x.popFloat();
    x.push(0);
    spread[1] = x.popFloat();
    x.push(0);
    for (const auto &c : in.colours) {
        n += 44;
        x.push(c[0]);
        x.st(0) = x.sub(x.st(0), cr);
        x.st(0) = x.mul(x.st(0), nr);
        const float u = x.popFloat();
        x.push(c[1]);
        x.st(0) = x.sub(x.st(0), cg);
        x.st(0) = x.mul(x.st(0), ng);
        const float v = x.popFloat();
        x.push(c[2]);
        x.st(0) = x.sub(x.st(0), cb);
        x.st(0) = x.mul(x.st(0), nb);
        x.push(v);
        x.st(0) = x.add(x.st(0), x.st(1));
        x.st(0) = x.add(x.st(0), u);
        x.pushCopy(0);
        x.st(0) = x.mul(x.st(0), x.st(1));
        x.st(3) = x.add(x.st(3), x.st(0));
        x.pop();
        x.pop();
        x.push(v);
        x.st(0) = x.add(x.st(0), u);
        x.st(0) = x.sub(x.st(0), x.st(1));
        x.pushCopy(0);
        x.st(0) = x.mul(x.st(0), x.st(1));
        x.st(0) = x.add(x.st(0), spread[1]);
        spread[1] = x.popFloat();
        x.pop();
        x.push(u);
        x.st(0) = x.sub(x.st(0), v);
        x.pushCopy(0);
        x.st(0) = x.add(x.st(0), x.st(2));
        x.pushCopy(0);
        x.st(0) = x.mul(x.st(0), x.st(1));
        x.st(0) = x.add(x.st(0), spread[2]);
        spread[2] = x.popFloat();
        x.pop();
        x.st(1) = x.subr(x.st(1), x.st(0));
        x.pop();
        x.pushCopy(0);
        x.st(0) = x.mul(x.st(0), x.st(1));
        x.st(0) = x.add(x.st(0), spread[3]);
        spread[3] = x.popFloat();
        x.pop();
    }
    n += 5;
    spread[0] = float(x.st(0));
    uint32_t widest = 0;
    for (uint32_t k = 1; k < 4; ++k) {
        n += 5;
        x.compare(x.st(0), spread[k]);
        if (x.st(0) < spread[k]) {
            n += 3;
            x.pop();
            widest = k;
            x.push(spread[k]);
        }
        n += 3;
    }
    n += 3;
    x.pop();
    if (widest & 2) {
        n += 5;
        const float was = low[1];
        low[1] = x.popFloat();
        x.push(was);
        high[1] = float(x.st(0));
    }
    n += 2;
    if (widest & 1) {
        n += 4;
        x.push(low[2]);
        const float was = high[2];
        high[2] = x.popFloat();
        low[2] = was;
    }
    n += 5;
    x.push(length);
    x.compare(length, in.flat);
    x.pop();
    if (length < in.flat) {
        // Too short a line to fit.
        n += 12 + 1 + 7;
        high[1] = x.popFloat();
        return finish(ColourFitOutput::End::kLine);
    }
    n += 7;
    x.pop();
    const int32_t last = int32_t(steps - 1);
    x.push(double(last));
    if (last < 0)
        n += 1, x.st(0) = x.add(x.st(0), in.wrap);
    n += 4 + kChopInstructions;
    const float span = x.popFloat();
    x.push(in.settled);
    std::array<std::array<float, 3>, 4> palette{};
    for (uint32_t pass = 0;;) {
        n += 2 + 5;
        for (uint32_t k = 0; k < steps; ++k) {
            n += 22;
            for (int c = 0; c < 3; ++c) {
                x.push(low[size_t(c)]);
                x.st(0) = x.mul(x.st(0), in.fromLow[k]);
                x.push(high[size_t(c)]);
                x.st(0) = x.mul(x.st(0), in.toHigh[k]);
                x.st(1) = x.add(x.st(1), x.st(0));
                x.pop();
                palette[k][size_t(c)] = x.popFloat();
            }
        }
        n += 19;
        x.push(high[0]);
        x.st(0) = x.sub(x.st(0), low[0]);
        x.push(high[1]);
        x.st(0) = x.sub(x.st(0), low[1]);
        dg = x.popFloat();
        x.push(high[2]);
        x.st(0) = x.sub(x.st(0), low[2]);
        x.pushCopy(0);
        x.st(0) = x.mul(x.st(0), x.st(1));
        x.push(dg);
        x.st(0) = x.mul(x.st(0), dg);
        x.st(1) = x.add(x.st(1), x.st(0));
        x.pop();
        x.pushCopy(2);
        x.st(0) = x.mul(x.st(0), x.st(3));
        x.st(1) = x.add(x.st(1), x.st(0));
        x.pop();
        x.compare(x.st(0), in.flat);
        if (x.st(0) < in.flat) {
            n += 3 + 16 + 1 + 7;
            x.pop();
            x.pop();
            x.pop();
            x.pop();
            return finish(ColourFitOutput::End::kNarrowed);
        }
        n += 29;
        x.st(0) = x.divr(x.st(0), span);
        x.pushCopy(0);
        x.st(0) = x.mul(x.st(0), x.st(3));
        const float toR = x.popFloat();
        x.push(dg);
        x.st(0) = x.mul(x.st(0), x.st(1));
        const float toG = x.popFloat();
        x.st(0) = x.mul(x.st(0), x.st(1));
        const float toB = x.popFloat();
        x.pop();
        x.pop();
        // The sums of the least-squares steps: of each end's weight, and
        // of its weight times the error in each channel.
        float lowSpread[3];
        float highSpread[3];
        float lowWeight;
        float highWeight;
        x.push(0);
        highSpread[2] = x.popFloat();
        x.push(0);
        highSpread[1] = x.popFloat();
        x.push(0);
        highSpread[0] = x.popFloat();
        x.push(0);
        lowSpread[2] = x.popFloat();
        x.push(0);
        lowSpread[1] = x.popFloat();
        x.push(0);
        lowSpread[0] = x.popFloat();
        x.push(0);
        highWeight = x.popFloat();
        x.push(0);
        lowWeight = x.popFloat();
        for (const auto &c : in.colours) {
            n += 16;
            x.push(c[1]);
            x.st(0) = x.sub(x.st(0), low[1]);
            x.st(0) = x.mul(x.st(0), toG);
            x.push(c[0]);
            x.st(0) = x.sub(x.st(0), low[0]);
            x.st(0) = x.mul(x.st(0), toR);
            x.st(1) = x.add(x.st(1), x.st(0));
            x.pop();
            x.push(c[2]);
            x.st(0) = x.sub(x.st(0), low[2]);
            x.st(0) = x.mul(x.st(0), toB);
            x.st(1) = x.add(x.st(1), x.st(0));
            x.pop();
            const float along = float(x.st(0));
            x.compare(x.st(0), span);
            const bool beyond = x.st(0) >= span;
            x.pop();
            int32_t step;
            if (beyond) {
                n += 2;
                step = last;
            } else {
                n += 8;
                x.pop();
                x.push(along);
                x.st(0) = x.add(x.st(0), in.half);
                x.push(x.popFloat());
                step = chopped(x.pop());
                x.push(in.settled);
                if (step < 0 || uint32_t(step) >= steps)
                    return false;
            }
            out.lastStep = uint32_t(step);
            n += 58;
            const auto &p = palette[size_t(step)];
            x.push(p[0]);
            x.st(0) = x.sub(x.st(0), c[0]);
            x.push(p[1]);
            x.st(0) = x.sub(x.st(0), c[1]);
            const float eg = x.popFloat();
            x.push(p[2]);
            x.st(0) = x.sub(x.st(0), c[2]);
            x.push(in.fromLow[size_t(step)]);
            x.st(0) = x.mul(x.st(0), in.eighth);
            x.push(in.toHigh[size_t(step)]);
            x.st(0) = x.mul(x.st(0), in.eighth);
            x.pushCopy(1);
            x.st(0) = x.mul(x.st(0), in.fromLow[size_t(step)]);
            x.st(0) = x.add(x.st(0), lowWeight);
            lowWeight = x.popFloat();
            x.pushCopy(1);
            x.st(0) = x.mul(x.st(0), x.st(4));
            x.st(0) = x.add(x.st(0), lowSpread[0]);
            lowSpread[0] = x.popFloat();
            x.pushCopy(1);
            x.st(0) = x.mul(x.st(0), eg);
            x.st(0) = x.add(x.st(0), lowSpread[1]);
            lowSpread[1] = x.popFloat();
            x.pushCopy(1);
            x.st(0) = x.mul(x.st(0), x.st(3));
            x.st(0) = x.add(x.st(0), lowSpread[2]);
            lowSpread[2] = x.popFloat();
            x.pushCopy(0);
            x.st(0) = x.mul(x.st(0), in.toHigh[size_t(step)]);
            x.st(0) = x.add(x.st(0), highWeight);
            highWeight = x.popFloat();
            x.pushCopy(0);
            x.st(0) = x.mul(x.st(0), x.st(4));
            x.st(0) = x.add(x.st(0), highSpread[0]);
            highSpread[0] = x.popFloat();
            x.push(eg);
            x.st(0) = x.mul(x.st(0), x.st(1));
            x.st(0) = x.add(x.st(0), highSpread[1]);
            highSpread[1] = x.popFloat();
            x.st(0) = x.mul(x.st(0), x.st(2));
            x.st(0) = x.add(x.st(0), highSpread[2]);
            highSpread[2] = x.popFloat();
            x.pop();
            x.pop();
            x.pop();
        }
        const auto moved = [&](std::array<float, 3> &end, float weight, const float *by) {
            n += 5;
            x.push(weight);
            x.compare(weight, in.zero);
            x.pop();
            if (!(weight > in.zero))
                return;
            n += 13;
            x.push(in.minusOne);
            x.st(0) = x.div(x.st(0), weight);
            x.push(by[0]);
            x.st(0) = x.mul(x.st(0), x.st(1));
            x.st(0) = x.add(x.st(0), end[0]);
            end[0] = x.popFloat();
            x.push(by[1]);
            x.st(0) = x.mul(x.st(0), x.st(1));
            x.st(0) = x.add(x.st(0), end[1]);
            end[1] = x.popFloat();
            x.st(0) = x.mul(x.st(0), by[2]);
            x.st(0) = x.add(x.st(0), end[2]);
            end[2] = x.popFloat();
        };
        moved(low, lowWeight, lowSpread);
        moved(high, highWeight, highSpread);
        bool again = false;
        for (const float s : {lowSpread[0], lowSpread[1], lowSpread[2], highSpread[0], highSpread[1], highSpread[2]}) {
            n += 6;
            x.push(s);
            x.st(0) = x.mul(x.st(0), s);
            x.compare(x.st(0), x.st(1));
            const double square = x.pop();
            if (!(square < x.st(0))) {
                again = true;
                break;
            }
        }
        if (again) {
            n += 3;
            if (++pass < 8)
                continue;
            n += 1;
        }
        n += 16 + 1 + 7;
        x.pop();
        return finish(ColourFitOutput::End::kFitted);
    }
}

namespace {

uint64_t hashOf(const Cpu &cpu, const x86::Win32Process::Module &m, uint32_t original, uint32_t size) {
    // The bytes as built: the relocations' addresses taken back.
    const uint32_t moved = m.base - uint32_t(m.image.imageBase);
    const uint32_t at = original + moved;
    std::vector<uint8_t> bytes(size);
    for (uint32_t i = 0; i < size; ++i)
        bytes[i] = cpu.read8(at + i);
    for (const uint32_t rva : m.image.relocations) {
        const uint32_t where = m.base + rva;
        if (where < at || where - at + 4 > size)
            continue;
        uint32_t v;
        std::memcpy(&v, &bytes[where - at], 4);
        v -= moved;
        std::memcpy(&bytes[where - at], &v, 4);
    }
    uint64_t h = 0xcbf29ce484222325ull;
    for (const uint8_t b : bytes)
        h = (h ^ b) * 0x100000001b3ull;
    return h;
}

// A copy of the routine at `at`, put at `copy`, to run in its place: its
// calls out of it aimed back where they went.
void copyTo(Cpu &cpu, uint32_t at, uint32_t size, uint32_t copy) {
    std::vector<uint8_t> bytes(size);
    for (uint32_t i = 0; i < size; ++i)
        bytes[i] = cpu.read8(at + i);
    for (uint32_t i = 0; i < size; ++i)
        cpu.write8(copy + i, bytes[i]);
    for (uint32_t i = 0; i < size;) {
        const x86::Instruction ins = x86::disassemble(&bytes[i], size - i, at + i);
        if (ins.hasTarget && bytes[i] == 0xe8 && ins.size == 5 && (ins.target < at || ins.target >= at + size))
            cpu.write32(copy + i + 1, ins.target - (copy + i + 5));
        i += uint32_t(ins.size);
    }
}

void jumpTo(Cpu &cpu, uint32_t from, uint32_t to) {
    cpu.write8(from, 0xe9); // JMP rel32
    cpu.write32(from + 1, to - (from + 5));
}

} // namespace

bool TextureBlocks::install(Cpu &cpu, const x86::Win32Process::Module &render, Mode mode, bool exactSlices) {
    _mode = mode;
    _exactSlices = exactSlices;
    if (mode == Mode::kEmulated)
        return true;
    if (hashOf(cpu, render, kAlphaAt, kAlphaSize) != kAlphaHash ||
        hashOf(cpu, render, kColourAt, kColourSize) != kColourHash ||
        hashOf(cpu, render, kChopAt, kChopSize) != kChopHash)
        return false;
    _moved = render.base - uint32_t(render.image.imageBase);
    const uint32_t alpha = kAlphaAt + _moved;
    const uint32_t colour = kColourAt + _moved;
    // The copies past the image's last section, in its last page, which
    // nothing of the module's uses: taken from the program's memory, they
    // would move every block it allocates after.
    uint32_t used = 0;
    for (const auto &section : render.image.sections)
        used = std::max(used, section.virtualAddress + section.virtualSize);
    const uint32_t room = (used + 15) & ~15u;
    const uint32_t alphaRoom = (kAlphaSize + 4 + 15) & ~15u; // the RET's JMP may run 4 past
    if (uint64_t(room) + alphaRoom + kColourSize + 4 > render.size)
        return false;
    _copies = {render.base + room, render.base + room + alphaRoom};
    copyTo(cpu, alpha, kAlphaSize, _copies[0]);
    copyTo(cpu, colour, kColourSize, _copies[1]);
    if (mode == Mode::kCompare) {
        // Each copy's RET (its last byte) to the check, which returns as it would.
        const uint32_t checked =
            cpu.addNative("nightfire host: texture blocks checked", [this](Cpu &c) { return check(c); });
        jumpTo(cpu, _copies[0] + kAlphaSize - 1, checked);
        jumpTo(cpu, _copies[1] + kColourSize - 1, checked);
    }
    // Untimed: the program's code, whose routines they are, is charged
    // for them, without two reads of the clock for each of a load's
    // million calls.
    jumpTo(
        cpu, alpha,
        cpu.addNative("RenderD3D.dll alpha block fit", [this](Cpu &c) { return standIn(c, Routine::kAlpha); }, false));
    jumpTo(cpu, colour,
           cpu.addNative(
               "RenderD3D.dll colour block fit", [this](Cpu &c) { return standIn(c, Routine::kColour); }, false));
    return true;
}

AlphaFitInput TextureBlocks::readAlpha(const Cpu &cpu) const {
    AlphaFitInput in;
    const uint32_t points = cpu.arg(2);
    for (uint32_t i = 0; i < 16; ++i)
        in.alphas[i] = floatAt(cpu, points + 4 * i);
    in.steps = cpu.arg(3);
    const bool six = in.steps == 6;
    const uint32_t fromLow = (six ? 0x44083960 : 0x44083928) + _moved;
    const uint32_t toHigh = (six ? 0x44083948 : 0x44083908) + _moved;
    for (uint32_t k = 0; k < 8; ++k) {
        in.fromLow[k] = floatAt(cpu, fromLow + 4 * k);
        in.toHigh[k] = floatAt(cpu, toHigh + 4 * k);
    }
    in.zero = floatAt(cpu, 0x44094d00 + _moved);
    in.one = floatAt(cpu, 0x44094d04 + _moved);
    in.wrap = floatAt(cpu, 0x44094d14 + _moved);
    in.narrowest = floatAt(cpu, 0x44083904 + _moved);
    in.half = floatAt(cpu, 0x440812c8 + _moved);
    in.settled = floatAt(cpu, 0x44083900 + _moved);
    return in;
}

ColourFitInput TextureBlocks::readColour(const Cpu &cpu) const {
    ColourFitInput in;
    const uint32_t points = cpu.arg(2);
    for (uint32_t i = 0; i < 16; ++i)
        for (uint32_t k = 0; k < 3; ++k)
            in.colours[i][k] = floatAt(cpu, points + 16 * i + 4 * k);
    in.steps = cpu.arg(3);
    const bool three = in.steps == 3;
    const uint32_t fromLow = (three ? 0x440839ac : 0x44083990) + _moved;
    const uint32_t toHigh = (three ? 0x440839a0 : 0x44083980) + _moved;
    for (uint32_t k = 0; k < 4; ++k) {
        in.fromLow[k] = floatAt(cpu, fromLow + 4 * k);
        in.toHigh[k] = floatAt(cpu, toHigh + 4 * k);
    }
    for (uint32_t k = 0; k < 3; ++k)
        in.lowStart[k] = floatAt(cpu, 0x4409b8c8 + _moved + 4 * k);
    in.zero = floatAt(cpu, 0x44094d00 + _moved);
    in.wrap = floatAt(cpu, 0x44094d14 + _moved);
    in.tiny = floatAt(cpu, 0x440812d8 + _moved);
    in.flat = floatAt(cpu, 0x4408397c + _moved);
    in.settled = floatAt(cpu, 0x44083978 + _moved);
    in.half = floatAt(cpu, 0x440812c8 + _moved);
    in.eighth = floatAt(cpu, 0x44081994 + _moved);
    in.minusOne = floatAt(cpu, 0x44081998 + _moved);
    return in;
}

uint32_t TextureBlocks::standIn(Cpu &cpu, Routine routine) {
    const uint32_t esp = cpu.reg[Cpu::ESP];
    Predicted p;
    p.fpu = cpu.fpu;
    bool fits;
    if (routine == Routine::kAlpha) {
        const AlphaFitInput in = readAlpha(cpu);
        AlphaFitOutput out;
        fits = fitAlpha(in, p.fpu, out);
        const uint32_t lastPoint = cpu.arg(2) + 60;
        p.routine = "alpha";
        p.results[0] = bitsOf(out.low);
        p.results[1] = bitsOf(out.high);
        p.words = 2;
        p.eax = cpu.arg(1);
        p.ecx = out.lastPointFitted ? (in.steps == 6 ? 0x44083948 : 0x44083908) + _moved : lastPoint;
        p.edx = 16;
        // The word the chop's saved over is ECX's as it's called: the last alpha's address.
        p.saved = (lastPoint & 0xffff0000u) | cpu.fpu.control;
        p.instructions = out.instructions;
    } else {
        const ColourFitInput in = readColour(cpu);
        ColourFitOutput out;
        fits = fitColour(in, p.fpu, out);
        const uint32_t fromLow = (in.steps == 3 ? 0x440839ac : 0x44083990) + _moved;
        const uint32_t toHigh = (in.steps == 3 ? 0x440839a0 : 0x44083980) + _moved;
        p.routine = "colour";
        for (int k = 0; k < 3; ++k) {
            p.results[size_t(k)] = bitsOf(out.low[size_t(k)]);
            p.results[size_t(3 + k)] = bitsOf(out.high[size_t(k)]);
        }
        p.words = 6;
        p.eax = cpu.arg(1);
        p.ecx = bitsOf(out.high[2]);
        using End = ColourFitOutput::End;
        switch (out.end) {
        case End::kFlat:
            p.edx = 0;
            break;
        case End::kLine:
            p.edx = 4;
            break;
        case End::kNarrowed:
            p.edx = toHigh - fromLow;
            break;
        case End::kFitted:
            p.edx = fromLow + 4 * out.lastStep;
            break;
        }
        // Its frame's pointer, 0x6c below the stack's at the call, less the 0x28 ECX is.
        if (out.end == End::kNarrowed || out.end == End::kFitted)
            p.saved = ((esp - 0x28) & 0xffff0000u) | cpu.fpu.control;
        p.instructions = out.instructions;
    }
    const uint32_t at = (routine == Routine::kAlpha ? kAlphaAt : kColourAt) + _moved;
    if (fits && _mode == Mode::kCompare) {
        p.executedBefore = cpu.executed();
        p.countable = !cpu.dueWithin(p.instructions - 1);
        _predicted[esp] = p;
        return runCopy(cpu, routine);
    }
    // On the instruction clock, the slices where they'd come: they let
    // other threads run, which see the clock.
    if (!fits || (_exactSlices && cpu.dueWithin(p.instructions - 1)))
        return runCopy(cpu, routine);
    // The JMP to here was the routine's first instruction.
    cpu.countInstead(at, p.instructions - 1);
    ++_counts.native;
    cpu.fpu = p.fpu;
    for (uint32_t i = 0; i < p.words; ++i)
        cpu.write32((i < p.words / 2 ? cpu.arg(0) : cpu.arg(1)) + 4 * (i % (p.words / 2)), p.results[i]);
    if (p.saved) {
        cpu.write32(kSavedControl + _moved, *p.saved);
        cpu.write32(esp + 16, *p.saved); // the last argument's place: the copy FLDCW restores from
    }
    cpu.reg[Cpu::EAX] = p.eax;
    cpu.reg[Cpu::ECX] = p.ecx;
    cpu.reg[Cpu::EDX] = p.edx;
    return 0;
}

uint32_t TextureBlocks::runCopy(Cpu &cpu, Routine routine) {
    // On from the copy's second instruction, its first (PUSH EBP) done
    // here in place of the JMP that was counted: returning pops the copy's
    // address into EIP.
    ++_counts.emulated;
    const uint32_t copy = _copies[routine == Routine::kAlpha ? 0 : 1];
    uint32_t &esp = cpu.reg[Cpu::ESP];
    cpu.write32(esp - 4, cpu.reg[Cpu::EBP]);
    cpu.write32(esp - 8, copy + 1);
    esp -= 8;
    return 0;
}

uint32_t TextureBlocks::check(Cpu &cpu) {
    const auto found = _predicted.find(cpu.reg[Cpu::ESP]);
    if (found == _predicted.end())
        return 0;
    const Predicted p = found->second;
    _predicted.erase(found);
    ++_counts.compared;
    const uint32_t esp = cpu.reg[Cpu::ESP];
    const auto hex = [](uint64_t v) {
        char s[24];
        std::snprintf(s, sizeof s, "0x%llx", static_cast<unsigned long long>(v));
        return std::string(s);
    };
    const auto same = [&](const char *what, uint64_t emulated, uint64_t native) {
        if (emulated != native)
            differs(p, what, hex(emulated) + " emulated, " + hex(native) + " native");
        return emulated == native;
    };
    bool ok = true;
    for (uint32_t i = 0; i < p.words; ++i) {
        const uint32_t out = (i < p.words / 2 ? cpu.read32(esp + 4) : cpu.read32(esp + 8)) + 4 * (i % (p.words / 2));
        ok = same("results", cpu.read32(out), p.results[i]) && ok;
    }
    ok = same("EAX", cpu.reg[Cpu::EAX], p.eax) && ok;
    ok = same("ECX", cpu.reg[Cpu::ECX], p.ecx) && ok;
    ok = same("EDX", cpu.reg[Cpu::EDX], p.edx) && ok;
    // Less the JMP to the stand-in and the one to here, which the RET was.
    if (p.countable)
        ok = same("instructions", cpu.executed() - p.executedBefore, p.instructions - 1) && ok;
    else
        ++_counts.uncounted;
    if (p.saved) {
        ok = same("saved control word", cpu.read32(kSavedControl + _moved), *p.saved) && ok;
        ok = same("last argument", cpu.read32(esp + 16), *p.saved) && ok;
    }
    const Cpu::Fpu &f = cpu.fpu;
    ok = same("x87 stack top", f.top, p.fpu.top) && ok;
    ok = same("x87 tags", f.tags, p.fpu.tags) && ok;
    ok = same("x87 status", f.status, p.fpu.status) && ok;
    ok = same("x87 control", f.control, p.fpu.control) && ok;
    // Only the registers in use: the emulator's native code leaves an
    // empty one's mark as it was where its interpreter clears it, which
    // the native fits follow. What it marks is its integer, kept in case
    // the double in the register is still it (Cpu::Fpu::exact).
    ok = same("x87 exact integers", f.exactValid & ~f.tags, p.fpu.exactValid & ~p.fpu.tags) && ok;
    for (size_t i = 0; i < 8; ++i) {
        uint64_t a;
        uint64_t b;
        std::memcpy(&a, &f.regs[i], 8);
        std::memcpy(&b, &p.fpu.regs[i], 8);
        ok = same("x87 registers", a, b) && ok;
    }
    if (!ok)
        ++_counts.differed;
    return 0;
}

void TextureBlocks::differs(const Predicted &p, const char *what, const std::string &values) {
    const std::string said = std::string("the ") + p.routine + " fit's " + what;
    ++_counts.differences[said];
    if (_counts.difference.empty())
        _counts.difference = said + ", " + values;
}

} // namespace reluva::nightfire
