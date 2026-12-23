// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Mci's insides, shared by its commands (mci.cpp) and their text form
// (mci_string.cpp).

#pragma once

#include "audio/midi.h"
#include "audio/mixer.h"
#include "emulation/x86/avi_movie.h"
#include "emulation/x86/mci.h"
#include "emulation/x86/multimedia_device.h"
#include "emulation/x86/sound_lines.h"
#include "emulation/x86/win32.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

/** Numbers of mciapi.h and digitalv.h (Windows SDK). */
namespace mci {

/** Commands. */
enum : uint32_t {
    kOpen = 0x803,
    kClose = 0x804,
    kPlay = 0x806,
    kSeek = 0x807,
    kStop = 0x808,
    kPause = 0x809,
    kInfo = 0x80a,
    kGetDevCaps = 0x80b,
    kSet = 0x80d,
    kStep = 0x80e,
    kSysInfo = 0x810,
    kStatus = 0x814,
    kCue = 0x830,
    kRealize = 0x840,
    kWindow = 0x841,
    kPut = 0x842,
    kWhere = 0x843,
    kUpdate = 0x854,
    kResume = 0x855,
    kSetAudio = 0x873,
};

/** Commands' flags. */
enum : uint32_t {
    kNotify = 0x1,
    kWait = 0x2,
    kFrom = 0x4,
    kTo = 0x8,
    kTrack = 0x10,
    kOpenShareable = 0x100,
    kOpenElement = 0x200,
    kOpenAlias = 0x400,
    kOpenTypeId = 0x1000,
    kOpenType = 0x2000,
    kOpenStyle = 0x10000,
    kOpenParent = 0x20000,
    kItem = 0x100, // MCI_STATUS_ITEM and MCI_GETDEVCAPS_ITEM
    kStatusStart = 0x200,
    kSeekToStart = 0x100,
    kSeekToEnd = 0x200,
    kSetDoorOpen = 0x100,
    kSetDoorClosed = 0x200,
    kSetTimeFormat = 0x400,
    kSetAudioChannel = 0x800, // MCI_SET_AUDIO
    kSetVideo = 0x1000,
    kSetOn = 0x2000,
    kSetOff = 0x4000,
    kInfoProduct = 0x100,
    kInfoFile = 0x200,
    kSysInfoQuantity = 0x100,
    kSysInfoOpen = 0x200,
    kSysInfoName = 0x400,
    kPlayRepeat = 0x10000,
    kPlayReverse = 0x20000,
    kRect = 0x10000,
    kSource = 0x20000,
    kDestination = 0x40000,
    kOwnWindow = 0x200000, // MCI_DGV_PUT_WINDOW and MCI_DGV_WHERE_WINDOW
    kWindowHandle = 0x10000,
    kWindowState = 0x40000,
    kWindowText = 0x80000,
    kStepReverse = 0x10000,
    kStepFrames = 0x20000,
    kAudioItem = 0x800000, // MCI_DGV_SETAUDIO_ITEM and _VALUE
    kAudioValue = 0x1000000,
};

/** What MCI_STATUS is asked for; those from 0x4001 are the kind of device's own. */
enum : uint32_t {
    kItemLength = 1,
    kItemPosition = 2,
    kItemTracks = 3,
    kItemMode = 4,
    kItemMediaPresent = 5,
    kItemTimeFormat = 6,
    kItemReady = 7,
    kItemCurrentTrack = 8,
    kItemTrackType = 0x4001,
    kWaveFormatTag = 0x4001,
    kWaveChannels = 0x4002,
    kWaveSamplesPerSecond = 0x4003,
    kWaveBytesPerSecond = 0x4004,
    kWaveBlockAlign = 0x4005,
    kWaveBitsPerSample = 0x4006,
    kSequenceTempo = 0x4002,
    kSequencePort = 0x4003,
    kSequenceDivision = 0x400a,
    kMovieWindow = 0x4001,
    kMovieFrameRate = 0x400e,
    kMovieVolume = 0x4019,
};

/** Modes, which MCI_STATUS answers with. */
enum : uint32_t { kModeNotReady = 524, kModeStop = 525, kModePlay = 526, kModePause = 529 };

/** Time formats. */
enum : uint32_t {
    kMilliseconds = 0,
    kHms = 1,
    kMsf = 2,
    kFrames = 3,
    kSmpte24 = 4,
    kSmpte25 = 5,
    kSmpte30 = 6,
    kSmpte30Drop = 7,
    kBytes = 8,
    kSamples = 9,
    kTmsf = 10,
    kSongPointer = 0x4001,
};

/** Kinds of device. */
enum : uint32_t { kCdAudio = 516, kDigitalVideo = 520, kWaveAudio = 522, kSequencer = 523 };

/** Errors. */
enum : uint32_t {
    kOk = 0,
    kInvalidDeviceId = 257,
    kUnrecognizedKeyword = 259,
    kUnrecognizedCommand = 261,
    kInvalidDeviceName = 263,
    kDeviceOpen = 265,
    kMissingCommand = 267,
    kMissingString = 269,
    kBadInteger = 270,
    kMissingParameter = 273,
    kUnsupported = 274,
    kFileNotFound = 275,
    kDeviceNotReady = 276,
    kExtensionNotFound = 281,
    kOutOfRange = 282,
    kDuplicateAlias = 289,
    kBadTimeFormat = 293,
    kInvalidFile = 296,
    kNullParameters = 297,
    kNotifyOnAutoOpen = 300,
    kIllegalForAutoOpen = 303,
    kNoWaveDevice = 326, // MCIERR_WAVE_OUTPUTSUNSUITABLE
    kNoMidiDevice = 343, // MCIERR_SEQ_NOMIDIPRESENT
};

/** Every device, as the ID commands are sent to. */
constexpr uint32_t kAll = 0xffffffff;

} // namespace mci

struct Mci::State {
    /** An open device. */
    struct Device {
        uint32_t id = 0;
        uint32_t kind = 0;   // mci::kCdAudio and the others
        std::string alias;   // what commands call it: the one given, or its file's name, or its kind's
        std::string element; // its file, as the program named it
        uint32_t timeFormat = mci::kMilliseconds;
        bool autoOpened = false; // by a command to a file not open: closed when it's done

        // Where it is, in milliseconds: at `at` when it isn't playing, else
        // `at` when the process's clock was `startedAt`, until `to`.
        double at = 0;
        double to = 0;
        double startedAt = 0;
        bool playing = false;
        bool paused = false;
        bool repeats = false;
        audio::Mixer *mixer = nullptr;
        audio::SoundHandle output = audio::kNoSound;
        int volume = 1000; // of 1000
        bool audible = true;
        // The window a play tells how it ended; 0 for none.
        uint32_t notifies = 0;

        // What it plays: one of these, but for the CD.
        std::shared_ptr<const audio::Sound> wave;
        std::shared_ptr<const audio::MidiSequence> sequence;
        std::unique_ptr<AviMovie> movie;

        // A movie's window, one it made or the program's, and where in it.
        uint32_t window = 0;
        uint32_t ownWindow = 0;
        std::optional<std::array<int, 4>> destination;

        double length() const;
    };
    using DevicePtr = std::shared_ptr<Device>;

    Win32Process &process;
    Machine machine;
    std::shared_ptr<SoundLines> lines;
    std::map<uint32_t, DevicePtr> devices;
    DeviceMessages thread; // draws movies and ends plays as time passes

    State(Win32Process &p, Machine m, std::shared_ptr<SoundLines> l);

    /** Does an mciSendCommandA: its result. */
    uint32_t command(Cpu &c, uint32_t id, uint32_t message, uint32_t flags, uint32_t parms);
    /** The open device a name is of: its alias; null if there's none. */
    DevicePtr find(const std::string &name) const;
    /** The kind of device a name ("waveaudio") or a file's extension is of; 0 if none. */
    ///@{
    static uint32_t kindNamed(const std::string &name);
    static uint32_t kindOfFile(const std::string &file);
    static const char *kindName(uint32_t kind);
    ///@}

    /** Does an mciSendStringA (mci_string.cpp): its result, and what it answers in `answer`. */
    uint32_t text(Cpu &c, const std::string &line, uint32_t window, std::string &answer);

    /** What an error means; null for one there isn't. */
    static const char *errorText(uint32_t error);
    /** Draws the movie whose own window it is again. */
    void repaint(uint32_t window) const;
    /** Closes a device, whatever it's doing. */
    void close(Cpu &c, Device &d);

private:
    double now() const { return process.milliseconds ? process.milliseconds() : 0; }
    double position(const Device &d) const;
    bool ended(const Device &d) const;
    bool due(const Device &d) const;
    void update(Cpu &c, const DevicePtr &d);
    void notify(Device &d, uint32_t how);

    uint32_t open(Cpu &c, uint32_t flags, uint32_t parms);
    uint32_t load(Device &d) const;
    void makeWindow(Cpu &c, Device &d, uint32_t style, uint32_t parent) const;
    uint32_t play(Cpu &c, const DevicePtr &d, uint32_t flags, uint32_t parms);
    void start(Cpu &c, Device &d, double from, double to);
    void stop(Device &d);
    static void silence(Device &d);
    void applyVolume(const Device &d) const;
    void showMovie(Device &d, bool always) const;
    uint32_t commandMedia(Cpu &c, const DevicePtr &d, uint32_t message, uint32_t flags, uint32_t parms);
    uint32_t commandMovie(Cpu &c, Device &d, uint32_t message, uint32_t flags, uint32_t parms) const;
    uint32_t seek(Cpu &c, Device &d, uint32_t flags, uint32_t parms);
    uint32_t set(Cpu &c, Device &d, uint32_t flags, uint32_t parms) const;
    uint32_t status(Cpu &c, Device &d, uint32_t flags, uint32_t parms) const;
    static std::optional<uint32_t> ownStatus(const Device &d, uint32_t item, double ms);
    uint32_t capability(Cpu &c, const Device &d, uint32_t flags, uint32_t parms) const;
    uint32_t info(Cpu &c, const Device &d, uint32_t flags, uint32_t parms) const;
    uint32_t systemInfo(Cpu &c, uint32_t id, uint32_t flags, uint32_t parms) const;
    static bool takesFormat(const Device &d, uint32_t format);
    static uint32_t toUnits(const Device &d, double ms);
    static double fromUnits(const Device &d, uint32_t value);
    uint32_t callUser(Cpu &c, const char *name, const std::vector<uint32_t> &arguments) const;
};

} // namespace reluva::x86
