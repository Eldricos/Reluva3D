// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A 16-bit Windows program for tests, in machine code: one window over the
// screen, which writes down what it's given in LOG.DAT and shows what's
// typed. Some keys have it do more:
//
//   H        its help's contents; T, the topic numbered 200h
//   M        a message box
//   O        another help file's contents, ANOTHER.HLP
//   S        the sound BEEP.WAV, if there's a sound library
//   Right    moves the pointer to 100, 50
//   X        closes its window, which ends it

#include "emulation/x86/win16_types.h"
#include "tests/support/ne_writer.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>

namespace reluva::test {

/** What LOG.DAT is made of: a message's number, wParam and lParam's halves. */
struct LoggedMessage {
    uint16_t message = 0;
    uint16_t word = 0;
    uint16_t low = 0;
    uint16_t high = 0;
    bool operator==(const LoggedMessage &) const = default;
};
/** Written when S is pressed, for a message: `word` is whether there's a sound library. */
constexpr uint16_t kLoggedSound = 0xffff;

namespace win16program {

/** Machine code being written, with what the loader fills in. */
struct Code {
    TestSegment segment;

    size_t here() const { return segment.data.size(); }
    void bytes(std::initializer_list<int> values) {
        for (const int v : values)
            segment.data.push_back(uint8_t(v));
    }
    /** An instruction that ends in a word. */
    void op(std::initializer_list<int> start, uint32_t word) {
        bytes(start);
        add16(segment.data, word);
    }
    void push(uint32_t word) { op({0x68}, word); }
    /** A far pointer to something in the data. */
    void pushData(uint16_t at) {
        bytes({0x1e}); // push ds
        push(at);
    }
    void pushAt(uint16_t at) { op({0xff, 0x36}, at); }     // push word [at]
    void pushArgument(int at) { bytes({0xff, 0x76, at}); } // push word [bp+at]
    void loadArgument(int at) { bytes({0x8b, 0x46, at}); } // mov ax, [bp+at]
    void store(uint16_t at) { op({0xa3}, at); }            // mov [at], ax
    void compare(uint32_t word) { op({0x3d}, word); }      // cmp ax, word
    void call(uint16_t module, uint16_t ordinal) {
        segment.fixups.push_back({3, 1, uint16_t(here() + 1), module, ordinal});
        bytes({0x9a, 0xff, 0xff, 0, 0});
    }
    /** A jump forward, to where it's land()ed: on equal, on below, or always. */
    ///@{
    size_t jumpEqual() { return jump({0x0f, 0x84}); }
    size_t jumpBelow() { return jump({0x0f, 0x82}); }
    size_t jump() { return jump({0xe9}); }
    void land(size_t from) { set16(segment.data, from, here() - from - 2); }
    ///@}
    void jumpBack(size_t to) { op({0xe9}, uint32_t(to - here() - 3)); }

private:
    size_t jump(std::initializer_list<int> start) {
        op(start, 0);
        return here() - 2;
    }
};

} // namespace win16program

/** The program's file, a module of this name. */
inline Bytes makeWin16Program(std::string_view name) {
    using namespace x86::win16;
    constexpr uint16_t kKernel = 1; // as the module lists its imports
    constexpr uint16_t kUser = 2;
    constexpr uint16_t kGdi = 3;
    // Where things are in the data.
    constexpr uint16_t kInstance = 0x10;
    constexpr uint16_t kFile = 0x12;
    constexpr uint16_t kNote = 0x14;
    constexpr uint16_t kMessageAt = 0x20;
    constexpr uint16_t kClass = 0x40;
    constexpr uint16_t kPlay = 0x60;
    constexpr uint16_t kColumn = 0x64;
    constexpr uint16_t kLetter = 0x66;
    Bytes data(0x70);
    const auto string = [&](std::string_view s) {
        const auto at = uint16_t(data.size());
        data.insert(data.end(), s.begin(), s.end());
        data.push_back(0);
        return at;
    };
    const uint16_t className = string("Notes");
    const uint16_t log = string("LOG.DAT");
    const uint16_t help = string("GAME.HLP");
    const uint16_t otherHelp = string("ANOTHER.HLP");
    const uint16_t library = string("MMSYSTEM.DLL");
    const uint16_t play = string("sndPlaySound");
    const uint16_t beep = string("BEEP.WAV");

    win16program::Code c;
    c.call(kKernel, 91);           // InitTask
    c.op({0x89, 0x3e}, kInstance); // mov [instance], di
    c.pushData(log);
    c.push(0);
    c.call(kKernel, 83); // _lcreat
    c.store(kFile);
    c.op({0x8c, 0x0e}, kClass + 4); // mov [class's procedure's segment], cs
    c.op({0xa1}, kInstance);        // mov ax, [instance]
    c.store(kClass + 10);
    c.op({0x8c, 0x1e}, kClass + 24); // mov [class's name's segment], ds
    c.pushData(kClass);
    c.call(kUser, 57); // RegisterClass
    c.pushData(className);
    c.pushData(className);
    c.push((kPopup | kVisible) >> 16);
    for (const uint32_t v : {0, 0, 0, 640, 480, 0, 0})
        c.push(v);
    c.pushAt(kInstance);
    c.push(0);
    c.push(0);
    c.call(kUser, 41); // CreateWindow
    const size_t loop = c.here();
    c.pushData(kMessageAt);
    for (int i = 0; i < 3; ++i)
        c.push(0);
    c.call(kUser, 108); // GetMessage
    c.compare(0);
    const size_t ended = c.jumpEqual();
    c.pushData(kMessageAt);
    c.call(kUser, 113); // TranslateMessage
    c.pushData(kMessageAt);
    c.call(kUser, 114); // DispatchMessage
    c.jumpBack(loop);
    c.land(ended);
    c.pushAt(kFile);
    c.call(kKernel, 81);   // _lclose
    c.op({0xb8}, 0x4c00);  // mov ax, 4C00h
    c.bytes({0xcd, 0x21}); // int 21h

    // The window's procedure, whose arguments are from the last, at bp+6.
    constexpr int kLow = 6;
    constexpr int kHigh = 8;
    constexpr int kWord = 10;
    constexpr int kNumber = 12;
    constexpr int kWindow = 14;
    set16(data, kClass + 2, c.here());
    data[kClass + 16] = 6; // the window colour, and 1
    set16(data, kClass + 22, className);
    c.bytes({0x55, 0x8b, 0xec, 0x1e}); // push bp; mov bp, sp; push ds
    c.segment.fixups.push_back({2, 0, uint16_t(c.here() + 1), 2, 0});
    c.op({0xb8}, 0xffff);  // mov ax, the data's segment
    c.bytes({0x8e, 0xd8}); // mov ds, ax
    const auto note = [&] {
        c.pushAt(kFile);
        c.pushData(kNote);
        c.push(8);
        c.call(kKernel, 86); // _lwrite
    };
    c.loadArgument(kNumber);
    c.compare(kDestroy);
    const size_t destroyed = c.jumpEqual();
    std::vector<size_t> noted;
    for (const uint16_t m : {kKeyDown, kKeyUp, kCharacter, kMouseMove, kLeftDown, kLeftUp, kRightDown}) {
        c.compare(m);
        noted.push_back(c.jumpEqual());
    }
    for (const int at : {kWindow, kNumber, kWord, kHigh, kLow})
        c.pushArgument(at);
    c.call(kUser, 107); // DefWindowProc
    const size_t defaulted = c.jump();

    for (const size_t from : noted)
        c.land(from);
    c.store(kNote);
    int field = kNote;
    for (const int at : {kWord, kLow, kHigh}) {
        c.loadArgument(at);
        c.store(uint16_t(field += 2));
    }
    note();
    std::vector<size_t> done;
    c.loadArgument(kNumber);
    c.compare(kCharacter);
    const size_t typed = c.jumpEqual();
    c.compare(kKeyDown);
    const size_t pressed = c.jumpEqual();
    done.push_back(c.jump());

    c.land(typed);
    c.loadArgument(kWord);
    c.store(kLetter);
    c.op({0x83, 0x06}, kColumn); // add word [column], 10
    c.bytes({10});
    c.pushArgument(kWindow);
    c.call(kUser, 66); // GetDC
    c.bytes({0x50});   // push ax
    c.bytes({0x50});
    c.pushAt(kColumn);
    c.push(20);
    c.pushData(kLetter);
    c.push(1);
    c.call(kGdi, 33); // TextOut
    c.bytes({0x58});  // pop ax
    c.pushArgument(kWindow);
    c.bytes({0x50});
    c.call(kUser, 68); // ReleaseDC
    done.push_back(c.jump());

    c.land(pressed);
    c.loadArgument(kWord);
    const auto onKey = [&](int key, const auto &does) {
        c.compare(uint32_t(key));
        const size_t yes = c.jumpEqual();
        const size_t no = c.jump();
        c.land(yes);
        does();
        done.push_back(c.jump());
        c.land(no);
    };
    const auto askHelp = [&](uint16_t file, uint16_t command, uint32_t number) {
        c.pushArgument(kWindow);
        c.pushData(file);
        c.push(command);
        c.push(number >> 16);
        c.push(number);
        c.call(kUser, 171); // WinHelp
    };
    onKey('H', [&] { askHelp(help, 3, 0); });
    onKey('T', [&] { askHelp(help, 1, 0x200); });
    onKey('O', [&] { askHelp(otherHelp, 3, 0); });
    onKey('M', [&] {
        c.pushArgument(kWindow);
        c.pushData(help);
        c.pushData(className);
        c.push(0);
        c.call(kUser, 1); // MessageBox
    });
    onKey('X', [&] {
        c.pushArgument(kWindow);
        c.call(kUser, 53); // DestroyWindow
    });
    onKey(0x27, [&] {
        c.push(100);
        c.push(50);
        c.call(kUser, 70); // SetCursorPos
    });
    onKey('S', [&] {
        c.op({0xc7, 0x06}, kNote); // mov word [note], kLoggedSound
        c.bytes({kLoggedSound & 0xff, kLoggedSound >> 8});
        c.op({0xc7, 0x06}, kNote + 2); // mov word [note + 2], 0
        c.bytes({0, 0});
        c.pushData(library);
        c.call(kKernel, 95); // LoadLibrary
        c.compare(32);
        const size_t none = c.jumpBelow();
        c.bytes({0x50}); // push ax
        c.pushData(play);
        c.call(kKernel, 50); // GetProcAddress
        c.store(kPlay);
        c.op({0x89, 0x16}, kPlay + 2); // mov [play + 2], dx
        c.pushData(beep);
        c.push(1);                     // it goes on meanwhile
        c.op({0xff, 0x1e}, kPlay);     // call far [play]
        c.op({0xc7, 0x06}, kNote + 2); // mov word [note + 2], 1
        c.bytes({1, 0});
        c.land(none);
        note();
    });
    done.push_back(c.jump());

    c.land(destroyed);
    c.push(0);
    c.call(kUser, 6); // PostQuitMessage
    for (const size_t from : done)
        c.land(from);
    c.bytes({0x31, 0xc0, 0x99}); // xor ax, ax; cwd
    c.land(defaulted);
    c.bytes({0x1f, 0x5d, 0xca, 10, 0}); // pop ds; pop bp; retf 10

    TestModule m;
    m.name = name;
    m.flags = 2;
    m.autoData = 2;
    m.heap = 0x400;
    m.stack = 0x4000;
    m.segments = {std::move(c.segment), {.data = std::move(data), .flags = 1}};
    m.imports = {"KERNEL", "USER", "GDI"};
    return buildNe(m);
}

} // namespace reluva::test
