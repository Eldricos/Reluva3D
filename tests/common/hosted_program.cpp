// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The runner every hosting engine plays its program on
// (docs/common/x86/hosted-program.md), with a process made in its body as
// an engine's is: input reaching the program at its idle points, as a
// place in the window, at the frame or as movement; held keys let go on
// focus; frames and output; a program that ends, one that fails, and one
// that never ends, stopped at once or after the close it's asked for.
//
//   reluva-tests common.unit.hosted_program

#include "common/events.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/hosted_program.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace reluva;

namespace {

using Program = x86::HostedProgram;

Event mouseAt(int x, int y) {
    Event e;
    e.type = EventType::kMouseMove;
    e.mouseX = x;
    e.mouseY = y;
    return e;
}

Event moved(float dx, float dy) {
    Event e;
    e.type = EventType::kMouseMove;
    e.moveX = dx;
    e.moveY = dy;
    return e;
}

Event keyA(bool down) {
    Event e;
    e.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    e.key = 'a';
    return e;
}

bool waitFinished(Program &program) {
    bool ended = false;
    std::string error;
    for (int i = 0; i < 500; ++i) {
        if (program.finished(ended, error))
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

// What the body saw, for the test's thread to look at once it's done.
struct Seen {
    std::atomic<int> cursorX{-1};
    std::atomic<int> cursorY{-1};
    std::atomic<bool> keyDown{false};
    std::atomic<bool> forced{false};
};

// A process whose body takes the input once, at an idle point, after
// `wait` says the events are queued, then ends.
Error once(Program &program, Seen &seen, const std::function<bool()> &wait, bool frame) {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    const Program::Hosting hosting = program.host(process, cpu);
    process.output("starting");
    if (frame)
        program.show({std::vector<uint32_t>(4, 0xff0000ffu), 2, 2, 100, 50, nullptr});
    while (!wait())
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    process.idle();
    seen.cursorX = process.cursorX;
    seen.cursorY = process.cursorY;
    uint32_t state = 0;
    CHECK(!cpu.call(process.provided("USER32.dll", "GetAsyncKeyState"), {0x41}, state));
    seen.keyDown = (state & 0x8000) != 0;
    return Error::success();
}

void testInput() {
    // In the picture at the frame's place on the screen.
    {
        Program::Options options;
        options.pointer = Program::Pointer::kAtFrame;
        Program program(options);
        Seen seen;
        std::atomic<bool> queued{false};
        program.start([&] { return once(program, seen, [&] { return queued.load(); }, true); });
        CHECK(program.waitForFrame(std::chrono::seconds(5)));
        Program::Frame f;
        CHECK(program.frame(f) && f.width == 2 && f.pixels.size() == 4 && f.x == 100);
        CHECK(!program.frame(f)); // taken
        program.input(mouseAt(10, 20));
        program.input(keyA(true));
        queued = true;
        CHECK(waitFinished(program));
        CHECK(seen.cursorX == 110 && seen.cursorY == 70);
        CHECK(seen.keyDown);
        CHECK(program.framesShown() == 1);
        CHECK(program.takeOutput() == "starting\n");
        CHECK(program.takeOutput().empty());
        bool ended = false;
        std::string error;
        CHECK(program.finished(ended, error) && ended && error.empty());
    }
    // By movement, the fractions kept: 1.5 and 1.5 make 3.
    {
        Program::Options options;
        options.pointer = Program::Pointer::kMoved;
        Program program(options);
        Seen seen;
        std::atomic<bool> queued{false};
        program.start([&] { return once(program, seen, [&] { return queued.load(); }, false); });
        program.input(moved(1.5f, -0.5f));
        program.input(moved(1.5f, 2.0f));
        queued = true;
        CHECK(waitFinished(program));
        CHECK(seen.cursorX == 3 && seen.cursorY == 1);
    }
    // A key held as focus went is let go, unless the options say not.
    for (const bool release : {true, false}) {
        Program::Options options;
        options.releaseOnFocus = release;
        Program program(options);
        Seen seen;
        std::atomic<bool> queued{false};
        program.start([&] { return once(program, seen, [&] { return queued.load(); }, false); });
        program.input(keyA(true));
        Event lost;
        lost.type = EventType::kFocusLost;
        program.input(lost);
        queued = true;
        CHECK(waitFinished(program));
        CHECK(seen.keyDown == !release);
    }
}

// A program that fails says why; one stopped by the player doesn't.
void testEnding() {
    {
        Program program;
        program.start([] { return Error::fail("it went wrong"); });
        CHECK(waitFinished(program));
        bool ended = true;
        std::string error;
        CHECK(program.finished(ended, error) && !ended && error == "it went wrong");
        CHECK(program.pause(true) == false && program.pause(false));
    }
    // A loop that never ends: stopped at once, or after the close it was
    // asked for has had its time, and then forced.
    for (const int wait : {0, 50}) {
        Seen seen;
        std::atomic<bool> running{false};
        Program::Options options;
        options.closeWait = std::chrono::milliseconds(wait);
        std::optional<Program> held(std::in_place, options);
        Program &program = *held;
        program.start([&] {
            x86::Cpu cpu{16u << 20};
            x86::Win32Process process{cpu};
            const uint32_t loop = process.memory().alloc(16);
            cpu.write8(loop, 0xeb); // jmp $
            cpu.write8(loop + 1, 0xfe);
            const Program::Hosting hosting = program.host(process, cpu);
            running = true;
            uint32_t result = 0;
            const Error e = cpu.call(loop, {}, result);
            seen.forced = program.forced();
            return e;
        });
        while (!running)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const auto start = std::chrono::steady_clock::now();
        held.reset(); // stops it, and waits for its thread
        CHECK(std::chrono::steady_clock::now() - start >= std::chrono::milliseconds(wait));
        CHECK(seen.forced == (wait > 0));
    }
}

const test::Suite kSuite("common.unit.hosted_program",
                         {
                             {"input", [](const std::filesystem::path &) { testInput(); }},
                             {"ending", [](const std::filesystem::path &) { testEnding(); }},
                         });

} // namespace
