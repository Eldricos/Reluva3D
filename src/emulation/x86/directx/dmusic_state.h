// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/directmusic.h"
#include "audio/dls.h"
#include "audio/general_midi.h"
#include "audio/mixer.h"
#include "emulation/x86/com.h"
#include "emulation/x86/com_values.h"
#include "emulation/x86/directx/dmusic.h"

#include <array>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// What DirectMusic's source files share: its objects, and the interfaces
// programs call them through.

namespace reluva::x86::dmusic {

/** The classes' identifiers (dmusicc.h, dmusici.h, dmplugin.h). */
///@{
constexpr const char *kClsidDirectMusic = "{636b9f10-0c7d-11d1-95b2-0020afdc7421}";
constexpr const char *kClsidPerformance = "{d2ac2881-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kClsidSegment = "{d2ac2882-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kClsidSegmentState = "{d2ac2883-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kClsidGraph = "{d2ac2884-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kClsidStyle = "{d2ac288a-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kClsidChordMap = "{d2ac288f-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kClsidComposer = "{d2ac2890-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kClsidLoader = "{d2ac2892-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kClsidBand = "{79ba9e00-b6ee-11d1-86be-00c04fbf8fef}";
constexpr const char *kClsidCollection = "{480ff4b0-28b2-11d1-bef7-00c04fbf8fef}";
constexpr const char *kClsidSynth = "{58c2b4d0-46e7-11d1-89ac-00a0c9054129}";
constexpr const char *kAllTypes = "{d2ac2893-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kDefaultCollection = "{f17e8673-c3b4-11d1-870b-00600893b1bd}";
constexpr const char *kNullGuid = "{00000000-0000-0000-0000-000000000000}";
///@}

/** DirectMusic's HRESULTs (dmerror.h). */
///@{
constexpr uint32_t kTypeUnsupported = 0x88781164;
constexpr uint32_t kStringTruncated = 0x08781210;
constexpr uint32_t kLastTool = 0x08781211;
constexpr uint32_t kInsufficientBuffer = 0x88781104;
constexpr uint32_t kInvalidPatch = 0x88781114;
constexpr uint32_t kChunkNotFound = 0x88781117;
constexpr uint32_t kNotDownloaded = 0x88781120;
constexpr uint32_t kSetUnsupported = 0x88781123;
constexpr uint32_t kGetUnsupported = 0x88781124;
constexpr uint32_t kBufferEmpty = 0x88781135;
constexpr uint32_t kBufferFull = 0x88781136;
constexpr uint32_t kNotCapture = 0x88781137;
constexpr uint32_t kInvalidEvent = 0x8878113f;
constexpr uint32_t kAlreadyInited = 0x88781151;
constexpr uint32_t kNotFound = 0x88781161;
constexpr uint32_t kNotInit = 0x88781162;
constexpr uint32_t kTrackNotFound = 0x88781166;
constexpr uint32_t kNoMasterClock = 0x88781170;
constexpr uint32_t kNoClassId = 0x88781180;
constexpr uint32_t kBadPath = 0x88781181;
constexpr uint32_t kFailedOpen = 0x88781182;
constexpr uint32_t kFormatNotSupported = 0x88781183;
constexpr uint32_t kFailedCreate = 0x88781184;
constexpr uint32_t kObjectNotFound = 0x88781185;
constexpr uint32_t kOutOfRange = 0x88781202;
constexpr uint32_t kAlreadySent = 0x88781204;
constexpr uint32_t kCannotFree = 0x88781205;
constexpr uint32_t kCannotConvert = 0x88781207;
///@}

/** DMUS_SEGF_FLAGS. */
///@{
constexpr uint32_t kReferenceTime = 0x40;
constexpr uint32_t kSecondary = 0x80;
constexpr uint32_t kQueue = 0x100;
constexpr uint32_t kControl = 0x200;
constexpr uint32_t kAfterPrepareTime = 0x400;
constexpr uint32_t kGrid = 0x800;
constexpr uint32_t kBeat = 0x1000;
constexpr uint32_t kMeasure = 0x2000;
constexpr uint32_t kDefault = 0x4000;
///@}

/** The interfaces, each with its methods in vtable order. */
struct Interfaces {
    ComInterface music;
    ComInterface buffer;
    ComInterface port;
    ComInterface clock;
    ComInterface collection;
    ComInterface instrument;
    ComInterface downloaded;
    ComInterface band;
    ComInterface object;
    ComInterface persist;
    ComInterface loader;
    ComInterface getLoader;
    ComInterface segment;
    ComInterface segmentState;
    ComInterface performance;
    ComInterface graph;
    ComInterface style;
    ComInterface chordMap;
    ComInterface composer;
    ComInterface track;
    Interfaces();
};

/** What an object says of itself, and a loader knows it by (DMUS_OBJECTDESC). */
struct Description {
    enum : uint32_t {
        kObject = 0x1,
        kClass = 0x2,
        kName = 0x4,
        kCategory = 0x8,
        kFileName = 0x10,
        kFullPath = 0x20,
        kUrl = 0x40,
        kVersion = 0x80,
        kLoaded = 0x200,
        kMemory = 0x400,
        kStream = 0x800,
    };
    uint32_t valid = 0;
    std::string guid;
    std::string clsid;
    std::string name;
    std::string category;
    std::string file;
    std::array<uint32_t, 2> version{};
    uint32_t memory = 0; // the file's bytes in the program's memory
    uint32_t memorySize = 0;
    uint32_t stream = 0; // or an IStream of them

    /** From, and into, the program's structure. */
    ///@{
    static Description read(Cpu &c, uint32_t at);
    void write(Cpu &c, uint32_t at) const;
    ///@}
    /** What a file of a class says of itself; nothing valid if it isn't one of that class. */
    static Description parse(const std::vector<uint8_t> &data, const std::string &clsid);
    /** Takes over what `other` has valid. */
    void merge(const Description &other);
};

/** An object a loader can load. */
class Loadable;
/** Finds what a file refers to, of a class; null if it can't be. */
using Finder = std::function<std::shared_ptr<Loadable>(const audio::DmReference &reference, const char *clsid)>;

class Performance;
struct Output;

} // namespace reluva::x86::dmusic

namespace reluva::x86 {

/** What the objects share. */
struct DirectMusic::State {
    Win32Process &process;
    Cpu &cpu;
    audio::Mixer &mixer;
    std::shared_ptr<const audio::MidiInstruments> instruments;
    std::shared_ptr<SoundLines> lines;
    std::set<dmusic::Output *> outputs;
    bool isEnding = false; // no more of the program is run
    ComHost com;
    dmusic::Interfaces in;
    std::vector<std::weak_ptr<dmusic::Performance>> performances;

    State(Win32Process &p, audio::Mixer &m, std::shared_ptr<const audio::MidiInstruments> i,
          std::shared_ptr<SoundLines> l);

    /** The master clock, in 100-nanosecond units. */
    int64_t now() const;
    /** Hands `object` to the program as `iface`: its pointer, with a reference to it that's the program's. */
    uint32_t give(const std::shared_ptr<ComObject> &object, const ComInterface &iface);
    /** The same into the pointer at `out`: S_OK, or E_POINTER if that isn't in memory. */
    uint32_t give(uint32_t out, const std::shared_ptr<ComObject> &object, const ComInterface &iface);
    /** A new object of a class; null if there's no such class. */
    std::shared_ptr<ComObject> make(const std::string &clsid);
    /** Calls method `index` of a program's own object. */
    uint32_t callMethod(uint32_t pointer, uint32_t index, std::vector<uint32_t> args) const;
    /** The interface `iid` of an object that may be the program's, which has to release it; 0 for none. */
    uint32_t queryInterface(uint32_t pointer, const std::string &iid) const;
    /** An IStream's bytes from where it is: a RIFF form's, or else to its end. */
    std::vector<uint8_t> readStream(uint32_t stream) const;
    /** A file's bytes; none if it can't be read. */
    std::optional<std::vector<uint8_t>> readFile(const std::string &windowsPath) const;
};

namespace dmusic {

/** One of DirectMusic's objects. */
class Object : public ComObject {
public:
    explicit Object(DirectMusic::State *state) : _s(state) { refs = 0; }

protected:
    DirectMusic::State *_s;
    /** Itself, to keep. */
    template<class T>
    std::shared_ptr<T> self() {
        return std::static_pointer_cast<T>(shared_from_this());
    }
};

class Loadable : public Object {
public:
    explicit Loadable(DirectMusic::State *state, const char *clsid) : Object(state) {
        description.clsid = clsid;
        description.valid = Description::kClass;
    }
    Description description;
    /** Reads a file's bytes; an HRESULT. */
    virtual uint32_t load(const std::vector<uint8_t> &data, const Finder &find) = 0;
    /** The interface that's the object's own. */
    virtual const ComInterface &own() const = 0;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

protected:
    /** A method of its own interface. */
    virtual std::optional<uint32_t> method(std::string_view m, Cpu &c) = 0;
};

/** A DLS collection, or General MIDI's instruments (GUID_DefaultGMCollection). */
class Collection : public Loadable {
public:
    explicit Collection(DirectMusic::State *state) : Loadable(state, kClsidCollection) {}
    /** Null for General MIDI's. */
    std::shared_ptr<const audio::DlsCollection> data;
    bool general = false;
    uint32_t load(const std::vector<uint8_t> &data, const Finder &find) override;
    const ComInterface &own() const override { return _s->in.collection; }

protected:
    std::optional<uint32_t> method(std::string_view m, Cpu &c) override;
};

/** One of a collection's instruments, and the patch it's to be. */
class Instrument : public Object {
public:
    using Object::Object;
    std::shared_ptr<const audio::DlsCollection> collection;
    const audio::DlsInstrument *data = nullptr; // null for General MIDI's
    uint32_t patch = 0;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

class DownloadedInstrument : public Object {
public:
    using Object::Object;
    uint32_t patch = 0;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &, int, Cpu &) override { return std::nullopt; }
};

class ChordMap : public Loadable {
public:
    explicit ChordMap(DirectMusic::State *state) : Loadable(state, kClsidChordMap) {}
    uint32_t scale = 0xab5ab5; // C major's
    uint32_t load(const std::vector<uint8_t> &data, const Finder &find) override;
    const ComInterface &own() const override { return _s->in.chordMap; }

protected:
    std::optional<uint32_t> method(std::string_view m, Cpu &c) override;
};

class Band : public Loadable {
public:
    explicit Band(DirectMusic::State *state) : Loadable(state, kClsidBand) {}
    audio::DmBand data;
    uint32_t load(const std::vector<uint8_t> &data, const Finder &find) override;
    const ComInterface &own() const override { return _s->in.band; }

protected:
    std::optional<uint32_t> method(std::string_view m, Cpu &c) override;
};

class Style : public Loadable {
public:
    explicit Style(DirectMusic::State *state) : Loadable(state, kClsidStyle) {}
    std::shared_ptr<const audio::DmStyle> data = std::make_shared<audio::DmStyle>();
    std::vector<std::shared_ptr<ChordMap>> chordMaps;
    uint32_t load(const std::vector<uint8_t> &data, const Finder &find) override;
    const ComInterface &own() const override { return _s->in.style; }

protected:
    std::optional<uint32_t> method(std::string_view m, Cpu &c) override;

private:
    uint32_t giveBand(uint32_t out, const audio::DmBand &band);
};

class Segment;

/** A tool graph. The program's tools are kept, but nothing is passed through them. */
class Graph : public Object {
public:
    using Object::Object;
    ~Graph() override;
    std::vector<uint32_t> tools;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

/** A track: a kind of a segment's data. One in no segment has a segment of its own to keep its in. */
class Track : public Object {
public:
    Track(DirectMusic::State *state, std::string clsid) : Object(state), clsid(std::move(clsid)) {}
    std::string clsid;
    std::weak_ptr<Segment> owner;
    std::shared_ptr<Segment> alone;
    std::shared_ptr<Segment> segment() const;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};
/** Whether there's such a track. */
bool isTrack(const std::string &clsid);

/** A segment that a performance plays, or did. */
class SegmentState : public Object {
public:
    using Object::Object;
    std::shared_ptr<Segment> segment;
    std::shared_ptr<const audio::DmSegment> data; // as it plays
    std::weak_ptr<Performance> performance;
    uint32_t playing = 0; // DmPerformance's number
    bool secondary = false;
    bool control = false;
    double beginning = 0; // the tick its first falls on, once it's over
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

class Segment : public Loadable {
public:
    explicit Segment(DirectMusic::State *state) : Loadable(state, kClsidSegment) {}
    struct Entry {
        std::shared_ptr<Track> track;
        uint32_t foreign = 0; // or a program's own, kept but not played
        uint32_t groups = 1;
    };
    std::shared_ptr<const audio::DmSegment> data = std::make_shared<audio::DmSegment>();
    std::shared_ptr<Style> style;
    std::shared_ptr<ChordMap> chordMap;
    std::shared_ptr<Graph> graph;
    std::vector<Entry> tracks;
    std::vector<std::weak_ptr<SegmentState>> states;

    ~Segment() override;
    uint32_t load(const std::vector<uint8_t> &data, const Finder &find) override;
    const ComInterface &own() const override { return _s->in.segment; }
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

    /** Gives it `data`, with a track for each kind there's any of. */
    void set(audio::DmSegment data);
    /** Changes it, and what's playing of it too if `playing`. */
    void change(const std::function<void(audio::DmSegment &)> &how, bool playing = false);
    /** The track parameters, of its own (`clsid` empty) or one track's. */
    ///@{
    uint32_t getParameter(const std::string &clsid, const std::string &type, int time, uint32_t next, uint32_t to,
                          Cpu &c);
    uint32_t setParameter(const std::string &clsid, const std::string &type, int time, uint32_t from, Cpu &c);
    ///@}
    std::shared_ptr<Track> track(const std::string &clsid) const;

protected:
    std::optional<uint32_t> method(std::string_view m, Cpu &c) override;

private:
    uint32_t insert(uint32_t pointer, uint32_t groups);
    uint32_t remove(uint32_t pointer);
    void release(Entry &entry);
};
/** The kinds of track that take or give a parameter. */
std::vector<const char *> tracksWith(const std::string &parameter, bool toSet);
/** The part of a segment from one tick to another. */
audio::DmSegment cut(const audio::DmSegment &from, int start, int end);
/** Moves one kind of track's data from a segment to another. */
void moveTrack(const std::string &clsid, audio::DmSegment &from, audio::DmSegment &to);

class Loader : public Object {
public:
    using Object::Object;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    /** The object described, loaded if it has to be; null, with why in `error`, if it can't be. */
    std::shared_ptr<Loadable> get(const Description &wanted, uint32_t &error);
    /** What a file refers to. */
    std::shared_ptr<Loadable> find(const audio::DmReference &reference, const char *clsid);

private:
    struct Known {
        Description description;
        std::shared_ptr<Loadable> object; // cached
    };
    Known *known(const Description &wanted);
    std::string pathOf(const Description &d) const;
    std::filesystem::path hostFolder(const std::string &windowsPath) const;
    bool caches(const std::string &clsid) const;
    void clearCache(const std::string &clsid);
    uint32_t scan(const std::string &clsid, const std::string &extension);
    std::optional<std::vector<uint8_t>> bytesOf(const Description &d) const;

    std::vector<Known> _known;
    std::map<std::string, std::string> _folders; // by class
    std::set<std::string> _uncached;
    int _depth = 0; // of files that refer to files
};

class Composer : public Object {
public:
    using Object::Object;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

private:
    std::shared_ptr<Segment> fromShape(const std::shared_ptr<Style> &style, int measures, uint32_t shape, bool intro,
                                       bool end, int endLength);
    std::shared_ptr<Segment> transition(const Segment *from, const Segment *to, double at, uint32_t command,
                                        bool isLong);
};

/** The master clock. */
class Clock : public Object {
public:
    using Object::Object;
    int64_t ahead = 0; // a port's latency
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

private:
    std::set<uint32_t> _advised;
    uint32_t _lastAdvice = 0;
};

/** Timed MIDI messages for a port, in memory the program may read. */
class MusicBuffer : public Object {
public:
    using Object::Object;
    ~MusicBuffer() override;
    uint32_t bytes = 0; // where they are
    uint32_t size = 0;
    uint32_t used = 0;
    uint32_t next = 0;
    std::optional<int64_t> start;
    std::string format;
    struct Event {
        int64_t time;
        uint32_t group;
        uint32_t data;
        uint32_t length;
    };
    /** The event at an offset, which is moved past it. */
    std::optional<Event> event(uint32_t &at) const;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

private:
    uint32_t pack(int64_t time, uint32_t group, const std::vector<uint8_t> &data);
};

/** A performance's music, heard: its player as one of the mixer's outputs. */
struct Output {
    DirectMusic::State *state;
    std::shared_ptr<audio::DmPerformance> player;
    audio::SoundHandle handle = audio::kNoSound;
    float volume = 1;
    explicit Output(DirectMusic::State *state);
    Output(const Output &) = delete;
    Output &operator=(const Output &) = delete;
    ~Output();
    void applyVolume() const;
};

/** The software synthesizer. */
class Port : public Object {
public:
    using Object::Object;
    static constexpr uint32_t kMostGroups = 16;
    static constexpr int64_t kLatency = 200000; // 20 ms
    uint32_t groups = 1;
    bool active = false;
    /** Fills in DMUS_PORTCAPS. */
    static uint32_t writeCaps(Cpu &c, uint32_t at);
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    /** Which 16 of the player's channels a channel group has; -1 for none. */
    using SlotOf = std::function<int(uint32_t group)>;
    /** Has `output` play what's sent to the port. */
    void attach(std::shared_ptr<Output> output, SlotOf slotOf);
    void detach(const Output *output);
    std::shared_ptr<DownloadedInstrument> download(const Instrument &instrument);
    uint32_t unload(DownloadedInstrument *instrument);

private:
    uint32_t play(const MusicBuffer &buffer);
    std::shared_ptr<Output> _output;
    SlotOf _slotOf;
    struct Patch {
        std::shared_ptr<const audio::DlsCollection> collection;
        const audio::DlsInstrument *instrument;
        int times;
    };
    std::map<uint32_t, Patch> _patches;
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> _priorities;
};

class Music : public Object {
public:
    using Object::Object;
    std::vector<std::weak_ptr<Port>> ports;
    std::shared_ptr<Port> makePort();
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

class Performance : public Object {
public:
    using Object::Object;
    ~Performance() override;
    std::shared_ptr<Output> output;                    // once it's initialised
    std::vector<std::shared_ptr<SegmentState>> states; // waiting, or playing
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    /** Plays a segment, as PlaySegment does. */
    std::shared_ptr<SegmentState> play(const std::shared_ptr<Segment> &segment, uint32_t flags, int64_t time);
    /** The primary segment playing; null if none is. */
    std::shared_ptr<SegmentState> primary() const;
    /** Takes the player's notices, and sets the program's event if there are any it wants. */
    void takeNotices();

private:
    struct Channel {
        std::shared_ptr<Port> port;
        uint32_t group = 1;
        uint32_t channel = 0;
        int to = -1; // of the player's channels
    };
    struct Notice {
        std::string type;
        uint32_t option = 0;
        uint32_t beat = 0;
        int64_t time = 0;
        double tick = 0;
        std::shared_ptr<SegmentState> state;
        uint32_t message = 0; // or one the program sent, whole
    };
    struct Attached {
        std::shared_ptr<Port> port;
        std::map<uint32_t, int> slots; // which 16 of the player's channels each group has
    };
    std::optional<uint32_t> playback(std::string_view m, Cpu &c);
    std::optional<uint32_t> messages(std::string_view m, Cpu &c);
    std::optional<uint32_t> parameters(std::string_view m, Cpu &c);
    std::optional<uint32_t> times(std::string_view m, Cpu &c);
    std::optional<uint32_t> portsAndChannels(std::string_view m, Cpu &c);
    uint32_t initialise(uint32_t musicOut);
    void closeDown();
    uint32_t stop(uint32_t segment, uint32_t state, int time, uint32_t flags);
    uint32_t assign(uint32_t channel, uint32_t port, uint32_t group, uint32_t midiChannel);
    int slotOf(Attached &attached, uint32_t group);
    std::vector<int> channelsOf(uint32_t number) const;
    Attached *attached(const Port *port) const;
    uint32_t addPort(uint32_t port);
    void removePort(const Attached *gone);
    Channel channel(uint32_t number) const;
    uint32_t allocate(uint32_t size);
    uint32_t freeMessage(uint32_t message);
    uint32_t send(uint32_t message, Cpu &c);
    uint32_t nextNotice(uint32_t out);
    double startTick(int64_t time, uint32_t flags) const;
    std::shared_ptr<SegmentState> controlling() const;
    void setGlobal(const std::string &type, const std::vector<uint8_t> &data);

    std::shared_ptr<Music> _music;
    bool _ownMusic = false;
    std::vector<std::unique_ptr<Attached>> _ports;
    int _nextSlot = 0;
    std::map<uint32_t, Channel> _channels;
    std::shared_ptr<Graph> _graph;
    std::map<uint32_t, uint32_t> _messages; // allocated, and their sizes
    std::set<std::string> _notifications;
    std::deque<Notice> _notices;
    uint32_t _event = 0;
    int64_t _noticeHold = 20000000;
    uint32_t _prepareMs = 1000;
    uint32_t _bumperMs = 50;
    std::map<std::string, std::vector<uint8_t>> _globals;
};

/** The boundary DMUS_SEGF_* flags ask for, a segment's own if they say so. */
audio::DmPerformance::Boundary boundaryOf(uint32_t flags, const audio::DmSegment *segment);

} // namespace dmusic
} // namespace reluva::x86
