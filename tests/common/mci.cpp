// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WINMM's MCI devices, by message and by text, and PlaySound, as a program
// uses them.
//
//   reluva-tests common.unit.mci

#include "audio/mixer.h"
#include "audio/wav.h"
#include "common/stream.h"
#include "common/text.h"
#include "emulation/x86/cdaudio.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/common/three_colour_movie.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr int kRate = 44000; // 44 frames a millisecond
constexpr uint32_t kNotifyMessage = 0x3b9;

// Half a second, its left louder for the second half.
std::vector<uint8_t> tone() {
    audio::Sound s;
    s.rate = 8000;
    s.channels = 1;
    for (int i = 0; i < 4000; ++i)
        s.samples.push_back(int16_t(i < 2000 ? 1000 : 3000));
    return audio::encodePcmWav(s);
}

// Two beats at 120 a minute, 96 ticks each, a note on for the first, then
// one beat at 60.
std::vector<uint8_t> song() {
    return {'M', 'T',  'h',  'd', 0,    0,    0,    6, 0,    0,  0,   1,  0,    96,   'M',
            'T', 'r',  'k',  0,   0,    0,    24,   0, 0x90, 60, 100, 96, 0x80, 60,   0,
            96,  0xff, 0x51, 3,   0x0f, 0x42, 0x40, 0, 0xb0, 7,  100, 96, 0xff, 0x2f, 0};
}

// A program with those files, on a clock of its own: a millisecond passes,
// and is heard, each time all its threads wait.
struct Program : test::ComProgram {
    std::filesystem::path folder;
    audio::Mixer mixer{kRate};
    x86::MediaLibraries media{(process.useHostThreads(), process), [this] {
                                  x86::MediaLibraries::Machine machine;
                                  machine.midiMixer = &mixer;
                                  machine.waveMixer = &mixer;
                                  return machine;
                              }()};
    uint32_t clock = 1000;
    int heard = 0; // the last millisecond's loudest
    uint32_t window = 0;
    uint32_t answer = 0;
    uint32_t drawnIn = 0;
    uint32_t colour = 0;
    int drawnWidth = 0;

    explicit Program(const std::filesystem::path &tmp) : folder(tmp) {
        std::filesystem::create_directories(tmp);
        CHECK(writeFile(tmp / "TONE.WAV", tone()) && writeFile(tmp / "SONG.MID", song()));
        CHECK(writeFile(tmp / "MOVIE.AVI", test::threeColourMovie()));
        CHECK(writeFile(tmp / "track02.wav", tone()));
        process.mapPath = [this](const std::string &path, bool) -> std::optional<std::filesystem::path> {
            const std::filesystem::path file = folder / text::toUpper(path.substr(path.rfind('\\') + 1));
            return std::filesystem::exists(file) ? std::optional(file) : std::nullopt;
        };
        process.milliseconds = [this] { return clock; };
        process.idleTick = [this] {
            ++clock;
            int16_t frames[88];
            mixer.mix(frames, 44);
            heard = 0;
            for (const int16_t f : frames)
                heard = std::max(heard, std::abs(int(f)));
        };
        process.windowDrawn = [this](uint32_t w, const uint32_t *pixels, int width, int height) {
            drawnIn = w;
            colour = pixels[height / 2 * width + width / 2];
            drawnWidth = width;
        };
        media.cdAudio().disc = [this] { return x86::CdAudio::discIn(folder); };
    }
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0xffffffff;
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    void sleep(uint32_t ms) {
        process.wait([] { return false; }, ms);
    }
    void run(std::function<void()> body) {
        process.provideStdcall("TEST.dll", "Main", 0, [this, body = std::move(body)](x86::Cpu &) {
            CHECK(process.registerWindowClass("Host", process.provided("USER32.dll", "DefWindowProcA")));
            window =
                call("USER32.dll", "CreateWindowExA", {0, text("Host"), 0, 0x10000000, 0, 0, 200, 100, 0, 0, 0, 0});
            answer = memory(128);
            CHECK(window != 0);
            body();
            return 0u;
        });
        x86::Win32Process::Module exe;
        exe.entry = process.provided("TEST.dll", "Main");
        uint32_t code = 0;
        CHECK(!process.run(exe, code));
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = memory(uint32_t(s.size()) + 1);
        cpu.writeString(at, s, uint32_t(s.size()) + 1);
        return at;
    }
    // A command string's error.
    uint32_t error(const std::string &line) {
        return call("WINMM.dll", "mciSendStringA", {text(line), answer, 128, window});
    }
    // What one answers.
    std::string say(const std::string &line) {
        const uint32_t e = error(line);
        return e ? "error " + std::to_string(e) : cpu.string(answer);
    }
    uint32_t send(uint32_t id, uint32_t message, uint32_t flags, uint32_t parms) {
        return call("WINMM.dll", "mciSendCommandA", {id, message, flags, parms});
    }
    // How the next play that has ended said it did, and of which device; 0 if none has.
    uint32_t notified(uint32_t device) {
        const uint32_t msg = memory(28);
        if (!call("USER32.dll", "PeekMessageA", {msg, window, kNotifyMessage, kNotifyMessage, 1}))
            return 0;
        CHECK(cpu.read32(msg + 12) == device);
        return cpu.read32(msg + 8);
    }
};

void testWave(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.run([&p] {
        CHECK(p.say("open tone.wav type waveaudio alias Beep") == "1");
        CHECK(p.error("open tone.wav alias beep") == 289 && p.error("open none.wav") == 275);
        CHECK(p.error("open song.mid type waveaudio alias bad") == 296);
        CHECK(p.say("status beep length") == "500" && p.say("status beep mode") == "stopped");
        CHECK(p.say("status beep samplespersec") == "8000" && p.say("status beep bitspersample") == "16");
        CHECK(p.say("STATUS Beep Time Format wait") == "milliseconds");
        CHECK(p.error("set beep time format samples") == 0 && p.say("status beep length") == "4000");
        CHECK(p.error("set beep time format bytes") == 0 && p.say("status beep length") == "8000");
        CHECK(p.error("set beep time format tmsf") == 293 && p.error("set beep time format ms") == 0);

        // Played, it says when it's done.
        CHECK(p.error("play beep notify") == 0 && p.say("status beep mode") == "playing");
        p.sleep(100);
        CHECK(p.heard > 950 && p.heard < 1050 && p.say("status beep position") == "100" && !p.notified(1));
        p.sleep(300);
        CHECK(p.heard > 2850 && p.heard < 3150);
        CHECK(p.error("pause beep") == 0 && p.say("status beep mode") == "paused");
        p.sleep(300);
        CHECK(p.heard == 0 && p.say("status beep position") == "400" && !p.notified(1));
        CHECK(p.error("resume beep") == 0);
        p.sleep(90);
        CHECK(!p.notified(1));
        p.sleep(15);
        CHECK(p.notified(1) == 1 && p.say("status beep mode") == "stopped" && p.heard == 0);
        // At its end there's no more to play until it's sent back.
        CHECK(p.say("status beep position") == "500" && p.error("seek beep to start") == 0);

        // Stopped, or played somewhere else, what was to come won't.
        CHECK(p.error("play beep from 100 to 200 notify") == 0 && p.error("stop beep") == 0 && p.notified(1) == 4);
        CHECK(p.error("play beep from 100 notify") == 0 && p.error("play beep from 200 notify") == 0);
        CHECK(p.notified(1) == 2 && !p.notified(1));
        // The program waits for this one.
        const uint32_t before = p.clock;
        CHECK(p.error("play beep from 250 to 350 wait") == 0 && p.notified(1) == 4);
        CHECK(p.clock - before >= 100 && p.clock - before <= 103);
        CHECK(p.error("play beep from 600") == 282 && p.error("play beep from x") == 270);
        CHECK(p.error("play beep sideways") == 259 && p.error("dance beep") == 261 && p.error("") == 267);

        CHECK(p.call("WINMM.dll", "mciGetDeviceIDA", {p.text("BEEP")}) == 1);
        CHECK(p.say("capability beep can play") == "true" && p.say("capability beep has video") == "false");
        CHECK(p.say("capability beep device type") == "waveaudio");
        CHECK(p.say("sysinfo all quantity open") == "1" && p.say("sysinfo waveaudio name 1 open") == "Beep");
        CHECK(p.say("sysinfo all quantity") == "4" && p.say("sysinfo all name 1") == "cdaudio");
        CHECK(p.error("close beep notify") == 0 && p.notified(1) == 1);
        CHECK(p.error("status beep mode") == 263 && p.send(1, 0x804, 0, 0) == 257);
        CHECK(p.call("WINMM.dll", "mciGetErrorStringA", {263, p.answer, 128}) == 1 &&
              p.cpu.string(p.answer).size() > 9);
        CHECK(p.call("WINMM.dll", "mciGetErrorStringA", {9999, p.answer, 128}) == 0);

        // A file that isn't open is for as long as it plays.
        CHECK(p.error("play tone.wav") == 0 && p.say("sysinfo all quantity open") == "1");
        p.sleep(510);
        CHECK(p.say("sysinfo all quantity open") == "0" && p.say("status tone.wav length") == "500");
        CHECK(p.say("sysinfo all quantity open") == "0" && p.error("seek tone.wav to 10") == 303);
        CHECK(p.error("play tone.wav notify") == 300 && p.error("play \"tone.wav\" from 400 wait") == 0);
        CHECK(p.say("sysinfo all quantity open") == "0");
    });
}

void testSequencer(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.run([&p] {
        // By message: MCI_OPEN with an element alone, then its length.
        const uint32_t parms = p.memory(32);
        p.cpu.write32(parms + 12, p.text("SONG.MID"));
        CHECK(p.send(0, 0x803, 0x200, parms) == 0);
        const uint32_t id = p.cpu.read32(parms + 4);
        const auto status = [&](uint32_t item) {
            p.cpu.write32(parms + 8, item);
            CHECK(p.send(id, 0x814, 0x100, parms) == 0);
            return p.cpu.read32(parms + 4);
        };
        CHECK(status(6) == 0x4001 && status(1) == 12); // song pointer: sixteenth notes
        CHECK(status(0x4002) == 120 && status(0x400a) == 1216 && status(3) == 1);
        p.cpu.write32(parms + 4, 0);
        CHECK(p.send(id, 0x80d, 0x400, parms) == 0 && status(1) == 2000);
        // MCI_PLAY with MCI_NOTIFY, from the start.
        p.cpu.write32(parms, p.window);
        CHECK(p.send(id, 0x806, 1, parms) == 0 && status(4) == 526);
        p.sleep(100);
        CHECK(p.heard > 100);
        p.sleep(1100);
        CHECK(status(0x4002) == 60 && status(2) == 1200 && p.heard < 100);
        p.sleep(810);
        CHECK(p.notified(id) == 1 && status(4) == 525);
        CHECK(p.send(id, 0x806, 0x4, 0) == 297 && p.send(0xffffffff, 0x804, 0, 0) == 0);
        CHECK(p.send(id, 0x814, 0x100, parms) == 257);
        CHECK(p.say("open sequencer!song.mid alias tune") == "1");
        CHECK(p.say("status tune time format") == "song pointer" && p.say("status tune division type") == "PPQN");
        CHECK(p.error("set tune time format smpte 25") == 0 && p.say("status tune length") == "00:00:02:00");
        CHECK(p.error("play tune from 0:0:1:0") == 0 && p.say("status tune position") == "00:00:01:00");
    });
}

void testMovie(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.run([&p] {
        CHECK(p.say("open movie.avi alias film") == "1");
        const uint32_t own = uint32_t(std::stoul(p.say("status film window handle")));
        CHECK(own && own != p.window && !p.process.window(own)->visible);
        CHECK(p.say("status film length") == "3" && p.say("where film source") == "0 0 8 4");
        CHECK(p.error("play film notify") == 0 && p.process.window(own)->visible);
        CHECK(p.drawnIn == own && p.colour == 0xff0000 && p.drawnWidth == 8);
        p.sleep(110); // the next frame comes by itself
        CHECK(p.colour == 0x00ff00 && p.say("status film position") == "1");
        p.sleep(200);
        CHECK(p.colour == 0x0000ff && p.notified(1) == 1 && p.say("status film mode") == "stopped");

        // In the program's window, larger, over and over.
        CHECK(p.error("window film handle " + std::to_string(p.window)) == 0 && !p.process.window(own)->visible);
        CHECK(p.error("put film destination at 60 30 80 40") == 0);
        CHECK(p.say("where film destination") == "60 30 80 40");
        CHECK(p.error("play film from 0 repeat") == 0 && p.drawnIn == p.window && p.drawnWidth == 200);
        p.sleep(410);
        CHECK(p.colour == 0x00ff00 && p.say("status film mode") == "playing");
        CHECK(p.error("step film by 1") == 0 && p.colour == 0x0000ff && p.say("status film mode") == "stopped");
        CHECK(p.error("seek film to start") == 0 && p.colour == 0xff0000);
        CHECK(p.error("setaudio film volume to 500") == 0 && p.say("status film volume") == "500");
        CHECK(p.error("close all") == 0 && !p.process.window(own) && p.process.window(p.window));
    });
}

void testCd(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.run([&p] {
        CHECK(p.say("open cdaudio") == "1" && p.say("status cdaudio time format") == "msf");
        CHECK(p.say("status cdaudio number of tracks") == "2" && p.say("status cdaudio media present") == "true");
        CHECK(p.say("status cdaudio length track 2") == "00:00:37");
        CHECK(p.say("status cdaudio type track 2") == "audio" && p.say("status cdaudio type track 1") == "other");
        CHECK(p.error("set cdaudio time format tmsf") == 0 && p.error("play cdaudio from 2 notify") == 0);
        CHECK(p.say("status cdaudio position") == "02:00:00:00");
        p.sleep(480);
        CHECK(p.say("status cdaudio mode") == "playing" && !p.notified(1));
        p.sleep(30);
        CHECK(p.notified(1) == 1 && p.say("status cdaudio mode") == "stopped");
        CHECK(p.error("set cdaudio door open") == 0 && p.error("close cdaudio") == 0);
    });
}

void testPlaySound(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.run([&p] {
        const auto play = [&p](uint32_t name, uint32_t flags) {
            return p.call("WINMM.dll", "PlaySoundA", {name, 0, flags});
        };
        // To its end, unless it's asynchronous.
        const uint32_t before = p.clock;
        CHECK(play(p.text("TONE.WAV"), 0x20000) == 1 && p.clock - before >= 500 && p.clock - before <= 503);
        CHECK(play(p.text("tone"), 0x20001) == 1);
        p.sleep(20);
        CHECK(p.heard > 950 && p.call("WINMM.dll", "sndPlaySoundA", {p.text("tone.wav"), 0x11}) == 0);
        // From memory, looped, until it's told to stop.
        const std::vector<uint8_t> wave = tone();
        const uint32_t at = p.memory(uint32_t(wave.size()));
        std::copy(wave.begin(), wave.end(), p.cpu.memory().data() + at);
        CHECK(p.call("WINMM.dll", "sndPlaySoundA", {at, 0xd}) == 1);
        p.sleep(1100);
        CHECK(p.heard > 950 && p.heard < 1050 && play(0, 0) == 1);
        p.sleep(2);
        CHECK(p.heard == 0 && play(p.text("SystemAsterisk"), 0x10001) == 0 && play(p.text("none.wav"), 1) == 0);
    });
}

const test::Suite kSuite("common.unit.mci",
                         {{"wave", [](const std::filesystem::path &tmp) { testWave(tmp / "mci_wave"); }},
                          {"sequencer", [](const std::filesystem::path &tmp) { testSequencer(tmp / "mci_song"); }},
                          {"movie", [](const std::filesystem::path &tmp) { testMovie(tmp / "mci_movie"); }},
                          {"cd", [](const std::filesystem::path &tmp) { testCd(tmp / "mci_cd"); }},
                          {"play sound", [](const std::filesystem::path &tmp) { testPlaySound(tmp / "mci_play"); }}});

} // namespace
