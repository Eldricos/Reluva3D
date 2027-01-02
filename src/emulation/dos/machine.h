// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_setup.h"
#include "common/types.h"
#include "emulation/dos/bios.h"
#include "emulation/dos/dpmi.h"
#include "emulation/dos/drives.h"
#include "emulation/dos/files.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/dos/ipx.h"
#include "emulation/dos/module_loader.h"
#include "emulation/dos/mouse.h"
#include "emulation/dos/mscdex.h"
#include "emulation/dos/pharlap.h"
#include "emulation/pc/board.h"
#include "emulation/pc/game_port.h"
#include "emulation/pc/mpu401.h"
#include "emulation/pc/sound_blaster.h"
#include "emulation/pc/ultrasound.h"
#include "emulation/pc/uart.h"
#include "emulation/pc/vga.h"
#include "emulation/x86/cpu.h"
#include "graphics/glide/pipeline.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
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

namespace reluva {
struct CoffImage;
struct P3Image;
struct LeImage;
} // namespace reluva

namespace reluva::x86 {
class Arena;
} // namespace reluva::x86
namespace reluva::glide {
class Glide2Dll;
} // namespace reluva::glide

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
        /**
         * The discs in them, by letter: a cue sheet or an .iso, for MSCDEX's
         * sectors and audio, and for the drive's files where `drives` has
         * no folder for it (docs/common/disc-drive.md).
         */
        std::map<char, std::filesystem::path> discs;
        /** Where a disc's files are laid out, a folder for each drive; empty, `writes`/discs, or none without `writes`. */
        std::filesystem::path discCache;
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
        /** The machine's MPU-401, its MIDI played on `midiInstruments`; none, no MIDI. */
        std::optional<pc::Mpu401::Settings> mpu401;
        /** Null for Reluva's own General MIDI set. */
        std::shared_ptr<const audio::MidiInstruments> midiInstruments;
        /**
         * A Voodoo, serving the Glide 2 a program imports from GLIDE2X
         * (docs/common/dos/glide.md), its memory kGlideBytes below the
         * VGA's; none, a program that imports it doesn't load.
         */
        std::optional<glide::Board> glide;
        /** Joysticks on the game port at 201h, 0 to 2; 0, no game port. */
        int joysticks = 0;
        /** The network IPX and the serial ports' cables use; none, neither is there. */
        std::shared_ptr<net::Sockets> sockets;
        /** IPX over UDP on `sockets`, which 2Fh's 7A00h finds ([ipx](docs/common/dos/ipx.md)). */
        bool ipx = false;
        /**
         * COM1's and COM2's null-modem cables over TCP on `sockets`,
         * "listen:port" or "host:port"; empty, no port.
         */
        std::array<std::string, 2> serial;
        /** This machine's address, for copies on one machine (127.0.0.2...); 0 its name's. */
        uint32_t netAddress = 0;
        /** Where IPX's broadcasts go instead of 255.255.255.255; empty, there. */
        std::vector<uint32_t> broadcastTo;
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

    /**
     * Why the machine can't be saved now, or empty if it can: on the
     * network, before load(), after the program's end, or while a
     * callback's procedure runs, whose end is the host's C++.
     */
    std::string whyNotSaved() const;
    /**
     * The whole machine between runs, as a file's bytes for restore()
     * (docs/common/state.md): its memory, processor, devices, DOS's
     * services and the programs running; the sound not yet taken with it.
     */
    Error save(std::vector<uint8_t> &out);
    /**
     * Puts back a machine save() made, on one made with the same settings
     * and just loaded (load()): the program and cards the same, the
     * drives' folders where they are now. Files the program had open are
     * opened again; the synthesizer is told each channel's programs and
     * controllers again, its held notes lost. A failed restore leaves the
     * machine unusable: make another.
     */
    Error restore(std::span<const uint8_t> file);
    /** Whether a file is a machine save() made, whole and of this layout, without a machine to put it in. */
    static Error checkSaved(std::span<const uint8_t> file);
    bool ended() const { return _dos.exitCode().has_value() || (_dpmi && _dpmi->terminatedBy().has_value()); }

    x86::Cpu &cpu() { return *_cpu; }
    pc::Board &board() { return _board; }
    pc::Vga &vga() { return _vga; }
    /**
     * What the monitor shows: the Voodoo's front buffer while Glide has
     * the screen (from grSstWinOpen to grSstWinClose), as a direct-colour
     * frame; the VGA's otherwise.
     */
    pc::Vga::Frame frame();
    /** The Glide 2 programs import, with Settings::glide, from load(); else null. */
    glide::Glide2Dll *glide() { return _glide.get(); }
    // Lines for a log: each Glide function not stood in for, the first time.
    std::function<void(const std::string &line)> log;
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
    pc::UltraSound *ultrasound() { return _ultrasound.get(); }
    audio::OPLChip *opl() { return _opl.get(); }
    /** The game port, from load(); null without one. */
    pc::GamePort *gamePort() { return _gamePort.get(); }
    /** The MPU-401, from load(); null without one. */
    pc::Mpu401 *mpu401() { return _mpu401.get(); }
    /** IPX, when Settings::ipx; else null. */
    Ipx *ipx() { return _ipx.get(); }
    /** COM1 (0) or COM2 (1), when it has a cable; else null. */
    pc::Uart *serialPort(int port) { return _uarts[size_t(port)].get(); }

    /** Where the program's objects went, by number from 1 at [0]: the child's while one runs. */
    const std::vector<uint32_t> &objects() const { return _process.objects; }
    /**
     * What the last program an exception ended was doing then: the
     * exception, where in its objects, its registers, code and stack;
     * empty if none has.
     */
    const std::string &crashReport() const { return _crashReport; }
    /** Programs running: 1, and one more for each child an EXEC started. */
    size_t programs() const { return _parents.size() + 1; }
    /** Where the card's memory is, past the memory DPMI gives out. */
    uint32_t vgaAddress() const { return _settings.memoryBytes - kVgaBytes; }

    static constexpr uint32_t kVgaBytes = 2u << 20;
    // Glide's copies of the linear frame buffer and its other blocks: two
    // locks of 1024x768 at 32 bits fit, the largest the boards show.
    static constexpr uint32_t kGlideBytes = 8u << 20;

private:
    struct Started {
        uint16_t psp = 0;              // its selector
        uint16_t environmentBytes = 0; // its strings, the program's path among them
    };
    Started startProcess(uint32_t eip, uint32_t esp, uint32_t environmentAt, uint32_t pspAt);
    Error layOutDiscs();
    Error startCoff(const std::vector<uint8_t> &bytes, const CoffImage &image);
    Error startP3(const std::vector<uint8_t> &bytes, const P3Image &image);
    void writeFileTables();
    static uint32_t imageBytes(const LeImage &image);
    // Where the memory DPMI gives out ends: at the VGA's, or Glide's.
    uint32_t memoryEnd() const { return vgaAddress() - (_settings.glide ? kGlideBytes : 0); }
    void placeGlide();
    Error placeModuleLoader();
    std::optional<uint32_t> importGlide(const std::string &module, const std::string &name);
    bool startsIn(const LeImage &image) const;
    Error place(const std::vector<uint8_t> &bytes, const LeImage &image, uint32_t at);
    int exec(x86::Cpu &cpu, const Interrupt21::Exec &e);
    void startChild();
    void endChild(x86::Cpu &cpu, uint16_t returned);
    void report(x86::Cpu &cpu, uint8_t number, uint32_t eip, uint16_t cs, uint32_t esp, uint16_t ss, uint32_t eflags,
                const std::string &why);
    bool residentInterrupt(x86::Cpu &cpu, uint8_t vector, bool real);
    void placeSoundBlaster();
    void placeUltraSound();
    static Dpmi::RealRegisters mouseRegisters(const Mouse::Event &event);
    void callRealMode(uint16_t segment, uint16_t offset, const Dpmi::RealRegisters &registers,
                      const std::function<void()> &later);
    void placeMpu401();
    void placeNetwork();
    void makeSound();
    void addMidi(std::vector<int32_t> &mix, size_t frames);
    void sync(SavedState &s);
    std::string shape() const; // the settings a saved machine must have been made with

    Settings _settings;
    Drives _drives;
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
    std::unique_ptr<pc::UltraSound> _ultrasound;
    std::vector<int16_t> _ultrasoundMade; // stereo, not yet mixed
    std::unique_ptr<pc::Mpu401> _mpu401;
    std::unique_ptr<Ipx> _ipx;
    std::array<std::unique_ptr<net::StreamLink>, 2> _links; // before the ports that use them
    std::array<std::unique_ptr<pc::Uart>, 2> _uarts;
    std::unique_ptr<pc::GamePort> _gamePort;
    std::unique_ptr<audio::GeneralMidiSynth> _midi;
    std::unique_ptr<x86::Arena> _glideMemory;
    std::unique_ptr<glide::Glide2Dll> _glide;
    std::unique_ptr<ModuleLoader> _modules; // with the Voodoo, for a program that loads GLIDE2X itself
    std::unique_ptr<PharLap> _pharLap;      // for a Phar Lap program, its extender's calls
    Surface _glidePicture;
    pc::Vga::Frame _glideFrame; // the front buffer as frame() last gave it
    bool _glideChanged = true;  // swapped or drawn into since
    struct MidiEvent {
        uint64_t cycle;
        uint32_t message; // a channel message's; 0 for the exclusive one's
        std::vector<uint8_t> exclusive;
    };
    std::vector<MidiEvent> _midiEvents; // sent since the sound was last made
    audio::MidiSetup _midiSetup;        // what the synthesizer has been told that lasts
    uint64_t _soundFrames = 0;          // made since the machine started
    std::vector<int16_t> _sound;        // made, not yet taken
    // A program running: its name, tail, environment and objects.
    struct Process {
        std::string program;
        std::string tail;
        std::vector<std::string> environment;
        std::vector<uint32_t> objects;
        std::vector<uint32_t> sizes;
        uint32_t psp = 0; // linear
    };
    // A program waiting for its child: as it was when the child started.
    struct Parent {
        Process process;
        std::array<uint32_t, 8> reg{};
        std::array<uint16_t, 6> sreg{};
        std::array<uint32_t, 6> bases{};
        uint32_t eip = 0;
        uint32_t eflags = 0;
        Dpmi::Client client;
        Interrupt21::Address dta;
        std::vector<int> handles;
        std::string folder;
    };
    // A child EXEC loaded, to start at the processor's yield.
    struct Start {
        uint32_t eip = 0;
        uint32_t esp = 0;
        uint32_t dos = 0; // its environment, then its PSP
    };
    Process _process;
    std::vector<Parent> _parents;
    std::optional<Start> _starting;
    std::optional<uint16_t> _ending; // a child's 4Ch, to end at the yield
    std::string _crashReport;
};

} // namespace reluva::dos
