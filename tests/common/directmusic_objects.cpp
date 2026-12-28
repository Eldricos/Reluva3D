// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectMusic's COM objects, called as a program calls them: files loaded
// and played, the performance's times, messages and notifications, and a
// port's buffers.
//
//   reluva-tests common.unit.directmusic_objects

#include "audio/mixer.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/common/directmusic_files.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr int kRate = 44000; // 44 frames a millisecond
constexpr uint32_t kStart = 1000;

// "{d2ac28xx-...}", as most of DirectMusic's identifiers are.
std::string numbered(const char *digits) {
    return "{d2ac28" + std::string(digits) + "-b39b-11d1-8704-00600893b1bd}";
}
const std::string kSegmentClass = numbered("82");
const std::string kSegmentInterface = "{f96029a2-4282-11d2-8717-00600893b1bd}";
const std::string kCollectionClass = "{480ff4b0-28b2-11d1-bef7-00c04fbf8fef}";
const std::string kSegmentNotice = numbered("99");
constexpr uint32_t kFromName = 0x12; // DMUS_OBJ_CLASS and _FILENAME

// A program on a clock of its own: a millisecond passes, and is heard, each
// time all its threads wait.
struct Program : test::ComProgram {
    std::filesystem::path folder;
    audio::Mixer mixer{kRate};
    x86::MediaLibraries media{(process.useHostThreads(), process), [this] {
                                  x86::MediaLibraries::Machine machine;
                                  machine.directMusicMixer = &mixer;
                                  return machine;
                              }()};
    uint32_t clock = kStart;
    std::vector<int> loudness; // of each millisecond
    uint32_t out = memory(16);

    explicit Program(std::filesystem::path files) : folder(std::move(files)) {
        std::filesystem::create_directories(folder);
        const test::Music music;
        write("test.sgt", music.segment);
        write("test.sty", music.style);
        write("test.dls", music.dls);
        process.milliseconds = [this] { return clock; };
        process.idleTick = [this] {
            ++clock;
            int16_t heard[88];
            mixer.mix(heard, 44);
            int most = 0;
            for (const int16_t each : heard)
                most = std::max(most, std::abs(int(each)));
            loudness.push_back(most);
        };
        process.mapPath = [this](const std::string &path, bool) -> std::optional<std::filesystem::path> {
            const std::string root = "C:\\MUSIC";
            if (path.rfind(root, 0) != 0)
                return std::nullopt;
            return path.size() > root.size() ? folder / path.substr(root.size() + 1) : folder;
        };
    }
    void write(const std::string &name, const std::vector<uint8_t> &bytes) const {
        std::ofstream(folder / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), long(bytes.size()));
    }
    void sleep(uint32_t ms) {
        process.wait([] { return false; }, ms);
    }
    void run(std::function<void()> body) {
        process.provideStdcall("TEST.dll", "Main", 0, [body = std::move(body)](x86::Cpu &) {
            body();
            return 0u;
        });
        x86::Win32Process::Module exe;
        exe.entry = process.provided("TEST.dll", "Main");
        uint32_t code = 0;
        CHECK(!process.run(exe, code));
    }
    uint32_t function(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0xffffffff;
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    uint32_t create(const std::string &clsid, const std::string &iid) {
        cpu.write32(out, 0);
        CHECK(function("ole32.dll", "CoCreateInstance", {guid(clsid), 0, 1, guid(iid), out}) == 0);
        return cpu.read32(out);
    }
    uint32_t wide(const std::string &text) {
        const uint32_t to = memory(uint32_t(2 * text.size() + 2));
        for (size_t i = 0; i < text.size(); ++i)
            cpu.write16(to + uint32_t(2 * i), uint8_t(text[i]));
        return to;
    }
    // A DMUS_OBJECTDESC of a class, with a file's name.
    uint32_t description(const std::string &clsid, const std::string &file) {
        const uint32_t d = memory(848);
        cpu.write32(d, 848);
        cpu.write32(d + 4, kFromName);
        x86::ComHost::writeGuid(cpu, d + 24, clsid);
        for (size_t i = 0; i < file.size(); ++i)
            cpu.write16(d + 312 + uint32_t(2 * i), uint8_t(file[i]));
        return d;
    }
    uint32_t loader() {
        const uint32_t made = create(numbered("92"), "{2ffaaca2-5dca-11d2-afa6-00aa0024d8b6}");
        CHECK(call(made, "SetSearchDirectory", {guid(numbered("93")), wide("C:\\MUSIC"), 0}) == 0);
        return made;
    }
    uint32_t load(uint32_t from, uint32_t d, const std::string &iid) {
        cpu.write32(out, 0);
        const uint32_t result = call(from, "GetObject", {d, guid(iid), out});
        CHECK(result == 0);
        return cpu.read32(out);
    }
    // A performance with the default port.
    uint32_t performance() {
        const uint32_t made = create(numbered("81"), "{07d43d03-6523-11d2-871d-00600893b1bd}");
        CHECK(call(made, "GetTime", {0, out}) == 0x88781170); // it has no clock yet
        CHECK(call(made, "Init", {0, 0, 0}) == 0 && call(made, "Init", {0, 0, 0}) == 0x88781151);
        CHECK(call(made, "AddPort", {0}) == 0);
        return made;
    }
    // The loudest of the milliseconds from one time to another.
    int loudest(uint32_t from, uint32_t to) const {
        return *std::max_element(loudness.begin() + (from - kStart), loudness.begin() + (to - kStart));
    }
    // When sound first comes after a time.
    uint32_t heardFrom(uint32_t from) const {
        const auto it = std::find_if(loudness.begin() + (from - kStart), loudness.end(), [](int l) { return l > 300; });
        return kStart + uint32_t(it - loudness.begin());
    }
};

// A segment, its style and its collection, by their files; played, watched
// and stopped.
void testSegment(const std::filesystem::path &work) {
    Program p(work / "segment");
    p.run([&p] {
        const uint32_t loader = p.loader();
        const uint32_t segment = p.load(loader, p.description(kSegmentClass, "test.sgt"), kSegmentInterface);
        if (!segment)
            return;
        CHECK(p.call(segment, "GetLength", {p.out}) == 0 && p.cpu.read32(p.out) == 4 * 3072);
        // Cached: the same one again.
        CHECK(p.load(loader, p.description(kSegmentClass, "test.sgt"), kSegmentInterface) == segment);
        const uint32_t missing = p.description(kSegmentClass, "missing.sgt");
        CHECK(p.call(loader, "GetObject", {missing, p.guid(kSegmentInterface), p.out}) == 0x88781182);
        CHECK(p.call(segment, "SetRepeats", {1}) == 0);
        CHECK(p.call(segment, "SetLoopPoints", {0, 9 * 3072}) == 0x88781202);
        CHECK(p.call(segment, "SetLoopPoints", {0, 3072}) == 0);
        // Its tempo track's tempo, and when the next one comes.
        const uint32_t tempo = p.memory(16);
        CHECK(p.call(segment, "GetParam", {p.guid(numbered("a5")), 0xffffffff, 0, 768, p.out, tempo}) == 0);
        CHECK(int(p.cpu.read32(tempo)) == -768 && p.cpu.read32(tempo + 12) == 0x405e0000 &&
              !p.cpu.read32(p.out)); // 120
        // Its style, whose motif is a segment too.
        CHECK(p.call(segment, "GetParam", {p.guid(numbered("a1")), 0xffffffff, 0, 0, 0, p.out}) == 0);
        const uint32_t style = p.cpu.read32(p.out);
        const uint32_t name = p.memory(128);
        CHECK(p.call(style, "EnumMotif", {0, name}) == 0 && p.cpu.read16(name) == 'H');
        CHECK(p.call(style, "EnumMotif", {1, name}) == 1);
        CHECK(p.call(style, "GetMotif", {p.wide("None"), p.out}) == 1 && !p.cpu.read32(p.out));
        CHECK(p.call(style, "GetMotif", {p.wide("Hit"), p.out}) == 0);
        const uint32_t motif = p.cpu.read32(p.out);
        CHECK(p.call(motif, "GetRepeats", {p.out}) == 0 && p.cpu.read32(p.out) == 5);

        const uint32_t performance = p.performance();
        const uint32_t event = p.function("KERNEL32.dll", "CreateEventA", {0, 0, 0, 0});
        CHECK(p.call(performance, "SetNotificationHandle", {event, 0, 0}) == 0);
        CHECK(p.call(performance, "AddNotificationType", {p.guid(kSegmentNotice)}) == 0);
        CHECK(p.call(performance, "AddNotificationType", {p.guid(kSegmentNotice)}) == 1);
        CHECK(p.call(performance, "GetNotificationPMsg", {p.out}) == 1);
        p.sleep(100);
        const uint32_t from = p.clock;
        CHECK(p.call(performance, "PlaySegment", {segment, 0, 0, 0, p.out}) == 0);
        const uint32_t state = p.cpu.read32(p.out);
        CHECK(p.call(performance, "IsPlaying", {segment, 0}) == 1);
        // The program is woken as the music starts, after what may be
        // queued already: 20 ms at the port, and 50 of the performance's.
        CHECK(p.function("KERNEL32.dll", "WaitForSingleObject", {event, 5000}) == 0);
        CHECK(p.clock >= from + 69 && p.clock <= from + 73);
        CHECK(p.call(performance, "IsPlaying", {0, state}) == 0);
        CHECK(p.call(performance, "GetNotificationPMsg", {p.out}) == 0);
        const uint32_t message = p.cpu.read32(p.out);
        CHECK(x86::ComHost::guid(p.cpu, message + 56) == kSegmentNotice && p.cpu.read32(message + 72) == 0);
        CHECK(p.cpu.read32(message + 52) == state && p.cpu.read32(message + 40) == 3);
        CHECK(p.call(performance, "FreePMsg", {message}) == 0);
        CHECK(p.call(performance, "FreePMsg", {message}) == 0x88781205);
        // At 120 beats a minute, a note every half second.
        p.sleep(1700);
        const uint32_t first = p.heardFrom(from);
        CHECK(first >= from + 69 && first <= from + 75);
        for (uint32_t beat = 0; beat < 3; ++beat)
            CHECK(p.loudest(first + 500 * beat, first + 500 * beat + 50) > 300 &&
                  p.loudest(first + 500 * beat + 300, first + 500 * beat + 450) < 30);
        // Where it is: in the first measure, on its fourth beat.
        CHECK(p.call(state, "GetSeek", {p.out}) == 0 && p.cpu.read32(p.out) / 768 == 3);
        CHECK(p.call(performance, "GetTime", {0, p.out}) == 0);
        const uint32_t now = p.cpu.read32(p.out);
        CHECK(p.call(performance, "TimeToRhythm", {now, p.out, p.out + 8, p.out + 10, p.out + 11, p.out + 12}) == 0);
        CHECK(p.cpu.read16(p.out + 8) == 0 && p.cpu.read8(p.out + 10) == 3 && p.cpu.read8(p.out + 4) == 4);
        // Stopped at the measure's end.
        CHECK(p.call(performance, "Stop", {segment, 0, 0, 0x2000}) == 0);
        CHECK(p.call(performance, "IsPlaying", {segment, 0}) == 0);
        p.sleep(1000);
        CHECK(p.call(performance, "IsPlaying", {segment, 0}) == 1);
        CHECK(p.loudest(p.clock - 600, p.clock) < 30);
        CHECK(p.call(performance, "GetNotificationPMsg", {p.out}) == 0);
        CHECK(p.cpu.read32(p.cpu.read32(p.out) + 72) == 4); // aborted
        CHECK(p.call(performance, "CloseDown", {}) == 0);
    });
}

// A MIDI file from memory, played on General MIDI's instruments or on a
// collection's; changed as it plays, and its part taken out.
void testMidiFile(const std::filesystem::path &work) {
    Program p(work / "midi");
    p.run([&p] {
        // Two quarter notes and a rest, of program 5.
        const std::vector<uint8_t> file = {'M', 'T', 'h',  'd', 0,   0,   0,    6,    0, 0,  0,    1,
                                           0,   96,  'M',  'T', 'r', 'k', 0,    0,    0, 24, 0,    0xc0,
                                           5,   0,   0x90, 69,  127, 48,  0x80, 69,   0, 48, 0x90, 69,
                                           127, 48,  0x80, 69,  0,   96,  0xff, 0x2f, 0, 0};
        const uint32_t bytes = p.memory(uint32_t(file.size()));
        std::copy(file.begin(), file.end(), p.cpu.memory().data() + bytes);
        const uint32_t d = p.description(kSegmentClass, "");
        p.cpu.write32(d + 4, 0x402); // DMUS_OBJ_MEMORY
        p.cpu.write32(d + 832, uint32_t(file.size()));
        p.cpu.write32(d + 840, bytes);
        const uint32_t loader = p.loader();
        const uint32_t segment = p.load(loader, d, kSegmentInterface);
        if (!segment)
            return;
        const uint32_t performance = p.performance();
        CHECK(p.call(segment, "SetParam",
                     {p.guid("{06621075-e92e-11d1-a8c5-00c04fa3726e}"), 0xffffffff, 0, 0, performance}) == 0);
        uint32_t from = p.clock;
        CHECK(p.call(performance, "PlaySegment", {segment, 0, 0, 0, 0}) == 0);
        p.sleep(1500);
        CHECK(p.loudest(from + 72, from + 200) > 100 && p.loudest(from + 572, from + 700) > 100);

        // The collection's instrument 5 is in bank 1: General MIDI's 5 is
        // told to be it, by its patch.
        const uint32_t collection =
            p.load(loader, p.description(kCollectionClass, "test.dls"), "{d2ac287c-b39b-11d1-8704-00600893b1bd}");
        const uint32_t name = p.memory(64);
        CHECK(p.call(collection, "EnumInstrument", {0, p.out, name, 32}) == 0 && p.cpu.read32(p.out) == 0x105);
        CHECK(p.call(collection, "EnumInstrument", {1, p.out, name, 32}) == 1);
        CHECK(p.call(collection, "GetInstrument", {5, p.out}) == 0x88781114);
        CHECK(p.call(collection, "GetInstrument", {0x105, p.out}) == 0);
        const uint32_t instrument = p.cpu.read32(p.out);
        CHECK(p.call(instrument, "SetPatch", {5}) == 0);
        CHECK(p.call(performance, "DownloadInstrument",
                     {instrument, 0, p.out, 0, 0, p.out + 4, p.out + 8, p.out + 12}) == 0);
        CHECK(p.cpu.read32(p.out + 8) == 1 && p.cpu.read32(p.out + 12) == 0);
        const uint32_t port = p.cpu.read32(p.out + 4);
        const uint32_t downloaded = p.cpu.read32(p.out);
        // Twice as fast, by the master tempo.
        const uint32_t factor = p.memory(4);
        p.cpu.write32(factor, 0x40000000);
        CHECK(p.call(performance, "SetGlobalParam", {p.guid(numbered("b0")), factor, 4}) == 0);
        CHECK(p.call(performance, "GetGlobalParam", {p.guid(numbered("b0")), p.out, 4}) == 0);
        CHECK(p.cpu.read32(p.out) == 0x40000000);
        from = p.clock;
        CHECK(p.call(performance, "PlaySegment", {segment, 0, 0, 0, 0}) == 0);
        p.sleep(1000);
        const uint32_t first = p.heardFrom(from + 60);
        CHECK(first <= from + 75 && p.loudest(first + 160, first + 240) < 30);
        CHECK(p.heardFrom(first + 200) >= first + 248 && p.heardFrom(first + 200) <= first + 253);
        CHECK(p.call(port, "UnloadInstrument", {downloaded}) == 0);
        CHECK(p.call(port, "UnloadInstrument", {downloaded}) == 0x88781120);

        // From its second beat on: half a second less of it.
        CHECK(p.call(segment, "Clone", {768, 0, p.out}) == 0);
        const uint32_t part = p.cpu.read32(p.out);
        CHECK(p.call(part, "GetLength", {p.out}) == 0);
        const uint32_t length = p.cpu.read32(p.out);
        CHECK(p.call(segment, "GetLength", {p.out}) == 0 && p.cpu.read32(p.out) == length + 768);
        CHECK(p.call(part, "GetTrack", {p.guid(numbered("86")), 1, 0, p.out}) == 0); // its sequence
        const uint32_t track = p.cpu.read32(p.out);
        CHECK(p.call(part, "RemoveTrack", {track}) == 0 && p.call(part, "RemoveTrack", {track}) == 1);
        CHECK(p.call(part, "GetTrack", {p.guid(numbered("86")), 1, 0, p.out}) == 0x88781161);
        CHECK(p.call(part, "InsertTrack", {track, 2}) == 0 && p.call(part, "GetTrackGroup", {track, p.out}) == 0);
        CHECK(p.cpu.read32(p.out) == 2);
        CHECK(p.call(performance, "CloseDown", {}) == 0);
    });
}

// A program's own notes, by a performance's messages and by a buffer.
void testMessages(const std::filesystem::path &work) {
    Program p(work / "messages");
    p.run([&p] {
        const uint32_t performance = p.performance();
        const auto note = [&](uint32_t channel, uint32_t flags, uint32_t time) {
            CHECK(p.call(performance, "AllocPMsg", {80, p.out}) == 0);
            const uint32_t m = p.cpu.read32(p.out);
            p.cpu.write32(m + (flags & 1 ? 8 : 16), time);
            p.cpu.write32(m + 20, flags);
            p.cpu.write32(m + 24, channel);
            p.cpu.write32(m + 40, 1);   // a note,
            p.cpu.write32(m + 56, 192); // an eighth of a second long
            p.cpu.write8(m + 68, 127);
            p.cpu.write8(m + 69, 1);
            p.cpu.write8(m + 75, 60);
            return m;
        };
        CHECK(p.call(performance, "AllocPMsg", {8, p.out}) == 0x80070057);
        p.sleep(50);
        const uint32_t from = p.clock;
        const uint32_t sent = note(0, 1, (from + 400) * 10000); // by the clock
        CHECK(p.call(performance, "SendPMsg", {sent}) == 0);
        CHECK(p.call(performance, "SendPMsg", {sent}) == 0x88781204);
        CHECK(p.call(performance, "ReferenceToMusicTime", {(from + 800) * 10000, 0, p.out}) == 0);
        const uint32_t second = p.cpu.read32(p.out);
        CHECK(p.call(performance, "SendPMsg", {note(16, 2, second)}) == 0); // a channel there's no port for
        CHECK(p.call(performance, "SendPMsg", {note(15, 2, second)}) == 0);
        CHECK(p.call(performance, "MusicToReferenceTime", {second, p.out}) == 0);
        CHECK(std::abs(int(p.cpu.read32(p.out) - (from + 800) * 10000)) < 20000);
        p.sleep(1200);
        CHECK(std::abs(int(p.heardFrom(from) - (from + 400))) <= 5);
        CHECK(std::abs(int(p.heardFrom(from + 750) - (from + 800))) <= 5);

        // A port's own, with a buffer: a note after 100 ms, and gone 200 ms later.
        const uint32_t music =
            p.create("{636b9f10-0c7d-11d1-95b2-0020afdc7421}", "{6536115a-7b2d-11d2-ba18-0000f875ac12}");
        const uint32_t caps = p.memory(308);
        p.cpu.write32(caps, 308);
        CHECK(p.call(music, "EnumPort", {0, caps}) == 0 && p.call(music, "EnumPort", {1, caps}) == 1);
        const uint32_t parameters = p.memory(32);
        p.cpu.write32(parameters, 32);
        p.cpu.write32(parameters + 4, 2); // channel groups
        p.cpu.write32(parameters + 12, 99);
        CHECK(p.call(music, "CreatePort", {caps + 8, parameters, p.out, 0}) == 1);
        CHECK(p.cpu.read32(parameters + 12) == 16);
        const uint32_t port = p.cpu.read32(p.out);
        CHECK(p.call(port, "Activate", {1}) == 0);
        const uint32_t desc = p.memory(28);
        p.cpu.write32(desc + 24, 64);
        CHECK(p.call(music, "CreateMusicBuffer", {desc, p.out, 0}) == 0);
        const uint32_t buffer = p.cpu.read32(p.out);
        CHECK(p.call(buffer, "GetStartTime", {p.out}) == 0x88781135);
        const uint32_t now = p.clock;
        CHECK(p.call(buffer, "PackStructured", {(now + 100) * 10000, 0, 2, 0x7f3c90}) == 0);
        CHECK(p.call(buffer, "PackStructured", {(now + 300) * 10000, 0, 2, 0x3c80}) == 0);
        CHECK(p.call(buffer, "PackStructured", {0, 0, 2, 0x3c}) == 0x8878113f);
        CHECK(p.call(buffer, "TotalTime", {p.out}) == 0 && p.cpu.read32(p.out) == 2000000);
        CHECK(p.call(buffer, "GetNextEvent", {p.out, p.out + 8, p.out + 12, desc}) == 0);
        CHECK(p.cpu.read32(p.out) == (now + 100) * 10000 && p.cpu.read32(p.out + 8) == 2);
        CHECK(p.cpu.read32(p.out + 12) == 3 && p.cpu.read8(p.cpu.read32(desc)) == 0x90);
        CHECK(p.call(port, "PlayBuffer", {buffer}) == 0);
        p.sleep(1500);
        CHECK(std::abs(int(p.heardFrom(now + 50) - (now + 100))) <= 5);
        CHECK(p.loudest(p.clock - 200, p.clock) < 30);

        // Its clock tells the program when a time comes.
        CHECK(p.call(port, "GetLatencyClock", {p.out}) == 0);
        const uint32_t clock = p.cpu.read32(p.out);
        CHECK(p.call(clock, "GetTime", {p.out}) == 0 && p.cpu.read32(p.out) == (p.clock + 20) * 10000);
        const uint32_t event = p.function("KERNEL32.dll", "CreateEventA", {0, 0, 0, 0});
        const uint32_t at = p.clock;
        CHECK(p.call(clock, "AdviseTime", {(at + 20) * 10000, 0, 1000000, 0, event, p.out}) == 0);
        CHECK(p.function("KERNEL32.dll", "WaitForSingleObject", {event, 5000}) == 0);
        CHECK(p.clock >= at + 99 && p.clock <= at + 102);
    });
}

// Files found by what they are, and one read from the program's own stream;
// then music the composer makes of a style.
void testLoader(const std::filesystem::path &work) {
    Program p(work / "loader");
    p.run([&p] {
        const uint32_t loader = p.loader();
        CHECK(p.call(loader, "ScanDirectory", {p.guid(numbered("8a")), p.wide("sty"), 0}) == 0);
        CHECK(p.call(loader, "ScanDirectory", {p.guid(kSegmentClass), p.wide("sty"), 0}) == 1);
        const uint32_t d = p.description(numbered("8a"), "");
        CHECK(p.call(loader, "EnumObject", {p.guid(numbered("93")), 0, d}) == 0);
        CHECK(p.cpu.read16(d + 312 + 2 * 9) == 't' && (p.cpu.read32(d + 4) & 0x200) == 0); // C:\\MUSIC\\test.sty
        const uint32_t style = p.load(loader, d, numbered("bd"));
        CHECK(p.call(loader, "EnumObject", {p.guid(numbered("93")), 0, d}) == 0);
        CHECK((p.cpu.read32(d + 4) & 0x200) != 0); // loaded; and the collection its band names
        CHECK(p.call(loader, "EnumObject", {p.guid(kCollectionClass), 0, d}) == 0);
        CHECK(p.call(loader, "EnumObject", {p.guid(numbered("93")), 2, d}) == 1);

        // The program's own IStream, which knows the loader.
        const std::vector<uint8_t> file = test::Music().segment;
        size_t at = 0;
        const uint32_t stream = p.memory(4);
        const uint32_t table = p.memory(16);
        p.cpu.write32(stream, table);
        const std::string kGetLoader = "{68a04844-d13d-11d1-afa6-00aa0024d8b6}";
        p.process.provideStdcall("TEST.dll", "Query", 3, [&](x86::Cpu &c) {
            CHECK(x86::ComHost::guid(c, c.arg(1)) == kGetLoader);
            return p.call(loader, "QueryInterface", {c.arg(1), c.arg(2)});
        });
        p.process.provideStdcall("TEST.dll", "Read", 4, [&](x86::Cpu &c) {
            const size_t n = std::min<size_t>(c.arg(2), file.size() - at);
            std::copy_n(file.begin() + long(at), n, c.memory().data() + c.arg(1));
            at += n;
            c.write32(c.arg(3), uint32_t(n));
            return 0u;
        });
        p.cpu.write32(table, p.process.provided("TEST.dll", "Query"));
        p.cpu.write32(table + 12, p.process.provided("TEST.dll", "Read"));
        const uint32_t segment = p.create(kSegmentClass, kSegmentInterface);
        CHECK(p.call(segment, "QueryInterface", {p.guid("{00000109-0000-0000-c000-000000000046}"), p.out}) == 0);
        CHECK(p.call(p.cpu.read32(p.out), "Load", {stream}) == 0 && at == file.size());
        CHECK(p.call(segment, "GetParam", {p.guid(numbered("a1")), 1, 0, 0, 0, p.out}) == 0);
        CHECK(p.cpu.read32(p.out) == style);

        const uint32_t composer = p.create(numbered("90"), numbered("bf"));
        const uint32_t chords = p.create(numbered("8f"), numbered("be"));
        CHECK(p.call(composer, "ComposeSegmentFromShape", {style, 8, 7, 0, 0, 0, chords, p.out}) == 0);
        const uint32_t composed = p.cpu.read32(p.out);
        CHECK(p.call(composed, "GetLength", {p.out}) == 0 && p.cpu.read32(p.out) == 8 * 3072);
        const uint32_t command = p.guid(numbered("9d"));
        CHECK(p.call(composed, "GetParam", {command, 1, 0, 0, p.out + 4, p.out}) == 0);
        const int early = p.cpu.read8(p.out + 1);
        CHECK(p.cpu.read32(p.out + 4) == 4 * 3072);
        CHECK(p.call(composed, "GetParam", {command, 1, 0, 5 * 3072, 0, p.out}) == 0);
        CHECK(p.cpu.read8(p.out + 1) > early); // it rises
        const uint32_t performance = p.performance();
        CHECK(p.call(performance, "PlaySegment", {composed, 0, 0, 0, 0}) == 0);
        const uint32_t from = p.clock;
        p.sleep(500);
        CHECK(p.heardFrom(from) < from + 80);
        // A measure's transition from it, and then the other.
        CHECK(p.call(composer, "AutoTransition",
                     {performance, segment, 1, 0x20, chords, p.out, p.out + 4, p.out + 8}) == 0);
        CHECK(p.cpu.read32(p.out) && p.cpu.read32(p.out + 4) && p.cpu.read32(p.out + 8));
        const uint32_t transition = p.cpu.read32(p.out);
        p.sleep(2000);
        CHECK(p.call(performance, "IsPlaying", {transition, 0}) == 0);
        p.sleep(2000);
        CHECK(p.call(performance, "IsPlaying", {segment, 0}) == 0);
    });
}

const test::Suite
    kSuite("common.unit.directmusic_objects",
           {{"segment", testSegment}, {"loader", testLoader}, {"midi file", testMidiFile}, {"messages", testMessages}});

} // namespace
