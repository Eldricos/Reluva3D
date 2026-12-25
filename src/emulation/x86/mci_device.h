// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the parts of MCI share: its core, the same for 32- and 16-bit programs,
// and what each kind of program gives it.

#include "emulation/x86/mci.h"
#include "emulation/x86/sound_lines.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::x86::mci {

/** Commands. */
///@{
constexpr uint32_t kOpen = 0x803;
constexpr uint32_t kClose = 0x804;
constexpr uint32_t kPlay = 0x806;
constexpr uint32_t kSeek = 0x807;
constexpr uint32_t kStop = 0x808;
constexpr uint32_t kPause = 0x809;
constexpr uint32_t kInfo = 0x80a;
constexpr uint32_t kGetDevCaps = 0x80b;
constexpr uint32_t kSet = 0x80d;
constexpr uint32_t kStep = 0x80e;
constexpr uint32_t kSysInfo = 0x810;
constexpr uint32_t kStatus = 0x814;
constexpr uint32_t kCue = 0x830;
constexpr uint32_t kRealize = 0x840;
constexpr uint32_t kWindow = 0x841;
constexpr uint32_t kPut = 0x842;
constexpr uint32_t kWhere = 0x843;
constexpr uint32_t kUpdate = 0x854;
constexpr uint32_t kResume = 0x855;
constexpr uint32_t kSetAudio = 0x873;
///@}

/** Flags of every command, and of several. */
///@{
constexpr uint32_t kNotify = 0x1;
constexpr uint32_t kWait = 0x2;
constexpr uint32_t kFrom = 0x4;
constexpr uint32_t kTo = 0x8;
constexpr uint32_t kTrack = 0x10;
constexpr uint32_t kItem = 0x100; // MCI_STATUS's and MCI_GETDEVCAPS's
constexpr uint32_t kOpenShareable = 0x100;
constexpr uint32_t kOpenElement = 0x200;
constexpr uint32_t kOpenAlias = 0x400;
constexpr uint32_t kOpenElementId = 0x800;
constexpr uint32_t kOpenTypeId = 0x1000;
constexpr uint32_t kOpenType = 0x2000;
constexpr uint32_t kOpenStyle = 0x10000;
constexpr uint32_t kOpenParent = 0x20000;
constexpr uint32_t kSeekToStart = 0x100;
constexpr uint32_t kSeekToEnd = 0x200;
constexpr uint32_t kStatusStart = 0x200;
constexpr uint32_t kSetAudioFlag = 0x800;
constexpr uint32_t kSetVideoFlag = 0x1000;
constexpr uint32_t kSetTimeFormat = 0x400;
constexpr uint32_t kSetOn = 0x2000;
constexpr uint32_t kSetOff = 0x4000;
constexpr uint32_t kSetTempo = 0x10000;   // the sequencer's
constexpr uint32_t kSetSpeed = 0x20000;   // avivideo's
constexpr uint32_t kPlayRepeat = 0x10000; // avivideo's
constexpr uint32_t kStepReverse = 0x10000;
constexpr uint32_t kStepFrames = 0x20000;
constexpr uint32_t kRect = 0x10000;
constexpr uint32_t kRectSource = 0x20000;
constexpr uint32_t kRectDestination = 0x40000;
constexpr uint32_t kRectWindow = 0x200000;
constexpr uint32_t kRectMost = 0x400000;
constexpr uint32_t kWindowHandle = 0x10000;
constexpr uint32_t kWindowState = 0x40000;
constexpr uint32_t kWindowText = 0x80000;
constexpr uint32_t kAudioItem = 0x800000;
constexpr uint32_t kAudioValue = 0x1000000;
///@}

/** MCI_STATUS's items. */
///@{
constexpr uint32_t kLength = 1;
constexpr uint32_t kPosition = 2;
constexpr uint32_t kTracks = 3;
constexpr uint32_t kMode = 4;
constexpr uint32_t kMediaPresent = 5;
constexpr uint32_t kTimeFormat = 6;
constexpr uint32_t kReady = 7;
constexpr uint32_t kCurrentTrack = 8;
constexpr uint32_t kTrackType = 0x4001;     // a CD's
constexpr uint32_t kWaveFormatTag = 0x4001; // a sound's, up to kWaveBits
constexpr uint32_t kWaveChannels = 0x4002;
constexpr uint32_t kWaveRate = 0x4003;
constexpr uint32_t kWaveBytesPerSecond = 0x4004;
constexpr uint32_t kWaveAlignment = 0x4005;
constexpr uint32_t kWaveBits = 0x4006;
constexpr uint32_t kSequencerTempo = 0x4002;
constexpr uint32_t kSequencerPort = 0x4003;
constexpr uint32_t kSequencerDivision = 0x400a;
constexpr uint32_t kVideoWindow = 0x4001;
constexpr uint32_t kVideoSpeed = 0x4003;
constexpr uint32_t kVideoFrameRate = 0x400e;
constexpr uint32_t kVideoAudio = 0x4014;
constexpr uint32_t kVideoVolume = 0x4019;
///@}

/** What MCI_STATUS answers for a MIDI file in beats; SMPTE's 24, 25, 30 drop and 30 frames a second follow. */
constexpr uint32_t kDivisionPpqn = 1216;

/** What MCI_STATUS answers for a mode. */
///@{
constexpr uint32_t kNotReady = 524;
constexpr uint32_t kStopped = 525;
constexpr uint32_t kPlaying = 526;
constexpr uint32_t kPaused = 529;
///@}

/** Time formats. */
///@{
constexpr uint32_t kMilliseconds = 0;
constexpr uint32_t kHms = 1;
constexpr uint32_t kMsf = 2;
constexpr uint32_t kFrames = 3;
constexpr uint32_t kSmpte24 = 4; // hours, minutes, seconds and frames
constexpr uint32_t kSmpte25 = 5;
constexpr uint32_t kSmpte30 = 6;
constexpr uint32_t kSmpte30Drop = 7;
constexpr uint32_t kBytes = 8;
constexpr uint32_t kSamples = 9;
constexpr uint32_t kTmsf = 10;
constexpr uint32_t kSongPointer = 0x4001; // sixteenth notes
///@}

/** Kinds of device. */
///@{
constexpr uint32_t kCdAudio = 516;
constexpr uint32_t kDigitalVideo = 520;
constexpr uint32_t kWaveAudio = 522;
constexpr uint32_t kSequencer = 523;
///@}

/** Errors. */
///@{
constexpr uint32_t kErrDeviceId = 257;
constexpr uint32_t kErrKeyword = 259;
constexpr uint32_t kErrCommand = 261;
constexpr uint32_t kErrDeviceName = 263;
constexpr uint32_t kErrMemory = 264;
constexpr uint32_t kErrDeviceOpen = 265;
constexpr uint32_t kErrMissingCommand = 267;
constexpr uint32_t kErrOverflow = 268;
constexpr uint32_t kErrMissingString = 269;
constexpr uint32_t kErrInteger = 270;
constexpr uint32_t kErrMissingParameter = 273;
constexpr uint32_t kErrUnsupported = 274;
constexpr uint32_t kErrFileNotFound = 275;
constexpr uint32_t kErrNotReady = 276;
constexpr uint32_t kErrNoAll = 279;
constexpr uint32_t kErrExtension = 281;
constexpr uint32_t kErrRange = 282;
constexpr uint32_t kErrFlags = 284;
constexpr uint32_t kErrDuplicateAlias = 289;
constexpr uint32_t kErrConstant = 290;
constexpr uint32_t kErrShareable = 291;
constexpr uint32_t kErrMissingDevice = 292;
constexpr uint32_t kErrTimeFormat = 293;
constexpr uint32_t kErrQuote = 294;
constexpr uint32_t kErrInvalidFile = 296;
constexpr uint32_t kErrNullParameters = 297;
constexpr uint32_t kErrNotifyAutoOpen = 300;
constexpr uint32_t kErrIllegalAutoOpen = 303;
constexpr uint32_t kErrFileRequired = 304;
constexpr uint32_t kErrNoWindow = 346;
///@}
/** An error's text; null for one that isn't MCI's. */
const char *errorText(uint32_t error);
/** The kind of device a name ("waveaudio"), or a file's extension, is of; 0 for none. */
uint32_t typeOf(const std::string &name);

class Device;

/** What the files' devices play with. */
struct Sound {
    audio::Mixer *mixer = nullptr;          // none: silence, in the same time
    audio::MidiPlayer::MakeSynth makeSynth; // none: the FM one
    audio::Mixer *midiMixer = nullptr;      // the sequencer's own; none: `mixer`
    // What the sequencer plays on, in makeSynth's place, if given.
    std::shared_ptr<const audio::MidiInstruments> instruments = nullptr;
    std::shared_ptr<SoundLines> lines = nullptr; // the program's volumes; none: all of it is heard
    bool mp3 = false;                            // whether WAVE files and films' sound in MP3 are heard
};

/** What opening a file's device may need. */
struct OpenRequest {
    std::string file; // as the program named it
    std::filesystem::path path;
    std::optional<uint32_t> style; // for a movie's window
    uint32_t parent = 0;
};

/** The program MCI works for: its memory (by linear address, or far pointer), clock, windows and files. */
class Host {
public:
    Host() = default;
    virtual ~Host() = default;
    Host(const Host &) = delete;
    Host &operator=(const Host &) = delete;

    /** Its memory; what's out of range reads 0, and isn't written. */
    ///@{
    virtual bool valid(uint32_t at, uint32_t size) const = 0;
    virtual uint32_t read32(uint32_t at) const = 0;
    virtual void write8(uint32_t at, uint8_t v) = 0;
    virtual void write32(uint32_t at, uint32_t v) = 0;
    virtual std::string string(uint32_t at) const = 0;
    /** With its NUL, cut to `size` bytes; false if they aren't all there. */
    virtual bool writeString(uint32_t at, std::string_view text, uint32_t size) = 0;
    /** Memory of the program's for a while; 0 if there's none left. */
    virtual uint32_t allocate(uint32_t size) = 0;
    virtual void free(uint32_t at) = 0;
    ///@}
    /** The program's clock; only differences count. */
    virtual uint32_t milliseconds() const = 0;
    /** Posts a message to a window of the program's. */
    virtual void post(uint32_t window, uint32_t message, uint32_t word, uint32_t data) = 0;
    /** A file of the program's, by a path from its current folder; nothing if it isn't there. */
    virtual std::optional<std::filesystem::path> find(const std::string &file) const = 0;
    /** Waits until something is so, if the program can wait. */
    virtual void wait(const std::function<bool()> &until) = 0;
    /** A device was opened: State::update() may have something to do from now on. */
    virtual void deviceOpened() {}
    /** Whether there's a device of a kind. */
    virtual bool offers(uint32_t type) const { return type == kWaveAudio || type == kSequencer; }
    /** Opens a device that's the program's kind's own, which it offers. */
    ///@{
    virtual std::shared_ptr<Device> openCd() { return nullptr; }
    virtual uint32_t openMovie(const OpenRequest &, std::vector<uint8_t> &&, std::shared_ptr<Device> &) {
        return kErrDeviceName;
    }
    ///@}
};

/** A device as opened, behind one of the program's device numbers or more. */
class Device {
public:
    virtual ~Device() = default;
    /** Its kind: kCdAudio and the like. */
    virtual uint32_t type() const = 0;
    /** Does a command, given its flags and the address of its parameters; an error, or 0. Not opening or closing. */
    virtual uint32_t command(uint32_t message, uint32_t flags, uint32_t parameters) = 0;
    /** Playing, stopped and so on by the clock now, as MCI_STATUS gives it. */
    virtual uint32_t mode() = 0;
    /** Where a play now going on is to end, in milliseconds. */
    virtual double end() const { return 0; }
    /** One of the program's volumes (Sound::lines) has changed. */
    virtual void volumeChanged() {}
    /** Whether there's something new to show, and showing it. */
    ///@{
    virtual bool pictureDue() { return false; }
    virtual void showPicture() {}
    /** Shows it again if `window` is one it made, which has been uncovered. */
    virtual void uncovered(uint32_t window) { (void)window; }
    ///@}
};

/** Opens a file on a device of a kind; an error, or 0. */
uint32_t openMedia(Host &host, const Sound &sound, uint32_t type, const OpenRequest &request,
                   std::shared_ptr<Device> &out);
/** WINMM's name for the procedure of the windows movies get. */
constexpr const char *kMovieWindowProc = "ReluvaMovieProc";
/** Opens a movie, with a window for it, for a 32-bit program; an error, or 0. */
uint32_t openMovie(Host &host, Win32Process &process, const Sound &sound, const OpenRequest &request,
                   std::vector<uint8_t> bytes, std::shared_ptr<Device> &out);

/** The devices open, and the program's calls about them. */
class State {
public:
    /** For that program; `host` has to outlive this. */
    State(Host &host, Sound sound) : _host(host), _sound(std::move(sound)) {}

    /** The program's ways in. */
    ///@{
    uint32_t command(uint32_t id, uint32_t message, uint32_t flags, uint32_t parameters);
    uint32_t string(const std::string &text, uint32_t out, uint32_t outSize, uint32_t window);
    /** The number of a device by its name, in any case; 0 for none. */
    uint32_t numberOf(const std::string &name) const;
    ///@}
    /** Whether update() has anything to do. */
    bool due() const;
    /** Shows what's to be shown, and tells of what has ended. */
    void update();
    /** Whether update() may have something to do later: a window waits to be told, or a file to be closed. */
    bool isExpecting() const;
    /** A movie's own window has to be drawn again. */
    void uncovered(uint32_t window);
    /** Has what plays heard at the volumes there are now. */
    void volumeChanged();

private:
    // A device's number, and what the program is waiting to be told about it.
    struct Entry {
        std::shared_ptr<Device> device;
        std::string name; // an alias, or what it was opened as; its case means nothing
        bool shareable = false;
        bool closeAtEnd = false; // opened by a play command alone
        uint32_t notify = 0;     // the window to tell when it has played; 0: none
    };

    // MCI_OPEN; it writes the number.
    uint32_t open(uint32_t flags, uint32_t parameters);
    // Closes a device's number, telling a window waiting for it.
    void close(uint32_t id);
    // Ends what a window waits for, telling it how: MCI_NOTIFY_ABORTED and the like.
    void tell(uint32_t id, Entry &entry, uint32_t how);
    uint32_t systemInfo(uint32_t id, uint32_t flags, uint32_t parameters) const;
    uint32_t find(const std::string &name) const;

    Host &_host;
    Sound _sound;
    std::map<uint32_t, Entry> _entries;
};

} // namespace reluva::x86::mci
