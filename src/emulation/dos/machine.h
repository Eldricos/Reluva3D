// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/dos/bios.h"
#include "emulation/dos/dpmi.h"
#include "emulation/dos/files.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/dos/mouse.h"
#include "emulation/dos/mscdex.h"
#include "emulation/pc/board.h"
#include "emulation/pc/game_port.h"
#include "emulation/pc/mpu401.h"
#include "emulation/pc/sound_blaster.h"
#include "emulation/pc/vga.h"
#include "emulation/x86/cpu.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reluva::audio {
class GeneralMidiSynth;
class MidiInstruments;
class OPLChip;
} // namespace reluva::audio

namespace reluva::dos {

/**
 * A PC running one 32-bit DOS program as DOS/4GW would
 * (docs/common/dos/machine.md): the program's LE image loaded and its
 * fixups applied, a PSP and environment, the DPMI host, DOS, the BIOS,
 * the board's devices, the VGA and a Sound Blaster, its drives the host's folders. It
 * stands in for the extender: the program's own stub and DOS4GW.EXE
 * aren't run.
 */
class Machine {
public:
    struct Settings {
        uint32_t memoryBytes = 32u << 20;
        /** The processor's pace; 0 for the wall clock's. */
        uint64_t instructionsPerSecond = 0;
        /** At the wall clock, its instructions a second at most; 0 for as many as the host runs. */
        uint64_t speedLimit = 0;
        pc::Cmos::DateTime start{1996, 6, 1, 12, 0, 0};
        /** Each drive's folder on this machine, by its letter in capitals. */
        std::map<char, std::filesystem::path> drives;
        /** Which of them are CDs, for MSCDEX. */
        std::string cdDrives;
        /** The discs in them, by letter: a cue sheet or an .iso, for MSCDEX's sectors and audio. */
        std::map<char, std::filesystem::path> discs;
        /** For a CD drive with no image: its disc's volume label, the files its folder's (Mscdex::insertVolume). */
        std::map<char, std::string> labels;
        /** Where what the program writes goes; empty, to the drives' own folders. */
        std::filesystem::path writes;
        /** The program, whole, as DOS names it ("C:\FABLE\FABLE.EXE"), and the folder it starts in. */
        std::string program;
        std::string arguments;
        /** The environment's strings, "NAME=value". */
        std::vector<std::string> environment;
        /** The machine's sound card, BLASTER in the environment saying where; none, a silent machine. */
        std::optional<pc::SoundBlaster::Settings> soundBlaster;
        /** The machine's MPU-401, its MIDI played on `midiInstruments`; none, no MIDI. */
        std::optional<pc::Mpu401::Settings> mpu401;
        /** Null for Reluva's own General MIDI set. */
        std::shared_ptr<const audio::MidiInstruments> midiInstruments;
        /** Joysticks on the game port at 201h, 0 to 2; 0, no game port. */
        int joysticks = 0;
    };

    /** Frames a second of takeSound()'s, stereo. */
    static constexpr int kSoundRate = pc::SoundBlaster::kOutputRate;

    explicit Machine(const Settings &settings);
    ~Machine();
    Machine(const Machine &) = delete;
    Machine &operator=(const Machine &) = delete;

    /** Loads the program from its drive, ready to run. */
    Error load();
    /**
     * Runs for `cycles` of the machine's time; ends early when the program
     * has ended (`ended()`), or with a failure, the processor's.
     */
    Error run(uint64_t cycles);
    /**
     * Appends the machine's sound since the last call: the sound card's
     * DSP and FM chip, mixed as its mixer sets them, and the MPU-401's
     * MIDI as the synthesizer plays it, each message at its time: stereo frames at
     * kSoundRate, interleaved, as much as the machine's time has made.
     * What isn't taken is kept, up to a few seconds' worth, the oldest
     * dropped.
     */
    void takeSound(std::vector<int16_t> &out);
    bool ended() const { return _dos.exitCode().has_value() || (_dpmi && _dpmi->terminatedBy().has_value()); }

    x86::Cpu &cpu() { return *_cpu; }
    pc::Board &board() { return _board; }
    pc::Vga &vga() { return _vga; }
    Files &files() { return _files; }
    Interrupt21 &dos() { return _dos; }
    Bios &bios() { return _bios; }
    /** The DPMI host, from load(). */
    Dpmi &dpmi() { return *_dpmi; }

    /** Other resident programs' services, asked after the machine's own: as Dpmi::resident. */
    std::function<bool(x86::Cpu &cpu, uint8_t vector, bool real)> resident;
    /** Sees every interrupt the host serves before anything does, to trace them. */
    std::function<void(x86::Cpu &cpu, uint8_t vector, bool real)> observe;
    Mscdex &mscdex() { return _mscdex; }
    Mouse &mouse() { return _mouse; }
    /** The sound card and its FM chip, from load(); null without one. */
    pc::SoundBlaster *soundBlaster() { return _soundBlaster.get(); }
    audio::OPLChip *opl() { return _opl.get(); }
    /** The game port, from load(); null without one. */
    pc::GamePort *gamePort() { return _gamePort.get(); }
    /** The MPU-401, from load(); null without one. */
    pc::Mpu401 *mpu401() { return _mpu401.get(); }

    /** Where the program's objects went, by number from 1 at [0]. */
    const std::vector<uint32_t> &objects() const { return _objects; }
    /** Where the card's memory is, past the memory DPMI gives out. */
    uint32_t vgaAddress() const { return _settings.memoryBytes - kVgaBytes; }

    static constexpr uint32_t kVgaBytes = 2u << 20;

private:
    std::optional<std::filesystem::path> mapPath(const std::string &path, bool forWriting) const;
    std::vector<std::filesystem::path> listedFolders(const std::string &path) const;
    void startProcess(uint32_t eip, uint32_t esp);
    bool residentInterrupt(x86::Cpu &cpu, uint8_t vector, bool real);
    void placeSoundBlaster();
    void placeMpu401();
    void makeSound();
    void addMidi(std::vector<int32_t> &mix, size_t frames);

    Settings _settings;
    std::unique_ptr<x86::Cpu> _cpu;
    pc::Board _board;
    Files _files;
    Interrupt21 _dos{_files};
    Bios _bios;
    std::optional<Dpmi> _dpmi; // made by load(), once the program's size sets its memory
    pc::Vga _vga;
    Mscdex _mscdex;
    Mouse _mouse;
    std::unique_ptr<audio::OPLChip> _opl;
    std::unique_ptr<pc::SoundBlaster> _soundBlaster;
    std::unique_ptr<pc::Mpu401> _mpu401;
    std::unique_ptr<pc::GamePort> _gamePort;
    std::unique_ptr<audio::GeneralMidiSynth> _midi;
    struct MidiEvent {
        uint64_t cycle;
        uint32_t message; // a channel message's; 0 for the exclusive one's
        std::vector<uint8_t> exclusive;
    };
    std::vector<MidiEvent> _midiEvents; // sent since the sound was last made
    uint64_t _soundFrames = 0;          // made since the machine started
    std::vector<int16_t> _sound;        // made, not yet taken
    std::vector<uint32_t> _objects;
};

} // namespace reluva::dos
