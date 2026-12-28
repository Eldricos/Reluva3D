// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Both DOS machines saved and put back (save() and restore()): a program
// that reads a file in two parts, with a wait between them, saved in the
// wait and restored into a new machine, ends as one never saved does,
// its memory, its file and its sound the same; and what's refused: a
// machine not loaded or ended, one on the network, a file cut short or
// changed, or one made with other settings.
//
//   reluva-tests common.unit.saved_machine

#include "emulation/dos/machine.h"
#include "emulation/dos/real_machine.h"
#include "emulation/pc/clock.h"
#include "backends/networking/sockets/socket_net.h"
#include "tests/support/le_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva;
namespace stdfs = std::filesystem;
using Cpu = x86::Cpu;
using Bytes = std::vector<uint8_t>;

struct Folder {
    stdfs::path root;
    explicit Folder(const stdfs::path &at) : root(at) {
        stdfs::remove_all(root);
        stdfs::create_directories(root / "c");
        std::ofstream(root / "c" / "DATA.TXT", std::ios::binary) << "the game's data";
    }
    ~Folder() {
        std::error_code e;
        stdfs::remove_all(root, e);
    }
    void put(const stdfs::path &path, const Bytes &bytes) const {
        std::ofstream(root / path, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    }
    std::string get(const stdfs::path &path) const {
        std::ifstream in(root / path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    }
};

// The 32-bit program: DATA.TXT opened and four bytes read, the Sound
// Blaster's DSP given a level, a wait of 0.3 s, then four more bytes read
// and all eight written to SAVE.DAT; it ends with 9.
Bytes program32() {
    Bytes code;
    std::vector<std::pair<uint16_t, uint32_t>> fixups; // where in the code, and the data's offset
    const auto bytes = [&](std::initializer_list<uint8_t> b) { code.insert(code.end(), b); };
    const auto imm32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            code.push_back(uint8_t(v >> (8 * i)));
    };
    const auto mov = [&](Cpu::Reg r, uint32_t v) {
        code.push_back(uint8_t(0xb8 + r));
        imm32(v);
    };
    const auto movData = [&](Cpu::Reg r, uint32_t offset) {
        code.push_back(uint8_t(0xb8 + r));
        fixups.emplace_back(uint16_t(code.size()), offset);
        imm32(0);
    };
    const auto dos = [&] { bytes({0xcd, 0x21}); };
    mov(Cpu::EAX, 0x3d00);
    movData(Cpu::EDX, 0x20);
    dos();
    bytes({0x89, 0xc3}); // mov ebx, eax
    mov(Cpu::EAX, 0x3f00);
    mov(Cpu::ECX, 4);
    movData(Cpu::EDX, 0x100);
    dos();
    mov(Cpu::EDX, 0x226);
    bytes({0xb0, 0x01, 0xee, 0xb0, 0x00, 0xee}); // reset the DSP
    mov(Cpu::EDX, 0x22c);
    bytes({0xb0, 0x10, 0xee, 0xb0, 0xc0, 0xee}); // 10h: C0h
    mov(Cpu::ECX, 3000000);
    bytes({0xe2, 0xfe}); // loop $
    mov(Cpu::EAX, 0x3f00);
    mov(Cpu::ECX, 4);
    movData(Cpu::EDX, 0x104);
    dos();
    mov(Cpu::EAX, 0x3e00);
    dos();
    mov(Cpu::EAX, 0x3c00);
    mov(Cpu::ECX, 0);
    movData(Cpu::EDX, 0x30);
    dos();
    bytes({0x89, 0xc3});
    mov(Cpu::EAX, 0x4000);
    mov(Cpu::ECX, 8);
    movData(Cpu::EDX, 0x100);
    dos();
    mov(Cpu::EAX, 0x3e00);
    dos();
    mov(Cpu::EAX, 0x4c09);
    dos();

    test::TestLe le;
    test::TestLeObject c;
    c.data = code;
    c.data.resize(0x1000, 0x90);
    c.base = 0x10000;
    test::TestLeObject d;
    d.data.assign(0x1000, 0);
    std::memcpy(d.data.data() + 0x20, "DATA.TXT", 8);
    std::memcpy(d.data.data() + 0x30, "SAVE.DAT", 8);
    d.base = 0x20000;
    d.flags = 0x2003;
    test::TestLeObject stack;
    stack.data.assign(0x2000, 0);
    stack.base = 0x30000;
    stack.flags = 0x2003;
    le.objects = {c, d, stack};
    le.espObject = 3;
    le.esp = 0x2000;
    le.fixups = {{}, {}, {}, {}};
    for (const auto &[at, offset] : fixups) {
        const Bytes r = test::leFixup(7, int16_t(at), 2, offset);
        le.fixups[0].insert(le.fixups[0].end(), r.begin(), r.end());
    }
    return test::writeLe(le);
}

dos::Machine::Settings settings32(const Folder &f, const std::string &writes) {
    dos::Machine::Settings s;
    s.memoryBytes = 4u << 20;
    s.instructionsPerSecond = 10000000;
    s.drives['C'] = f.root / "c";
    s.writes = f.root / writes;
    s.program = "C:\\GAME.EXE";
    s.soundBlaster = pc::SoundBlaster::Settings{};
    return s;
}

Bytes everything(const std::span<const uint8_t> memory) {
    return Bytes(memory.begin(), memory.end());
}

void test32(const stdfs::path &tmp) {
    const Folder f(tmp / "machine32");
    f.put("c/GAME.EXE", program32());
    // Never saved.
    dos::Machine straight(settings32(f, "straight"));
    CHECK(!straight.load());
    CHECK(!straight.run(pc::kClockRate));
    CHECK(straight.ended() && straight.dos().exitCode() == 9);
    std::vector<int16_t> straightSound;
    straight.takeSound(straightSound);

    // Saved in its wait, its file open at four bytes in.
    Bytes file;
    {
        dos::Machine first(settings32(f, "saved"));
        CHECK(!first.load());
        CHECK(!first.run(pc::kClockRate / 10));
        CHECK(!first.ended() && first.whyNotSaved().empty());
        CHECK(!first.save(file));
        CHECK(!dos::Machine::checkSaved(file));
    }
    dos::Machine second(settings32(f, "saved"));
    CHECK(!second.load());
    const Error restored = second.restore(file);
    CHECK(!restored);
    if (restored)
        std::fprintf(stderr, "  %s\n", restored.message.c_str());
    CHECK(!second.run(pc::kClockRate));
    CHECK(second.ended() && second.dos().exitCode() == 9);
    std::vector<int16_t> sound;
    second.takeSound(sound);
    CHECK(f.get("saved/C/SAVE.DAT") == "the game" && f.get("straight/C/SAVE.DAT") == "the game");
    CHECK(everything(second.cpu().memory()) == everything(straight.cpu().memory()));
    CHECK(second.board().now() == straight.board().now() && second.cpu().executed() == straight.cpu().executed());
    CHECK(!sound.empty() && sound == straightSound);

    // Ended, it can't be saved; a file cut short, changed or another's isn't put back.
    std::vector<uint8_t> none;
    CHECK(!second.whyNotSaved().empty() && second.save(none) && none.empty());
    const auto refused = [&](const Bytes &bad, const dos::Machine::Settings &s) {
        dos::Machine m(s);
        CHECK(!m.load());
        return bool(m.restore(bad));
    };
    Bytes cut(file.begin(), file.end() - 1);
    CHECK(refused(cut, settings32(f, "saved")) && dos::Machine::checkSaved(cut));
    Bytes changed = file;
    changed[changed.size() / 2] ^= 1;
    CHECK(refused(changed, settings32(f, "saved")) && dos::Machine::checkSaved(changed));
    dos::Machine::Settings other = settings32(f, "saved");
    other.soundBlaster.reset();
    CHECK(refused(file, other));
    // Not loaded: nothing to save, nowhere to put one.
    dos::Machine unloaded(settings32(f, "saved"));
    CHECK(!unloaded.whyNotSaved().empty() && unloaded.save(none) && unloaded.restore(file));
}

// On the network, the other side's half of a link isn't the machine's to keep.
void testNetwork(const stdfs::path &tmp) {
    const Folder f(tmp / "network");
    f.put("c/GAME.EXE", program32());
    dos::Machine::Settings s = settings32(f, "writes");
    s.sockets = net::systemSockets();
    s.ipx = true;
    s.netAddress = 0x7f000001;
    dos::Machine m(s);
    CHECK(!m.load());
    Bytes file;
    CHECK(m.whyNotSaved().find("network") != std::string::npos && m.save(file) && file.empty());
}

// The COM program: DATA.TXT opened and four bytes read, a wait of about
// 0.2 s, four more read, all eight written to SAVE.DAT; it ends with 9.
Bytes program16() {
    Bytes code = {
        0xb8, 0x00, 0x3d, 0xba, 0x80, 0x01, 0xcd, 0x21,                         // open DATA.TXT
        0x89, 0xc3,                                                             // mov bx, ax
        0xb4, 0x3f, 0xb9, 0x04, 0x00, 0xba, 0xa0, 0x01, 0xcd, 0x21,             // read 4 to 1A0h
        0xbe, 0x1e, 0x00,                                                       // mov si, 30
        0xb9, 0xff, 0xff, 0xe2, 0xfe, 0x4e, 0x75, 0xf8,                         // 30 times: mov cx, FFFFh; loop $
        0xb4, 0x3f, 0xb9, 0x04, 0x00, 0xba, 0xa4, 0x01, 0xcd, 0x21,             // read 4 to 1A4h
        0xb4, 0x3e, 0xcd, 0x21,                                                 // close
        0xb4, 0x3c, 0x31, 0xc9, 0xba, 0x90, 0x01, 0xcd, 0x21,                   // create SAVE.DAT
        0x89, 0xc3, 0xb4, 0x40, 0xb9, 0x08, 0x00, 0xba, 0xa0, 0x01, 0xcd, 0x21, // write 8
        0xb4, 0x3e, 0xcd, 0x21,                                                 // close
        0xb8, 0x09, 0x4c, 0xcd, 0x21,                                           // end with 9
    };
    code.resize(0xb0, 0);
    std::memcpy(code.data() + 0x80, "DATA.TXT", 8);
    std::memcpy(code.data() + 0x90, "SAVE.DAT", 8);
    return code;
}

dos::RealMachine::Settings settings16(const Folder &f, const std::string &writes) {
    dos::RealMachine::Settings s;
    s.drives['C'] = f.root / "c";
    s.writes = f.root / writes;
    s.program = "C:\\T.COM";
    s.instructionsPerSecond = 10000000;
    s.xmsKiB = 1024;
    return s;
}

void test16(const stdfs::path &tmp) {
    const Folder f(tmp / "machine16");
    f.put("c/T.COM", program16());
    dos::RealMachine straight(settings16(f, "straight"));
    CHECK(!straight.load());
    CHECK(!straight.run(pc::kClockRate));
    CHECK(straight.ended() && straight.kernel().exitCode() == 9);
    std::vector<int16_t> straightSound;
    straight.takeSound(straightSound);

    Bytes file;
    {
        dos::RealMachine first(settings16(f, "saved"));
        CHECK(!first.load());
        CHECK(!first.run(pc::kClockRate / 10));
        CHECK(!first.ended() && first.whyNotSaved().empty());
        CHECK(!first.save(file));
    }
    dos::RealMachine second(settings16(f, "saved"));
    CHECK(!second.load());
    const Error restored = second.restore(file);
    CHECK(!restored);
    if (restored)
        std::fprintf(stderr, "  %s\n", restored.message.c_str());
    CHECK(!second.run(pc::kClockRate));
    CHECK(second.ended() && second.kernel().exitCode() == 9);
    std::vector<int16_t> sound;
    second.takeSound(sound);
    CHECK(f.get("saved/C/SAVE.DAT") == "the game" && f.get("straight/C/SAVE.DAT") == "the game");
    CHECK(everything(second.cpu().memory()) == everything(straight.cpu().memory()));
    CHECK(second.board().now() == straight.board().now() && sound == straightSound);

    // Ended, cut short, another machine's kind, or made with other settings.
    Bytes none;
    CHECK(!second.whyNotSaved().empty() && second.save(none));
    dos::RealMachine cut(settings16(f, "saved"));
    CHECK(!cut.load() && cut.restore(Bytes(file.begin(), file.end() - 1)));
    dos::RealMachine::Settings other = settings16(f, "saved");
    other.xmsKiB = 0;
    dos::RealMachine different(other);
    CHECK(!different.load() && different.restore(file));
    const Folder f32(tmp / "machine16-32");
    f32.put("c/GAME.EXE", program32());
    dos::Machine wide(settings32(f32, "writes"));
    CHECK(!wide.load() && wide.restore(file));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.saved_machine", {
                                                                         {"the 32-bit machine", test32},
                                                                         {"on the network", testNetwork},
                                                                         {"the real-mode machine", test16},
                                                                     });
