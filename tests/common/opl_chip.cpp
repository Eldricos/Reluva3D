// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The OPL chip (audio/opl_chip.h) as a DOS program drives it: its
// detection, timers, banks and sound, in a clock of the test's own.

#include "audio/opl_chip.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace {

using reluva::audio::OPLChip;

constexpr uint64_t kSample = OPLChip::kCyclesPerSample;
constexpr int kRate = 44100;

uint64_t microseconds(uint64_t us) {
    return us * OPLChip::kClockRate / 1000000;
}

void setRegister(OPLChip &chip, int reg, uint8_t value) {
    const int port = reg >= 0x100 ? 2 : 0;
    chip.write(port, uint8_t(reg));
    chip.write(port + 1, value);
}

uint8_t timerStatus(const OPLChip &chip) {
    return chip.read(0) & 0xe0;
}

// A sine on channel `channel` of its bank (`bank` 0x100 for the second),
// loud and let go of quickly, keyed on.
void keyNote(OPLChip &chip, int bank = 0, int channel = 0, uint8_t wave = 0) {
    const int modulator = bank + channel / 3 * 8 + channel % 3;
    const int carrier = modulator + 3;
    for (const int slot : {modulator, carrier}) {
        setRegister(chip, 0x20 + slot, 0x21); // held while keyed on
        setRegister(chip, 0x60 + slot, 0xf0);
        setRegister(chip, 0x80 + slot, 0x0f);
        setRegister(chip, 0xe0 + slot, wave);
    }
    setRegister(chip, 0x40 + modulator, 0x3f);
    setRegister(chip, 0x40 + carrier, 0x00);
    setRegister(chip, 0xc0 + bank + channel, 0x30); // both sides, on an OPL3
    setRegister(chip, 0xa0 + bank + channel, 0x41);
    setRegister(chip, 0xb0 + bank + channel, 0x32); // key on, block 4
}

void keyOff(OPLChip &chip, int bank = 0, int channel = 0) {
    setRegister(chip, 0xb0 + bank + channel, 0x12);
}

// `frames` at kRate, the chip's time moved on by as much first.
std::vector<int16_t> play(OPLChip &chip, size_t frames) {
    chip.advance(frames * OPLChip::kClockRate / kRate);
    std::vector<int16_t> out(2 * frames);
    chip.render(out.data(), frames, kRate);
    return out;
}

double energy(const std::vector<int16_t> &samples) {
    double sum = 0;
    for (const int16_t s : samples)
        sum += double(s) * s;
    return sum / double(samples.size());
}

// The AdLib's own test, as published write-ups give it: the card is there
// if the status reads 0 with the timers reset and C0h once timer 1 has
// overflowed, each ANDed with E0h.
void testDetection() {
    for (const OPLChip::Kind kind : {OPLChip::kOPL2, OPLChip::kOPL3}) {
        OPLChip chip(kind);
        setRegister(chip, 0x04, 0x60);
        setRegister(chip, 0x04, 0x80);
        CHECK(timerStatus(chip) == 0);
        CHECK(!chip.irq());
        setRegister(chip, 0x02, 0xff);
        setRegister(chip, 0x04, 0x21);
        chip.advance(microseconds(100));
        CHECK(timerStatus(chip) == 0xc0);
        CHECK(chip.irq());
        setRegister(chip, 0x04, 0x60);
        setRegister(chip, 0x04, 0x80);
        CHECK(timerStatus(chip) == 0);
        CHECK(!chip.irq());
    }
}

// An OPL3 is told from an OPL2 by the status's bits 1 and 2.
void testOPL3Detection() {
    CHECK((OPLChip(OPLChip::kOPL2).read(0) & 0x06) != 0);
    CHECK((OPLChip(OPLChip::kOPL3).read(0) & 0x06) == 0);
}

void testTimer1() {
    OPLChip chip(OPLChip::kOPL2);
    // 16 counts of 4 samples each.
    setRegister(chip, 0x02, 0xf0);
    setRegister(chip, 0x04, 0x01);
    chip.advance(63 * kSample);
    CHECK(timerStatus(chip) == 0);
    chip.advance(kSample);
    CHECK(timerStatus(chip) == 0xc0);
    // It counts again from its preset.
    setRegister(chip, 0x04, 0x80);
    chip.advance(63 * kSample);
    CHECK(timerStatus(chip) == 0);
    chip.advance(kSample);
    CHECK(timerStatus(chip) == 0xc0);
}

void testTimer2() {
    OPLChip chip(OPLChip::kOPL3);
    setRegister(chip, 0x03, 0xfe); // two counts of 16 samples
    setRegister(chip, 0x04, 0x02);
    chip.advance(31 * kSample);
    CHECK(timerStatus(chip) == 0);
    chip.advance(kSample);
    CHECK(timerStatus(chip) == 0xa0);
    // About 320 µs a count.
    setRegister(chip, 0x04, 0x80);
    chip.advance(microseconds(2 * 320 - 10));
    CHECK(timerStatus(chip) == 0);
    chip.advance(microseconds(20));
    CHECK(timerStatus(chip) == 0xa0);
}

void testBothTimers() {
    OPLChip chip(OPLChip::kOPL2);
    setRegister(chip, 0x02, 0xff);
    setRegister(chip, 0x03, 0xff);
    setRegister(chip, 0x04, 0x03);
    chip.advance(16 * kSample);
    CHECK(timerStatus(chip) == 0xe0);
}

void testMasks() {
    OPLChip chip(OPLChip::kOPL2);
    setRegister(chip, 0x02, 0xff);
    setRegister(chip, 0x03, 0xff);
    setRegister(chip, 0x04, 0x40 | 0x03); // timer 1 masked
    chip.advance(4 * kSample);
    CHECK(timerStatus(chip) == 0);
    CHECK(!chip.irq());
    chip.advance(12 * kSample);
    CHECK(timerStatus(chip) == 0xa0);
    setRegister(chip, 0x04, 0x80);
    setRegister(chip, 0x04, 0x60 | 0x03); // both
    chip.advance(64 * kSample);
    CHECK(timerStatus(chip) == 0);
    CHECK(!chip.irq());
}

// The IRQ reset clears the flags and leaves everything else as it was.
void testIRQReset() {
    OPLChip chip(OPLChip::kOPL2);
    setRegister(chip, 0x02, 0xff);
    setRegister(chip, 0x04, 0x20 | 0x01);
    chip.advance(4 * kSample);
    CHECK(timerStatus(chip) == 0xc0);
    setRegister(chip, 0x04, 0x80 | 0x40); // the mask with it is ignored
    CHECK(timerStatus(chip) == 0);
    chip.advance(4 * kSample);
    CHECK(timerStatus(chip) == 0xc0);
}

void testStop() {
    OPLChip chip(OPLChip::kOPL2);
    setRegister(chip, 0x02, 0xfe);
    setRegister(chip, 0x04, 0x01);
    chip.advance(4 * kSample);
    setRegister(chip, 0x04, 0x00);
    chip.advance(64 * kSample);
    CHECK(timerStatus(chip) == 0);
}

void testReads() {
    OPLChip chip(OPLChip::kOPL3);
    for (int port = 1; port < 4; ++port)
        CHECK(chip.read(port) == 0xff);
}

void testNote() {
    for (const OPLChip::Kind kind : {OPLChip::kOPL2, OPLChip::kOPL3}) {
        OPLChip chip(kind);
        CHECK(energy(play(chip, kRate / 10)) == 0);
        keyNote(chip);
        const double held = energy(play(chip, kRate / 10));
        CHECK(held > 1e6);
        keyOff(chip);
        play(chip, kRate / 10);
        CHECK(energy(play(chip, kRate / 10)) < held / 1000);
    }
}

// The second bank's ports aren't on an OPL2, and an OPL3 takes them only
// once NEW is set.
void testSecondBank() {
    OPLChip opl2(OPLChip::kOPL2);
    keyNote(opl2, 0x100);
    CHECK(energy(play(opl2, kRate / 10)) == 0);
    OPLChip opl3(OPLChip::kOPL3);
    keyNote(opl3, 0x100);
    CHECK(energy(play(opl3, kRate / 10)) == 0);
    setRegister(opl3, 0x105, 0x01);
    keyNote(opl3, 0x100);
    CHECK(energy(play(opl3, kRate / 10)) > 1e6);
}

// The data port writes to the last index, whichever bank's port it's written at.
void testDataPorts() {
    OPLChip chip(OPLChip::kOPL3);
    chip.write(0, 0x02);
    chip.write(3, 0xff);
    setRegister(chip, 0x04, 0x01);
    chip.advance(4 * kSample);
    CHECK(timerStatus(chip) == 0xc0);
}

// An OPL2's operators play sines until register 01h's WSE is set.
void testWaveSelect() {
    const auto sound = [](OPLChip::Kind kind, uint8_t test, uint8_t wave) {
        OPLChip chip(kind);
        setRegister(chip, 0x01, test);
        keyNote(chip, 0, 0, wave);
        return play(chip, kRate / 20);
    };
    const std::vector<int16_t> sine = sound(OPLChip::kOPL2, 0x00, 0);
    CHECK(sound(OPLChip::kOPL2, 0x00, 1) == sine);
    CHECK(sound(OPLChip::kOPL2, 0x20, 1) != sine);
    CHECK(sound(OPLChip::kOPL3, 0x00, 1) != sine);
    // Turned on after the waves are written, it takes the waves held.
    OPLChip chip(OPLChip::kOPL2);
    keyNote(chip, 0, 0, 1);
    setRegister(chip, 0x01, 0x20);
    CHECK(play(chip, kRate / 20) != sine);
}

// The same writes make the same samples, however the time is cut up.
void testDeterministic() {
    OPLChip a(OPLChip::kOPL3);
    OPLChip b(OPLChip::kOPL3);
    keyNote(a);
    keyNote(b);
    const size_t frames = kRate / 10; // less than the chip keeps
    a.advance(frames * OPLChip::kClockRate / kRate);
    for (size_t i = 0; i < frames; i += 100)
        b.advance(100 * OPLChip::kClockRate / kRate);
    std::vector<int16_t> outA(2 * frames);
    std::vector<int16_t> outB(2 * frames);
    a.render(outA.data(), frames, kRate);
    for (size_t i = 0; i < frames; i += 441)
        b.render(outB.data() + 2 * i, 441, kRate);
    CHECK(outA == outB);
    CHECK(energy(outA) > 1e6);
}

// Rendered before its time has come, the sound isn't made again when it does.
void testRunningAhead() {
    OPLChip chip(OPLChip::kOPL2);
    keyNote(chip);
    std::vector<int16_t> out(2 * 4410);
    chip.render(out.data(), 4410, kRate);
    CHECK(energy(out) > 1e6);
    const size_t made = chip.queued();
    chip.advance(4410 * OPLChip::kClockRate / kRate);
    CHECK(chip.queued() <= made + 2);
}

void testReset() {
    OPLChip chip(OPLChip::kOPL3);
    setRegister(chip, 0x105, 0x01);
    keyNote(chip);
    setRegister(chip, 0x02, 0xff);
    setRegister(chip, 0x04, 0x01);
    play(chip, kRate / 10);
    CHECK(timerStatus(chip) == 0xc0);
    chip.reset();
    CHECK(chip.read(0) == 0);
    CHECK(chip.cycles() == 0 && chip.queued() == 0);
    CHECK(energy(play(chip, kRate / 10)) == 0);
    // The timers were stopped too.
    CHECK(timerStatus(chip) == 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.opl_chip", {
                                       {"AdLib detection", [](const std::filesystem::path &) { testDetection(); }},
                                       {"OPL3 detection", [](const std::filesystem::path &) { testOPL3Detection(); }},
                                       {"timer 1", [](const std::filesystem::path &) { testTimer1(); }},
                                       {"timer 2", [](const std::filesystem::path &) { testTimer2(); }},
                                       {"both timers", [](const std::filesystem::path &) { testBothTimers(); }},
                                       {"masks", [](const std::filesystem::path &) { testMasks(); }},
                                       {"IRQ reset", [](const std::filesystem::path &) { testIRQReset(); }},
                                       {"stop", [](const std::filesystem::path &) { testStop(); }},
                                       {"reads", [](const std::filesystem::path &) { testReads(); }},
                                       {"a note", [](const std::filesystem::path &) { testNote(); }},
                                       {"second bank", [](const std::filesystem::path &) { testSecondBank(); }},
                                       {"data ports", [](const std::filesystem::path &) { testDataPorts(); }},
                                       {"wave select", [](const std::filesystem::path &) { testWaveSelect(); }},
                                       {"deterministic", [](const std::filesystem::path &) { testDeterministic(); }},
                                       {"running ahead", [](const std::filesystem::path &) { testRunningAhead(); }},
                                       {"reset", [](const std::filesystem::path &) { testReset(); }},
                                   });
