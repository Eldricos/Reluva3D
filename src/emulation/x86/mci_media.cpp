// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The MCI devices that play files: waveaudio, sequencer and avivideo. Each
// is at a place in its file by the process's clock; the mixer plays along.

#include "audio/fm_synth.h"
#include "audio/midi_file.h"
#include "audio/mixer.h"
#include "audio/wav.h"
#include "common/bytes.h"
#include "common/stream.h"
#include "common/types.h"
#include "emulation/x86/mci_device.h"
#include "emulation/x86/win32.h"
#include "graphics/draw.h"
#include "video/avi.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::x86::mci {

namespace {

constexpr uint32_t kPortMapper = 0xffff; // MIDI_MAPPER
constexpr uint32_t kDivisionPpqn = 1216; // MCI_SEQ_DIV_PPQN

class MediaDevice : public Device {
public:
    MediaDevice(Host &host, audio::Mixer *mixer, std::string file)
        : _host(host), _mixer(mixer), _file(std::move(file)) {}
    MediaDevice(const MediaDevice &) = delete;
    MediaDevice &operator=(const MediaDevice &) = delete;

    uint32_t mode() override {
        position();
        return _playing ? kPlaying : _paused ? kPaused : kStopped;
    }
    uint32_t command(uint32_t message, uint32_t flags, uint32_t parameters) override;

protected:
    // The file's length in milliseconds.
    virtual double length() const = 0;
    // Starts and stops the sound of a part of the file.
    virtual void begin(double from, double to) = 0;
    void silence() {
        if (_sound != audio::kNoSound)
            _mixer->stop(_sound);
        _sound = audio::kNoSound;
    }
    // Time formats besides milliseconds and hours, minutes and seconds.
    virtual bool ownFormat(uint32_t format) const = 0;
    virtual double toOwn(double ms) const = 0;
    virtual double fromOwn(double value) const = 0;
    // The kind's own items, sets and commands; an error, or 0.
    virtual uint32_t status(uint32_t item, uint32_t &result) = 0;
    virtual uint32_t set(uint32_t, uint32_t) { return 0; }
    virtual uint32_t other(uint32_t, uint32_t, uint32_t) { return kErrCommand; }
    virtual const char *product() const = 0;
    // Told to play, or to be at another place.
    virtual void moved(bool playing) { (void)playing; }

    double position() {
        if (!_playing)
            return _at;
        double at = _from + (_host.milliseconds() - _started) * _speed;
        if (at >= _to && _repeat && _to > 0) {
            start(0, _to, true);
            at = 0;
        } else if (at >= _to) {
            at = _to;
            halt(at);
        }
        return at;
    }
    void start(double from, double to, bool repeat) {
        silence();
        _from = from;
        _to = std::max(from, to);
        _at = from;
        _repeat = repeat;
        _paused = false;
        _started = _host.milliseconds();
        _playing = true;
        if (_mixer && !_quiet)
            begin(_from, _to);
    }
    void halt(double at) {
        silence();
        _playing = false;
        _at = at;
    }
    // Another speed from where it is, or its sound turned on or off.
    void setSpeed(double speed) {
        const double at = position();
        _speed = speed;
        if (_playing)
            start(at, _to, _repeat);
    }
    void setQuiet(bool quiet) {
        const double at = position();
        _quiet = quiet;
        if (_playing)
            start(at, _to, _repeat);
    }
    double speed() const { return _speed; }

    Host &_host;
    audio::Mixer *_mixer;
    audio::SoundHandle _sound = audio::kNoSound;
    uint32_t _format = kMilliseconds;

private:
    // A place in the time format, and back.
    uint32_t toFormat(double ms) const {
        const auto whole = uint32_t(ms);
        switch (_format) {
        case kMilliseconds:
            return uint32_t(std::lround(ms));
        case kHms:
            return whole / 3600000 | (whole / 60000 % 60) << 8 | (whole / 1000 % 60) << 16;
        case kMsf:
            return whole / 60000 | (whole / 1000 % 60) << 8 | (whole % 1000 * 75 / 1000) << 16;
        default:
            return uint32_t(toOwn(ms) + 1e-6);
        }
    }
    double fromFormat(uint32_t v) const {
        switch (_format) {
        case kMilliseconds:
            return v;
        case kHms:
            return ((v & 0xff) * 3600.0 + (v >> 8 & 0xff) * 60 + (v >> 16 & 0xff)) * 1000;
        case kMsf:
            return ((v & 0xff) * 60.0 + (v >> 8 & 0xff) + (v >> 16 & 0xff) / 75.0) * 1000;
        default:
            return fromOwn(v);
        }
    }

    std::string _file;
    double _speed = 1;
    bool _playing = false;
    bool _paused = false;
    bool _repeat = false;
    bool _quiet = false;
    double _at = 0; // when not playing
    double _from = 0;
    double _to = 0;
    uint32_t _started = 0; // the clock at `_from`
};

uint32_t MediaDevice::command(uint32_t message, uint32_t flags, uint32_t parameters) {
    const auto field = [&](uint32_t offset) {
        return _host.valid(parameters + offset, 4) ? _host.read32(parameters + offset) : 0u;
    };
    // To the nearest of its units, as lengths are told.
    const auto within = [&](double ms) { return ms >= 0 && toFormat(ms) <= toFormat(length()); };
    switch (message) {
    case kPlay: { // MCI_PLAY_PARMS: callback, from, to
        const double from = flags & kFrom ? fromFormat(field(4)) : position();
        const double to = flags & kTo ? fromFormat(field(8)) : length();
        if (!within(from) || !within(to) || from > to)
            return kErrRange;
        start(std::min(from, length()), std::min(to, length()), type() == kDigitalVideo && flags & kPlayRepeat);
        moved(true);
        return 0;
    }
    case kSeek: { // MCI_SEEK_PARMS: callback, to
        double to = 0;
        if (flags & kSeekToEnd)
            to = length();
        else if (flags & kTo)
            to = fromFormat(field(4));
        else if (!(flags & kSeekToStart))
            return kErrMissingParameter;
        if (!within(to))
            return kErrRange;
        halt(std::min(to, length()));
        _paused = false;
        moved(false);
        return 0;
    }
    case kStop:
        halt(position());
        _paused = false;
        return 0;
    case kPause: {
        const double at = position();
        if (_playing) {
            halt(at);
            _paused = true;
        }
        return 0;
    }
    case kResume:
        if (_paused)
            start(_at, _to, _repeat);
        return 0;
    case kCue:
        return 0;
    case kSet: // MCI_SET_PARMS: callback, time format, channel
        if (flags & kSetTimeFormat) {
            const uint32_t format = field(4);
            if (format != kMilliseconds && format != kHms && format != kMsf && !ownFormat(format))
                return kErrTimeFormat;
            _format = format;
        }
        if (flags & kSetAudioFlag && flags & (kSetOn | kSetOff))
            setQuiet(flags & kSetOff);
        return set(flags, parameters);
    case kStatus: { // MCI_STATUS_PARMS: callback, result, item, track
        if (!(flags & kItem) || !_host.valid(parameters, 16))
            return kErrMissingParameter;
        if (flags & kTrack && field(12) != 1)
            return kErrRange;
        uint32_t result = 0;
        switch (field(8)) {
        case kLength:
            result = toFormat(length());
            break;
        case kPosition:
            result = flags & (kStatusStart | kTrack) ? 0 : toFormat(position());
            break;
        case kTracks:
        case kCurrentTrack:
        case kMediaPresent:
        case kReady:
            result = 1;
            break;
        case kMode:
            result = mode();
            break;
        case kTimeFormat:
            result = _format;
            break;
        default:
            if (const uint32_t error = status(field(8), result))
                return error;
        }
        _host.write32(parameters + 4, result);
        return 0;
    }
    case kGetDevCaps: { // MCI_GETDEVCAPS_PARMS: callback, result, item
        if (!(flags & kItem) || !_host.valid(parameters, 12))
            return kErrMissingParameter;
        // Recording, sound, picture, its kind, files, being opened with
        // one, ejecting, playing, saving.
        const bool video = type() == kDigitalVideo;
        const uint32_t answers[] = {0, 1, video ? 1u : 0u, type(), 1, 1, 0, 1, 0};
        const uint32_t item = field(8);
        if (item < 1 || item > std::size(answers))
            return kErrUnsupported;
        _host.write32(parameters + 4, answers[item - 1]);
        return 0;
    }
    case kInfo: { // MCI_INFO_PARMS: callback, where the text goes, its size
        constexpr uint32_t kProduct = 0x100;
        constexpr uint32_t kFile = 0x200;
        if (!(flags & (kProduct | kFile)))
            return kErrUnsupported;
        const std::string text = flags & kFile ? _file : std::string(product());
        return text.size() < field(8) && _host.writeString(field(4), text, field(8)) ? 0 : kErrOverflow;
    }
    default:
        return other(message, flags, parameters);
    }
}

// The part of a sound between two times.
std::shared_ptr<audio::Sound> partOf(const audio::Sound &sound, double from, double to) {
    const auto at = [&](double ms) {
        return std::min(size_t(std::lround(ms * sound.rate / 1000)), sound.frames()) * size_t(sound.channels);
    };
    auto part = std::make_shared<audio::Sound>();
    part->rate = sound.rate;
    part->channels = sound.channels;
    part->format = sound.format;
    part->sourceBits = sound.sourceBits;
    part->samples.assign(sound.samples.begin() + std::ptrdiff_t(at(from)),
                         sound.samples.begin() + std::ptrdiff_t(std::max(at(from), at(to))));
    return part;
}

class WaveAudio : public MediaDevice {
public:
    WaveAudio(Host &host, audio::Mixer *mixer, std::string file, audio::Sound sound)
        : MediaDevice(host, mixer, std::move(file)), _wave(std::move(sound)) {}
    ~WaveAudio() override { silence(); }
    uint32_t type() const override { return kWaveAudio; }

protected:
    double length() const override { return double(_wave.frames()) * 1000 / _wave.rate; }
    void begin(double from, double to) override {
        auto part = partOf(_wave, from, to);
        if (!part->samples.empty())
            _sound = _mixer->play(std::move(part), audio::SoundType::kEffects);
    }
    bool ownFormat(uint32_t format) const override { return format == kBytes || format == kSamples; }
    double toOwn(double ms) const override { return ms * _wave.rate / 1000 * unit(); }
    double fromOwn(double value) const override { return value / unit() * 1000 / _wave.rate; }
    uint32_t status(uint32_t item, uint32_t &result) override {
        switch (item) {
        case kWaveFormatTag:
            result = uint32_t(_wave.format);
            return 0;
        case kWaveChannels:
            result = uint32_t(_wave.channels);
            return 0;
        case kWaveRate:
            result = uint32_t(_wave.rate);
            return 0;
        case kWaveBytesPerSecond:
            result = uint32_t(_wave.rate * frameBytes());
            return 0;
        case kWaveAlignment:
            result = uint32_t(frameBytes());
            return 0;
        case kWaveBits:
            result = uint32_t(_wave.sourceBits);
            return 0;
        default:
            return kErrUnsupported;
        }
    }
    const char *product() const override { return "Sound"; }

private:
    int frameBytes() const { return _wave.channels * std::max(1, _wave.sourceBits / 8); }
    // Of the time format, in a frame.
    int unit() const { return _format == kBytes ? frameBytes() : 1; }

    audio::Sound _wave;
};

class Sequencer : public MediaDevice {
public:
    Sequencer(Host &host, const Sound &sound, std::string file, audio::MidiFile music)
        : MediaDevice(host, sound.mixer, std::move(file)),
          _music(std::make_shared<const audio::MidiFile>(std::move(music))), _makeSynth(sound.makeSynth) {
        if (!_makeSynth)
            _makeSynth = [](int rate) { return std::make_unique<audio::FMSynth>(rate); };
        if (_music->ticksPerQuarter)
            _format = kSongPointer;
    }
    ~Sequencer() override { silence(); }
    uint32_t type() const override { return kSequencer; }

protected:
    double length() const override { return _music->seconds * 1000; }
    void begin(double from, double) override {
        auto player = std::make_shared<audio::MidiPlayer>(_music, _makeSynth);
        player->setSpeed(speed());
        if (from > 0)
            player->seek(from / 1000);
        _sound = _mixer->playOutput(std::move(player), audio::SoundType::kMusic);
    }
    bool ownFormat(uint32_t format) const override { return format == kSongPointer && _music->ticksPerQuarter; }
    double toOwn(double ms) const override { return _music->tickAt(ms / 1000) * 4 / _music->ticksPerQuarter; }
    double fromOwn(double value) const override {
        return _music->secondsAt(value * _music->ticksPerQuarter / 4) * 1000;
    }
    uint32_t status(uint32_t item, uint32_t &result) override {
        switch (item) {
        case kSequencerTempo:
            result = uint32_t(std::lround(tempo() * speed()));
            return 0;
        case kSequencerPort:
            result = kPortMapper;
            return 0;
        case kSequencerDivision:
            result = kDivisionPpqn;
            return 0;
        default:
            return kErrUnsupported;
        }
    }
    // Beats a minute from here on, the changes the music makes keeping their proportions.
    uint32_t set(uint32_t flags, uint32_t parameters) override {
        if (!(flags & kSetTempo))
            return 0;
        const uint32_t beats = _host.valid(parameters, 16) ? _host.read32(parameters + 12) : 0;
        if (!beats || beats > 1000)
            return kErrRange;
        setSpeed(beats / tempo());
        return 0;
    }
    const char *product() const override { return "MIDI Sequencer"; }

private:
    // As written, where it is now.
    double tempo() {
        const double tick = _music->tickAt(position() / 1000);
        double perTick = _music->tempos.front().secondsPerTick;
        for (const audio::MidiFile::Tempo &t : _music->tempos)
            if (t.tick <= tick)
                perTick = t.secondsPerTick;
        return _music->ticksPerQuarter && perTick > 0 ? 60 / (perTick * _music->ticksPerQuarter) : 120;
    }

    std::shared_ptr<const audio::MidiFile> _music;
    audio::MidiPlayer::MakeSynth _makeSynth;
};

class AviVideo : public MediaDevice {
public:
    AviVideo(Host &host, Win32Process &process, audio::Mixer *mixer, std::string file, std::vector<uint8_t> bytes)
        : MediaDevice(host, mixer, std::move(file)), _process(process),
          _bytes(std::make_shared<const std::vector<uint8_t>>(std::move(bytes))) {
        _format = kFrames;
    }
    ~AviVideo() override {
        silence();
        if (_ownWindow && _process.window(_ownWindow))
            callUser("DestroyWindow", {_ownWindow});
    }
    // Reads the movie, and makes its window.
    uint32_t load(const OpenRequest &request);

    uint32_t type() const override { return kDigitalVideo; }
    bool pictureDue() override { return _shown && frame() != _decoder->currentFrame(); }
    void showPicture() override { show(false); }

protected:
    double length() const override { return _decoder->frameCount() * frameMs(); }
    void begin(double from, double to) override {
        if (_soundtrack.samples.empty())
            return;
        auto part = partOf(_soundtrack, from, to);
        if (part->samples.empty())
            return;
        _sound = _mixer->play(std::move(part), audio::SoundType::kEffects, _volume * audio::kMaxVolume / 1000);
        _mixer->setRate(_sound, speed());
    }
    bool ownFormat(uint32_t format) const override { return format == kFrames; }
    double toOwn(double ms) const override { return ms / frameMs(); }
    double fromOwn(double value) const override { return value * frameMs(); }
    uint32_t status(uint32_t item, uint32_t &result) override;
    uint32_t set(uint32_t flags, uint32_t parameters) override;
    uint32_t other(uint32_t message, uint32_t flags, uint32_t parameters) override;
    const char *product() const override { return "Video for Windows"; }
    void moved(bool playing) override {
        if (playing && !std::exchange(_shown, true)) {
            if (_window == _ownWindow)
                callUser("ShowWindow", {_window, 5}); // SW_SHOW
            show(true);
        } else {
            show(false);
        }
    }

private:
    double frameMs() const { return std::max(1u, _decoder->frameMicros()) / 1000.0; }
    // The frame to see now; the last one at the end.
    int frame() { return std::clamp(int(position() / frameMs() + 1e-6), 0, _decoder->frameCount() - 1); }
    bool readMovie() {
        _decoder = std::make_unique<avi::Decoder>();
        return _decoder->load(std::make_unique<MemoryReadStream>(_bytes, 0, uint32_t(_bytes->size())));
    }
    uint32_t callUser(const char *name, const std::vector<uint32_t> &arguments) {
        uint32_t result = 0;
        if (Error e = _process.cpu().call(_process.standIn("USER32.dll", name), arguments, result))
            _process.cpu().abort(e.message);
        return result;
    }
    // Decodes to the frame to see, and draws it if it's another one, or `always`.
    void show(bool always);
    Rect whole() const { return {0, 0, _decoder->width(), _decoder->height()}; }

    Win32Process &_process;
    std::shared_ptr<const std::vector<uint8_t>> _bytes;
    std::unique_ptr<avi::Decoder> _decoder;
    audio::Sound _soundtrack;
    int _volume = 1000;
    uint32_t _ownWindow = 0;
    uint32_t _window = 0; // where it's shown: its own, or the program's
    bool _shown = false;  // once played, or its window shown
    std::optional<Rect> _source;
    std::optional<Rect> _destination;
};

uint32_t AviVideo::load(const OpenRequest &request) {
    if (!readMovie() || !_decoder->canDecode() || _decoder->frameCount() == 0)
        return kErrInvalidFile;
    if (_decoder->hasAudio() && _decoder->audioRate() > 0 && _decoder->audioChannels() > 0) {
        _soundtrack.rate = _decoder->audioRate();
        _soundtrack.channels = _decoder->audioChannels();
        _soundtrack.format = audio::kWavePCM;
        _soundtrack.sourceBits = _decoder->audioBits();
        const std::vector<uint8_t> &bytes = _decoder->audio();
        if (_decoder->audioBits() == 16)
            for (size_t i = 0; i + 1 < bytes.size(); i += 2)
                _soundtrack.samples.push_back(int16_t(readLE16(bytes.data() + i)));
        else
            for (const uint8_t v : bytes)
                _soundtrack.samples.push_back(int16_t((int(v) - 128) * 256));
    }
    constexpr uint32_t kPopup = 0x80000000;
    constexpr const char *kClass = "ReluvaVideo";
    _process.registerWindowClass(kClass, _process.standIn("USER32.dll", "DefWindowProcA"));
    const uint32_t name = _process.memory().alloc(260);
    if (!name)
        return kErrMemory;
    _host.writeString(name, kClass, 32);
    _host.writeString(name + 32, request.file, 228);
    _ownWindow = callUser("CreateWindowExA",
                          {0, name, name + 32, request.style.value_or(kPopup), 0, 0, uint32_t(_decoder->width()),
                           uint32_t(_decoder->height()), request.parent, 0, 0, 0});
    _process.memory().free(name);
    if (!_ownWindow)
        return kErrNoWindow;
    // A frame round it takes from the picture's room.
    if (const auto client = _process.clientArea(_ownWindow))
        if (const Win32Process::Window *w = _process.window(_ownWindow))
            _process.moveWindow(_ownWindow, w->x, w->y, w->width + _decoder->width() - (*client)[2],
                                w->height + _decoder->height() - (*client)[3]);
    _window = _ownWindow;
    return 0;
}

void AviVideo::show(bool always) {
    const int wanted = frame();
    if (wanted < _decoder->currentFrame())
        readMovie();
    bool changed = false;
    while (_decoder->currentFrame() < wanted && _decoder->decodeNextFrame())
        changed = true;
    if (_decoder->currentFrame() < wanted) {
        // One that can't be read ends the movie.
        halt(length());
        _shown = false;
    }
    const Surface &s = _decoder->surface();
    if ((!changed && !always) || !_shown || s.w <= 0 || s.h <= 0 || !_process.window(_window))
        return;
    constexpr int kMost = 4096;
    const Rect from = _source.value_or(whole());
    const Rect to = _destination.value_or(Rect(0, 0, from.width(), from.height()));
    if (from.isEmpty() || to.isEmpty() || to.width() > kMost || to.height() > kMost)
        return;
    std::vector<uint32_t> pixels(size_t(to.width()) * size_t(to.height()));
    for (int y = 0; y < to.height(); ++y) {
        const int fromY = from.top + y * from.height() / to.height();
        for (int x = 0; x < to.width(); ++x) {
            const int fromX = from.left + x * from.width() / to.width();
            if (fromX < 0 || fromY < 0 || fromX >= s.w || fromY >= s.h)
                continue;
            const uint8_t *p = s.row(fromY) + size_t(fromX) * 4;
            pixels[size_t(y) * size_t(to.width()) + size_t(x)] = uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
        }
    }
    _process.drawIntoWindow(_window, to.left, to.top, to.width(), to.height(), pixels.data());
}

uint32_t AviVideo::status(uint32_t item, uint32_t &result) {
    switch (item) {
    case kVideoWindow:
        result = _window;
        return 0;
    case kVideoSpeed:
        result = uint32_t(std::lround(speed() * 1000));
        return 0;
    case kVideoFrameRate:
        result = uint32_t(std::lround(1e6 / frameMs()));
        return 0;
    case kVideoAudio:
        result = _soundtrack.samples.empty() ? 0 : 1;
        return 0;
    case kVideoVolume:
        result = uint32_t(_volume);
        return 0;
    default:
        return kErrUnsupported;
    }
}

uint32_t AviVideo::set(uint32_t flags, uint32_t parameters) {
    if (!(flags & kSetSpeed))
        return 0;
    const uint32_t speed = _host.valid(parameters, 16) ? _host.read32(parameters + 12) : 0;
    if (speed < 100 || speed > 10000)
        return kErrRange;
    setSpeed(speed / 1000.0);
    return 0;
}

uint32_t AviVideo::other(uint32_t message, uint32_t flags, uint32_t parameters) {
    const auto field = [&](uint32_t offset) {
        return _host.valid(parameters + offset, 4) ? _host.read32(parameters + offset) : 0u;
    };
    switch (message) {
    case kWindow: // MCI_DGV_WINDOW_PARMS: callback, window, how to show it, its title
        if (flags & kWindowHandle) {
            const uint32_t window = field(4) ? field(4) : _ownWindow;
            if (!_process.window(window))
                return kErrNoWindow;
            if (window != _ownWindow && _process.window(_ownWindow))
                callUser("ShowWindow", {_ownWindow, 0});
            _window = window;
        }
        if (flags & kWindowState) {
            callUser("ShowWindow", {_window, field(8)});
            _shown = field(8) != 0;
        }
        if (flags & kWindowText && field(12))
            callUser("SetWindowTextA", {_window, field(12)});
        show(true);
        return 0;
    case kPut: // MCI_DGV_PUT_PARMS: callback, left, top, width, height
    case kWhere: {
        const bool put = message == kPut;
        const Rect given(int(field(4)), int(field(8)), int(field(4) + field(12)), int(field(8) + field(16)));
        if (!_host.valid(parameters, 20))
            return kErrNullParameters;
        if (put && flags & kRect && given.isEmpty())
            return kErrRange;
        const auto answer = [&](const Rect &r) {
            _host.write32(parameters + 4, uint32_t(r.left));
            _host.write32(parameters + 8, uint32_t(r.top));
            _host.write32(parameters + 12, uint32_t(r.width()));
            _host.write32(parameters + 16, uint32_t(r.height()));
            return 0u;
        };
        if (flags & kRectWindow) {
            const Win32Process::Window *w = _process.window(_window);
            if (!w)
                return kErrNoWindow;
            if (!put)
                return answer({w->x, w->y, w->x + w->width, w->y + w->height});
            if (flags & kRect)
                _process.moveWindow(_window, given.left, given.top, given.width(), given.height());
        } else if (flags & (kRectSource | kRectDestination)) {
            std::optional<Rect> &r = flags & kRectSource ? _source : _destination;
            if (!put)
                return answer(flags & kRectMost ? whole() : r.value_or(whole()));
            r = flags & kRect ? std::optional(given) : std::nullopt;
        } else {
            return kErrMissingParameter;
        }
        show(true);
        return 0;
    }
    case kUpdate:
        show(true);
        return 0;
    case kRealize:
        return 0;
    case kStep: { // MCI_DGV_STEP_PARMS: callback, frames
        const int by = flags & kStepFrames ? int(std::min(field(4), 0xffffffu)) : 1;
        const int to = frame() + (flags & kStepReverse ? -by : by);
        if (to < 0 || to >= _decoder->frameCount())
            return kErrRange;
        command(kStop, 0, 0);
        halt(to * frameMs());
        _shown = true;
        show(true);
        return 0;
    }
    case kSetAudio: { // MCI_DGV_SETAUDIO_PARMS: callback, item, value (0 to 1000)
        constexpr uint32_t kVolume = 0x4002;
        if (flags & (kSetOn | kSetOff))
            setQuiet(flags & kSetOff);
        if (!(flags & kAudioItem))
            return flags & (kSetOn | kSetOff) ? 0 : kErrMissingParameter;
        if (field(4) != kVolume || !(flags & kAudioValue))
            return kErrUnsupported;
        if (field(8) > 1000)
            return kErrRange;
        _volume = int(field(8));
        if (_sound != audio::kNoSound)
            _mixer->setVolume(_sound, _volume * audio::kMaxVolume / 1000);
        return 0;
    }
    default:
        return kErrCommand;
    }
}

} // namespace

uint32_t openMovie(Host &host, Win32Process &process, audio::Mixer *mixer, const OpenRequest &request,
                   std::vector<uint8_t> bytes, std::shared_ptr<Device> &out) {
    auto movie = std::make_shared<AviVideo>(host, process, mixer, request.file, std::move(bytes));
    if (const uint32_t error = movie->load(request))
        return error;
    out = std::move(movie);
    return 0;
}

uint32_t openMedia(Host &host, const Sound &sound, uint32_t type, const OpenRequest &request,
                   std::shared_ptr<Device> &out) {
    std::vector<uint8_t> bytes;
    if (!readFile(request.path, bytes))
        return kErrFileNotFound;
    if (type == kWaveAudio) {
        audio::Sound wave;
        if (audio::decodeWav(bytes, wave) || wave.rate <= 0 || wave.channels <= 0)
            return kErrInvalidFile;
        out = std::make_shared<WaveAudio>(host, sound.mixer, request.file, std::move(wave));
        return 0;
    }
    if (type == kSequencer) {
        audio::MidiFile music;
        if (audio::readMidi(bytes, music))
            return kErrInvalidFile;
        if (audio::hasTwoParts(music))
            audio::keepPart(music, audio::MidiPart::kExtended);
        out = std::make_shared<Sequencer>(host, sound, request.file, std::move(music));
        return 0;
    }
    return host.openMovie(request, std::move(bytes), out);
}

} // namespace reluva::x86::mci
