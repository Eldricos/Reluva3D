// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/recorder.h"

#include <algorithm>
#include <system_error>
#include <utility>

namespace reluva::avi {

Recorder::~Recorder() {
    if (recording())
        stop();
}

Error Recorder::start(const Options &options) {
    if (recording())
        return Error::fail("Already recording");
    if (options.fps == 0 || options.audioChannels < 0 || options.stem.empty())
        return Error::fail("A recording needs a rate and a name");
    std::error_code ec;
    std::filesystem::create_directories(options.directory, ec);
    if (ec || !std::filesystem::is_directory(options.directory, ec))
        return Error::fail("Cannot make " + options.directory.string());
    {
        const std::lock_guard<std::mutex> lock(_mutex);
        _options = options;
        _result = Result{};
        _queue.clear();
        _queuedVideo = 0;
        _nextIndex = 0;
        _droppedIndex = -1;
        _running = true;
        _stopping = false;
    }
    _part = 0;
    _partFrom = 0;
    _written = 0;
    _soundFrames = 0;
    _pending.clear();
    _thread = std::thread([this] { run(); });
    return Error::success();
}

bool Recorder::recording() const {
    const std::lock_guard<std::mutex> lock(_mutex);
    return _running;
}

bool Recorder::wants(uint64_t timeUs) const {
    const std::lock_guard<std::mutex> lock(_mutex);
    return _running && !_stopping && int64_t(timeUs * _options.fps / 1000000) >= _nextIndex;
}

void Recorder::frame(image::Image picture, uint64_t timeUs) {
    if (picture.w <= 0 || picture.h <= 0)
        return;
    const std::lock_guard<std::mutex> lock(_mutex);
    if (!_running || _stopping)
        return;
    const auto index = int64_t(timeUs * _options.fps / 1000000);
    if (index < _nextIndex)
        return; // this frame's time has its picture
    if (_queuedVideo >= _options.queuedFrames) {
        // Shown as the one before, by the gap it leaves; counted once a frame.
        if (index > _droppedIndex) {
            ++_result.dropped;
            _droppedIndex = index;
        }
        return;
    }
    Item item;
    item.isVideo = true;
    item.picture = std::move(picture);
    item.index = uint32_t(index);
    _queue.push_back(std::move(item));
    ++_queuedVideo;
    _nextIndex = index + 1;
    _wake.notify_one();
}

void Recorder::sound(const int16_t *samples, size_t frames, int channels) {
    if (!frames || channels <= 0)
        return;
    const std::lock_guard<std::mutex> lock(_mutex);
    if (!_running || _stopping || _options.audioChannels <= 0)
        return;
    const int out = _options.audioChannels;
    Item item;
    item.samples.resize(frames * size_t(out));
    for (size_t f = 0; f < frames; ++f)
        for (int c = 0; c < out; ++c)
            item.samples[f * size_t(out) + size_t(c)] =
                samples[f * size_t(channels) + size_t(std::min(c, channels - 1))];
    _queue.push_back(std::move(item));
    _wake.notify_one();
}

Recorder::Result Recorder::stop() {
    {
        const std::lock_guard<std::mutex> lock(_mutex);
        if (!_running)
            return Result{};
        _stopping = true;
        _wake.notify_one();
    }
    if (_thread.joinable())
        _thread.join();
    const std::lock_guard<std::mutex> lock(_mutex);
    _running = false;
    return std::move(_result);
}

void Recorder::run() {
    for (;;) {
        Item item;
        {
            std::unique_lock<std::mutex> lock(_mutex);
            _wake.wait(lock, [this] { return _stopping || !_queue.empty(); });
            if (_queue.empty())
                break;
            item = std::move(_queue.front());
            _queue.pop_front();
            if (item.isVideo)
                --_queuedVideo;
        }
        write(item);
    }
    closePart();
    const std::lock_guard<std::mutex> lock(_mutex);
    _result.frames = _written;
}

Error Recorder::openPart(int width, int height) {
    ++_part;
    const std::string name = _options.stem + (_part > 1 ? "-" + std::to_string(_part) : "") + ".avi";
    _partPath = _options.directory / name;
    Writer::Format format;
    format.width = width;
    format.height = height;
    format.fps = _options.fps;
    format.codec = _options.codec;
    format.audioRate = _options.audioRate;
    format.audioChannels = _options.audioChannels;
    // Written under another name until it's finished, so a file by the
    // recording's name is always whole.
    return _writer.open(_partPath.string() + ".part", format);
}

void Recorder::closePart() {
    if (!_writer.isOpen())
        return;
    const Error err = _writer.close();
    const std::filesystem::path temp = _partPath.string() + ".part";
    std::error_code ec;
    if (!err)
        std::filesystem::rename(temp, _partPath, ec);
    const std::lock_guard<std::mutex> lock(_mutex);
    if (err || ec) {
        std::filesystem::remove(temp, ec);
        if (_result.error.empty())
            _result.error = err ? err.message : "Cannot name " + _partPath.string();
    } else {
        _result.files.push_back(_partPath);
    }
}

void Recorder::write(Item &item) {
    const bool failed = [this] {
        const std::lock_guard<std::mutex> lock(_mutex);
        return !_result.error.empty();
    }();
    if (failed)
        return;
    auto fail = [this](const Error &err) {
        const std::lock_guard<std::mutex> lock(_mutex);
        if (_result.error.empty())
            _result.error = err.message;
    };
    const int channels = _options.audioChannels;
    if (!item.isVideo) {
        if (!_writer.isOpen()) {
            // Before the first picture there's no file yet; past it, the
            // sound begins with the recording.
            _pending.insert(_pending.end(), item.samples.begin(), item.samples.end());
            return;
        }
        const size_t frames = item.samples.size() / size_t(channels);
        if (Error err = _writer.audio(item.samples.data(), frames))
            fail(err);
        _soundFrames += frames;
        return;
    }
    const image::Image &picture = item.picture;
    const bool resized =
        _writer.isOpen() && (picture.w != _writer.format().width || picture.h != _writer.format().height);
    if (resized || (_writer.isOpen() && _writer.size() >= _options.partBytes)) {
        closePart();
        _partFrom = item.index;
    }
    if (!_writer.isOpen()) {
        if (_part == 0)
            _firstIndex = _partFrom = item.index;
        if (Error err = openPart(picture.w, picture.h)) {
            fail(err);
            return;
        }
        if (!_pending.empty()) {
            const size_t frames = _pending.size() / size_t(std::max(channels, 1));
            if (Error err = _writer.audio(_pending.data(), frames))
                fail(err);
            _soundFrames += frames;
            _pending.clear();
        }
    }
    // The frames between this and the last picture show the last again.
    const std::vector<uint8_t> none;
    while (_partFrom + _writer.frames() < item.index) {
        if (Error err = _writer.video(none)) {
            fail(err);
            return;
        }
        ++_written;
    }
    // A sound stream that started late, or paused, is made up with
    // silence to the picture's time, a quarter second behind at most.
    if (channels > 0) {
        const uint64_t due = uint64_t(item.index - _firstIndex) * uint64_t(_options.audioRate) / _options.fps;
        const uint64_t slack = uint64_t(_options.audioRate) / 4;
        if (_soundFrames + slack < due) {
            const std::vector<int16_t> silence(size_t(due - _soundFrames) * size_t(channels));
            if (Error err = _writer.audio(silence.data(), due - _soundFrames))
                fail(err);
            _soundFrames = due;
        }
    }
    if (Error err = _writer.video(Writer::frameData(picture, _options.codec, _options.quality)))
        fail(err);
    ++_written;
}

} // namespace reluva::avi
