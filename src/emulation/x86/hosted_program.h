// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/frame_pacer.h"
#include "common/types.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/joystick.h"

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace reluva::x86 {

class Cpu;
class Win32Process;

/**
 * A hosted Windows program run on a thread of its own, as a game's main
 * loop never hands back control (docs/common/x86/hosted-program.md). The
 * engine's thread passes it events and takes its frames; the program's
 * thread makes the program, hosts it and runs it, in the body start() is
 * given. Every call is for the engine's thread unless it says otherwise.
 */
class HostedProgram {
public:
    /** How the pointer's events reach the program. */
    enum class Pointer {
        kInWindow, // where it is in the picture, which fills the main window's client area
        kAtFrame,  // where it is in the picture, at the frame's place on the screen (DirectX::Frame's x, y)
        kMoved,    // by how far it moved: the program reads the mouse's movement
    };

    /** What's fixed before start(). */
    struct Options {
        Pointer pointer = Pointer::kInWindow;
        // With kAtFrame: whether the pointer is shown just now; kMoved while
        // it isn't (a game that reads the movement in play, the pointer in
        // its menus).
        std::function<bool()> pointerShown;
        // Keys and buttons held as the window lost or got back focus were
        // let go of where the program couldn't see it: it's told, and the
        // event-driven joystick is centred.
        bool releaseOnFocus = true;
        // At most so many frames a second, as a display that rate shows a
        // game's flips: the shared FramePacer, 15 to 360; 0, no limit.
        int framesPerSecond = 0;
        // In place of framesPerSecond: waits, on the program's thread, until
        // the frame given may be shown.
        std::function<void()> pace;
        // When stopped, the program's main window is asked to close first
        // (WM_CLOSE), as Windows would when the player closes it, and it's
        // stopped only if it hasn't ended in this long; 0: stopped at once.
        std::chrono::milliseconds closeWait{0};
    };

    /** A frame the program showed. */
    struct Frame {
        std::vector<uint32_t> pixels; // 0xAARRGGBB
        int width = 0;
        int height = 0;
        int x = 0; // where it is on the screen (DirectX::Frame's)
        int y = 0;
        std::shared_ptr<const DirectX::Scene> scene;
        int scale = 1;               // DirectX::Frame's: fine is scale times the size each way
        std::vector<uint32_t> fine;  // 0xAARRGGBB
        std::vector<uint8_t> drawn;  // DirectX::Frame's: 1 a pixel the GPU drew
        std::vector<uint16_t> gamma; // the ramp left to the host; empty: none
        bool looked = false;         // DirectX::Frame's: for System::setFrameLooked
    };

    /**
     * While it lives, on the program's thread, its process is the one
     * given input, paused and stopped. Destroyed before the process is.
     * One made while another lives (a program the first started, run while
     * it waits) hands the one before back as it goes.
     */
    class Hosting {
    public:
        Hosting(Hosting &&other) noexcept
            : _owner(other._owner), _before(other._before), _cpuBefore(other._cpuBefore),
              _joysticksBefore(other._joysticksBefore) {
            other._owner = nullptr;
        }
        Hosting &operator=(Hosting &&) = delete;
        Hosting(const Hosting &) = delete;
        Hosting &operator=(const Hosting &) = delete;
        /** Notes whether the program exited, and lets go of its process. */
        ~Hosting();

    private:
        friend class HostedProgram;
        Hosting(HostedProgram *owner, Win32Process *before, Cpu *cpuBefore, Joysticks *joysticksBefore)
            : _owner(owner), _before(before), _cpuBefore(cpuBefore), _joysticksBefore(joysticksBefore) {}
        HostedProgram *_owner;
        Win32Process *_before; // the process hosted before, given back
        Cpu *_cpuBefore;
        Joysticks *_joysticksBefore;
    };

    HostedProgram();
    explicit HostedProgram(Options options);
    /** What's fixed: changed only before start(). */
    Options &options() { return _options; }
    /** Stops the program (closing it first, if Options::closeWait says) and waits for its thread. */
    ~HostedProgram();
    HostedProgram(const HostedProgram &) = delete;
    HostedProgram &operator=(const HostedProgram &) = delete;

    /**
     * Starts the program's thread, which runs `body`: it makes the program,
     * calls host() and runs it, returning why it stopped (success if it
     * ended). Call once.
     */
    void start(std::function<Error()> body);

    /**
     * On the program's thread: hooks the process up. Its output is kept
     * (takeOutput), frames `directX` shows are kept and paced (if given),
     * and the input waiting is taken at each frame, whenever the program
     * finds no message and before it's suspended. With `joysticks`, the
     * joystick events move its first joystick.
     */
    [[nodiscard]] Hosting host(Win32Process &process, Cpu &cpu, DirectX *directX = nullptr,
                               Joysticks *joysticks = nullptr);
    /** On the program's thread: a frame drawn other than by DirectX; the input waiting is taken after it. */
    void show(Frame frame);
    /** On the program's thread: whether it was stopped by force, the close asked for not having ended it. */
    bool forced();
    /** Called on the program's thread each time the input is taken, before the events. */
    std::function<void()> beforeInput;
    /** Called on the program's thread when it finds no message, after the input's taken. */
    std::function<void()> afterIdle;

    /** Queues an input event; the program takes it at its next frame or when it finds no message. */
    void input(const Event &event);
    /** The newest frame shown; false, leaving `out` alone, if none was shown since last asked. */
    bool frame(Frame &out);
    /** Waits, at most `most`, for a frame not taken yet or for the program to stop; whether one came. */
    bool waitForFrame(std::chrono::milliseconds most);
    /** How many frames the program has shown so far. */
    uint64_t framesShown();
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise; empty if it was stopped by the player.
     */
    bool finished(bool &ended, std::string &error);
    /** What the program has written (its debug messages) since last asked, up to 1 MB. */
    std::string takeOutput();
    /**
     * Stops the program, its clock with it, at its next safe point
     * (`suspend`), or lets it go on: System::setPauseHandshake's.
     * @return Whether it stopped, or went on; a program not running counts as gone on, never as stopped.
     */
    bool pause(bool suspend);
    /**
     * The program's clock at `rate` of real time (System::gameSpeed), this
     * program's and the next hosted: Win32Process::setSpeed, with
     * Options::framesPerSecond's cap by as much. Any thread.
     */
    void setSpeed(double rate);

private:
    void presented(const DirectX::Frame &f);
    void drain(); // on the program's thread: applies the queued input
    void moveTo(const Event &ev, int left, int top);
    void releaseHeld();
    void stop(); // under _mutex, while hosted

    Options _options;
    FramePacer _pacer; // the program thread's
    std::thread _thread;
    std::mutex _mutex;
    std::condition_variable _frameReady;
    Win32Process *_process = nullptr; // while hosted
    Cpu *_cpu = nullptr;
    Joysticks *_joysticks = nullptr;
    double _speed = 1; // under _mutex
    std::deque<Event> _events;
    Frame _frame;
    uint64_t _frameNumber = 0;
    uint64_t _frameTaken = 0;
    bool _closing = false;
    bool _closeSent = false; // the program thread's
    bool _stopping = false;
    bool _forced = false;
    bool _exited = false; // the program called ExitProcess, as its Hosting ended
    bool _finished = false;
    bool _ended = false;
    std::string _error;
    std::string _output;
    // The program thread's: what the input has left held, and the
    // movement's fractions of a pixel not passed on yet.
    std::map<uint32_t, uint32_t> _heldKeys; // virtual key: scan code
    std::array<bool, 3> _heldButtons{};     // left, right, middle
    Joysticks::State _pad;
    float _pendingX = 0;
    float _pendingY = 0;
};

} // namespace reluva::x86
