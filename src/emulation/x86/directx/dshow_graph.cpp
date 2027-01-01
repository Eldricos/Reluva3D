// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/decode.h"
#include "common/maths.h"
#include "common/text.h"
#include "emulation/x86/avi_movie.h"
#include "emulation/x86/com_values.h"
#include "emulation/x86/directx/dshow_state.h"
#include "emulation/x86/mpeg_movie.h"
#include "emulation/x86/sound_lines.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

// The filter graph manager's files, its playing of them, and what it tells
// the program of it.

namespace reluva::x86::dshow {

namespace {

constexpr uint32_t kLongestName = 128; // FILTER_INFO's and PIN_INFO's
constexpr uint32_t kLongestPath = 1024;
constexpr double kUnitsPerMs = 10000; // REFERENCE_TIME's, 100 ns each

// The time formats (uuids.h).
const char *const kMediaTime = "{7b785574-8c82-11cf-bc0c-00aa00ac74f6}";
const char *const kFrames = "{7b785570-8c82-11cf-bc0c-00aa00ac74f6}";
const char *const kSamples = "{7b785572-8c82-11cf-bc0c-00aa00ac74f6}";

const char *const kClsidFilterGraph = "{e436ebb3-524f-11ce-9f53-0020af0ba770}";
const char *const kClsidAsyncReader = "{e436ebb5-524f-11ce-9f53-0020af0ba770}";

const char *const kPinName = "Output";

std::string fileName(const std::string &path) {
    return path.substr(path.find_last_of("\\/:") + 1); // the whole of it when there's none
}

// Text for the program to free with CoTaskMemFree.
uint32_t allocateWide(DirectShow::State &s, uint32_t out, const std::string &text) {
    if (!out || !s.cpu.valid(out, 4))
        return kEPointer;
    const auto room = uint32_t(text.size() + 1);
    const uint32_t at = s.process.memory().alloc(room * 2);
    if (!at)
        return kEOutOfMemory;
    writeWide(s.cpu, at, text, room);
    s.cpu.write32(out, at);
    return kSOk;
}

} // namespace

// --- a file, as a filter ---

uint32_t Source::open(std::vector<uint8_t> file) {
    const bool isAvi =
        file.size() >= 12 && !std::memcmp(file.data(), "RIFF", 4) && !std::memcmp(file.data() + 8, "AVI ", 4);
    if (isAvi) {
        auto film = std::make_shared<AviMovie>();
        if (!film->open(std::move(file)))
            return kCannotRender;
        movie = std::move(film);
    } else if (mpeg1::Film::matches(file)) {
        auto film = std::make_shared<MpegMovie>();
        if (!film->open(std::move(file)))
            return kCannotRender;
        movie = std::move(film);
    }
    if (movie) {
        sound = movie->sound();
        return kSOk;
    }
    auto decoded = std::make_shared<audio::Sound>();
    if (audio::decodeSound(file, *decoded) || decoded->rate <= 0 || !decoded->frames())
        return kUnknownFileType;
    sound = std::move(decoded);
    return kSOk;
}

double Source::lengthMs() const {
    const double heard = sound ? double(sound->frames()) * 1000 / sound->rate : 0;
    return std::max(heard, movie ? movie->frames() * movie->frameMs() : 0);
}

std::shared_ptr<Pin> Source::pin() {
    std::shared_ptr<Pin> made = _pin.lock();
    if (!made) {
        made = std::make_shared<Pin>(_s, std::static_pointer_cast<Source>(shared_from_this()));
        _pin = made;
    }
    return made;
}

std::optional<uint32_t> Source::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    const std::shared_ptr<Graph> in = graph.lock();
    if (m == "GetClassID") {
        ComHost::writeGuid(c, c.arg(1), kClsidAsyncReader);
        return kSOk;
    }
    if (m == "GetState") {
        put32(c, c.arg(2), in ? in->state() : Graph::kStopped);
        return kSOk;
    }
    if (m == "GetSyncSource") {
        put32(c, c.arg(1), 0);
        return kSOk;
    }
    if (m == "EnumPins")
        return _s->give(c.arg(1),
                        std::make_shared<Enumerator>(_s, _s->in.enumPins, _s->in.pin,
                                                     std::vector<std::shared_ptr<ComObject>>{pin()}),
                        _s->in.enumPins);
    if (m == "FindPin") {
        if (readWide(c, c.arg(1), kLongestName) == kPinName)
            return _s->give(c.arg(2), pin(), _s->in.pin);
        put32(c, c.arg(2), 0);
        return kNotFound;
    }
    if (m == "QueryFilterInfo") {
        const uint32_t info = c.arg(1);
        if (!writeWide(c, info, name, kLongestName) && !c.valid(info, 2 * kLongestName + 4))
            return kEPointer;
        put32(c, info + 2 * kLongestName, 0);
        return in ? _s->give(info + 2 * kLongestName, in, _s->in.filterGraph) : kSOk;
    }
    if (m == "JoinFilterGraph" || m == "QueryVendorInfo")
        return kENotImpl;
    // Stop, Pause, Run and SetSyncSource: the graph sees to them.
    return kSOk;
}

std::optional<uint32_t> Pin::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "QueryPinInfo") {
        constexpr uint32_t kOutput = 1; // PINDIR_OUTPUT
        const uint32_t info = c.arg(1);
        if (!c.valid(info, 8 + 2 * kLongestName))
            return kEPointer;
        c.write32(info + 4, kOutput);
        writeWide(c, info + 8, kPinName, kLongestName);
        return _s->give(info, source, _s->in.baseFilter);
    }
    if (m == "QueryDirection") {
        put32(c, c.arg(1), 1);
        return kSOk;
    }
    if (m == "QueryId")
        return allocateWide(*_s, c.arg(1), kPinName);
    if (m == "Connect")
        return kCannotConnect;
    if (m == "ReceiveConnection")
        return kInvalidDirection;
    if (m == "Disconnect")
        return kSFalse;
    if (m == "ConnectedTo") {
        put32(c, c.arg(1), 0);
        return kNotConnected;
    }
    return m == "ConnectionMediaType" ? kNotConnected : kENotImpl;
}

std::optional<uint32_t> Enumerator::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "Next") {
        const uint32_t wanted = c.arg(1);
        uint32_t got = 0;
        for (; got < wanted && _at < _list.size(); ++got, ++_at)
            if (const uint32_t error = _s->give(c.arg(2) + 4 * got, _list[_at], _items))
                return error;
        put32(c, c.arg(3), got);
        return got == wanted ? kSOk : kSFalse;
    }
    if (m == "Skip") {
        const bool enough = c.arg(1) <= _list.size() - _at;
        _at = enough ? _at + c.arg(1) : _list.size();
        return enough ? kSOk : kSFalse;
    }
    if (m == "Reset") {
        _at = 0;
        return kSOk;
    }
    auto copy = std::make_shared<Enumerator>(_s, _own, _items, _list); // Clone
    copy->_at = _at;
    return _s->give(c.arg(1), copy, _own);
}

// --- the graph ---

Graph::Graph(DirectShow::State *state) : Object(state), _timeFormat(kMediaTime) {
    _s->graphs.push_back(this);
}

Graph::~Graph() {
    _s->graphs.erase(std::remove(_s->graphs.begin(), _s->graphs.end(), this), _s->graphs.end());
    silence();
    if (_s->isEnding)
        return;
    dropWindow(_s->cpu);
    if (_eventHandle)
        callLibrary(_s->cpu, "KERNEL32.dll", "CloseHandle", {_eventHandle});
}

uint32_t Graph::callLibrary(Cpu &c, const char *library, const char *name,
                            const std::vector<uint32_t> &arguments) const {
    uint32_t result = 0;
    if (Error error = c.call(_s->process.provided(library, name), arguments, result))
        c.abort(error.message);
    return result;
}

std::optional<uint32_t> Graph::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    update();
    if (m == "GetTypeInfoCount") {
        put32(c, c.arg(1), 0);
        return kSOk;
    }
    if (m == "GetIDsOfNames")
        return 0x80020006u; // DISP_E_UNKNOWNNAME
    if (m == "GetTypeInfo" || m == "Invoke")
        return kENotImpl;
    const Interfaces &in = _s->in;
    if (&iface == &in.mediaFilter || &iface == &in.control)
        return running(m, c);
    if (&iface == &in.event || &iface == &in.eventEx)
        return events(m, c);
    if (&iface == &in.seeking)
        return seeking(m, c);
    if (&iface == &in.position)
        return position(m, c);
    if (&iface == &in.audio)
        return audio(m, c);
    if (&iface == &in.window)
        return windowMethod(m, c);
    if (&iface == &in.video || &iface == &in.video2)
        return picture(m, c);
    return files(m, c);
}

// --- files ---

std::optional<uint32_t> Graph::files(std::string_view m, Cpu &c) {
    if (m == "RenderFile" || m == "AddSourceFilter") {
        const bool plays = m == "RenderFile";
        const std::string file = readWide(c, c.arg(1), kLongestPath);
        std::shared_ptr<Source> source;
        if (const uint32_t error = add(file, plays ? "" : readWide(c, c.arg(2), kLongestName - 1), source))
            return error;
        if (plays)
            return render(c, source);
        return _s->give(c.arg(3), source, _s->in.baseFilter);
    }
    if (m == "Render" || m == "RenderEx") {
        const auto pin = _s->com.shared<Pin>(c.arg(1));
        return pin && pin->source->graph.lock().get() == this ? render(c, pin->source) : kEInvalidArg;
    }
    if (m == "RemoveFilter")
        return remove(c, c.arg(1));
    if (m == "EnumFilters")
        return _s->give(
            c.arg(1),
            std::make_shared<Enumerator>(_s, _s->in.enumFilters, _s->in.baseFilter,
                                         std::vector<std::shared_ptr<ComObject>>(_sources.begin(), _sources.end())),
            _s->in.enumFilters);
    if (m == "FindFilterByName") {
        const std::string name = readWide(c, c.arg(1), kLongestName);
        for (const auto &each : _sources)
            if (each->name == name)
                return _s->give(c.arg(2), each, _s->in.baseFilter);
        put32(c, c.arg(2), 0);
        return kNotFound;
    }
    if (m == "Connect" || m == "ConnectDirect")
        return kCannotConnect;
    if (m == "Disconnect")
        return kSFalse;
    // Nothing goes through a filter of the program's own, so it isn't taken.
    if (m == "AddFilter" || m == "AddSourceFilterForMoniker" || m == "Reconnect" || m == "ReconnectEx")
        return kENotImpl;
    // SetDefaultSyncSource, SetLogFile, Abort and ShouldOperationContinue.
    return kSOk;
}

uint32_t Graph::add(const std::string &file, const std::string &name, std::shared_ptr<Source> &out) {
    std::vector<uint8_t> bytes;
    if (file.empty())
        return kEInvalidArg;
    if (!readProgramFile(_s->process, file, bytes))
        return kNotFound;
    if (_s->fileRead)
        _s->fileRead(file, bytes);
    auto source = std::make_shared<Source>(_s);
    if (const uint32_t error = source->open(std::move(bytes)))
        return error;
    source->graph = std::static_pointer_cast<Graph>(shared_from_this());
    source->name = name.empty() ? fileName(file) : name;
    _sources.push_back(source);
    out = std::move(source);
    return kSOk;
}

uint32_t Graph::render(Cpu &c, const std::shared_ptr<Source> &source) {
    if (source->rendered)
        return kSOk;
    const State before = _state;
    if (before == kRunning)
        pause(c);
    source->rendered = true;
    const bool toTheEnd = _stopAt >= _length;
    _length = std::max(_length, source->lengthMs());
    if (toTheEnd)
        _stopAt = _length;
    if (film() == source.get())
        makeWindow(c);
    if (before == kRunning)
        run(c);
    return kSOk;
}

uint32_t Graph::remove(Cpu &c, uint32_t filter) {
    const auto source = _s->com.shared<Source>(filter);
    const auto at = std::find(_sources.begin(), _sources.end(), source);
    if (!source || at == _sources.end())
        return kEInvalidArg;
    stop();
    const bool shown = film() == source.get();
    _sources.erase(at);
    source->rendered = false;
    source->graph.reset();
    if (shown) {
        dropWindow(c);
        if (film())
            makeWindow(c);
    }
    _length = 0;
    for (const auto &each : _sources)
        if (each->rendered)
            _length = std::max(_length, each->lengthMs());
    _stopAt = _length;
    _at = std::min(_at, _length);
    return kSOk;
}

const Source *Graph::film() const {
    for (const auto &each : _sources)
        if (each->rendered && each->movie)
            return each.get();
    return nullptr;
}

bool Graph::heard() const {
    return std::any_of(_sources.begin(), _sources.end(), [](const auto &s) { return s->rendered && s->sound; });
}

// --- playing ---

double Graph::at() const {
    if (_state != kRunning)
        return _at;
    return std::min(_at + (_s->now() - _startedAt) * _rate, std::max(_at, _stopAt));
}

bool Graph::ended() const {
    return _state == kRunning && _length > 0 && at() >= _stopAt;
}

int Graph::frame() const {
    constexpr double kEdge = 1e-6; // a whole number of frames that came out just short
    const ProgramMovie &movie = *film()->movie;
    return std::min(int(at() / movie.frameMs() + kEdge), movie.frames() - 1);
}

bool Graph::due() const {
    return _state == kRunning && ((!_complete && ended()) || (film() && frame() > film()->movie->shown()));
}

void Graph::update() {
    if (!due())
        return;
    draw();
    if (_complete || !ended())
        return;
    _complete = true;
    post({kEventComplete, kSOk, 0});
}

void Graph::run(Cpu &c) {
    if (_state == kRunning)
        return;
    pause(c);
    _state = kRunning;
    _startedAt = _s->now();
    _complete = false;
    startSounds();
    _s->thread.start(c);
}

void Graph::pause(Cpu &c) {
    _at = at();
    silence();
    _state = kPaused;
    if (film())
        reveal(c);
}

void Graph::stop() {
    _at = at();
    silence();
    _state = kStopped;
}

void Graph::seek(double ms) {
    silence();
    _at = std::clamp(ms, 0.0, _length);
    _startedAt = _s->now();
    _complete = false;
    if (_state == kRunning)
        startSounds();
    if (_state != kStopped)
        draw();
}

void Graph::startSounds() {
    for (const auto &each : _sources) {
        if (!each->rendered || !each->sound)
            continue;
        const audio::Sound &all = *each->sound;
        const size_t first = std::min(size_t(_at * all.rate / 1000), all.frames());
        const size_t last = std::min(size_t(std::ceil(_stopAt * all.rate / 1000)), all.frames());
        if (last <= first)
            continue;
        std::shared_ptr<const audio::Sound> heard = each->sound;
        if (first > 0 || last < all.frames() || _rate != 1) {
            auto part = std::make_shared<audio::Sound>();
            part->rate = std::max(1, int(std::lround(all.rate * _rate)));
            part->channels = all.channels;
            const auto channels = std::ptrdiff_t(all.channels);
            part->samples.assign(all.samples.begin() + std::ptrdiff_t(first) * channels,
                                 all.samples.begin() + std::ptrdiff_t(last) * channels);
            heard = std::move(part);
        }
        each->output = _s->mixer.play(heard, film() ? audio::SoundType::kEffects : audio::SoundType::kMusic);
    }
    applyVolume();
}

void Graph::silence() {
    for (const auto &each : _sources) {
        if (each->output != audio::kNoSound)
            _s->mixer.stop(each->output);
        each->output = audio::kNoSound;
    }
}

void Graph::applyVolume() const {
    const auto share = [](int hundredths) { return hundredths <= -10000 ? 0 : maths::pow(10, hundredths / 2000.0); };
    auto [left, right] = _s->lines->gains(SoundLines::kWave);
    left *= share(std::min(0, -_balance));
    right *= share(std::min(0, _balance));
    const double most = std::max(left, right);
    for (const auto &each : _sources) {
        if (each->output == audio::kNoSound)
            continue;
        _s->mixer.setVolume(each->output, int(share(_volume) * most * audio::kMaxVolume + 1e-6));
        _s->mixer.setPan(each->output, most > 0 ? int((right - left) * audio::kMaxPan / most) : 0);
    }
}

std::optional<uint32_t> Graph::running(std::string_view m, Cpu &c) {
    if (m == "Run") {
        run(c);
    } else if (m == "Pause") {
        if (_state != kPaused)
            pause(c);
    } else if (m == "Stop") {
        stop();
    } else if (m == "StopWhenReady") {
        // Paused first, which shows the frame it's at.
        pause(c);
        stop();
    } else if (m == "GetState") {
        put32(c, c.arg(2), _state);
    } else if (m == "RenderFile") {
        std::shared_ptr<Source> source;
        const uint32_t error = add(readWide(c, c.arg(1), kLongestPath), "", source);
        return error ? error : render(c, source);
    } else if (m == "GetClassID") {
        ComHost::writeGuid(c, c.arg(1), kClsidFilterGraph);
    } else if (m == "GetSyncSource") {
        put32(c, c.arg(1), 0);
        return kNoClock;
    } else if (m != "SetSyncSource") {
        return kENotImpl; // the collections, and AddSourceFilter, which are for scripts
    }
    return kSOk;
}

// --- what the program is told ---

void Graph::post(const Event &event) {
    if (_notifies)
        _events.push_back(event);
    if (_eventHandle)
        _s->process.setEvent(_eventHandle);
    if (_notifies && _notifyWindow)
        _s->process.postMessage(_notifyWindow, _notifyMessage, 0, _notifyInstance);
}

void Graph::forget(Cpu &c, size_t count) {
    _events.erase(_events.begin(), _events.begin() + std::ptrdiff_t(count));
    if (_events.empty() && _eventHandle)
        callLibrary(c, "KERNEL32.dll", "ResetEvent", {_eventHandle});
}

std::optional<uint32_t> Graph::events(std::string_view m, Cpu &c) {
    // Kept while it's waited in, should another thread release it.
    const std::shared_ptr<ComObject> alive = shared_from_this();
    if (m == "GetEventHandle") {
        if (!_eventHandle)
            _eventHandle = callLibrary(c, "KERNEL32.dll", "CreateEventA", {0, 1, !_events.empty(), 0});
        put32(c, c.arg(1), _eventHandle);
        return kSOk;
    }
    if (m == "GetEvent") {
        _s->process.wait([this] { return !_events.empty() || (_notifies && !_complete && ended()); }, c.arg(4));
        update();
        if (_events.empty())
            return kEAbort;
        const Event event = _events.front();
        put32(c, c.arg(1), event.code);
        put32(c, c.arg(2), event.first);
        put32(c, c.arg(3), event.second);
        forget(c, 1);
        return kSOk;
    }
    if (m == "WaitForCompletion") {
        put32(c, c.arg(2), 0);
        if (_state != kRunning)
            return kWrongState;
        const auto aborted = [this] {
            return std::find_if(_events.begin(), _events.end(),
                                [](const Event &e) { return e.code == kEventUserAbort; });
        };
        _s->process.wait([&] { return _complete || ended() || aborted() != _events.end(); }, c.arg(1));
        update();
        const bool stopped = aborted() != _events.end();
        if (!stopped && !_complete)
            return kEAbort;
        put32(c, c.arg(2), stopped ? kEventUserAbort : kEventComplete);
        forget(c, _events.size());
        return kSOk;
    }
    if (m == "SetNotifyWindow") {
        if (c.arg(1) && !_s->process.window(c.arg(1)))
            return kEInvalidArg;
        _notifyWindow = c.arg(1);
        _notifyMessage = c.arg(2);
        _notifyInstance = c.arg(3);
        // Told of what it hasn't taken yet too.
        if (_notifyWindow && !_events.empty())
            _s->process.postMessage(_notifyWindow, _notifyMessage, 0, _notifyInstance);
        return kSOk;
    }
    constexpr uint32_t kNoNotify = 1; // AM_MEDIAEVENT_NONOTIFY
    if (m == "SetNotifyFlags") {
        if (c.arg(1) > kNoNotify)
            return kEInvalidArg;
        _notifies = c.arg(1) != kNoNotify;
        if (!_notifies)
            forget(c, _events.size());
        return kSOk;
    }
    if (m == "GetNotifyFlags")
        put32(c, c.arg(1), _notifies ? 0 : kNoNotify);
    // FreeEventParams has nothing to free, and no event's handling here can be changed.
    return kSOk;
}

// --- where it is ---

bool Graph::takesFormat(const std::string &format) const {
    if (format == kFrames)
        return film();
    return format == kMediaTime || (format == kSamples && !film() && heard());
}

double Graph::unitsPerMs(const std::string &format) const {
    if (format == kFrames && film())
        return 1 / film()->movie->frameMs();
    if (format == kSamples)
        for (const auto &each : _sources)
            if (each->rendered && each->sound)
                return each->sound->rate / 1000.0;
    return kUnitsPerMs;
}

int64_t Graph::units(double ms, const std::string &format) const {
    constexpr double kEdge = 1e-6; // a whole number of units that came out just short
    return int64_t(std::floor(ms * unitsPerMs(format) + kEdge));
}

uint32_t Graph::setRate(double rate) {
    constexpr double kFastest = 16;
    if (!(rate > 0))
        return kEInvalidArg;
    if (rate > kFastest)
        return kUnsupportedAudio;
    const double here = at();
    _rate = rate;
    const bool wasComplete = _complete;
    seek(here);
    _complete = wasComplete;
    return kSOk;
}

std::optional<uint32_t> Graph::seeking(std::string_view m, Cpu &c) {
    // Absolute, forwards, backwards, the position, the stop and the length.
    constexpr uint32_t kCapabilities = 0x3f;
    const auto put = [&](int argument, double ms) { put64(c, c.arg(argument), units(ms, _timeFormat)); };
    if (m == "GetCapabilities") {
        put32(c, c.arg(1), kCapabilities);
        return kSOk;
    }
    if (m == "CheckCapabilities") {
        if (!c.valid(c.arg(1), 4))
            return kEPointer;
        const uint32_t asked = c.read32(c.arg(1));
        const uint32_t has = asked & kCapabilities;
        c.write32(c.arg(1), has);
        return has == asked ? kSOk : has ? kSFalse : kEFail;
    }
    if (m == "IsFormatSupported")
        return takesFormat(ComHost::guid(c, c.arg(1))) ? kSOk : kSFalse;
    if (m == "QueryPreferredFormat" || m == "GetTimeFormat") {
        ComHost::writeGuid(c, c.arg(1), m == "GetTimeFormat" ? _timeFormat : kMediaTime);
        return kSOk;
    }
    if (m == "IsUsingTimeFormat")
        return ComHost::guid(c, c.arg(1)) == _timeFormat ? kSOk : kSFalse;
    if (m == "SetTimeFormat") {
        const std::string format = ComHost::guid(c, c.arg(1));
        if (!takesFormat(format))
            return kEInvalidArg;
        if (_state != kStopped && format != _timeFormat)
            return kWrongState;
        _timeFormat = format;
        return kSOk;
    }
    if (m == "GetDuration") {
        put(1, _length);
    } else if (m == "GetStopPosition") {
        put(1, _stopAt);
    } else if (m == "GetCurrentPosition") {
        put(1, at());
    } else if (m == "GetPositions") {
        put(1, at());
        put(2, _stopAt);
    } else if (m == "GetAvailable") {
        put(1, 0);
        put(2, _length);
    } else if (m == "GetPreroll") {
        put(1, 0);
    } else if (m == "ConvertTimeFormat") {
        // Either format may be left out, for the one in use.
        const std::string to = c.arg(2) ? ComHost::guid(c, c.arg(2)) : _timeFormat;
        const std::string from = c.arg(5) ? ComHost::guid(c, c.arg(5)) : _timeFormat;
        if (!takesFormat(to) || !takesFormat(from))
            return kEInvalidArg;
        put64(c, c.arg(1), units(double(arg64(c, 3)) / unitsPerMs(from), to));
    } else if (m == "SetPositions") {
        return setPositions(c);
    } else if (m == "SetRate") {
        return setRate(argDouble(c, 1));
    } else if (m == "GetRate") {
        putDouble(c, c.arg(1), _rate);
    }
    return kSOk;
}

uint32_t Graph::setPositions(Cpu &c) {
    enum Way : uint8_t { kNone, kAbsolute, kRelative, kIncremental }; // AM_SEEKING_SEEKING_FLAGS
    constexpr uint32_t kReturnTime = 8;
    const uint32_t currentWay = c.arg(2) & 3;
    const uint32_t stopWay = c.arg(4) & 3;
    if ((currentWay && !c.valid(c.arg(1), 8)) || (stopWay && !c.valid(c.arg(3), 8)))
        return kEPointer;
    if (currentWay == kIncremental)
        return kEInvalidArg;
    const auto moved = [&](uint32_t argument, uint32_t way, double from) {
        return double(get64(c, argument)) / unitsPerMs(_timeFormat) + (way == kAbsolute ? 0 : from);
    };
    const double here = at();
    const double to = currentWay ? moved(c.arg(1), currentWay, here) : here;
    const double end = !stopWay ? _stopAt : moved(c.arg(3), stopWay, stopWay == kIncremental ? to : _stopAt);
    if (to < 0 || end < 0)
        return kEInvalidArg;
    if (stopWay)
        _stopAt = std::min(end, _length);
    if (currentWay || stopWay)
        seek(to);
    if (c.arg(2) & kReturnTime)
        put64(c, c.arg(1), units(at(), kMediaTime));
    if (c.arg(4) & kReturnTime)
        put64(c, c.arg(3), units(_stopAt, kMediaTime));
    return currentWay || stopWay ? kSOk : kSFalse;
}

std::optional<uint32_t> Graph::position(std::string_view m, Cpu &c) {
    constexpr double kSecond = 1000;
    if (m == "get_Duration") {
        putDouble(c, c.arg(1), _length / kSecond);
    } else if (m == "get_CurrentPosition") {
        putDouble(c, c.arg(1), at() / kSecond);
    } else if (m == "get_StopTime") {
        putDouble(c, c.arg(1), _stopAt / kSecond);
    } else if (m == "get_PrerollTime") {
        putDouble(c, c.arg(1), 0);
    } else if (m == "get_Rate") {
        putDouble(c, c.arg(1), _rate);
    } else if (m == "put_CurrentPosition" || m == "put_StopTime") {
        const double to = argDouble(c, 1) * kSecond;
        if (!(to >= 0))
            return kEInvalidArg;
        const double here = at();
        if (m == "put_StopTime")
            _stopAt = std::min(to, _length);
        seek(m == "put_StopTime" ? here : to);
    } else if (m == "put_Rate") {
        return setRate(argDouble(c, 1));
    } else if (m == "CanSeekForward" || m == "CanSeekBackward") {
        put32(c, c.arg(1), oaBool(true));
    } else {
        return kENotImpl; // put_PrerollTime
    }
    return kSOk;
}

std::optional<uint32_t> Graph::audio(std::string_view m, Cpu &c) {
    constexpr int kSilent = -10000;
    if (!heard())
        return kENotImpl;
    const auto value = int32_t(c.arg(1));
    if (m == "get_Volume" || m == "get_Balance") {
        put32(c, c.arg(1), uint32_t(m == "get_Volume" ? _volume : _balance));
        return kSOk;
    }
    if (value < kSilent || value > (m == "put_Volume" ? 0 : -kSilent))
        return kEInvalidArg;
    (m == "put_Volume" ? _volume : _balance) = value;
    applyVolume();
    return kSOk;
}

} // namespace reluva::x86::dshow
