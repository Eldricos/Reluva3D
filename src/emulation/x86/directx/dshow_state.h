// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "emulation/x86/com.h"
#include "emulation/x86/directx/dshow.h"
#include "emulation/x86/multimedia_device.h"
#include "emulation/x86/program_movie.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// What DirectShow's source files share: its objects, and the interfaces
// programs call them through.

namespace reluva::x86::dshow {

/** DirectShow's HRESULTs (vfwmsgs.h), and Windows' E_ABORT. */
///@{
constexpr uint32_t kEAbort = 0x80004004;
constexpr uint32_t kInvalidDirection = 0x80040208;
constexpr uint32_t kNotConnected = 0x80040209;
constexpr uint32_t kNotFound = 0x80040216;
constexpr uint32_t kCannotConnect = 0x80040217;
constexpr uint32_t kCannotRender = 0x80040218;
constexpr uint32_t kNoPalette = 0x80040220;
constexpr uint32_t kNotPaused = 0x80040225;
constexpr uint32_t kWrongState = 0x80040227;
constexpr uint32_t kNoClock = 0x80040213;
constexpr uint32_t kUnknownFileType = 0x80040240;
constexpr uint32_t kUnsupportedAudio = 0x8004025c;
///@}

/** The class of the window a film is in. */
constexpr const char *kWindowClass = "ReluvaFilm";

/** What happens to a graph that its program is told (evcode.h). */
///@{
constexpr uint32_t kEventComplete = 1;
constexpr uint32_t kEventUserAbort = 2;
///@}

/** A true or false as these interfaces have it: OATRUE or OAFALSE. */
constexpr uint32_t oaBool(bool value) {
    return value ? 0xffffffffu : 0;
}

/** The interfaces, in the order their methods are in the headers (strmif.h, control.h). */
struct Interfaces {
    Interfaces();
    ComInterface filterGraph;
    ComInterface graphBuilder;
    ComInterface filterGraph2;
    ComInterface mediaFilter;
    ComInterface baseFilter;
    ComInterface enumFilters;
    ComInterface pin;
    ComInterface enumPins;
    ComInterface seeking;
    ComInterface control;
    ComInterface event;
    ComInterface eventEx;
    ComInterface position;
    ComInterface audio;
    ComInterface window;
    ComInterface video;
    ComInterface video2;
};

class Graph;

/** One of DirectShow's objects. */
class Object : public ComObject {
public:
    explicit Object(DirectShow::State *state) : _s(state) { refs = 0; }

protected:
    DirectShow::State *_s;
};

class Pin;

/** A file in a graph, which the program sees as the filter that reads it. */
class Source : public Object {
public:
    using Object::Object;
    std::weak_ptr<Graph> graph;
    std::string name;
    std::shared_ptr<ProgramMovie> movie;       // for a film
    std::shared_ptr<const audio::Sound> sound; // the film's too; null if it has none
    bool rendered = false;                     // whether the graph plays it
    audio::SoundHandle output = audio::kNoSound;

    /** Reads a file: S_OK, or what's wrong with it. */
    uint32_t open(std::vector<uint8_t> file);
    double lengthMs() const;
    std::shared_ptr<Pin> pin();
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

private:
    std::weak_ptr<Pin> _pin;
};

/** A Source's one pin, to have it rendered by. */
class Pin : public Object {
public:
    Pin(DirectShow::State *state, std::shared_ptr<Source> of) : Object(state), source(std::move(of)) {}
    std::shared_ptr<Source> source;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

/** A list of filters or pins, given out in turn. */
class Enumerator : public Object {
public:
    /** `own` is its interface, `items` that of what it lists. */
    Enumerator(DirectShow::State *state, const ComInterface &own, const ComInterface &items,
               std::vector<std::shared_ptr<ComObject>> list)
        : Object(state), _own(own), _items(items), _list(std::move(list)) {}
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

private:
    const ComInterface &_own;
    const ComInterface &_items;
    std::vector<std::shared_ptr<ComObject>> _list;
    size_t _at = 0;
};

/**
 * The filter graph manager: the files the program has it play, together,
 * and the window their picture is in. Times are in milliseconds.
 */
class Graph : public Object {
public:
    explicit Graph(DirectShow::State *state);
    ~Graph() override;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

    enum State : uint8_t { kStopped, kPaused, kRunning }; // FILTER_STATE
    State state() const { return _state; }

    /** Whether update() has something to do. */
    bool due() const;
    /** Brings it up to the clock: the frame shown, and the program told of the end. */
    void update();
    /** Stops what's heard. */
    void silence();
    /** Sets the volume of what's heard. */
    void applyVolume() const;
    /** The window its picture is in; 0 if it has none. */
    uint32_t window() const { return _window; }
    /** Draws the picture into its window. */
    void draw() const;
    /** What the window's procedure does itself: its result, or nothing if it's left to Windows. */
    std::optional<uint32_t> message(Cpu &c, uint32_t message, uint32_t wParam, uint32_t lParam);

private:
    struct Event {
        uint32_t code;
        uint32_t first;
        uint32_t second;
    };
    /** A rectangle as the interfaces have it. */
    struct Area {
        int left = 0;
        int top = 0;
        int width = 0;
        int height = 0;
    };

    std::optional<uint32_t> files(std::string_view m, Cpu &c);
    std::optional<uint32_t> running(std::string_view m, Cpu &c);
    std::optional<uint32_t> events(std::string_view m, Cpu &c);
    std::optional<uint32_t> seeking(std::string_view m, Cpu &c);
    std::optional<uint32_t> position(std::string_view m, Cpu &c);
    std::optional<uint32_t> audio(std::string_view m, Cpu &c);
    std::optional<uint32_t> windowMethod(std::string_view m, Cpu &c);
    std::optional<uint32_t> picture(std::string_view m, Cpu &c);

    uint32_t callLibrary(Cpu &c, const char *library, const char *name, const std::vector<uint32_t> &arguments) const;

    // Files.
    uint32_t add(const std::string &file, const std::string &name, std::shared_ptr<Source> &out);
    uint32_t render(Cpu &c, const std::shared_ptr<Source> &source);
    uint32_t remove(Cpu &c, uint32_t filter);
    const Source *film() const;
    bool heard() const;

    // Playing.
    double at() const;
    bool ended() const;
    int frame() const;
    void run(Cpu &c);
    void pause(Cpu &c);
    void stop();
    void seek(double ms);
    void startSounds();
    uint32_t setRate(double rate);
    uint32_t setPositions(Cpu &c);
    double unitsPerMs(const std::string &format) const;
    int64_t units(double ms, const std::string &format) const;
    bool takesFormat(const std::string &format) const;

    // Events.
    void post(const Event &event);
    void forget(Cpu &c, size_t count);

    // The window and picture.
    uint32_t callUser(Cpu &c, const char *name, const std::vector<uint32_t> &arguments) const;
    void makeWindow(Cpu &c);
    void dropWindow(Cpu &c);
    void reveal(Cpu &c);
    void place(Cpu &c, const Area &area);
    Area placed() const;
    Area sourceArea() const;
    Area destination() const;
    uint32_t setFullScreen(Cpu &c, bool full);
    uint32_t currentImage(Cpu &c) const;

    std::vector<std::shared_ptr<Source>> _sources;
    State _state = kStopped;
    double _at = 0; // where it was when last started, stopped or moved
    double _startedAt = 0;
    double _length = 0;
    double _stopAt = 0;
    double _rate = 1;
    bool _complete = false; // it has played to its end since it was last run
    std::string _timeFormat;

    int _volume = 0; // both in hundredths of a decibel
    int _balance = 0;

    std::deque<Event> _events;
    uint32_t _eventHandle = 0;
    uint32_t _notifyWindow = 0;
    uint32_t _notifyMessage = 0;
    uint32_t _notifyInstance = 0;
    bool _notifies = true;

    uint32_t _window = 0;
    std::string _caption;
    uint32_t _style = 0x00cf0000; // WS_OVERLAPPEDWINDOW
    uint32_t _exStyle = 0;
    std::optional<Area> _area; // where the window goes when it's made again
    uint32_t _owner = 0;
    uint32_t _drain = 0;
    uint32_t _borderColor = 0; // a COLORREF
    uint32_t _palette = 0;     // whether to realise it in the background, which does nothing here
    bool _autoShow = true;
    bool _closed = false; // by the user
    bool _fullScreen = false;
    bool _hidesCursor = false;
    std::optional<Area> _source;
    std::optional<Area> _destination;
};

} // namespace reluva::x86::dshow

namespace reluva::x86 {

/** What the objects share. */
struct DirectShow::State {
    Win32Process &process;
    Cpu &cpu;
    audio::Mixer &mixer;
    std::shared_ptr<SoundLines> lines;
    bool isEnding = false; // no more of the program is run
    std::vector<dshow::Graph *> graphs;
    DeviceMessages thread;
    ComHost com;
    dshow::Interfaces in;
    std::function<void(const std::string &, std::vector<uint8_t> &)> fileRead;

    State(Win32Process &p, audio::Mixer &m, std::shared_ptr<SoundLines> l);

    /** The process's clock, in milliseconds. */
    double now() const;
    /** Hands `object` to the program as `iface` in the pointer at `out`; E_POINTER if that isn't in memory. */
    uint32_t give(uint32_t out, const std::shared_ptr<ComObject> &object, const ComInterface &iface);
};

} // namespace reluva::x86
