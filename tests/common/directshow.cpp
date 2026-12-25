// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectShow's filter graph, called as a program calls it: a film and a
// sound played, moved in and waited for, the film's window and picture, and
// the files as filters.
//
//   reluva-tests common.unit.directshow

#include "audio/mixer.h"
#include "audio/mp3.h"
#include "audio/wav.h"
#include "common/stream.h"
#include "common/text.h"
#include "emulation/x86/com_values.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/common/mp3_wave.h"
#include "tests/common/three_colour_movie.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr int kRate = 44000; // 44 frames a millisecond
constexpr uint32_t kRed = 0xff0000;
constexpr uint32_t kGreen = 0x00ff00;
constexpr uint32_t kBlue = 0x0000ff;
constexpr uint32_t kNotice = 0x8001;
constexpr uint32_t kAborted = 0x80004004; // E_ABORT
constexpr uint32_t kWrongState = 0x80040227;
constexpr uint32_t kForever = 0xffffffff;
const char *const kFrames = "{7b785570-8c82-11cf-bc0c-00aa00ac74f6}";
const char *const kSamples = "{7b785572-8c82-11cf-bc0c-00aa00ac74f6}";

// Half a second, louder for its second half.
std::vector<uint8_t> tone() {
    audio::Sound s;
    s.rate = 8000;
    s.channels = 1;
    for (int i = 0; i < 4000; ++i)
        s.samples.push_back(int16_t(i < 2000 ? 1000 : 3000));
    return audio::encodePcmWav(s);
}

std::string numbered(const char *digits) {
    return "{56a868" + std::string(digits) + "-0ad4-11ce-b03a-0020af0ba770}";
}

// A program on a clock of its own: a millisecond passes, and is heard, each
// time all its threads wait.
struct Program : test::ComProgram {
    std::filesystem::path folder;
    audio::Mixer mixer{kRate};
    x86::MediaLibraries media;
    uint32_t clock = 1000;
    int left = 0; // the last millisecond's loudest, on each side
    int right = 0;
    uint32_t drawnIn = 0;
    std::vector<uint32_t> pixels;
    int width = 0;
    int height = 0;
    uint32_t out = memory(16);
    uint32_t host = 0; // the program's own window
    uint32_t graph = 0;
    uint32_t control = 0;
    uint32_t events = 0;
    uint32_t position = 0;
    uint32_t seeking = 0;
    uint32_t window = 0;
    uint32_t video = 0;
    uint32_t sound = 0;

    // With MP3's decoder, or without.
    explicit Program(std::filesystem::path files, bool mp3 = false)
        : folder(std::move(files)), media((process.useHostThreads(), process), [this, mp3] {
              x86::MediaLibraries::Machine machine;
              machine.directShowMixer = &mixer;
              machine.mp3Codec = mp3;
              return machine;
          }()) {
        std::filesystem::create_directories(folder);
        CHECK(writeFile(folder / "TONE.WAV", tone()) && writeFile(folder / "FILM.AVI", test::threeColourMovie()));
        CHECK(writeFile(folder / "MP3.WAV", test::mp3ToneWave()));
        CHECK(writeFile(folder / "MP3.AVI", test::threeColourMovie(test::mp3ToneFormat(), test::mp3Tone())));
        CHECK(writeFile(folder / "NOTES.TXT", std::vector<uint8_t>(64, 'n')));
        process.mapPath = [this](const std::string &path, bool) -> std::optional<std::filesystem::path> {
            const std::filesystem::path file = folder / text::toUpper(path.substr(path.rfind('\\') + 1));
            return std::filesystem::exists(file) ? std::optional(file) : std::nullopt;
        };
        process.milliseconds = [this] { return clock; };
        process.idleTick = [this] {
            ++clock;
            int16_t frames[88];
            mixer.mix(frames, 44);
            left = right = 0;
            for (int i = 0; i < 88; i += 2) {
                left = std::max(left, std::abs(int(frames[i])));
                right = std::max(right, std::abs(int(frames[i + 1])));
            }
        };
        process.windowDrawn = [this](uint32_t in, const uint32_t *drawn, int w, int h) {
            drawnIn = in;
            pixels.assign(drawn, drawn + size_t(w) * size_t(h));
            width = w;
            height = h;
        };
    }
    void sleep(uint32_t ms) {
        process.wait([] { return false; }, ms);
    }
    uint32_t function(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = kForever;
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    void run(std::function<void()> body) {
        process.provideStdcall("TEST.dll", "Main", 0, [this, body = std::move(body)](x86::Cpu &) {
            CHECK(process.registerWindowClass("Host", process.provided("USER32.dll", "DefWindowProcA")));
            const uint32_t name = memory(8);
            cpu.writeString(name, "Host", 8);
            host = function("USER32.dll", "CreateWindowExA", {0, name, 0, 0x10000000, 0, 0, 200, 100, 0, 0, 0, 0});
            CHECK(host != 0);
            CHECK(function("ole32.dll", "CoCreateInstance",
                           {guid("{e436ebb3-524f-11ce-9f53-0020af0ba770}"), 0, 1, guid(numbered("a9")), out}) == 0);
            graph = cpu.read32(out);
            control = ask(numbered("b1"));
            events = ask(numbered("c0"));
            position = ask(numbered("b2"));
            seeking = ask("{36b73880-c2c8-11cf-8b46-00805f6cef60}");
            window = ask(numbered("b4"));
            video = ask(numbered("b5"));
            sound = ask(numbered("b3"));
            body();
            return 0u;
        });
        x86::Win32Process::Module exe;
        exe.entry = process.provided("TEST.dll", "Main");
        uint32_t code = 0;
        CHECK(!process.run(exe, code));
    }
    uint32_t ask(const std::string &iid) {
        CHECK(call(graph, "QueryInterface", {guid(iid), out}) == 0);
        return cpu.read32(out);
    }
    uint32_t wide(const std::string &text) {
        const auto room = uint32_t(text.size() + 1);
        const uint32_t at = memory(2 * room);
        x86::writeWide(cpu, at, text, room);
        return at;
    }
    uint32_t play(const std::string &file) { return call(graph, "RenderFile", {wide(file), 0}); }
    // What a method with one place to write to writes there, as a number, a long one or a double.
    uint32_t get(uint32_t object, const std::string &name) {
        CHECK(call(object, name, {out}) == 0);
        return cpu.read32(out);
    }
    int64_t get64(uint32_t object, const std::string &name) {
        CHECK(call(object, name, {out}) == 0);
        return x86::get64(cpu, out);
    }
    double getDouble(uint32_t object, const std::string &name) {
        CHECK(call(object, name, {out}) == 0);
        return x86::getDouble(cpu, out);
    }
    uint32_t setDouble(uint32_t object, const std::string &name, double value) {
        x86::putDouble(cpu, out, value);
        return call(object, name, {cpu.read32(out), cpu.read32(out + 4)});
    }
    uint32_t state() {
        CHECK(call(control, "GetState", {0, out}) == 0);
        return cpu.read32(out);
    }
    // The next event's code; 0 if none comes in that time.
    uint32_t event(uint32_t ms) {
        const uint32_t result = call(events, "GetEvent", {out, out + 4, out + 8, ms});
        CHECK(result == 0 || result == kAborted);
        return result ? 0 : cpu.read32(out);
    }
    uint32_t pixel(int x, int y) const {
        const size_t at = size_t(y) * size_t(width) + size_t(x);
        return x < width && at < pixels.size() ? pixels[at] : 0x12345678;
    }
};

void testFilm(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.run([&p] {
        CHECK(p.call(p.window, "put_Visible", {1}) == x86::kENoInterface); // nothing to show yet
        CHECK(p.play("none.avi") == 0x80040216 && p.play("notes.txt") == 0x80040240);
        CHECK(p.play("film.avi") == 0 && p.state() == 0 && p.drawnIn == 0);
        CHECK(p.get(p.video, "get_VideoWidth") == 8 && p.get(p.video, "get_VideoHeight") == 4);
        CHECK(std::abs(p.getDouble(p.video, "get_AvgTimePerFrame") - 0.1) < 1e-9);
        CHECK(std::abs(p.getDouble(p.position, "get_Duration") - 0.3) < 1e-9);
        CHECK(p.call(p.events, "WaitForCompletion", {10, p.out}) == kWrongState);

        // Its window is shown once it runs, and a frame drawn as each comes.
        CHECK(p.get(p.window, "get_Visible") == 0 && p.call(p.control, "Run", {}) == 0);
        CHECK(p.get(p.window, "get_Visible") == 0xffffffff && p.state() == 2);
        CHECK(p.drawnIn != 0 && p.drawnIn != p.host && p.width == 8 && p.pixel(4, 2) == kRed);
        p.sleep(110);
        CHECK(p.pixel(4, 2) == kGreen && p.get64(p.seeking, "GetCurrentPosition") == 1100000);
        CHECK(p.call(p.events, "WaitForCompletion", {20, p.out}) == kAborted);
        CHECK(p.call(p.events, "WaitForCompletion", {kForever, p.out}) == 0 && p.cpu.read32(p.out) == 1);
        CHECK(p.clock >= 1300 && p.clock <= 1303 && p.pixel(4, 2) == kBlue && p.state() == 2);
        CHECK(p.event(0) == 0);

        // Stopped, it stays where it is; from its start, it plays again.
        CHECK(p.call(p.control, "Stop", {}) == 0);
        CHECK(std::abs(p.getDouble(p.position, "get_CurrentPosition") - 0.3) < 1e-9);
        CHECK(p.setDouble(p.position, "put_CurrentPosition", 0) == 0);
        CHECK(p.call(p.control, "Pause", {}) == 0 && p.pixel(4, 2) == kRed && p.state() == 1);
        p.sleep(200);
        CHECK(p.pixel(4, 2) == kRed && p.call(p.control, "Run", {}) == 0);

        // Told by a message, and by an event that's set until it's taken.
        CHECK(p.call(p.events, "SetNotifyWindow", {p.host, kNotice, 77}) == 0);
        const uint32_t handle = p.get(p.events, "GetEventHandle");
        CHECK(p.function("KERNEL32.dll", "WaitForSingleObject", {handle, 250}) == 0x102);
        CHECK(p.function("KERNEL32.dll", "WaitForSingleObject", {handle, 100}) == 0);
        const uint32_t message = p.memory(28);
        CHECK(p.function("USER32.dll", "PeekMessageA", {message, p.host, kNotice, kNotice, 1}) == 1);
        CHECK(p.cpu.read32(message + 12) == 77);
        CHECK(p.event(0) == 1 && p.event(5) == 0);
        CHECK(p.function("KERNEL32.dll", "WaitForSingleObject", {handle, 0}) == 0x102);
    });
}

void testWindow(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.run([&p] {
        CHECK(p.play("film.avi") == 0);
        CHECK(p.call(p.window, "put_Owner", {p.host}) == 0);
        CHECK(p.call(p.window, "put_WindowStyle", {0x44000000}) == 0); // WS_CHILD and WS_CLIPSIBLINGS
        CHECK(p.call(p.window, "put_WindowStyle", {0x40100000}) == x86::kEInvalidArg);
        CHECK(p.call(p.window, "SetWindowPosition", {10, 20, 80, 40}) == 0);
        CHECK(p.call(p.window, "put_MessageDrain", {p.host}) == 0);
        CHECK(p.call(p.control, "Run", {}) == 0 && p.width == 80 && p.height == 40 && p.pixel(79, 39) == kRed);
        const x86::Win32Process::Window *own = p.process.window(p.drawnIn);
        CHECK(own && own->parent == p.host && own->x == 10 && own->y == 20 && own->style == 0x44000000);

        // A part of the window, with a border round it.
        CHECK(p.call(p.window, "put_BorderColor", {0x000000ff}) == 0); // red, as a COLORREF
        CHECK(p.call(p.video, "SetDestinationPosition", {20, 10, 40, 20}) == 0);
        p.sleep(110);
        CHECK(p.pixel(5, 5) == kRed && p.pixel(30, 15) == kGreen && p.pixel(60, 15) == kRed);
        CHECK(p.call(p.video, "IsUsingDefaultDestination", {}) == 1 && p.get(p.video, "get_DestinationWidth") == 40);
        CHECK(p.call(p.video, "SetDefaultDestinationPosition", {}) == 0 && p.pixel(5, 5) == kGreen);
        CHECK(p.call(p.video, "SetSourcePosition", {2, 2, 9, 1}) == x86::kEInvalidArg);

        // What's done to it goes to the program's window.
        const uint32_t message = p.memory(28);
        p.function("USER32.dll", "SendMessageA", {p.drawnIn, 0x201, 1, 0x00050006}); // WM_LBUTTONDOWN
        CHECK(p.function("USER32.dll", "PeekMessageA", {message, p.host, 0x201, 0x201, 1}) == 1);
        CHECK(p.cpu.read32(message + 12) == 0x00050006);

        // The picture as a bitmap, when it's paused.
        const uint32_t size = p.memory(4);
        CHECK(p.call(p.video, "GetCurrentImage", {size, 0}) == 0 && p.cpu.read32(size) == 40 + 24 * 4);
        const uint32_t image = p.memory(p.cpu.read32(size));
        CHECK(p.call(p.video, "GetCurrentImage", {size, image}) == 0x80040225);
        CHECK(p.call(p.control, "Pause", {}) == 0 && p.call(p.video, "GetCurrentImage", {size, image}) == 0);
        CHECK(p.cpu.read32(image + 4) == 8 && p.cpu.read32(image + 8) == 4 && p.cpu.read16(image + 14) == 24);
        CHECK(p.cpu.read32(image + 40) == 0x0000ff00);

        // The whole screen, and back.
        CHECK(p.call(p.window, "put_FullScreenMode", {kForever}) == 0 && p.width == p.process.screenWidth);
        CHECK(p.call(p.window, "put_FullScreenMode", {0}) == 0 && p.width == 80);
        CHECK(p.call(p.window, "put_FullScreenMode", {0}) == 1);

        // Closed by the user, it stays so, and the program is told.
        const uint32_t shown = p.drawnIn;
        CHECK(p.call(p.control, "Run", {}) == 0);
        p.function("USER32.dll", "SendMessageA", {shown, 0x10, 0, 0});
        CHECK(p.get(p.window, "get_Visible") == 0 && p.event(0) == 2);

        // With the graph's last reference, its window goes.
        for (const uint32_t each : {p.control, p.events, p.position, p.seeking, p.window, p.video, p.sound})
            p.call(each, "Release", {});
        CHECK(p.process.window(shown) && p.call(p.graph, "Release", {}) == 0 && !p.process.window(shown));
    });
}

void testSound(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.run([&p] {
        CHECK(p.call(p.sound, "put_Volume", {0}) == x86::kENotImpl); // nothing to hear yet
        CHECK(p.call(p.control, "RenderFile", {p.wide("tone.wav")}) == 0);
        CHECK(p.call(p.window, "get_Visible", {p.out}) == x86::kENoInterface);
        CHECK(p.call(p.control, "Run", {}) == 0);
        p.sleep(50);
        CHECK(p.left > 950 && p.left < 1050 && p.right == p.left);
        CHECK(p.call(p.sound, "put_Volume", {uint32_t(-600)}) == 0); // -6 dB
        CHECK(p.call(p.sound, "put_Volume", {1}) == x86::kEInvalidArg);
        CHECK(p.call(p.sound, "put_Balance", {10000}) == 0 && p.get(p.sound, "get_Balance") == 10000);
        p.sleep(50);
        CHECK(p.right > 470 && p.right < 530 && p.left < 20);
        CHECK(p.call(p.sound, "put_Volume", {0}) == 0 && p.call(p.sound, "put_Balance", {0}) == 0);

        // Moved in as it plays, to a stop of the program's, in samples.
        CHECK(p.call(p.seeking, "SetTimeFormat", {p.guid(kSamples)}) == kWrongState);
        const uint32_t from = p.memory(8);
        const uint32_t to = p.memory(8);
        x86::put64(p.cpu, from, 3000000); // 0.3 s
        x86::put64(p.cpu, to, 1000000);   // 0.1 s after it
        CHECK(p.call(p.seeking, "SetPositions", {from, 1, to, 3}) == 0);
        p.sleep(50);
        CHECK(p.left > 2850 && p.left < 3150 && p.get64(p.seeking, "GetCurrentPosition") == 3500000);
        p.sleep(60);
        CHECK(p.left == 0 && p.event(0) == 1 && p.get64(p.seeking, "GetCurrentPosition") == 4000000);
        CHECK(p.call(p.seeking, "SetPositions", {0, 0, 0, 0}) == 1);
        p.call(p.control, "Stop", {});
        CHECK(p.call(p.seeking, "SetTimeFormat", {p.guid(kFrames)}) == x86::kEInvalidArg);
        CHECK(p.call(p.seeking, "SetTimeFormat", {p.guid(kSamples)}) == 0);
        CHECK(p.get64(p.seeking, "GetDuration") == 4000 && p.get64(p.seeking, "GetStopPosition") == 3200);
        CHECK(p.setDouble(p.position, "put_StopTime", 9) == 0 && p.get64(p.seeking, "GetStopPosition") == 4000);

        // Twice as fast, it takes half as long.
        CHECK(p.setDouble(p.seeking, "SetRate", -1) == x86::kEInvalidArg && p.setDouble(p.seeking, "SetRate", 2) == 0);
        CHECK(p.setDouble(p.position, "put_CurrentPosition", 0) == 0 && p.call(p.control, "Run", {}) == 0);
        const uint32_t before = p.clock;
        p.sleep(200);
        CHECK(p.left > 2850 && p.call(p.events, "WaitForCompletion", {kForever, p.out}) == 0);
        CHECK(p.clock - before >= 250 && p.clock - before <= 252);

        // With notices off, the event alone says it's done.
        CHECK(p.call(p.events, "SetNotifyFlags", {1}) == 0 && p.call(p.control, "Stop", {}) == 0);
        const uint32_t handle = p.get(p.events, "GetEventHandle");
        CHECK(p.setDouble(p.position, "put_CurrentPosition", 0.4) == 0 && p.call(p.control, "Run", {}) == 0);
        CHECK(p.function("KERNEL32.dll", "WaitForSingleObject", {handle, 100}) == 0 && p.event(0) == 0);
    });
}

void testFilters(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.run([&p] {
        // A file added and rendered by its pin, as a program that builds its own graph does.
        CHECK(p.call(p.graph, "AddSourceFilter", {p.wide("C:\\tone.wav"), p.wide("Music"), p.out}) == 0);
        const uint32_t filter = p.cpu.read32(p.out);
        CHECK(p.getDouble(p.position, "get_Duration") == 0);
        CHECK(p.call(filter, "FindPin", {p.wide("Input"), p.out}) == 0x80040216);
        CHECK(p.call(filter, "FindPin", {p.wide("Output"), p.out}) == 0);
        const uint32_t pin = p.cpu.read32(p.out);
        CHECK(p.call(filter, "EnumPins", {p.out}) == 0);
        const uint32_t pins = p.cpu.read32(p.out);
        CHECK(p.call(pins, "Next", {2, p.out, p.out + 8}) == 1 && p.cpu.read32(p.out + 8) == 1);
        CHECK(p.cpu.read32(p.out) == pin && p.get(pin, "QueryDirection") == 1);
        CHECK(p.call(p.graph, "Render", {pin}) == 0 && p.getDouble(p.position, "get_Duration") == 0.5);
        const uint32_t info = p.memory(260);
        CHECK(p.call(filter, "QueryFilterInfo", {info}) == 0 && x86::readWide(p.cpu, info, 128) == "Music");
        CHECK(p.interfaceOf(p.cpu.read32(info + 256)) == "IFilterGraph");
        CHECK(p.call(p.graph, "FindFilterByName", {p.wide("Music"), p.out}) == 0 && p.cpu.read32(p.out) == filter);

        // Taken out as programs do to play another.
        CHECK(p.call(p.control, "Run", {}) == 0);
        CHECK(p.call(p.graph, "EnumFilters", {p.out}) == 0);
        const uint32_t filters = p.cpu.read32(p.out);
        CHECK(p.call(filters, "Next", {1, p.out, 0}) == 0 && p.cpu.read32(p.out) == filter);
        CHECK(p.call(p.graph, "RemoveFilter", {filter}) == 0 && p.state() == 0);
        CHECK(p.call(filters, "Next", {1, p.out, 0}) == 1);
        CHECK(p.play("film.avi") == 0 && std::abs(p.getDouble(p.position, "get_Duration") - 0.3) < 1e-9);
        const uint32_t text = p.memory(160);
        CHECK(p.function("quartz.dll", "AMGetErrorTextA", {0x80040216, text, 160}) == p.cpu.string(text).size());
        CHECK(!p.cpu.string(text).empty());
    });
}

// A WAVE file of MP3 and a film's sound in it, heard with the decoder; with
// none, the file isn't taken and the film is silent. The tone's first 70 ms
// or so are the encoder's silence.
void testMp3(const std::filesystem::path &tmp, bool on) {
    Program p(tmp, on);
    p.run([&p, on] {
        audio::Sound whole;
        CHECK(!audio::decodeMp3(test::mp3Tone(), whole));
        CHECK((p.play("mp3.wav") == 0) == on);
        if (on) {
            CHECK(std::abs(p.getDouble(p.position, "get_Duration") - double(whole.frames()) / 22050) < 1e-6);
            CHECK(p.call(p.control, "Run", {}) == 0);
            p.sleep(120);
            CHECK(p.left > 2000);
            p.call(p.control, "Stop", {});
            CHECK(p.call(p.graph, "EnumFilters", {p.out}) == 0);
            const uint32_t filters = p.cpu.read32(p.out);
            CHECK(p.call(filters, "Next", {1, p.out, 0}) == 0);
            CHECK(p.call(p.graph, "RemoveFilter", {p.cpu.read32(p.out)}) == 0);
        }
        CHECK(p.play("mp3.avi") == 0 && p.call(p.control, "Run", {}) == 0);
        p.sleep(120);
        CHECK(on ? p.left > 2000 : p.left == 0);
    });
}

const test::Suite kSuite("common.unit.directshow",
                         {{"film", testFilm},
                          {"window", testWindow},
                          {"sound", testSound},
                          {"filters", testFilters},
                          {"no mp3", [](const std::filesystem::path &tmp) { testMp3(tmp, false); }},
                          {"mp3", [](const std::filesystem::path &tmp) { testMp3(tmp, true); }}});

} // namespace
