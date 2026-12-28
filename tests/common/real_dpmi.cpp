// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The real-mode machine's DPMI host for 16-bit programs
// (src/emulation/dos/dpmi16.cpp): a COM program that finds it through 2Fh's
// 1687h and goes into protected mode as a 16-bit DOS extender does, then
// uses it, each check a byte it prints at its end.
//
//   reluva-tests common.unit.real_dpmi

#include "emulation/dos/real_machine.h"
#include "emulation/pc/clock.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace {

using namespace reluva;
namespace stdfs = std::filesystem;
using Bytes = std::vector<uint8_t>;

// A COM program's bytes, at 100h, with labels for its jumps and data.
struct Asm {
    static constexpr uint16_t kOrigin = 0x100;
    struct Fix {
        size_t at;
        std::string label;
        int size; // 0 an address, 1 or 2 a jump's displacement
        int add;
    };
    Bytes code;
    std::map<std::string, uint16_t> labels;
    std::vector<Fix> fixes;

    Asm &b(std::initializer_list<uint8_t> bytes) {
        code.insert(code.end(), bytes);
        return *this;
    }
    Asm &w(uint16_t v) { return b({uint8_t(v), uint8_t(v >> 8)}); }
    // A label's address, and so many bytes past it.
    Asm &at(const std::string &label, int add = 0) {
        fixes.push_back({code.size(), label, 0, add});
        return w(0);
    }
    // A short jump's displacement to a label.
    Asm &to(const std::string &label) {
        fixes.push_back({code.size(), label, 1, 0});
        return b({0});
    }
    // A near jump to a label.
    Asm &jumpTo(const std::string &label) {
        b({0xe9});
        fixes.push_back({code.size(), label, 2, 0});
        return w(0);
    }
    Asm &label(const std::string &name) {
        labels[name] = uint16_t(kOrigin + code.size());
        return *this;
    }
    Asm &text(const std::string &t) {
        code.insert(code.end(), t.begin(), t.end());
        return *this;
    }
    Asm &zeros(size_t n) {
        code.insert(code.end(), n, 0);
        return *this;
    }
    Bytes finish() {
        for (const Fix &f : fixes) {
            const auto it = labels.find(f.label);
            CHECK(it != labels.end());
            if (it == labels.end())
                continue;
            if (f.size == 1) {
                const int d = int(it->second) - int(kOrigin + f.at + 1);
                CHECK(d >= -128 && d < 128);
                code[f.at] = uint8_t(int8_t(d));
            } else if (f.size == 2) {
                const auto d = uint16_t(int(it->second) - int(kOrigin + f.at + 2));
                code[f.at] = uint8_t(d);
                code[f.at + 1] = uint8_t(d >> 8);
            } else {
                const auto v = uint16_t(it->second + f.add);
                code[f.at] = uint8_t(v);
                code[f.at + 1] = uint8_t(v >> 8);
            }
        }
        return code;
    }

    // Some instructions, by what they do.
    Asm &movAx(uint16_t v) { return b({0xb8}).w(v); }
    Asm &intn(uint8_t n) { return b({0xcd, n}); }
    Asm &dpmi(uint16_t function) { return movAx(function).intn(0x31); }
    // mov byte [results+i], 'Y' unless the flags say to skip it, by the jump `skip` (75h JNZ, 72h JC, ...).
    Asm &pass(int i, uint8_t skip = 0) {
        if (skip)
            b({skip, 5});
        return b({0xc6, 0x06}).at("results", i).b({'Y'});
    }
    // ds from the data selector kept, through CS, as a handler has to.
    Asm &dataDs() { return b({0x2e, 0x8e, 0x1e}).at("dsSel"); }
};

// What the program checks, in its results' order.
enum Check {
    kEntered,
    kVersion,
    kDescriptor,
    kDescriptorBytes,
    kRealInterrupt,
    kSoftware,
    kTimer,
    kException,
    kCallback,
    kLinear,
    kDosMemory,
    kInProtectedMode,
    kRawSwitch,
    kChecks
};

Bytes program() {
    Asm a;
    // Real mode: 64K kept, the host found, its paragraphs, and into protected mode.
    a.b({0xb4, 0x4a, 0xbb}).w(0x1000).intn(0x21); // mov ah,4Ah; mov bx,1000h; int 21h
    a.b({0x8c, 0x0e}).at("realSeg");              // mov [realSeg], cs
    a.movAx(0x1687).intn(0x2f);                   // the host
    a.b({0x09, 0xc0, 0x74}).to("found");          // or ax,ax; jz found
    a.jumpTo("finish");
    a.label("found");
    a.b({0x89, 0x3e}).at("entry");            // mov [entry], di
    a.b({0x8c, 0x06}).at("entry", 2);         // mov [entry+2], es
    a.b({0xb4, 0x48, 0x89, 0xf3}).intn(0x21); // mov ah,48h; mov bx,si; int 21h
    a.b({0x8e, 0xc0, 0x31, 0xc0});            // mov es,ax; xor ax,ax
    a.b({0xff, 0x1e}).at("entry");            // call far [entry]
    a.b({0x73, 3}).jumpTo("finish");          // jnc past the jump
    a.pass(kEntered);
    a.b({0x8c, 0x1e}).at("dsSel"); // mov [dsSel], ds
    a.b({0x8c, 0x0e}).at("csSel"); // mov [csSel], cs
    a.b({0x8c, 0x16}).at("ssSel"); // mov [ssSel], ss
    // DOS's text, through the interrupt reflected to real mode.
    a.b({0xb4, 0x09, 0xba}).at("hello").intn(0x21);
    a.dpmi(0x0400).b({0x3d}).w(0x005a).pass(kVersion, 0x75);
    // A descriptor over the program's own buffer, written through.
    a.b({0xb9}).w(1).dpmi(0x0000).b({0xa3}).at("sel1");   // mov cx,1; 0000h; mov [sel1],ax
    a.b({0x8c, 0xdb}).dpmi(0x0006);                       // mov bx,ds; 0006h
    a.b({0x81, 0xc2}).at("buffer").b({0x83, 0xd1, 0x00}); // add dx,buffer; adc cx,0
    a.b({0x8b, 0x1e}).at("sel1").dpmi(0x0007);            // mov bx,[sel1]; 0007h
    a.b({0x31, 0xc9, 0xba}).w(0x000f).dpmi(0x0008);       // limit 15
    a.b({0xa1}).at("sel1").b({0x8e, 0xc0});               // mov ax,[sel1]; mov es,ax
    a.b({0x26, 0xc6, 0x06, 0x00, 0x00, 'Q'});             // mov byte es:[0],'Q'
    a.b({0x80, 0x3e}).at("buffer").b({'Q'}).pass(kDescriptor, 0x75);
    a.b({0x1e, 0x07, 0xbf}).at("bytes").dpmi(0x000b); // push ds; pop es; mov di,bytes
    a.b({0x80, 0x3e}).at("bytes").b({0x0f}).pass(kDescriptorBytes, 0x75);
    // 0300h: DOS's version through a real-mode interrupt.
    a.b({0xc7, 0x06}).at("rs", 0x1c).w(0x3000); // EAX 3000h
    a.b({0x1e, 0x07, 0xbf}).at("rs").b({0xbb}).w(0x0021).b({0x31, 0xc9}).dpmi(0x0300);
    a.b({0x80, 0x3e}).at("rs", 0x1c).b({0x00}).pass(kRealInterrupt, 0x74);
    // A software interrupt to the program's own handler.
    a.b({0xbb}).w(0x0060).b({0x8c, 0xc9, 0xba}).at("handler60").dpmi(0x0205);
    a.intn(0x60).b({0x83, 0x3e}).at("count60").b({1}).pass(kSoftware, 0x75);
    // The timer's interrupt to the program's handler, which chains to the host's.
    a.b({0xbb}).w(0x0008).dpmi(0x0204);
    a.b({0x89, 0x16}).at("old8").b({0x89, 0x0e}).at("old8", 2); // mov [old8],dx; mov [old8+2],cx
    a.b({0xbb}).w(0x0008).b({0x8c, 0xc9, 0xba}).at("handler8").dpmi(0x0205);
    a.b({0xfb}).label("wait").b({0x83, 0x3e}).at("ticks").b({3, 0x72}).to("wait");
    a.pass(kTimer);
    a.b({0xbb}).w(0x0008).b({0x8b, 0x0e}).at("old8", 2).b({0x8b, 0x16}).at("old8").dpmi(0x0205);
    // A division by zero, to the program's handler, which steps past it.
    a.b({0xbb}).w(0x0000).b({0x8c, 0xc9, 0xba}).at("handlerE").dpmi(0x0203);
    a.movAx(1).b({0xb3, 0x00, 0xf6, 0xf3}).pass(kException); // mov bl,0; div bl
    // A callback, called by 0301h.
    a.b({0x1e, 0x07, 0xbf}).at("cbs").b({0x0e, 0x1f, 0xbe}).at("callback").dpmi(0x0303);
    a.dataDs().b({0x89, 0x16}).at("rs2", 0x2a).b({0x89, 0x0e}).at("rs2", 0x2c);
    a.b({0x1e, 0x07, 0xbf}).at("rs2").b({0x31, 0xc9}).dpmi(0x0301).b({0x72}).to("afterCallback");
    a.b({0x81, 0x3e}).at("rs2", 0x1c).w(0x1234).pass(kCallback, 0x75).label("afterCallback");
    // Memory past 1 MB, written through a selector.
    a.b({0x31, 0xdb, 0xb9}).w(0x1000).dpmi(0x0501).b({0x72}).to("afterLinear");
    a.b({0x89, 0xca, 0x89, 0xd9, 0x8b, 0x1e}).at("sel1").dpmi(0x0007); // mov dx,cx; mov cx,bx; base
    a.b({0xa1}).at("sel1").b({0x8e, 0xc0, 0x26, 0xc6, 0x06, 0x00, 0x00, 'L'});
    a.b({0x26, 0x80, 0x3e, 0x00, 0x00, 'L'}).pass(kLinear, 0x75).label("afterLinear");
    // DOS memory, and its selector.
    a.b({0xbb}).w(0x0010).dpmi(0x0100).b({0x72}).to("afterDos");
    a.b({0x8e, 0xc2, 0x26, 0xc6, 0x06, 0x05, 0x00, 'D'}); // mov es,dx; es:[5]='D'
    a.b({0x26, 0x80, 0x3e, 0x05, 0x00, 'D'}).pass(kDosMemory, 0x75).label("afterDos");
    a.movAx(0x1686).intn(0x2f).b({0x09, 0xc0}).pass(kInProtectedMode, 0x75);
    // The raw switches: to real mode, a mark, and back.
    a.dpmi(0x0306);
    a.b({0x89, 0x3e}).at("toReal").b({0x89, 0x36}).at("toReal", 2);
    a.b({0x89, 0x0e}).at("toPm").b({0x89, 0x1e}).at("toPm", 2);
    a.b({0xa1}).at("realSeg").b({0x89, 0xc1, 0x89, 0xc2, 0x89, 0xc6, 0x89, 0xe3, 0xbf}).at("inReal");
    a.b({0xff, 0x2e}).at("toReal");
    a.label("inReal").pass(kRawSwitch);
    a.b({0xa1}).at("dsSel").b({0x89, 0xc1, 0x8b, 0x16}).at("ssSel").b({0x8b, 0x36}).at("csSel");
    a.b({0x89, 0xe3, 0xbf}).at("backInPm").b({0xff, 0x2e}).at("toPm");
    a.label("backInPm");
    a.label("finish");
    a.b({0xb4, 0x09, 0xba}).at("results").intn(0x21).movAx(0x4c00).intn(0x21);

    // The handlers.
    a.label("handler60").b({0x1e}).dataDs().b({0xff, 0x06}).at("count60").b({0x1f, 0xcf});
    a.label("handler8").b({0x1e}).dataDs().b({0xff, 0x06}).at("ticks").b({0x1f, 0x2e, 0xff, 0x2e}).at("old8");
    a.label("handlerE").b({0x55, 0x89, 0xe5, 0x83, 0x46, 0x08, 0x02, 0x5d, 0xcb}); // [bp+8] the IP: past DIV
    // The callback's procedure: real mode's far return from its stack, AX 1234h.
    a.label("callback").b({0xfc, 0xad, 0x26, 0x89, 0x45, 0x2a, 0xad, 0x26, 0x89, 0x45, 0x2c});
    a.b({0x26, 0x83, 0x45, 0x2e, 0x04, 0x26, 0xc7, 0x45, 0x1c, 0x34, 0x12, 0xcf});

    // The data.
    a.label("results").text(std::string(kChecks, 'N') + "\r\n$");
    a.label("hello").text("protected mode\r\n$");
    for (const char *name : {"entry", "old8", "toReal", "toPm"})
        a.label(name).zeros(4);
    for (const char *name : {"realSeg", "dsSel", "csSel", "ssSel", "sel1", "count60", "ticks"})
        a.label(name).zeros(2);
    a.label("buffer").zeros(16);
    a.label("bytes").zeros(8);
    for (const char *name : {"rs", "rs2", "cbs"})
        a.label(name).zeros(0x32);
    return a.finish();
}

void testProgram() {
    const stdfs::path root = stdfs::temp_directory_path() / "reluva-real-dpmi";
    stdfs::remove_all(root);
    stdfs::create_directories(root);
    const Bytes code = program();
    std::ofstream(root / "T.COM", std::ios::binary)
        .write(reinterpret_cast<const char *>(code.data()), std::streamsize(code.size()));
    dos::RealMachine::Settings s;
    s.drives['C'] = root;
    s.program = "C:\\T.COM";
    s.instructionsPerSecond = 10000000;
    s.xmsKiB = 1024;
    s.dpmi = true;
    dos::RealMachine m(s);
    std::string text;
    m.dos().output = [&](std::string_view t) { text += t; };
    std::vector<uint16_t> unsupported;
    m.onUnsupported = [&](uint8_t v, uint16_t ax) { unsupported.push_back(uint16_t(v << 8 | (ax >> 8))); };
    CHECK(!m.load());
    const Error e = m.run(pc::kClockRate);
    if (e)
        std::fprintf(stderr, "  %s\n", e.message.c_str());
    CHECK(!e && m.ended());
    CHECK(m.dpmi() && !m.dpmi()->active()); // its end frees the client
    CHECK(text.find("protected mode\r\n") != std::string::npos);
    const std::string all(kChecks, 'Y');
    CHECK(text.find(all) != std::string::npos);
    if (text.find(all) == std::string::npos)
        std::fprintf(stderr, "  printed: %s\n", text.c_str());
    stdfs::remove_all(root);
}

// No host unless asked for: 1687h is as it was.
void testOff() {
    Asm a;
    a.movAx(0x1687).intn(0x2f).b({0xa3}).at("ax").movAx(0x4c00).intn(0x21).label("ax").zeros(2);
    const Bytes code = a.finish();
    const stdfs::path root = stdfs::temp_directory_path() / "reluva-real-dpmi-off";
    stdfs::remove_all(root);
    stdfs::create_directories(root);
    std::ofstream(root / "T.COM", std::ios::binary)
        .write(reinterpret_cast<const char *>(code.data()), std::streamsize(code.size()));
    dos::RealMachine::Settings s;
    s.drives['C'] = root;
    s.program = "C:\\T.COM";
    dos::RealMachine m(s);
    CHECK(!m.load() && !m.run(pc::kClockRate / 10) && m.ended() && !m.dpmi());
    stdfs::remove_all(root);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.real_dpmi",
                                        {
                                            {"program", [](const std::filesystem::path &) { testProgram(); }},
                                            {"off", [](const std::filesystem::path &) { testOff(); }},
                                        });
