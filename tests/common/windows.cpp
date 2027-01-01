// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Windows a program sees in the x86 emulator: threads, the C and C++
// runtimes, files, windows and the registry, DirectDraw and Direct3D 7,
// DirectInput, Aureal A3D (and the mixer's SoundStream it plays through).
//
//   reluva-tests common.unit.windows

#include "backends/graphics/sdl3/sdl_compute.h"
#include "audio/midi.h"
#include "audio/mixer.h"
#include "audio/wav.h"
#include "common/bytes.h"
#include "common/fs.h"
#include "common/maths.h"
#include "common/net.h"
#include "common/random.h"
#include "common/stream.h"
#include "common/types.h"
#include "emulation/x86/a3d.h"
#include "emulation/x86/cdaudio.h"
#include "emulation/x86/mci.h"
#include "emulation/x86/midi_out.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/directx/sound3d.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/d3drm.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/directx/internal.h"
#include "emulation/x86/msvcp60.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/wave_out.h"
#include "emulation/x86/win32.h"
#include "tests/common/com_program.h"
#include "tests/common/data/tone440_flac.h"
#include "tests/common/data/tone440_ogg.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace reluva;

static void testMixerStream() {
    using namespace reluva::audio;
    std::vector<int16_t> out(40);
    Mixer m(22050);
    auto stream = std::make_shared<SoundStream>(22050, 1);
    const SoundHandle a = m.playStream(stream, SoundType::kEffects, kMaxVolume, 0, 0);
    CHECK(a != kNoSound && m.isPlaying(a));
    m.mix(out.data(), 4);
    CHECK(out[0] == 0 && m.isPlaying(a)); // nothing yet: it waits
    const std::vector<int16_t> ten(10, 500);
    stream->push(ten.data(), ten.size());
    m.mix(out.data(), 12);
    // All but the last frame, which waits to be blended with what comes next.
    CHECK(out[0] == 500 && out[17] == 500 && out[18] == 0 && m.isPlaying(a));
    stream->push(ten.data(), ten.size());
    stream->end();
    m.mix(out.data(), 20);
    CHECK(out[0] == 500 && out[21] == 500 && out[22] == 0 && !m.isPlaying(a));
    CHECK(m.playStream(nullptr, SoundType::kEffects) == kNoSound);
}

static void testWaveOut() {
    x86::Cpu cpu(8u << 20);
    x86::Win32Process process(cpu);
    process.useHostThreads();
    audio::Mixer mixer(22050);
    x86::WaveOut wave(process, &mixer);
    const uint32_t format = process.memory().alloc(18);
    cpu.write16(format, 1);
    cpu.write16(format + 2, 1);
    cpu.write32(format + 4, 22050);
    cpu.write32(format + 8, 22050);
    cpu.write16(format + 12, 1);
    cpu.write16(format + 14, 8);
    const uint32_t output = process.memory().alloc(4);
    const uint32_t header = process.memory().alloc(32);
    const uint32_t pcm = process.memory().alloc(4);
    cpu.write32(header, pcm);
    cpu.write32(header + 4, 4);
    cpu.write32(pcm, 0xc0c0c0c0);

    uint32_t mainThread = 0;
    std::vector<uint32_t> messages;
    process.provideStdcall("TEST.dll", "WaveCallback", 5, [&](x86::Cpu &c) {
        CHECK(process.currentThread()->id != mainThread);
        CHECK(c.arg(0) == cpu.read32(output) && c.arg(2) == 123);
        if (c.arg(1) == 0x3bd) {
            CHECK(c.arg(3) == header);
            CHECK(cpu.read32(header + 16) == 3); // WHDR_DONE | WHDR_PREPARED
        }
        messages.push_back(c.arg(1));
        return 0u;
    });
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(process.provided("WINMM.dll", name), args, result));
        return result;
    };
    process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &) {
        mainThread = process.currentThread()->id;
        const uint32_t callback = process.provided("TEST.dll", "WaveCallback");
        CHECK(call("waveOutOpen", {output, 0xffffffff, format, callback, 123, 0x30000}) == 0);
        const uint32_t device = cpu.read32(output);
        CHECK(call("waveOutPrepareHeader", {device, header, 32}) == 0);
        CHECK(call("waveOutWrite", {device, header, 32}) == 0);
        CHECK(call("waveOutClose", {device}) == 33);
        CHECK(cpu.read32(header + 16) == 18); // WHDR_PREPARED | WHDR_INQUEUE
        int16_t samples[12]{};
        mixer.mix(samples, 6);
        CHECK(samples[0] == 16384 && samples[7] == 16384 && samples[8] == 0);
        CHECK(process.wait([&] { return messages.size() >= 2; }, 500));
        CHECK(call("waveOutWrite", {device, header, 32}) == 0);
        CHECK(call("waveOutReset", {device}) == 0);
        mixer.mix(samples, 6);
        CHECK(samples[0] == 0);
        CHECK(process.wait([&] { return messages.size() >= 3; }, 500));
        CHECK(call("waveOutUnprepareHeader", {device, header, 32}) == 0);
        CHECK(call("waveOutClose", {device}) == 0);
        CHECK(process.wait([&] { return messages.size() >= 4; }, 500));
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    CHECK(!process.run(exe, exitCode));
    CHECK((messages == std::vector<uint32_t>{0x3bb, 0x3bd, 0x3bd, 0x3bc}));
}

// The rest of waveOut: paused, looped, asked where it is, turned down by number.
static void testWaveOutAll() {
    x86::Cpu cpu(8u << 20);
    x86::Win32Process process(cpu);
    process.useHostThreads();
    audio::Mixer mixer(8000);
    x86::WaveOut wave(process, &mixer);
    const uint32_t format = process.memory().alloc(18);
    cpu.write16(format, 1);
    cpu.write16(format + 2, 1);
    cpu.write32(format + 4, 8000);
    cpu.write16(format + 12, 1);
    cpu.write16(format + 14, 8);
    const uint32_t out = process.memory().alloc(16);
    // Two buffers of 4 samples, played three times over as one loop.
    const uint32_t headers = process.memory().alloc(64);
    const uint32_t pcm = process.memory().alloc(8);
    cpu.write32(pcm, 0xc0c0c0c0);
    cpu.write32(pcm + 4, 0xa0a0a0a0);
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(process.provided("WINMM.dll", name), args, result));
        return result;
    };
    process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &) {
        CHECK(call("waveOutOpen", {out, 0xffffffff, format, 0, 0, 0}) == 0);
        const uint32_t device = cpu.read32(out);
        const auto write = [&](uint32_t which, uint32_t flags, uint32_t loops) {
            const uint32_t header = headers + which * 32;
            cpu.write32(header, pcm + which * 4);
            cpu.write32(header + 4, 4);
            cpu.write32(header + 16, 2 | flags);
            cpu.write32(header + 20, loops);
            return call("waveOutWrite", {device, header, 32});
        };
        const auto position = [&](uint32_t kind) {
            cpu.write32(out, kind);
            CHECK(call("waveOutGetPosition", {device, out, 12}) == 0 && cpu.read32(out) == kind);
            return cpu.read32(out + 4);
        };
        CHECK(call("waveOutPause", {device}) == 0 && write(0, 4, 3) == 0 && write(1, 8, 0) == 0);
        std::vector<int16_t> samples(80);
        mixer.mix(samples.data(), 10);
        CHECK(samples[0] == 0 && position(2) == 0 && call("waveOutRestart", {device}) == 0);
        mixer.mix(samples.data(), 40);
        CHECK(samples[0] == 0x4000 && samples[2 * 6] == 0x2000 && samples[2 * 8] == 0x4000 &&
              samples[2 * 22] == 0x2000 && samples[2 * 25] == 0);
        CHECK(position(4) == 24 && position(1) == 3);
        CHECK(process.wait([&] { return cpu.read32(headers + 16) == 7 && cpu.read32(headers + 48) == 11; }, 500));
        // Told to leave the loop, it ends with the turn it's on; a loop not closed yet is handed back.
        CHECK(write(0, 4 | 8, 1000000) == 0 && call("waveOutBreakLoop", {device}) == 0);
        mixer.mix(samples.data(), 10);
        CHECK(samples[0] == 0x4000 && samples[2 * 5] == 0);
        CHECK(process.wait([&] { return (cpu.read32(headers + 16) & 1) != 0; }, 500));
        CHECK(write(0, 4, 2) == 0 && call("waveOutClose", {device}) == 33 && call("waveOutReset", {device}) == 0 &&
              (cpu.read32(headers + 16) & 17) == 1);
        // Half as loud, by the device's number.
        CHECK(call("waveOutSetVolume", {0, 0x7fff7fff}) == 0 && call("waveOutGetVolume", {device, out}) == 0 &&
              cpu.read32(out) == 0x7fff7fff);
        CHECK(write(0, 0, 0) == 0);
        mixer.mix(samples.data(), 10);
        CHECK(samples[0] > 0x1f00 && samples[0] < 0x2100);
        CHECK(call("waveOutReset", {device}) == 0 && call("waveOutClose", {device}) == 0 &&
              call("waveOutPause", {device}) == 5);
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    CHECK(!process.run(exe, exitCode));
}

// MIDI out: messages, and a stream played in time.
static void testMidiOut() {
    x86::Cpu cpu(8u << 20);
    x86::Win32Process process(cpu);
    process.useHostThreads();
    audio::Mixer mixer(1000);
    x86::MidiOut midi(process, mixer, audio::generalMidi());
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(process.provided("WINMM.dll", name), args, result));
        return result;
    };
    const uint32_t out = process.memory().alloc(64);
    const uint32_t header = process.memory().alloc(64);
    const uint32_t data = process.memory().alloc(128);
    std::vector<uint32_t> told;
    process.provideStdcall("TEST.dll", "MidiCallback", 5, [&](x86::Cpu &c) {
        told.push_back(c.arg(1));
        if (c.arg(1) == 0x3ca)
            told.push_back(cpu.read32(header + 28));
        return 0u;
    });
    process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &) {
        CHECK(call("midiOutGetNumDevs", {}) == 1 && call("midiOutGetDevCapsA", {0xffffffff, out, 52}) == 0 &&
              cpu.read16(out + 40) == 5);
        CHECK(call("midiOutOpen", {out, 1, 0, 0, 0}) == 2 && call("midiOutOpen", {out, 0xffffffff, 0, 0, 0}) == 0);
        const uint32_t device = cpu.read32(out);
        CHECK(call("midiOutShortMsg", {device, 0x403c90}) == 0);
        CHECK(call("midiOutReset", {device}) == 0);
        CHECK(call("midiStreamRestart", {device}) == 5 && call("midiOutClose", {device}) == 0 &&
              call("midiOutShortMsg", {device, 0x403c90}) == 5);

        // A stream of 100 ticks a quarter note: a note, a faster tempo, the
        // note let go 100 ticks on with a callback.
        cpu.write32(data, 0);
        CHECK(call("midiStreamOpen", {out, data, 1, process.provided("TEST.dll", "MidiCallback"), 7, 0x30000}) == 0);
        const uint32_t stream = cpu.read32(out);
        cpu.write32(out, 8);
        cpu.write32(out + 4, 100);
        CHECK(call("midiStreamProperty", {stream, out, 0x80000001}) == 0 &&
              call("midiStreamProperty", {stream, out, 0x40000002}) == 0 && cpu.read32(out + 4) == 500000);
        const uint32_t events[] = {20,         0, 0x00403c90, 0,          0, 0x01000000 | 250000, 100, 0,
                                   0x40003c80, 0, 0,          0x80000002, 0};
        for (uint32_t i = 0; i < std::size(events); ++i)
            cpu.write32(data + i * 4, events[i]);
        cpu.write32(header, data);
        cpu.write32(header + 4, 128);
        cpu.write32(header + 8, 52);
        CHECK(call("midiStreamOut", {stream, header, 64}) == 64); // not prepared
        CHECK(call("midiOutPrepareHeader", {stream, header, 64}) == 0 &&
              call("midiStreamOut", {stream, header, 64}) == 0 && call("midiStreamOut", {stream, header, 64}) == 65);
        CHECK(told.size() <= 1); // it starts paused, so nothing but its opening is told
        CHECK(call("midiStreamRestart", {stream}) == 0);
        CHECK(process.wait([&] { return told.size() >= 4; }, 5000));
        CHECK((told == std::vector<uint32_t>{0x3c7, 0x3ca, 24, 0x3c9}) && cpu.read32(header + 16) == 11);
        // A buffer cut off is refused; one not played is handed back by a stop.
        cpu.write32(header + 8, 50);
        cpu.write32(data + 44, 0x80000010);
        CHECK(call("midiStreamOut", {stream, header, 64}) == 11);
        cpu.write32(header + 8, 12);
        CHECK(call("midiStreamOut", {stream, header, 64}) == 0 && call("midiStreamStop", {stream}) == 0);
        CHECK(process.wait([&] { return told.size() >= 5; }, 500) && call("midiStreamClose", {stream}) == 0);
        CHECK(process.wait([&] { return told.size() >= 6; }, 500) && told.back() == 0x3c8);
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    CHECK(!process.run(exe, exitCode));
}

static void testMessageWaitPumpsIdle() {
    x86::Cpu cpu(8u << 20);
    x86::Win32Process process(cpu);
    process.useHostThreads();
    uint32_t elapsed = 0;
    int polls = 0;
    process.milliseconds = [&] { return elapsed; };
    process.idleTick = [&] {
        if (++elapsed > 50)
            process.requestExit();
    };
    process.idle = [&] {
        if (++polls == 2)
            process.postMessage(0, 0x400, 17, 0); // WM_USER
    };
    const uint32_t msg = process.memory().alloc(28);
    process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &) {
        uint32_t result = 0;
        const uint32_t getMessage = process.provided("USER32.dll", "GetMessageA");
        CHECK(!cpu.call(getMessage, {msg, 0, 0, 0}, result) && result == 1 && cpu.read32(msg + 8) == 17);
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    CHECK(!process.run(exe, exitCode) && polls == 2);
}

// A message sent to another thread's window runs on that thread, at its
// PeekMessageA, the sender waiting for the answer.
static void testSendAcrossThreads() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    process.useHostThreads();
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(process.provided("USER32.dll", name), args, result));
        return result;
    };
    uint32_t ranOn = 0;
    const uint32_t proc = cpu.addNative("test!SentProc", [&](x86::Cpu &c) {
        if (c.arg(1) == 0x8007) {
            ranOn = process.currentThread()->id;
            c.reg[x86::Cpu::EAX] = 42;
        } else {
            c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0; // WM_NCCREATE
        }
        return 16u;
    });
    const uint32_t name = process.memory().alloc(8);
    cpu.writeString(name, "Stage", 8);
    const uint32_t wc = process.memory().alloc(40);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, name);
    const uint32_t msg = process.memory().alloc(28);
    uint32_t stage = 0;
    uint32_t stageThread = 0;
    bool woke = false;
    bool stop = false;
    process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &) {
        call("RegisterClassA", {wc});
        process.createThread(
            [&] {
                stageThread = process.currentThread()->id;
                stage = call("CreateWindowExA", {0, name, 0, 0, 0, 0, 32, 24, 0, 0, 0, 0});
                // QS_SENDMESSAGE: woken by the send, which PeekMessageA takes.
                woke = call("MsgWaitForMultipleObjects", {0, 0, 0, 0xffffffffu, 0x40}) == 0;
                // Host code, not the program's: it must give up its turn itself.
                while (!stop) {
                    call("PeekMessageA", {msg, 0, 0, 0, 0});
                    process.yield();
                }
                return 0u;
            },
            false, "stage");
        CHECK(process.wait([&] { return stage != 0; }, 1000));
        CHECK(call("SendMessageA", {stage, 0x8007, 0, 0}) == 42);
        stop = true;
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    CHECK(!process.run(exe, exitCode));
    CHECK(woke && ranOn == stageThread && stageThread != 0 && stageThread != 0x104);
}

static void testThreads() {
    x86::Cpu cpu(64u << 20);
    x86::Win32Process process(cpu);
    uint32_t now = 1000;
    process.milliseconds = [&] { return now; };
    const uint32_t slot = process.memory().alloc(4);
    const uint32_t counter = process.memory().alloc(4);
    cpu.write32(slot, process.provided("KERNEL32.dll", "Sleep"));
    auto code = [&](std::vector<uint8_t> bytes) {
        const uint32_t at = process.memory().alloc(uint32_t(bytes.size()));
        std::copy(bytes.begin(), bytes.end(), cpu.memory().begin() + at);
        return at;
    };
    auto le = [](uint32_t v) {
        return std::vector<uint8_t>{uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
    };
    std::vector<uint8_t> counting = {0xff, 0x05}; // inc dword [counter]
    for (uint8_t b : le(counter))
        counting.push_back(b);
    counting.insert(counting.end(), {0x6a, 50, 0xff, 0x15}); // push 50; call [Sleep]
    for (uint8_t b : le(slot))
        counting.push_back(b);
    counting.insert(counting.end(), {0xeb, 0xf0});         // jmp back to the start
    std::vector<uint8_t> sleeping = {0x6a, 0, 0xff, 0x15}; // the main thread: Sleep(0); return
    for (uint8_t b : le(slot))
        sleeping.push_back(b);
    sleeping.push_back(0xc3);
    const uint32_t thread = code(counting);
    const uint32_t main = code(sleeping);
    const uint32_t returning = code({0xc3});
    process.startThread(thread, 7);
    process.startThread(returning, 0);
    CHECK(process.threadsStarted() == 2 && process.threadsRunning() == 2);
    uint32_t r = 0;
    CHECK(!cpu.call(main, {}, r) && cpu.read32(counter) == 1 && process.threadsRunning() == 1);
    CHECK(!cpu.call(main, {}, r) && cpu.read32(counter) == 1); // not due yet
    now += 50;
    CHECK(!cpu.call(main, {}, r) && cpu.read32(counter) == 2);
    now += 120;
    CHECK(!cpu.call(main, {}, r) && cpu.read32(counter) == 3 && !process.inThread());
}

// MSVCRT's stand-ins and KERNEL32's files, called as the program would.
static void testMsvcrtAndFiles(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "Game");
    {
        std::ofstream(tmp / "Game" / "Data.txt", std::ios::binary) << "hello world";
        std::ofstream(tmp / "Game" / "Other.bin", std::ios::binary) << "x";
        std::ofstream(tmp / "Game" / "Lines.dat", std::ios::binary) << "ab\r\ncd\r\n";
    }
    x86::Cpu cpu(64u << 20);
    x86::Win32Process process(cpu);
    process.setProgram("Prog.exe", "C:\\Game\\");
    process.mapPath = [&](const std::string &path, bool forWriting) -> std::optional<std::filesystem::path> {
        if (path.rfind("C:\\Game\\", 0) != 0)
            return std::nullopt;
        if (forWriting)
            return path == "C:\\Game\\Out.dat" ? std::optional(tmp / "Game" / "Out.dat") : std::nullopt;
        if (path.size() == 8)
            return tmp / "Game";
        return fs::findFile(tmp / "Game", path.substr(8)).value_or(tmp / "Game" / "missing");
    };
    process.cdLabel = "LEGOATEN";
    x86::addMsvcrt(process);
    auto fn = [&](const char *dll, const char *name) { return process.provided(dll, name); };
    auto text = [&](const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    };
    uint32_t r = 0;
    CHECK(!cpu.call(fn("MSVCRT.dll", "strlen"), {text("abcdef")}, r) && r == 6);
    CHECK(!cpu.call(fn("MSVCRT.dll", "_stricmp"), {text("Alpha"), text("aLPHA")}, r) && r == 0);
    CHECK(!cpu.call(fn("MSVCRT.dll", "strcmp"), {text("a"), text("b")}, r) && int32_t(r) < 0);
    // Visual C++'s rand: from seed 1, 41, 18467, 6334.
    CHECK(!cpu.call(fn("MSVCRT.dll", "srand"), {1}, r));
    for (uint32_t expected : {41u, 18467u, 6334u})
        CHECK(!cpu.call(fn("MSVCRT.dll", "rand"), {}, r) && r == expected);
    // sscanf and sprintf.
    const uint32_t vars = process.memory().alloc(64);
    cpu.write32(vars + 48, vars);
    cpu.write32(vars + 52, vars + 4);
    cpu.write32(vars + 56, vars + 8);
    CHECK(x86::scanFormat(cpu, "12 3.5 word", "%d %f %s", vars + 48) == 3);
    float f = 0;
    const uint32_t fbits = cpu.read32(vars + 4);
    std::memcpy(&f, &fbits, 4);
    CHECK(cpu.read32(vars) == 12 && f == 3.5f && cpu.string(vars + 8) == "word");
    CHECK(!cpu.call(fn("MSVCRT.dll", "sprintf"), {vars + 16, text("%s-%03d"), text("id"), 7}, r) && r == 6 &&
          cpu.string(vars + 16) == "id-007");
    // The FPU-stack ones: _ftol cuts towards zero, _CIpow takes x below y.
    cpu.fpuPush(-2.7);
    CHECK(!cpu.call(fn("MSVCRT.dll", "_ftol"), {}, r) && r == uint32_t(-2) && cpu.reg[x86::Cpu::EDX] == 0xffffffffu);
    cpu.fpuPush(2);
    cpu.fpuPush(10);
    CHECK(!cpu.call(fn("MSVCRT.dll", "_CIpow"), {}, r) && cpu.fpuPop() == 1024);
    // _EH_prolog: a frame of the previous FS:[0], the handler (EAX) and -1,
    // linked in, with EBP pointing at the caller's EBP kept above it.
    const uint32_t chain = cpu.read32(cpu.fsBase);
    cpu.reg[x86::Cpu::EAX] = 0x1234;
    cpu.reg[x86::Cpu::EBP] = 0x5555;
    const uint32_t espBefore = cpu.reg[x86::Cpu::ESP];
    CHECK(!cpu.call(fn("MSVCRT.dll", "_EH_prolog"), {}, r));
    const uint32_t frame = cpu.read32(cpu.fsBase);
    CHECK(frame == espBefore - 4 - 12 && cpu.read32(frame) == chain && cpu.read32(frame + 4) == 0x1234 &&
          cpu.read32(frame + 8) == 0xffffffffu && cpu.read32(frame + 12) == 0x5555 &&
          cpu.reg[x86::Cpu::EBP] == frame + 12);
    cpu.write32(cpu.fsBase, chain);

    // Files: fopen relative to the program's folder, fread, fclose.
    CHECK(!cpu.call(fn("MSVCRT.dll", "fopen"), {text("data.txt"), text("r")}, r) && r != 0);
    const uint32_t file = r;
    CHECK(!cpu.call(fn("MSVCRT.dll", "fread"), {vars, 1, 32, file}, r) && r == 11);
    CHECK(std::string(reinterpret_cast<const char *>(cpu.memory().data() + vars), 11) == "hello world");
    CHECK(!cpu.call(fn("MSVCRT.dll", "fclose"), {file}, r) && r == 0);
    CHECK(!cpu.call(fn("MSVCRT.dll", "fopen"), {text("nothere.txt"), text("rb")}, r) && r == 0);
    // Text mode: CR-LF read as LF (fgets, fgetc, fread) and written from LF;
    // binary mode keeps both.
    CHECK(!cpu.call(fn("MSVCRT.dll", "fopen"), {text("Lines.dat"), text("r")}, r) && r != 0);
    const uint32_t lines = r;
    CHECK(!cpu.call(fn("MSVCRT.dll", "fgets"), {vars, 32, lines}, r) && r == vars && cpu.string(vars) == "ab\n");
    CHECK(!cpu.call(fn("MSVCRT.dll", "fgetc"), {lines}, r) && r == 'c');
    CHECK(!cpu.call(fn("MSVCRT.dll", "fread"), {vars, 1, 32, lines}, r) && r == 2 && cpu.string(vars, 2) == "d\n");
    CHECK(!cpu.call(fn("MSVCRT.dll", "fclose"), {lines}, r) && r == 0);
    CHECK(!cpu.call(fn("MSVCRT.dll", "fopen"), {text("Lines.dat"), text("rb")}, r) && r != 0);
    const uint32_t raw = r;
    CHECK(!cpu.call(fn("MSVCRT.dll", "fread"), {vars, 1, 32, raw}, r) && r == 8);
    CHECK(!cpu.call(fn("MSVCRT.dll", "fclose"), {raw}, r) && r == 0);
    CHECK(!cpu.call(fn("MSVCRT.dll", "fopen"), {text("Out.dat"), text("w")}, r) && r != 0);
    const uint32_t written = r;
    CHECK(!cpu.call(fn("MSVCRT.dll", "fwrite"), {text("x\ny\n"), 1, 4, written}, r) && r == 4);
    CHECK(!cpu.call(fn("MSVCRT.dll", "fclose"), {written}, r) && r == 0);
    {
        std::ifstream in(tmp / "Game" / "Out.dat", std::ios::binary);
        CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == "x\r\ny\r\n");
    }
    // CreateFileA, a mapped view, a search, the CD's label.
    CHECK(!cpu.call(fn("KERNEL32.dll", "CreateFileA"), {text("C:\\Game\\DATA.TXT"), 0x80000000u, 1, 0, 3, 0, 0}, r) &&
          r != 0xffffffffu);
    const uint32_t handle = r;
    CHECK(!cpu.call(fn("KERNEL32.dll", "CreateFileMappingA"), {handle, 0, 2, 0, 0, 0}, r) && r != 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "MapViewOfFile"), {r, 4, 0, 6, 0}, r) && cpu.string(r, 5) == "world");
    const uint32_t find = process.memory().alloc(320);
    CHECK(!cpu.call(fn("KERNEL32.dll", "FindFirstFileA"), {text("C:\\Game\\*.txt"), find}, r) && r != 0xffffffffu &&
          cpu.string(find + 44) == "Data.txt" && cpu.read32(find + 32) == 11);
    CHECK(!cpu.call(fn("KERNEL32.dll", "FindNextFileA"), {r, find}, r) && r == 0);
    const uint32_t label = process.memory().alloc(32);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetVolumeInformationA"), {text("D:\\"), label, 32, 0, 0, 0, 0, 0}, r) &&
          r == 1 && cpu.string(label) == "LEGOATEN");
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetDriveTypeA"), {text("D:\\")}, r) && r == 5);

    // MulDiv rounds half away from zero; date and time text from a
    // SYSTEMTIME (2001-02-03, a Saturday, 14:05:09).
    CHECK(!cpu.call(fn("KERNEL32.dll", "MulDiv"), {10, 3, 4}, r) && r == 8);
    CHECK(!cpu.call(fn("KERNEL32.dll", "MulDiv"), {uint32_t(-10), 3, 4}, r) && r == uint32_t(-8));
    CHECK(!cpu.call(fn("KERNEL32.dll", "MulDiv"), {1, 2, 0}, r) && r == 0xffffffffu);
    const uint32_t st = process.memory().alloc(16);
    const uint16_t when[8] = {2001, 2, 6, 3, 14, 5, 9, 0};
    for (int i = 0; i < 8; ++i)
        cpu.write16(st + 2 * i, when[i]);
    const uint32_t out = process.memory().alloc(64);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetDateFormatA"), {0x409, 0, st, 0, out, 64}, r) && r == 9 &&
          cpu.string(out) == "2/3/2001");
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetDateFormatA"), {0x409, 2, st, 0, out, 64}, r) &&
          cpu.string(out) == "Saturday, February 03, 2001");
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetTimeFormatA"), {0x409, 0, st, 0, out, 64}, r) &&
          cpu.string(out) == "2:05:09 PM");
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetTimeFormatA"), {0x409, 0, st, text("HH'h'mm"), out, 0}, r) && r == 6);
    CHECK(!cpu.call(fn("KERNEL32.dll", "QueryPerformanceFrequency"), {out}, r) && r == 1 && cpu.read32(out) == 1000000);
}

// With fixedDate, the program's date, zone and files' dates come of it and
// its clock alone.
static void testFixedDate(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp);
    std::ofstream(tmp / "file.txt") << "dated";
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::addMsvcrt(process);
    process.fixedDate = x86::Win32Process::kTestDate;
    uint32_t clock = 3'723'000; // 01:02:03
    process.milliseconds = [&] { return clock; };
    CHECK(process.date() == 878342400 + 3723 && process.localOffset() == 0);
    CHECK(process.fileDate(tmp / "file.txt") == 878342400 && process.fileDate(tmp / "none") == 878342400);
    const uint32_t at = process.memory().alloc(172);
    uint32_t r = 0;
    const uint16_t expected[8] = {1997, 11, 6, 1, 1, 2, 3, 0}; // a Saturday
    for (const char *name : {"GetLocalTime", "GetSystemTime"}) {
        CHECK(!cpu.call(process.provided("KERNEL32.dll", name), {at}, r));
        for (uint32_t i = 0; i < 8; ++i)
            CHECK(cpu.read16(at + 2 * i) == expected[i]);
    }
    CHECK(!cpu.call(process.provided("KERNEL32.dll", "GetTimeZoneInformation"), {at}, r) && cpu.read32(at) == 0);
    CHECK(!cpu.call(process.provided("MSVCRT.dll", "time"), {at}, r) && r == 878342400 + 3723);
    CHECK(!cpu.call(process.provided("MSVCRT.dll", "localtime"), {at}, r) && cpu.read32(r + 8) == 1 &&
          cpu.read32(r + 20) == 97);
    // Without it, the host's.
    process.fixedDate = 0;
    CHECK(process.date() > 1'700'000'000 && process.fileDate(tmp / "file.txt") > 1'700'000'000);
    CHECK(process.fileDate(tmp / "none") == 0);
}

// The x87 gives a negative NaN for an invalid operation, whichever
// processor the emulator runs on, and hands on one it was given.
static void testX87NaN() {
    const auto run = [](std::vector<uint8_t> code, double st1, double st0) {
        x86::Cpu cpu(8u << 20);
        x86::Win32Process process(cpu);
        const uint32_t at = process.memory().alloc(32);
        code.push_back(0xc3); // ret
        for (size_t i = 0; i < code.size(); ++i)
            cpu.write8(at + uint32_t(i), code[i]);
        cpu.fpuPush(st1);
        cpu.fpuPush(st0);
        uint32_t r = 0;
        CHECK(!cpu.call(at, {}, r));
        return cpu.fpuPop();
    };
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const auto invalid = [](double v) { return std::isnan(v) && std::signbit(v); };
    CHECK(invalid(run({0xde, 0xf9}, 0, 0)));      // fdivp: 0 / 0
    CHECK(invalid(run({0xde, 0xc9}, inf, 0)));    // fmulp
    CHECK(invalid(run({0xde, 0xc1}, inf, -inf))); // faddp
    CHECK(invalid(run({0xd9, 0xfa}, 0, -1)));     // fsqrt
    CHECK(invalid(run({0xd9, 0xfe}, 0, inf)));    // fsin
    CHECK(invalid(run({0xd9, 0xf1}, 1, -1)));     // fyl2x
    const double given = run({0xde, 0xc1}, 1, nan);
    CHECK(std::isnan(given) && !std::signbit(given));
    // fscale by more than an int holds.
    CHECK(run({0xd9, 0xfd}, 1e30, 1) == inf && run({0xd9, 0xfd}, -1e30, 1) == 0);
}

// Reluva's MSVCP60.dll, called as the games call it: strings in Visual C++
// 6's layout, a file stream reading lines, a growing string stream buffer
// and cerr.
static void testMsvcp60(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "Game");
    std::ofstream(tmp / "Game" / "Lines.txt", std::ios::binary) << "first line\nsecond\n";
    x86::Cpu cpu(64u << 20);
    x86::Win32Process process(cpu);
    process.setProgram("Prog.exe", "C:\\Game\\");
    process.mapPath = [&](const std::string &path, bool forWriting) -> std::optional<std::filesystem::path> {
        if (forWriting || path.rfind("C:\\Game\\", 0) != 0)
            return std::nullopt;
        return fs::findFile(tmp / "Game", path.substr(8)).value_or(tmp / "Game" / "missing");
    };
    std::string output;
    process.output = [&](const std::string &text) { output += text; };
    x86::addMsvcrt(process);
    const x86::Win32Process::Module *lib = nullptr;
    CHECK(!x86::loadMsvcp60(process, lib));
    if (!lib)
        return;
    CHECK(!process.attach(*lib));
    CHECK(process.missingImports().empty());
    auto fn = [&](const char *name) {
        const uint32_t a = lib->exportAddress(name);
        CHECK(a != 0);
        return a;
    };
    auto text = [&](const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    };
    uint32_t r = 0;
    auto method = [&](uint32_t self, const char *name, const std::vector<uint32_t> &args) {
        cpu.reg[x86::Cpu::ECX] = self;
        const bool ok = !cpu.call(fn(name), args, r);
        CHECK(ok);
        return r;
    };
    // string: the characters at +4, length +8, capacity +12, a 0 count
    // before them.
    const char *kCtorChars =
        "??0?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@PBDABV?$allocator@D@1@@Z";
    const char *kAppend = "?append@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEAAV12@PBDI@Z";
    const char *kFind = "?find@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBEIPBDII@Z";
    const char *kSubstr = "?substr@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBE?AV12@II@Z";
    const char *kErase = "?erase@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEAAV12@II@Z";
    const char *kFreeze = "?_Freeze@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@AAEXXZ";
    const char *kDtor = "??1?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@XZ";
    const char *kEq = "??8std@@YA_NABV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@0@PBD@Z";
    const char *kRfind = "?rfind@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBEIPBDII@Z";
    const uint32_t s1 = process.memory().alloc(16);
    const uint32_t s2 = process.memory().alloc(16);
    method(s1, kCtorChars, {text("hello world"), 0});
    auto chars = [&](uint32_t s) { return cpu.read32(s + 4) ? cpu.string(cpu.read32(s + 4)) : std::string(); };
    CHECK(chars(s1) == "hello world" && cpu.read32(s1 + 8) == 11 && cpu.read32(s1 + 12) >= 11 &&
          cpu.read8(cpu.read32(s1 + 4) - 1) == 0);
    method(s1, kAppend, {text(", again and again"), 17});
    CHECK(chars(s1) == "hello world, again and again" && cpu.read32(s1 + 8) == 28);
    CHECK(method(s1, kFind, {text("again"), 0, 5}) == 13 && method(s1, kRfind, {text("again"), 0xffffffffu, 5}) == 23);
    CHECK(method(s1, kFind, {text("absent"), 0, 6}) == 0xffffffffu);
    cpu.reg[x86::Cpu::ECX] = s1;
    CHECK(method(s1, kSubstr, {s2, 6, 5}) == s2 && chars(s2) == "world");
    CHECK(!cpu.call(fn(kEq), {s2, text("world")}, r) && (r & 0xff) == 1);
    method(s1, kErase, {5, 0xffffffffu});
    CHECK(chars(s1) == "hello" && cpu.read32(s1 + 8) == 5);
    method(s1, kFreeze, {});
    CHECK(cpu.read8(cpu.read32(s1 + 4) - 1) == 255);
    method(s1, kDtor, {});
    method(s2, kDtor, {});
    CHECK(cpu.read32(s1 + 4) == 0 && cpu.read32(s2 + 8) == 0);

    // ifstream: the ios at +0x5c, its state at +4; lines, then bytes.
    const uint32_t in = process.memory().alloc(0x5c + 0x34);
    method(in, "??0?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAE@PBDH@Z", {text("C:\\Game\\Lines.txt"), 1, 1});
    const uint32_t ios = in + cpu.read32(cpu.read32(in) + 4);
    CHECK(ios == in + 0x5c && cpu.read32(ios + 4) == 0 && cpu.read32(in + 8 + 0x50) != 0);
    CHECK(cpu.read32(ios) == lib->exportAddress("??_7?$basic_ifstream@DU?$char_traits@D@std@@@std@@6B@"));
    const uint32_t buffer = process.memory().alloc(64);
    method(in, "?getline@?$basic_istream@DU?$char_traits@D@std@@@std@@QAEAAV12@PADHD@Z", {buffer, 64, '\n'});
    CHECK(cpu.string(buffer) == "first line" && cpu.read32(in + 4) == 11 && cpu.read32(ios + 4) == 0);
    method(in, "?read@?$basic_istream@DU?$char_traits@D@std@@@std@@QAEAAV12@PADH@Z", {buffer, 3});
    CHECK(cpu.string(buffer, 3) == "sec" && cpu.read32(in + 4) == 3);
    CHECK(method(in, "?get@?$basic_istream@DU?$char_traits@D@std@@@std@@QAEHXZ", {}) == 'o');
    method(in, "?read@?$basic_istream@DU?$char_traits@D@std@@@std@@QAEAAV12@PADH@Z", {buffer, 10});
    CHECK(cpu.read32(in + 4) == 3 && cpu.read32(ios + 4) == 3); // "nd\n", then eof and fail
    method(in, "??_D?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAEXXZ", {});
    const uint32_t missing = process.memory().alloc(0x5c + 0x34);
    method(missing, "??0?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAE@PBDH@Z", {text("C:\\Game\\No.txt"), 1, 1});
    CHECK(cpu.read32(missing + 0x5c + 4) == 2);

    // A strstreambuf as the games build one: the base constructor, their
    // own vftable of the library's functions, then _Init (here growing as
    // it's written).
    const uint32_t sb = process.memory().alloc(0x50);
    method(sb, "??0?$basic_streambuf@DU?$char_traits@D@std@@@std@@IAE@XZ", {});
    const uint32_t vft = process.memory().alloc(13 * 4);
    const uint32_t base = cpu.read32(sb);
    for (int i = 0; i < 13; ++i)
        cpu.write32(vft + 4 * i, cpu.read32(base + 4 * i));
    cpu.write32(vft + 4 * 1, fn("?overflow@strstreambuf@std@@MAEHH@Z"));
    cpu.write32(vft + 4 * 2, fn("?pbackfail@strstreambuf@std@@MAEHH@Z"));
    cpu.write32(vft + 4 * 4, fn("?underflow@strstreambuf@std@@MAEHXZ"));
    cpu.write32(vft + 4 * 8, fn("?seekoff@strstreambuf@std@@MAE?AV?$fpos@H@2@JW4seekdir@ios_base@2@H@Z"));
    cpu.write32(vft + 4 * 9, fn("?seekpos@strstreambuf@std@@MAE?AV?$fpos@H@2@V32@H@Z"));
    cpu.write32(sb, vft);
    method(sb, "?_Init@strstreambuf@std@@IAEXHPAD0H@Z", {0, 0, 0, 0});
    const std::string longText = "0123456789abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    CHECK(method(sb, "?xsputn@?$basic_streambuf@DU?$char_traits@D@std@@@std@@MAEHPBDH@Z",
                 {text(longText), uint32_t(longText.size())}) == longText.size());
    const uint32_t back = process.memory().alloc(128);
    CHECK(method(sb, "?xsgetn@?$basic_streambuf@DU?$char_traits@D@std@@@std@@MAEHPADH@Z", {back, 128}) ==
              longText.size() &&
          cpu.string(back, uint32_t(longText.size())) == longText);
    const uint32_t pos = process.memory().alloc(24);
    method(sb, "?seekoff@strstreambuf@std@@MAE?AV?$fpos@H@2@JW4seekdir@ios_base@2@H@Z", {pos, 10, 0, 1});
    CHECK(cpu.read32(pos) == 10);
    CHECK(method(sb, "?xsgetn@?$basic_streambuf@DU?$char_traits@D@std@@@std@@MAEHPADH@Z", {back, 3}) == 3 &&
          cpu.string(back, 3) == "abc");
    method(sb, "??1strstreambuf@std@@UAE@XZ", {});

    // cerr << "n = " << 42 << " x = " << 1.5f << endl
    const uint32_t cerr = fn("?cerr@std@@3V?$basic_ostream@DU?$char_traits@D@std@@@1@A");
    const uint32_t putChars = fn("??6std@@YAAAV?$basic_ostream@DU?$char_traits@D@std@@@0@AAV10@PBD@Z");
    CHECK(!cpu.call(putChars, {cerr, text("n = ")}, r) && r == cerr);
    method(cerr, "??6?$basic_ostream@DU?$char_traits@D@std@@@std@@QAEAAV01@H@Z", {42});
    CHECK(!cpu.call(putChars, {cerr, text(" x = ")}, r));
    const float x = 1.5f;
    uint32_t xbits;
    std::memcpy(&xbits, &x, 4);
    method(cerr, "??6?$basic_ostream@DU?$char_traits@D@std@@@std@@QAEAAV01@M@Z", {xbits});
    CHECK(!cpu.call(fn("?endl@std@@YAAAV?$basic_ostream@DU?$char_traits@D@std@@@1@AAV21@@Z"), {cerr}, r));
    CHECK(output == "n = 42 x = 1.5\n");
}

// USER32's windows and messages, the registry and COM, called as a
// program calls them; the window procedure is a native function recording
// the messages it gets.
static void testWindowsAndRegistry() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    auto fn = [&](const char *dll, const char *name) { return process.provided(dll, name); };
    auto text = [&](const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    };
    std::vector<uint32_t> seen;
    const uint32_t proc = cpu.addNative("test!WndProc", [&](x86::Cpu &c) {
        seen.push_back(c.arg(1));
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0; // WM_NCCREATE goes on
        return 16u;
    });
    uint32_t r = 0;
    const uint32_t wc = process.memory().alloc(40);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, text("TestClass"));
    CHECK(!cpu.call(fn("USER32.dll", "RegisterClassA"), {wc}, r) && r != 0);
    CHECK(!cpu.call(fn("USER32.dll", "CreateWindowExA"),
                    {0, text("testclass"), text("Title"), 0x00cf0000, 10, 20, 648, 507, 0, 0, 0, 0}, r) &&
          r != 0);
    const uint32_t hwnd = r;
    CHECK((seen == std::vector<uint32_t>{0x81, 0x1}));
    CHECK(!cpu.call(fn("USER32.dll", "FindWindowA"), {text("TESTCLASS"), 0}, r) && r == hwnd);
    CHECK(!cpu.call(fn("USER32.dll", "FindWindowA"), {text("Other"), 0}, r) && r == 0);
    seen.clear();
    CHECK(!cpu.call(fn("USER32.dll", "ShowWindow"), {hwnd, 1}, r) && r == 0);
    CHECK((seen == std::vector<uint32_t>{0x18, 0x1c, 0x6, 0x7}));
    // A thick frame (4) and a caption (19) around the client area.
    const uint32_t rc = process.memory().alloc(16);
    for (uint32_t v : {0u, 4u, 8u, 12u})
        cpu.write32(rc + v, v == 8 ? 640 : v == 12 ? 480 : 0);
    CHECK(!cpu.call(fn("USER32.dll", "AdjustWindowRect"), {rc, 0x00cf0000, 0}, r) && int32_t(cpu.read32(rc)) == -4 &&
          int32_t(cpu.read32(rc + 4)) == -23 && cpu.read32(rc + 8) == 644 && cpu.read32(rc + 12) == 484);
    CHECK(!cpu.call(fn("USER32.dll", "GetClientRect"), {hwnd, rc}, r) && cpu.read32(rc + 8) == 640 &&
          cpu.read32(rc + 12) == 480);
    // Posted messages come back from PeekMessageA and go to the procedure.
    const uint32_t msg = process.memory().alloc(28);
    CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 0);
    process.postMessage(hwnd, 0x100, 'Q', 0); // WM_KEYDOWN
    CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 1 && cpu.read32(msg) == hwnd &&
          cpu.read32(msg + 4) == 0x100);
    CHECK(!cpu.call(fn("USER32.dll", "TranslateMessage"), {msg}, r) && r == 1);
    seen.clear();
    CHECK(!cpu.call(fn("USER32.dll", "DispatchMessageA"), {msg}, r));
    CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 1 && cpu.read32(msg + 4) == 0x102 &&
          cpu.read32(msg + 8) == 'q');
    CHECK((seen == std::vector<uint32_t>{0x100}));
    // A mark and the keypad's digits type their characters too.
    for (const auto &[vk, ch] : std::vector<std::pair<uint32_t, uint32_t>>{{0xbe, '.'}, {0xbd, '-'}, {0x67, '7'}}) {
        process.postMessage(hwnd, 0x100, vk, 0);
        CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 1);
        CHECK(!cpu.call(fn("USER32.dll", "TranslateMessage"), {msg}, r) && r == 1);
        CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 1 &&
              cpu.read32(msg + 4) == 0x102 && cpu.read32(msg + 8) == ch);
    }
    // With Shift, the keys' other characters; with Ctrl, a letter's control
    // character, and nothing for the rest.
    const auto typed = [&](uint32_t held, uint32_t vk) {
        process.key(held, 0, true);
        process.key(vk, 0, true);
        uint32_t ch = 0;
        while (!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 1)
            if (cpu.read32(msg + 4) == 0x102)
                ch = cpu.read32(msg + 8);
            else
                CHECK(!cpu.call(fn("USER32.dll", "TranslateMessage"), {msg}, r));
        process.key(vk, 0, false);
        process.key(held, 0, false);
        while (!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 1) {}
        return ch;
    };
    CHECK(typed(0x10, 'Q') == 'Q' && typed(0x10, '2') == '@' && typed(0x10, 0xbf) == '?' && typed(0x10, 13) == 13);
    CHECK(typed(0x11, 'V') == 22 && typed(0x11, '2') == 0 && typed(0x11, 0xbf) == 0);
    // By how they were as the key was pressed, though they're let go before
    // its message is read.
    process.key(0x10, 0, true);
    process.key('T', 0, true);
    process.key('T', 0, false);
    process.key(0x10, 0, false);
    uint32_t capital = 0;
    while (!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 1) {
        if (cpu.read32(msg + 4) == 0x102)
            capital = cpu.read32(msg + 8);
        CHECK(!cpu.call(fn("USER32.dll", "TranslateMessage"), {msg}, r));
    }
    CHECK(capital == 'T');
    // GetMessageA takes what's queued, and says 0 for WM_QUIT.
    process.postMessage(hwnd, 0x400, 7, 0); // WM_USER
    CHECK(!cpu.call(fn("USER32.dll", "GetMessageA"), {msg, 0, 0, 0}, r) && r == 1 && cpu.read32(msg + 4) == 0x400 &&
          cpu.read32(msg + 8) == 7);
    process.postMessage(hwnd, 0x12, 5, 0); // WM_QUIT
    CHECK(!cpu.call(fn("USER32.dll", "GetMessageA"), {msg, 0, 0, 0}, r) && r == 0 && cpu.read32(msg + 8) == 5);
    CHECK(!cpu.call(fn("USER32.dll", "PostQuitMessage"), {3}, r));
    CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, hwnd, 0, 0, 1}, r) && r == 1 &&
          cpu.read32(msg + 4) == 0x12 && cpu.read32(msg + 8) == 3);
    // Closing through DefWindowProcA destroys the window.
    seen.clear();
    CHECK(!cpu.call(fn("USER32.dll", "DefWindowProcA"), {hwnd, 0x10, 0, 0}, r));
    CHECK((seen == std::vector<uint32_t>{0x2, 0x82}) && process.window(hwnd) == nullptr);
    // Made visible (WS_VISIBLE), a window is shown and activated as by ShowWindow.
    seen.clear();
    CHECK(!cpu.call(fn("USER32.dll", "CreateWindowExA"),
                    {0, text("testclass"), text("Title"), 0x10cf0000, 0, 0, 640, 480, 0, 0, 0, 0}, r) &&
          r != 0);
    const uint32_t shown = r;
    CHECK((seen == std::vector<uint32_t>{0x81, 0x1, 0x18, 0x1c, 0x6, 0x7}));
    CHECK(!cpu.call(fn("USER32.dll", "GetActiveWindow"), {}, r) && r == shown);
    CHECK(!cpu.call(fn("USER32.dll", "SetFocus"), {0}, r) && r == shown);
    CHECK(!cpu.call(fn("USER32.dll", "GetFocus"), {}, r) && r == 0);
    CHECK(!cpu.call(fn("USER32.dll", "SetWindowLongA"), {shown, uint32_t(-21), 1234}, r) && r == 0);
    CHECK(!cpu.call(fn("USER32.dll", "GetWindowLongA"), {shown, uint32_t(-21)}, r) && r == 1234);
    CHECK(!cpu.call(fn("USER32.dll", "GetWindowLongA"), {shown, uint32_t(-4)}, r) && r == proc);
    CHECK(!cpu.call(fn("USER32.dll", "GetWindowLongA"), {shown, uint32_t(-16)}, r) && r == 0x10cf0000);
    CHECK(!cpu.call(fn("USER32.dll", "IsWindow"), {shown}, r) && r == 1);
    CHECK(!cpu.call(fn("USER32.dll", "GetWindowThreadProcessId"), {shown, 0}, r) && r != 0);
    CHECK(!cpu.call(fn("USER32.dll", "GetDesktopWindow"), {}, r) && r != 0 && r != shown);
    const uint32_t paint = process.memory().alloc(64);
    CHECK(!cpu.call(fn("USER32.dll", "BeginPaint"), {shown, paint}, r) && r != 0 && cpu.read32(paint) == r);
    // FILETIME to SYSTEMTIME: 2000-02-29 12:34:56.789 UTC, a Tuesday.
    const uint32_t fileTime = process.memory().alloc(8);
    const uint32_t systemTime = process.memory().alloc(16);
    const uint64_t ticks = 125963012967890000ull;
    cpu.write32(fileTime, uint32_t(ticks));
    cpu.write32(fileTime + 4, uint32_t(ticks >> 32));
    CHECK(!cpu.call(fn("KERNEL32.dll", "FileTimeToSystemTime"), {fileTime, systemTime}, r) && r == 1);
    const uint16_t expected[8] = {2000, 2, 2, 29, 12, 34, 56, 789};
    for (uint32_t i = 0; i < 8; ++i)
        CHECK(cpu.read16(systemTime + 2 * i) == expected[i]);
    const uint32_t copy = process.memory().alloc(16);
    CHECK(!cpu.call(fn("KERNEL32.dll", "lstrcpyA"), {copy, text("copied")}, r) && r == copy &&
          cpu.string(copy) == "copied");

    // The registry: a key made, a value set and read back; Windows' own
    // locale list enumerated.
    const uint32_t key = process.memory().alloc(4);
    const uint32_t disposition = process.memory().alloc(4);
    CHECK(!cpu.call(fn("ADVAPI32.dll", "RegCreateKeyExA"),
                    {0x80000002u, text("Software\\Test\\Game"), 0, 0, 0, 0, 0, key, disposition}, r) &&
          r == 0 && cpu.read32(disposition) == 1);
    CHECK(!cpu.call(fn("ADVAPI32.dll", "RegSetValueExA"), {cpu.read32(key), text("Path"), 0, 1, text("D:\\"), 4}, r) &&
          r == 0);
    CHECK(!cpu.call(fn("ADVAPI32.dll", "RegCloseKey"), {cpu.read32(key)}, r) && r == 0);
    CHECK(!cpu.call(fn("ADVAPI32.dll", "RegOpenKeyExA"), {0x80000002u, text("SOFTWARE\\test"), 0, 1, key}, r) &&
          r == 0);
    CHECK(!cpu.call(fn("ADVAPI32.dll", "RegOpenKeyExA"), {0x80000002u, text("Software\\Absent"), 0, 1, key}, r) &&
          r == 2);
    CHECK(!cpu.call(fn("ADVAPI32.dll", "RegOpenKeyExA"), {0x80000002u, text("Software\\Test\\Game"), 0, 1, key}, r) &&
          r == 0);
    const uint32_t type = process.memory().alloc(4);
    const uint32_t data = process.memory().alloc(16);
    const uint32_t size = process.memory().alloc(4);
    cpu.write32(size, 2);
    CHECK(!cpu.call(fn("ADVAPI32.dll", "RegQueryValueExA"), {cpu.read32(key), text("path"), 0, type, data, size}, r) &&
          r == 234 && cpu.read32(size) == 4);
    cpu.write32(size, 16);
    CHECK(!cpu.call(fn("ADVAPI32.dll", "RegQueryValueExA"), {cpu.read32(key), text("path"), 0, type, data, size}, r) &&
          r == 0 && cpu.read32(type) == 1 && cpu.string(data) == "D:\\");
    CHECK(process.registryValue("HKEY_LOCAL_MACHINE\\Software\\Test\\Game", "Path").has_value());
    CHECK(!cpu.call(fn("ADVAPI32.dll", "RegOpenKeyExA"),
                    {0x80000002u, text("System\\CurrentControlSet\\Control\\Nls\\Locale"), 0, 1, key}, r) &&
          r == 0);
    const uint32_t name = process.memory().alloc(32);
    const uint32_t nameSize = process.memory().alloc(4);
    cpu.write32(nameSize, 32);
    cpu.write32(size, 16);
    CHECK(
        !cpu.call(fn("ADVAPI32.dll", "RegEnumValueA"), {cpu.read32(key), 1, name, nameSize, 0, type, data, size}, r) &&
        r == 0 && cpu.string(name) == "00000409" && cpu.read32(nameSize) == 8 && cpu.string(data) == "1");
    CHECK(
        !cpu.call(fn("ADVAPI32.dll", "RegEnumValueA"), {cpu.read32(key), 2, name, nameSize, 0, type, data, size}, r) &&
        r == 259);

    // COM: no class without the engine's; with it, the class asked for.
    const uint32_t guids = process.memory().alloc(32);
    const uint32_t out = process.memory().alloc(4);
    const uint8_t clsid[16] = {0xe0, 0xee, 0xf1, 0xd8, 0x34, 0xf6, 0xcf, 0x11,
                               0x87, 0,    0,    0xa0, 0x24, 0x5d, 0x91, 0x8b};
    for (uint32_t i = 0; i < 16; ++i)
        cpu.write8(guids + i, clsid[i]);
    CHECK(!cpu.call(fn("ole32.dll", "CoCreateInstance"), {guids, 0, 1, guids + 16, out}, r) && r == 0x80040154u);
    std::string asked;
    process.createComObject = [&](const std::string &c, const std::string &, uint32_t) {
        asked = c;
        return 0u;
    };
    CHECK(!cpu.call(fn("ole32.dll", "CoCreateInstance"), {guids, 0, 1, guids + 16, out}, r) && r == 0 &&
          asked == "{d8f1eee0-f634-11cf-8700-00a0245d918b}");
}

// DirectDraw and Direct3D 7 called through their vtables as a program
// calls them: a 64x48 fullscreen mode with a back buffer and Z buffer, a
// clear, a Gouraud triangle, a textured quad, the depth test, a flip.
// More of USER32 and KERNEL32: window timers, a window's longs, the work
// area, WIN.INI's defaults; with host threads, semaphores and named
// mutexes.
// A window maximized, and restored: its frame goes outside the screen, so
// that the inside is as large as the screen, but for a caption.
static void testMaximizing() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    process.screenWidth = 800;
    process.screenHeight = 600;
    auto user = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("USER32.dll", name), args, r));
        return r;
    };
    std::vector<std::array<uint32_t, 2>> sizes; // each WM_SIZE's kind and size
    const uint32_t proc = cpu.addNative("test!WndProc", [&](x86::Cpu &c) {
        if (c.arg(1) == 5)
            sizes.push_back({c.arg(2), c.arg(3)});
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0; // WM_NCCREATE goes on
        return 16u;
    });
    const uint32_t name = process.memory().alloc(16);
    cpu.writeString(name, "TestClass", 16);
    const uint32_t wc = process.memory().alloc(40);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, name);
    CHECK(user("RegisterClassA", {wc}) != 0);
    using Area = std::array<int, 4>;
    constexpr uint32_t kFramed = 0x864b0008; // WS_POPUP and WS_DLGFRAME
    constexpr uint32_t kOverlapped = 0x00cf0000;
    const uint32_t framed = user("CreateWindowExA", {0, name, name, kFramed, 10, 20, 406, 306, 0, 0, 0, 0});
    const uint32_t captioned = user("CreateWindowExA", {0, name, name, kOverlapped, 10, 20, 408, 327, 0, 0, 0, 0});
    CHECK(framed != 0 && captioned != 0);

    // Unless asked for, it's only marked.
    user("ShowWindow", {framed, 3});
    CHECK(user("IsZoomed", {framed}) == 1 && process.clientArea(framed) == (Area{13, 23, 400, 300}) && sizes.empty());
    user("ShowWindow", {framed, 1});

    process.maximizeWindows = true;
    user("ShowWindow", {framed, 3});
    user("ShowWindow", {framed, 3});
    CHECK(process.clientArea(framed) == (Area{0, 0, 800, 600}));
    CHECK((sizes == std::vector<std::array<uint32_t, 2>>{{2, 800u | 600u << 16}}));
    const uint32_t place = process.memory().alloc(44);
    cpu.write32(place, 44);
    CHECK(user("GetWindowPlacement", {framed, place}) == 1 && cpu.read32(place + 8) == 3 &&
          cpu.read32(place + 28) == 10 && cpu.read32(place + 36) == 416);
    user("ShowWindow", {framed, 9});
    CHECK(process.clientArea(framed) == (Area{13, 23, 400, 300}));
    CHECK(sizes.size() == 2 && (sizes.back() == std::array<uint32_t, 2>{0, 400u | 300u << 16}));

    user("ShowWindow", {captioned, 3});
    CHECK(process.clientArea(captioned) == (Area{0, 19, 800, 581}));
}

static void testUserAndKernelMore(const std::filesystem::path &tmp) {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    uint32_t clock = 1000;
    process.milliseconds = [&] { return clock; };
    process.useHostThreads();
    auto fn = [&](const char *dll, const char *name) { return process.provided(dll, name); };
    auto text = [&](const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    };
    uint32_t r = 0;
    const uint32_t proc = cpu.addNative("test!WndProc2", [&](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0;
        return 16u;
    });
    const uint32_t wc = process.memory().alloc(40);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, text("More"));
    CHECK(!cpu.call(fn("USER32.dll", "RegisterClassA"), {wc}, r) && r != 0);
    CHECK(!cpu.call(fn("USER32.dll", "CreateWindowExA"),
                    {0, text("More"), text("T"), 0x00cf0000, 0, 0, 100, 100, 0, 0, 0, 0}, r) &&
          r != 0);
    const uint32_t hwnd = r;

    // A timer: WM_TIMER once it's due, one waiting at a time.
    const uint32_t msg = process.memory().alloc(28);
    CHECK(!cpu.call(fn("USER32.dll", "SetTimer"), {hwnd, 7, 100, 0}, r) && r == 7);
    CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 0);
    clock = 1350;
    CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 1 && cpu.read32(msg + 4) == 0x113 &&
          cpu.read32(msg + 8) == 7);
    CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 0);
    CHECK(!cpu.call(fn("USER32.dll", "KillTimer"), {hwnd, 7}, r) && r == 1);
    clock = 2000;
    CHECK(!cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r == 0);

    // Its style and user data; a rectangle; the work area.
    CHECK(!cpu.call(fn("USER32.dll", "GetWindowLongA"), {hwnd, uint32_t(-16)}, r) && r == 0x00cf0000);
    CHECK(!cpu.call(fn("USER32.dll", "SetWindowLongA"), {hwnd, uint32_t(-21), 42}, r) && r == 0);
    CHECK(!cpu.call(fn("USER32.dll", "GetWindowLongA"), {hwnd, uint32_t(-21)}, r) && r == 42);
    const uint32_t rc = process.memory().alloc(16);
    CHECK(!cpu.call(fn("USER32.dll", "SetRect"), {rc, 1, 2, 3, 4}, r) && r == 1 && cpu.read32(rc + 12) == 4);
    CHECK(!cpu.call(fn("USER32.dll", "SystemParametersInfoA"), {0x30, 0, rc, 0}, r) && r == 1 &&
          cpu.read32(rc + 8) == uint32_t(process.screenWidth));
    CHECK(!cpu.call(fn("USER32.dll", "MoveWindow"), {hwnd, 5, 6, 70, 80, 1}, r) && r == 1 &&
          process.window(hwnd)->x == 5 && process.window(hwnd)->height == 80);

    // WIN.INI holds nothing: a key reads as its default, trailing spaces off.
    const uint32_t buf = process.memory().alloc(16);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetProfileStringA"), {text("windows"), text("device"), text("none  "), buf, 16},
                    r) &&
          r == 4 && cpu.string(buf) == "none");
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetProfileStringA"), {text("a"), text("b"), text("abcdefgh"), buf, 4}, r) &&
          r == 3 && cpu.string(buf) == "abc");

    // A semaphore of 1 of 2: taken once, then not; released by 2, too many.
    const uint32_t wait = fn("KERNEL32.dll", "WaitForSingleObject");
    CHECK(!cpu.call(fn("KERNEL32.dll", "CreateSemaphoreA"), {0, 1, 2, 0}, r) && r != 0);
    const uint32_t sem = r;
    CHECK(!cpu.call(wait, {sem, 0}, r) && r == 0);
    CHECK(!cpu.call(wait, {sem, 0}, r) && r == 0x102);
    const uint32_t prev = process.memory().alloc(4);
    CHECK(!cpu.call(fn("KERNEL32.dll", "ReleaseSemaphore"), {sem, 2, prev}, r) && r == 1 && cpu.read32(prev) == 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "ReleaseSemaphore"), {sem, 1, prev}, r) && r == 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "CreateSemaphoreA"), {0, 3, 2, 0}, r) && r == 0);

    // A named mutex: made once, found again, opened; an unknown one isn't.
    CHECK(!cpu.call(fn("KERNEL32.dll", "CreateMutexA"), {0, 0, text("Island")}, r) && r != 0);
    const uint32_t mutex = r;
    CHECK(!cpu.call(fn("KERNEL32.dll", "CreateMutexA"), {0, 0, text("ISLAND")}, r) && r == mutex);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetLastError"), {}, r) && r == 183);
    CHECK(!cpu.call(fn("KERNEL32.dll", "OpenMutexA"), {0x1f0001, 0, text("island")}, r) && r == mutex);
    CHECK(!cpu.call(fn("KERNEL32.dll", "OpenMutexA"), {0x1f0001, 0, text("other")}, r) && r == 0);

    // A file through OpenFile, read and moved through with the 16-bit
    // functions; written with _hwrite.
    { std::ofstream(tmp / "data.bin", std::ios::binary) << "0123456789"; }
    process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        return tmp / path.substr(path.find_last_of('\\') + 1);
    };
    const uint32_t ofs = process.memory().alloc(136);
    CHECK(!cpu.call(fn("KERNEL32.dll", "OpenFile"), {text("C:\\data.bin"), ofs, 2}, r) && r != 0xffffffffu);
    const uint32_t file = r;
    // On a disk: a C runtime closes a handle of no known type at once.
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetFileType"), {file}, r) && r == 1);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetFileType"), {0x7777}, r) && r == 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "_llseek"), {file, 4, 0}, r) && r == 4);
    CHECK(!cpu.call(fn("KERNEL32.dll", "_hread"), {file, buf, 3}, r) && r == 3 && cpu.read8(buf) == '4');
    CHECK(!cpu.call(fn("KERNEL32.dll", "_llseek"), {file, uint32_t(-2), 2}, r) && r == 8);
    CHECK(!cpu.call(fn("KERNEL32.dll", "_hwrite"), {file, text("xy"), 2}, r) && r == 2);
    CHECK(!cpu.call(fn("KERNEL32.dll", "_llseek"), {file, 5, 3}, r) && r == 0xffffffffu); // no such origin
    CHECK(!cpu.call(fn("KERNEL32.dll", "_lclose"), {file}, r) && r == 0);
    std::string written;
    std::getline(std::ifstream(tmp / "data.bin", std::ios::binary), written);
    CHECK(written == "01234567xy");
    // Moved, as a game shifts its saves along: not onto a file that's
    // there, nor from one that isn't.
    CHECK(!cpu.call(fn("KERNEL32.dll", "MoveFileA"), {text("C:\\data.bin"), text("C:\\moved.bin")}, r) && r == 1);
    CHECK(!std::filesystem::exists(tmp / "data.bin") && std::filesystem::exists(tmp / "moved.bin"));
    CHECK(!cpu.call(fn("KERNEL32.dll", "MoveFileA"), {text("C:\\data.bin"), text("C:\\other.bin")}, r) && r == 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetLastError"), {}, r) && r == 2); // ERROR_FILE_NOT_FOUND
    { std::ofstream(tmp / "data.bin") << "new"; }
    CHECK(!cpu.call(fn("KERNEL32.dll", "MoveFileA"), {text("C:\\data.bin"), text("C:\\moved.bin")}, r) && r == 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetLastError"), {}, r) && r == 183); // ERROR_ALREADY_EXISTS

    // The locale (US English), as the C runtime asks for it: a length of 0
    // asks for the room.
    const uint32_t info = process.memory().alloc(64);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetLocaleInfoA"), {0x409, 0x1004, info, 0}, r) && r == 5);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetLocaleInfoA"), {0x409, 0x1004, info, 16}, r) && r == 5 &&
          cpu.string(info) == "1252");
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetLocaleInfoW"), {0x409, 0x2a, info, 16}, r) && r == 7 &&
          cpu.read16(info) == 'M' && cpu.read16(info + 12) == 0); // "Monday"
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetLocaleInfoA"), {0x409, 0x7777, info, 16}, r) && r == 0);
    // No mapping shared by name; no view where one is asked for; the own
    // process only; no other program run; no MIDI device.
    CHECK(!cpu.call(fn("KERNEL32.dll", "OpenFileMappingA"), {4, 0, text("SmartHeap")}, r) && r == 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "MapViewOfFileEx"), {1, 4, 0, 0, 0, 0x10000000}, r) && r == 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetLastError"), {}, r) && r == 487);
    CHECK(!cpu.call(fn("KERNEL32.dll", "OpenProcess"), {0x1f0fff, 0, 0x100}, r) && r == 0xffffffffu);
    CHECK(!cpu.call(fn("KERNEL32.dll", "OpenProcess"), {0x1f0fff, 0, 0x200}, r) && r == 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "CreateProcessA"), {text("CONFIG.EXE"), 0, 0, 0, 0, 0, 0, 0, info, info}, r) &&
          r == 0);
    CHECK(!cpu.call(fn("KERNEL32.dll", "GetExitCodeProcess"), {0xffffffffu, info}, r) && r == 1 &&
          cpu.read32(info) == 259);
    CHECK(!cpu.call(fn("WINMM.dll", "midiOutGetNumDevs"), {}, r) && r == 0);
    CHECK(!cpu.call(fn("WINMM.dll", "midiStreamOpen"), {info, info, 1, 0, 0, 0}, r) && r == 2);

    // VirtualQuery: inside a block VirtualAlloc gave, and beyond memory.
    CHECK(!cpu.call(fn("KERNEL32.dll", "VirtualAlloc"), {0, 0x3000, 0x3000, 4}, r) && r != 0);
    const uint32_t block = r;
    const uint32_t mbi = process.memory().alloc(28);
    CHECK(!cpu.call(fn("KERNEL32.dll", "VirtualQuery"), {block + 0x1234, mbi, 28}, r) && r == 28);
    CHECK(cpu.read32(mbi) == block + 0x1000 && cpu.read32(mbi + 4) == block && cpu.read32(mbi + 12) == 0x2000 &&
          cpu.read32(mbi + 16) == 0x1000); // its page, the block, what's left of it, committed
    CHECK(!cpu.call(fn("KERNEL32.dll", "VirtualQuery"), {0xfff00000u, mbi, 28}, r) && r == 28 &&
          cpu.read32(mbi + 16) == 0x10000); // free
}

// DirectX 5's Direct3D, as LEGO Island reaches it: IDirect3D2 from the
// DirectDraw object, its devices listed and found, and a device made on a
// surface, with its DirectX 5 descriptions.
static void testDirect3D5() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    x86::DirectX dx(process);
    dx.modes.push_back({64, 48, 16});
    uint32_t r = 0;
    auto mem = [&](uint32_t size) { return process.memory().alloc(size); };
    auto guid = [&](const char *g) {
        const uint32_t a = mem(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r));
        return r;
    };
    const uint32_t out = mem(4);
    CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreate"), {0, out, 0}, r) && r == 0);
    const uint32_t dd = cpu.read32(out);
    CHECK(call(dd, 20, {0, 0x11}) == 0);    // SetCooperativeLevel: exclusive, fullscreen
    CHECK(call(dd, 21, {64, 48, 16}) == 0); // SetDisplayMode
    CHECK(call(dd, 0, {guid("{6aae1ec1-662a-11d0-889d-00aa00bbb76a}"), out}) == 0);
    const uint32_t d3d = cpu.read32(out);

    // EnumDevices: emulation, then hardware, told apart by the hardware
    // description's flags; both describe the software side.
    std::vector<std::pair<std::string, bool>> devices;
    const uint32_t callback = cpu.addNative("test!EnumDevices5", [&](x86::Cpu &c) {
        const bool hardware = c.read32(c.arg(3)) == 204 && c.read32(c.arg(3) + 4) != 0;
        CHECK(c.read32(c.arg(4)) == 204 && c.read32(c.arg(4) + 4) != 0);
        devices.emplace_back(c.string(c.arg(2)), hardware);
        c.reg[x86::Cpu::EAX] = 1;
        return 24u;
    });
    CHECK(call(d3d, 3, {callback, 0}) == 0);
    CHECK((devices == std::vector<std::pair<std::string, bool>>{{"RGB Emulation", false}, {"Direct3D HAL", true}}));

    // FindDevice: the hardware one.
    const uint32_t search = mem(92);
    std::memset(cpu.memory().data() + search, 0, 92);
    cpu.write32(search, 92);
    cpu.write32(search + 4, 0x4); // D3DFDS_HARDWARE
    cpu.write32(search + 8, 1);
    const uint32_t found = mem(428);
    CHECK(call(d3d, 7, {search, found}) == 0 && cpu.read32(found) == 428);
    CHECK(x86::ComHost::guid(cpu, found + 4) == "{84e63de0-46aa-11cf-816f-0000c020156e}");
    cpu.write32(search + 4, 0x2); // D3DFDS_GUID: one there isn't
    x86::ComHost::writeGuid(cpu, search + 16, "{00000000-0000-0000-0000-000000000001}");
    CHECK(call(d3d, 7, {search, found}) != 0);

    // A device on an offscreen 3D surface.
    const uint32_t desc = mem(108);
    std::memset(cpu.memory().data() + desc, 0, 108);
    cpu.write32(desc, 108);
    cpu.write32(desc + 4, 0x1 | 0x2 | 0x4); // CAPS, HEIGHT, WIDTH
    cpu.write32(desc + 8, 48);
    cpu.write32(desc + 12, 64);
    cpu.write32(desc + 104, 0x40 | 0x2000); // OFFSCREENPLAIN, 3DDEVICE
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t surface = cpu.read32(out);
    CHECK(call(d3d, 8, {guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), surface, out}) == 0); // CreateDevice
    const uint32_t device = cpu.read32(out);
    const uint32_t hal = mem(204);
    const uint32_t hel = mem(204);
    CHECK(call(device, 3, {hal, hel}) == 0 && cpu.read32(hal) == 204 && cpu.read32(hal + 4) != 0 &&
          cpu.read32(hel) == 204); // GetCaps
    int formats = 0;
    const uint32_t onFormat = cpu.addNative("test!EnumTextureFormats5", [&](x86::Cpu &c) {
        CHECK(c.read32(c.arg(0)) == 108 && c.read32(c.arg(0) + 72) == 32); // a DDSURFACEDESC, its DDPIXELFORMAT
        ++formats;
        c.reg[x86::Cpu::EAX] = 1;
        return 8u;
    });
    CHECK(call(device, 9, {onFormat, 0}) == 0 && formats > 0);
    CHECK(call(device, 12, {out}) == 0 && cpu.read32(out) == d3d);                                   // GetDirect3D
    CHECK(call(device, 23, {7, 1}) == 0 && call(device, 22, {7, out}) == 0 && cpu.read32(out) == 1); // ZENABLE
    CHECK(call(device, 10, {}) == 0 && call(device, 11, {}) == 0); // BeginScene, EndScene
}

// Retained Mode on a DirectX 5 device, as LEGO Island builds its scene:
// frames placed and turned relative to each other, a device and a viewport
// that clears to the scene's background, a light, a material, names; the
// floats its getters give are on the x87 stack.
static void testRetainedMode() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    x86::DirectX dx(process);
    dx.modes.push_back({64, 48, 16});
    x86::Direct3DRM rm(process, dx);
    uint32_t r = 0;
    auto mem = [&](uint32_t size) { return process.memory().alloc(size); };
    auto guid = [&](const char *g) {
        const uint32_t a = mem(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r));
        return r;
    };
    auto bits = [](float f) {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        return v;
    };
    auto value = [&](uint32_t p) {
        float f;
        const uint32_t v = cpu.read32(p);
        std::memcpy(&f, &v, 4);
        return f;
    };
    auto near = [](float a, float b) { return std::fabs(a - b) < 1e-4f; };
    auto writeVec = [&](uint32_t p, float x, float y, float z) {
        cpu.write32(p, bits(x));
        cpu.write32(p + 4, bits(y));
        cpu.write32(p + 8, bits(z));
    };
    const uint32_t out = mem(4);
    const uint32_t vec = mem(12);
    const uint32_t vec2 = mem(12);

    // The Direct3D device it's made on.
    CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreate"), {0, out, 0}, r) && r == 0);
    const uint32_t dd = cpu.read32(out);
    CHECK(call(dd, 20, {0, 0x11}) == 0 && call(dd, 21, {64, 48, 16}) == 0);
    CHECK(call(dd, 0, {guid("{6aae1ec1-662a-11d0-889d-00aa00bbb76a}"), out}) == 0);
    const uint32_t d3d = cpu.read32(out);
    const uint32_t desc = mem(108);
    std::memset(cpu.memory().data() + desc, 0, 108);
    cpu.write32(desc, 108);
    cpu.write32(desc + 4, 0x1 | 0x2 | 0x4);
    cpu.write32(desc + 8, 48);
    cpu.write32(desc + 12, 64);
    cpu.write32(desc + 104, 0x40 | 0x2000);
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t surface = cpu.read32(out);
    CHECK(call(d3d, 8, {guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), surface, out}) == 0);
    const uint32_t d3dDevice = cpu.read32(out);

    // Direct3DRMCreate, as IDirect3DRM2.
    CHECK(!cpu.call(process.provided("d3drm.dll", "Direct3DRMCreate"), {out}, r) && r == 0);
    const uint32_t rm1 = cpu.read32(out);
    CHECK(call(rm1, 0, {guid("{4516ecc8-8f20-11d0-9b6d-0000c0781bc3}"), out}) == 0);
    const uint32_t rm2 = cpu.read32(out);

    // A scene and a child: the child put at (1, 2, 3) in the scene's
    // terms, then the scene moved by (10, 0, 0) and turned a quarter about
    // y. Row vectors: (1, 0, 0) turned a quarter about y is (0, 0, -1).
    CHECK(call(rm2, 4, {0, out}) == 0);
    const uint32_t scene = cpu.read32(out);
    CHECK(call(rm2, 4, {scene, out}) == 0);
    const uint32_t child = cpu.read32(out);
    CHECK(call(child, 61, {scene, bits(1), bits(2), bits(3)}) == 0); // SetPosition
    CHECK(call(child, 24, {scene, vec}) == 0 && near(value(vec), 1) && near(value(vec + 8), 3));
    CHECK(call(scene, 17, {0, 0, bits(1), 0, bits(1.5707964f)}) == 0); // AddRotation, replacing
    CHECK(call(scene, 15, {2, bits(10), 0, 0}) == 0);                  // AddTranslation, after
    // Its origin in the world (Transform), and its position from its parent
    // when no reference is given.
    std::memset(cpu.memory().data() + vec2, 0, 12);
    CHECK(call(child, 68, {vec, vec2}) == 0);
    CHECK(near(value(vec), 13) && near(value(vec + 4), 2) && near(value(vec + 8), -1));
    CHECK(call(child, 24, {0, vec}) == 0 && near(value(vec), 1) && near(value(vec + 8), 3));
    CHECK(call(child, 24, {scene, vec}) == 0 && near(value(vec), 1) && near(value(vec + 4), 2));
    // The child faces +x in the scene's terms: its own z then.
    CHECK(call(child, 60, {scene, bits(1), 0, 0, 0, bits(1), 0}) == 0); // SetOrientation
    CHECK(call(child, 31, {scene, vec, vec2}) == 0 && near(value(vec), 1) && near(value(vec2 + 4), 1));
    // A point to the world and back.
    for (uint32_t i = 0; i < 3; ++i)
        cpu.write32(vec2 + 4 * i, bits(float(i)));
    CHECK(call(child, 68, {vec, vec2}) == 0 && call(child, 34, {vec2, vec}) == 0); // Transform, InverseTransform
    CHECK(near(value(vec2), 0) && near(value(vec2 + 4), 1) && near(value(vec2 + 8), 2));
    CHECK(call(child, 23, {out}) == 0 && cpu.read32(out) != 0); // GetParent
    // Names and the class's.
    const uint32_t name = mem(16);
    cpu.writeString(name, "camera", 16);
    CHECK(call(child, 8, {name}) == 0);
    cpu.write32(out, 16);
    CHECK(call(child, 9, {out, name + 8}) == 0 && cpu.read32(out) == 7 && cpu.string(name + 8) == "camera");
    cpu.write32(out, 16);
    CHECK(call(child, 10, {out, name}) == 0 && cpu.string(name) == "Frame");

    // A device on the Direct3D one, a viewport of it seen from the child,
    // cleared to the scene's background: red.
    CHECK(call(rm2, 16, {d3d, d3dDevice, out}) == 0); // CreateDeviceFromD3D
    const uint32_t device = cpu.read32(out);
    CHECK(call(device, 27, {}) == 64 && call(device, 26, {}) == 48); // GetWidth, GetHeight
    CHECK(call(rm2, 20, {device, child, 0, 0, 64, 48, out}) == 0);   // CreateViewport
    const uint32_t viewport = cpu.read32(out);
    CHECK(call(viewport, 16, {bits(0.25f)}) == 0); // SetField
    cpu.fpu.top = 0;
    call(viewport, 34, {}); // GetField, on the x87 stack
    CHECK(near(float(cpu.fpuPop()), 0.25f));
    const uint32_t planes = mem(16);
    CHECK(call(viewport, 27, {planes, planes + 4, planes + 8, planes + 12}) == 0); // GetPlane: wider than high
    CHECK(near(value(planes + 4), 0.25f) && near(value(planes + 12), 0.25f * 48 / 64));
    CHECK(call(scene, 49, {bits(1), 0, 0}) == 0); // SetSceneBackgroundRGB
    CHECK(call(viewport, 12, {}) == 0);           // Clear
    const uint32_t lock = mem(108);
    std::memset(cpu.memory().data() + lock, 0, 108);
    cpu.write32(lock, 108);
    CHECK(call(surface, 25, {0, lock, 1, 0}) == 0);     // Lock
    CHECK(cpu.read16(cpu.read32(lock + 36)) == 0xf800); // red in 565
    CHECK(call(surface, 32, {0}) == 0);                 // Unlock

    // A light and a material.
    CHECK(call(rm2, 12, {3, bits(1), bits(0.5f), 0, out}) == 0); // CreateLightRGB, directional
    const uint32_t light = cpu.read32(out);
    CHECK(call(light, 27, {}) == 3 && call(light, 26, {}) == 0xffff8000u); // GetType, GetColor
    cpu.fpu.top = 0;
    call(light, 20, {}); // GetRange: 256 unless set
    CHECK(near(float(cpu.fpuPop()), 256));
    CHECK(call(child, 12, {light}) == 0);      // AddLight
    CHECK(call(rm2, 13, {bits(8), out}) == 0); // CreateMaterial
    cpu.fpu.top = 0;
    call(cpu.read32(out), 14, {}); // GetPower
    CHECK(near(float(cpu.fpuPop()), 8));

    // A texture on the surface, and a mesh: a group of two triangles, its
    // vertices, its box, the group read back; a clone, apart from it.
    CHECK(call(rm2, 18, {surface, out}) == 0); // CreateTextureFromSurface
    const uint32_t texture = cpu.read32(out);
    CHECK(call(texture, 6, {77}) == 0 && call(texture, 7, {}) == 77); // SetAppData, GetAppData
    CHECK(call(rm2, 5, {out}) == 0);                                  // CreateMesh
    const uint32_t mesh = cpu.read32(out);
    const uint32_t faces = mem(4 * 8);
    const uint32_t faceData[8] = {3, 0, 1, 2, 3, 1, 3, 2}; // each face's count, then its vertices
    for (uint32_t i = 0; i < 8; ++i)
        cpu.write32(faces + 4 * i, faceData[i]);
    CHECK(call(mesh, 14, {4, 2, 0, faces, out}) == 0 && cpu.read32(out) == 0); // AddGroup
    const uint32_t vertices = mem(36 * 4);
    std::memset(cpu.memory().data() + vertices, 0, 36 * 4);
    for (uint32_t i = 0; i < 4; ++i) {
        cpu.write32(vertices + 36 * i, bits(float(i)));       // x
        cpu.write32(vertices + 36 * i + 8, bits(-float(i)));  // z
        cpu.write32(vertices + 36 * i + 32, 0xff000000u | i); // colour
    }
    CHECK(call(mesh, 15, {0, 0, 4, vertices}) == 0);                                    // SetVertices
    CHECK(call(mesh, 15, {0, 3, 2, vertices}) != 0);                                    // past its end
    CHECK(call(mesh, 21, {0, texture}) == 0);                                           // SetGroupTexture
    CHECK(call(mesh, 16, {0, 0xff00ff00u}) == 0 && call(mesh, 25, {0}) == 0xff00ff00u); // its colour
    const uint32_t box = mem(24);
    CHECK(call(mesh, 13, {box}) == 0 && near(value(box + 8), -3) && near(value(box + 12), 3)); // GetBox
    const uint32_t counts = mem(16);
    const uint32_t data = mem(32);
    CHECK(call(mesh, 23, {0, counts, counts + 4, counts + 8, counts + 12, data}) == 0); // GetGroup
    CHECK(cpu.read32(counts) == 4 && cpu.read32(counts + 4) == 2 && cpu.read32(counts + 12) == 8 &&
          cpu.read32(data + 16) == 3 && cpu.read32(data + 28) == 2);
    CHECK(call(mesh, 3, {0, guid("{a3a80d01-6e12-11cf-ac4a-0000c03825a1}"), out}) == 0); // Clone
    const uint32_t copy = cpu.read32(out);
    CHECK(copy != mesh && call(copy, 22, {}) == 1); // GetGroupCount
    CHECK(call(copy, 13, {box}) == 0 && near(value(box + 12), 3));
    CHECK(call(mesh, 11, {bits(2), bits(1), bits(1)}) == 0); // Scale: the mesh, not its copy
    CHECK(call(copy, 13, {box}) == 0 && near(value(box + 12), 3));
    CHECK(call(child, 18, {mesh}) == 0); // AddVisual
    CHECK(rm.objectsMade() == 9);

    // A scene drawn and picked: a camera at its origin, looking down its z,
    // and an unlit green square 5 in front of it, its faces clockwise as
    // the camera sees them. The square fills the viewport's middle, not its
    // corners.
    CHECK(call(rm2, 4, {0, out}) == 0);
    const uint32_t scene2 = cpu.read32(out);
    CHECK(call(rm2, 4, {scene2, out}) == 0);
    const uint32_t camera = cpu.read32(out);
    CHECK(call(rm2, 4, {scene2, out}) == 0);
    const uint32_t holder = cpu.read32(out);
    CHECK(call(holder, 61, {scene2, 0, 0, bits(5)}) == 0); // SetPosition
    CHECK(call(rm2, 5, {out}) == 0);                       // CreateMesh
    const uint32_t square = cpu.read32(out);
    const uint32_t quadFaces = mem(4 * 8);
    const uint32_t quadData[8] = {3, 3, 2, 1, 3, 3, 1, 0};
    for (uint32_t i = 0; i < 8; ++i)
        cpu.write32(quadFaces + 4 * i, quadData[i]);
    CHECK(call(square, 14, {4, 2, 0, quadFaces, out}) == 0); // AddGroup
    const uint32_t corners = mem(36 * 4);
    std::memset(cpu.memory().data() + corners, 0, 36 * 4);
    const float xy[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (uint32_t i = 0; i < 4; ++i) {
        cpu.write32(corners + 36 * i, bits(xy[i][0]));
        cpu.write32(corners + 36 * i + 4, bits(xy[i][1]));
    }
    CHECK(call(square, 15, {0, 0, 4, corners}) == 0);               // SetVertices
    CHECK(call(square, 16, {0, 0xff00ff00u}) == 0);                 // SetGroupColor
    CHECK(call(square, 19, {0, 0x80}) == 0);                        // SetGroupQuality: flat, unlit, solid
    CHECK(call(holder, 18, {square}) == 0);                         // AddVisual
    CHECK(call(rm2, 20, {device, camera, 0, 0, 64, 48, out}) == 0); // CreateViewport
    const uint32_t view = cpu.read32(out);
    CHECK(call(scene2, 49, {0, 0, 0}) == 0); // SetSceneBackgroundRGB: black
    CHECK(call(view, 12, {}) == 0);          // Clear
    CHECK(call(view, 13, {scene2}) == 0);    // Render
    std::memset(cpu.memory().data() + lock, 0, 108);
    cpu.write32(lock, 108);
    CHECK(call(surface, 25, {0, lock, 1, 0}) == 0); // Lock
    const uint32_t pixels = cpu.read32(lock + 36);
    const uint32_t pitch = cpu.read32(lock + 16);
    CHECK(cpu.read16(pixels + 24 * pitch + 32 * 2) == 0x07e0); // the middle: green in 565
    CHECK(cpu.read16(pixels) == 0);                            // a corner: the background
    CHECK(call(surface, 32, {0}) == 0);                        // Unlock
    // Picked in the middle: the square, its frames from the scene down, its
    // group; nothing at a corner.
    CHECK(call(view, 28, {32, 24, out}) == 0); // Pick
    const uint32_t picked = cpu.read32(out);
    CHECK(call(picked, 3, {}) == 1); // GetSize
    const uint32_t pickDesc = mem(20);
    const uint32_t frameArray = mem(4);
    CHECK(call(picked, 4, {0, out, frameArray, pickDesc}) == 0); // GetPick
    CHECK(cpu.read32(out) == square && cpu.read32(pickDesc + 4) == 0);
    const uint32_t path = cpu.read32(frameArray);
    CHECK(call(path, 3, {}) == 2);                                             // GetSize
    CHECK(call(holder, 6, {55}) == 0);                                         // SetAppData
    CHECK(call(path, 4, {1, out}) == 0 && call(cpu.read32(out), 7, {}) == 55); // GetElement, its app data
    CHECK(call(view, 28, {0, 0, out}) == 0 && call(cpu.read32(out), 3, {}) == 0);
    // Points to the screen and back: the square's middle is the viewport's,
    // its right edge to the right (homogeneous: x and y over w).
    const uint32_t h4 = mem(16);
    const uint32_t world = mem(12);
    writeVec(world, 0, 0, 5);
    CHECK(call(view, 20, {h4, world}) == 0); // Transform
    CHECK(near(value(h4) / value(h4 + 12), 32) && near(value(h4 + 4) / value(h4 + 12), 24));
    const float depth = value(h4 + 8) / value(h4 + 12);
    CHECK(depth > 0 && depth < 1);
    writeVec(world, 0, 0, 0);
    CHECK(call(view, 21, {world, h4}) == 0); // InverseTransform
    CHECK(std::fabs(value(world)) < 1e-3f && std::fabs(value(world + 8) - 5) < 1e-3f);
    writeVec(world, 1, 0, 5);
    CHECK(call(view, 20, {h4, world}) == 0 && value(h4) / value(h4 + 12) > 40);

    // Lit by two white lights shining straight at it, and textured mid-grey:
    // the lit colour saturates at white, and the texture stays grey.
    for (uint32_t i = 0; i < 4; ++i) {
        cpu.write32(corners + 36 * i + 20, bits(-1));           // normal: towards the camera
        cpu.write32(corners + 36 * i + 24, bits(xy[i][0] > 0)); // u
        cpu.write32(corners + 36 * i + 28, bits(xy[i][1] > 0)); // v
    }
    CHECK(call(square, 15, {0, 0, 4, corners}) == 0); // SetVertices
    std::memset(cpu.memory().data() + desc, 0, 108);
    cpu.write32(desc, 108);
    cpu.write32(desc + 4, 0x1 | 0x2 | 0x4 | 0x1000);
    cpu.write32(desc + 8, 2);
    cpu.write32(desc + 12, 2);
    cpu.write32(desc + 72, 32);
    cpu.write32(desc + 76, 0x40); // RGB
    cpu.write32(desc + 84, 16);
    cpu.write32(desc + 88, 0xf800);
    cpu.write32(desc + 92, 0x07e0);
    cpu.write32(desc + 96, 0x001f);
    cpu.write32(desc + 104, 0x1000); // TEXTURE
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t greySurface = cpu.read32(out);
    std::memset(cpu.memory().data() + lock, 0, 108);
    cpu.write32(lock, 108);
    CHECK(call(greySurface, 25, {0, lock, 1, 0}) == 0); // Lock
    for (uint32_t y = 0; y < 2; ++y)
        for (uint32_t x = 0; x < 2; ++x)
            cpu.write16(cpu.read32(lock + 36) + y * cpu.read32(lock + 16) + 2 * x, 0x8410);
    CHECK(call(greySurface, 32, {0}) == 0);             // Unlock
    CHECK(call(rm2, 18, {greySurface, out}) == 0);      // CreateTextureFromSurface
    CHECK(call(square, 21, {0, cpu.read32(out)}) == 0); // SetGroupTexture
    CHECK(call(square, 16, {0, 0xffffffffu}) == 0);     // SetGroupColor: white
    CHECK(call(square, 19, {0, 0x80 | 0x8}) == 0);      // flat, lit, solid
    for (int i = 0; i < 2; ++i) {
        CHECK(call(rm2, 12, {3, bits(1), bits(1), bits(1), out}) == 0); // CreateLightRGB, directional
        CHECK(call(camera, 12, {cpu.read32(out)}) == 0);                // AddLight
    }
    CHECK(call(view, 12, {}) == 0 && call(view, 13, {scene2}) == 0); // Clear, Render
    std::memset(cpu.memory().data() + lock, 0, 108);
    cpu.write32(lock, 108);
    CHECK(call(surface, 25, {0, lock, 1, 0}) == 0); // Lock
    const uint16_t lit = cpu.read16(cpu.read32(lock + 36) + 24 * cpu.read32(lock + 16) + 32 * 2);
    CHECK(call(surface, 32, {0}) == 0);            // Unlock
    CHECK((lit >> 11) >= 14 && (lit >> 11) <= 18); // grey, not white

    // Partly out of view, across its right edge (at 2.5 at that depth),
    // it's still drawn; wholly out of it, not.
    auto pixelAt = [&](int x, int y) {
        std::memset(cpu.memory().data() + lock, 0, 108);
        cpu.write32(lock, 108);
        CHECK(call(surface, 25, {0, lock, 1, 0}) == 0); // Lock
        const uint16_t v = cpu.read16(cpu.read32(lock + 36) + uint32_t(y) * cpu.read32(lock + 16) + uint32_t(x) * 2);
        CHECK(call(surface, 32, {0}) == 0); // Unlock
        return v;
    };
    CHECK(call(holder, 61, {scene2, bits(3), 0, bits(5)}) == 0);     // SetPosition: 2 to 4 across
    CHECK(call(view, 12, {}) == 0 && call(view, 13, {scene2}) == 0); // Clear, Render
    CHECK(pixelAt(62, 24) != 0 && pixelAt(32, 24) == 0);
    CHECK(call(holder, 61, {scene2, bits(30), 0, bits(5)}) == 0);
    CHECK(call(view, 12, {}) == 0 && call(view, 13, {scene2}) == 0);
    CHECK(pixelAt(63, 24) == 0);

    // The scene's fog: linear from 1 to 6, the square at 5 a fifth its own
    // green and four fifths the fog's red.
    CHECK(call(holder, 61, {scene2, 0, 0, bits(5)}) == 0);     // SetPosition
    CHECK(call(square, 21, {0, 0}) == 0);                      // SetGroupTexture: none
    CHECK(call(square, 16, {0, 0xff00ff00u}) == 0);            // SetGroupColor: green
    CHECK(call(square, 19, {0, 0x80}) == 0);                   // unlit
    CHECK(call(scene2, 52, {1}) == 0);                         // SetSceneFogEnable
    CHECK(call(scene2, 53, {0xffff0000u}) == 0);               // SetSceneFogColor: red
    CHECK(call(scene2, 54, {0}) == 0);                         // SetSceneFogMode: D3DRMFOG_LINEAR
    CHECK(call(scene2, 55, {bits(1), bits(6), bits(1)}) == 0); // SetSceneFogParams
    CHECK(call(view, 12, {}) == 0 && call(view, 13, {scene2}) == 0);
    const uint16_t fogged = pixelAt(32, 24);
    CHECK((fogged >> 11) >= 23 && (fogged >> 11) <= 27);             // red: 0.8 of 31
    CHECK(((fogged >> 5) & 63) >= 10 && ((fogged >> 5) & 63) <= 15); // green: 0.2 of 63
    CHECK(call(scene2, 52, {0}) == 0);

    // Two half-transparent squares, the near red one added first, the far
    // blue one after (no Z buffer): drawn as they come, the far blends over
    // the near, more blue than red; sorted
    // (D3DRMRENDERMODE_SORTEDTRANSPARENCY), the far is drawn first, the
    // near over it, more red than blue.
    CHECK(call(holder, 61, {scene2, 0, 0, bits(4)}) == 0);
    CHECK(call(square, 16, {0, 0x80ff0000u}) == 0);                                        // red, half
    CHECK(call(square, 3, {0, guid("{a3a80d01-6e12-11cf-ac4a-0000c03825a1}"), out}) == 0); // Clone
    const uint32_t farSquare = cpu.read32(out);
    CHECK(call(farSquare, 16, {0, 0x800000ffu}) == 0); // blue, half
    CHECK(call(rm2, 4, {scene2, out}) == 0);           // CreateFrame
    const uint32_t farHolder = cpu.read32(out);
    CHECK(call(farHolder, 61, {scene2, 0, 0, bits(6)}) == 0);
    CHECK(call(farHolder, 18, {farSquare}) == 0); // AddVisual
    CHECK(call(device, 36, {1}) == 0);            // SetRenderMode: blended
    CHECK(call(view, 12, {}) == 0 && call(view, 13, {scene2}) == 0);
    const uint16_t asAdded = pixelAt(32, 24);
    CHECK((asAdded & 0x1f) >= 14 && (asAdded >> 11) >= 6 && (asAdded >> 11) <= 9);
    CHECK(call(device, 36, {1 | 2}) == 0); // blended and sorted
    CHECK(call(view, 12, {}) == 0 && call(view, 13, {scene2}) == 0);
    const uint16_t both = pixelAt(32, 24);
    CHECK((both & 0x1f) >= 6 && (both & 0x1f) <= 9 && (both >> 11) >= 14 && (both >> 11) <= 17);

    // Lighting as Retained Mode's: a grey square lit by one light at a time
    // in a scene of its own, its front facing the camera.
    CHECK(call(device, 36, {1}) == 0); // blended, not sorted
    CHECK(call(rm2, 4, {0, out}) == 0);
    const uint32_t scene3 = cpu.read32(out);
    CHECK(call(rm2, 4, {scene3, out}) == 0);
    const uint32_t camera3 = cpu.read32(out);
    CHECK(call(rm2, 4, {scene3, out}) == 0);
    const uint32_t litHolder = cpu.read32(out);
    CHECK(call(litHolder, 61, {scene3, 0, 0, bits(5)}) == 0);
    CHECK(call(square, 3, {0, guid("{a3a80d01-6e12-11cf-ac4a-0000c03825a1}"), out}) == 0); // Clone
    const uint32_t litSquare = cpu.read32(out);
    CHECK(call(litSquare, 16, {0, 0xff404040u}) == 0); // a quarter grey
    CHECK(call(litSquare, 19, {0, 0x88}) == 0);        // flat, lit, solid
    CHECK(call(litHolder, 18, {litSquare}) == 0);
    CHECK(call(rm2, 20, {device, camera3, 0, 0, 64, 48, out}) == 0); // CreateViewport
    const uint32_t view3 = cpu.read32(out);
    CHECK(call(scene3, 49, {0, 0, 0}) == 0); // black behind
    auto litMiddle = [&](uint32_t lightFrame, uint32_t type, auto setUp) {
        CHECK(call(rm2, 12, {type, bits(1), bits(1), bits(1), out}) == 0); // CreateLightRGB
        const uint32_t light = cpu.read32(out);
        setUp(light);
        CHECK(call(lightFrame, 12, {light}) == 0); // AddLight
        CHECK(call(view3, 12, {}) == 0 && call(view3, 13, {scene3}) == 0);
        CHECK(call(lightFrame, 39, {light}) == 0); // DeleteLight
        return pixelAt(32, 24) >> 11;              // red, of 31
    };
    // A point light at the camera, 5 away: its range (1) doesn't cut it
    // off, a spotlight's alone; a constant attenuation of a quarter doesn't
    // make it four times as bright.
    CHECK(litMiddle(camera3, 1, [&](uint32_t l) { CHECK(call(l, 14, {bits(1)}) == 0); }) >= 7); // SetRange
    const uint32_t attenuated = litMiddle(camera3, 1, [&](uint32_t l) {
        CHECK(call(l, 17, {bits(0.25f)}) == 0); // SetConstantAttenuation
    });
    CHECK(attenuated >= 7 && attenuated <= 9);
    // Behind the square (10 away), facing the way it does: a directional
    // light shines on its front; a parallel point light, from where it is,
    // on its back.
    CHECK(call(rm2, 4, {scene3, out}) == 0);
    const uint32_t behind = cpu.read32(out);
    CHECK(call(behind, 61, {scene3, 0, 0, bits(10)}) == 0);
    CHECK(litMiddle(behind, 3, [](uint32_t) {}) >= 7);
    CHECK(litMiddle(behind, 4, [](uint32_t) {}) == 0);
    // Just in front of its middle, Gouraud shaded: a point light reaches its
    // corners at a slant, dark; a parallel point light one way across it,
    // straight on, bright.
    CHECK(call(litSquare, 19, {0, 0x89}) == 0);
    CHECK(call(behind, 61, {scene3, 0, 0, bits(4.9f)}) == 0);
    CHECK(litMiddle(behind, 1, [](uint32_t) {}) <= 2);
    CHECK(litMiddle(behind, 4, [](uint32_t) {}) >= 7);

    // Where a group's colour comes from (D3DRMMATERIALMODE): its frame's
    // (FROMFRAME, blue); its frame's parent's (FROMPARENT, the scene's,
    // FROMFRAME, green); its own (FROMMESH, the default: grey).
    CHECK(call(litSquare, 19, {0, 0x80}) == 0); // unlit
    auto drawn = [&] {
        CHECK(call(view3, 12, {}) == 0 && call(view3, 13, {scene3}) == 0);
        return pixelAt(32, 24);
    };
    CHECK(call(litHolder, 22, {}) == 0);              // GetMaterialMode: FROMMESH
    CHECK(call(litHolder, 59, {2}) == 0);             // SetMaterialMode: FROMFRAME
    CHECK(call(litHolder, 57, {0, 0, bits(1)}) == 0); // SetColorRGB: blue
    CHECK(drawn() == 0x001f);
    CHECK(call(scene3, 59, {2}) == 0 && call(scene3, 57, {0, bits(1), 0}) == 0); // green
    CHECK(call(litHolder, 59, {1}) == 0);                                        // FROMPARENT
    CHECK(drawn() == 0x07e0);
    CHECK(call(litHolder, 59, {0}) == 0 && call(scene3, 59, {0}) == 0); // FROMMESH
    CHECK(drawn() == 0x4208);                                           // its own quarter grey
    // A frame's texture, on a group with none of its own: the grey one,
    // times the group's white.
    CHECK(call(rm2, 18, {greySurface, out}) == 0); // CreateTextureFromSurface
    const uint32_t greyTexture = cpu.read32(out);
    CHECK(call(litSquare, 16, {0, 0xffffffffu}) == 0);
    CHECK(call(litHolder, 64, {greyTexture}) == 0); // SetTexture
    CHECK(drawn() == 0x8410);
    CHECK(call(litHolder, 28, {out}) == 0 && cpu.read32(out) != 0); // GetTexture

    // A decal: a texture of two texels, black then red, as a visual, its
    // origin (its top-left corner) at its frame's position in the middle;
    // 2 by 2 units at a depth of 5, 19.2 pixels across; black, the
    // transparent colour, left out, the blue behind showing.
    CHECK(call(litHolder, 41, {litSquare}) == 0);  // DeleteVisual
    CHECK(call(scene3, 49, {0, 0, bits(1)}) == 0); // blue behind
    std::memset(cpu.memory().data() + desc, 0, 108);
    cpu.write32(desc, 108);
    cpu.write32(desc + 4, 0x1 | 0x2 | 0x4 | 0x1000);
    cpu.write32(desc + 8, 1);
    cpu.write32(desc + 12, 2);
    cpu.write32(desc + 72, 32);
    cpu.write32(desc + 76, 0x40); // RGB
    cpu.write32(desc + 84, 16);
    cpu.write32(desc + 88, 0xf800);
    cpu.write32(desc + 92, 0x07e0);
    cpu.write32(desc + 96, 0x001f);
    cpu.write32(desc + 104, 0x1000); // TEXTURE
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t decalSurface = cpu.read32(out);
    std::memset(cpu.memory().data() + lock, 0, 108);
    cpu.write32(lock, 108);
    CHECK(call(decalSurface, 25, {0, lock, 1, 0}) == 0); // Lock
    cpu.write16(cpu.read32(lock + 36), 0x0000);
    cpu.write16(cpu.read32(lock + 36) + 2, 0xf800);
    CHECK(call(decalSurface, 32, {0}) == 0); // Unlock
    CHECK(call(rm2, 18, {decalSurface, out}) == 0);
    const uint32_t decal = cpu.read32(out);
    CHECK(call(decal, 17, {bits(2), bits(2)}) == 0);               // SetDecalSize
    CHECK(call(decal, 20, {1}) == 0);                              // SetDecalTransparency
    CHECK(call(decal, 22, {out, out}) == 0 && value(out) == 2.0f); // GetDecalSize
    CHECK(call(litHolder, 18, {decal}) == 0);                      // AddVisual
    CHECK(call(view3, 12, {}) == 0 && call(view3, 13, {scene3}) == 0);
    CHECK(pixelAt(46, 30) == 0xf800); // the red half
    CHECK(pixelAt(36, 30) == 0x001f); // the black half, left out
    CHECK(pixelAt(28, 30) == 0x001f); // left of its origin: nothing
}

static void testDirectX() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    x86::DirectX dx(process);
    dx.modes.push_back({64, 48, 16});
    uint32_t r = 0;
    auto mem = [&](uint32_t size) { return process.memory().alloc(size); };
    auto guid = [&](const char *g) {
        const uint32_t a = mem(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    // Method `index` of the interface at `self`.
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        const bool ok = !cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r);
        CHECK(ok);
        return r;
    };
    auto bits = [](float f) {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        return v;
    };
    const uint32_t out = mem(4);
    CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreateEx"),
                    {0, out, guid("{15e65ec0-3b9c-11d2-b92f-00609797ea5b}"), 0}, r) &&
          r == 0);
    const uint32_t dd = cpu.read32(out);
    // Direct3D 1's devices, as DirectX 5 programs list them: software, then
    // hardware, a description each for hardware and for software.
    CHECK(call(dd, 0, {guid("{3bba0080-2421-11cf-a31a-00aa00b93356}"), out}) == 0);
    const uint32_t d3d1 = cpu.read32(out);
    std::vector<uint32_t> colorModels; // the hardware description's, for each device
    const uint32_t listed = cpu.addNative("test!EnumDevices", [&](x86::Cpu &c) {
        CHECK(c.read32(c.arg(3)) == 204 && c.read32(c.arg(4) + 8) == 2); // sizes; software always RGB
        colorModels.push_back(c.read32(c.arg(3) + 8));
        c.reg[x86::Cpu::EAX] = 1; // D3DENUMRET_OK
        return 24u;
    });
    CHECK(call(d3d1, 4, {listed, 0}) == 0);
    CHECK((colorModels == std::vector<uint32_t>{0, 2}));
    call(d3d1, 2, {});                            // Release: the DirectDraw object stays
    CHECK(call(dd, 20, {0, 0x11}) == 0);          // SetCooperativeLevel: exclusive, fullscreen
    CHECK(call(dd, 21, {64, 48, 16, 0, 0}) == 0); // SetDisplayMode
    CHECK(call(dd, 21, {65, 48, 16, 0, 0}) != 0); // a mode not offered
    // A flipping primary with one back buffer.
    const uint32_t desc = mem(124);
    auto clearDesc = [&] {
        std::memset(cpu.memory().data() + desc, 0, 124);
        cpu.write32(desc, 124);
    };
    clearDesc();
    cpu.write32(desc + 4, 0x1 | 0x20); // CAPS, BACKBUFFERCOUNT
    cpu.write32(desc + 20, 1);
    cpu.write32(desc + 104, 0x200 | 0x10 | 0x8 | 0x2000); // PRIMARY, FLIP, COMPLEX, 3DDEVICE
    CHECK(call(dd, 6, {desc, out, 0}) == 0);              // CreateSurface
    const uint32_t primary = cpu.read32(out);
    const uint32_t caps = mem(16);
    cpu.write32(caps, 0x4);                     // BACKBUFFER
    CHECK(call(primary, 12, {caps, out}) == 0); // GetAttachedSurface
    const uint32_t back = cpu.read32(out);
    // GDI text through the back buffer's device context: red on what was
    // there (black), left alone around it.
    CHECK(call(back, 17, {out}) == 0); // GetDC
    const uint32_t dc = cpu.read32(out);
    CHECK(call(back, 17, {out}) != 0); // one at a time
    auto gdi = [&](const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided("GDI32.dll", name), args, r));
        return r;
    };
    const uint32_t text = mem(4);
    cpu.writeString(text, "Hi", 4);
    const uint32_t font = gdi("CreateFontA", {uint32_t(-9), 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    CHECK(gdi("SelectObject", {dc, font}) != 0);
    CHECK(gdi("SetBkMode", {dc, 1}) == 2); // TRANSPARENT, from OPAQUE
    CHECK(gdi("SetTextColor", {dc, 0x0000ff}) == 0);
    CHECK(gdi("TextOutA", {dc, 2, 3, text, 2}) == 1);
    const uint32_t extent = mem(8);
    CHECK(gdi("GetTextExtentPoint32A", {dc, text, 2, extent}) == 1 && cpu.read32(extent) == 12 &&
          cpu.read32(extent + 4) == 11);
    CHECK(call(back, 26, {dc}) == 0); // ReleaseDC
    const uint32_t lockDesc = mem(124);
    cpu.write32(lockDesc, 124);
    CHECK(call(back, 25, {0, lockDesc, 1, 0}) == 0); // Lock
    {
        const uint32_t pixels = cpu.read32(lockDesc + 36);
        const uint32_t pitch = cpu.read32(lockDesc + 16);
        int red = 0;
        int other = 0;
        for (uint32_t y = 0; y < 20; ++y)
            for (uint32_t x = 0; x < 20; ++x) {
                const uint16_t v = cpu.read16(pixels + y * pitch + 2 * x);
                const bool inside = x >= 2 && x < 14 && y >= 3 && y < 14;
                red += v == 0xf800 && inside;
                other += v != 0 && (v != 0xf800 || !inside);
            }
        CHECK(red > 10 && other == 0);
    }
    CHECK(call(back, 32, {0}) == 0); // Unlock
    gdi("DeleteObject", {font});
    // A 16-bit Z buffer, attached.
    clearDesc();
    cpu.write32(desc + 4, 0x1 | 0x2 | 0x4 | 0x40); // CAPS, HEIGHT, WIDTH, ZBUFFERBITDEPTH
    cpu.write32(desc + 8, 48);
    cpu.write32(desc + 12, 64);
    cpu.write32(desc + 104, 0x20000); // ZBUFFER
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    CHECK(call(back, 3, {cpu.read32(out)}) == 0); // AddAttachedSurface
    // Direct3D, from the DirectDraw object, and a device on the back buffer.
    CHECK(call(dd, 0, {guid("{f5049e77-4861-11d2-a407-00a0c90629a8}"), out}) == 0);
    const uint32_t d3d = cpu.read32(out);
    cpu.fpu.control = 0x027f; // 53 bits, as Windows starts a thread
    CHECK(call(d3d, 4, {guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), back, out}) == 0); // CreateDevice
    const uint32_t device = cpu.read32(out);
    CHECK(cpu.fpu.control == 0x007f); // Direct3D leaves it in single precision

    // Clear to blue, then a red-green-blue triangle (screen coordinates).
    CHECK(call(device, 10, {0, 0, 3, 0xff0000ffu, bits(1.0f), 0}) == 0); // Clear target and Z
    CHECK(call(device, 20, {22, 1}) == 0);                               // CULLMODE: none
    const uint32_t verts = mem(4 * 28);
    auto vertex = [&](uint32_t i, float x, float y, float z, uint32_t color, float u = 0, float v = 0) {
        const uint32_t p = verts + i * 28; // XYZRHW, DIFFUSE, TEX1
        cpu.write32(p, bits(x));
        cpu.write32(p + 4, bits(y));
        cpu.write32(p + 8, bits(z));
        cpu.write32(p + 12, bits(1.0f));
        cpu.write32(p + 16, color);
        cpu.write32(p + 20, bits(u));
        cpu.write32(p + 24, bits(v));
    };
    const uint32_t fvf = 0x4 | 0x40 | 0x100;
    vertex(0, 0, 0, 0.5f, 0xffff0000u);
    vertex(1, 32, 0, 0.5f, 0xffff0000u);
    vertex(2, 0, 32, 0.5f, 0xffff0000u);
    CHECK(call(device, 37, {0, 1, 2}) == 0);             // stage 0 COLOROP: SELECTARG1
    CHECK(call(device, 37, {0, 2, 0}) == 0);             // COLORARG1: diffuse
    CHECK(call(device, 25, {4, fvf, verts, 3, 0}) == 0); // DrawPrimitive: a triangle list
    // A farther green triangle over it is hidden by the depth test.
    vertex(0, 0, 0, 0.9f, 0xff00ff00u);
    vertex(1, 32, 0, 0.9f, 0xff00ff00u);
    vertex(2, 0, 32, 0.9f, 0xff00ff00u);
    CHECK(call(device, 25, {4, fvf, verts, 3, 0}) == 0);
    // A textured quad (2x2 texels, point sampled) at the bottom right.
    clearDesc();
    cpu.write32(desc + 4, 0x1 | 0x2 | 0x4 | 0x1000);
    cpu.write32(desc + 8, 2);
    cpu.write32(desc + 12, 2);
    cpu.write32(desc + 72, 32);
    cpu.write32(desc + 76, 0x40); // RGB
    cpu.write32(desc + 84, 16);
    cpu.write32(desc + 88, 0xf800);
    cpu.write32(desc + 92, 0x07e0);
    cpu.write32(desc + 96, 0x001f);
    cpu.write32(desc + 104, 0x1000); // TEXTURE
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t texture = cpu.read32(out);
    CHECK(call(texture, 25, {0, desc, 1, 0}) == 0); // Lock
    const uint32_t texels = cpu.read32(desc + 36);
    const uint32_t pitch = cpu.read32(desc + 16);
    cpu.write16(texels, 0xffff);                // white
    cpu.write16(texels + 2, 0xf800);            // red
    cpu.write16(texels + pitch, 0x07e0);        // green
    cpu.write16(texels + pitch + 2, 0x0000);    // black
    CHECK(call(texture, 32, {0}) == 0);         // Unlock
    CHECK(call(device, 35, {0, texture}) == 0); // SetTexture
    CHECK(call(device, 37, {0, 1, 4}) == 0);    // COLOROP: MODULATE
    CHECK(call(device, 37, {0, 2, 2}) == 0);    // COLORARG1: texture
    CHECK(call(device, 37, {0, 3, 0}) == 0);    // COLORARG2: diffuse
    vertex(0, 40, 24, 0.5f, 0xffffffffu, 0, 0);
    vertex(1, 64, 24, 0.5f, 0xffffffffu, 1, 0);
    vertex(2, 40, 48, 0.5f, 0xffffffffu, 0, 1);
    vertex(3, 64, 48, 0.5f, 0xffffffffu, 1, 1);
    CHECK(call(device, 25, {5, fvf, verts, 4, 0}) == 0); // a strip
    // Flat shaded, a triangle whose first (red) corner is off the screen's
    // left is still red where it shows, however it's clipped. Not
    // transformed (clip space, the transforms being the identity), unlit.
    const uint32_t flatVerts = mem(3 * 16);
    const float flatXy[3][2] = {{-3.0f, -0.5f}, {-0.5f, -0.3f}, {-0.5f, -0.9f}};
    const uint32_t flatColors[3] = {0xffff0000u, 0xff00ff00u, 0xff0000ffu};
    for (uint32_t i = 0; i < 3; ++i) {
        cpu.write32(flatVerts + 16 * i, bits(flatXy[i][0]));
        cpu.write32(flatVerts + 16 * i + 4, bits(flatXy[i][1]));
        cpu.write32(flatVerts + 16 * i + 8, bits(0.5f));
        cpu.write32(flatVerts + 16 * i + 12, flatColors[i]);
    }
    CHECK(call(device, 35, {0, 0}) == 0);                           // SetTexture: none
    CHECK(call(device, 37, {0, 1, 2}) == 0);                        // COLOROP: SELECTARG1
    CHECK(call(device, 37, {0, 2, 0}) == 0);                        // COLORARG1: diffuse
    CHECK(call(device, 20, {137, 0}) == 0);                         // LIGHTING: off
    CHECK(call(device, 20, {9, 1}) == 0);                           // SHADEMODE: flat
    CHECK(call(device, 25, {4, 0x2 | 0x40, flatVerts, 3, 0}) == 0); // XYZ | DIFFUSE
    CHECK(call(device, 20, {9, 2}) == 0);                           // SHADEMODE: Gouraud again
    CHECK(call(device, 35, {0, texture}) == 0);                     // the texture again,
    CHECK(call(device, 37, {0, 1, 4}) == 0);                        // modulated
    CHECK(call(device, 37, {0, 2, 2}) == 0);
    // GDI on a surface's device context (GetDC): a red "I" in a font 9 high,
    // transparent behind, its size measured; a 2x2 bitmap of 24 bits,
    // bottom-up, stretched twice its size. In 565 once let go (ReleaseDC).
    clearDesc();
    cpu.write32(desc + 4, 0x1 | 0x2 | 0x4 | 0x1000);
    cpu.write32(desc + 8, 16);
    cpu.write32(desc + 12, 32);
    cpu.write32(desc + 72, 32);
    cpu.write32(desc + 76, 0x40); // RGB
    cpu.write32(desc + 84, 16);
    cpu.write32(desc + 88, 0xf800);
    cpu.write32(desc + 92, 0x07e0);
    cpu.write32(desc + 96, 0x001f);
    cpu.write32(desc + 104, 0x40); // OFFSCREENPLAIN
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t canvas = cpu.read32(out);
    CHECK(call(canvas, 17, {out}) == 0); // GetDC
    const uint32_t hdc = cpu.read32(out);
    const uint32_t small = gdi("CreateFontA", {uint32_t(-9), 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    CHECK(small != 0);
    gdi("SelectObject", {hdc, small});
    CHECK(gdi("SetTextColor", {hdc, 0x0000ff}) == 0); // was black; red as COLORREF
    CHECK(gdi("SetBkMode", {hdc, 1}) == 2);           // TRANSPARENT; was OPAQUE
    const uint32_t textAt = mem(4);
    const uint32_t size = mem(8);
    cpu.writeString(textAt, "I", 4);
    CHECK(gdi("GetTextExtentPoint32A", {hdc, textAt, 1, size}) == 1 && cpu.read32(size) == 6 &&
          cpu.read32(size + 4) == 11);
    CHECK(gdi("ExtTextOutA", {hdc, 0, 0, 0, 0, textAt, 1, 0}) == 1);
    const uint32_t dib = mem(16);
    const uint32_t info = mem(40);
    std::memset(cpu.memory().data() + info, 0, 40);
    cpu.write32(info, 40);
    cpu.write32(info + 4, 2);
    cpu.write32(info + 8, 2); // bottom-up
    cpu.write16(info + 12, 1);
    cpu.write16(info + 14, 24);
    const uint8_t rows[16] = {0, 255, 0,   255, 0,   0,   0, 0,  // bottom: green, blue (B, G, R), padding
                              0, 0,   255, 255, 255, 255, 0, 0}; // top: red, white
    for (uint32_t i = 0; i < 16; ++i)
        cpu.write8(dib + i, rows[i]);
    CHECK(gdi("StretchDIBits", {hdc, 20, 0, 4, 4, 0, 0, 2, 2, dib, info, 0, 0xcc0020}) == 2);
    CHECK(call(canvas, 26, {hdc}) == 0); // ReleaseDC
    std::memset(cpu.memory().data() + desc, 0, 124);
    cpu.write32(desc, 124);
    CHECK(call(canvas, 25, {0, desc, 1, 0}) == 0); // Lock
    const uint32_t canvasPixels = cpu.read32(desc + 36);
    const uint32_t canvasPitch = cpu.read32(desc + 16);
    auto canvasAt = [&](int x, int y) {
        return cpu.read16(canvasPixels + uint32_t(y) * canvasPitch + uint32_t(x) * 2);
    };
    bool red = false;
    for (int y = 0; y < 11; ++y)
        for (int x = 0; x < 6; ++x)
            red = red || canvasAt(x, y) == 0xf800;
    CHECK(red && canvasAt(5, 10) == 0); // the "I" drawn; nothing behind it
    CHECK(canvasAt(20, 0) == 0xf800 && canvasAt(23, 1) == 0xffff && canvasAt(21, 3) == 0x07e0 &&
          canvasAt(23, 3) == 0x001f);
    CHECK(call(canvas, 32, {0}) == 0);     // Unlock
    CHECK(call(primary, 11, {0, 1}) == 0); // Flip

    const x86::DirectX::Frame &f = dx.frame();
    CHECK(f.width == 64 && f.height == 48 && f.number == 1);
    auto at = [&](int x, int y) { return f.pixels[size_t(y * f.width + x)] & 0xffffff; };
    CHECK(at(5, 5) == 0xff0000);   // the near triangle
    CHECK(at(40, 5) == 0x0000ff);  // the clear colour
    CHECK(at(31, 31) == 0x0000ff); // past the hypotenuse
    CHECK(at(45, 28) == 0xffffff && at(58, 28) == 0xff0000 && at(45, 44) == 0x00ff00 && at(58, 44) == 0x000000);
    CHECK(at(10, 38) == 0xff0000 && at(2, 38) == 0xff0000); // the flat triangle, clipped
    // The display's gamma ramp (IDirectDrawGammaControl, from the primary):
    // red turned upside down, shown from then on.
    CHECK(call(primary, 0, {guid("{69c11c3e-b46b-11d1-ad7a-00c04fc29b4e}"), out}) == 0);
    const uint32_t gamma = cpu.read32(out);
    const uint32_t ramp = mem(1536);
    for (uint32_t i = 0; i < 768; ++i)
        cpu.write16(ramp + 2 * i, uint16_t((i < 256 ? 255 - i : i % 256) * 257));
    CHECK(call(gamma, 4, {0, ramp}) == 0);                                   // SetGammaRamp
    CHECK(call(primary, 11, {0, 1}) == 0 && call(primary, 11, {0, 1}) == 0); // the drawing shown again
    CHECK(at(5, 5) == 0x000000 && at(40, 5) == 0xff00ff);
    const uint32_t read = mem(1536);
    CHECK(call(gamma, 3, {0, read}) == 0 && cpu.read16(read) == 0xffff && cpu.read16(read + 512) == 0); // GetGammaRamp
    for (uint32_t i = 0; i < 768; ++i)
        cpu.write16(ramp + 2 * i, uint16_t((i % 256) * 257));
    CHECK(call(gamma, 4, {0, ramp}) == 0);
    call(gamma, 2, {}); // Release: the primary keeps its other references
    // Shown a flip late: a flip shows the frame before, its drawing done;
    // the frame just flipped shows at the next.
    dx.presentLate = true;
    const uint64_t shown = f.number;
    CHECK(call(device, 10, {0, 0, 1, 0xff00ff00u, bits(1.0f), 0}) == 0); // Clear to green
    CHECK(call(primary, 11, {0, 1}) == 0);
    CHECK(f.number == shown); // the first late flip has nothing before it to show
    CHECK(call(device, 10, {0, 0, 1, 0xffffff00u, bits(1.0f), 0}) == 0); // yellow
    CHECK(call(primary, 11, {0, 1}) == 0);
    CHECK(f.number == shown + 1 && at(40, 5) == 0x00ff00); // the green one
    CHECK(call(primary, 11, {0, 1}) == 0);
    CHECK(f.number == shown + 2 && at(40, 5) == 0xffff00);
    // A blt to the primary from the back buffer the device draws to,
    // late: each blt shows the frame before, copied in turn with the
    // draws; the back buffer drawn again meanwhile doesn't change it.
    CHECK(call(device, 10, {0, 0, 1, 0xffff0000u, bits(1.0f), 0}) == 0); // red
    CHECK(call(primary, 5, {0, back, 0, 0, 0}) == 0);                    // Blt
    CHECK(f.number == shown + 3 && at(40, 5) == 0x00ff00);               // the front buffer as the last flip left it
    CHECK(call(device, 10, {0, 0, 1, 0xff00ffffu, bits(1.0f), 0}) == 0); // cyan
    CHECK(call(primary, 5, {0, back, 0, 0, 0}) == 0);
    CHECK(f.number == shown + 4 && at(40, 5) == 0xff0000);               // the red frame
    CHECK(call(device, 10, {0, 0, 1, 0xffffffffu, bits(1.0f), 0}) == 0); // white, not blted
    CHECK(call(primary, 5, {0, back, 0, 0, 0}) == 0);
    CHECK(f.number == shown + 5 && at(40, 5) == 0x00ffff); // the cyan one
    dx.presentLate = false;
    // Drawing by rows on several threads draws the same as on one:
    // overlapping triangles, depth tested, bilinear, blended.
    CHECK(call(device, 37, {0, 16, 2}) == 0); // MAGFILTER: linear
    CHECK(call(device, 20, {27, 1}) == 0);    // ALPHABLENDENABLE
    CHECK(call(device, 20, {19, 5}) == 0);    // SRCBLEND: SRCALPHA
    CHECK(call(device, 20, {20, 6}) == 0);    // DESTBLEND: INVSRCALPHA
    auto scene = [&](x86::DirectX::DrawThreads threads) {
        dx.drawThreads = threads;
        CHECK(call(device, 10, {0, 0, 3, 0xff202020u, bits(1.0f), 0}) == 0);
        uint32_t seed = 7;
        auto next = [&] { return (seed = seed * 1103515245u + 12345u) >> 8; };
        auto randomVertices = [&] {
            for (uint32_t i = 0; i < 3; ++i) {
                const float v = float(next() % 300) / 100;
                const float u = float(next() % 300) / 100;
                const uint32_t colour = next() | 0x40000000u;
                const float z = float(next() % 1000) / 1000;
                const float y = float(next() % 700) / 10 - 11;
                const float x = float(next() % 900) / 10 - 13;
                vertex(i, x, y, z, colour, u, v);
            }
        };
        for (int t = 0; t < 30; ++t) {
            randomVertices();
            CHECK(call(device, 25, {4, fvf, verts, 3, 0}) == 0);
        }
        // Between draws, a fill and a copy keyed by a colour (the texture's
        // white left out), then more triangles over them: on the GPU, in
        // their turn with the draws.
        const uint32_t rect = mem(16);
        const uint32_t fx = mem(100);
        auto setRect = [&](int l, int t, int r, int b) {
            cpu.write32(rect, uint32_t(l)), cpu.write32(rect + 4, uint32_t(t));
            cpu.write32(rect + 8, uint32_t(r)), cpu.write32(rect + 12, uint32_t(b));
        };
        cpu.write32(fx, 100);
        cpu.write32(fx + 80, 0x001f); // blue
        setRect(8, 8, 24, 20);
        CHECK(call(back, 5, {rect, 0, 0, 0x400, fx}) == 0); // Blt: COLORFILL
        cpu.write32(fx + 92, 0xffff), cpu.write32(fx + 96, 0xffff);
        setRect(40, 30, 42, 32);
        CHECK(call(back, 5, {rect, texture, 0, 0x10000, fx}) == 0); // Blt: KEYSRCOVERRIDE
        for (int t = 0; t < 5; ++t) {
            randomVertices();
            CHECK(call(device, 25, {4, fvf, verts, 3, 0}) == 0);
        }
        CHECK(call(back, 25, {0, desc, 1, 0}) == 0); // Lock
        const uint32_t pixels = cpu.read32(desc + 36);
        const uint32_t rowBytes = cpu.read32(desc + 16);
        std::vector<uint8_t> image(cpu.memory().begin() + pixels, cpu.memory().begin() + pixels + rowBytes * 48);
        CHECK(call(back, 32, {0}) == 0);
        return image;
    };
    const std::vector<uint8_t> one = scene(x86::DirectX::DrawThreads::kOne);
    CHECK(scene(x86::DirectX::DrawThreads::kAlways) == one);
    CHECK(std::adjacent_find(one.begin(), one.end(), std::not_equal_to<>()) != one.end()); // something was drawn
    // The same on every processor: four pixels at once with SSE2, else one
    // at a time. Then unfiltered, and see-through.
    auto drawnAs = [](const std::vector<uint8_t> &image, const char *expected) {
        const std::string hash = test::Hash().bytes(image).hex();
        if (hash != expected)
            test::fail("the triangles' picture is " + hash + ", not " + expected);
    };
    drawnAs(one, "beb40e14b84fbed1");
    CHECK(call(device, 37, {0, 16, 1}) == 0); // MAGFILTER: point
    drawnAs(scene(x86::DirectX::DrawThreads::kOne), "307908265e479c27");
    CHECK(call(device, 37, {0, 5, 0}) == 0); // ALPHAARG1: the corners', so blended
    drawnAs(scene(x86::DirectX::DrawThreads::kOne), "5b701c7ef7109522");
    CHECK(call(device, 37, {0, 5, 2}) == 0);
    CHECK(call(device, 37, {0, 16, 2}) == 0);
    // On the GPU (where there's one: else on one thread), the same but for
    // a little rounding: the values' planes are worked out at each pixel,
    // not stepped along the row. 565 pixels, each channel a step at most.
    reluva::gfx::setComputeFactory(reluva::makeSdlCompute);
    const std::vector<uint8_t> gpu = scene(x86::DirectX::DrawThreads::kGpu);
    reluva::gfx::setComputeFactory(nullptr);
    CHECK(gpu.size() == one.size());
    int differ = 0;
    int far = 0;
    for (size_t i = 0; i + 1 < std::min(gpu.size(), one.size()); i += 2) {
        const int p = one[i] | one[i + 1] << 8;
        const int q = gpu[i] | gpu[i + 1] << 8;
        if (p == q)
            continue;
        ++differ;
        if (std::abs((p >> 11) - (q >> 11)) > 1 || std::abs((p >> 5 & 63) - (q >> 5 & 63)) > 1 ||
            std::abs((p & 31) - (q & 31)) > 1)
            ++far;
    }
    std::printf("dx gpu: %d of %zu pixels differ, %d by more than a step\n", differ, one.size() / 2, far);
    CHECK(far == 0);
    // The scene kept for the engine instead of drawn (SceneCapture::kInstead):
    // its Z clear and its triangle as given, the buffer showing it through
    // under the triangle, and 2D drawn after it on top.
    dx.drawThreads = x86::DirectX::DrawThreads::kOne;
    dx.sceneCapture = x86::DirectX::SceneCapture::kInstead;
    CHECK(call(device, 20, {27, 0}) == 0);                               // ALPHABLENDENABLE off
    CHECK(call(device, 10, {0, 0, 2, 0xff000000u, bits(1.0f), 0}) == 0); // Clear Z
    vertex(0, 0, 0, 0.25f, 0xffff0000u, 0, 0);
    vertex(1, 32, 0, 0.25f, 0xffff0000u, 1, 0);
    vertex(2, 0, 32, 0.25f, 0xffff0000u, 0, 1);
    CHECK(call(device, 25, {4, fvf, verts, 3, 0}) == 0);
    const uint32_t fx = mem(100);
    cpu.write32(fx, 100);
    cpu.write32(fx + 80, 0xffff); // white
    const uint32_t box = mem(16);
    cpu.write32(box, 2), cpu.write32(box + 4, 2), cpu.write32(box + 8, 6), cpu.write32(box + 12, 6);
    CHECK(call(back, 5, {box, 0, 0, 0x400, fx}) == 0); // Blt: a colour fill
    CHECK(call(primary, 11, {0, 1}) == 0);             // Flip
    CHECK(f.scene && f.scene->width == 64 && f.scene->steps.size() == 2);
    if (f.scene && f.scene->steps.size() == 2) {
        const x86::DirectX::Scene::Step &cleared = f.scene->steps[0];
        CHECK(cleared.clearDepth && !cleared.clearColor && cleared.depth == 1.0f);
        const x86::DirectX::Scene::Step &drawn = f.scene->steps[1];
        CHECK(drawn.first == 0 && drawn.count == 3 && drawn.zTest && drawn.colorOp == 4 && drawn.texture &&
              drawn.texture->width == 2 && drawn.linear);
        CHECK(f.scene->vertices.size() == 3 && f.scene->vertices[1].x == 32 && f.scene->vertices[2].y == 32 &&
              f.scene->vertices[0].z == 0.25f && f.scene->vertices[0].diffuse == 0xffff0000u &&
              f.scene->vertices[2].v == 1);
    }
    CHECK(f.pixels[size_t(10 * f.width + 10)] >> 24 == 0);    // the scene, through
    CHECK(f.pixels[size_t(3 * f.width + 3)] == 0xffffffffu);  // the fill, over it
    CHECK(f.pixels[size_t(40 * f.width + 40)] >> 24 == 0xff); // around the triangle, as it was
    CHECK(call(primary, 11, {0, 1}) == 0 && !f.scene);        // nothing drawn since
    dx.sceneCapture = x86::DirectX::SceneCapture::kNone;
    // Release the device and the DirectDraw object's.
    CHECK(call(device, 2, {}) == 0);
}

// Input as the engine passes it on: window messages (with a double click
// for a class that asks for them), key states, the pointer kept within
// ClipCursor's rectangle; and DirectInput's mouse and keyboard, read as a
// state and as a buffer.
static void testInput() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::DirectInput directInput(process);
    uint32_t now = 1000;
    process.milliseconds = [&] { return now; };
    auto fn = [&](const char *dll, const char *name) { return process.provided(dll, name); };
    auto text = [&](const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    };
    uint32_t r = 0;
    const uint32_t proc = cpu.addNative("test!InputProc", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0;
        return 16u;
    });
    const uint32_t wc = process.memory().alloc(40);
    cpu.write32(wc, 0x8); // CS_DBLCLKS
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, text("Game"));
    CHECK(!cpu.call(fn("USER32.dll", "RegisterClassA"), {wc}, r) && r != 0);
    // A popup window (no frame) at 100,50.
    CHECK(!cpu.call(fn("USER32.dll", "CreateWindowExA"),
                    {0, text("Game"), 0, 0x80000000u, 100, 50, 320, 200, 0, 0, 0, 0}, r) &&
          r != 0);
    const uint32_t hwnd = r;
    const uint32_t msg = process.memory().alloc(28);
    auto next = [&]() -> std::array<uint32_t, 4> {
        if (cpu.call(fn("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) || !r)
            return {0, 0, 0, 0};
        return {cpu.read32(msg), cpu.read32(msg + 4), cpu.read32(msg + 8), cpu.read32(msg + 12)};
    };
    process.mouseMoveTo(130, 70);
    CHECK((next() == std::array<uint32_t, 4>{hwnd, 0x200, 0, 30 | 20u << 16}));
    process.mouseButton(0, true);
    CHECK((next() == std::array<uint32_t, 4>{hwnd, 0x201, 1, 30 | 20u << 16}));
    process.mouseButton(0, false);
    CHECK(next()[1] == 0x202);
    now += 200;
    process.mouseButton(0, true); // soon after, in the same place: a double click
    CHECK(next()[1] == 0x203);
    process.mouseButton(0, false);
    now += 1000;
    process.mouseButton(0, true); // too late for one
    CHECK(next()[1] == 0x202 && next()[1] == 0x201);
    process.mouseButton(0, false);
    next();
    process.key(0x41, 0x1e, true); // A
    auto k = next();
    CHECK(k[1] == 0x100 && k[2] == 0x41 && k[3] == (1 | 0x1eu << 16));
    CHECK(!cpu.call(fn("USER32.dll", "GetKeyState"), {0x41}, r) && (r & 0x8000));
    process.key(0x41, 0x1e, false);
    k = next();
    CHECK(k[1] == 0x101 && k[3] == (1 | 0x1eu << 16 | 3u << 30));
    CHECK(!cpu.call(fn("USER32.dll", "GetKeyState"), {0x41}, r) && !(r & 0x8000));
    // ClipCursor keeps the pointer in.
    const uint32_t rc = process.memory().alloc(16);
    for (uint32_t i = 0; i < 4; ++i)
        cpu.write32(rc + 4 * i, i == 0 ? 100 : i == 1 ? 50 : i == 2 ? 420 : 250);
    CHECK(!cpu.call(fn("USER32.dll", "ClipCursor"), {rc}, r) && r == 1);
    process.mouseMoveTo(1000, 0);
    CHECK(process.cursorX == 419 && process.cursorY == 50);
    CHECK(next()[1] == 0x200);
    CHECK(!cpu.call(fn("USER32.dll", "SetCursorPos"), {150, 60}, r) && r == 1);
    CHECK((next() == std::array<uint32_t, 4>{hwnd, 0x200, 0, 50 | 10u << 16}));
    CHECK(!cpu.call(fn("USER32.dll", "SetCursorPos"), {150, 60}, r) && next()[1] == 0);
    CHECK(!cpu.call(fn("USER32.dll", "ClipCursor"), {0}, r));
    process.mouseMoveTo(130, 70);
    while (next()[1]) {}

    CHECK(!cpu.call(fn("USER32.dll", "SetTimer"), {hwnd, 2, 500, 0}, r) && r == 2);
    now += 499;
    CHECK(next()[1] == 0);
    ++now;
    process.postMessage(hwnd, 0x400, 0, 0);
    CHECK(next()[1] == 0x400);
    CHECK((next() == std::array<uint32_t, 4>{hwnd, 0x113, 2, 0}));
    now += 1200;
    CHECK(next()[1] == 0x113 && next()[1] == 0);
    CHECK(!cpu.call(fn("USER32.dll", "KillTimer"), {hwnd, 2}, r) && r == 1);
    now += 500;
    CHECK(next()[1] == 0);

    CHECK(!cpu.call(fn("USER32.dll", "CreatePopupMenu"), {}, r) && r != 0);
    const uint32_t menu = r;
    CHECK(!cpu.call(fn("USER32.dll", "AppendMenuA"), {menu, 0, 42, text("Open")}, r) && r == 1);
    process.selectPopupMenu = [](const std::vector<x86::Win32Process::PopupMenuItem> &items, int x, int y,
                                 uint32_t) -> std::optional<size_t> {
        CHECK(x == 20 && y == 40);
        CHECK(items.size() == 1 && items[0].label == "Open" && items[0].enabled);
        return 0;
    };
    const uint32_t trackMenu = fn("USER32.dll", "TrackPopupMenu");
    CHECK(!cpu.call(trackMenu, {menu, 0x100, 20, 40, 0, hwnd, 0}, r) && r == 42 && next()[1] == 0);
    CHECK(!cpu.call(trackMenu, {menu, 0, 20, 40, 0, hwnd, 0}, r) && r == 1);
    CHECK((next() == std::array<uint32_t, 4>{hwnd, 0x111, 42, 0}));
    CHECK(!cpu.call(fn("USER32.dll", "DestroyMenu"), {menu}, r) && r == 1);

    // DirectInput.
    auto guid = [&](const char *g) {
        const uint32_t a = process.memory().alloc(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        const bool ok = !cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r);
        CHECK(ok);
        return r;
    };
    const uint32_t out = process.memory().alloc(4);
    CHECK(!cpu.call(fn("DINPUT.dll", "DirectInputCreateA"), {0, 0x700, out, 0}, r) && r == 0);
    const uint32_t di = cpu.read32(out);
    CHECK(call(di, 3, {guid("{6f1d2b60-d5a0-11cf-bfc7-444553540000}"), out, 0}) == 0); // CreateDevice: the mouse
    const uint32_t mouse = cpu.read32(out);
    // A mouse format as c_dfDIMouse is: X, Y, Z (LONGs), four buttons (BYTEs).
    const uint32_t objects = process.memory().alloc(7 * 16);
    const uint32_t format = process.memory().alloc(24);
    const uint32_t axisGuids[3] = {guid("{a36d02e0-c9f3-11cf-bfc7-444553540000}"),
                                   guid("{a36d02e1-c9f3-11cf-bfc7-444553540000}"),
                                   guid("{a36d02e2-c9f3-11cf-bfc7-444553540000}")};
    for (uint32_t i = 0; i < 7; ++i) {
        const uint32_t o = objects + 16 * i;
        cpu.write32(o, i < 3 ? axisGuids[i] : 0);
        cpu.write32(o + 4, i < 3 ? 4 * i : 12 + (i - 3));
        cpu.write32(o + 8, i < 3 ? 0x3 | 0xffff00u : 0xc | 0xffff00u | (i > 4 ? 0x80000000u : 0));
    }
    const uint32_t fmt[6] = {24, 16, 2 /* relative axes */, 16, 7, objects};
    for (uint32_t i = 0; i < 6; ++i)
        cpu.write32(format + 4 * i, fmt[i]);
    CHECK(call(mouse, 11, {format}) == 0); // SetDataFormat
    const uint32_t state = process.memory().alloc(256);
    CHECK(call(mouse, 9, {16, state}) == 0x8007000cu); // GetDeviceState before Acquire
    const uint32_t prop = process.memory().alloc(20);
    const uint32_t bufferSize[5] = {20, 16, 0, 0, 8};
    for (uint32_t i = 0; i < 5; ++i)
        cpu.write32(prop + 4 * i, bufferSize[i]);
    CHECK(call(mouse, 6, {1, prop}) == 0); // SetProperty: DIPROP_BUFFERSIZE
    CHECK(call(mouse, 7, {}) == 0);        // Acquire
    // Held by the program once it's acquired exclusively (DISCL_EXCLUSIVE).
    CHECK(!directInput.mouseHeld());
    CHECK(call(mouse, 13, {0, 5}) == 0); // SetCooperativeLevel: exclusive, foreground
    CHECK(directInput.mouseHeld());
    CHECK(call(mouse, 8, {}) == 0 && !directInput.mouseHeld()); // Unacquire
    CHECK(call(mouse, 7, {}) == 0 && directInput.mouseHeld());
    process.mouseMoveTo(140, 65);
    process.mouseButton(1, true);
    CHECK(call(mouse, 9, {16, state}) == 0);
    CHECK(int32_t(cpu.read32(state)) == 10 && int32_t(cpu.read32(state + 4)) == -5 && cpu.read32(state + 8) == 0 &&
          cpu.read8(state + 12) == 0 && cpu.read8(state + 13) == 0x80);
    CHECK(call(mouse, 9, {16, state}) == 0 && cpu.read32(state) == 0); // the movement was read
    // The buffer: X moved, Y moved, button 1 pressed.
    const uint32_t data = process.memory().alloc(8 * 16);
    const uint32_t count = process.memory().alloc(4);
    cpu.write32(count, 8);
    CHECK(call(mouse, 10, {16, data, count, 0}) == 0 && cpu.read32(count) == 3);
    CHECK(cpu.read32(data) == 0 && cpu.read32(data + 4) == 10 && cpu.read32(data + 16) == 4 &&
          int32_t(cpu.read32(data + 20)) == -5 && cpu.read32(data + 32) == 13 && cpu.read32(data + 36) == 0x80);
    process.mouseButton(1, false);

    // The keyboard, with a format of 256 keys by scan code.
    CHECK(call(di, 3, {guid("{6f1d2b61-d5a0-11cf-bfc7-444553540000}"), out, 0}) == 0);
    const uint32_t keyboard = cpu.read32(out);
    const uint32_t keys = process.memory().alloc(256 * 16);
    const uint32_t keyGuid = guid("{55728220-d33c-11cf-bfc7-444553540000}");
    for (uint32_t i = 0; i < 256; ++i) {
        cpu.write32(keys + 16 * i, keyGuid);
        cpu.write32(keys + 16 * i + 4, i);
        cpu.write32(keys + 16 * i + 8, 0x8000000cu | i << 8);
    }
    const uint32_t keyFmt[6] = {24, 16, 0, 256, 256, keys};
    for (uint32_t i = 0; i < 6; ++i)
        cpu.write32(format + 4 * i, keyFmt[i]);
    CHECK(call(keyboard, 11, {format}) == 0);
    CHECK(call(keyboard, 7, {}) == 0);
    process.key(0x41, 0x1e, true);
    CHECK(call(keyboard, 9, {256, state}) == 0 && cpu.read8(state + 0x1e) == 0x80 && cpu.read8(state + 0x1f) == 0);
    process.key(0x41, 0x1e, false);
    CHECK(call(keyboard, 9, {256, state}) == 0 && cpu.read8(state + 0x1e) == 0);
    // An extended key: the up arrow's scan code 0x48 is DIK_UP, 0xc8.
    process.key(0x26, 0x148, true);
    CHECK(call(keyboard, 9, {256, state}) == 0 && cpu.read8(state + 0xc8) == 0x80 && cpu.read8(state + 0x48) == 0);
    process.key(0x26, 0x148, false);
}

// DirectInput 8 as a program reaches it: DirectInput8Create and
// CoCreateInstance, the devices listed by class and type, and a mouse and a
// keyboard read.
static void testInput8() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::DirectInput directInput(process);
    process.milliseconds = [] { return 1234u; };
    CHECK(!process.provided("DINPUT8.dll", "DirectInput8Create"));
    directInput.provideVersion8();
    const uint32_t create = process.provided("DINPUT8.dll", "DirectInput8Create");
    CHECK(create != 0);
    uint32_t r = 0;
    auto guid = [&](const char *g) {
        const uint32_t a = process.memory().alloc(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r));
        return r;
    };
    const uint32_t out = process.memory().alloc(4);
    const uint32_t iidA = guid("{bf798030-483a-4da2-aa99-5d64ed369700}");
    const uint32_t iidW = guid("{bf798031-483a-4da2-aa99-5d64ed369700}");
    const uint32_t iid7 = guid("{9a4cb684-236d-11d3-8e9d-00c04f6844ae}");
    CHECK(!cpu.call(create, {0, 0x900, iidA, out, 0}, r) && r == 0x8007047eu); // a later version's
    CHECK(!cpu.call(create, {0, 0x700, iidA, out, 0}, r) && r == 0x80070481u); // an earlier one's
    CHECK(!cpu.call(create, {0, 0x800, iid7, out, 0}, r) && r == 0x80004002u && !cpu.read32(out));
    CHECK(!cpu.call(create, {0, 0x800, iidA, out, 0}, r) && r == 0);
    const uint32_t di = cpu.read32(out);
    CHECK(call(di, 0, {iid7, out}) == 0x80004002u); // QueryInterface: no older interface
    CHECK(call(di, 0, {iidW, out}) == 0);
    const uint32_t diW = cpu.read32(out);
    CHECK(diW && diW != di);
    const uint32_t clsid = guid("{25e609e4-b259-11cf-bfc7-444553540000}");
    CHECK(!cpu.call(process.provided("ole32.dll", "CoCreateInstance"), {clsid, 0, 1, iidA, out}, r) && r == 0);
    CHECK(call(cpu.read32(out), 7, {0, 0x800}) == 0); // Initialize

    // EnumDevices: each device's type, and its name's first letter.
    std::vector<std::pair<uint32_t, char>> listed;
    const uint32_t callback = cpu.addNative("test!Devices", [&](x86::Cpu &c) {
        CHECK(c.arg(1) == 77);
        listed.emplace_back(c.read32(c.arg(0) + 36), char(c.read8(c.arg(0) + 40)));
        c.reg[x86::Cpu::EAX] = 1;
        return 8u;
    });
    using Listed = std::vector<std::pair<uint32_t, char>>;
    auto list = [&](uint32_t type, uint32_t flags = 1) {
        listed.clear();
        CHECK(call(di, 4, {type, callback, 77, flags}) == 0);
        return listed;
    };
    const std::pair<uint32_t, char> isMouse{0x212, 'M'};
    const std::pair<uint32_t, char> isKeyboard{0x413, 'K'};
    CHECK((list(0) == Listed{isMouse, isKeyboard}));
    CHECK(list(2) == Listed{isMouse} && list(0x12) == Listed{isMouse});       // pointers; mice
    CHECK(list(3) == Listed{isKeyboard} && list(0x13) == Listed{isKeyboard}); // keyboards
    CHECK(list(4).empty() && list(1).empty() && list(0x14).empty());          // game controllers, others, joysticks
    CHECK(list(0, 0x101).empty());                                            // with force feedback

    const uint32_t mouseGuid = guid("{6f1d2b60-d5a0-11cf-bfc7-444553540000}");
    CHECK(call(di, 3, {mouseGuid, out, 0}) == 0);
    const uint32_t mouse = cpu.read32(out);
    CHECK(call(mouse, 0, {guid("{57d7c6bc-2356-11d3-8e9d-00c04f6844ae}"), out}) == 0x80004002u);
    const uint32_t caps = process.memory().alloc(44);
    cpu.write32(caps, 44);
    CHECK(call(mouse, 3, {caps}) == 0 && cpu.read32(caps + 8) == 0x212);
    // GetDeviceInfo through the Unicode interface: names of 16-bit characters.
    CHECK(call(diW, 3, {mouseGuid, out, 0}) == 0);
    const uint32_t info = process.memory().alloc(1104);
    cpu.write32(info, 1100);
    cpu.write32(info + 1100, 0x5a5a5a5au);
    CHECK(call(cpu.read32(out), 15, {info}) == 0 && cpu.read32(info) == 1100);
    CHECK(cpu.read32(info + 40) == ('M' | 'o' << 16) && cpu.read32(info + 560) == ('M' | 'o' << 16));
    CHECK(cpu.read32(info + 1100) == 0x5a5a5a5au);
    cpu.write32(info, 1100);
    CHECK(call(cpu.read32(out), 15, {(16u << 20) - 8}) == 0x80070057u); // no room for one

    // Movement into a buffer of DirectX 8's DIDEVICEOBJECTDATA, 20 bytes each.
    const uint32_t objects = process.memory().alloc(3 * 16);
    const uint32_t format = process.memory().alloc(24);
    for (uint32_t i = 0; i < 3; ++i) {
        cpu.write32(objects + 16 * i, 0);
        cpu.write32(objects + 16 * i + 4, 4 * i);
        cpu.write32(objects + 16 * i + 8, 0x3 | 0xffff00u);
        cpu.write32(objects + 16 * i + 12, 0);
    }
    const uint32_t axes[6] = {24, 16, 2, 12, 3, objects};
    for (uint32_t i = 0; i < 6; ++i)
        cpu.write32(format + 4 * i, axes[i]);
    CHECK(call(mouse, 11, {format}) == 0);
    const uint32_t prop = process.memory().alloc(20);
    const uint32_t bufferSize[5] = {20, 16, 0, 0, 8};
    for (uint32_t i = 0; i < 5; ++i)
        cpu.write32(prop + 4 * i, bufferSize[i]);
    CHECK(call(mouse, 6, {1, prop}) == 0);
    CHECK(call(mouse, 13, {0, 5}) == 0 && call(mouse, 7, {}) == 0 && directInput.mouseHeld());
    process.mouseMoveTo(process.cursorX + 6, process.cursorY + 3);
    const uint32_t data = process.memory().alloc(44);
    for (uint32_t i = 0; i < 11; ++i)
        cpu.write32(data + 4 * i, 0xccccccccu);
    const uint32_t count = process.memory().alloc(4);
    cpu.write32(count, 2);
    CHECK(call(mouse, 10, {20, data, count, 0}) == 0 && cpu.read32(count) == 2);
    CHECK(cpu.read32(data) == 0 && cpu.read32(data + 4) == 6 && cpu.read32(data + 8) == 1234 &&
          cpu.read32(data + 16) == 0);
    CHECK(cpu.read32(data + 20) == 4 && cpu.read32(data + 24) == 3 && cpu.read32(data + 36) == 0);
    CHECK(cpu.read32(data + 40) == 0xccccccccu);
    CHECK(call(mouse, 8, {}) == 0 && !directInput.mouseHeld());

    CHECK(call(di, 3, {guid("{6f1d2b61-d5a0-11cf-bfc7-444553540000}"), out, 0}) == 0);
    const uint32_t keyboard = cpu.read32(out);
    cpu.write32(objects, 0);
    cpu.write32(objects + 4, 0);
    cpu.write32(objects + 8, 0xc | 0x1eu << 8); // the A key alone
    const uint32_t key[6] = {24, 16, 0, 4, 1, objects};
    for (uint32_t i = 0; i < 6; ++i)
        cpu.write32(format + 4 * i, key[i]);
    CHECK(call(keyboard, 11, {format}) == 0 && call(keyboard, 7, {}) == 0);
    process.key(0x41, 0x1e, true);
    CHECK(call(keyboard, 9, {4, data}) == 0 && cpu.read32(data) == 0x80);

    // Action mapping isn't stood in for: it ends the run, named.
    const Error e = cpu.call(cpu.read32(cpu.read32(keyboard) + 4 * 30), {keyboard, 0, 0, 0}, r);
    CHECK(e && e.message.find("SetActionMap") != std::string::npos);
}

// Game controllers through DirectInput 7 and 8: listed, their objects,
// axes on the program's scale, a buffer of changes, and one unplugged.
static void testInputGamepads() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::DirectInput directInput(process);
    directInput.provideVersion8();
    process.milliseconds = [] { return 1234u; };
    uint32_t r = 0;
    auto guid = [&](const char *g) {
        const uint32_t a = process.memory().alloc(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r));
        return r;
    };
    const uint32_t out = process.memory().alloc(4);
    CHECK(!cpu.call(process.provided("DINPUT8.dll", "DirectInput8Create"),
                    {0, 0x800, guid("{bf798030-483a-4da2-aa99-5d64ed369700}"), out, 0}, r) &&
          r == 0);
    const uint32_t di8 = cpu.read32(out);
    CHECK(!cpu.call(process.provided("DINPUT.dll", "DirectInputCreateA"), {0, 0x500, out, 0}, r) && r == 0);
    const uint32_t di5 = cpu.read32(out);

    // Each device's or object's type and name, up to `most` of them.
    using Listed = std::vector<std::pair<uint32_t, std::string>>;
    Listed listed;
    uint32_t typeAt = 0;
    uint32_t nameAt = 0;
    size_t most = 99;
    const uint32_t callback = cpu.addNative("test!Listed", [&](x86::Cpu &c) {
        listed.emplace_back(c.read32(c.arg(0) + typeAt), c.string(c.arg(0) + nameAt));
        c.reg[x86::Cpu::EAX] = listed.size() < most ? 1 : 0;
        return 8u;
    });
    auto devices = [&](uint32_t di, uint32_t type, uint32_t flags = 1) {
        listed.clear();
        typeAt = 36;
        nameAt = 40;
        CHECK(call(di, 4, {type, callback, 0, flags}) == 0);
        return listed;
    };
    const uint32_t first = guid("{52e1a000-c9f3-11cf-bfc7-444553540000}");
    CHECK(devices(di8, 4).empty() && devices(di5, 4).empty());
    CHECK(call(di8, 3, {first, out, 0}) == 0x80040154u && call(di8, 5, {first}) == 1); // DI_NOTATTACHED

    GamepadState pad;
    pad.name = "Test pad";
    directInput.setGamepad(0, &pad);
    GamepadState wheel;
    wheel.name = "Test wheel";
    wheel.wheel = true;
    directInput.setGamepad(1, &wheel);
    CHECK((devices(di8, 4) == Listed{{0x215, "Test pad"}, {0x216, "Test wheel"}}));
    CHECK((devices(di5, 4) == Listed{{0x204, "Test pad"}, {0x604, "Test wheel"}}));
    CHECK((devices(di8, 0x16) == Listed{{0x216, "Test wheel"}}));
    CHECK(devices(di8, 0).size() == 4 && devices(di8, 3).size() == 1);
    CHECK(devices(di8, 4, 0x101).empty()); // none with force feedback
    directInput.setGamepad(1, nullptr);
    CHECK(devices(di8, 4).size() == 1 && call(di8, 5, {first}) == 0);

    CHECK(call(di8, 3, {first, out, 0}) == 0);
    const uint32_t stick = cpu.read32(out);
    const uint32_t caps = process.memory().alloc(44);
    cpu.write32(caps, 44);
    CHECK(call(stick, 3, {caps}) == 0);
    CHECK(cpu.read32(caps + 4) == 3 && cpu.read32(caps + 8) == 0x215); // attached, polled
    CHECK(cpu.read32(caps + 12) == 5 && cpu.read32(caps + 16) == 10 && cpu.read32(caps + 20) == 1);

    // EnumObjects: by kind, stopping when told to.
    auto objects = [&](uint32_t flags) {
        listed.clear();
        typeAt = 24;
        nameAt = 32;
        CHECK(call(stick, 4, {callback, 0, flags}) == 0);
        return listed;
    };
    CHECK(objects(0).size() == 16 && objects(3).size() == 5 && objects(0xc).size() == 10);
    CHECK((objects(0x10) == Listed{{0x10, "Hat Switch"}}));
    CHECK(objects(3)[4] == std::make_pair(0x402u, std::string("Y Rotation")));
    CHECK(objects(0x01000003).empty() && objects(0x40).empty()); // axes with forces; collections
    most = 2;
    CHECK(objects(0).size() == 2);
    most = 99;

    // c_dfDIJoystick2's kinds of object: axes by GUID, one the pad lacks
    // (a slider), an X velocity, two hats, and buttons; all optional.
    const uint32_t kAny = 0x80ffff00u;
    const uint32_t x = guid("{a36d02e0-c9f3-11cf-bfc7-444553540000}");
    const uint32_t z = guid("{a36d02e2-c9f3-11cf-bfc7-444553540000}");
    const uint32_t slider = guid("{a36d02e4-c9f3-11cf-bfc7-444553540000}");
    const uint32_t hat = guid("{a36d02f2-c9f3-11cf-bfc7-444553540000}");
    const uint32_t entries[9][4] = {{x, 0, kAny | 3, 0x100},  {z, 4, kAny | 3, 0x100},   {slider, 8, kAny | 3, 0x100},
                                    {x, 12, kAny | 3, 0x200}, {hat, 16, kAny | 0x10, 0}, {hat, 20, kAny | 0x10, 0},
                                    {0, 24, kAny | 0xc, 0},   {0, 25, kAny | 0xc, 0},    {0, 26, 0x80000900u | 0xc, 0}};
    const uint32_t entry = process.memory().alloc(9 * 16);
    for (uint32_t i = 0; i < 9; ++i)
        for (uint32_t j = 0; j < 4; ++j)
            cpu.write32(entry + 16 * i + 4 * j, entries[i][j]);
    const uint32_t format = process.memory().alloc(24);
    const uint32_t header[6] = {24, 16, 1, 28, 9, entry};
    for (uint32_t i = 0; i < 6; ++i)
        cpu.write32(format + 4 * i, header[i]);
    CHECK(call(stick, 11, {format}) == 0);
    cpu.write32(entry + 16 * 2 + 8, 0x00ffff03); // the slider asked for, not optional
    CHECK(call(stick, 11, {format}) == 0x80070057u);

    // GetObjectInfo: by the format's offset (button 10, whose place in the
    // device's own data is another), and by type and instance.
    const uint32_t info = process.memory().alloc(316);
    cpu.write32(info, 316);
    CHECK(call(stick, 14, {info, 26, 1}) == 0 && cpu.string(info + 32) == "Button 9" && cpu.read32(info + 20) == 57);
    CHECK(call(stick, 14, {info, 0x202, 2}) == 0 && cpu.string(info + 32) == "Z Axis");
    CHECK(call(stick, 14, {info, 8, 1}) == 0x80070002u && call(stick, 14, {info, 0x902, 2}) == 0x80070002u);

    const uint32_t state = process.memory().alloc(28);
    auto axis = [&](uint32_t offset) { return int32_t(cpu.read32(state + offset)); };
    CHECK(call(stick, 9, {28, state}) == 0x8007000cu && call(stick, 25, {}) == 0x8007000cu); // not acquired
    CHECK(call(stick, 7, {}) == 0 && call(stick, 9, {28, state}) == 0);
    CHECK(axis(0) == 32767 && axis(4) == 32767 && axis(8) == 0 && axis(12) == 0);
    CHECK(axis(16) == -1 && axis(20) == -1); // both hats centred, the pad's and the one it lacks
    pad.axes[0] = 1;
    pad.axes[4] = 1; // the left trigger
    pad.buttons = 1u << kPadEast | 1u << kPadRightStick | 1u << kPadRight;
    directInput.setGamepad(0, &pad);
    CHECK(call(stick, 9, {28, state}) == 0);
    CHECK(axis(0) == 65535 && axis(4) == 0 && axis(12) == 0 && axis(16) == 9000 && axis(20) == -1);
    CHECK(cpu.read8(state + 24) == 0 && cpu.read8(state + 25) == 0x80 && cpu.read8(state + 26) == 0x80);

    // The program's scale: -1000 to 1000, a dead zone of 20%, full at 80%.
    const uint32_t prop = process.memory().alloc(24);
    auto property = [&](int method, uint32_t which, uint32_t object, uint32_t how, uint32_t a, uint32_t b = 0) {
        const uint32_t fields[6] = {which == 4 ? 24u : 20u, 16, object, how, a, b};
        for (uint32_t i = 0; i < 6; ++i)
            cpu.write32(prop + 4 * i, fields[i]);
        return call(stick, method, {which, prop});
    };
    CHECK(property(6, 4, 0, 0, uint32_t(-1000), 1000) == 0 && property(6, 4, 0, 0, 5, 5) == 0x80070057u);
    CHECK(property(6, 5, 0, 1, 2000) == 0 && property(6, 6, 0, 1, 8000) == 0); // X alone
    CHECK(property(6, 5, 0, 1, 10001) == 0x80070057u && property(6, 5, 16, 1, 0) == 0x80070002u);
    CHECK(property(5, 4, 4, 1, 0) == 0 && cpu.read32(prop + 16) == uint32_t(-1000) && cpu.read32(prop + 20) == 1000);
    CHECK(property(5, 5, 4, 1, 9) == 0 && cpu.read32(prop + 16) == 0); // Z's, untouched
    auto xAt = [&](float value) {
        pad.axes[0] = value;
        directInput.setGamepad(0, &pad);
        CHECK(call(stick, 9, {28, state}) == 0);
        return axis(0);
    };
    CHECK(xAt(0.19f) == 0 && xAt(-0.19f) == 0 && xAt(0.81f) == 1000 && xAt(-0.81f) == -1000);
    CHECK(xAt(0.5f) == 500 && xAt(-0.5f) == -500 && axis(4) == -1000);

    // The buffer has what changed between two polls, an axis on that scale.
    CHECK(property(6, 1, 0, 0, 8) == 0 && call(stick, 12, {5}) == 2); // DI_POLLEDDEVICE
    pad.axes[0] = 1;
    pad.buttons = 1u << kPadEast;
    directInput.setGamepad(0, &pad);
    CHECK(call(stick, 25, {}) == 0);
    const uint32_t data = process.memory().alloc(80);
    const uint32_t count = process.memory().alloc(4);
    cpu.write32(count, 4);
    CHECK(call(stick, 10, {20, data, count, 0}) == 0 && cpu.read32(count) == 3);
    CHECK(cpu.read32(data) == 0 && cpu.read32(data + 4) == 1000 && cpu.read32(data + 8) == 1234);
    CHECK(cpu.read32(data + 20) == 26 && cpu.read32(data + 24) == 0);
    CHECK(cpu.read32(data + 40) == 16 && cpu.read32(data + 44) == 0xffffffffu);

    // Unplugged: the input's lost, and can't be acquired until it's back.
    directInput.setGamepad(0, nullptr);
    CHECK(call(stick, 25, {}) == 0x8007001eu && call(stick, 9, {28, state}) == 0x8007000cu);
    CHECK(call(stick, 7, {}) == 0x80040209u);
    directInput.setGamepad(0, &pad);
    CHECK(call(stick, 7, {}) == 0 && call(stick, 9, {28, state}) == 0 && !directInput.mouseHeld());

    // The mouse's objects.
    CHECK(call(di8, 3, {guid("{6f1d2b60-d5a0-11cf-bfc7-444553540000}"), out, 0}) == 0);
    listed.clear();
    CHECK(call(cpu.read32(out), 4, {callback, 0, 3}) == 0);
    CHECK((listed == Listed{{0x1, "X-axis"}, {0x101, "Y-axis"}, {0x201, "Wheel"}}));
}

// DirectSound 3D's model (directx/sound3d.h): distance, pan, cone and Doppler.
static void testSound3d() {
    using namespace x86;
    auto near = [](double a, double b) { return std::fabs(a - b) < 1e-4; };
    Ds3dListener listener;
    Ds3dSource s;
    // Ahead, within the minimum distance: as it is.
    s.position[2] = 0.5f;
    Ds3dResult r = spatialize(listener, s);
    CHECK(near(r.left, 1) && near(r.right, 1) && near(r.doppler, 1));
    // Ahead at 2 and 4 times the minimum distance: -6 and -12 dB or so;
    // twice the rolloff, faster; past the maximum distance, no quieter.
    s.position[2] = 2;
    CHECK(near(spatialize(listener, s).left, 0.5));
    s.position[2] = 4;
    CHECK(near(spatialize(listener, s).left, 0.25));
    listener.rolloffFactor = 2;
    CHECK(near(spatialize(listener, s).left, 1.0 / 7));
    CHECK(near(spatialize(listener, s, Rolloff::kPower).left, 1.0 / 16));
    listener.rolloffFactor = 1;
    s.maxDistance = 2;
    CHECK(near(spatialize(listener, s).left, 0.5));
    s.maxDistance = 1e9f;
    // Straight to the right: the left speaker 20 dB down; to the left, the
    // other way round; 30 degrees right, the left down by 10 dB.
    s.position[0] = 1;
    s.position[2] = 0;
    r = spatialize(listener, s);
    CHECK(near(r.right, 1) && near(r.left, 0.1));
    s.position[0] = -1;
    r = spatialize(listener, s);
    CHECK(near(r.left, 1) && near(r.right, 0.1));
    s.position[0] = 0.5f;
    s.position[2] = std::sqrt(0.75f);
    r = spatialize(listener, s);
    CHECK(near(r.right, 1) && near(r.left, maths::pow(10.0, -0.5)));
    // The listener turned to face +x: a source at +x is ahead; one at +z is
    // now to its left.
    listener.front[0] = 1;
    listener.front[2] = 0;
    s.position[0] = 1;
    s.position[2] = 0;
    r = spatialize(listener, s);
    CHECK(near(r.left, 1) && near(r.right, 1));
    s.position[0] = 0;
    s.position[2] = 1;
    r = spatialize(listener, s);
    CHECK(near(r.left, 1) && near(r.right, 0.1));
    // Straight behind (-x for this listener): both speakers 3 dB down and
    // muffled to 4 kHz; beside, neither.
    s.position[0] = -1;
    s.position[2] = 0;
    r = spatialize(listener, s);
    CHECK(near(r.behind, 1) && near(r.left, maths::pow(10.0, -0.15)) && near(r.right, r.left));
    CHECK(near(rearCutoff(r.behind), 4000) && near(rearCutoff(0), 20000) && near(rearGain(0), 1));
    CHECK(near(lowPassCoefficient(4000, 44100), 1 - maths::exp(-2 * 3.14159265358979 * 4000 / 44100)));
    // Head-relative: the position is the listener's own, whichever way it
    // faces; disabled: as it is, wherever.
    s.mode = 1;
    s.position[0] = 1;
    s.position[2] = 0;
    r = spatialize(listener, s);
    CHECK(near(r.right, 1) && near(r.left, 0.1));
    s.mode = 2;
    s.position[0] = 100;
    r = spatialize(listener, s);
    CHECK(near(r.left, 1) && near(r.right, 1));
    s = Ds3dSource();
    listener = Ds3dListener();
    // A cone pointing away (-z) from a listener at the origin, the source
    // ahead of it at z 1: outside, so -20 dB.
    s.position[2] = 1;
    s.insideCone = 90;
    s.outsideCone = 180;
    s.coneOrientation[2] = 1;
    s.coneOutsideVolume = -2000;
    CHECK(near(spatialize(listener, s).left, 0.1));
    s.coneOrientation[2] = -1; // pointing at the listener: inside
    CHECK(near(spatialize(listener, s).left, 1));
    s = Ds3dSource();
    // Doppler: a source 10 units ahead coming at the listener at a tenth of
    // the speed of sound sounds higher, 1 / 0.9; going away, lower.
    s.position[2] = 10;
    s.velocity[2] = -34.33f;
    CHECK(near(spatialize(listener, s).doppler, 1 / 0.9));
    s.velocity[2] = 34.33f;
    CHECK(near(spatialize(listener, s).doppler, 1 / 1.1));
    listener.dopplerFactor = 0;
    CHECK(near(spatialize(listener, s).doppler, 1));
}

// DirectSound called as a program calls it: a buffer streamed into as it
// plays, as SMACKW32 does, its play position by the clock, and the card's
// output; a 3D buffer placed off to one side.
static void testDirectSound() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    uint32_t clock = 1000;
    process.milliseconds = [&] { return clock; };
    x86::DirectSound sound(process);
    uint32_t r = 0;
    auto mem = [&](uint32_t size) { return process.memory().alloc(size); };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r));
        return r;
    };
    const uint32_t out = mem(4);
    CHECK(!cpu.call(process.provided("DSOUND.dll", "DirectSoundCreate"), {0, out, 0}, r) && r == 0);
    const uint32_t ds = cpu.read32(out);
    CHECK(call(ds, 6, {0, 2}) == 0); // SetCooperativeLevel: priority
    // A quarter of a second of 16-bit stereo at 22050 Hz, as SMACKW32 makes it.
    const uint32_t format = mem(18);
    const uint16_t wave[9] = {1, 2, 22050 & 0xffff, 0, 0x5888, 1, 4, 16, 0};
    for (uint32_t i = 0; i < 9; ++i)
        cpu.write16(format + 2 * i, wave[i]);
    const uint32_t desc = mem(20);
    const uint32_t descFields[5] = {20, 0x8000 | 0x80, 22048, 0, format}; // GLOBALFOCUS, CTRLVOLUME
    for (uint32_t i = 0; i < 5; ++i)
        cpu.write32(desc + 4 * i, descFields[i]);
    CHECK(call(ds, 3, {desc, out, 0}) == 0); // CreateSoundBuffer
    const uint32_t buffer = cpu.read32(out);
    // Each frame's samples say which frame of the stream it is: left n,
    // right -n (n counting from 1, wrapping at 32000).
    int written = 0;
    const uint32_t p1 = mem(4);
    const uint32_t n1 = mem(4);
    const uint32_t p2 = mem(4);
    const uint32_t n2 = mem(4);
    auto fill = [&](uint32_t offset, uint32_t bytes) {
        CHECK(call(buffer, 11, {offset, bytes, p1, n1, p2, n2, 0}) == 0); // Lock
        CHECK(cpu.read32(n1) + cpu.read32(n2) == bytes);
        for (int part = 0; part < 2; ++part) {
            const uint32_t at = cpu.read32(part ? p2 : p1);
            for (uint32_t i = 0; i < cpu.read32(part ? n2 : n1); i += 4) {
                const int16_t v = int16_t(written++ % 32000 + 1);
                cpu.write16(at + i, uint16_t(v));
                cpu.write16(at + i + 2, uint16_t(-v));
            }
        }
        CHECK(call(buffer, 19, {cpu.read32(p1), cpu.read32(n1), cpu.read32(p2), cpu.read32(n2)}) == 0); // Unlock
    };
    fill(0, 22048);
    CHECK(call(buffer, 12, {0, 0, 1}) == 0); // Play, looping
    const uint32_t status = mem(4);
    CHECK(call(buffer, 9, {status}) == 0 && cpu.read32(status) == 5); // PLAYING | LOOPING
    // Streamed for two seconds: each 62 ms a quarter of the buffer behind
    // the play position written again with what comes next, the card's
    // output read a millisecond at a time, as an audio device takes it.
    const std::shared_ptr<audio::OutputStream> card = sound.output();
    std::vector<int16_t> heard;
    uint32_t nextQuarter = 0;
    const uint32_t play = mem(4);
    const uint32_t write = mem(4);
    for (int ms = 0; ms < 2000; ++ms) {
        clock += 1;
        CHECK(call(buffer, 4, {play, write}) == 0); // GetCurrentPosition
        const uint32_t at = cpu.read32(play);
        // The quarter just played is written again.
        if ((at / 5512 + 4 - nextQuarter) % 4 >= 2) {
            fill(nextQuarter * 5512, 5512);
            nextQuarter = (nextQuarter + 1) % 4;
        }
        int16_t frames[2 * 23];
        const int n = 22 + (ms % 20 == 0 ? 1 : 0); // 22.05 frames a millisecond
        card->read(frames, n, 22050);
        heard.insert(heard.end(), frames, frames + 2 * n);
    }
    // Heard in order, every frame once: n then n + 1, right the negative of
    // left, after the first quarter of a second.
    int outOfOrder = 0;
    for (size_t i = 2 * 5512; i + 3 < heard.size(); i += 2) {
        outOfOrder += heard[i + 1] != -heard[i];
        const int next = heard[i] % 32000 + 1;
        outOfOrder += heard[i + 2] != next;
    }
    CHECK(outOfOrder == 0);
    CHECK(sound.buffersPlaying() == 1);
    CHECK(call(buffer, 18, {}) == 0 && sound.buffersPlaying() == 0); // Stop

    // A 3D buffer, mono, a constant 1000, put a unit to the listener's
    // right: the left speaker 20 dB down (sound3d.h), the right as it is.
    // Its 3D interface comes from QueryInterface; the listener from the
    // primary buffer's.
    const uint16_t mono[9] = {1, 1, 22050 & 0xffff, 0, 0xac44, 0, 2, 16, 0};
    for (uint32_t i = 0; i < 9; ++i)
        cpu.write16(format + 2 * i, mono[i]);
    cpu.write32(desc + 4, 0x10 | 0x80); // CTRL3D, CTRLVOLUME
    cpu.write32(desc + 8, 4410);
    CHECK(call(ds, 3, {desc, out, 0}) == 0);
    const uint32_t placed = cpu.read32(out);
    CHECK(call(placed, 11, {0, 4410, p1, n1, p2, n2, 0}) == 0);
    for (uint32_t i = 0; i < 4410; i += 2)
        cpu.write16(cpu.read32(p1) + i, 1000);
    CHECK(call(placed, 19, {cpu.read32(p1), 4410, 0, 0}) == 0);
    auto iid = [&](const char *g) {
        const uint32_t a = mem(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    CHECK(call(placed, 0, {iid("{279afa86-4981-11ce-a521-0020af0be560}"), out}) == 0);
    const uint32_t placed3d = cpu.read32(out);
    auto bits = [](float f) {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        return v;
    };
    CHECK(call(placed3d, 19, {bits(1), bits(0), bits(0), 0}) == 0); // SetPosition, at once
    // The primary buffer's listener, deferred settings applied on Commit.
    cpu.write32(desc + 4, 0x1 | 0x10); // PRIMARYBUFFER, CTRL3D
    cpu.write32(desc + 8, 0);
    cpu.write32(desc + 16, 0);
    CHECK(call(ds, 3, {desc, out, 0}) == 0);
    const uint32_t primary = cpu.read32(out);
    CHECK(call(primary, 0, {iid("{279afa84-4981-11ce-a521-0020af0be560}"), out}) == 0);
    const uint32_t listener = cpu.read32(out);
    CHECK(call(listener, 14, {bits(0), bits(0), bits(0), 1}) == 0); // SetPosition, deferred
    CHECK(call(listener, 17, {}) == 0);                             // CommitDeferredSettings
    CHECK(call(placed, 12, {0, 0, 1}) == 0);                        // Play, looping
    int16_t frames[2 * 100];
    card->read(frames, 100, 22050);
    CHECK(frames[198] >= 95 && frames[198] <= 105 && frames[199] >= 995 && frames[199] <= 1005);
    // Behind a deferred SetPosition, uncommitted, it stays where it was.
    CHECK(call(placed3d, 19, {bits(-1), bits(0), bits(0), 1}) == 0);
    card->read(frames, 100, 22050);
    CHECK(frames[199] >= 995 && frames[199] <= 1005);
    CHECK(call(listener, 17, {}) == 0); // now it's on the left
    card->read(frames, 100, 22050);
    CHECK(frames[198] >= 995 && frames[198] <= 1005 && frames[199] >= 95 && frames[199] <= 105);
}

// DirectSound 8 as a program reaches it: DirectSoundCreate8 by name and
// number, and CoCreateInstance; what it asks of buffers; the newer buffer's
// methods; and position notifications.
static void testDirectSound8() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    uint32_t clock = 1000;
    process.milliseconds = [&] { return clock; };
    x86::DirectSound sound(process);
    const char *const dll = "DSOUND.dll";
    CHECK(!process.provided(dll, "DirectSoundCreate8"));
    sound.provideVersion8();
    uint32_t r = 0;
    auto mem = [&](uint32_t size) { return process.memory().alloc(size); };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r));
        return r;
    };
    auto function = [&](const char *from, const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided(from, name), args, r));
        return r;
    };
    auto guid = [&](const char *g) {
        const uint32_t a = mem(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    const uint32_t out = mem(4);
    const uint32_t iid8 = guid("{c50a7e93-f395-4834-9ef6-7fa99de50966}");
    const uint32_t iidBuffer8 = guid("{6825a449-7524-4d82-920f-50e36ab3ab1e}");
    const uint32_t iidNotify = guid("{b0210783-89cd-11d0-af08-00a0c925cd16}");
    CHECK(function(dll, "#11", {0, out, 0}) == 0);
    CHECK(function(dll, "DirectSoundCreate8", {0, out, 0}) == 0);
    const uint32_t ds = cpu.read32(out);
    CHECK(call(ds, 11, {out}) == 0 && cpu.read32(out) == 1); // VerifyCertification: not certified
    CHECK(call(ds, 10, {0}) == 0x88780082u);                 // Initialize: it is already
    // The older object hasn't the newer interface.
    CHECK(function(dll, "DirectSoundCreate", {0, out, 0}) == 0);
    const uint32_t older = cpu.read32(out);
    CHECK(call(older, 0, {iid8, out}) == 0x80004002u);
    // CoCreateInstance's is to be initialized before it's used.
    const uint32_t clsid = guid("{3901cc3f-84b5-4fa4-ba35-aa8172b8a09b}");
    CHECK(function("ole32.dll", "CoCreateInstance", {clsid, 0, 1, iid8, out}) == 0);
    const uint32_t made = cpu.read32(out);
    CHECK(call(made, 6, {0, 2}) == 0x887800aau && call(made, 10, {0}) == 0 && call(made, 6, {0, 2}) == 0);
    // No device to record with.
    CHECK(function(dll, "DirectSoundCaptureCreate8", {0, out, 0}) == 0x88780078u && !cpu.read32(out));
    // DirectSoundEnumerateW: the one card, its name in 16-bit characters.
    int listed = 0;
    const uint32_t callback = cpu.addNative("test!Cards", [&](x86::Cpu &c) {
        listed += c.arg(3) == 77 && c.read32(c.arg(1)) == ('P' | 'r' << 16) && !c.read16(c.arg(2));
        c.reg[x86::Cpu::EAX] = 1;
        return 16u;
    });
    CHECK(function(dll, "DirectSoundEnumerateW", {callback, 77}) == 0 && listed == 1);

    // A second of 16-bit mono at 1000 Hz, as a WAVEFORMATEXTENSIBLE.
    const uint32_t format = mem(40);
    std::memset(cpu.memory().data() + format, 0, 40);
    const uint16_t wave[10] = {0xfffe, 1, 1000, 0, 2000, 0, 2, 16, 22, 16};
    for (uint32_t i = 0; i < 10; ++i)
        cpu.write16(format + 2 * i, wave[i]);
    x86::ComHost::writeGuid(cpu, format + 24, "{00000001-0000-0010-8000-00aa00389b71}");
    const uint32_t desc = mem(36);
    auto create = [&](uint32_t device, uint32_t flags, uint32_t bytes, const char *algorithm = nullptr) {
        const uint32_t fields[5] = {36, flags, bytes, 0, format};
        for (uint32_t i = 0; i < 5; ++i)
            cpu.write32(desc + 4 * i, fields[i]);
        x86::ComHost::writeGuid(cpu, desc + 20, algorithm ? algorithm : "{00000000-0000-0000-0000-000000000000}");
        return call(device, 3, {desc, out, 0});
    };
    const char *const fullHead = "{c2413340-1c1b-11d2-94f5-00c04fc28aca}";
    CHECK(create(older, 0, 2000) == 0x88780064u);        // DirectX 5's took plain PCM alone
    CHECK(create(ds, 0x4, 2000) == 0x8878001eu);         // LOCHARDWARE
    CHECK(create(ds, 0x10 | 0x40, 2000) == 0x80070057u); // CTRL3D with CTRLPAN
    CHECK(create(ds, 0x200, 298) == 0x887800b4u);        // CTRLFX, under 150 ms
    CHECK(create(ds, 0x10, 2000, fullHead) == 0x0878000au && create(ds, 0, 2000, fullHead) == 0x80070057u);
    cpu.write16(format + 2, 2);
    cpu.write16(format + 12, 4);
    CHECK(create(ds, 0x10, 2000) == 0x80070057u); // CTRL3D in stereo
    cpu.write16(format + 2, 1);
    cpu.write16(format + 12, 2);

    // Effects: none is there, and the buffer goes on without.
    CHECK(create(ds, 0x200, 2000) == 0);
    const uint32_t effects = cpu.read32(out);
    CHECK(call(ds, 5, {effects, out}) == 0x88780032u); // DuplicateSoundBuffer
    CHECK(call(effects, 0, {iidBuffer8, out}) == 0);
    const uint32_t effects8 = cpu.read32(out);
    const uint32_t results = mem(8);
    CHECK(call(effects8, 21, {2, mem(64), results}) == 0x887800dcu);
    CHECK(cpu.read32(results) == 5 && cpu.read32(results + 4) == 5); // DSFXR_UNKNOWN
    CHECK(call(effects8, 21, {0, 0, 0}) == 0);
    CHECK(call(effects8, 23, {iid8, 0, iid8, out}) == 0x88781161u && !cpu.read32(out));
    CHECK(call(effects8, 12, {0, 0, 0}) == 0 && call(effects8, 18, {}) == 0); // Play and Stop

    // A voice chosen as it plays, for DSBCAPS_LOCDEFER alone.
    const uint32_t status = mem(4);
    CHECK(call(effects8, 12, {0, 1, 0}) == 0x80070057u && call(effects8, 12, {0, 0, 8}) == 0x80070057u);
    CHECK(create(ds, 0x40000, 2000) == 0);
    const uint32_t deferred = cpu.read32(out);
    CHECK(call(deferred, 12, {0, 0, 2}) == 0x88780032u);                           // hardware's
    CHECK(call(deferred, 12, {0, 9, 0x20}) == 0);                                  // by priority
    CHECK(call(deferred, 9, {status}) == 0 && cpu.read32(status) == (0x1 | 0x10)); // LOCSOFTWARE

    // Notifications: at 500 bytes, at 1500, and at the end.
    CHECK(create(ds, 0, 2000) == 0 && call(cpu.read32(out), 0, {iidNotify, out}) == 0x80004002u);
    CHECK(create(ds, 0x100, 2000) == 0); // CTRLPOSITIONNOTIFY
    const uint32_t buffer = cpu.read32(out);
    CHECK(call(buffer, 0, {iidNotify, out}) == 0);
    const uint32_t notify = cpu.read32(out);
    uint32_t events[3];
    const uint32_t positions = mem(24);
    for (uint32_t i = 0; i < 3; ++i) {
        events[i] = function("KERNEL32.dll", "CreateEventA", {0, 0, 0, 0});
        const uint32_t offsets[3] = {500, 1500, 0xffffffffu};
        cpu.write32(positions + 8 * i, offsets[i]);
        cpu.write32(positions + 8 * i + 4, events[i]);
    }
    CHECK(call(notify, 3, {3, positions}) == 0);
    // Which are set, a digit each; each wait resets its own.
    auto set = [&] {
        int which = 0;
        for (uint32_t i = 0; i < 3; ++i)
            which = which * 10 + (function("KERNEL32.dll", "WaitForSingleObject", {events[i], 0}) == 0);
        return which;
    };
    CHECK(set() == 0);
    CHECK(call(buffer, 12, {0, 0, 1}) == 0); // looping, 2 bytes a millisecond
    clock += 249;
    CHECK(set() == 0);
    clock += 1;
    CHECK(set() == 100 && set() == 0);
    CHECK(call(notify, 3, {3, positions}) == 0x80070057u); // not while it plays
    clock += 500;
    CHECK(set() == 10);
    clock += 499; // round the end, just short of the first
    CHECK(set() == 0);
    clock += 1;
    CHECK(set() == 100);
    clock += 3000; // several rounds between two looks
    CHECK(set() == 110);
    CHECK(call(buffer, 18, {}) == 0 && set() == 1); // Stop
    CHECK(call(buffer, 18, {}) == 0 && set() == 0); // stopped already
    // From past the first, once: the second, then the end, which the
    // card's own reading may be the first to find.
    CHECK(call(buffer, 13, {600}) == 0 && call(buffer, 12, {0, 0, 0}) == 0);
    clock += 1000;
    int16_t frames[2 * 10];
    sound.output()->read(frames, 10, 1000);
    CHECK(set() == 11 && sound.buffersPlaying() == 0);
    // Fewer in their place, then none.
    CHECK(call(notify, 3, {1, positions}) == 0 && call(buffer, 12, {0, 0, 0}) == 0);
    clock += 2000;
    CHECK(set() == 100);
    CHECK(call(notify, 3, {0, 0}) == 0 && call(buffer, 12, {0, 0, 0}) == 0);
    clock += 2000;
    CHECK(set() == 0);
    cpu.write32(positions, 2000); // past the end
    CHECK(call(notify, 3, {1, positions}) == 0x80070057u);

    // DSBCAPS_MUTE3DATMAXDISTANCE: silent past the maximum distance, which
    // is otherwise as quiet as it gets.
    CHECK(call(deferred, 18, {}) == 0);
    auto farAway = [&](uint32_t flags) {
        CHECK(create(ds, 0x10 | flags, 2000) == 0);
        const uint32_t far = cpu.read32(out);
        const uint32_t p1 = mem(16);
        CHECK(call(far, 11, {0, 2000, p1, p1 + 4, p1 + 8, p1 + 12, 0}) == 0);
        for (uint32_t i = 0; i < 2000; i += 2)
            cpu.write16(cpu.read32(p1) + i, 8000);
        CHECK(call(far, 0, {guid("{279afa86-4981-11ce-a521-0020af0be560}"), out}) == 0);
        const uint32_t placed = cpu.read32(out);
        const uint32_t two = 0x40000000u;
        const uint32_t four = 0x40800000u;
        CHECK(call(placed, 16, {two, 0}) == 0 && call(placed, 19, {0, 0, four, 0}) == 0);
        CHECK(call(far, 12, {0, 0, 1}) == 0);
        sound.output()->read(frames, 10, 1000);
        CHECK(call(far, 18, {}) == 0);
        return int(frames[0]);
    };
    CHECK(farAway(0) == 4000);
    CHECK(farAway(0x20000) == 0);
}

// The same notifications wake a thread that waits for them, the clock
// moving only while every thread waits.
static void testDirectSoundNotifyWait() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    uint32_t clock = 1000;
    process.milliseconds = [&] { return clock; };
    process.idleTick = [&] { ++clock; };
    process.useHostThreads();
    x86::DirectSound sound(process);
    sound.provideVersion8();
    const uint32_t entry = cpu.addNative("test!main", [&](x86::Cpu &c) {
        uint32_t r = 0;
        auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
            args.insert(args.begin(), self);
            CHECK(!c.call(c.read32(c.read32(self) + 4 * uint32_t(index)), args, r));
            return r;
        };
        auto function = [&](const char *dll, const char *name, const std::vector<uint32_t> &args) {
            CHECK(!c.call(process.provided(dll, name), args, r));
            return r;
        };
        const uint32_t at = process.memory().alloc(80);
        CHECK(function("DSOUND.dll", "DirectSoundCreate8", {0, at, 0}) == 0);
        const uint16_t wave[8] = {1, 1, 1000, 0, 2000, 0, 2, 16};
        for (uint32_t i = 0; i < 8; ++i)
            c.write16(at + 4 + 2 * i, wave[i]);
        const uint32_t desc[5] = {20, 0x100, 2000, 0, at + 4};
        for (uint32_t i = 0; i < 5; ++i)
            c.write32(at + 24 + 4 * i, desc[i]);
        CHECK(call(c.read32(at), 3, {at + 24, at, 0}) == 0);
        const uint32_t buffer = c.read32(at);
        x86::ComHost::writeGuid(c, at + 48, "{b0210783-89cd-11d0-af08-00a0c925cd16}");
        CHECK(call(buffer, 0, {at + 48, at}) == 0);
        for (uint32_t i = 0; i < 2; ++i) {
            c.write32(at + 64 + 8 * i, 1000 * i);
            c.write32(at + 68 + 8 * i, function("KERNEL32.dll", "CreateEventA", {0, 0, 0, 0}));
        }
        CHECK(call(c.read32(at), 3, {2, at + 64}) == 0);
        c.write32(at, c.read32(at + 68));
        c.write32(at + 4, c.read32(at + 76));
        CHECK(call(buffer, 12, {0, 0, 1}) == 0);
        // Half way, then the end of the loop, each half a second on.
        for (uint32_t turn = 1; turn <= 4; ++turn) {
            CHECK(function("KERNEL32.dll", "WaitForMultipleObjects", {2, at, 0, 0xffffffffu}) == turn % 2);
            CHECK(clock == 1000 + 500 * turn);
        }
        c.reg[x86::Cpu::EAX] = 0;
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.name = "test.exe";
    exe.entry = entry;
    uint32_t code = 1;
    CHECK(!process.run(exe, code));
    CHECK(clock == 3000);
}

// MCI's cdaudio device driven as Jedi Knight drives it, on a disc of
// ripped tracks: opened, set to TMSF, a track played from it to the next,
// its mode as the clock moves, a track's length, a range off the disc's end;
// the CD volume through the auxiliary device.
static void testCdAudio(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    // Tracks 2 to 4, half a second each, left n * 100 and right -n * 100.
    for (int n = 2; n <= 4; ++n) {
        audio::Sound track;
        track.rate = 44100;
        track.channels = 2;
        for (int i = 0; i < 22050; ++i)
            track.samples.insert(track.samples.end(), {int16_t(n * 100), int16_t(-n * 100)});
        char name[16];
        std::snprintf(name, sizeof name, "track%02d.wav", n);
        CHECK(writeFile(tmp / name, audio::encodePcmWav(track)));
    }
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    uint32_t clock = 1000;
    process.milliseconds = [&] { return clock; };
    x86::CdAudio cd(process);
    bool second = false; // the other disc in the drive: track 2 alone
    cd.disc = [&] { return x86::CdAudio::discIn(second ? tmp / "second" : tmp); };
    audio::Mixer mixer(44100);
    cd.mixer = &mixer;
    x86::Mci commands(process, {nullptr, nullptr, &cd});
    uint32_t r = 0;
    auto mci = [&](uint32_t device, uint32_t message, uint32_t flags, uint32_t parms) {
        CHECK(!cpu.call(process.provided("WINMM.dll", "mciSendCommandA"), {device, message, flags, parms}, r));
        return r;
    };
    const uint32_t parms = process.memory().alloc(32);
    const uint32_t type = process.memory().alloc(16);
    cpu.writeString(type, "CDAudio", 16);
    cpu.write32(parms + 8, type);
    CHECK(mci(0, 0x803, 0x2000, parms) == 0 && cpu.read32(parms + 4) == 1); // MCI_OPEN, by its type
    cpu.write32(parms + 4, 10);
    CHECK(mci(1, 0x80d, 0x400, parms) == 0); // MCI_SET: TMSF
    auto status = [&](uint32_t item, uint32_t flags = 0x100, uint32_t track = 0) {
        cpu.write32(parms + 8, item);
        cpu.write32(parms + 12, track);
        CHECK(mci(1, 0x814, flags, parms) == 0);
        return cpu.read32(parms + 4);
    };
    CHECK(status(3) == 4);                     // tracks, the data track among them
    CHECK(status(1, 0x110, 3) == (37u << 16)); // track 3's length: 0:00 and 37 frames
    CHECK(status(0x4001, 0x110, 1) == 0x441);  // track 1 isn't audio
    // Track 2 to the start of 3: its sound, then stopped.
    cpu.write32(parms + 4, 2);
    cpu.write32(parms + 8, 3);
    CHECK(mci(1, 0x806, 0xc, parms) == 0 && cd.trackPlaying() == 2);
    CHECK(status(4) == 526); // MCI_MODE_PLAY
    int16_t frames[2 * 64];
    mixer.mix(frames, 64);
    CHECK(frames[126] > 190 && frames[126] < 210 && frames[127] < -190 && frames[127] > -210);
    clock += 600;
    CHECK(status(4) == 525 && cd.trackPlaying() == 0); // MCI_MODE_STOP, at its end
    // The volume through the CD's auxiliary device: 0, and nothing's heard.
    CHECK(!cpu.call(process.provided("WINMM.dll", "auxGetNumDevs"), {}, r) && r == 1);
    const uint32_t caps = process.memory().alloc(48);
    CHECK(!cpu.call(process.provided("WINMM.dll", "auxGetDevCapsA"), {0, caps, 48}, r) && r == 0 &&
          cpu.read16(caps + 40) == 1); // AUXCAPS_CDAUDIO
    CHECK(!cpu.call(process.provided("WINMM.dll", "auxSetVolume"), {0, 0}, r) && r == 0);
    cpu.write32(parms + 4, 3);
    cpu.write32(parms + 8, 5); // the end of the disc
    CHECK(mci(1, 0x806, 0xc, parms) == 0 && cd.trackPlaying() == 3);
    mixer.mix(frames, 64);
    CHECK(frames[126] == 0 && frames[127] == 0);
    // Past the end, as the game asks after the last track: out of range.
    cpu.write32(parms + 8, 6);
    CHECK(mci(1, 0x806, 0xc, parms) == 282);
    // Another disc put in: what played stops, and the device has the new one.
    std::filesystem::create_directories(tmp / "second");
    std::filesystem::copy_file(tmp / "track02.wav", tmp / "second" / "track02.wav");
    second = true;
    cd.discChanged();
    CHECK(cd.trackPlaying() == 0 && status(3) == 2 && status(4) == 525);
    CHECK(mci(1, 0x804, 0, parms) == 0);       // MCI_CLOSE
    CHECK(mci(1, 0x814, 0x100, parms) == 257); // closed: no such device
    cpu.writeString(type, "videodisc", 16);
    CHECK(mci(0, 0x803, 0x2000, parms) == 263);            // no such device here
    CHECK(x86::CdAudio::discIn(tmp / "none").tracks == 0); // no disc
    // Tracks ripped as Ogg Vorbis and FLAC: the 0.2 s tones.
    std::filesystem::create_directories(tmp / "compressed");
    CHECK(writeFile(tmp / "compressed" / "Track02.ogg",
                    std::vector<uint8_t>(std::begin(kTone440Ogg), std::end(kTone440Ogg))));
    CHECK(writeFile(tmp / "compressed" / "track03.flac",
                    std::vector<uint8_t>(std::begin(kTone440Flac), std::end(kTone440Flac))));
    const x86::CdAudio::Disc ripped = x86::CdAudio::discIn(tmp / "compressed");
    CHECK(ripped.tracks == 3 && ripped.lengthMs(3) == 200 && ripped.lengthMs(2) >= 200);
    const auto played = ripped.load(2);
    CHECK(played && played->rate == 22050 && ripped.load(3) && ripped.load(1) == nullptr);
    std::filesystem::remove_all(tmp);
}

// Direct3D 1 driven as a DirectX 5 program drives it: the device asked of
// a 16-bit back buffer by its IID, a viewport, an execute buffer of
// pre-transformed vertices copied in, a render state and two triangles,
// executed; a texture's handle and Load; materials' handles for a clear.
static void testDirect3D1() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    x86::DirectX dx(process);
    dx.modes.push_back({64, 48, 16});
    dx.drawThreads = x86::DirectX::DrawThreads::kOne;
    uint32_t r = 0;
    auto mem = [&](uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        std::memset(cpu.memory().data() + a, 0, size);
        return a;
    };
    auto guid = [&](const char *g) {
        const uint32_t a = mem(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r));
        return r;
    };
    auto bits = [](float f) {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        return v;
    };
    const uint32_t out = mem(4);
    CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreate"), {0, out, 0}, r) && r == 0);
    const uint32_t dd = cpu.read32(out);    // IDirectDraw
    CHECK(call(dd, 20, {0, 0x11}) == 0);    // SetCooperativeLevel
    CHECK(call(dd, 21, {64, 48, 16}) == 0); // SetDisplayMode (IDirectDraw's: no refresh rate)
    const uint32_t desc = mem(108);
    cpu.write32(desc, 108);
    cpu.write32(desc + 4, 0x1 | 0x20); // CAPS, BACKBUFFERCOUNT
    cpu.write32(desc + 20, 1);
    cpu.write32(desc + 104, 0x200 | 0x10 | 0x8 | 0x2000); // PRIMARY, FLIP, COMPLEX, 3DDEVICE
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t primary = cpu.read32(out);
    const uint32_t caps = mem(4);
    cpu.write32(caps, 0x4);
    CHECK(call(primary, 12, {caps, out}) == 0); // GetAttachedSurface: the back buffer
    const uint32_t back = cpu.read32(out);
    // The device, by the HAL's IID; and Direct3D, for a viewport and materials.
    CHECK(call(back, 0, {guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), out}) == 0);
    const uint32_t device = cpu.read32(out);
    CHECK(call(dd, 0, {guid("{3bba0080-2421-11cf-a31a-00aa00b93356}"), out}) == 0);
    const uint32_t d3d = cpu.read32(out);
    CHECK(call(d3d, 7, {out, 0}) == 0); // CreateViewport
    const uint32_t viewport = cpu.read32(out);
    CHECK(call(device, 9, {viewport}) == 0); // AddViewport
    const uint32_t vp = mem(44);
    const uint32_t vpFields[11] = {44, 0, 0, 64, 48, bits(32), bits(24), bits(1), bits(1), bits(0), bits(1)};
    for (uint32_t i = 0; i < 11; ++i)
        cpu.write32(vp + 4 * i, vpFields[i]);
    CHECK(call(viewport, 5, {vp}) == 0); // SetViewport
    // A blue material as the background, cleared to.
    CHECK(call(d3d, 6, {out, 0}) == 0); // CreateMaterial
    const uint32_t material = cpu.read32(out);
    const uint32_t mat = mem(80);
    cpu.write32(mat, 80);
    cpu.write32(mat + 12, bits(1));                                  // diffuse blue
    cpu.write32(mat + 16, bits(1));                                  // and alpha
    CHECK(call(material, 4, {mat}) == 0);                            // SetMaterial
    CHECK(call(material, 6, {device, out}) == 0 && cpu.read32(out)); // GetHandle
    CHECK(call(viewport, 8, {cpu.read32(out)}) == 0);                // SetBackground
    const uint32_t rect = mem(16);
    const uint32_t rectFields[4] = {0, 0, 64, 48};
    for (uint32_t i = 0; i < 4; ++i)
        cpu.write32(rect + 4 * i, rectFields[i]);
    CHECK(call(viewport, 12, {1, rect, 1}) == 0); // Clear: the target
    // An execute buffer: four D3DTLVERTEXs (a red square from 16,12 to
    // 48,36), then PROCESSVERTICES (copy), STATERENDER (no texture),
    // TRIANGLE x 2, EXIT.
    const uint32_t ebDesc = mem(20);
    cpu.write32(ebDesc, 20);
    cpu.write32(ebDesc + 4, 0x2);
    cpu.write32(ebDesc + 12, 1024);
    CHECK(call(device, 6, {ebDesc, out, 0}) == 0); // CreateExecuteBuffer
    const uint32_t eb = cpu.read32(out);
    CHECK(call(eb, 4, {ebDesc}) == 0); // Lock
    const uint32_t data = cpu.read32(ebDesc + 16);
    const float corners[4][2] = {{16, 12}, {48, 12}, {48, 36}, {16, 36}};
    for (uint32_t i = 0; i < 4; ++i) {
        const uint32_t v = data + 32 * i;
        cpu.write32(v, bits(corners[i][0]));
        cpu.write32(v + 4, bits(corners[i][1]));
        cpu.write32(v + 8, bits(0.5f));
        cpu.write32(v + 12, bits(1));
        cpu.write32(v + 16, 0xffff0000u); // red
    }
    uint32_t at = data + 128;
    auto instruction = [&](uint8_t op, uint8_t size, uint16_t count) {
        cpu.write8(at, op);
        cpu.write8(at + 1, size);
        cpu.write16(at + 2, count);
        at += 4;
    };
    instruction(9, 16, 1); // PROCESSVERTICES: copy, from 0 to 0, 4 of them
    cpu.write32(at, 2);
    cpu.write16(at + 4, 0);
    cpu.write16(at + 6, 0);
    cpu.write32(at + 8, 4);
    at += 16;
    instruction(8, 8, 1); // STATERENDER: TEXTUREHANDLE 0
    cpu.write32(at, 1);
    cpu.write32(at + 4, 0);
    at += 8;
    instruction(3, 8, 2); // TRIANGLE x 2
    const uint16_t tris[2][4] = {{0, 1, 2, 0}, {0, 2, 3, 0}};
    for (const auto &t : tris) {
        for (uint32_t k = 0; k < 4; ++k)
            cpu.write16(at + 2 * k, t[k]);
        at += 8;
    }
    instruction(11, 0, 0);       // EXIT
    CHECK(call(eb, 5, {}) == 0); // Unlock
    const uint32_t exec = mem(48);
    const uint32_t execFields[6] = {48, 0, 4, 128, at - data - 128, 0};
    for (uint32_t i = 0; i < 6; ++i)
        cpu.write32(exec + 4 * i, execFields[i]);
    CHECK(call(eb, 6, {exec}) == 0);                // SetExecuteData
    CHECK(call(device, 19, {}) == 0);               // BeginScene
    CHECK(call(device, 8, {eb, viewport, 1}) == 0); // Execute
    CHECK(call(device, 20, {}) == 0);               // EndScene
    // Red inside, the blue background outside (565).
    const uint32_t lock = mem(108);
    cpu.write32(lock, 108);
    CHECK(call(back, 25, {0, lock, 1, 0}) == 0); // Lock
    const uint32_t pixels = cpu.read32(lock + 36);
    const uint32_t pitch = cpu.read32(lock + 16);
    CHECK(cpu.read16(pixels + 24 * pitch + 2 * 32) == 0xf800);
    CHECK(cpu.read16(pixels + 2 * pitch + 2 * 2) == 0x001f);
    CHECK(call(back, 32, {0}) == 0); // Unlock
    // A texture: its IDirect3DTexture from the surface, a handle, and Load.
    std::memset(cpu.memory().data() + desc, 0, 108);
    cpu.write32(desc, 108);
    cpu.write32(desc + 4, 0x1 | 0x2 | 0x4 | 0x1000); // CAPS, HEIGHT, WIDTH, PIXELFORMAT
    cpu.write32(desc + 8, 2);
    cpu.write32(desc + 12, 2);
    cpu.write32(desc + 72, 32);
    cpu.write32(desc + 76, 0x40); // RGB
    cpu.write32(desc + 84, 16);
    cpu.write32(desc + 88, 0xf800);
    cpu.write32(desc + 92, 0x07e0);
    cpu.write32(desc + 96, 0x001f);
    cpu.write32(desc + 104, 0x1000 | 0x800); // TEXTURE, SYSTEMMEMORY
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t source = cpu.read32(out);
    cpu.write32(desc + 104, 0x1000 | 0x4000); // TEXTURE, VIDEOMEMORY
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t texSurface = cpu.read32(out);
    CHECK(call(source, 25, {0, lock, 1, 0}) == 0);
    cpu.write16(cpu.read32(lock + 36), 0x07e0); // green
    CHECK(call(source, 32, {0}) == 0);
    const char *textureIid = "{2cdcd9e0-25a0-11cf-a31a-00aa00b93356}";
    CHECK(call(source, 0, {guid(textureIid), out}) == 0);
    const uint32_t from = cpu.read32(out);
    CHECK(call(texSurface, 0, {guid(textureIid), out}) == 0);
    const uint32_t texture = cpu.read32(out);
    CHECK(call(texture, 6, {from}) == 0);                                // Load
    CHECK(call(texture, 4, {device, out}) == 0 && cpu.read32(out) != 0); // GetHandle
    CHECK(call(texSurface, 25, {0, lock, 1, 0}) == 0 && cpu.read16(cpu.read32(lock + 36)) == 0x07e0);
    CHECK(call(texSurface, 32, {0}) == 0);
}

// DirectPlay 3 created through COM, with no connections to offer.
// One DirectPlay object in a process of its own, on the loopback network,
// called as a program calls it.
struct PlaySide {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    x86::DirectPlay directPlay{process};
    uint32_t dp = 0;

    explicit PlaySide(const std::shared_ptr<net::LoopbackNetwork> &network) {
        directPlay.network.open = [network](uint16_t port) { return network->open(port); };
        directPlay.network.search = {net::Address::broadcast(x86::kDirectPlayPort)};
        const uint32_t clsid = guid("{d1eb6d20-8923-11d0-9d97-00a0c90a43cb}");
        const uint32_t iid = guid("{133efe41-32dc-11d0-9cfb-00a0c90a43cb}"); // IDirectPlay3A
        const uint32_t out = mem(4);
        uint32_t r = 1;
        CHECK(!cpu.call(process.provided("ole32.dll", "CoCreateInstance"), {clsid, 0, 1, iid, out}, r) && r == 0);
        dp = cpu.read32(out);
    }
    uint32_t mem(uint32_t size) { return process.memory().alloc(size); }
    uint32_t guid(const char *g) {
        const uint32_t a = mem(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    }
    uint32_t text(const std::string &t) {
        const uint32_t a = mem(uint32_t(t.size()) + 1);
        cpu.writeString(a, t, uint32_t(t.size()) + 1);
        return a;
    }
    // IDirectPlay3A's method `index`.
    uint32_t call(int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), dp);
        uint32_t r = 0xffffffffu;
        CHECK(!cpu.call(cpu.read32(cpu.read32(dp) + 4 * uint32_t(index)), args, r));
        return r;
    }
    // A DPSESSIONDESC2 for the application "{11111111-...}".
    uint32_t sessionDesc(const std::string &name, uint32_t flags = 0) {
        const uint32_t d = mem(0x50);
        for (uint32_t i = 0; i < 0x50; i += 4)
            cpu.write32(d + i, 0);
        cpu.write32(d, 0x50);
        cpu.write32(d + 4, flags);
        x86::ComHost::writeGuid(cpu, d + 0x18, "{11111111-2222-3333-4444-555555555555}");
        cpu.write32(d + 0x28, 4);
        cpu.write32(d + 0x30, text(name));
        return d;
    }
    // Lists the connections and initializes the first: how many there were.
    int connect() {
        int listed = 0;
        uint32_t copy = mem(256);
        const uint32_t callback = cpu.addNative("test!EnumConnections", [&](x86::Cpu &c) {
            if (!listed++)
                for (uint32_t i = 0; i < std::min(c.arg(2), 256u); ++i)
                    c.write8(copy + i, c.read8(c.arg(1) + i));
            c.reg[x86::Cpu::EAX] = 1;
            return 24u;
        });
        CHECK(call(35, {0, callback, 0, 0}) == 0); // EnumConnections
        if (listed)
            CHECK(call(38, {copy, 0}) == 0); // InitializeConnection
        return listed;
    }
    // A DPNAME with a short name.
    uint32_t name(const std::string &shortName) {
        const uint32_t dpName = mem(16);
        cpu.write32(dpName, 16);
        cpu.write32(dpName + 4, 0);
        cpu.write32(dpName + 8, text(shortName));
        cpu.write32(dpName + 12, 0);
        return dpName;
    }
    uint32_t createPlayer(const std::string &shortName, uint32_t event = 0) {
        const uint32_t id = mem(4);
        CHECK(call(6, {id, name(shortName), event, 0, 0, 0}) == 0); // CreatePlayer
        return cpu.read32(id);
    }
    // Finds the first session `pump` lets answer, and joins it (Open, or
    // SecureOpen without security).
    void join(const std::function<void()> &pump, bool secure = false) {
        const uint32_t foundAt = mem(0x50);
        bool found = false;
        const uint32_t sessions = cpu.addNative("test!EnumSessions", [&](x86::Cpu &c) {
            if (c.arg(0) && !(c.arg(2) & 1)) {
                for (uint32_t i = 0; i < 0x50; ++i)
                    c.write8(foundAt + i, c.read8(c.arg(0) + i));
                found = true;
            }
            c.reg[x86::Cpu::EAX] = 0;
            return 16u;
        });
        const uint32_t wanted = sessionDesc("");
        CHECK(call(13, {wanted, 0, sessions, 0, 0x52}) == 0); // EnumSessions, asynchronously
        pump();
        CHECK(call(13, {wanted, 0, sessions, 0, 0x52}) == 0 && found);
        CHECK((secure ? call(39, {foundAt, 1, 0, 0}) : call(24, {foundAt, 1})) == 0);
    }
    // Receive: the message's bytes, its sender and receiver; false if there's none.
    bool receive(std::vector<uint8_t> &data, uint32_t &from, uint32_t &to) {
        const uint32_t fromAt = mem(4);
        const uint32_t toAt = mem(4);
        const uint32_t buffer = mem(512);
        const uint32_t size = mem(4);
        cpu.write32(size, 512);
        const uint32_t r = call(25, {fromAt, toAt, 1, buffer, size});
        if (r != 0)
            return false;
        from = cpu.read32(fromAt);
        to = cpu.read32(toAt);
        data.resize(cpu.read32(size));
        for (size_t i = 0; i < data.size(); ++i)
            data[i] = cpu.read8(buffer + uint32_t(i));
        received = buffer;
        return true;
    }
    uint32_t received = 0; // where the last message received is, for what it points to
    // The next message, if it's the system's of `type`; it's in `received`.
    bool system(uint32_t type) {
        std::vector<uint8_t> data;
        uint32_t from = 1;
        uint32_t to = 0;
        return receive(data, from, to) && from == 0 && cpu.read32(received) == type;
    }
    // Drops the messages waiting.
    void drain() {
        std::vector<uint8_t> data;
        uint32_t from = 0;
        uint32_t to = 0;
        while (receive(data, from, to)) {}
    }
    // A Win32 event, auto-reset, unset; and a wait on it that doesn't wait.
    uint32_t createEvent() {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", "CreateEventA"), {0, 0, 0, 0}, r) && r != 0);
        return r;
    }
    bool isSet(uint32_t event) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", "WaitForSingleObject"), {event, 0}, r));
        return r == 0;
    }
    // A buffer for a Get method (buffer, size*): `size` bytes, said in sizeAt.
    uint32_t sizeAt = 0;
    uint32_t buffer(uint32_t size) {
        sizeAt = mem(4);
        cpu.write32(sizeAt, size);
        return mem(size ? size : 4);
    }
    uint32_t send(uint32_t from, uint32_t to, const std::string &bytes, uint32_t flags = 0) {
        return call(26, {from, to, flags, text(bytes), uint32_t(bytes.size())});
    }
};

// DirectPlay without a network offers no connection; with the loopback
// network, one process hosts a session, another finds it, joins and makes
// a player; messages go both ways, to a player, to everyone and to a
// group; the session's description follows the host's; and the host sees
// the player come and go, as system messages.
static void testDirectPlay() {
    {
        x86::Cpu cpu(16u << 20);
        x86::Win32Process process(cpu);
        x86::DirectPlay directPlay(process);
        uint32_t r = 0;
        const uint32_t out = process.memory().alloc(4);
        const uint32_t clsid = process.memory().alloc(16);
        const uint32_t iid = process.memory().alloc(16);
        x86::ComHost::writeGuid(cpu, clsid, "{d1eb6d20-8923-11d0-9d97-00a0c90a43cb}");
        x86::ComHost::writeGuid(cpu, iid, "{133efe40-32dc-11d0-9cfb-00a0c90a43cb}");
        CHECK(!cpu.call(process.provided("ole32.dll", "CoCreateInstance"), {clsid, 0, 1, iid, out}, r) && r == 0);
        const uint32_t dp = cpu.read32(out);
        int offered = 0;
        const uint32_t callback = cpu.addNative("test!EnumConnections", [&](x86::Cpu &c) {
            ++offered;
            c.reg[x86::Cpu::EAX] = 1;
            return 24u;
        });
        CHECK(!cpu.call(cpu.read32(cpu.read32(dp) + 4 * 35), {dp, 0, callback, 0, 0}, r) && r == 0 && offered == 0);
        CHECK(!cpu.call(cpu.read32(cpu.read32(dp) + 4 * 2), {dp}, r) && r == 0); // Release
    }

    auto network = net::LoopbackNetwork::create();
    PlaySide host(network);
    PlaySide joiner(network);
    joiner.directPlay.waiting = [&] { host.directPlay.update(); };
    CHECK(host.connect() == 1 && joiner.connect() == 1);
    CHECK(host.call(24, {host.sessionDesc("Bespin"), 2}) == 0); // Open: create
    const uint32_t hostPlayer = host.createPlayer("Kyle");
    CHECK(hostPlayer != 0);

    // EnumSessions, asynchronously: asked, then answered.
    std::string found;
    uint32_t foundAt = joiner.mem(0x50);
    const uint32_t sessions = joiner.cpu.addNative("test!EnumSessions", [&](x86::Cpu &c) {
        if (c.arg(0) && !(c.arg(2) & 1)) {
            found = c.string(c.read32(c.arg(0) + 0x30));
            for (uint32_t i = 0; i < 0x50; ++i)
                c.write8(foundAt + i, c.read8(c.arg(0) + i));
            CHECK(c.read32(c.arg(0) + 0x2c) == 1); // its players
        }
        c.reg[x86::Cpu::EAX] = 0;
        return 16u;
    });
    const uint32_t wanted = joiner.sessionDesc("");
    CHECK(joiner.call(13, {wanted, 0, sessions, 0, 0x52}) == 0);
    host.directPlay.update();
    CHECK(joiner.call(13, {wanted, 0, sessions, 0, 0x52}) == 0);
    CHECK(found == "Bespin");

    // Its players, before joining.
    std::vector<std::string> names;
    const uint32_t players = joiner.cpu.addNative("test!EnumPlayers", [&](x86::Cpu &c) {
        names.push_back(c.string(c.read32(c.arg(2) + 8)));
        c.reg[x86::Cpu::EAX] = 1;
        return 20u;
    });
    CHECK(joiner.call(12, {foundAt + 8, players, 0, 0x80}) == 0 && names == std::vector<std::string>{"Kyle"});

    CHECK(joiner.call(24, {foundAt, 1}) == 0); // Open: join
    names.clear();
    CHECK(joiner.call(12, {0, players, 0, 0}) == 0 && names == std::vector<std::string>{"Kyle"});
    const uint32_t joinerPlayer = joiner.createPlayer("Jerec");
    CHECK(joinerPlayer != 0 && joinerPlayer != hostPlayer);
    host.directPlay.update();

    std::vector<uint8_t> data;
    uint32_t from = 0;
    uint32_t to = 0;
    CHECK(host.receive(data, from, to) && from == 0 && data.size() >= 48);
    CHECK(data[0] == 3 && data[4] == 1); // DPSYS_CREATEPLAYERORGROUP, a player
    CHECK(uint32_t(data[8] | data[9] << 8 | data[10] << 16 | data[11] << 24) == joinerPlayer);

    CHECK(joiner.send(joinerPlayer, hostPlayer, "hello") == 0);
    host.directPlay.update();
    CHECK(host.receive(data, from, to) && from == joinerPlayer && to == hostPlayer &&
          std::string(data.begin(), data.end()) == "hello");
    CHECK(host.send(hostPlayer, 0, "everyone", 1) == 0); // guaranteed
    joiner.directPlay.update();
    CHECK(joiner.receive(data, from, to) && from == hostPlayer && to == joinerPlayer &&
          std::string(data.begin(), data.end()) == "everyone");
    CHECK(!host.receive(data, from, to)); // not back to the sender

    // A group of the host's with the joiner's player in it, and a message to it.
    const uint32_t groupAt = host.mem(4);
    CHECK(host.call(5, {groupAt, 0, 0, 0, 0}) == 0); // CreateGroup
    const uint32_t group = host.cpu.read32(groupAt);
    CHECK(host.call(3, {group, joinerPlayer}) == 0); // AddPlayerToGroup
    CHECK(host.send(hostPlayer, group, "team") == 0);
    joiner.directPlay.update();
    CHECK(joiner.receive(data, from, to) && from == 0 && data[0] == 3 && data[4] == 0); // the group made
    CHECK(joiner.receive(data, from, to) && from == 0 && data[0] == 7);                 // DPSYS_ADDPLAYERTOGROUP
    CHECK(joiner.receive(data, from, to) && to == joinerPlayer && std::string(data.begin(), data.end()) == "team");

    // The host renames the session; the joiner's description follows.
    CHECK(host.call(31, {host.sessionDesc("Bespin 2"), 0}) == 0); // SetSessionDesc
    joiner.directPlay.update();
    const uint32_t descAt = joiner.mem(0x100);
    const uint32_t descSize = joiner.mem(4);
    joiner.cpu.write32(descSize, 0x100);
    CHECK(joiner.call(22, {descAt, descSize}) == 0); // GetSessionDesc
    CHECK(joiner.cpu.string(joiner.cpu.read32(descAt + 0x30)) == "Bespin 2");
    CHECK(joiner.cpu.read32(descAt + 0x2c) == 2);
    CHECK(joiner.call(31, {joiner.sessionDesc("mine"), 0}) != 0); // only the host may

    CHECK(joiner.call(4, {}) == 0); // Close
    host.directPlay.update();
    CHECK(host.receive(data, from, to) && from == 0 && data[0] == 5); // DPSYS_DESTROYPLAYERORGROUP
    CHECK(!host.receive(data, from, to));
}

// Dialog boxes from templates in memory: their controls, the procedure's
// WM_INITDIALOG and WM_COMMAND, a modal one answered by its default
// button or by the engine, a modeless one through IsDialogMessageA.
static void testDialogs() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    uint32_t r = 0;
    auto user = [&](const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided("USER32.dll", name), args, r));
        return r;
    };
    auto text = [&](const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    };
    // A DLGTEMPLATE, or a DLGTEMPLATEEX, of words.
    auto build = [&](bool extended) {
        std::vector<uint16_t> w;
        auto dword = [&](uint32_t v) {
            w.push_back(uint16_t(v));
            w.push_back(uint16_t(v >> 16));
        };
        auto string = [&](const std::string &s) {
            for (char ch : s)
                w.push_back(uint8_t(ch));
            w.push_back(0);
        };
        auto align = [&] {
            if (w.size() % 2)
                w.push_back(0);
        };
        struct Item {
            uint32_t style;
            uint16_t id;
            uint16_t atom;
            const char *text;
        };
        const Item items[] = {{0x50000000, 100, 0x82, "Pick one"}, {0x50010000, 101, 0x81, "5"},
                              {0x50010003, 102, 0x80, "Again"},    {0x50010000, 103, 0x83, ""},
                              {0x50010001, 1, 0x80, "OK"},         {0x50010000, 2, 0x80, "Cancel"}};
        if (extended) {
            w = {1, 0xffff};
            dword(0);
            dword(0);
            dword(0x80c80000);
        } else {
            dword(0x80c80000); // WS_POPUP, WS_CAPTION, WS_SYSMENU
            dword(0);
        }
        w.push_back(uint16_t(std::size(items)));
        for (uint16_t v : {10, 10, 200, 100})
            w.push_back(v);
        w.push_back(0); // no menu
        w.push_back(0); // the dialogs' class
        string("Choose");
        for (const Item &it : items) {
            align();
            if (extended) {
                dword(0);
                dword(0);
                dword(it.style);
            } else {
                dword(it.style);
                dword(0);
            }
            for (uint16_t v : {5, 5, 50, 14})
                w.push_back(v);
            if (extended)
                dword(it.id);
            else
                w.push_back(it.id);
            w.push_back(0xffff);
            w.push_back(it.atom);
            string(it.text);
            w.push_back(0); // no creation data
        }
        const uint32_t a = process.memory().alloc(uint32_t(w.size() * 2));
        for (size_t k = 0; k < w.size(); ++k)
            cpu.write16(a + 2 * uint32_t(k), w[k]);
        return a;
    };
    // The procedure: fills the controls when made; OK ends with the edit's
    // number, Cancel with 0.
    uint32_t initParam = 0;
    const uint32_t proc = cpu.addNative("test!DlgProc", [&](x86::Cpu &c) {
        const uint32_t dlg = c.arg(0);
        uint32_t v = 0;
        c.reg[x86::Cpu::EAX] = 0;
        if (c.arg(1) == 0x110) { // WM_INITDIALOG
            initParam = c.arg(3);
            CHECK(!c.call(process.provided("USER32.dll", "SetDlgItemTextA"), {dlg, 101, text("42")}, v) && v);
            CHECK(!c.call(process.provided("USER32.dll", "CheckDlgButton"), {dlg, 102, 1}, v));
            for (const char *s : {"red", "blue"})
                CHECK(!c.call(process.provided("USER32.dll", "SendDlgItemMessageA"), {dlg, 103, 0x180, 0, text(s)}, v));
            CHECK(!c.call(process.provided("USER32.dll", "SendDlgItemMessageA"), {dlg, 103, 0x186, 1, 0}, v));
            c.reg[x86::Cpu::EAX] = 1;
        } else if (c.arg(1) == 0x111) { // WM_COMMAND
            const uint32_t id = c.arg(2) & 0xffff;
            if (id == 1 || id == 2) {
                uint32_t n = 0;
                if (id == 1)
                    CHECK(!c.call(process.provided("USER32.dll", "GetDlgItemInt"), {dlg, 101, 0, 0}, n));
                CHECK(!c.call(process.provided("USER32.dll", "EndDialog"), {dlg, n}, v) && v);
                c.reg[x86::Cpu::EAX] = 1;
            }
        }
        return 16u;
    });

    // Modal, answered by its default button: OK, the edit's 42.
    std::vector<x86::Win32Process::DialogShown> shown;
    for (const bool extended : {false, true}) {
        process.dialogBox = [&](const x86::Win32Process::DialogShown &d) {
            shown.push_back(d);
            return 0u;
        };
        CHECK(user("DialogBoxIndirectParamA", {0, build(extended), 0, proc, 77}) == 42);
        CHECK(initParam == 77);
    }
    CHECK(shown.size() == 2 && shown[0].modal && shown[0].caption == "Choose" && shown[0].defaultButton == 1);
    CHECK(shown.size() == 2 && shown[1].controls.size() == 6 && shown[1].controls[1].text == "42" &&
          shown[1].controls[3].className == "ListBox");
    // The engine pressing Cancel.
    process.dialogBox = [](const x86::Win32Process::DialogShown &) { return 2u; };
    CHECK(user("DialogBoxIndirectParamA", {0, build(false), 0, proc, 0}) == 0);

    // Modeless: its controls read back; Enter, through IsDialogMessageA,
    // presses OK.
    const uint32_t dlg = user("CreateDialogIndirectParamA", {0, build(false), 0, proc, 5});
    CHECK(dlg != 0);
    const uint32_t list = user("GetDlgItem", {dlg, 103});
    CHECK(list != 0 && user("GetDlgCtrlID", {list}) == 103);
    CHECK(user("SendMessageA", {list, 0x18b, 0, 0}) == 2 && user("SendMessageA", {list, 0x188, 0, 0}) == 1);
    const uint32_t buffer = process.memory().alloc(16);
    CHECK(user("SendMessageA", {list, 0x189, 1, buffer}) == 4 && cpu.string(buffer) == "blue");
    CHECK(user("IsDlgButtonChecked", {dlg, 102}) == 1);
    CHECK(user("GetDlgItemTextA", {dlg, 101, buffer, 16}) == 2 && cpu.string(buffer) == "42");
    CHECK(user("GetDlgItem", {dlg, 999}) == 0);
    const uint32_t msg = process.memory().alloc(28);
    cpu.write32(msg, list);
    cpu.write32(msg + 4, 0x100); // WM_KEYDOWN
    cpu.write32(msg + 8, 0x0d);  // VK_RETURN
    CHECK(user("IsDialogMessageA", {dlg, msg}) == 1);
    CHECK(process.window(dlg) && !process.window(dlg)->visible); // ended: hidden
    CHECK(user("IsDialogMessageA", {0x1234, msg}) == 0);
    CHECK(user("DestroyWindow", {dlg}) == 1 && process.window(list) == nullptr);

    // No such resource.
    CHECK(user("DialogBoxParamA", {0, 7, 0, proc, 0}) == 0xffffffffu);
}

// Names and data changed after a player or group is made reach the other
// side with their system messages (and not with DPSESSION_NODATAMESSAGES);
// this end's own data stays here; chat, groups in groups, the session's
// description changed; a player's event set by a message for it; and the
// methods a session without security or a lobby answers no to.
static void testDirectPlayChanges() {
    auto network = net::LoopbackNetwork::create();
    PlaySide host(network);
    PlaySide joiner(network);
    joiner.directPlay.waiting = [&] { host.directPlay.update(); };
    CHECK(host.connect() == 1 && joiner.connect() == 1);
    CHECK(host.call(39, {host.sessionDesc("Bespin"), 2, joiner.mem(4), 0}) == 0x80004001u); // SecureOpen, secure
    CHECK(host.call(39, {host.sessionDesc("Bespin"), 2, 0, 0}) == 0);                       // SecureOpen: create
    const uint32_t hostPlayer = host.createPlayer("Kyle");
    joiner.join([&] { host.directPlay.update(); }, true);
    const uint32_t event = joiner.createEvent();
    const uint32_t joinerPlayer = joiner.createPlayer("Jerec", event);
    CHECK(!joiner.isSet(event));
    host.directPlay.update();
    host.drain();

    // A name changed: the message, the event set by it, and the name read.
    CHECK(host.call(30, {hostPlayer, host.name("Katarn"), 0}) == 0); // SetPlayerName
    joiner.directPlay.update();
    CHECK(joiner.isSet(event) && !joiner.isSet(event)); // set, then reset by the wait
    CHECK(joiner.system(0x103) && joiner.cpu.read32(joiner.received + 8) == hostPlayer);
    CHECK(joiner.cpu.string(joiner.cpu.read32(joiner.received + 12 + 8)) == "Katarn");
    uint32_t buffer = joiner.buffer(0);
    CHECK(joiner.call(21, {hostPlayer, buffer, joiner.sizeAt}) == 0x8877001eu); // GetPlayerName: too small
    buffer = joiner.buffer(joiner.cpu.read32(joiner.sizeAt));
    CHECK(joiner.call(21, {hostPlayer, buffer, joiner.sizeAt}) == 0);
    CHECK(joiner.cpu.string(joiner.cpu.read32(buffer + 8)) == "Katarn");
    CHECK(joiner.call(30, {hostPlayer, joiner.name("mine"), 0}) == 0x8877000au); // another's: DPERR_ACCESSDENIED
    CHECK(joiner.call(30, {joinerPlayer, joiner.name("Jerec 2"), 0}) == 0);
    host.directPlay.update();
    CHECK(host.system(0x103) && host.cpu.string(host.cpu.read32(host.received + 12 + 8)) == "Jerec 2");

    // Data: everyone's, then this end's own.
    CHECK(host.call(29, {hostPlayer, host.text("abc"), 3, 0}) == 0); // SetPlayerData
    joiner.directPlay.update();
    CHECK(joiner.system(0x102) && joiner.cpu.read32(joiner.received + 16) == 3);
    CHECK(joiner.cpu.string(joiner.cpu.read32(joiner.received + 12)).substr(0, 3) == "abc");
    CHECK(joiner.call(29, {hostPlayer, joiner.text("mine"), 4, 1}) == 0); // DPSET_LOCAL, of another's
    CHECK(joiner.call(29, {hostPlayer, joiner.text("mine"), 4, 0}) == 0x8877000au);
    buffer = joiner.buffer(16);
    CHECK(joiner.call(20, {hostPlayer, buffer, joiner.sizeAt, 0}) == 0 && joiner.cpu.read32(joiner.sizeAt) == 3);
    CHECK(joiner.cpu.read8(buffer) == 'a' && joiner.cpu.read8(buffer + 2) == 'c');
    buffer = joiner.buffer(16);
    CHECK(joiner.call(20, {hostPlayer, buffer, joiner.sizeAt, 1}) == 0 && joiner.cpu.read32(joiner.sizeAt) == 4);
    CHECK(joiner.cpu.read8(buffer) == 'm');
    host.directPlay.update();
    CHECK(!host.system(0x102)); // the local data stayed

    // Flags, caps and address.
    const uint32_t out = joiner.mem(0x28);
    CHECK(host.call(46, {hostPlayer, out}) == 0 && host.cpu.read32(out) == 8); // GetPlayerFlags: DPPLAYER_LOCAL
    CHECK(joiner.call(46, {hostPlayer, out}) == 0 && joiner.cpu.read32(out) == 0);
    joiner.cpu.write32(out, 0x28);
    CHECK(joiner.call(19, {hostPlayer, out, 0}) == 0 && joiner.cpu.read32(out + 4) == 2); // GetPlayerCaps: ISHOST
    CHECK(joiner.call(19, {joinerPlayer, out, 0}) == 0 && joiner.cpu.read32(out + 4) == 0x800);
    buffer = joiner.buffer(0);
    CHECK(joiner.call(18, {hostPlayer, buffer, joiner.sizeAt}) == 0x8877001eu); // GetPlayerAddress
    buffer = joiner.buffer(joiner.cpu.read32(joiner.sizeAt));
    CHECK(joiner.call(18, {hostPlayer, buffer, joiner.sizeAt}) == 0);
    CHECK(x86::ComHost::guid(joiner.cpu, buffer + 44) == "{36e95ee0-8577-11cf-960c-0080c7534e82}"); // TCP/IP
    CHECK(x86::ComHost::guid(joiner.cpu, buffer + 60) == "{c4a54da0-e0af-11cf-9c4e-00a0c905425e}"); // DPAID_INet
    CHECK(joiner.cpu.string(buffer + 80) == "127.0.0.1");
    CHECK(joiner.call(18, {joinerPlayer, buffer, joiner.sizeAt}) == 0x887700fau); // its own: DPERR_UNAVAILABLE

    // Chat, to everyone and to a player.
    const uint32_t chat = host.mem(12);
    host.cpu.write32(chat, 12);
    host.cpu.write32(chat + 4, 0);
    host.cpu.write32(chat + 8, host.text("hello there"));
    CHECK(host.call(40, {hostPlayer, 0, 0, chat}) == 0); // SendChatMessage
    joiner.directPlay.update();
    CHECK(joiner.system(0x109) && joiner.cpu.read32(joiner.received + 8) == hostPlayer);
    CHECK(joiner.cpu.read32(joiner.received + 12) == 0 && joiner.cpu.read32(joiner.received + 16) == 0);
    CHECK(joiner.cpu.string(joiner.cpu.read32(joiner.cpu.read32(joiner.received + 20) + 8)) == "hello there");
    const uint32_t reply = joiner.mem(12);
    joiner.cpu.write32(reply, 12);
    joiner.cpu.write32(reply + 4, 0);
    joiner.cpu.write32(reply + 8, joiner.text("hi"));
    CHECK(joiner.call(40, {joinerPlayer, hostPlayer, 0, reply}) == 0);
    host.directPlay.update();
    CHECK(host.system(0x109) && host.cpu.read32(host.received + 12) == hostPlayer);
    CHECK(host.cpu.string(host.cpu.read32(host.cpu.read32(host.received + 20) + 8)) == "hi");

    // Groups in groups.
    const uint32_t ids = host.mem(12);
    CHECK(host.call(5, {ids, host.name("Red"), 0, 0, 0}) == 0); // CreateGroup
    const uint32_t red = host.cpu.read32(ids);
    CHECK(host.call(33, {red, ids + 4, host.name("Red leaders"), 0, 0, 0}) == 0); // CreateGroupInGroup
    const uint32_t leaders = host.cpu.read32(ids + 4);
    CHECK(host.call(5, {ids + 8, host.name("Blue"), 0, 0, 0}) == 0);
    const uint32_t blue = host.cpu.read32(ids + 8);
    CHECK(host.call(32, {red, blue}) == 0); // AddGroupToGroup
    joiner.directPlay.update();
    CHECK(joiner.system(3) && joiner.system(3) && joiner.cpu.read32(joiner.received + 0x28) == red);
    CHECK(joiner.system(3) && joiner.system(0x105));
    CHECK(joiner.cpu.read32(joiner.received + 4) == red && joiner.cpu.read32(joiner.received + 8) == blue);
    std::vector<std::pair<std::string, uint32_t>> listed;
    const uint32_t groups = joiner.cpu.addNative("test!EnumGroups", [&](x86::Cpu &c) {
        listed.emplace_back(c.string(c.read32(c.arg(2) + 8)), c.arg(3));
        c.reg[x86::Cpu::EAX] = 1;
        return 20u;
    });
    CHECK(joiner.call(11, {0, groups, 0, 0}) == 0); // EnumGroups: those not in another
    CHECK(listed == (std::vector<std::pair<std::string, uint32_t>>{{"Red", 0x10}, {"Blue", 0x10}}));
    listed.clear();
    CHECK(joiner.call(36, {red, 0, groups, 0, 0}) == 0); // EnumGroupsInGroup
    CHECK(listed == (std::vector<std::pair<std::string, uint32_t>>{{"Red leaders", 0x10}, {"Blue", 0x410}}));
    CHECK(joiner.call(44, {leaders, out}) == 0 && joiner.cpu.read32(out) == red); // GetGroupParent
    CHECK(joiner.call(44, {red, out}) == 0 && joiner.cpu.read32(out) == 0);
    CHECK(host.call(43, {red, out}) == 0 && host.cpu.read32(out) == 8); // GetGroupFlags
    CHECK(host.call(34, {red, blue}) == 0);                             // DeleteGroupFromGroup
    CHECK(host.call(28, {red, host.name("Crimson")}) == 0);             // SetGroupName
    CHECK(host.call(27, {red, host.text("x"), 1, 0}) == 0);             // SetGroupData
    joiner.directPlay.update();
    CHECK(joiner.system(0x106) && joiner.system(0x103) && joiner.cpu.read32(joiner.received + 4) == 0);
    CHECK(joiner.system(0x102));
    buffer = joiner.buffer(64);
    CHECK(joiner.call(16, {red, buffer, joiner.sizeAt}) == 0 &&
          joiner.cpu.string(joiner.cpu.read32(buffer + 8)) == "Crimson");                            // GetGroupName
    CHECK(joiner.call(15, {red, buffer, joiner.sizeAt, 0}) == 0 && joiner.cpu.read8(buffer) == 'x'); // GetGroupData
    CHECK(host.call(8, {red}) == 0); // DestroyGroup: the group made in it goes too
    joiner.directPlay.update();
    CHECK(joiner.system(5) && joiner.system(5) && joiner.call(44, {leaders, out}) == 0x8877009bu);

    // The session's description changed, then with no data messages.
    CHECK(host.call(31, {host.sessionDesc("Bespin 3"), 0}) == 0); // SetSessionDesc
    joiner.directPlay.update();
    CHECK(joiner.system(0x104) && joiner.cpu.string(joiner.cpu.read32(joiner.received + 4 + 0x30)) == "Bespin 3");
    CHECK(host.call(31, {host.sessionDesc("Bespin 4", 0x80), 0}) == 0); // DPSESSION_NODATAMESSAGES
    CHECK(host.call(30, {hostPlayer, host.name("Kyle"), 0}) == 0);
    joiner.directPlay.update();
    CHECK(joiner.system(0x104) && !joiner.system(0x103));
    buffer = joiner.buffer(64);
    CHECK(joiner.call(21, {hostPlayer, buffer, joiner.sizeAt}) == 0);
    CHECK(joiner.cpu.string(joiner.cpu.read32(buffer + 8)) == "Kyle");

    // What there's no such thing as here.
    CHECK(host.call(23, {0}) == 0x88770005u);                             // Initialize: DPERR_ALREADYINITIALIZED
    CHECK(host.call(45, {hostPlayer, 0, 0, host.mem(4)}) == 0x80004001u); // GetPlayerAccount: DPERR_UNSUPPORTED
    CHECK(host.call(37, {0, blue, 0, host.mem(4)}) == 0x80004001u);       // GetGroupConnectionSettings
    CHECK(host.call(41, {0, blue, 0}) == 0x80004001u);                    // SetGroupConnectionSettings
    CHECK(host.call(42, {0, blue}) == 0x80004001u);                       // StartSession
    CHECK(host.call(42, {0, 0x12345}) == 0x8877009bu);                    // DPERR_INVALIDGROUP
}

// Host migration: three ends of a session with DPSESSION_MIGRATEHOST; the
// host leaves, the one who joined first hosts (DPSYS_HOST) and the third
// plays on through it; a fourth joins the new host, which then leaves too.
static void testDirectPlayMigration() {
    auto network = net::LoopbackNetwork::create();
    PlaySide host(network);
    PlaySide first(network);
    PlaySide second(network);
    PlaySide third(network);
    std::vector<PlaySide *> all = {&host, &first, &second, &third};
    auto pump = [&] {
        for (PlaySide *side : all)
            side->directPlay.update();
    };
    for (PlaySide *side : all) {
        side->directPlay.waiting = pump;
        CHECK(side->connect() == 1);
    }
    CHECK(host.call(24, {host.sessionDesc("Hoth", 4), 2}) == 0); // DPSESSION_MIGRATEHOST
    const uint32_t hostPlayer = host.createPlayer("Host");
    first.join(pump);
    const uint32_t firstPlayer = first.createPlayer("First");
    second.join(pump);
    const uint32_t secondPlayer = second.createPlayer("Second");
    for (int i = 0; i < 3; ++i)
        pump();
    for (PlaySide *side : all)
        side->drain();

    CHECK(host.call(4, {}) == 0); // Close
    pump();
    pump();
    CHECK(first.system(5) && first.cpu.read32(first.received + 8) == hostPlayer);
    CHECK(first.system(0x101)); // DPSYS_HOST
    CHECK(second.system(5) && !second.system(0x31) && !second.system(0x101));
    const uint32_t caps = first.mem(0x28);
    first.cpu.write32(caps, 0x28);
    CHECK(first.call(14, {caps}) == 0 && first.cpu.read32(caps + 4) == 2); // GetCaps: ISHOST
    second.cpu.write32(caps, 0x28);
    CHECK(second.call(19, {firstPlayer, caps, 0}) == 0 && second.cpu.read32(caps + 4) == 2);

    std::vector<uint8_t> data;
    uint32_t from = 0;
    uint32_t to = 0;
    CHECK(second.send(secondPlayer, firstPlayer, "to the new host", 1) == 0);
    pump();
    CHECK(first.receive(data, from, to) && from == secondPlayer &&
          std::string(data.begin(), data.end()) == "to the new host");
    CHECK(first.send(firstPlayer, 0, "everyone") == 0);
    pump();
    CHECK(second.receive(data, from, to) && from == firstPlayer && to == secondPlayer);

    // A newcomer finds the new host on DirectPlay's port, and plays with both.
    third.join(pump);
    std::vector<std::string> names;
    const uint32_t players = third.cpu.addNative("test!EnumPlayers", [&](x86::Cpu &c) {
        names.push_back(c.string(c.read32(c.arg(2) + 8)));
        c.reg[x86::Cpu::EAX] = 1;
        return 20u;
    });
    CHECK(third.call(12, {0, players, 0, 0}) == 0 && names == (std::vector<std::string>{"First", "Second"}));
    const uint32_t thirdPlayer = third.createPlayer("Third");
    pump();
    pump();
    CHECK(second.system(3) && second.cpu.read32(second.received + 8) == thirdPlayer);

    // The new host leaves too: the second hosts, the third with it.
    CHECK(first.call(4, {}) == 0);
    pump();
    pump();
    CHECK(second.system(5) && second.system(0x101));
    CHECK(third.system(5) && !third.system(0x31));
    CHECK(third.send(thirdPlayer, secondPlayer, "still here", 1) == 0);
    pump();
    CHECK(second.receive(data, from, to) && from == thirdPlayer &&
          std::string(data.begin(), data.end()) == "still here");
}

// A DirectPlay object on a network the test plays, with datagrams an end
// wouldn't send from as many addresses as it likes (the protocol is
// docs/common/x86/dplay.md's), and a clock the test moves on.
struct Strangers {
    using Bytes = std::vector<uint8_t>;
    // The datagrams' kinds, and the events'.
    enum Kind : uint8_t { kSearch = 1, kFound, kJoin, kRefused, kWelcome, kReliable, kAck, kData, kBye, kKeepAlive };
    enum Event : uint8_t {
        kPlayer = 1,
        kDestroy,
        kJoinGroup,
        kLeaveGroup,
        kSession,
        kMessage,
        kSynced,
        kName,
        kMemberData,
        kSubgroup,
        kChat,
        kPeer,
        kPeerGone
    };

    // Fields, one after another.
    struct Body {
        Bytes b;
        Body() = default;
        explicit Body(uint8_t event) : b{event} {}
        Body &u32(uint32_t v) {
            for (int i = 0; i < 4; ++i)
                b.push_back(uint8_t(v >> (8 * i)));
            return *this;
        }
        Body &u8(uint8_t v) {
            b.push_back(v);
            return *this;
        }
        Body &text(size_t size, uint8_t letter = 'x') {
            u32(uint32_t(size));
            b.insert(b.end(), size, letter);
            return *this;
        }
        Body &raw(const Bytes &more) {
            b.insert(b.end(), more.begin(), more.end());
            return *this;
        }
    };

    // One of the others, by its address.
    struct Stranger {
        Strangers *all = nullptr;
        net::Address address;
        bool acknowledges = true;
        bool resends = true;           // what isn't acknowledged, as settle() goes on
        uint32_t link = 0;             // as it was welcomed
        uint32_t next = 1;             // the number of its next event
        uint32_t taken = 0;            // the last the end acknowledged
        std::vector<Bytes> had;        // the events it was sent, in order
        std::map<uint8_t, Bytes> last; // the last datagram of each kind, and how many
        std::map<uint8_t, size_t> kinds;
        std::map<uint32_t, Body> events; // those not acknowledged, by their numbers
        uint32_t resent = 0xffffffff;    // the last acknowledged when they were sent again
        size_t datagrams = 0;            // how many it was sent, and their bytes
        size_t bytes = 0;

        void send(uint8_t kind, const Bytes &body = {}) {
            Bytes b = {'R', 'v', 'D', 'P', 1, kind};
            b.insert(b.end(), body.begin(), body.end());
            all->in.push_back({address, b});
        }
        void acknowledge(uint32_t upTo) { send(kAck, Body().u32(upTo).b); }
        void acknowledge() { acknowledge(uint32_t(had.size())); }
        // An event, numbered; `at` for one out of its turn.
        void event(const Body &e, uint32_t at = 0) {
            const uint32_t number = at ? at : next++;
            send(kReliable, Body().u32(number).raw(e.b).b);
            events[number] = e;
        }
        // The first of them again, if any more were acknowledged since; whether there were.
        bool resend() {
            events.erase(events.begin(), events.upper_bound(taken));
            if (!resends || events.empty() || resent == taken)
                return false;
            resent = taken;
            int n = 0;
            for (auto e = events.begin(); e != events.end() && n < 100; ++e, ++n)
                send(kReliable, Body().u32(e->first).raw(e->second.b).b);
            return true;
        }
        uint32_t id(uint32_t n) const { return link << 16 | n; }
        void make(uint32_t n, bool group, size_t name = 0, size_t data = 0) {
            event(Body(kPlayer).u32(id(n)).u32(link).u8(group ? 1 : 0).text(name).text(0).text(data));
        }
        // A message of its first player's.
        void message(uint32_t to, size_t size, bool guaranteed) {
            const Body m = Body().u32(id(1)).u32(to).text(size);
            if (guaranteed)
                event(Body(kMessage).raw(m.b));
            else
                send(kData, m.b);
        }
        size_t count(uint8_t event) const {
            return size_t(std::count_if(had.begin(), had.end(), [&](const Bytes &e) { return e[0] == event; }));
        }
    };

    class Socket : public net::UdpSocket {
    public:
        explicit Socket(Strangers &a) : _all(a) {}
        uint16_t port() const override { return x86::kDirectPlayPort; }
        bool send(const net::Address &to, const Bytes &b) override {
            _all.sent(_all.of(to), b);
            return true;
        }
        bool receive(net::Address &from, Bytes &b) override {
            if (_all.in.empty())
                return false;
            from = _all.in.front().first;
            b = std::move(_all.in.front().second);
            _all.in.pop_front();
            return true;
        }

    private:
        Strangers &_all;
    };

    PlaySide side{net::LoopbackNetwork::create()};
    std::map<net::Address, Stranger> strangers;
    std::deque<std::pair<net::Address, Bytes>> in; // on its way to the end
    uint64_t now = 1000000000;                     // in microseconds
    uint64_t perCall = 0;                          // how far it moves each time the end looks
    Bytes instance;                                // of the session hosted
    uint32_t player = 0;                           // the end's own
    std::function<void()> waiting;                 // what happens while the end waits, 5 ms at a time
    uint32_t buffer = 0;                           // the message last read
    uint32_t size = 0;
    uint32_t from = 0; // who sent it; 0: the system

    Strangers() {
        side.directPlay.network.open = [this](uint16_t) { return std::make_unique<Socket>(*this); };
        side.directPlay.clock = [this] { return (now += perCall) / 1000; };
        side.directPlay.waiting = [this] {
            now += 5000;
            if (waiting)
                waiting();
        };
        CHECK(side.connect() == 1);
        buffer = side.mem(4096);
    }
    // Hosts a session, with a player; `maxPlayers` 0 for no limit.
    void host(uint32_t maxPlayers = 0, uint32_t flags = 0) {
        const uint32_t desc = side.sessionDesc("Bespin", flags);
        side.cpu.write32(desc + 0x28, maxPlayers);
        CHECK(side.call(24, {desc, 2}) == 0); // Open
        player = side.createPlayer("Kyle");
        const uint32_t at = side.buffer(256);
        CHECK(side.call(22, {at, side.sizeAt}) == 0); // GetSessionDesc
        instance.clear();
        for (uint32_t i = 0; i < 16; ++i)
            instance.push_back(side.cpu.read8(at + 8 + i));
    }
    Stranger &of(const net::Address &a) {
        Stranger &s = strangers[a];
        s.all = this;
        s.address = a;
        return s;
    }
    Stranger &of(uint32_t ip, uint32_t port) { return of(net::Address{ip, uint16_t(port)}); }
    void sent(Stranger &s, const Bytes &b) {
        ++s.datagrams;
        s.bytes += b.size();
        s.last[b[5]] = b;
        ++s.kinds[b[5]];
        if (b[5] == kWelcome)
            s.link = readLE32(b.data() + 10);
        if (b[5] == kAck)
            s.taken = readLE32(b.data() + 6);
        if (b[5] == kReliable) {
            if (readLE32(b.data() + 6) == s.had.size() + 1)
                s.had.emplace_back(b.begin() + 10, b.end());
            if (s.acknowledges)
                s.acknowledge();
        }
    }
    // The nth of the others, 32 to an IP if none is named, asks to join.
    Stranger &join(uint32_t n, bool acknowledges = true, uint32_t ip = 0) {
        const net::Address a = {ip ? ip : 0x0a000001u + n / 32, uint16_t(2000 + n)};
        strangers.erase(a);
        Stranger &s = of(a);
        s.acknowledges = acknowledges;
        s.send(kJoin, Body().raw(instance).u32(0).u32(1).b); // no password, and the join's number
        return s;
    }
    void update(int times = 1, uint64_t ms = 20) {
        for (int i = 0; i < times; ++i) {
            now += ms * 1000;
            side.directPlay.update();
        }
    }
    // Till all that's on its way, and the answers to it, have come, and
    // what's sent again gets no further.
    void settle() {
        for (bool more = true; more;) {
            update();
            more = !in.empty();
            for (auto &[address, s] : strangers)
                more = (in.size() < 1000 && s.resend()) || more;
        }
    }
    uint32_t waits(uint32_t to = 0) { // the messages waiting for a player, its own if none is named
        const uint32_t at = side.mem(4);
        CHECK(side.call(17, {to ? to : player, at}) == 0); // GetMessageCount
        const uint32_t n = side.cpu.read32(at);
        side.process.memory().free(at);
        return n;
    }
    bool read(bool peek = false) {
        const uint32_t at = side.mem(12);
        side.cpu.write32(at + 8, 4096);
        const bool any = side.call(25, {at, at + 4, peek ? 9u : 1u, buffer, at + 8}) == 0; // Receive
        if (any) {
            size = side.cpu.read32(at + 8);
            from = side.cpu.read32(at);
        }
        side.process.memory().free(at);
        return any;
    }
    // The next message is the system's of `type`, for the player or group `id`.
    bool system(uint32_t type, uint32_t id = 0) {
        return read() && from == 0 && side.cpu.read32(buffer) == type && (!id || side.cpu.read32(buffer + 8) == id);
    }
    int readAll() {
        int n = 0;
        while (read())
            ++n;
        return n;
    }
};

// What a stranger sends that an end wouldn't is passed over, and what
// follows it is taken: names and data too long, players and groups that
// aren't its own or aren't there, events ahead of their turn.
static void testDirectPlayStrangers() {
    using S = Strangers;
    S host;
    host.host();
    CHECK(host.side.call(6, {host.side.mem(4), 0, 0, host.side.mem(4096), 1301, 0}) == 0x887700e6u); // DPERR_SENDTOOBIG
    const uint32_t groupAt = host.side.mem(4);
    CHECK(host.side.call(5, {groupAt, 0, 0, 0, 0}) == 0); // CreateGroup
    const uint32_t group = host.side.cpu.read32(groupAt);
    S::Stranger &s = host.join(0);
    S::Stranger &other = host.join(1);
    host.settle();
    CHECK(s.link == 2 && other.link == 3);
    s.resends = false;

    // A name or data too long, and an event too large for any.
    s.make(1, false, 60000, 0);
    s.make(1, false, 257, 0);
    s.make(1, false, 4, 1301);
    host.settle();
    CHECK(host.waits() == 0 && s.taken == 3);
    s.make(1, false, 256, 1300);
    host.settle();
    CHECK(host.system(3, s.id(1))); // DPSYS_CREATEPLAYERORGROUP
    s.event(S::Body(S::kName).u32(s.id(1)).text(4).text(257));
    s.event(S::Body(S::kMemberData).u32(s.id(1)).text(1301));
    for (const size_t size : {size_t(60000), size_t(1301), size_t(1300)}) {
        s.message(host.player, size, false);
        s.message(host.player, size, true);
    }
    host.settle();
    CHECK(host.read() && host.size == 1300 && host.read() && host.size == 1300 && !host.read());

    // An event with more to it than any has.
    s.event(S::Body(S::kDestroy).u32(s.id(1)).raw(S::Bytes(3000)));
    // A player that's the host's, another's or already there.
    const size_t before = other.had.size();
    const auto player = [](uint32_t id, uint32_t link) {
        return S::Body(S::kPlayer).u32(id).u32(link).u8(0).text(1).text(0).text(0);
    };
    s.event(player(1 << 16 | 9, 1));
    s.event(player(other.id(9), other.link));
    s.event(player(other.id(9), s.link));
    s.event(player(s.id(1), s.link));
    // No group has a player there isn't, nor is a player a group, nor a
    // group in itself.
    s.event(S::Body(S::kJoinGroup).u32(group).u32(s.id(2)));
    s.event(S::Body(S::kJoinGroup).u32(s.id(1)).u32(s.id(1)));
    s.event(S::Body(S::kJoinGroup).u32(host.player).u32(s.id(1)));
    s.event(S::Body(S::kJoinGroup).u32(group).u32(group));
    s.event(S::Body(S::kSubgroup).u32(group).u32(s.id(1)).u8(1));
    s.event(S::Body(S::kSubgroup).u32(s.id(1)).u32(group).u8(1));
    s.event(S::Body(S::kSubgroup).u32(group).u32(group).u8(1));
    host.settle();
    CHECK(host.waits() == 0 && other.had.size() == before);
    s.make(2, false);
    s.event(S::Body(S::kJoinGroup).u32(group).u32(s.id(2)));
    host.settle();
    CHECK(host.readAll() == 2 && other.had.size() == before + 2);
    // Nor does it speak for another's player, or change it.
    other.make(1, false);
    host.settle();
    CHECK(host.readAll() == 1);
    const size_t unchanged = other.had.size();
    const S::Body said = S::Body().u32(other.id(1)).u32(host.player).text(4);
    s.send(S::kData, said.b);
    s.event(S::Body(S::kMessage).raw(said.b));
    s.event(S::Body(S::kChat).raw(said.b));
    s.event(S::Body(S::kName).u32(other.id(1)).text(4).text(0));
    s.event(S::Body(S::kMemberData).u32(other.id(1)).text(4));
    s.event(S::Body(S::kDestroy).u32(other.id(1)));
    host.settle();
    CHECK(host.waits() == 0 && other.had.size() == unchanged && s.taken + 1 == s.next);

    // Ahead of their turn: some are kept, and the others taken when sent
    // again; and as many are kept the next time, though each came twice.
    for (int round = 0; round < 3; ++round) {
        const uint32_t first = s.next;
        const uint32_t last = first + 2999;
        const S::Body m = S::Body(S::kMessage).u32(s.id(1)).u32(host.player).text(1300);
        for (uint32_t n = first + 1; n <= last; ++n) {
            s.event(m, n);
            s.event(m, n);
            s.event(m, std::max(n, 3001u) - 3000); // which has been taken
        }
        host.settle();
        CHECK(s.taken == first - 1 && host.waits() == 0);
        s.event(m, first);
        host.settle();
        CHECK(s.taken >= first + 2000 && s.taken < last);
        for (uint32_t n = s.taken + 1; n <= last; ++n)
            s.event(m, n);
        s.next = last + 1;
        host.settle();
        CHECK(s.taken == last && host.readAll() == 3000);
    }
    // And so many on all the links together.
    std::vector<S::Stranger *> many;
    for (uint32_t n = 2; n < 42; ++n)
        many.push_back(&host.join(n));
    host.settle();
    for (S::Stranger *each : many)
        each->resends = false;
    const auto events = [&](uint32_t from, uint32_t to) {
        for (S::Stranger *each : many)
            for (uint32_t n = from; n <= to; ++n)
                each->event(S::Body(S::kDestroy).text(1300), n);
        host.settle();
    };
    events(2, 100);
    // But whoever has the most of them makes way for others with less: one
    // that loses the first of 40, and one of 150 small ones.
    for (uint32_t n = 1; n <= 40; ++n)
        s.event(S::Body(S::kDestroy).text(1300), s.next + n);
    other.resends = false;
    for (uint32_t n = 1; n <= 150; ++n)
        other.event(S::Body(S::kDestroy), other.next + n);
    host.settle();
    const uint32_t lost = s.next;
    const uint32_t lostSmall = other.next;
    s.event(S::Body(S::kDestroy), lost);
    other.event(S::Body(S::kDestroy), lostSmall);
    host.settle();
    CHECK(s.taken == lost + 40 && other.taken == lostSmall + 150);
    // Of the others' about as many of each are left, the first of them.
    events(2, 100);
    events(1, 1);
    uint32_t taken = 0;
    uint32_t least = 100;
    for (const S::Stranger *each : many) {
        taken += each->taken;
        least = std::min(least, each->taken);
    }
    CHECK(taken > 1500 && taken < 2500 && least > 40);
    // The one with the most doesn't give up one for a later one of its own.
    events(1, 99);
    CHECK(many.back()->taken == 99);
    events(1, 101);
    CHECK(many.back()->taken == 101);
}

// Who joins: an address that hasn't answered is sent next to nothing and
// takes nobody's place; one that has is sent the whole session, no more at
// once than it takes in.
static void testDirectPlayJoins() {
    using S = Strangers;
    S host;
    host.host();
    S::Stranger &sound = host.join(0);
    host.settle();
    CHECK(sound.count(S::kSynced) == 1);

    // An address that's made up: a welcome, one small event, a few times,
    // and no more, whatever is made of it; and nobody hears of it.
    const size_t heard = sound.had.size();
    S::Stranger *forged = &host.join(1, false);
    host.update();
    forged->make(1, false);
    forged->message(host.player, 4, false);
    host.update();
    CHECK(host.side.send(host.player, 0, "all") == 0 && host.side.send(host.player, 0, "all", 1) == 0);
    host.update(400);
    CHECK(forged->had.size() == 1 && !forged->last.count(S::kData) && !forged->last.count(S::kKeepAlive));
    CHECK(forged->kinds[S::kReliable] >= 8 && forged->bytes < 700); // each half second, as others are lost
    CHECK(host.waits() == 0 && sound.had.size() == heard);
    forged->acknowledge(1); // after five seconds it's too late
    host.settle();
    CHECK(forged->had.size() == 1 && sound.had.size() == heard);
    // With an answer, it's told of the session as it is by then.
    forged = &host.join(1, false);
    host.update();
    const uint32_t desc = host.side.sessionDesc("Tatooine");
    host.side.cpu.write32(desc + 0x28, 0);
    CHECK(host.side.call(31, {desc}) == 0); // SetSessionDesc
    host.update();
    CHECK(forged->had.size() == 1);
    forged->acknowledge(5); // more than it was sent
    host.update();
    CHECK(forged->had.size() == 1);
    // The same join once more, its welcome lost: that again; and then
    // nothing, once it has answered.
    const uint32_t number = forged->link;
    const auto again = [&](uint32_t nonce) {
        forged->send(S::kJoin, S::Body().raw(host.instance).u32(0).u32(nonce).b);
        host.update();
    };
    again(1);
    CHECK(forged->kinds[S::kWelcome] == 2 && forged->link == number);
    again(2); // another join of its
    CHECK(forged->kinds[S::kWelcome] == 3 && forged->link == number + 1);
    forged->acknowledge(1);
    forged->acknowledges = true;
    host.settle();
    CHECK(forged->count(S::kSession) == 1 && forged->had[1].back() == 'e' && forged->count(S::kPeer) == 3);
    CHECK(sound.count(S::kPeer) == 3 && forged->count(S::kSynced) == 1);
    const size_t had = forged->had.size();
    again(2);
    host.settle();
    CHECK(forged->kinds[S::kWelcome] == 3 && forged->had.size() == had && sound.count(S::kPeer) == 3);

    // Megabytes of players and groups, all of which reach one who joins,
    // and only so much at once.
    for (uint32_t n = 1; n <= 600; ++n)
        sound.make(n, n > 500, 256, 1300);
    for (uint32_t n = 501; n <= 600; ++n)
        for (uint32_t m = 1; m <= 10; ++m)
            sound.event(S::Body(S::kJoinGroup).u32(sound.id(n)).u32(sound.id(m)));
    sound.event(S::Body(S::kSubgroup).u32(sound.id(501)).u32(sound.id(502)).u8(1));
    host.settle();
    host.join(3, false);
    S::Stranger &late = host.join(2, false);
    host.update();
    late.acknowledge();
    host.update();
    CHECK(late.bytes > 100000 && late.bytes < 200000);
    const size_t datagrams = late.datagrams;
    host.update(150);
    CHECK(late.datagrams > datagrams && late.datagrams < datagrams + 60); // a few again, less and less often
    // What changes meanwhile it hears of too.
    sound.event(S::Body(S::kDestroy).u32(sound.id(1)));
    sound.event(S::Body(S::kDestroy).u32(sound.id(500)));
    sound.make(601, false);
    late.acknowledges = true;
    late.acknowledge();
    host.settle();
    const auto told = [&](uint32_t n) {
        return std::count_if(late.had.begin(), late.had.end(), [&](const S::Bytes &e) {
            return e[0] == S::kPlayer && readLE32(e.data() + 1) == sound.id(n);
        });
    };
    CHECK(told(1) == 1 && told(500) == 0 && told(601) > 0);
    CHECK(late.count(S::kPlayer) == 602 && late.count(S::kPeer) == 4); // its own number twice, and two others'
    CHECK(late.count(S::kJoinGroup) == 900 && late.count(S::kSubgroup) == 1 && late.count(S::kDestroy) == 2);
    CHECK(late.count(S::kSynced) == 1 && late.had.back()[0] == S::kSynced);
    // It reaches one who joins while others change what they have faster
    // than it can acknowledge.
    std::vector<S::Stranger *> restless;
    for (uint32_t n = 10; n < 16; ++n) {
        restless.push_back(&host.join(n));
        host.settle();
        restless.back()->make(1, true);
    }
    host.settle();
    S::Stranger &busy = host.join(4, false);
    host.update();
    busy.acknowledge(1);
    for (int i = 0; i < 200 && !busy.count(S::kSynced); ++i) {
        const uint32_t before = uint32_t(busy.had.size());
        for (S::Stranger *each : restless) {
            for (int n = 0; n < 200; ++n)
                each->event(S::Body(S::kName).u32(each->id(1)).text(4).text(0));
            each->resent = 0;
            each->resend();
        }
        host.update();
        busy.acknowledge(before);
    }
    CHECK(busy.count(S::kSynced) == 1 && busy.count(S::kPlayer) == 606 && busy.count(S::kName) > 1000);

    // So many of one IP, and in all: one more waits, for as long as it goes
    // on answering, till another leaves.
    S crowd;
    crowd.host();
    const uint32_t ip = 0x0b000001;
    for (uint32_t n = 100; n < 164; ++n)
        crowd.join(n, true, ip);
    crowd.settle();
    S::Stranger &waits = crowd.join(164, true, ip);
    S::Stranger &elsewhere = crowd.join(0);
    crowd.settle();
    CHECK(waits.link && waits.had.size() == 1 && elsewhere.count(S::kSynced) == 1);
    crowd.update(500);
    CHECK(waits.had.size() == 1);
    crowd.of(ip, 2100).send(S::kBye);
    crowd.update(50);
    crowd.settle();
    CHECK(waits.count(S::kSynced) == 1);
    for (uint32_t n = 200; n < 391; ++n)
        crowd.join(n);
    crowd.settle();
    // Each hears of itself, first, and once of all there are.
    for (const uint32_t n : {200u, 390u}) {
        const S::Stranger &one = crowd.of(0x0a000001u + n / 32, 2000 + n);
        CHECK(one.count(S::kSynced) == 1 && one.count(S::kPeer) == 1 + 256);
    }
    S::Stranger &last = crowd.join(400);
    crowd.settle();
    CHECK(last.link && last.had.size() == 1);
    elsewhere.send(S::kBye);
    crowd.update(50);
    crowd.settle();
    CHECK(last.count(S::kSynced) == 1);
}

// Joins from addresses that are made up, thousands before one who joins has
// time to answer: it gets in all the same, and they're soon forgotten.
static void testDirectPlayForgedJoins() {
    using S = Strangers;
    S host;
    host.host();
    uint32_t n = 0;
    const auto forge = [&](uint32_t many) {
        for (uint32_t i = 0; i < many; ++i, ++n)
            host.join(1 + n % 60000, false, 0x20000000 + n);
        host.update();
    };
    const auto sent = [&](const std::function<void()> &during) { // how many datagrams
        const size_t before = host.side.directPlay.traffic().sent;
        during();
        return host.side.directPlay.traffic().sent - before;
    };
    for (int i = 0; i < 25; ++i)
        forge(300);
    S::Stranger &sound = host.join(0, false);
    for (int i = 0; i < 13; ++i) // a quarter second's
        forge(300);
    CHECK(sound.had.size() == 1);
    sound.acknowledges = true;
    sound.acknowledge();
    host.settle();
    CHECK(sound.count(S::kSynced) == 1);
    // They're soon forgotten, and however many there are, only so many
    // are asked again in a second.
    host.update(1, 5100);
    CHECK(sent([&] { host.update(); }) < 10);
    for (int i = 0; i < 4; ++i)
        forge(300);
    host.update(1, 500);
    const size_t again = sent([&] { host.update(200); });
    CHECK(again > 1000 && again < 2600);
    // And one IP is sent only so much in a second.
    host.now = (host.now / 1000000 + 1) * 1000000;
    for (uint32_t i = 0; i < 1000; ++i)
        host.join(i, false, 0x0c000001);
    host.settle();
    size_t bytes = 0;
    for (uint32_t i = 0; i < 1000; ++i)
        bytes += host.of(0x0c000001, 2000 + i).bytes;
    CHECK(bytes > 14000 && bytes <= 16384);
    // And only so many are kept: a goodbye goes to each.
    for (int i = 0; i < 60; ++i)
        forge(300);
    CHECK(sound.count(S::kPeer) == 2 && host.waits() == 0);
    const auto close = [&] { CHECK(host.side.call(4, {}) == 0); }; // Close
    const size_t kept = sent(close);
    CHECK(kept > 4000 && kept < 8300);
    host.host();
    CHECK(sent(close) == 0); // none of them in the next session

    // One who joins a host by migration, which has the port they know from
    // then on, is asked again from there too.
    const auto network = net::LoopbackNetwork::create();
    PlaySide leaves(network);
    PlaySide hosts(network);
    uint64_t now = 100000;
    const auto pump = [&] {
        now += 5;
        leaves.directPlay.update();
        hosts.directPlay.update();
    };
    for (PlaySide *side : {&leaves, &hosts}) {
        side->directPlay.clock = [&] { return now; };
        side->directPlay.waiting = pump;
        CHECK(side->connect() == 1);
    }
    CHECK(leaves.call(24, {leaves.sessionDesc("Hoth", 4), 2}) == 0); // DPSESSION_MIGRATEHOST
    hosts.join(pump);
    CHECK(leaves.call(4, {}) == 0);
    pump();
    const uint32_t at = hosts.buffer(256);
    CHECK(hosts.call(22, {at, hosts.sizeAt}) == 0); // GetSessionDesc
    S::Body join;
    join.raw({'R', 'v', 'D', 'P', 1, S::kJoin});
    for (uint32_t i = 0; i < 16; ++i)
        join.u8(hosts.cpu.read8(at + 8 + i));
    const auto socket = network->open(0);
    socket->send(net::Address::broadcast(x86::kDirectPlayPort), join.u32(0).u32(1).b);
    for (int asked = 0; asked < 2; ++asked) {
        pump();
        net::Address from;
        S::Bytes last;
        while (socket->receive(from, last)) {}
        CHECK(from.port == x86::kDirectPlayPort && last.size() > 6 && last[5] == S::kReliable);
        now += 500;
    }
    // And let in, it hears all from there.
    const net::Address port = net::Address::broadcast(x86::kDirectPlayPort);
    socket->send(port, S::Body().raw({'R', 'v', 'D', 'P', 1, S::kAck}).u32(1).b);
    socket->send(port, S::Body().raw({'R', 'v', 'D', 'P', 1, S::kReliable}).u32(1).u8(S::kDestroy).u32(0).b);
    std::set<uint8_t> kinds;
    for (int i = 0; i < 600; ++i) {
        pump();
        net::Address from;
        S::Bytes b;
        while (socket->receive(from, b)) {
            CHECK(from.port == x86::kDirectPlayPort);
            kinds.insert(b[5]);
            if (b[5] == S::kReliable)
                socket->send(port, S::Body().raw({'R', 'v', 'D', 'P', 1, S::kAck}).u32(readLE32(b.data() + 6)).b);
        }
    }
    CHECK(kinds.count(S::kReliable) && kinds.count(S::kAck) && kinds.count(S::kKeepAlive));
}

// What one may make: players up to the session's most, players and groups
// and memberships up to so many in all, with a few left for others.
static void testDirectPlayLimits() {
    using S = Strangers;
    S host;
    host.host(3);
    const uint32_t id = host.side.mem(4);
    const auto create = [&] { return host.side.call(6, {id, 0, 0, 0, 0, 0}); }; // CreatePlayer
    S::Stranger *one = &host.join(0);
    S::Stranger *two = &host.join(1);
    host.settle();
    for (uint32_t n = 1; n <= 3; ++n)
        one->make(n, false);
    one->make(4, true); // a group isn't a player
    host.settle();
    CHECK(two->count(S::kPlayer) == 4 && one->count(S::kDestroy) == 1); // it's told its third has gone
    CHECK(one->had.back() == S::Body(S::kDestroy).u32(one->id(3)).b);
    CHECK(create() == 0x88770028u); // DPERR_CANTADDPLAYER
    one->event(S::Body(S::kDestroy).u32(one->id(1)));
    host.settle();
    CHECK(create() == 0 && create() == 0x88770028u);

    // Without a most, one that takes all there is leaves others a few.
    S large;
    large.host();
    one = &large.join(0);
    two = &large.join(1);
    large.settle();
    for (uint32_t n = 1; n <= 3000; ++n)
        one->make(n, true);
    large.settle();
    const size_t made = two->count(S::kPlayer);
    CHECK(made > 2000 && made < 2100 && one->count(S::kDestroy) == 3001 - made);
    for (uint32_t n = 1; n <= 10; ++n)
        two->make(n, false);
    large.settle();
    const size_t more = one->count(S::kPlayer) - 1;
    CHECK(more > 0 && more < 10);
    const auto createLarge = [&] { return large.side.call(6, {large.buffer, 0, 0, 0, 0, 0}); };
    CHECK(createLarge() == 0);
    int players = 1;
    while (players < 10 && createLarge() == 0)
        ++players;
    CHECK(players < 10 && createLarge() == 0x88770028u);
    // Memberships likewise, whoever's player it is: those another makes for
    // it take none of its own. Those of a group that goes are given back.
    for (uint32_t g = 101; g <= 104; ++g)
        one->event(S::Body(S::kJoinGroup).u32(one->id(g)).u32(two->id(1)));
    large.settle();
    const size_t before = two->had.size();
    for (uint32_t g = 1; g <= 100; ++g)
        for (uint32_t n = 1; n <= 100; ++n)
            one->event(S::Body(S::kSubgroup).u32(one->id(g)).u32(one->id(n)).u8(1));
    large.settle();
    const size_t memberships = two->had.size() - before;
    CHECK(memberships > 4000 && memberships < 4200);
    const auto join = [&](uint32_t g) {
        two->event(S::Body(S::kJoinGroup).u32(one->id(g)).u32(two->id(1)));
        large.settle();
        return one->had.back() == S::Body(S::kJoinGroup).u32(one->id(g)).u32(two->id(1)).b;
    };
    CHECK(join(1) && join(2));
    for (uint32_t g = 3; g < 20; ++g)
        join(g);
    CHECK(!join(20));
    // This end's own likewise, which its call answers.
    const auto enter = [&](uint32_t g) { return large.side.call(3, {one->id(g), large.player}); }; // AddPlayerToGroup
    uint32_t entered = 0;
    while (entered < 10 && enter(30 + entered) == 0)
        ++entered;
    CHECK(entered > 0 && entered < 10 && enter(30 + entered) == 0x88770028u);
    // One that puts another's player into its groups gets the room back, not the other.
    one->event(S::Body(S::kDestroy).u32(one->id(101)));
    CHECK(!join(20));
    one->event(S::Body(S::kDestroy).u32(one->id(20)));
    CHECK(join(21));
    // And when the session is left.
    CHECK(large.side.call(4, {}) == 0); // Close
    large.host(3);
    one = &large.join(0);
    two = &large.join(1);
    large.settle();
    for (size_t round = 1; round <= 30; ++round) {
        for (uint32_t n = 1; n <= 20; ++n)
            one->make(n, true);
        for (uint32_t g = 1; g <= 20; ++g)
            for (uint32_t n = 1; n <= 20; ++n)
                one->event(S::Body(S::kSubgroup).u32(one->id(g)).u32(one->id(n)).u8(1));
        large.settle();
        CHECK(two->count(S::kSubgroup) == 380 * round); // none in itself
        for (uint32_t n = 1; n <= 20 && round < 30; ++n)
            one->event(S::Body(S::kDestroy).u32(one->id(n)));
    }

    // Nor do players who come and go use them up.
    bool every = true;
    for (int n = 0; n < 5000; ++n)
        every = every && large.side.call(3, {one->id(1), large.player}) == 0 && // AddPlayerToGroup
                large.side.call(7, {one->id(1), large.player}) == 0;            // DeletePlayerFromGroup
    CHECK(every);

    // This end's ids come round again too, past those in use.
    uint32_t last = 0;
    bool own = true;
    for (int n = 0; n < 65540; ++n) {
        CHECK(host.side.call(5, {id, 0, 0, 0, 0}) == 0); // CreateGroup
        last = host.side.cpu.read32(id);
        own = own && last >> 16 == 1 && (last & 0xffff) && last != host.player;
        CHECK(host.side.call(8, {last}) == 0); // DestroyGroup
    }
    CHECK(own && (last & 0xffff) < 100);
}

// The messages the program leaves waiting: of the others' not guaranteed,
// the most of whoever sent the most are lost; the guaranteed, and word of
// players made and gone, wait to be sent again; and one that reads nothing
// for good loses them in the end, but not its session.
static void testDirectPlayQueue() {
    using S = Strangers;
    S host;
    host.host();
    S::Stranger *floods = &host.join(0);
    S::Stranger *other = &host.join(1);
    host.settle();
    floods->make(1, false);
    other->make(1, false);
    host.settle();
    CHECK(host.readAll() == 2);
    floods->message(host.player, 6, true);
    for (int n = 0; n < 8000; ++n) {
        other->message(host.player, 5, false);
        floods->message(host.player, 1300, false);
    }
    floods->message(host.player, 7, false);
    host.settle();
    CHECK(host.read() && host.size == 6);
    int others = 0;
    int left = 0;
    while (host.read())
        ++(host.size == 5 ? others : left);
    CHECK(others == 8000 && left > 0 && left < 4000 && host.size == 7);
    // Of many that send much, more than one's go at once, as all that wait
    // are gone through for it.
    S crowd;
    crowd.host();
    std::vector<S::Stranger *> many;
    for (uint32_t n = 0; n < 64; ++n) {
        many.push_back(&crowd.join(n));
        crowd.settle();
        many[n]->make(1, false);
    }
    crowd.settle();
    crowd.readAll();
    uint32_t waited = 0;
    uint32_t went = 0;
    for (int n = 0; n < 100 && !went; ++n) {
        for (S::Stranger *each : many)
            each->message(crowd.player, 1300, false);
        crowd.settle();
        const uint32_t now = crowd.waits();
        went = now < waited + 64 ? waited + 64 - now : 0;
        waited = now;
    }
    CHECK(went > 200 && went < 500);

    // As many guaranteed as there's room for (changes of a player's data,
    // the system's messages), and more. The other's still come.
    const auto data = [&](S::Stranger &s, uint8_t letter) {
        s.event(S::Body(S::kMemberData).u32(s.id(1)).text(1300, letter));
    };
    const auto fill = [&](S &all, S::Stranger &s, bool chats = false) {
        const uint32_t first = s.next;
        while (s.taken + 1 == s.next && s.next < first + 15000) {
            for (int n = 0; n < 50; ++n) {
                if (chats)
                    s.event(S::Body(S::kChat).u32(s.id(1)).u32(0).text(1300));
                else
                    data(s, uint8_t('a' + n % 10));
            }
            all.settle();
        }
        CHECK(s.next > first + 7000 && s.next < first + 13000);
    };
    fill(host, *floods);
    const uint32_t taken = floods->taken;
    other->message(host.player, 1300, false);
    other->message(host.player, 1300, true);
    other->event(S::Body(S::kDestroy).u32(other->id(1)));
    host.update();
    other->send(S::kBye);
    host.update(100);
    CHECK(floods->taken == taken); // not acknowledged, so it comes again
    CHECK(other->taken + 1 == other->next);
    int system = 0;
    int messages = 0;
    bool gone = false;
    bool inOrder = true;
    while (host.read()) {
        if (host.from) {
            ++messages;
        } else if (host.side.cpu.read32(host.buffer) == 5) {
            gone = true;
        } else {
            inOrder = inOrder && host.side.cpu.read8(host.buffer + 20) == uint8_t('a' + system % 50 % 10);
            ++system;
        }
    }
    CHECK(messages == 2 && gone && inOrder);
    CHECK(floods->taken + 1 == floods->next && system == int(floods->next) - 3); // all but the first two

    // One that has no more room for what comes sends without waiting, or
    // ends that all send much at once would wait for each other; but so
    // much and no more.
    fill(host, *floods);
    other = &host.join(2);
    S::Stranger &third = host.join(3);
    host.settle();
    other->make(1, false);
    third.make(1, false);
    host.settle();
    other->acknowledges = false;
    const uint32_t large = host.side.mem(1300);
    const auto sentTillItWaits = [&] {
        bool waits = false;
        host.waiting = [&] {
            waits = true;
            other->acknowledge();
        };
        int sent = 0;
        for (; sent < 20000 && !waits; ++sent) {
            CHECK(host.side.call(26, {host.player, other->id(1), 1, large, 1300}) == 0); // Send
            if (sent == 7000) {
                third.message(other->id(1), 4, true); // which it leaves room for
                host.update();
                CHECK(third.taken + 1 == third.next);
            }
        }
        host.waiting = {};
        other->acknowledges = true;
        other->acknowledge();
        host.settle();
        other->acknowledges = false;
        return sent;
    };
    const int most = sentTillItWaits();
    CHECK(most > 8000 && most < 10000 && other->count(S::kMessage) == size_t(most) + 1);
    host.readAll();
    const int asEver = sentTillItWaits();
    CHECK(asEver > 500 && asEver < 600);
    other->send(S::kBye);
    third.send(S::kBye);
    host.settle();
    host.readAll();

    // One that reads nothing any more, but looks: they're taken again after
    // a while.
    S::Stranger &quiet = host.join(4);
    host.settle();
    quiet.make(1, false);
    host.settle();
    CHECK(host.readAll() == 1);
    fill(host, *floods, true);
    const uint32_t stopped = floods->taken;
    host.update(300);
    CHECK(floods->taken == stopped && host.read(true));
    host.update(100);
    CHECK(floods->taken + 1 == floods->next);
    data(*floods, 'z');
    host.settle();
    CHECK(floods->taken + 1 == floods->next);
    const uint32_t held = host.waits();
    data(*floods, 'z');
    host.settle();
    CHECK(host.waits() == held);
    // Not another's, for which the flood's make way.
    for (int n = 0; n < 100; ++n)
        quiet.message(host.player, 1299, true);
    quiet.send(S::kBye);
    host.settle();
    CHECK(host.waits() < held);
    int kept = 0;
    while (host.read())
        kept += host.from ? 1 : 0;
    CHECK(kept == 100 && host.side.cpu.read32(host.buffer) == 5 &&
          host.side.cpu.read32(host.buffer + 8) == quiet.id(1));
    // And kept, once it reads again.
    data(*floods, 'z');
    host.settle();
    CHECK(host.waits() == 1 && host.read());

    // A player destroyed, or the session left, leaves room.
    const uint32_t second = host.side.createPlayer("Jan");
    const uint32_t bytes = host.side.mem(1300);
    const auto toSelf = [&] {
        for (int n = 0; n < 20000; ++n)
            CHECK(host.side.call(26, {host.player, second, 1, bytes, 1300}) == 0); // Send
        return host.waits(second);
    };
    const auto messagesTo = [&](S::Stranger &s, uint32_t to) {
        while (s.taken + 1 == s.next) {
            for (int n = 0; n < 50; ++n)
                s.message(to, 1300, true);
            host.settle();
        }
    };
    messagesTo(*floods, second);
    const uint32_t full = toSelf();
    CHECK(full < 13000);
    CHECK(host.side.call(9, {second}) == 0); // DestroyPlayer
    host.update(2);
    CHECK(floods->taken + 1 == floods->next && host.waits() == 0);
    const auto looseWait = [&] {
        const uint32_t before = host.waits();
        for (int n = 0; n < 3000; ++n)
            floods->message(host.player, 1300, false);
        host.settle();
        return host.waits() == before + 3000;
    };
    CHECK(looseWait());
    fill(host, *floods);
    CHECK(host.side.call(4, {}) == 0); // Close
    host.now += 10000000;
    host.host();
    floods = &host.join(0);
    host.settle();
    CHECK(floods->link == 2);
    floods->make(1, false);
    CHECK(looseWait());
    fill(host, *floods);
    // One that leaves with no room for more: its player has gone all the same.
    const uint32_t gonePlayer = floods->id(1);
    floods->send(S::kBye);
    host.settle();
    host.readAll();
    CHECK(host.from == 0 && host.side.cpu.read32(host.buffer) == 5 &&
          host.side.cpu.read32(host.buffer + 8) == gonePlayer);
}

// Guaranteed messages to one slow to acknowledge them wait, the program's
// own Send too; one that acknowledges none is lost, though it's heard
// from; and what others send meanwhile isn't.
static void testDirectPlaySlowLinks() {
    using S = Strangers;
    S host;
    host.host();
    S::Stranger *slow = &host.join(0);
    host.settle();
    slow->make(1, false);
    host.settle();
    CHECK(host.readAll() == 1);
    const uint32_t bytes = host.side.mem(1300);
    const auto send = [&](S &from, uint32_t n) {
        from.side.cpu.write32(bytes, n);
        return from.side.call(26, {from.player, 0, 1, bytes, 1300}); // Send
    };
    // 6 MB: each Send waits while there's too much on its way.
    slow->acknowledges = false;
    const size_t had = slow->had.size();
    size_t most = 0;
    uint32_t n = 0;
    host.waiting = [&] {
        most = std::max(most, n - (slow->had.size() - had));
        slow->acknowledge();
    };
    const uint64_t start = host.now;
    for (; n < 5000; ++n)
        CHECK(send(host, n) == 0);
    slow->acknowledges = true;
    slow->acknowledge();
    host.settle();
    CHECK(slow->had.size() == had + 5000 && most > 400 && most < 800);
    bool inOrder = true;
    for (uint32_t i = 0; i < 5000; ++i)
        inOrder = inOrder && slow->had.size() > had + i && readLE32(slow->had[had + i].data() + 13) == i;
    CHECK(inOrder && host.now - start < 10000000);
    // And any call that tells the others of a change, or of a chat.
    slow->acknowledges = false;
    bool waited = false;
    host.waiting = [&] {
        waited = true;
        slow->acknowledge();
    };
    int room = 0; // the messages that go without waiting
    while (!waited) {
        CHECK(send(host, 0) == 0);
        room += waited ? 0 : 1;
    }
    const uint32_t made = host.side.mem(4);
    CHECK(host.side.call(5, {made, 0, 0, 0, 0}) == 0); // CreateGroup
    const uint32_t group = host.side.cpu.read32(made);
    const uint32_t desc = host.side.sessionDesc("Tatooine");
    host.side.cpu.write32(desc + 0x28, 0); // as many players as before
    const uint32_t name = host.side.buffer(16);
    const uint32_t chat = host.side.buffer(12);
    host.side.cpu.write32(chat, 12);
    host.side.cpu.write32(chat + 8, host.side.text("hello"));
    const auto waitsIn = [&](int method, const std::vector<uint32_t> &args) {
        slow->acknowledges = true;
        slow->acknowledge();
        host.settle();
        slow->acknowledges = false;
        for (int i = 0; i < room; ++i)
            CHECK(send(host, 0) == 0);
        waited = false;
        return host.side.call(method, args) == 0 && waited;
    };
    CHECK(waitsIn(3, {group, host.player}));        // AddPlayerToGroup
    CHECK(waitsIn(7, {group, host.player}));        // DeletePlayerFromGroup
    CHECK(waitsIn(30, {host.player, name, 0}));     // SetPlayerName
    CHECK(waitsIn(29, {host.player, bytes, 4, 0})); // SetPlayerData
    CHECK(waitsIn(31, {desc}));                     // SetSessionDesc
    CHECK(waitsIn(40, {host.player, 0, 0, chat}));  // SendChatMessage
    CHECK(waitsIn(8, {group}));                     // DestroyGroup
    slow->acknowledges = true;
    slow->acknowledge();
    host.settle();

    // It's heard from but acknowledges nothing: lost, with one event or
    // with as many as wait.
    host.waiting = [&] { slow->send(S::kKeepAlive); };
    slow->acknowledges = false;
    const uint64_t silent = host.now;
    const size_t datagrams = slow->datagrams;
    for (n = 0; n < 1000; ++n)
        CHECK(send(host, n) == 0);
    CHECK(host.now - silent > 14000000 && host.now - silent < 16000000);
    CHECK(slow->datagrams - datagrams < 1300 && host.system(5)); // DPSYS_DESTROYPLAYERORGROUP
    slow = &host.join(0);
    host.settle();
    slow->make(1, false);
    host.settle();
    // Calls make events that go at once, however long since the last
    // update; and one not acknowledged goes again soon, however long the
    // last took.
    slow->acknowledges = false;
    host.now += 100000;
    const size_t before = slow->had.size();
    host.side.createPlayer("Mara");
    host.side.createPlayer("Jan");
    CHECK(slow->had.size() == before + 2);
    host.update(200);
    slow->acknowledge();
    host.update();
    host.side.createPlayer("Tavion");
    const size_t once = slow->datagrams;
    host.update(14);
    CHECK(slow->had.size() == before + 3 && slow->datagrams == once + 1);
    slow->acknowledge();
    host.settle();
    CHECK(host.system(3) && send(host, 0) == 0);
    for (int i = 0; i < 14; ++i) {
        slow->send(S::kKeepAlive);
        host.update(50);
    }
    CHECK(host.waits() == 0 && host.readAll() == 3); // the others' of this end
    host.update(100);
    CHECK(host.system(5));

    // Passed on for others: of each one's no more than goes out at once
    // waits on a link, but one that takes nothing isn't waited for, till so
    // much waits for it; and once it has caught up it's as any other.
    S uneven;
    uneven.host();
    S::Stranger &sends = uneven.join(0);
    S::Stranger &stalls = uneven.join(1);
    S::Stranger &hears = uneven.join(2);
    uneven.settle();
    sends.make(1, false);
    uneven.settle();
    const auto rename = [&](int times) {
        const uint32_t first = sends.taken;
        for (int i = 0; i < times; ++i)
            sends.event(S::Body(S::kName).u32(sends.id(1)).text(4).text(0));
        uneven.settle();
        return sends.taken - first;
    };
    for (int round = 0; round < 2; ++round) {
        stalls.acknowledges = false;
        const uint32_t atOnce = rename(500);
        CHECK(atOnce > 300 && atOnce < 400);
        uneven.update(250);
        uneven.settle();
        CHECK(sends.taken + 1 == sends.next && hears.count(S::kName) == sends.taken - 1);
        stalls.acknowledge(); // which isn't all there is for it yet
        CHECK(rename(500) == 500);
        // Nor does it let one fill the others' links.
        hears.acknowledges = false;
        const uint32_t more = rename(500);
        CHECK(more > 300 && more < 400);
        hears.acknowledges = true;
        hears.acknowledge();
        uneven.settle();
        CHECK(sends.taken + 1 == sends.next);
        const uint32_t most = rename(2000);
        CHECK(most > 500 && most < 1000);
        stalls.acknowledges = true;
        stalls.acknowledge();
        uneven.settle();
        CHECK(sends.taken + 1 == sends.next && stalls.count(S::kName) == sends.taken - 1);
    }

    // One that goes on taking what there is isn't stuck, however far behind
    // a flood it is.
    S behind;
    behind.host();
    std::vector<S::Stranger *> flood;
    for (uint32_t i = 0; i < 9; ++i)
        flood.push_back(&behind.join(i));
    behind.settle();
    for (S::Stranger *s : flood)
        s->make(1, false);
    behind.settle();
    S::Stranger &lags = *flood.back();
    flood.pop_back();
    lags.acknowledges = false;
    for (int round = 0; round < 40; ++round) {
        const uint32_t had = uint32_t(lags.had.size());
        for (S::Stranger *s : flood)
            for (int i = 0; i < 100; ++i)
                s->event(S::Body(S::kName).u32(s->id(1)).text(4).text(0));
        behind.update(1, 400);
        lags.acknowledge(had);
    }
    size_t passedOn = 0;
    for (const S::Stranger *s : flood)
        passedOn += s->taken;
    CHECK(lags.had.size() > 5000 && passedOn - lags.had.size() > 2000 && passedOn - lags.had.size() < 3200);

    // Nor is one who joins and falls silent told more for being stuck, so
    // some of them take little of the room.
    S untold;
    untold.host();
    S::Stranger &speaks = untold.join(0);
    untold.settle();
    for (uint32_t i = 1; i <= 600; ++i)
        speaks.make(i, false, 256, 1300);
    untold.settle();
    for (uint32_t i = 1; i <= 10; ++i)
        untold.join(i, false).acknowledges = false;
    untold.settle();
    for (uint32_t i = 1; i <= 10; ++i)
        untold.of(0x0a000001u, 2000 + i).acknowledge(1);
    untold.update(200);
    for (int i = 0; i < 500; ++i)
        speaks.event(S::Body(S::kName).u32(speaks.id(1)).text(4).text(0));
    untold.settle();
    CHECK(speaks.taken + 1 == speaks.next);

    // So much in all too, but always a little of each one's; and theirs
    // isn't lost for want of room.
    std::vector<S::Stranger *> senders;
    for (uint32_t i = 1; i <= 60; ++i)
        senders.push_back(&host.join(i));
    S::Stranger &deaf = host.join(70);
    host.settle();
    deaf.make(1, false);
    for (S::Stranger *s : senders)
        s->make(1, false);
    host.settle();
    deaf.acknowledges = false;
    const auto burst = [&](S::Stranger &s) {
        for (int i = 0; i < 200; ++i) {
            s.message(deaf.id(1), 1300, true);
            if (i % 50 == 49)
                host.settle();
        }
    };
    for (S::Stranger *s : senders)
        burst(*s);
    size_t all = 0;
    for (const S::Stranger *s : senders)
        all += s->taken;
    CHECK(all > 4000 && all < 7000 && senders.back()->taken > 2 && senders.back()->taken < 100);
    // One who joins now is told of the session all the same.
    S::Stranger &late = host.join(71);
    host.settle();
    host.update(20);
    CHECK(late.count(S::kSynced) == 1 && late.count(S::kPlayer) == 65);
    for (int i = 0; i < 16; ++i) {
        for (S::Stranger *s : senders)
            s->send(S::kKeepAlive);
        late.send(S::kKeepAlive);
        host.update(50);
    }
    host.settle();
    CHECK(late.count(S::kDestroy) == 1);
    for (const S::Stranger *s : senders)
        CHECK(s->taken + 1 == s->next);

    // However full it is, and however many use what's kept for each, there's
    // room for one event more of the last, the largest there is and passed
    // on to all; and what goes over many links counts for more.
    S many;
    many.host();
    for (uint32_t i = 0; i < 250; ++i)
        many.join(i);
    many.settle();
    const auto nth = [&](uint32_t i) -> S::Stranger & { return many.of(0x0a000001u + i / 32, 2000 + i); };
    nth(0).make(1, false);
    for (uint32_t i = 1; i < 60; ++i)
        nth(i).make(1, false);
    many.settle();
    nth(0).acknowledges = false;
    for (int n = 0; n < 200; ++n) {
        for (uint32_t i = 1; i < 60; ++i)
            nth(i).message(nth(0).id(1), 1300, true);
        if (n % 50 == 49)
            many.settle();
    }
    CHECK(nth(59).taken + 1 < nth(59).next);
    for (uint32_t i = 60; i < 249; ++i) {
        nth(i).make(1, false);
        nth(i).make(2, false);
        many.settle();
    }
    CHECK(nth(248).taken == 1);
    nth(249).make(1, false, 256, 1300);
    many.settle();
    CHECK(nth(249).taken == 1);
    nth(0).send(S::kBye);
    many.settle();
    for (uint32_t i = 1; i < 250; ++i)
        nth(i).acknowledges = false;
    const uint32_t others = nth(1).taken;
    for (int n = 0; n < 1000; ++n)
        nth(1).event(S::Body(S::kName).u32(nth(1).id(1)).text(4).text(0));
    many.settle();
    CHECK(nth(1).taken - others > 80 && nth(1).taken - others < 110);

    // The session told to many who then fall silent, and the coming and
    // going of more: so much in all too, whoever's it is.
    S crowd;
    crowd.host();
    S::Stranger &one = crowd.join(0);
    crowd.settle();
    for (uint32_t i = 1; i <= 100; ++i)
        one.make(i, false, 256, 1300);
    crowd.settle();
    for (uint32_t i = 1; i <= 200; ++i)
        crowd.join(i, false);
    crowd.settle();
    for (uint32_t i = 1; i <= 200; ++i) {
        crowd.of(0x0a000001u + i / 32, 2000 + i).acknowledge(1);
        crowd.update(1, 1);
    }
    crowd.settle();
    size_t told = 0;
    size_t begun = 0;
    for (uint32_t i = 1; i <= 200; ++i) {
        const S::Stranger &joins = crowd.of(0x0a000001u + i / 32, 2000 + i);
        told += joins.bytes;
        begun += joins.count(S::kSession);
    }
    CHECK(told > 4000000 && told < 12000000 && begun == 200); // of 32 MB
    for (uint32_t round = 0; round < 30; ++round) {
        const auto ip = [&](uint32_t i) { return 0x0b000000u + 100 * round + i; };
        for (uint32_t i = 300; i < 350; ++i) {
            S::Stranger &comes = crowd.join(i, false, ip(i));
            comes.acknowledge(1);
        }
        crowd.update();
        for (uint32_t i = 300; i < 350; ++i)
            crowd.of(ip(i), 2000 + i).send(S::kBye);
    }
    S::Stranger &comes = crowd.join(300, false);
    comes.acknowledge(1);
    crowd.settle();
    CHECK(comes.had.size() == 1);
    // Till they're lost.
    for (int i = 0; i < 20; ++i) {
        one.send(S::kKeepAlive);
        crowd.update(1, 1000);
    }
    S::Stranger &after = crowd.join(301);
    crowd.settle();
    CHECK(after.count(S::kSynced) == 1 && after.count(S::kPlayer) == 101);
    // The others hear of each who goes only if they heard of it; and this
    // one of itself twice, and of the last.
    CHECK(one.count(S::kPeer) == 3 + one.count(S::kPeerGone));
}

// What's sent again on a link, and when it's lost: the more that's
// acknowledged the more, and less and less often to one gone quiet.
static void testDirectPlayResending() {
    using S = Strangers;
    S host;
    host.host();
    S::Stranger &other = host.join(0);
    host.settle();
    other.make(1, false);
    host.settle();
    host.readAll();
    const uint32_t bytes = host.side.mem(1300);
    const auto send = [&](uint32_t size, int times = 1) {
        for (int i = 0; i < times; ++i)
            CHECK(host.side.call(26, {host.player, 0, 1, bytes, size}) == 0); // Send
    };
    size_t before = 0;
    const auto start = [&] {
        host.settle();
        before = other.kinds[S::kReliable];
    };
    const auto sent = [&] { return other.kinds[S::kReliable] - before; }; // of late
    other.acknowledges = false;

    // One event: three times each quarter second, then each time twice as
    // late, but no later than after two seconds.
    start();
    send(4);
    host.update(39);
    CHECK(sent() == 4);
    host.update(260);
    CHECK(sent() == 7);
    host.update(360);
    CHECK(sent() == 11);
    other.acknowledge();

    // Many: a few each time none is acknowledged, and a few for each that is.
    host.update(50);
    other.acknowledge();
    start();
    send(4, 100);
    host.update();
    CHECK(sent() == 100);
    host.update(13);
    const size_t unasked = sent() - 100;
    CHECK(unasked >= 4 && unasked <= 20);
    host.update(10);
    const uint32_t had = uint32_t(other.had.size());
    other.acknowledge(had - 90);
    host.update();
    const size_t asked = sent() - 100 - unasked;
    CHECK(asked >= 30 && asked <= 70);
    other.acknowledge();
    host.settle();
    // However many were, one that acknowledges little more is sent only so
    // many again, and one that falls silent only what's late twice, and
    // then a few.
    for (const bool silent : {false, true}) {
        other.acknowledges = true;
        send(4, 3000);
        host.settle();
        other.acknowledges = false;
        uint32_t taken = uint32_t(other.had.size());
        start();
        send(4, 300);
        for (int i = 0; i < 24; ++i) {
            if (!silent)
                other.acknowledge(++taken);
            host.update(25);
        }
        CHECK(silent ? sent() > 900 && sent() < 1000 : sent() > 1300 && sent() < 2000);
        if (silent) {
            const size_t late = sent();
            host.update(100); // two seconds
            CHECK(sent() - late == 8);
        }
        other.acknowledge();
        host.settle();
    }
    // One that acknowledges what still waits to be sent isn't heeded.
    start();
    const size_t last = other.had.size() + 200;
    send(1300, 200);
    const size_t atOnce = sent();
    CHECK(atOnce > 90 && atOnce < 150);
    other.acknowledge(uint32_t(last));
    other.acknowledge(uint32_t(last - 200 + atOnce + 1));
    host.update();
    CHECK(sent() == atOnce);
    other.acknowledges = true;
    other.acknowledge();
    host.settle();
    CHECK(other.had.size() == last);

    // What comes in one update is acknowledged once.
    const size_t acknowledged = other.kinds[S::kAck];
    for (int i = 0; i < 50; ++i)
        other.message(host.player, 4, true);
    host.update();
    CHECK(other.kinds[S::kAck] == acknowledged + 1 && other.taken + 1 == other.next && host.readAll() == 50);

    // With nothing to say, each end is heard from every second; one that
    // is stays, and one that isn't for 15 is lost.
    const size_t alive = other.kinds[S::kKeepAlive];
    for (int i = 0; i < 60; ++i) {
        other.send(S::kKeepAlive);
        host.update(50);
    }
    CHECK(other.kinds[S::kKeepAlive] - alive >= 55 && other.kinds[S::kKeepAlive] - alive <= 61);
    host.update(690);
    CHECK(host.waits() == 0);
    host.update(20);
    CHECK(host.system(5)); // DPSYS_DESTROYPLAYERORGROUP

    // One that acknowledges one event at a time is lost once others wait
    // too long for the room it takes: this end's Send.
    S::Stranger &slow = host.join(1);
    host.settle();
    slow.make(1, false);
    host.settle();
    CHECK(host.system(3));
    slow.acknowledges = false;
    uint32_t taken = uint32_t(slow.had.size());
    host.waiting = [&] {
        if (host.now / 5000 % 20 == 0) // each tenth of a second
            slow.acknowledge(++taken);
    };
    uint64_t longest = 0;
    const uint64_t held = host.now;
    for (int i = 0; i < 2000; ++i) {
        const uint64_t called = host.now;
        send(1300);
        longest = std::max(longest, host.now - called);
    }
    CHECK(host.system(5) && longest < 1000000 && host.now - held > 22000000 && host.now - held < 24000000);
    // Or what another sends to it.
    S::Stranger &sends = host.join(2);
    S::Stranger &takes = host.join(3);
    host.settle();
    takes.make(1, false);
    sends.make(1, false);
    host.settle();
    host.readAll();
    takes.acknowledges = false;
    taken = uint32_t(takes.had.size());
    const uint64_t passed = host.now;
    for (int i = 0; i < 1000; ++i)
        sends.message(takes.id(1), 1300, true);
    host.settle();
    while (!sends.count(S::kDestroy) && host.now - passed < 60000000) {
        takes.acknowledge(++taken);
        sends.resent = 0;
        sends.resend();
        host.update(15);
    }
    CHECK(host.now - passed > 22000000 && host.now - passed < 24000000);
    host.settle();
    CHECK(sends.taken + 1 == sends.next && host.readAll() == 1);
    // But while nobody waits it stays, however long the last event has waited.
    S::Stranger &stays = host.join(4);
    host.settle();
    stays.make(1, false);
    host.settle();
    CHECK(host.system(3));
    stays.acknowledges = false;
    taken = uint32_t(stays.had.size());
    const uint32_t all = taken + 400;
    const uint64_t queued = host.now;
    send(1300, 400);
    CHECK(host.now == queued);
    while (taken < all) {
        stays.acknowledge(++taken);
        sends.send(S::kKeepAlive);
        host.update(5);
    }
    host.update();
    CHECK(stays.had.size() == all && host.waits() == 0 && host.now - queued > 35000000);
}

// Close waits a little for what was sent guaranteed by then to arrive, and
// no longer.
static void testDirectPlayClose() {
    using S = Strangers;
    for (const bool answers : {true, false}) {
        S host;
        host.host();
        S::Stranger &takes = host.join(0);
        S::Stranger &sends = host.join(1);
        host.settle();
        takes.make(1, false);
        sends.make(1, false);
        host.settle();
        takes.acknowledges = false;
        const uint32_t bytes = host.side.mem(1300);
        for (int n = 0; n < 300; ++n)
            CHECK(host.side.call(26, {host.player, takes.id(1), 1, bytes, 1300}) == 0); // Send
        host.waiting = [&] {
            sends.message(takes.id(1), 4, true); // there's always more to pass on
            if (answers)
                takes.acknowledge();
        };
        S::Stranger &joins = host.join(2, false);
        host.side.directPlay.update();
        const uint64_t start = host.now;
        CHECK(host.side.call(4, {}) == 0 && takes.kinds[S::kBye] == 1 && joins.kinds[S::kBye] == 1); // Close
        const uint64_t took = host.now - start;
        CHECK(answers ? takes.count(S::kMessage) >= 300 && took < 100000 : took >= 2000000 && took < 2100000);
    }
}

// However much comes, an update goes on for so long and no longer; the
// next goes on from there. Each look at the clock here takes a tenth of a
// millisecond.
static void testDirectPlayTime() {
    using S = Strangers;
    S host;
    host.host();
    uint64_t longest = 0;
    const auto settle = [&](uint64_t perCall = 100) {
        host.perCall = perCall;
        int updates = 0;
        do {
            const uint64_t before = host.now;
            host.side.directPlay.update();
            longest = std::max(longest, host.now - before);
            ++updates;
        } while (!host.in.empty() || updates < 5);
        host.perCall = 0;
        return updates;
    };
    S::Stranger &one = host.join(0);
    host.settle();
    // Searches; players made; and those told to one who joins.
    const auto search = [&] {
        for (uint32_t n = 0; n < 900; ++n)
            host.of(0x0c000001u + n, 3000).send(S::kSearch, S::Bytes(16));
    };
    search();
    CHECK(settle() > 5);
    bool answered = true;
    for (uint32_t n = 0; n < 900; ++n)
        answered = answered && host.of(0x0c000001u + n, 3000).datagrams == 1;
    CHECK(answered);
    for (uint32_t n = 1; n <= 200; ++n)
        one.make(n, false);
    settle();
    CHECK(host.waits() == 200);
    S::Stranger &two = host.join(1);
    settle();
    host.settle();
    CHECK(two.count(S::kPlayer) == 201 && two.count(S::kSynced) == 1);
    // Many who haven't answered yet, all to be asked again.
    for (uint32_t n = 0; n < 1000; ++n)
        host.join(n, false, 0x0d000001 + n);
    settle();
    one.send(S::kKeepAlive);
    two.send(S::kKeepAlive);
    host.now += 2500000;
    settle();
    CHECK(host.of(0x0d000001, 2000).kinds[S::kReliable] == 2);
    // Many events whose turn comes at once.
    const uint32_t first = one.next;
    for (uint32_t n = first + 1; n < first + 200; ++n)
        one.event(S::Body(S::kName).u32(one.id(1)).text(4).text(0), n);
    host.settle();
    one.event(S::Body(S::kName).u32(one.id(1)).text(4).text(0), first);
    settle();
    host.settle();
    CHECK(host.waits() == 400);
    // An acknowledgement that lets many more go.
    two.acknowledges = false;
    for (int n = 0; n < 600; ++n)
        host.side.send(host.player, two.id(1), "");
    two.make(1, false);
    host.settle();
    for (int n = 0; n < 600; ++n)
        host.side.send(host.player, two.id(1), "x", 1);
    two.acknowledge();
    settle();
    two.acknowledges = true;
    two.acknowledge();
    settle();
    host.settle();
    CHECK(two.count(S::kMessage) == 600);
    // With no time left for anything else, a link's events still go on.
    const size_t had = two.had.size();
    host.side.send(host.player, two.id(1), "x", 1);
    host.side.send(host.player, two.id(1), "x", 1);
    for (int i = 0; i < 5; ++i) {
        search();
        host.perCall = 100;
        host.side.directPlay.update();
        host.perCall = 0;
    }
    CHECK(two.had.size() == had + 2);
    host.settle();
    host.perCall = 20000; // no time from the start
    host.side.send(host.player, two.id(1), "x", 1);
    host.perCall = 0;
    CHECK(two.had.size() == had + 3);
    host.settle();
    // And one who joins is told more of the session.
    const S::Stranger &comes = host.join(70);
    for (int i = 0; i < 60; ++i) {
        if (host.in.size() < 300)
            search();
        host.perCall = 100;
        host.side.directPlay.update();
        host.perCall = 0;
    }
    CHECK(comes.count(S::kSession) == 1 && comes.had.size() > 4);
    host.settle();
    // Nor does what's sent again take it all, though the first always goes.
    two.acknowledges = false;
    for (int n = 0; n < 300; ++n)
        host.side.send(host.player, two.id(1), "x", 1);
    const size_t reliable = two.kinds[S::kReliable];
    host.now += 300000;
    host.perCall = 100;
    host.side.directPlay.update();
    const size_t again = two.kinds[S::kReliable] - reliable;
    CHECK(again > 30 && again < 200);
    host.now += 300000;
    for (int n = 0; n < 2000; ++n)
        one.send(S::kKeepAlive);
    host.side.directPlay.update();
    CHECK(!host.in.empty() && two.kinds[S::kReliable] == reliable + again + 1);
    host.perCall = 0;
    two.acknowledges = true;
    two.acknowledge();
    host.settle();
    // Many lost at once, with their players.
    for (uint32_t n = 2; n < 62; ++n)
        host.join(n);
    host.settle();
    for (uint32_t n = 2; n < 62; ++n)
        for (uint32_t m = 1; m <= 20; ++m)
            host.of(0x0a000001u + n / 32, uint16_t(2000 + n)).make(m, true);
    host.settle();
    CHECK(two.count(S::kPlayer) == 1401);
    for (uint32_t n = 2; n < 62; ++n)
        host.of(0x0a000001u + n / 32, uint16_t(2000 + n)).acknowledges = false;
    while (!two.count(S::kDestroy) && host.now < 2000000000) {
        one.send(S::kKeepAlive);
        two.send(S::kKeepAlive);
        host.now += 500000;
        settle(5); // each is told to dozens
    }
    host.update(100);
    CHECK(two.count(S::kDestroy) == 1200);
    CHECK(longest > 10000 && longest < 25000);
}

// Searches: an answer is a datagram that goes unbroken, however many
// players there are, and only so many a second list them; and what's found
// is only what was asked for, one session at an address, so many of an IP.
static void testDirectPlaySearches() {
    using S = Strangers;
    S host;
    host.host();
    S::Stranger &one = host.join(0);
    host.settle();
    for (uint32_t n = 1; n <= 50; ++n)
        one.make(n, n == 2, n == 1 ? 200 : 20, 1300);
    host.settle();
    S::Stranger &asks = host.of(0x0c000001u, 3000);
    const auto nextSecond = [&] { host.now = (host.now / 1000000 + 1) * 1000000; };
    const auto listed = [](S::Stranger &s) { // the players the last answer lists; their count follows the session
        const S::Bytes &answer = s.last[S::kFound];
        CHECK(answer.size() <= 1300 && answer.size() >= 80);
        return answer.size() < 80 ? 0 : readLE32(answer.data() + 6 + 64 + 6);
    };
    asks.send(S::kSearch, S::Bytes(16));
    host.settle();
    const uint32_t players = listed(asks);
    CHECK(players > 15 && players < 30);
    nextSecond();
    for (uint32_t n = 1; n <= 200; ++n)
        host.of(0x0c000001u + n, 3000).send(S::kSearch, S::Bytes(16));
    // Nor does one IP, which others may ask in the name of, get more than
    // so much; a join of its waits for the next.
    const size_t before = asks.bytes;
    for (int n = 0; n < 1000; ++n)
        asks.send(S::kSearch, S::Bytes(16));
    S::Stranger &joins = host.join(5, true, asks.address.ip);
    S::Stranger &alike = host.of(asks.address.ip + (1u << 20), 3000);
    alike.send(S::kSearch, S::Bytes(16));
    host.settle();
    CHECK(alike.last.count(S::kFound) == 1);
    int full = 0;
    for (uint32_t n = 1; n <= 200; ++n)
        full += listed(host.of(0x0c000001u + n, 3000)) == players ? 1 : 0;
    CHECK(full == 64);
    CHECK(asks.bytes - before > 14000 && asks.bytes - before < 17000 && listed(asks) == 0 && !joins.link);
    // Those it wasn't sent aren't counted as answered.
    nextSecond();
    for (int n = 0; n < 1000; ++n)
        asks.send(S::kSearch, S::Bytes(16));
    for (uint32_t n = 1; n <= 200; ++n)
        host.of(0x0c000001u + n, 3000).send(S::kSearch, S::Bytes(16));
    host.settle();
    full = 0;
    for (uint32_t n = 1; n <= 200; ++n)
        full += listed(host.of(0x0c000001u + n, 3000)) == players ? 1 : 0;
    CHECK(full > 40 && full < 64);
    nextSecond();
    asks.send(S::kSearch, S::Bytes(16));
    joins.send(S::kJoin, S::Body().raw(host.instance).u32(0).u32(1).b);
    host.settle();
    CHECK(joins.link && listed(asks) == players);

    // One that takes nobody more says so.
    for (const uint32_t flags : {1u, 0x20u}) { // DPSESSION_NEWPLAYERSDISABLED, DPSESSION_JOINDISABLED
        S shut;
        shut.host(0, flags);
        S::Stranger &refused = shut.join(0);
        shut.settle();
        CHECK(refused.last[S::kRefused] ==
              S::Body().raw({'R', 'v', 'D', 'P', 1, S::kRefused}).u32(1).u32(0x8877014au).b);
        CHECK(!refused.link);
    }

    // The other way: what answers a search.
    S asking;
    const auto session = [](uint32_t n) {
        return S::Body().u32(0).u32(n).raw(S::Bytes(12)).raw(S::Bytes(16, 0x11)).raw(S::Bytes(24)).text(4);
    };
    const auto answer = [&](const net::Address &a, uint32_t n) {
        asking.of(a).send(S::kFound, S::Body(session(n)).u32(0).b);
    };
    std::vector<uint32_t> found;             // their numbers
    std::function<void()> meanwhile = [] {}; // what happens when the first is listed
    const uint32_t sessions = asking.side.cpu.addNative("test!EnumSessions", [&](x86::Cpu &c) {
        const bool any = c.arg(0) != 0;
        if (any)
            found.push_back(c.read32(c.arg(0) + 8)); // of its instance
        if (any && found.size() == 1)
            meanwhile();
        c.reg[x86::Cpu::EAX] = any ? 1 : 0;
        return 16u;
    });
    const uint32_t wanted = asking.side.sessionDesc("");
    for (uint32_t i = 0; i < 16; i += 4)
        asking.side.cpu.write32(wanted + 0x18 + i, 0); // any application's
    const auto find = [&] {
        found.clear();
        CHECK(asking.side.call(13, {wanted, 0, sessions, 0, 0x52}) == 0); // EnumSessions, asynchronously
        return found.size();
    };
    const auto lists = [&](uint32_t n) { return std::count(found.begin(), found.end(), n) == 1; };
    const uint32_t ip = 0x0a000001;
    CHECK(find() == 0);
    CHECK(asking.side.call(13, {wanted, 0, sessions, 0, 0x20}) == 0); // and no more
    asking.update(300);
    answer({ip, 1}, 1); // nobody has asked for five seconds
    asking.settle();
    CHECK(find() == 0);
    answer({ip, 1}, 1);
    answer({ip, 2}, 2);
    CHECK(find() == 2);
    answer({ip, 2}, 3); // another at the same address
    CHECK(find() == 2);
    for (uint32_t n = 0; n < 100; ++n)
        answer({ip, uint16_t(n)}, 100 + n);
    CHECK(find() == 64);
    const auto manyAnswer = [&](uint32_t first) {
        for (uint32_t n = 0; n < 400; ++n) {
            answer({ip + 1 + n / 50, uint16_t(n)}, first + n);
            if (n % 50 == 49)
                asking.settle();
        }
    };
    manyAnswer(1000);
    CHECK(find() == 256);
    // Those heard of once make way for others, the oldest first; one that
    // has answered again, as a host does each second, doesn't.
    CHECK(!lists(1000) && lists(1399));
    answer({ip + 200, 1}, 1);
    asking.settle();
    answer({ip + 200, 1}, 1);
    CHECK(find() == 256);
    manyAnswer(2000);
    CHECK(find() == 256 && lists(1) && lists(2399));
    CHECK(!lists(2000) && lists(2200));
    for (uint32_t n = 0; n < 100; ++n) { // for those of one IP, only its own do, past so many
        answer({ip + 200, uint16_t(100 + n)}, 3000 + n);
        asking.settle();
    }
    CHECK(find() == 256 && lists(1) && lists(3099) && !lists(3000) && lists(2208)); // with 191 others
    asking.update(300);                                                             // those not heard from are gone
    answer({ip + 200, 1}, 1);
    CHECK(find() == 1);
    // What the callback lists stays as it was when others answer meanwhile,
    // or those listed do with another session.
    answer({ip, 2}, 2);
    CHECK(find() == 2);
    meanwhile = [&] {
        answer({ip + 200, 1}, 3);
        answer({ip, 2}, 4);
        answer({ip, 3}, 5);
        asking.settle();
    };
    CHECK(find() == 2 && lists(1) && lists(2));
    meanwhile = [] {};
    CHECK(find() == 3 && lists(3) && lists(4) && lists(5));
    asking.update(300);
    answer({ip + 200, 1}, 1);
    CHECK(find() == 1);
    // Only those with room, if that's asked for.
    const auto limited = [](uint32_t n, uint32_t flags, uint32_t most) {
        return S::Body().u32(flags).u32(n).raw(S::Bytes(28)).u32(most).u32(4).raw(S::Bytes(16)).text(4).u32(0).b;
    };
    asking.of(ip, 6).send(S::kFound, limited(6, 0, 4));
    asking.of(ip, 7).send(S::kFound, limited(7, 0, 5));
    asking.of(ip, 8).send(S::kFound, limited(8, 1, 0));    // DPSESSION_NEWPLAYERSDISABLED
    asking.of(ip, 9).send(S::kFound, limited(9, 0x20, 0)); // DPSESSION_JOINDISABLED
    CHECK(find() == 5);
    found.clear();
    CHECK(asking.side.call(13, {wanted, 0, sessions, 0, 0x51}) == 0); // DPENUMSESSIONS_AVAILABLE
    CHECK(found.size() == 2 && lists(1) && lists(7));
    asking.update(300);
    answer({ip + 200, 1}, 1);
    CHECK(find() == 1);
    // A list of players longer than it says, and one longer than any.
    S::Body longList = session(1);
    longList.u32(300);
    for (uint32_t n = 0; n < 300; ++n)
        longList.u32(1 << 16 | n).u32(1).u8(0).text(0).text(0).text(0);
    asking.of(ip + 200, 1).send(S::kFound, longList.b);
    asking.of(ip, 2).send(S::kFound, session(2).u32(1).b);
    CHECK(find() == 1);
    uint32_t listedHere = 0;
    const uint32_t callback = asking.side.cpu.addNative("test!EnumPlayers", [&](x86::Cpu &c) {
        ++listedHere;
        c.reg[x86::Cpu::EAX] = 1;
        return 20u;
    });
    const uint32_t which = asking.side.mem(16);
    for (uint32_t i = 0; i < 16; i += 4)
        asking.side.cpu.write32(which + i, i == 0 ? 1 : 0);
    CHECK(asking.side.call(12, {which, callback, 0, 0x80}) == 0 && listedHere == 256); // EnumPlayers
}

// The stranger is the host of the session joined: its welcome, how long
// it may take, and what it may send; and what comes of it once it goes.
static void testDirectPlayStrangeHost() {
    using S = Strangers;
    const net::Address at = {0x0a000001u, x86::kDirectPlayPort};
    // Joins the session of the stranger at `at` as its link `mine`;
    // `meanwhile` is what it does each 5 ms till then, and `flags` its
    // session's.
    const auto open = [&](S &end, uint32_t flags, const std::function<void(S::Stranger &)> &meanwhile,
                          uint32_t mine = 2, const std::string &password = "") {
        const auto session = [&] {
            return S::Body().u32(flags).raw(S::Bytes(16, 7)).raw(S::Bytes(16, 0x11)).raw(S::Bytes(24)).text(4);
        };
        S::Stranger &host = end.of(at);
        const uint32_t desc = end.side.sessionDesc("");
        const uint32_t sessions = end.side.cpu.addNative("test!EnumSessions", [&](x86::Cpu &c) {
            c.reg[x86::Cpu::EAX] = 0;
            return 16u;
        });
        for (uint32_t i = 0; i < 16; ++i) {
            end.side.cpu.write8(desc + 8 + i, 7);
            end.side.cpu.write8(desc + 0x18 + i, 0x11);
        }
        end.side.cpu.write32(desc + 0x34, end.side.text(password));
        CHECK(end.side.call(13, {desc, 0, sessions, 0, 0x52}) == 0); // EnumSessions, asynchronously
        host.send(S::kFound, session().u32(0).b);
        end.settle();
        bool welcomed = false;
        end.waiting = [&, session] {
            if (!host.last.count(S::kJoin))
                return;
            const S::Bytes &join = host.last[S::kJoin];
            const uint32_t nonce = readLE32(join.data() + join.size() - 4);
            const auto welcome = [&](uint32_t link, uint32_t hostLink) {
                host.send(S::kWelcome, S::Body().u32(nonce).u32(link).raw(session().b).u32(hostLink).b);
            };
            if (!welcomed) { // numbers no end gives, which would be passed over; then its own
                welcome(0, 1);
                welcome(0x10000, 1);
                // Another's word, or word of another join, isn't the host's.
                S::Stranger &other = end.of(at.ip + 7, 5000);
                other.send(S::kRefused, S::Body().u32(nonce).u32(0x80004005u).b);
                other.send(S::kWelcome, S::Body().u32(nonce).u32(77).raw(session().b).u32(1).b);
                host.send(S::kRefused, S::Body().u32(nonce + 1).u32(0x80004005u).b);
                host.send(S::kWelcome, S::Body().u32(nonce + 1).u32(77).raw(session().b).u32(1).b);
                welcome(1, 1);
                welcome(mine, 1);
            }
            welcomed = true;
            meanwhile(host);
        };
        const uint32_t r = end.side.call(24, {desc, 1}); // Open
        end.waiting = {};
        return r;
    };
    const auto complete = [](S::Stranger &host) {
        if (host.next == 1)
            host.event(S::Body(S::kSynced));
    };
    const auto playerOf = [](uint32_t link, uint32_t n) {
        return S::Body(S::kPlayer).u32(link << 16 | n).u32(link).u8(0).text(4).text(0).text(0);
    };

    // The session may take its time, as long as some of it comes, but not
    // for ever; and the host hears when this end gives up.
    struct Pace {
        uint64_t every; // seconds, between its events
        uint32_t events;
        uint64_t least; // how long it takes, in seconds
        uint64_t most;
        bool joins;
    };
    for (const Pace &pace : {Pace{4, 12, 47, 49, true}, Pace{12, 4, 47, 49, true}, Pace{16, 4, 15, 16, false},
                             Pace{12, 20, 120, 121, false}}) {
        S end;
        const uint64_t start = end.now;
        uint64_t last = end.now;
        const uint32_t r = open(end, 0, [&](S::Stranger &host) {
            host.send(S::kKeepAlive); // which isn't of the session
            if (end.now - last < pace.every * 1000000)
                return;
            last = end.now;
            host.event(host.next == pace.events ? S::Body(S::kSynced) : playerOf(3, host.next));
        });
        CHECK(r == (pace.joins ? 0u : 0x887700f0u) &&
              end.of(at).kinds[S::kBye] == (pace.joins ? 0u : 1u)); // DPERR_TIMEOUT
        CHECK(end.now - start >= pace.least * 1000000 && end.now - start <= pace.most * 1000000);
    }
    // One that never lets it in is given less.
    S unanswered;
    const uint64_t asked = unanswered.now;
    CHECK(open(unanswered, 0, [](S::Stranger &) {}, 0) == 0x887700f0u);
    CHECK(unanswered.now - asked >= 5000000 && unanswered.now - asked < 5200000);

    // What it sends, up to as much as a host takes; and where the others
    // are, of so many.
    S end;
    CHECK(open(end, 4, complete) == 0); // DPSESSION_MIGRATEHOST
    end.player = end.side.createPlayer("Jan");
    CHECK(end.player == (2 << 16 | 1));
    S::Stranger &host = end.of(at);
    const auto send = [&](const S::Body &e) {
        host.event(e);
        if (host.next % 100 == 0)
            end.settle();
    };
    send(playerOf(2, 5));                                // not its to make
    send(S::Body(S::kSession).u32(4).raw(S::Bytes(20))); // cut short
    send(playerOf(1, 1));
    end.settle();
    CHECK(end.waits() == 1 && end.system(3, 1 << 16 | 1));
    for (uint32_t n = 0; n < 300; ++n)
        send(S::Body(S::kPeer).u32(300 - n + 9).u32(0x0a000100).u32(5000 - n));
    send(S::Body(S::kPeer).u32(200).u32(0x0a000100).u32(4600)); // one there is, elsewhere now
    send(S::Body(S::kPeer).u32(200).u32(0x0a000100).u32(70000));
    send(playerOf(40, 1));
    send(playerOf(200, 1));
    end.settle();
    const uint32_t sizeAt = end.side.mem(4);
    end.side.cpu.write32(sizeAt, 0);
    CHECK(end.side.call(18, {200 << 16 | 1, 0, sizeAt}) == 0x8877001eu); // GetPlayerAddress: DPERR_BUFFERTOOSMALL
    CHECK(end.side.call(18, {40 << 16 | 1, 0, sizeAt}) == 0x887700fau);  // DPERR_UNAVAILABLE
    end.readAll();
    for (uint32_t n = 2; n < 3000; ++n)
        send(playerOf(7, n));
    end.settle();
    // All that a host may have let in, whoever's they are.
    const int made = end.readAll();
    CHECK(made > 2500 && made < 2600);
    // Messages nobody reads, to the limit; when it goes, word that this end
    // hosts comes all the same.
    const auto fill = [&](S &all, S::Stranger &s) {
        while (s.taken + 1 == s.next && s.next < 30000) {
            for (int n = 0; n < 50; ++n)
                s.event(S::Body(S::kMessage).u32(1 << 16 | 1).u32(all.player).text(1300));
            all.settle();
        }
        CHECK(s.next < 20000);
    };
    fill(end, host);
    S::Stranger &silent = end.of(0x0a000100, 4600); // link 200's
    silent.acknowledges = false;
    host.send(S::kBye);
    end.settle();
    end.side.createPlayer("Mara");
    CHECK(end.side.send(end.player, 0, "loose") == 0);
    end.settle();
    // Till it answers.
    CHECK(silent.had.size() == 1 && !silent.last.count(S::kData) && end.of(0x0a000100, 4999).had.size() > 1);
    end.instance = S::Bytes(16, 7);
    S::Stranger &waits = end.join(1); // there are no more links, and none makes way
    end.settle();
    CHECK(waits.link && waits.had.size() == 1);
    bool hosts = false;
    while (end.read())
        hosts = hosts || (!end.from && end.side.cpu.read32(end.buffer) == 0x101); // DPSYS_HOST
    CHECK(hosts);

    // Another hosts from then on: once it has answered, it's sent all.
    S follows;
    CHECK(open(follows, 4, complete, 9) == 0);
    // It's known to be there, so what isn't guaranteed goes at once too.
    follows.of(at).acknowledges = false;
    follows.player = follows.side.createPlayer("Jan");
    CHECK(follows.side.send(follows.player, 1 << 16 | 1, "loose") == 0x88770096u); // DPERR_INVALIDPLAYER
    follows.of(at).event(playerOf(1, 1));
    follows.update();
    CHECK(follows.side.send(follows.player, 1 << 16 | 1, "loose") == 0 && follows.of(at).last.count(S::kData) == 1);
    follows.of(at).acknowledges = true;
    follows.of(at).acknowledge();
    follows.of(at).event(S::Body(S::kPeer).u32(5).u32(0x0a000100).u32(5000));
    follows.of(at).event(playerOf(5, 1));
    follows.of(at).send(S::kBye);
    follows.settle();
    S::Stranger &hostsNow = follows.of(0x0a000100, 5000);
    CHECK(hostsNow.had.size() == 1);
    CHECK(follows.side.send(follows.player, 5 << 16 | 1, "loose") == 0 && hostsNow.last.count(S::kData) == 1);

    // One that hosts then asks for the password it joined with, which the
    // host's changes to the session leave out.
    S guarded;
    CHECK(open(guarded, 4, complete, 2, "xxxx") == 0);
    guarded.of(at).event(
        S::Body(S::kSession).u32(4).raw(S::Bytes(16, 7)).raw(S::Bytes(16, 0x11)).raw(S::Bytes(24)).text(4));
    guarded.of(at).send(S::kBye);
    guarded.settle();
    guarded.instance = S::Bytes(16, 7);
    S::Stranger &guesses = guarded.join(1);
    guarded.settle();
    CHECK(guesses.last.count(S::kRefused) == 1 && !guesses.link);
    guesses.send(S::kJoin, S::Body().raw(guarded.instance).text(4).u32(1).b);
    guarded.settle();
    CHECK(guesses.count(S::kSynced) == 1);

    // Those new to each other then may notice the host's end that much apart.
    S later;
    CHECK(open(later, 4, complete) == 0);
    for (const uint32_t link : {5u, 6u}) {
        later.of(at).event(S::Body(S::kPeer).u32(link).u32(0x0a000100).u32(5000 + link));
        later.of(at).event(playerOf(link, 1));
    }
    S::Stranger &notices = later.of(0x0a000100, 5005);
    S::Stranger &never = later.of(0x0a000100, 5006);
    notices.acknowledges = never.acknowledges = false;
    later.of(at).send(S::kBye);
    later.settle();
    later.readAll();
    later.update(1250);
    CHECK(later.waits() == 0 && notices.had.size() == 1 && notices.kinds[S::kReliable] > 40);
    notices.acknowledges = true;
    notices.acknowledge();
    later.settle();
    later.update(300);
    CHECK(later.system(5, 6 << 16 | 1) && !later.read()); // DPSYS_DESTROYPLAYERORGROUP
    CHECK(notices.count(S::kDestroy) == 1);

    // A flood is counted by whose it is, not by the host, which passes all
    // on; or by the host if it names nobody there.
    S flooded;
    CHECK(open(flooded, 0, complete) == 0);
    flooded.player = flooded.side.createPlayer("Jan");
    S::Stranger &relays = flooded.of(at);
    relays.event(playerOf(3, 1));
    relays.event(playerOf(4, 1));
    flooded.settle();
    CHECK(flooded.readAll() == 2);
    for (const bool named : {true, false}) {
        for (uint32_t n = 0; n < 8000; ++n) {
            const auto from = [&](uint32_t link, size_t size) {
                relays.send(S::kData, S::Body().u32(link << 16 | 1).u32(flooded.player).text(size).b);
            };
            from(4, 5);
            from(named ? 3 : 5 + n, 1300);
        }
        flooded.settle();
        int small = 0;
        while (flooded.read())
            small += flooded.size == 5 ? 1 : 0;
        CHECK(small == 8000);
    }
    // So with those guaranteed, once nothing has been read for long.
    const auto guaranteed = [&](uint32_t link, size_t size) {
        relays.event(S::Body(S::kMessage).u32(link << 16 | 1).u32(flooded.player).text(size));
    };
    for (int round = 0; round < 160; ++round) {
        for (int n = 0; n < 100; ++n)
            guaranteed(3, 1300);
        guaranteed(4, 5);
        relays.send(S::kKeepAlive);
        flooded.settle();
        if (relays.taken + 1 < relays.next)
            flooded.update(400);
        flooded.settle();
    }
    CHECK(relays.taken + 1 == relays.next && flooded.waits() < 12000);
    int small = 0;
    while (flooded.read())
        small += flooded.size == 5 ? 1 : 0;
    CHECK(small == 160);
    // A player of this end's that the host has no room for: it's told.
    relays.event(S::Body(S::kDestroy).u32(flooded.player));
    flooded.settle();
    CHECK(flooded.system(5, flooded.player) && flooded.side.send(flooded.player, 0, "gone") != 0);

    // The number of a link whose players are still there isn't given again.
    S next;
    CHECK(open(next, 4, complete) == 0);
    S::Stranger &first = next.of(at);
    first.event(playerOf(3, 1));
    first.send(S::kBye);
    next.settle();
    next.instance = S::Bytes(16, 7);
    S::Stranger &stays = next.join(1);
    next.settle();
    CHECK(stays.link == 4);
    // Joins past the 16 bits a player's id has for a link: the numbers come
    // round, past those in use, to that of one who waits for a place.
    const uint32_t ip = 0x0b000001;
    for (uint32_t n = 100; n < 164; ++n)
        next.join(n, true, ip);
    next.settle();
    S::Stranger &queued = next.join(164, true, ip);
    next.settle();
    CHECK(queued.link == 69 && queued.had.size() == 1);
    std::set<uint32_t> links;
    S::Stranger &goes = next.join(2, false);
    for (uint32_t n = 0; n < 65540 && goes.link != queued.link; ++n) {
        goes.send(S::kJoin, S::Body().raw(next.instance).u32(0).u32(n).b);
        if (n % 256 == 255 || n > 65400) {
            for (auto &[address, s] : next.strangers)
                s.send(S::kKeepAlive);
            next.update(1, 1000); // so much is sent to one IP a second
            next.settle();
            links.insert(goes.link);
        }
    }
    CHECK(*links.begin() == queued.link && *links.rbegin() == 0xffff);
    // Once it has gone to another, the one who waits doesn't get that link.
    goes.acknowledges = true;
    goes.acknowledge();
    next.settle();
    next.of(ip, 2100).send(S::kBye);
    next.update(50);
    next.settle();
    CHECK(goes.count(S::kSynced) == 1 && queued.had.size() == 1);

    // Without migration the session is lost, and word of that comes with
    // the messages full.
    S lost;
    CHECK(open(lost, 0, complete) == 0);
    lost.player = lost.side.createPlayer("Jan");
    fill(lost, lost.of(at));
    lost.of(at).send(S::kBye);
    lost.settle();
    CHECK(lost.system(0x31)); // DPSYS_SESSIONLOST

    // A host that acknowledges nothing, or too little for a Send that waits,
    // has twice as long as one who joined, whom it may be waiting for.
    for (const uint64_t most : {uint64_t(30), uint64_t(45)}) {
        S waits;
        CHECK(open(waits, 0, complete) == 0);
        waits.player = waits.side.createPlayer("Jan");
        S::Stranger &slowHost = waits.of(at);
        slowHost.event(playerOf(1, 1));
        waits.settle();
        slowHost.acknowledges = false;
        uint32_t taken = uint32_t(slowHost.had.size());
        waits.waiting = [&] {
            slowHost.send(S::kKeepAlive);
            if (most == 45 && waits.now / 5000 % 20 == 0) // one each tenth of a second
                slowHost.acknowledge(++taken);
        };
        const uint64_t start = waits.now;
        const uint32_t bytes = waits.side.mem(1300);
        uint32_t r = 0;
        for (int n = 0; n < 2000 && r == 0; ++n)
            r = waits.side.call(26, {waits.player, 0, 1, bytes, 1300}); // Send
        const uint64_t took = waits.now - start;
        CHECK(r == 0x88770136u && took > (most - 1) * 1000000 && took < (most + 1) * 1000000); // DPERR_SESSIONLOST
    }
}

// DirectPlay objects on a network that loses some of what they send, the
// same each run, and takes a while over the rest; the clock moves on as
// they wait, and all go on in turn.
struct PoorNetwork {
    struct End {
        PlaySide side{net::LoopbackNetwork::create()};
        std::multimap<uint64_t, std::pair<net::Address, std::vector<uint8_t>>> in; // by when it arrives
        net::Address address;
        uint32_t player = 0;
        uint32_t buffer = 0;
        std::vector<uint32_t> had; // the numbers of the messages it read
        int gone = 0;              // players it was told of as gone
    };

    class Socket : public net::UdpSocket {
    public:
        Socket(PoorNetwork &all, End &end) : _all(all), _end(end) {}
        uint16_t port() const override { return x86::kDirectPlayPort; }
        bool send(const net::Address &to, const std::vector<uint8_t> &b) override {
            for (const auto &end : _all.ends)
                if ((end->address == to || (to.ip == 0xffffffffu && end.get() != &_end)) &&
                    random::unit(_all.random) >= _all.loss)
                    end->in.emplace(_all.now + _all.delay, std::pair(_end.address, b));
            return true;
        }
        bool receive(net::Address &from, std::vector<uint8_t> &b) override {
            const auto first = _end.in.begin();
            if (first == _end.in.end() || first->first > _all.now)
                return false;
            from = first->second.first;
            b = std::move(first->second.second);
            _end.in.erase(first);
            return true;
        }

    private:
        PoorNetwork &_all;
        End &_end;
    };

    std::minstd_rand random{1};
    float loss;
    uint64_t delay;                         // each way, in milliseconds
    uint64_t now = 10000;                   // likewise
    int refused = 0;                        // the messages not sent
    std::vector<std::unique_ptr<End>> ends; // the first hosts

    PoorNetwork(float lost, uint64_t ms) : loss(lost), delay(ms) {}
    End &add() {
        ends.push_back(std::make_unique<End>());
        End &end = *ends.back();
        end.address = {uint32_t(0x0a000000 + ends.size()), x86::kDirectPlayPort};
        end.side.directPlay.network.open = [this, &end](uint16_t) { return std::make_unique<Socket>(*this, end); };
        end.side.directPlay.clock = [this] { return now; };
        end.side.directPlay.waiting = [this, &end] {
            now += 5;
            update(&end);
        };
        CHECK(end.side.connect() == 1);
        end.buffer = end.side.mem(4096);
        return end;
    }
    void host() {
        End &end = add();
        const uint32_t desc = end.side.sessionDesc("Bespin");
        end.side.cpu.write32(desc + 0x28, 0);
        CHECK(end.side.call(24, {desc, 2}) == 0); // Open
        end.player = end.side.createPlayer("Kyle");
    }
    // Another finds the session, joins it and makes a player.
    End &join() {
        End &end = add();
        end.side.join([&] { run(4000); }); // it asks each second
        end.player = end.side.createPlayer("Jan");
        return end;
    }
    void update(const End *but = nullptr) {
        for (const auto &end : ends)
            if (end.get() != but)
                end->side.directPlay.update();
    }
    void run(uint64_t ms) {
        for (const uint64_t until = now + ms; now < until; now += 5)
            update();
    }
    void send(End &end, uint32_t n, uint32_t size, uint32_t to = 0) {
        end.side.cpu.write32(end.buffer, n);
        refused += end.side.call(26, {end.player, to, 1, end.buffer, size}) != 0 ? 1 : 0; // Send
    }
    void read() {
        for (const auto &end : ends) {
            const uint32_t at = end->side.mem(12);
            const auto next = [&] {
                end->side.cpu.write32(at + 8, 4096);
                return end->side.call(25, {at, at + 4, 1, end->buffer, at + 8}) == 0; // Receive
            };
            while (next()) {
                const uint32_t type = end->side.cpu.read32(end->buffer);
                if (end->side.cpu.read32(at))
                    end->had.push_back(type);
                else
                    end->gone += type == 5 || type == 0x31 ? 1 : 0; // or the session is lost
            }
            end->side.process.memory().free(at);
        }
    }
};

// On a line that loses a fifth and takes a fifth of a second to and fro,
// everyone gets in, large sessions reach them, and all that's guaranteed
// arrives, soon and in order.
static void testDirectPlayPoorLines() {
    using End = PoorNetwork::End;
    const auto inOrder = [](const End &end, uint32_t count) {
        return end.had.size() == count && std::is_sorted(end.had.begin(), end.had.end());
    };
    PoorNetwork all(0.2f, 100);
    all.host();
    for (int i = 0; i < 3; ++i)
        all.join();
    all.run(1000);
    all.read();
    // Many at once.
    End &host = *all.ends[0];
    End &one = *all.ends[1];
    for (uint32_t n = 0; n < 300; ++n)
        all.send(host, n, 40);
    all.run(5000);
    for (uint32_t n = 0; n < 300; ++n)
        all.send(one, 300 + n, 1300, all.ends[2]->player);
    all.run(5000);
    all.read();
    CHECK(inOrder(one, 300) && inOrder(*all.ends[2], 600) && inOrder(*all.ends[3], 300));
    // Thirty a second from each, for a while: none takes long.
    for (const auto &end : all.ends)
        end->had.clear();
    size_t behind = 0;
    for (uint32_t n = 0; n < 600; ++n) {
        for (const auto &end : all.ends)
            all.send(*end, n, 40);
        all.run(33);
        all.read();
        for (const auto &end : all.ends)
            behind = std::max(behind, size_t(3 * (n + 1)) - end->had.size());
    }
    all.run(5000);
    all.read();
    for (const auto &end : all.ends)
        CHECK(end->had.size() == 1800 && end->gone == 0);
    CHECK(behind < 3 * 30 * 4 && all.refused == 0);
    // What was sent just before the session is left arrives too.
    one.had.clear();
    for (uint32_t n = 0; n < 50; ++n)
        all.send(*all.ends[3], n, 40, one.player);
    CHECK(all.ends[3]->side.call(4, {}) == 0); // Close
    all.run(5000);
    all.read();
    CHECK(inOrder(one, 50) && one.gone == 1);

    // A session of megabytes.
    PoorNetwork large(0.2f, 100);
    large.host();
    PlaySide &side = large.ends[0]->side;
    for (uint32_t n = 0; n < 1000; ++n)
        CHECK(side.call(5, {side.mem(4), 0, large.ends[0]->buffer, 1300, 0}) == 0); // CreateGroup
    const uint64_t start = large.now;
    large.join();
    CHECK(large.now - start < 15000);
}

// The lobby, for a program no lobby started: not lobbied, no applications,
// and addresses made, read and taken by InitializeConnection.
static void testDirectPlayLobby() {
    auto network = net::LoopbackNetwork::create();
    PlaySide side(network);
    x86::Cpu &cpu = side.cpu;
    const uint32_t create = side.process.provided("DPLAYX.dll", "#4"); // DirectPlayLobbyCreateA
    const uint32_t out = side.mem(4);
    uint32_t r = 0;
    CHECK(!cpu.call(create, {0, out, side.mem(4), 0, 0}, r) && r == 0x80040110u); // no aggregation
    CHECK(!cpu.call(create, {0, out, 0, 0, 0}, r) && r == 0);
    const uint32_t lobbyA = cpu.read32(out);
    auto call = [&](uint32_t object, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), object);
        uint32_t result = 0xffffffffu;
        CHECK(!cpu.call(cpu.read32(cpu.read32(object) + 4 * uint32_t(index)), args, result));
        return result;
    };
    // As JK.EXE does: IDirectPlayLobby2, then its settings.
    CHECK(call(lobbyA, 0, {side.guid("{0194c220-a303-11d0-9c4f-00a0c905425e}"), out}) == 0);
    const uint32_t lobby = cpu.read32(out);
    CHECK(call(lobbyA, 2, {}) == 1); // Release: the IDirectPlayLobby2 holds it
    const uint32_t size = side.mem(4);
    cpu.write32(size, 0);
    CHECK(call(lobby, 8, {0, 0, size}) == 0x8877042eu);    // GetConnectionSettings: DPERR_NOTLOBBIED
    CHECK(call(lobby, 3, {0, out, 0}) == 0x8877042eu);     // Connect
    CHECK(call(lobby, 10, {0, out, 0, 0}) == 0x8877041au); // RunApplication: DPERR_UNKNOWNAPPLICATION
    CHECK(call(lobby, 12, {0, 7, 0}) == 0x80070057u);      // SetConnectionSettings of no application

    // An address of TCP/IP and a host.
    const uint32_t tcpIp = side.guid("{36e95ee0-8577-11cf-960c-0080c7534e82}");
    const uint32_t inet = side.guid("{c4a54da0-e0af-11cf-9c4e-00a0c905425e}");
    CHECK(call(lobby, 4, {tcpIp, inet, side.text("10.0.0.2"), 9, 0, size}) == 0x8877001eu); // CreateAddress
    CHECK(cpu.read32(size) == 24 + 36 + 29);
    const uint32_t address = side.mem(cpu.read32(size));
    CHECK(call(lobby, 4, {tcpIp, inet, side.text("10.0.0.2"), 9, address, size}) == 0);
    std::vector<std::string> chunks;
    const uint32_t each = cpu.addNative("test!EnumAddress", [&](x86::Cpu &c) {
        chunks.push_back(x86::ComHost::guid(c, c.arg(0)) + ":" + std::to_string(c.arg(1)));
        if (c.arg(1) == 9)
            chunks.push_back(c.string(c.arg(2)));
        c.reg[x86::Cpu::EAX] = 1;
        return 16u;
    });
    CHECK(call(lobby, 5, {each, address, cpu.read32(size), 0}) == 0); // EnumAddress
    CHECK(chunks == (std::vector<std::string>{"{1318f560-912c-11d0-9daa-00a0c90a43cb}:4",
                                              "{07d916c0-e0af-11cf-9c4e-00a0c905425e}:16",
                                              "{c4a54da0-e0af-11cf-9c4e-00a0c905425e}:9", "10.0.0.2"}));
    // The same from its elements.
    const uint32_t elements = side.mem(48);
    x86::ComHost::writeGuid(cpu, elements, "{07d916c0-e0af-11cf-9c4e-00a0c905425e}");
    cpu.write32(elements + 16, 16);
    cpu.write32(elements + 20, tcpIp);
    x86::ComHost::writeGuid(cpu, elements + 24, "{c4a54da0-e0af-11cf-9c4e-00a0c905425e}");
    cpu.write32(elements + 40, 9);
    cpu.write32(elements + 44, side.text("10.0.0.2"));
    const uint32_t compound = side.mem(cpu.read32(size));
    CHECK(call(lobby, 14, {elements, 2, compound, size}) == 0); // CreateCompoundAddress
    bool same = true;
    for (uint32_t i = 0; i < cpu.read32(size); ++i)
        same = same && cpu.read8(compound + i) == cpu.read8(address + i);
    CHECK(same);
    std::vector<std::string> types;
    const uint32_t eachType = cpu.addNative("test!EnumAddressTypes", [&](x86::Cpu &c) {
        types.push_back(x86::ComHost::guid(c, c.arg(0)));
        c.reg[x86::Cpu::EAX] = 1;
        return 12u;
    });
    CHECK(call(lobby, 6, {eachType, tcpIp, 0, 0}) == 0); // EnumAddressTypes
    CHECK(types == std::vector<std::string>{"{c4a54da0-e0af-11cf-9c4e-00a0c905425e}"});
    CHECK(call(lobby, 6, {eachType, side.guid("{685bc400-9d2c-11cf-a9cd-00aa006886e3}"), 0, 0}) == 0x887700fau);

    // DirectPlay takes the address as its connection.
    CHECK(side.call(38, {address, 0}) == 0); // InitializeConnection
    CHECK(call(lobby, 2, {}) == 0);
}

// IDirectPlay4A, and the lobby by its COM class, as ClassicCard.exe has them:
// a host's address made, which is then the only place searched, and SendEx.
static void testDirectPlay4() {
    auto network = net::LoopbackNetwork::create();
    PlaySide host(network);
    PlaySide joiner(network);
    joiner.directPlay.waiting = [&] { host.directPlay.update(); };
    for (PlaySide *side : {&host, &joiner}) {
        const uint32_t out = side->mem(4);
        CHECK(side->call(0, {side->guid("{0ab1c530-4745-11d1-a7a1-0000f803abfc}"), out}) == 0); // IDirectPlay4
        CHECK(side->call(0, {side->guid("{0ab1c531-4745-11d1-a7a1-0000f803abfc}"), out}) == 0); // IDirectPlay4A
        side->dp = side->cpu.read32(out);
    }
    CHECK(host.connect() == 1);
    CHECK(!host.directPlay.inSession());
    CHECK(host.call(24, {host.sessionDesc("Tom"), 2}) == 0); // Open: create
    const uint32_t hostPlayer = host.createPlayer("Tom");
    host.directPlay.update();
    CHECK(host.directPlay.inSession());

    x86::Cpu &cpu = joiner.cpu;
    const uint32_t create = joiner.process.provided("ole32.dll", "CoCreateInstance");
    const uint32_t playClass = joiner.guid("{d1eb6d20-8923-11d0-9d97-00a0c90a43cb}");
    const uint32_t play4A = joiner.guid("{0ab1c531-4745-11d1-a7a1-0000f803abfc}");
    const uint32_t lobbyClass = joiner.guid("{2fe8f810-b2a5-11d0-a787-0000f803abfc}");
    const uint32_t out = joiner.mem(4);
    uint32_t r = 0;
    CHECK(!cpu.call(create, {lobbyClass, 0, 1, play4A, out}, r));
    CHECK(r == 0x80004002u); // E_NOINTERFACE: not one of a lobby's
    CHECK(!cpu.call(create, {lobbyClass, 0, 1, joiner.guid("{1bb4af80-a303-11d0-9c4f-00a0c905425e}"), out}, r));
    CHECK(r == 0);
    const uint32_t lobby = cpu.read32(out);
    // A new object, its connection the address of a host: a connection is made only once.
    const auto connectTo = [&](const std::string &name) {
        joiner.call(2, {}); // Release
        CHECK(!cpu.call(create, {playClass, 0, 1, play4A, out}, r));
        CHECK(r == 0);
        joiner.dp = cpu.read32(out);
        const uint32_t size = joiner.mem(4);
        const uint32_t address = joiner.mem(256);
        cpu.write32(size, 256);
        CHECK(!cpu.call(cpu.read32(cpu.read32(lobby) + 4 * 4), // CreateAddress
                        {lobby, joiner.guid("{36e95ee0-8577-11cf-960c-0080c7534e82}"),
                         joiner.guid("{c4a54da0-e0af-11cf-9c4e-00a0c905425e}"), joiner.text(name),
                         uint32_t(name.size()) + 1, address, size},
                        r));
        CHECK(r == 0);
        CHECK(joiner.call(38, {address, 0}) == 0); // InitializeConnection
    };
    std::vector<std::string> found;
    const uint32_t sessions = cpu.addNative("test!EnumSessions", [&](x86::Cpu &c) {
        if (c.arg(0) && !(c.arg(2) & 1))
            found.push_back(c.string(c.read32(c.arg(0) + 0x30)));
        c.reg[x86::Cpu::EAX] = uint32_t(c.arg(0) != 0);
        return 16u;
    });
    const auto search = [&] {
        CHECK(joiner.call(13, {joiner.sessionDesc(""), 0, sessions, 0, 0x52}) == 0);
        host.directPlay.update();
        found.clear();
        CHECK(joiner.call(13, {joiner.sessionDesc(""), 0, sessions, 0, 0x52}) == 0);
        return found.size();
    };
    std::vector<std::string> asked;
    joiner.directPlay.network.resolve = [&](const std::string &name, uint32_t &ip) {
        asked.push_back(name);
        ip = net::Address::broadcast(0).ip;
        return name == "table.example";
    };
    connectTo("nobody.example");
    CHECK(search() == 0);
    CHECK(!asked.empty() && asked[0] == "nobody.example");
    connectTo("table.example");
    CHECK(search() == 1);
    CHECK(found == std::vector<std::string>{"Tom"});
    asked.clear();
    connectTo(""); // as when none is typed: wherever the network says
    CHECK(search() == 1);
    CHECK(asked.empty());
    joiner.join([&] { host.directPlay.update(); });
    const uint32_t joinerPlayer = joiner.createPlayer("Ann");
    host.directPlay.update();
    host.drain();

    CHECK(joiner.call(49, {joinerPlayer, hostPlayer, 1, joiner.text("knock"), 5, 0, 0, 0, 0}) == 0); // SendEx
    const uint32_t id = joiner.mem(4);
    CHECK(joiner.call(49, {joinerPlayer, hostPlayer, 0x201, joiner.text("knock"), 5, 0, 0, 0, id}) ==
          0x80004001u); // DPSEND_ASYNC
    host.directPlay.update();
    std::vector<uint8_t> data;
    uint32_t from = 0;
    uint32_t to = 0;
    CHECK(host.receive(data, from, to));
    CHECK(from == joinerPlayer && to == hostPlayer);
    CHECK(std::string(data.begin(), data.end()) == "knock");
    CHECK(!host.receive(data, from, to));
    CHECK(joiner.call(50, {joinerPlayer, hostPlayer, 1, 0, 0}) == 0x80004001u); // GetMessageQueue

    CHECK(joiner.call(4, {}) == 0); // Close
    joiner.directPlay.update();
    CHECK(!joiner.directPlay.inSession());
}

// WINMM's joysticks: none plugged in, then a game controller as the first,
// its caps, axes, buttons and hat as JK.EXE reads them, and a second; the
// Unicode caps, the registry's settings, thresholds and capture.
static void testJoysticks() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::Joysticks joysticks(process);
    uint32_t r = 0;
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided("WINMM.dll", name), args, r));
        return r;
    };
    const uint32_t info = process.memory().alloc(52);
    const uint32_t caps = process.memory().alloc(404);
    CHECK(call("joyGetNumDevs", {}) == 16);
    CHECK(call("joyGetPos", {0, info}) == 167);  // JOYERR_UNPLUGGED
    CHECK(call("joyGetPos", {16, info}) == 165); // JOYERR_PARMS
    CHECK(call("joyGetDevCapsA", {0, caps, 404}) == 167);

    GamepadState pad;
    pad.name = "Test pad";
    const x86::Joysticks::Device device = x86::Joysticks::fromGamepad(pad);
    joysticks.connect(0, &device);
    CHECK(call("joyGetDevCapsA", {0, caps, 404}) == 0);
    CHECK(cpu.string(caps + 4) == "Test pad" && cpu.read32(caps + 40) == 65535 && cpu.read32(caps + 76) == 65535);
    CHECK(cpu.read32(caps + 96) == (0x1 | 0x2 | 0x4 | 0x10 | 0x40)); // Z, R, U and a hat by degrees
    CHECK(cpu.read32(caps + 104) == 5 && cpu.read32(caps + 108) == 10);
    CHECK(call("joyGetDevCapsA", {1, caps, 404}) == 167);

    // The left stick right and up, the right trigger, B held, the D-pad
    // down and left.
    pad.axes[0] = 1;
    pad.axes[1] = -1;
    pad.axes[5] = 1;
    pad.buttons = 1u << kPadEast | 1u << kPadDown | 1u << kPadLeft;
    joysticks.set(0, x86::Joysticks::stateOf(pad));
    cpu.write32(info, 52);
    CHECK(call("joyGetPosEx", {0, info}) == 0);
    CHECK(cpu.read32(info + 8) == 65535 && cpu.read32(info + 12) == 0 && cpu.read32(info + 16) == 65535);
    CHECK(cpu.read32(info + 20) == x86::Joysticks::kCentre);
    CHECK(cpu.read32(info + 32) == 2 && cpu.read32(info + 36) == 1);
    CHECK(cpu.read32(info + 40) == 22500); // down and left: 225 degrees clockwise from ahead
    CHECK(call("joyGetPos", {0, info}) == 0 && cpu.read32(info) == 65535 && cpu.read32(info + 12) == 2);
    cpu.write32(info, 20);
    CHECK(call("joyGetPosEx", {0, info}) == 165); // too small a structure

    // A second, on its own: the first's state isn't its.
    joysticks.connect(1, &device);
    GamepadState second;
    second.axes[0] = -1;
    joysticks.set(1, x86::Joysticks::stateOf(second));
    cpu.write32(info, 52);
    CHECK(call("joyGetPosEx", {1, info}) == 0 && cpu.read32(info + 8) == 0 && cpu.read32(info + 32) == 0);
    CHECK(call("joyGetPosEx", {0, info}) == 0 && cpu.read32(info + 8) == 65535);
    CHECK(call("joyGetPos", {2, info}) == 167); // a third isn't offered

    // The Unicode caps: the name in 16-bit characters, the numbers 32 bytes on.
    const uint32_t wcaps = process.memory().alloc(728);
    CHECK(call("joyGetDevCapsW", {0, wcaps, 404}) == 165);
    CHECK(call("joyGetDevCapsW", {0, wcaps, 728}) == 0);
    CHECK(cpu.read16(wcaps + 4) == 'T' && cpu.read16(wcaps + 6) == 'e' && cpu.read32(wcaps + 72) == 65535);
    CHECK(cpu.read32(wcaps + 140) == 10 && cpu.read16(wcaps + 144) == 'R'); // wMaxButtons, szRegKey

    // Its settings in the registry once update() has run, as Windows 95 keeps them.
    joysticks.update(0);
    const std::string current = "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Control\\MediaResources\\Joystick\\"
                                "Reluva\\CurrentJoystickSettings";
    const auto oemName = process.registryValue(current, "Joystick1OEMName");
    CHECK(oemName && std::string(oemName->begin(), oemName->end()) == std::string("Test pad", 9));
    uint32_t type = 0;
    const auto config = process.registryValue(current, "Joystick1Configuration", &type);
    CHECK(config && type == 3 && config->size() == 112 && (*config)[36] == 0xff && (*config)[37] == 0xff);
    CHECK(process.registryValue("HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Control\\MediaProperties\\"
                                "PrivateProperties\\Joystick\\OEM\\Test pad",
                                "OEMName"));

    // Thresholds.
    const uint32_t value = process.memory().alloc(4);
    CHECK(call("joySetThreshold", {0, 1000}) == 0);
    CHECK(call("joyGetThreshold", {0, value}) == 0 && cpu.read32(value) == 1000);
    CHECK(call("joySetThreshold", {5, 1000}) == 165);

    // Captured by a window: its messages each period, the moves only past
    // the threshold.
    const uint32_t proc = cpu.addNative("test!JoyProc", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0;
        return 16u;
    });
    const uint32_t wc = process.memory().alloc(40);
    const uint32_t name = process.memory().alloc(8);
    cpu.writeString(name, "Joy", 8);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, name);
    CHECK(!cpu.call(process.provided("USER32.dll", "RegisterClassA"), {wc}, r) && r != 0);
    CHECK(
        !cpu.call(process.provided("USER32.dll", "CreateWindowExA"), {0, name, name, 0, 0, 0, 64, 64, 0, 0, 0, 0}, r) &&
        r != 0);
    const uint32_t hwnd = r;
    const uint32_t msg = process.memory().alloc(28);
    auto messages = [&] {
        std::vector<std::array<uint32_t, 3>> got;
        while (!cpu.call(process.provided("USER32.dll", "PeekMessageA"), {msg, 0, 0, 0, 1}, r) && r)
            if (cpu.read32(msg + 4) >= 0x3a0 && cpu.read32(msg + 4) <= 0x3b8)
                got.push_back({cpu.read32(msg + 4), cpu.read32(msg + 8), cpu.read32(msg + 12)});
        return got;
    };
    messages();
    joysticks.set(0, x86::Joysticks::State());
    CHECK(call("joySetCapture", {0x1234, 0, 50, 1}) == 165); // no such window
    CHECK(call("joySetCapture", {hwnd, 0, 50, 1}) == 0);
    CHECK(call("joySetCapture", {hwnd, 0, 50, 1}) == 166); // captured already
    GamepadState now;
    now.buttons = 1u << kPadSouth;
    now.axes[0] = 0.01f; // less than the threshold
    joysticks.set(0, x86::Joysticks::stateOf(now));
    joysticks.update(100);
    auto got = messages();
    CHECK(got.size() == 1 && got[0][0] == 0x3b5 && got[0][1] == (0x1 | 0x100)); // button 1 down, and changed
    joysticks.update(120);                                                      // within the period: nothing
    now.axes[0] = 1;
    joysticks.set(0, x86::Joysticks::stateOf(now));
    joysticks.update(130);
    CHECK(messages().empty());
    joysticks.update(150);
    got = messages();
    CHECK(got.size() == 1 && got[0][0] == 0x3a0 && got[0][1] == 1 && (got[0][2] & 0xffff) == 65535);
    CHECK(call("joyReleaseCapture", {0}) == 0);
    now.buttons = 0;
    joysticks.set(0, x86::Joysticks::stateOf(now));
    joysticks.update(300);
    CHECK(messages().empty());

    joysticks.connect(0, nullptr);
    CHECK(call("joyGetPos", {0, info}) == 167);
    CHECK(call("joyGetPos", {1, info}) == 0);
}

// A game windowed: an 8-bit DIB blitted into a window's device context
// reaches the engine as the window's client area's pixels; and again
// after the window grows.
// The cursor: SetCursor's, and WM_SETCURSOR as a move of the pointer sends
// it and DefWindowProcA answers it.
static void testCursors() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    process.setCursorMessages = true;
    uint32_t r = 0;
    auto call = [&](const char *dll, const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    };
    bool parentTakes = false;
    const uint32_t proc = cpu.addNative("test!CursorProc", [&](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 || (c.arg(1) == 0x20 && parentTakes) ? 1 : 0;
        return 16u;
    });
    const uint32_t ibeam = call("USER32.dll", "LoadCursorA", {0, 32513});
    CHECK(x86::Win32Process::cursorResource(ibeam) == 32513);
    const uint32_t wc = process.memory().alloc(40);
    const uint32_t name = process.memory().alloc(8);
    cpu.writeString(name, "Game", 8);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 24, ibeam);
    cpu.write32(wc + 36, name);
    call("USER32.dll", "RegisterClassA", {wc});
    const uint32_t hwnd = call("USER32.dll", "CreateWindowExA", {0, name, name, 0x80000000, 0, 0, 64, 64, 0, 0, 0, 0});
    // The desktop starts with the arrow.
    CHECK(x86::Win32Process::cursorResource(process.cursor()) == 32512);
    // A move asks the window first: WM_SETCURSOR over its client area, then WM_MOUSEMOVE.
    process.mouseMoveTo(5, 6);
    const uint32_t msg = process.memory().alloc(28);
    CHECK(call("USER32.dll", "PeekMessageA", {msg, 0, 0, 0, 1}) == 1 && cpu.read32(msg + 4) == 0x20 &&
          cpu.read32(msg + 8) == hwnd && cpu.read32(msg + 12) == (1u | 0x200u << 16));
    CHECK(call("USER32.dll", "PeekMessageA", {msg, 0, 0, 0, 1}) == 1 && cpu.read32(msg + 4) == 0x200);
    // Left to DefWindowProcA, the class's cursor is set.
    call("USER32.dll", "DefWindowProcA", {hwnd, 0x20, hwnd, 1u | 0x200u << 16});
    CHECK(process.cursor() == ibeam);
    // SetCursor gives back the one before; none is 0.
    CHECK(call("USER32.dll", "SetCursor", {0}) == ibeam && process.cursor() == 0 &&
          x86::Win32Process::cursorResource(0) == 0);
    // A child asks its parent first, and a TRUE from it ends it there.
    const uint32_t child =
        call("USER32.dll", "CreateWindowExA", {0, name, name, 0x40000000, 0, 0, 8, 8, hwnd, 0, 0, 0});
    parentTakes = true;
    CHECK(call("USER32.dll", "DefWindowProcA", {child, 0x20, child, 1u | 0x200u << 16}) == 1 && process.cursor() == 0);
    parentTakes = false;
    call("USER32.dll", "DefWindowProcA", {child, 0x20, child, 1u | 0x200u << 16});
    CHECK(process.cursor() == ibeam);
}

static void testWindowDrawing() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    uint32_t r = 0;
    auto call = [&](const char *dll, const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    };
    const uint32_t proc = cpu.addNative("test!DrawProc", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0;
        return 16u;
    });
    const uint32_t wc = process.memory().alloc(40);
    const uint32_t name = process.memory().alloc(8);
    cpu.writeString(name, "Game", 8);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, name);
    call("USER32.dll", "RegisterClassA", {wc});
    // A child-less popup without a frame: its client area is the window.
    const uint32_t hwnd = call("USER32.dll", "CreateWindowExA", {0, name, name, 0x80000000, 10, 20, 4, 2, 0, 0, 0, 0});
    CHECK(hwnd != 0);
    int seenW = 0;
    int seenH = 0;
    std::vector<uint32_t> seen;
    process.windowDrawn = [&](uint32_t window, const uint32_t *pixels, int w, int h) {
        CHECK(window == hwnd);
        seenW = w, seenH = h;
        seen.assign(pixels, pixels + size_t(w) * size_t(h));
    };
    // A 2 by 1 DIB of 8 bits: red, then blue.
    const uint32_t info = process.memory().alloc(40 + 256 * 4);
    cpu.write32(info, 40);
    cpu.write32(info + 4, 2);
    cpu.write32(info + 8, 1);
    cpu.write16(info + 12, 1);
    cpu.write16(info + 14, 8);
    cpu.write32(info + 32, 2);
    cpu.write32(info + 40, 0x00ff0000); // RGBQUADs: blue, green, red
    cpu.write32(info + 44, 0x000000ff);
    const uint32_t bits = process.memory().alloc(4);
    cpu.write8(bits, 0);
    cpu.write8(bits + 1, 1);
    const uint32_t dc = call("USER32.dll", "GetDC", {hwnd});
    CHECK(call("GDI32.dll", "StretchDIBits", {dc, 1, 1, 2, 1, 0, 0, 2, 1, bits, info, 0, 0x00cc0020}) == 1);
    CHECK(seenW == 4 && seenH == 2 && seen.size() == 8);
    if (seen.size() == 8)
        CHECK((seen[5] & 0xffffff) == 0xff0000 && (seen[6] & 0xffffff) == 0x0000ff && seen[0] == 0);
    // Grown, its surface grows with it.
    process.moveWindow(hwnd, 10, 20, 8, 4);
    CHECK(call("GDI32.dll", "StretchDIBits", {dc, 0, 0, 2, 1, 0, 0, 2, 1, bits, info, 0, 0x00cc0020}) == 1);
    CHECK(seenW == 8 && seenH == 4 && (seen[0] & 0xffffff) == 0xff0000);
    // The desktop's device context draws nowhere.
    seenW = 0;
    call("GDI32.dll", "StretchDIBits",
         {call("USER32.dll", "GetDC", {0}), 0, 0, 2, 1, 0, 0, 2, 1, bits, info, 0, 0x00cc0020});
    CHECK(seenW == 0);
}

// GDI's bitmaps as a program uses them: an 8-bit DIB section blitted, mirrored
// and stretched into a 32-bit one, read back with GetDIBits; palettes.
static void testGdi() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    uint32_t r = 0;
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided("GDI32.dll", name), args, r));
        return r;
    };
    const uint32_t srccopy = 0x00cc0020;
    // A 4 by 2 bottom-up DIB of 8 bits: black, red, green and blue.
    const uint32_t info = process.memory().alloc(40 + 256 * 4);
    cpu.write32(info, 40);
    cpu.write32(info + 4, 4);
    cpu.write32(info + 8, 2);
    cpu.write16(info + 12, 1);
    cpu.write16(info + 14, 8);
    cpu.write32(info + 32, 4);
    const uint32_t quads[4] = {0, 0x00ff0000, 0x0000ff00, 0x000000ff}; // RGBQUADs: blue, green, red
    for (uint32_t i = 0; i < 4; ++i)
        cpu.write32(info + 40 + 4 * i, quads[i]);
    const uint32_t bitsOut = process.memory().alloc(4);
    const uint32_t dc8 = call("CreateCompatibleDC", {0});
    const uint32_t dib8 = call("CreateDIBSection", {dc8, info, 0, bitsOut, 0, 0});
    CHECK(dib8 != 0 && cpu.read32(bitsOut) != 0);
    const uint32_t pixels8 = cpu.read32(bitsOut);
    cpu.write32(pixels8, 0x00000000);     // the bottom row
    cpu.write32(pixels8 + 4, 0x00030201); // the top row: red, green, blue, black
    const uint32_t first = call("SelectObject", {dc8, dib8});
    CHECK(first != 0 && first != dib8);
    // A 4 by 2 top-down one of 32 bits.
    const uint32_t info32 = process.memory().alloc(40);
    cpu.write32(info32, 40);
    cpu.write32(info32 + 4, 4);
    cpu.write32(info32 + 8, uint32_t(-2));
    cpu.write16(info32 + 12, 1);
    cpu.write16(info32 + 14, 32);
    const uint32_t dc32 = call("CreateCompatibleDC", {dc8});
    const uint32_t dib32 = call("CreateDIBSection", {dc32, info32, 0, bitsOut, 0, 0});
    const uint32_t pixels32 = cpu.read32(bitsOut);
    CHECK(dib32 != 0 && call("SelectObject", {dc32, dib32}) != 0);
    auto row32 = [&](int y) {
        std::vector<uint32_t> row;
        for (uint32_t x = 0; x < 4; ++x)
            row.push_back(cpu.read32(pixels32 + uint32_t(y) * 16 + 4 * x));
        return row;
    };
    CHECK(call("BitBlt", {dc32, 0, 0, 4, 2, dc8, 0, 0, srccopy}) == 1);
    CHECK((row32(0) == std::vector<uint32_t>{0xff0000, 0xff00, 0xff, 0}) &&
          (row32(1) == std::vector<uint32_t>{0, 0, 0, 0}));
    // Mirrored by a negative source width.
    CHECK(call("StretchBlt", {dc32, 0, 0, 4, 2, dc8, 4, 0, uint32_t(-4), 2, srccopy}) == 1);
    CHECK((row32(0) == std::vector<uint32_t>{0, 0xff, 0xff00, 0xff0000}));
    // A colour of the DIB section's table changed.
    const uint32_t yellow = process.memory().alloc(4);
    cpu.write32(yellow, 0x00ffff00);
    CHECK(call("SetDIBColorTable", {dc8, 1, 1, yellow}) == 1);
    CHECK(call("BitBlt", {dc32, 0, 0, 1, 1, dc8, 0, 0, srccopy}) == 1 && cpu.read32(pixels32) == 0xffff00);
    // Raster operations without a pattern; one with fails.
    CHECK(call("BitBlt", {dc32, 0, 1, 4, 1, 0, 0, 0, 0x00ff0062}) == 1 && row32(1)[3] == 0xffffff); // WHITENESS
    CHECK(call("BitBlt", {dc32, 0, 1, 4, 1, dc8, 0, 0, 0x008800c6}) == 1 &&                         // SRCAND
          (row32(1) == std::vector<uint32_t>{0xffff00, 0xff00, 0xff, 0}));
    CHECK(call("BitBlt", {dc32, 0, 0, 4, 2, 0, 0, 0, 0x00f00021}) == 0); // PATCOPY
    // A 2 by 1 DIB of 24 bits, white and blue, stretched over the whole.
    const uint32_t info24 = process.memory().alloc(40);
    cpu.write32(info24, 40);
    cpu.write32(info24 + 4, 2);
    cpu.write32(info24 + 8, 1);
    cpu.write16(info24 + 12, 1);
    cpu.write16(info24 + 14, 24);
    const uint32_t pixels24 = process.memory().alloc(8);
    for (uint32_t i = 0; i < 3; ++i)
        cpu.write8(pixels24 + i, 0xff);
    cpu.write8(pixels24 + 3, 0xff); // blue, green, red: blue
    CHECK(call("StretchDIBits", {dc32, 0, 0, 4, 2, 0, 0, 2, 1, pixels24, info24, 0, srccopy}) == 1);
    CHECK((row32(0) == std::vector<uint32_t>{0xffffff, 0xffffff, 0xff, 0xff}) && row32(1) == row32(0));
    CHECK(call("SetStretchBltMode", {dc32, 3}) == 1 && call("SetStretchBltMode", {dc32, 4}) == 3);
    CHECK(call("SetStretchBltMode", {dc32, 9}) == 0);
    // GetDIBits: the format, then the rows as 24 bits, bottom up.
    const uint32_t asked = process.memory().alloc(52);
    cpu.write32(asked, 40);
    CHECK(call("GetDIBits", {dc32, dib32, 0, 2, 0, asked, 0}) == 1);
    CHECK(cpu.read32(asked + 4) == 4 && cpu.read32(asked + 8) == 2 && cpu.read16(asked + 14) == 32 &&
          cpu.read32(asked + 16) == 0);
    cpu.write16(asked + 14, 24);
    const uint32_t lines = process.memory().alloc(24);
    cpu.write32(pixels32 + 16, 0x00123456); // the bottom row's first
    CHECK(call("GetDIBits", {dc32, dib32, 0, 2, lines, asked, 0}) == 2);
    CHECK(cpu.read8(lines) == 0x56 && cpu.read8(lines + 1) == 0x34 && cpu.read8(lines + 2) == 0x12 &&
          cpu.read8(lines + 12) == 0xff && cpu.read8(lines + 15) == 0xff);
    // A compatible bitmap of the context's depth.
    const uint32_t compatible = call("CreateCompatibleBitmap", {dc32, 3, 3});
    cpu.write32(asked + 14, 0);
    CHECK(compatible != 0 && call("GetDIBits", {dc32, compatible, 0, 3, 0, asked, 0}) == 1 &&
          cpu.read16(asked + 14) == 32 && cpu.read32(asked + 4) == 3);

    // Palettes: black, a PC_RESERVED white, red.
    const uint32_t logPalette = process.memory().alloc(16);
    cpu.write16(logPalette, 0x300);
    cpu.write16(logPalette + 2, 3);
    cpu.write32(logPalette + 4, 0);
    cpu.write32(logPalette + 8, 0x01ffffff);
    cpu.write32(logPalette + 12, 0x000000ff);
    const uint32_t palette = call("CreatePalette", {logPalette});
    CHECK(palette != 0 && call("GetNearestPaletteIndex", {palette, 0x000010e0}) == 2);
    CHECK(call("GetNearestPaletteIndex", {palette + 1, 0}) == 0xffffffffu);
    const uint32_t greens = process.memory().alloc(12);
    for (uint32_t i = 0; i < 3; ++i)
        cpu.write32(greens + 4 * i, 0x0000ff00);
    CHECK(call("AnimatePalette", {palette, 0, 3, greens}) == 1);
    CHECK(call("GetNearestPaletteIndex", {palette, 0x0000ff00}) == 1 &&
          call("GetNearestPaletteIndex", {palette, 0x000000ff}) == 2);
    const uint32_t stock = call("SelectPalette", {dc8, palette, 0});
    CHECK(stock != 0 && call("SelectPalette", {dc8, stock, 0}) == palette);
    CHECK(call("SelectPalette", {dc8, palette, 0}) == stock);
    CHECK(call("RealizePalette", {dc8}) == 0 && call("GetSystemPaletteUse", {dc8}) == 0);
    process.screenBits = 8;
    CHECK(call("RealizePalette", {dc8}) == 3 && call("GetSystemPaletteUse", {dc8}) == 1);

    CHECK(call("SelectObject", {dc8, first}) == dib8);
    CHECK(call("DeleteObject", {dib8}) == 1 && call("DeleteObject", {palette}) == 1);
    CHECK(call("DeleteDC", {dc8}) == 1 && call("DeleteDC", {dc8}) == 0);
}

// KERNEL32's, USER32's and ADVAPI32's odds and ends: string comparison,
// LocalAlloc, wsprintfA, a dialog that isn't there, programs that can't be had,
// RegDeleteKeyA and DebugBreak.
static void testOddsAndEnds() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    uint32_t r = 0;
    auto call = [&](const char *dll, const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    };
    auto text = [&](const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    };
    auto wide = [&](const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(2 * s.size() + 2));
        for (size_t i = 0; i <= s.size(); ++i)
            cpu.write16(a + 2 * uint32_t(i), i < s.size() ? uint8_t(s[i]) : 0);
        return a;
    };
    const char *k = "KERNEL32.dll";
    const char *u = "USER32.dll";
    const uint32_t minus = uint32_t(-1);
    CHECK(call(k, "CompareStringA", {0x409, 0, text("abc"), minus, text("abd"), minus}) == 1);
    CHECK(call(k, "CompareStringA", {0x409, 0, text("abc"), minus, text("ABC"), minus}) == 3);
    CHECK(call(k, "CompareStringA", {0x409, 1, text("abc\xe9"), minus, text("ABC\xc9"), minus}) == 2);
    CHECK(call(k, "CompareStringA", {0x409, 0, text("abcX"), 3, text("abc"), minus}) == 2);
    CHECK(call(k, "CompareStringA", {0x409, 0, text("abc"), minus, text("ab"), minus}) == 3);
    CHECK(call(k, "CompareStringA", {0x409, 0, 0, minus, text("ab"), minus}) == 0);
    CHECK(call(k, "CompareStringW", {0x409, 1, wide("Jedi"), minus, wide("JEDI"), 4}) == 2);
    CHECK(call(k, "CompareStringW", {0x409, 0, wide("Jedi"), 2, wide("Jedi"), minus}) == 1);

    const uint32_t block = call(k, "LocalAlloc", {0x40, 64});
    CHECK(block != 0 && cpu.read32(block) == 0 && cpu.read32(block + 60) == 0);
    CHECK(call(k, "LocalFree", {block}) == 0);

    const uint32_t buffer = process.memory().alloc(2048);
    CHECK(call(u, "wsprintfA", {buffer, text("%s=%d %04x %c"), text("n"), uint32_t(-5), 0xab, 'z'}) == 11 &&
          cpu.string(buffer) == "n=-5 00ab z");
    CHECK(call(u, "wsprintfA", {buffer, text("%s"), text(std::string(1500, 'x'))}) == 1023 &&
          cpu.string(buffer, 4096).size() == 1023);

    // What can't be had: other programs, and a dialog not in the resources.
    std::string said;
    process.output = [&](const std::string &s) { said += s; };
    CHECK(call(k, "WinExec", {text("control joy.cpl"), 1}) == 2);
    CHECK(said.find("control joy.cpl") != std::string::npos);
    CHECK(call(k, "LoadModule", {text("SETUP.EXE"), 0}) == 2);
    CHECK(call(u, "CreateDialogParamA", {0x400000, 101, 0, 0, 0}) == 0);
    CHECK(call(u, "GetDlgItem", {0, 101}) == 0 && call(u, "SetDlgItemTextA", {0, 101, text("x")}) == 0);
    cpu.write8(buffer, 'x');
    CHECK(call(u, "GetDlgItemTextA", {0, 101, buffer, 16}) == 0 && cpu.read8(buffer) == 0);
    CHECK(call(u, "IsDialogMessageA", {0, buffer}) == 0);

    // A key with keys under it isn't deleted.
    const uint32_t key = process.memory().alloc(4);
    const char *a = "ADVAPI32.dll";
    CHECK(call(a, "RegCreateKeyExA", {0x80000001u, text("Software\\Game\\Sub"), 0, 0, 0, 0, 0, key, 0}) == 0);
    CHECK(call(a, "RegDeleteKeyA", {0x80000001u, text("Software\\Game")}) == 5);
    CHECK(call(a, "RegDeleteKeyA", {0x80000001u, text("software\\game\\sub")}) == 0);
    CHECK(call(a, "RegDeleteKeyA", {0x80000001u, text("Software\\Game\\Sub")}) == 2);
    CHECK(call(a, "RegDeleteKeyA", {0x80000001u, text("Software\\Game")}) == 0);
    CHECK(call(a, "RegOpenKeyExA", {0x80000001u, text("Software\\Game"), 0, 1, key}) == 2);

    // DebugBreak ends the run.
    const Error e = cpu.call(process.provided(k, "DebugBreak"), {}, r);
    CHECK(e && e.message.find("DebugBreak") != std::string::npos);
}

// A3D created as a program creates it, a source made, filled through Lock,
// played once and looped, as the clock moves.
static void testA3d() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    uint32_t clock = 0;
    process.milliseconds = [&] { return clock; };
    x86::A3d a3d(process);
    audio::Mixer mixer(22050);
    a3d.mixer = &mixer;
    uint32_t r = 0;
    auto mem = [&](uint32_t size) { return process.memory().alloc(size); };
    auto guid = [&](const char *g) {
        const uint32_t a = mem(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r));
        return r;
    };
    const uint32_t out = mem(4);
    const uint32_t out2 = mem(4);
    const uint32_t out3 = mem(4);
    const uint32_t out4 = mem(4);
    CHECK(!cpu.call(process.provided("ole32.dll", "CoCreateInstance"),
                    {guid("{92fa2c24-253c-11d2-90fb-006008a1f441}"), 0, 1,
                     guid("{9ae07221-8ac4-11d3-b6aa-00600879f3ee}"), out},
                    r) &&
          r == 0);
    const uint32_t api = cpu.read32(out);
    CHECK(call(api, 15, {0, 0, 0}) == 0);                                                               // Init
    CHECK(call(api, 0, {guid("{4730c6c2-b797-11d3-a33d-00104b67d10e}"), out}) == 0 && cpu.read32(out)); // the geometry
    CHECK(call(api, 0, {guid("{c398e563-d90b-11d1-90fb-006008a1f441}"), out}) == 0);                    // the listener
    CHECK(cpu.read32(out) != 0);
    CHECK(call(api, 17, {0x1, out}) == 0); // NewSource, native (not positioned)
    const uint32_t source = cpu.read32(out);
    CHECK(a3d.sourcesMade() == 1);
    // A second of 1000 Hz mono 8-bit: 1000 bytes.
    const uint32_t format = mem(18);
    std::memset(cpu.memory().data() + format, 0, 18);
    cpu.write16(format, 1);
    cpu.write16(format + 2, 1);
    cpu.write32(format + 4, 1000);
    cpu.write32(format + 8, 1000);
    cpu.write16(format + 12, 1);
    cpu.write16(format + 14, 8);
    CHECK(call(source, 7, {format}) == 0);                              // SetWaveFormat
    CHECK(call(source, 5, {1000}) == 0);                                // AllocateWaveData
    CHECK(call(source, 9, {}) == 1000);                                 // GetWaveSize
    CHECK(call(source, 11, {900, 200, out, out2, out3, out4, 0}) == 0); // Lock, wrapping round
    CHECK(cpu.read32(out2) == 100 && cpu.read32(out4) == 100 && cpu.read32(out3) + 900 == cpu.read32(out));
    for (uint32_t i = 0; i < 100; ++i)
        cpu.write8(cpu.read32(out) + i, 0xc0), cpu.write8(cpu.read32(out3) + i, 0xc0);
    CHECK(call(source, 12, {cpu.read32(out), 100, cpu.read32(out3), 100}) == 0); // Unlock
    // Played once: it moves with the clock, and stops at its end.
    CHECK(call(source, 13, {0}) == 0 && a3d.sourcesPlaying() == 1);
    clock = 250;
    CHECK(call(source, 19, {out}) == 0 && cpu.read32(out) == 250); // GetWavePosition
    CHECK(call(source, 56, {out}) == 0 && cpu.read32(out) == 0x1); // GetStatus: playing
    std::vector<int16_t> mixed(2 * 300);
    mixer.mix(mixed.data(), 300); // 250 bytes at 1000 Hz: about 5500 frames, past its prebuffer
    clock = 1500;
    CHECK(call(source, 56, {out}) == 0 && cpu.read32(out) == 0 && a3d.sourcesPlaying() == 0);
    // The first 100 bytes, heard: 0xc0 is +0x40 << 8.
    mixed.assign(2 * 22050, 0);
    mixer.mix(mixed.data(), 22050);
    CHECK(*std::max_element(mixed.begin(), mixed.end()) == 0x4000);
    // A wave event at the middle: not set until play passes it, then set
    // once (auto-reset).
    uint32_t event = 0;
    const auto wait = process.provided("KERNEL32.dll", "WaitForSingleObject");
    CHECK(!cpu.call(process.provided("KERNEL32.dll", "CreateEventA"), {0, 0, 0, 0}, event) && event);
    CHECK(!cpu.call(wait, {event, 0}, r) && r == 0); // untracked: reads as set
    CHECK(call(source, 59, {500, event}) == 0);      // SetWaveEvent
    CHECK(!cpu.call(wait, {event, 0}, r) && r == 0x102);
    // Looped: it wraps round, and stops where it's stopped.
    CHECK(call(source, 13, {1}) == 0);
    clock = 2000;
    CHECK(call(source, 56, {out}) == 0 && !cpu.call(wait, {event, 0}, r) && r == 0x102);
    clock = 2600;
    CHECK(call(source, 56, {out}) == 0 && !cpu.call(wait, {event, 0}, r) && r == 0);
    CHECK(!cpu.call(wait, {event, 0}, r) && r == 0x102);
    CHECK(call(source, 60, {}) == 0); // ClearWaveEvents
    clock = 3750;
    CHECK(call(source, 19, {out}) == 0 && cpu.read32(out) == 250);
    CHECK(call(source, 56, {out}) == 0 && cpu.read32(out) == (0x1 | 0x4));
    CHECK(call(source, 14, {}) == 0);
    clock = 5000;
    CHECK(call(source, 19, {out}) == 0 && cpu.read32(out) == 250 && a3d.sourcesPlaying() == 0);
    CHECK(call(source, 2, {}) == 0); // Release

    // A 3D source: no format until it has a wave (NiA3dSound asks, to know
    // whether to load its file), then heard from where it is. The listener
    // stays where A3D starts it: at the origin, facing -z, y up, so +x is
    // to its right.
    auto bits = [](float f) {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        return v;
    };
    CHECK(call(api, 17, {0x0, out}) == 0); // NewSource, 3D
    const uint32_t positioned = cpu.read32(out);
    CHECK(call(positioned, 8, {mem(18)}) != 0); // GetWaveFormat: none yet
    CHECK(call(positioned, 7, {format}) == 0);  // SetWaveFormat
    CHECK(call(positioned, 5, {1000}) == 0);    // AllocateWaveData
    CHECK(call(positioned, 11, {0, 1000, out, out2, out3, out4, 0}) == 0);
    std::memset(cpu.memory().data() + cpu.read32(out), 0xc0, 1000);
    CHECK(call(positioned, 12, {cpu.read32(out), 1000, 0, 0}) == 0);
    CHECK(call(positioned, 38, {bits(1), bits(100), 1}) == 0); // SetMinMaxDistance: muted beyond 100
    auto heard = [&](float x) {                                // the loudest left and right while it plays at (x, 0, 0)
        CHECK(call(positioned, 20, {bits(x), 0, 0}) == 0);     // SetPosition3f
        CHECK(call(positioned, 15, {}) == 0);                  // Rewind
        CHECK(call(positioned, 13, {0}) == 0);                 // Play
        clock += 600;
        CHECK(call(positioned, 56, {out}) == 0);
        std::vector<int16_t> both(2 * 22050);
        mixer.mix(both.data(), 22050);
        int left = 0;
        int right = 0;
        for (size_t i = 0; i < both.size(); i += 2)
            left = std::max(left, std::abs(int(both[i]))), right = std::max(right, std::abs(int(both[i + 1])));
        clock += 600;
        CHECK(call(positioned, 56, {out}) == 0 && cpu.read32(out) == 0); // played to its end
        return std::pair{left, right};
    };
    const auto beyond = heard(200);
    CHECK(beyond.first == 0 && beyond.second == 0);
    const auto onTheRight = heard(10);
    CHECK(onTheRight.second > onTheRight.first && onTheRight.second > 0);
    CHECK(onTheRight.second < 0x4000); // fainter for its distance
    CHECK(call(positioned, 2, {}) == 0);
}

// Pixel conversion: the quick paths (a table per 16-bit format, the
// value itself for 32-bit) give what PixelFormat::toArgb does.
static void testArgbConverter() {
    using reluva::x86::dx::ArgbConverter;
    using reluva::x86::dx::PixelFormat;
    PixelFormat x888{reluva::x86::dx::kPfRgb, 0, 32, 0xff0000, 0xff00, 0xff, 0};
    PixelFormat a888{
        reluva::x86::dx::kPfRgb | reluva::x86::dx::kPfAlphaPixels, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000u};
    PixelFormat r565{reluva::x86::dx::kPfRgb, 0, 16, 0xf800, 0x07e0, 0x001f, 0};
    PixelFormat a1555{reluva::x86::dx::kPfRgb | reluva::x86::dx::kPfAlphaPixels, 0, 16, 0x7c00, 0x03e0, 0x001f, 0x8000};
    uint32_t seed = 12345;
    for (const PixelFormat &f : {x888, a888, r565, a1555}) {
        const ArgbConverter convert(f, nullptr);
        std::vector<uint8_t> bytes(64 * 4);
        for (uint8_t &b : bytes)
            b = uint8_t((seed = seed * 1103515245u + 12345u) >> 16);
        const int n = int(bytes.size() / f.bytes());
        std::vector<uint32_t> out(size_t(n), 0);
        convert.row(bytes.data(), n, out.data());
        bool same = true;
        for (int i = 0; i < n; ++i) {
            uint32_t v = 0;
            std::memcpy(&v, bytes.data() + size_t(i) * f.bytes(), f.bytes());
            same = same && out[size_t(i)] == f.toArgb(v, nullptr) && convert(v) == out[size_t(i)];
        }
        CHECK(same);
    }
}

// DirectInput's objects, listed and asked for; and what neither device has.
static void testInputObjects() {
    test::ComProgram p;
    const x86::DirectInput directInput(p.process);
    const uint32_t out = p.memory(16);
    uint32_t r = 1;
    const uint32_t iid = p.guid("{9a4cb684-236d-11d3-8e9d-00c04f6844ae}");
    CHECK(!p.cpu.call(p.process.provided("DINPUT.dll", "DirectInputCreateEx"), {0, 0x700, iid, out, 0}, r) && r == 0);
    const uint32_t input = p.cpu.read32(out);
    const uint32_t mouse = p.guid("{6f1d2b60-d5a0-11cf-bfc7-444553540000}");
    CHECK(p.call(input, "CreateDevice", {mouse, out, 0}) == 0);
    const uint32_t device = p.cpu.read32(out);
    std::vector<std::string> names;
    const uint32_t note = p.cpu.addNative("test!Object", [&](x86::Cpu &c) {
        CHECK(c.read32(c.arg(0)) == 316 && c.arg(1) == 7);
        names.push_back(c.string(c.arg(0) + 32));
        c.reg[x86::Cpu::EAX] = 1;
        return 8u;
    });
    CHECK(p.call(device, "EnumObjects", {note, 7, 0}) == 0 && names.size() == 7);
    names.clear();
    CHECK(p.call(device, "EnumObjects", {note, 7, 0xc}) == 0 && names.size() == 4 && names[0] == "Button 0");
    const uint32_t info = p.memory(316);
    p.cpu.write32(info, 292);
    CHECK(p.call(device, "GetObjectInfo", {info, 0x101, 2}) == 0);
    CHECK(p.cpu.read32(info + 20) == 4 && p.cpu.string(info + 32) == "Y-axis");
    CHECK(p.call(device, "GetObjectInfo", {info, 4, 1}) == 0x80070002u); // no data format's set
    p.cpu.write32(out + 4, 5);
    CHECK(p.call(device, "CreateEffect", {iid, 0, out + 4, 0}) == 0x80040154u && p.cpu.read32(out + 4) == 0);
    CHECK(p.call(device, "EnumEffects", {note, 7, 0}) == 0 && names.size() == 4);
    CHECK(p.call(device, "GetForceFeedbackState", {out}) == 0x80004001u);
}

// A3D's own loading of a WAVE file, and a material copied.
static void testA3dFiles(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp);
    std::vector<uint8_t> wave;
    auto word = [&](uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i)
            wave.push_back(uint8_t(v >> (8 * i)));
    };
    for (const uint32_t v : {0x46464952u, 40u, 0x45564157u, 0x20746d66u, 16u, 1u | 1u << 16, 8000u, 8000u,
                             1u | 8u << 16, 0x61746164u, 4u, 0x40302010u})
        word(v, 4);
    std::ofstream(tmp / "a.wav", std::ios::binary)
        .write(reinterpret_cast<const char *>(wave.data()), std::streamsize(wave.size()));
    test::ComProgram p;
    const x86::A3d a3d(p.process);
    p.process.setProgram("Prog.exe", "C:\\Game\\");
    p.process.setCurrentFolder("C:\\Game");
    p.process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        return tmp / path.substr(path.find_last_of('\\') + 1);
    };
    const uint32_t out = p.memory(16);
    uint32_t r = 1;
    CHECK(!p.cpu.call(p.process.provided("ole32.dll", "CoCreateInstance"),
                      {p.guid("{92fa2c24-253c-11d2-90fb-006008a1f441}"), 0, 1,
                       p.guid("{9ae07221-8ac4-11d3-b6aa-00600879f3ee}"), out},
                      r) &&
          r == 0);
    const uint32_t api = p.cpu.read32(out);
    CHECK(p.call(api, "NewSource", {1, out}) == 0);
    const uint32_t source = p.cpu.read32(out);
    const uint32_t name = p.memory(32);
    p.cpu.writeString(name, "none.wav", 32);
    CHECK(p.call(source, "LoadWaveFile", {name}) != 0);
    p.cpu.writeString(name, "a.wav", 32);
    CHECK(p.call(source, "LoadWaveFile", {name}) == 0 && p.call(source, "GetAudioSize", {}) == 4);
    const uint32_t format = p.memory(18);
    CHECK(p.call(source, "GetAudioFormat", {format}) == 0 && p.cpu.read32(format + 4) == 8000);
    CHECK(p.call(api, "QueryInterface", {p.guid("{4730c6c2-b797-11d3-a33d-00104b67d10e}"), out}) == 0);
    CHECK(p.call(p.cpu.read32(out), "NewMaterial", {out}) == 0);
    const uint32_t material = p.cpu.read32(out);
    CHECK(p.call(material, "Duplicate", {out}) == 0 && p.interfaceOf(p.cpu.read32(out)) == "IA3dMaterial");
    CHECK(p.call(material, "Save", {name}) != 0);
}

static const test::Suite kSuite(
    "common.unit.windows",
    {
        {"sound streams", [](const std::filesystem::path &) { testMixerStream(); }},
        {"WinMM wave output", [](const std::filesystem::path &) { testWaveOut(); }},
        {"WinMM wave output, all of it", [](const std::filesystem::path &) { testWaveOutAll(); }},
        {"WinMM MIDI output", [](const std::filesystem::path &) { testMidiOut(); }},
        {"threads", [](const std::filesystem::path &) { testThreads(); }},
        {"msvcrt and files", [](const std::filesystem::path &tmp) { testMsvcrtAndFiles(tmp / "msvcrt"); }},
        {"msvcp60", [](const std::filesystem::path &tmp) { testMsvcp60(tmp / "msvcp60"); }},
        {"fixed date", [](const std::filesystem::path &tmp) { testFixedDate(tmp / "date"); }},
        {"x87 invalid operations", [](const std::filesystem::path &) { testX87NaN(); }},
        {"windows and registry", [](const std::filesystem::path &) { testWindowsAndRegistry(); }},
        {"a window maximized", [](const std::filesystem::path &) { testMaximizing(); }},
        {"message wait pumps idle", [](const std::filesystem::path &) { testMessageWaitPumpsIdle(); }},
        {"send across threads", [](const std::filesystem::path &) { testSendAcrossThreads(); }},
        {"directx", [](const std::filesystem::path &) { testDirectX(); }},
        {"input", [](const std::filesystem::path &) { testInput(); }},
        {"input objects", [](const std::filesystem::path &) { testInputObjects(); }},
        {"DirectInput 8", [](const std::filesystem::path &) { testInput8(); }},
        {"DirectInput's Controllers", [](const std::filesystem::path &) { testInputGamepads(); }},
        {"a3d", [](const std::filesystem::path &) { testA3d(); }},
        {"a3d files", [](const std::filesystem::path &tmp) { testA3dFiles(tmp / "a3dfiles"); }},
        {"direct3d 5", [](const std::filesystem::path &) { testDirect3D5(); }},
        {"retained mode", [](const std::filesystem::path &) { testRetainedMode(); }},
        {"user and kernel, more", [](const std::filesystem::path &tmp) { testUserAndKernelMore(tmp); }},
        {"direct3d 1", [](const std::filesystem::path &) { testDirect3D1(); }},
        {"directplay", [](const std::filesystem::path &) { testDirectPlay(); }},
        {"directplay changes", [](const std::filesystem::path &) { testDirectPlayChanges(); }},
        {"directplay migration", [](const std::filesystem::path &) { testDirectPlayMigration(); }},
        {"directplay strangers", [](const std::filesystem::path &) { testDirectPlayStrangers(); }},
        {"directplay joins", [](const std::filesystem::path &) { testDirectPlayJoins(); }},
        {"directplay forged joins", [](const std::filesystem::path &) { testDirectPlayForgedJoins(); }},
        {"directplay limits", [](const std::filesystem::path &) { testDirectPlayLimits(); }},
        {"directplay queue", [](const std::filesystem::path &) { testDirectPlayQueue(); }},
        {"directplay slow links", [](const std::filesystem::path &) { testDirectPlaySlowLinks(); }},
        {"directplay resending", [](const std::filesystem::path &) { testDirectPlayResending(); }},
        {"directplay close", [](const std::filesystem::path &) { testDirectPlayClose(); }},
        {"directplay time", [](const std::filesystem::path &) { testDirectPlayTime(); }},
        {"directplay searches", [](const std::filesystem::path &) { testDirectPlaySearches(); }},
        {"directplay strange host", [](const std::filesystem::path &) { testDirectPlayStrangeHost(); }},
        {"directplay poor lines", [](const std::filesystem::path &) { testDirectPlayPoorLines(); }},
        {"directplay lobby", [](const std::filesystem::path &) { testDirectPlayLobby(); }},
        {"directplay 4", [](const std::filesystem::path &) { testDirectPlay4(); }},
        {"dialogs", [](const std::filesystem::path &) { testDialogs(); }},
        {"joysticks", [](const std::filesystem::path &) { testJoysticks(); }},
        {"gdi", [](const std::filesystem::path &) { testGdi(); }},
        {"window drawing", [](const std::filesystem::path &) { testWindowDrawing(); }},
        {"cursors", [](const std::filesystem::path &) { testCursors(); }},
        {"odds and ends", [](const std::filesystem::path &) { testOddsAndEnds(); }},
        {"cd audio", [](const std::filesystem::path &tmp) { testCdAudio(tmp / "cdaudio"); }},
        {"directsound", [](const std::filesystem::path &) { testDirectSound(); }},
        {"DirectSound 8", [](const std::filesystem::path &) { testDirectSound8(); }},
        {"DirectSound's Notifications Awaited", [](const std::filesystem::path &) { testDirectSoundNotifyWait(); }},
        {"sound 3d", [](const std::filesystem::path &) { testSound3d(); }},
        {"pixel conversion", [](const std::filesystem::path &) { testArgbConverter(); }},
    });
