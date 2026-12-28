// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/dos/bios.h"
#include "emulation/dos/dpmi16.h"
#include "emulation/dos/drives.h"
#include "emulation/dos/ems.h"
#include "emulation/dos/files.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/dos/kernel.h"
#include "emulation/dos/mouse.h"
#include "emulation/dos/xms.h"
#include "emulation/pc/board.h"
#include "emulation/pc/game_port.h"
#include "emulation/pc/sn76489.h"
#include "emulation/pc/sound_blaster.h"
#include "emulation/pc/ultrasound.h"
#include "emulation/pc/speaker.h"
#include "emulation/pc/tandy_video.h"
#include "emulation/pc/vga.h"
#include "emulation/x86/cpu16.h"

#include <cstdint>
#include <initializer_list>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::audio {
class OPLChip;
}

namespace reluva::dos {

/**
 * A PC running one real-mode DOS program (docs/common/dos/real-machine.md):
 * the 16-bit processor in real mode on the board's devices, DOS's kernel,
 * the BIOS at its vectors, the VGA, the mouse driver, the PC speaker and
 * a Sound Blaster, its drives the host's folders.
 */
class RealMachine {
public:
    /** The machine's video, and what comes with it. */
    enum class Video : uint8_t {
        kVga,   // a VGA, on an AT
        kTandy, // a Tandy 1000's video and its SN76489, the Tandy's model bytes
        kPcjr,  // the PCjr's, the same, its model byte
    };
    struct Settings {
        /** The processor's pace; 0 for the wall clock's. */
        uint64_t instructionsPerSecond = 0;
        /** At the wall clock, its instructions a second at most; 0 for as many as the host runs. */
        uint64_t speedLimit = 0;
        pc::Cmos::DateTime start{1991, 6, 1, 12, 0, 0};
        /** Each drive's folder on this machine, by its letter in capitals. */
        std::map<char, std::filesystem::path> drives;
        /** Where what the program writes goes; empty, to the drives' own folders. */
        std::filesystem::path writes;
        /** The program, whole, as DOS names it ("C:\GAME\GAME.EXE"), and its command line. */
        std::string program;
        std::string arguments;
        /** The environment's strings, "NAME=value". */
        std::vector<std::string> environment;
        /** The machine's sound card, BLASTER in the environment saying where; none, the speaker alone. */
        std::optional<pc::SoundBlaster::Settings> soundBlaster;
        /**
         * A Gravis UltraSound, ULTRASND in the environment saying where;
         * none, no UltraSound (docs/common/pc/ultrasound.md).
         */
        std::optional<pc::UltraSound::Settings> ultrasound;
        /**
         * ULTRADIR, the DOS folder of the player's own UltraSound
         * software, its patches in MIDI below it ("U:\\"); empty, none.
         */
        std::string ultradir;
        /** Joysticks on the game port at 201h, 0 to 2; 0, no game port. */
        int joysticks = 0;
        /** Extended memory for an XMS driver, in KiB; 0, no driver, and only the high memory area past 1 MB. */
        uint32_t xmsKiB = 0;
        /** Expanded memory for an EMS manager, in KiB (16K pages); 0, no manager. */
        uint32_t emsKiB = 0;
        /** A DPMI host for 16-bit programs (docs/common/dos/dpmi16.md); its memory past 1 MB is XMS's. */
        bool dpmi = false;
        Video video = Video::kVga;
    };

    /** Frames a second of takeSound()'s, stereo. */
    static constexpr int kSoundRate = pc::Speaker::kRate;
    static_assert(kSoundRate == pc::SoundBlaster::kOutputRate && kSoundRate == pc::Sn76489::kRate);
    /** The card's memory: past what real mode reaches, and past the extended memory. */
    static constexpr uint32_t kVgaBytes = 1u << 20;
    uint32_t vgaAddress() const { return kExtended + _settings.xmsKiB * 1024; }
    /** Where extended memory starts: past the high memory area. */
    static constexpr uint32_t kExtended = 0x110000;

    explicit RealMachine(const Settings &settings);
    ~RealMachine();
    RealMachine(const RealMachine &) = delete;
    RealMachine &operator=(const RealMachine &) = delete;

    /** Starts the machine and loads the program from its drive, ready to run. */
    Error load();
    /**
     * Runs for `cycles` of the machine's time; ends early when the program
     * has ended (`ended()`), or with a failure, the processor's.
     */
    Error run(uint64_t cycles);
    /**
     * Appends the machine's sound since the last call: the speaker's, and
     * the sound card's DSP and FM chip as its mixer sets them, stereo
     * frames at kSoundRate, interleaved. Up to a few seconds' worth is
     * kept, the oldest dropped.
     */
    void takeSound(std::vector<int16_t> &out);
    bool ended() const { return _kernel.exitCode().has_value(); }

    /** Why the machine can't be saved now, or empty if it can: before load(), or after the program's end. */
    std::string whyNotSaved() const;
    /**
     * The whole machine between runs, as a file's bytes for restore()
     * (docs/common/state.md): its memory, processor, devices and DOS's
     * services; the sound not yet taken with it.
     */
    Error save(std::vector<uint8_t> &out);
    /**
     * Puts back a machine save() made, on one made with the same settings
     * and just loaded (load()), the drives' folders where they are now.
     * Files the program had open are opened again. A failed restore leaves
     * the machine unusable: make another.
     */
    Error restore(std::span<const uint8_t> file);

    x86::Cpu16 &cpu() { return _cpu; }
    pc::Board &board() { return _board; }
    pc::Vga &vga() { return _vga; }
    /** The PCjr's or Tandy's video and sound chip; null on a VGA machine. */
    pc::TandyVideo *tandyVideo() { return _tandy.get(); }
    pc::Sn76489 *soundChip() { return _chip.get(); }
    /** What the screen shows now, the VGA's or the Tandy's, and the frames begun. */
    pc::Vga::Frame frame() const { return _tandy ? _tandy->frame() : _vga.frame(); }
    uint64_t frames() const { return _tandy ? _tandy->frames() : _vga.frames(); }
    Files &files() { return _files; }
    Interrupt21 &dos() { return _dos; }
    Kernel &kernel() { return _kernel; }
    Bios &bios() { return _bios; }
    Mouse &mouse() { return _mouse; }
    /** The sound card and its FM chip, from load(); null without one. */
    pc::SoundBlaster *soundBlaster() { return _soundBlaster.get(); }
    pc::UltraSound *ultrasound() { return _ultrasound.get(); }
    /** The game port, null without one. */
    pc::GamePort *gamePort() { return _gamePort.get(); }
    /** The XMS driver and the EMS manager, from load(); null when not asked for. */
    Xms *xms() { return _xms.get(); }
    Ems *ems() { return _ems.get(); }
    Dpmi16 *dpmi() { return _dpmi.get(); }

    /**
     * Called with what the program asked for that the machine hasn't: an
     * interrupt the BIOS doesn't serve (13h's disks, 14h's serial ports,
     * 17h's printers) with AX.
     */
    std::function<void(uint8_t vector, uint16_t ax)> onUnsupported;

private:
    void placeBios();
    void placeSoundBlaster();
    void placeUltraSound();
    void placeMemoryDrivers();
    void placeVideo();
    void makeSound();
    void writeRom(uint16_t offset, std::initializer_list<uint8_t> bytes);
    void sync(SavedState &s);
    std::string shape() const;

    Settings _settings;
    Drives _drives;
    x86::Cpu16 _cpu;
    pc::Board _board;
    Files _files;
    Interrupt21 _dos{_files};
    Kernel _kernel;
    Bios _bios;
    pc::Vga _vga;
    Mouse _mouse;
    pc::Speaker _speaker;
    std::unique_ptr<audio::OPLChip> _opl;
    std::unique_ptr<pc::SoundBlaster> _soundBlaster;
    std::unique_ptr<pc::UltraSound> _ultrasound;
    std::vector<int16_t> _ultrasoundMade; // stereo, not yet mixed
    std::unique_ptr<pc::GamePort> _gamePort;
    std::unique_ptr<pc::TandyVideo> _tandy;
    std::unique_ptr<pc::Sn76489> _chip;
    std::unique_ptr<Xms> _xms;
    std::unique_ptr<Ems> _ems;
    std::unique_ptr<Dpmi16> _dpmi;
    std::vector<int16_t> _speakerMade; // mono, not yet mixed
    std::vector<int16_t> _cardMade;    // stereo, not yet mixed
    std::vector<int16_t> _sound;       // mixed, not yet taken
    bool _loaded = false;
};

} // namespace reluva::dos
