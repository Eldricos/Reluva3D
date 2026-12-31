// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests of MMSYSTEM for 16-bit programs: buffers written to waveOut, single
// sounds, and MCI by numbers and words, each heard through a mixer.

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "emulation/x86/win16_multimedia.h"
#include "tests/support/test.h"
#include "tests/support/win16_desktop.h"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::test;
using x86::Cpu16;
using x86::FarPointer;

namespace {

constexpr int kRate = 8000;
constexpr uint32_t kWindow = 0x10000; // waveOutOpen's callbacks
constexpr uint32_t kTask = 0x20000;
constexpr uint32_t kFunction = 0x30000;

/** The desktop with sound: time passes and is heard together. */
struct Studio : Win16Desktop {
    audio::Mixer mixer{kRate};
    x86::Win16Multimedia multimedia{process, user, mixer};
    std::vector<int16_t> heard; // one side of it
    // What the window was told: message, wParam and the header or device.
    std::vector<std::vector<uint32_t>> told;
    uint16_t window = 0;

    Studio() {
        user.pump = [this](bool wait, int milliseconds) {
            if (wait)
                pass(std::max(1, milliseconds));
        };
        addClass("Listener", [this](uint16_t w, uint16_t message, uint16_t word, uint32_t data) {
            if (message >= 0x3b9 && message <= 0x3bd) {
                told.push_back({message, word, data});
                return 0u;
            }
            return defaultFor(w, message, word, data);
        });
        window = create("Listener", "", 0, {0, 0, 10, 10});
    }
    uint32_t sound(const char *name, auto... arguments) { return call("MMSYSTEM", name, arguments...); }
    void pass(int milliseconds) {
        time += uint32_t(milliseconds);
        std::vector<int16_t> both(size_t(milliseconds) * kRate / 1000 * 2);
        mixer.mix(both.data(), int(both.size() / 2));
        for (size_t i = 0; i < both.size(); i += 2)
            heard.push_back(both[i]);
    }
    std::vector<std::vector<uint32_t>> takeTold() {
        settle();
        return std::exchange(told, {});
    }
    /** Opens a device for 8-bit sound at 8000 Hz; its handle. */
    uint16_t openWave(uint32_t how, uint32_t target, uint32_t instance = 0) {
        const FarPointer format = room(16);
        const uint16_t fields[] = {1, 1, kRate, 0, kRate, 0, 1, 8};
        for (uint16_t i = 0; i < 8; ++i)
            cpu.write16(format + i * 2u, fields[i]);
        const FarPointer handle = room(2);
        CHECK(sound("waveOutOpen", Long{handle}, 0xffff, Long{format}, Long{target}, Long{instance}, Long{how}) == 0);
        return cpu.read16(handle);
    }
    /** A buffer of one value, its header prepared. */
    FarPointer buffer(uint16_t device, uint16_t size, uint8_t value, uint32_t flags = 0, uint32_t loops = 0) {
        const FarPointer data = room(size);
        std::fill_n(cpu.at(data, size), size, value);
        const FarPointer header = room(32);
        cpu.write32(header, data);
        cpu.write32(header + 4, size);
        cpu.write32(header + 20, loops);
        CHECK(sound("waveOutPrepareHeader", device, Long{header}, 32) == 0);
        cpu.write32(header + 16, cpu.read32(header + 16) | flags);
        return header;
    }
};

// A program finds the library only where there's sound, first by its file.
void testLibrary() {
    const auto look = [](Win16Desktop &d) {
        const FarPointer path = d.text("C:\\WINDOWS\\SYSTEM\\MMSYSTEM.DLL");
        CHECK(d.cpu.setSegment(Cpu16::DS, uint16_t(path >> 16)));
        d.cpu.set16(Cpu16::DX, uint16_t(path));
        d.cpu.set16(Cpu16::AX, 0x4300);
        CHECK(d.cpu.interrupt(d.cpu, 0x21));
        return !(d.cpu.flags & Cpu16::CF);
    };
    Win16Desktop silent;
    CHECK(!look(silent) && silent.call("KERNEL", "LoadLibrary", "MMSYSTEM.DLL") < 32);
    CHECK(silent.call("SOUND", "OpenSound") == 0xffff);
    Studio s;
    CHECK(look(s) && s.cpu.get16(Cpu16::CX) == 0x20);
    const auto library = uint16_t(s.call("KERNEL", "LoadLibrary", "MMSYSTEM.DLL"));
    CHECK(library >= 32 && s.call("KERNEL", "GetProcAddress", library, "waveOutOpen") ==
                               s.process.loader().procedure("MMSYSTEM", "WAVEOUTOPEN"));
    // Some are imported by number.
    for (const auto &[number, name] : {std::pair{2, "sndPlaySound"},
                                       {201, "midiOutGetNumDevs"},
                                       {202, "midiOutGetDevCaps"},
                                       {401, "waveOutGetNumDevs"},
                                       {701, "mciSendCommand"},
                                       {706, "mciGetErrorString"}})
        CHECK(s.process.loader().procedure("MMSYSTEM", "", uint16_t(number)) ==
              s.process.loader().procedure("MMSYSTEM", name));
    const FarPointer caps = s.room(50);
    CHECK(s.sound("midiOutGetDevCaps", 0, Long{caps}, 50) == 0 && s.cpu.string(caps + 6).starts_with("Reluva"));
    CHECK(s.cpu.read16(caps + 38) == 2 && s.cpu.read16(caps + 44) == 0xffff); // a synthesizer, on every channel
    CHECK(s.sound("midiOutGetDevCaps", 1, Long{caps}, 50) == 2 && s.sound("midiOutGetDevCaps", 0, Long{caps}, 10));
    CHECK(s.sound("waveOutGetNumDevs") == 1 && s.sound("midiOutGetNumDevs") == 1 && s.sound("auxGetNumDevs") == 0);
}

// Buffers follow one another, and the window is told of each at its end.
void testWaves() {
    Studio s;
    const uint16_t device = s.openWave(kWindow, s.window);
    const FarPointer first = s.buffer(device, 80, 0xc0); // 10 ms
    const FarPointer second = s.buffer(device, 160, 0x40);
    CHECK(s.sound("waveOutWrite", device, Long{first}, 32) == 0 &&
          s.sound("waveOutWrite", device, Long{second}, 32) == 0);
    CHECK(s.sound("waveOutWrite", device, Long{first}, 32) == 33 && s.sound("waveOutClose", device) == 33 &&
          s.sound("waveOutUnprepareHeader", device, Long{first}, 32) == 33);
    CHECK((s.takeTold() == std::vector<std::vector<uint32_t>>{{0x3bb, device, 0}}));
    s.pass(20);
    CHECK(s.heard[0] == 0x4000 && s.heard[79] == 0x4000 && s.heard[80] == -0x4000 && s.heard[159] == -0x4000);
    CHECK((s.takeTold() == std::vector<std::vector<uint32_t>>{{0x3bd, device, first}}));
    CHECK((s.cpu.read32(first + 16) & 0x13) == 3 && (s.cpu.read32(second + 16) & 0x13) == 0x12);
    const FarPointer time = s.room(8);
    s.cpu.write16(time, 1);
    CHECK(s.sound("waveOutGetPosition", device, Long{time}, 8) == 0 && s.cpu.read32(time + 2) == 20);
    s.cpu.write16(time, 16); // SMPTE, which it gives in bytes instead
    CHECK(s.sound("waveOutGetPosition", device, Long{time}, 8) == 0 && s.cpu.read16(time) == 4 &&
          s.cpu.read32(time + 2) == 160);
    // Dropped, it's done too.
    CHECK(s.sound("waveOutReset", device) == 0 && s.sound("waveOutClose", device) == 0);
    s.pass(10);
    CHECK(s.heard.back() == 0);
    CHECK((s.takeTold() == std::vector<std::vector<uint32_t>>{{0x3bd, device, second}, {0x3bc, device, 0}}));
    CHECK(s.sound("waveOutReset", device) == 5);
}

// A loop of two buffers, twice; what's told to the program's queue and to a function.
void testWaveCallbacks() {
    Studio s;
    const uint16_t device = s.openWave(kTask, s.instance());
    const FarPointer first = s.buffer(device, 8, 0x90, 4, 2); // begins a loop
    const FarPointer last = s.buffer(device, 8, 0xa0, 8);     // ends it
    s.sound("waveOutWrite", device, Long{first}, 32);
    s.pass(1);
    CHECK(s.heard.back() == 0);
    s.sound("waveOutWrite", device, Long{last}, 32);
    s.heard.clear();
    s.pass(5);
    CHECK(s.heard[7] == 0x1000 && s.heard[8] == 0x2000 && s.heard[16] == 0x1000 && s.heard[31] == 0x2000 &&
          s.heard[32] == 0);
    const FarPointer m = s.room(18);
    std::vector<uint32_t> messages;
    while (s.userCall("PeekMessage", Long{m}, 0, 0x3bb, 0x3bd, 1)) {
        CHECK(s.cpu.read16(m) == 0);
        messages.push_back(s.cpu.read32(m + 6));
    }
    CHECK((messages == std::vector<uint32_t>{0, first, last}));

    std::vector<std::vector<uint32_t>> called;
    // It takes the device, message, its own number and two more: 16 bytes.
    const FarPointer function = s.cpu.addNative("callback", [&](Cpu16 &c) {
        called.push_back({c.arg16(14), c.arg16(12), c.arg32(8), c.arg32(4)});
        return uint16_t(16);
    });
    const uint16_t other = s.openWave(kFunction, function, 0x12345678);
    CHECK(other != device);
    const FarPointer header = s.buffer(other, 8, 0x90);
    s.sound("waveOutWrite", other, Long{header}, 32);
    s.pass(5);
    s.settle();
    CHECK((called ==
           std::vector<std::vector<uint32_t>>{{other, 0x3bb, 0x12345678, 0}, {other, 0x3bd, 0x12345678, header}}));
}

std::vector<uint8_t> tone(size_t frames) {
    audio::Sound sound;
    sound.rate = kRate;
    sound.channels = 1;
    sound.samples.assign(frames, 1000);
    return audio::encodePcmWav(sound);
}

// From the program's memory, waited for; from a file, by its name and by an event's.
void testPlaySound(const std::filesystem::path &folder) {
    Studio s;
    std::filesystem::create_directories(folder);
    CHECK(writeFile(folder / "ding.wav", tone(80)));
    const std::string settings = "[sounds]\r\nSystemStart=ding.wav,Windows Start\r\n";
    CHECK(writeFile(folder / "win.ini", std::vector<uint8_t>(settings.begin(), settings.end())));
    s.process.mapPath = [&](const std::string &path, bool) {
        return fs::findFile(folder, path.substr(path.rfind('\\') + 1));
    };
    constexpr int kAsync = 1;
    constexpr int kMemory = 4;
    constexpr int kLoop = 8;
    constexpr int kNoStop = 0x10;
    const std::vector<uint8_t> wav = tone(160);
    const FarPointer memory = s.room(uint16_t(wav.size()));
    std::ranges::copy(wav, s.cpu.at(memory, uint32_t(wav.size())));
    const uint32_t started = s.time;
    CHECK(s.sound("sndPlaySound", Long{memory}, kMemory) == 1 && s.time - started == 20);
    CHECK(std::ranges::count(s.heard, 1000) == 160);

    for (const char *name : {"ding", "DING.WAV", "SystemStart"}) {
        s.heard.clear();
        CHECK(s.sound("sndPlaySound", name, kAsync) == 1);
        CHECK(s.sound("sndPlaySound", name, kAsync | kNoStop) == 0);
        s.pass(20);
        CHECK(std::ranges::count(s.heard, 1000) == 80);
    }
    CHECK(s.sound("sndPlaySound", "none", kAsync) == 0);
    s.heard.clear();
    CHECK(s.sound("sndPlaySound", "ding", kAsync | kLoop) == 1);
    s.pass(50);
    CHECK(s.heard.back() == 1000 && s.sound("sndPlaySound", Long{0}, 0) == 1);
    s.pass(10);
    CHECK(s.heard.back() == 0);
}

// Music by MCI's numbers, as SimAnt plays it, and by its words.
void testMci(const std::filesystem::path &folder) {
    Studio s;
    std::filesystem::create_directories(folder);
    // Two quarter notes at 120 a minute: format 0, 96 ticks to each.
    const uint8_t music[] = {'M', 'T', 'h',  'd',  0,  0,  0,    6,    0,    0,    0,    1,    0,    96,
                             'M', 'T', 'r',  'k',  0,  0,  0,    20,   0x00, 0x90, 60,   64,   0x60, 0x80,
                             60,  0,   0x00, 0x90, 62, 64, 0x60, 0x80, 62,   0,    0x00, 0xff, 0x2f, 0};
    CHECK(writeFile(folder / "song.mid", std::vector<uint8_t>(std::begin(music), std::end(music))));
    CHECK(writeFile(folder / "movie.avi", tone(1)));
    s.process.mapPath = [&](const std::string &path, bool) {
        return fs::findFile(folder, path.substr(path.rfind('\\') + 1));
    };
    constexpr int kOpen = 0x803;
    constexpr int kClose = 0x804;
    constexpr int kPlay = 0x806;
    constexpr int kSet = 0x80d;
    constexpr int kStatus = 0x814;
    const FarPointer open = s.room(20); // MCI_OPEN_PARMS
    s.cpu.write32(open + 12, s.text("C:\\GAME\\SONG.MID"));
    CHECK(s.sound("mciSendCommand", 0, kOpen, Long{0x200}, Long{open}) == 0);
    const uint16_t device = s.cpu.read16(open + 4);
    CHECK(device == 1);
    const FarPointer parameters = s.room(32);
    CHECK(s.sound("mciSendCommand", device, kSet, Long{0x400}, Long{parameters}) == 0); // in milliseconds
    s.cpu.write32(parameters + 8, 1);
    CHECK(s.sound("mciSendCommand", device, kStatus, Long{0x100}, Long{parameters}) == 0 &&
          s.cpu.read32(parameters + 4) == 1000);
    // From the start, telling the window at its end.
    s.cpu.write32(parameters, s.window);
    s.cpu.write32(parameters + 4, 0);
    CHECK(s.sound("mciSendCommand", device, kPlay, Long{4 | 1}, Long{parameters}) == 0);
    s.pass(500);
    CHECK(*std::ranges::max_element(s.heard) > 500 && s.takeTold().empty());
    s.pass(510);
    CHECK((s.takeTold() == std::vector<std::vector<uint32_t>>{{0x3b9, 1, device}}));
    CHECK(s.sound("mciSendCommand", 0xffff, kClose, Long{0}, Long{0}) == 0);
    CHECK(s.sound("mciSendCommand", device, kPlay, Long{0}, Long{parameters}) == 257);

    const FarPointer answer = s.room(64);
    const auto say = [&](const char *command) {
        const uint32_t error = s.sound("mciSendString", command, Long{answer}, 64, s.window);
        return error ? std::to_string(error) : s.cpu.string(answer);
    };
    CHECK(say("open song.mid alias tune") == "1" && say("status tune length") == "8");
    const uint32_t started = s.time;
    CHECK(say("play tune wait").empty() && s.time - started >= 1000 && s.time - started < 1050);
    CHECK(say("status tune mode") == "stopped" && s.sound("mciGetDeviceID", "TUNE") == 1);
    // There's no driver for movies or a CD.
    CHECK(say("open movie.avi") == "263" && say("open cdaudio") == "263");
    CHECK(s.sound("mciGetErrorString", Long{263}, Long{answer}, 64) == 1 && !s.cpu.string(answer).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.win16_multimedia",
           {
               {"library", [](const std::filesystem::path &) { testLibrary(); }},
               {"waves", [](const std::filesystem::path &) { testWaves(); }},
               {"wave callbacks", [](const std::filesystem::path &) { testWaveCallbacks(); }},
               {"play sound", [](const std::filesystem::path &tmp) { testPlaySound(tmp / "sound"); }},
               {"mci", [](const std::filesystem::path &tmp) { testMci(tmp / "mci"); }},
           });
