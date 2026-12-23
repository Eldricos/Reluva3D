// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What mci.cpp, mci_command.cpp and mci_media.cpp share: Mci's own.

#include "emulation/x86/mci.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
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
constexpr uint32_t kErrFileRequired = 304;
constexpr uint32_t kErrNoWindow = 346;
///@}
/** An error's text; null for one that isn't MCI's. */
const char *errorText(uint32_t error);

/** A device as opened, behind one of the program's device numbers or more. */
class Device {
public:
    virtual ~Device() = default;
    /** Its kind: kCdAudio and the like. */
    virtual uint32_t type() const = 0;
    /** Does a command, given its flags and the address of its parameters; an error, or 0. Not opening or closing. */
    virtual uint32_t command(Cpu &c, uint32_t message, uint32_t flags, uint32_t parameters) = 0;
    /** Playing, stopped and so on by the clock now, as MCI_STATUS gives it. */
    virtual uint32_t mode() = 0;
    /** Whether there's something new to show, and showing it. */
    ///@{
    virtual bool pictureDue() { return false; }
    virtual void showPicture() {}
    ///@}
};

/** What opening a file's device may need. */
struct OpenRequest {
    std::string file; // as the program named it
    std::filesystem::path path;
    std::optional<uint32_t> style; // for a movie's window
    uint32_t parent = 0;
};
/** Opens a file on a device of a kind; an error, or 0. */
uint32_t openMedia(Win32Process &process, Cpu &c, const Mci::Options &options, uint32_t type,
                   const OpenRequest &request, std::shared_ptr<Device> &out);

} // namespace reluva::x86::mci

namespace reluva::x86 {

/** The devices open, and the program's calls about them. */
struct Mci::State {
    /** For that process. */
    State(Win32Process &owner, Options with);

    /** A device's number, and what the program is waiting to be told about it. */
    struct Entry {
        std::shared_ptr<mci::Device> device;
        std::string name; // an alias, or what it was opened as; in lower case
        bool shareable = false;
        bool closeAtEnd = false; // opened by a play command alone
        uint32_t notify = 0;     // the window to tell when it has played; 0: none
    };

    /** The two ways in. */
    ///@{
    uint32_t command(Cpu &c, uint32_t id, uint32_t message, uint32_t flags, uint32_t parameters);
    uint32_t string(Cpu &c, const std::string &text, uint32_t out, uint32_t outSize, uint32_t window);
    ///@}
    /** MCI_OPEN; it writes the number. */
    uint32_t open(Cpu &c, uint32_t flags, uint32_t parameters);
    /** Closes a device's number, telling a window waiting for it. */
    void close(uint32_t id);
    /** Ends what a window waits for, telling it how: MCI_NOTIFY_ABORTED and the like. */
    void tell(uint32_t id, Entry &entry, uint32_t how);
    /** MCI_SYSINFO. */
    uint32_t systemInfo(Cpu &c, uint32_t id, uint32_t flags, uint32_t parameters) const;
    /** The number of a device by its name; 0 for none. */
    uint32_t find(const std::string &name) const;
    /** Whether update() has anything to do. */
    bool due() const;
    /** What Mci::update does. */
    void update();
    /** Starts the thread that calls it, where there can be one. */
    void startWorker();

    Win32Process &process;
    Options options;
    std::map<uint32_t, Entry> entries;
    bool working = false;
};

} // namespace reluva::x86
