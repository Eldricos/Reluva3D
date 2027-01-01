// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/mpeg1_film.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace reluva::mpeg1 {

namespace {

// Start codes' last bytes.
constexpr uint8_t kPictureStart = 0x00;
constexpr uint8_t kSequenceStart = 0xb3;
constexpr uint8_t kExtensionStart = 0xb5; // after a sequence header, MPEG-2's
constexpr uint8_t kGroupStart = 0xb8;
constexpr uint8_t kSystemEnd = 0xb9;
constexpr uint8_t kPackStart = 0xba;

/** The next start code at or after `from`, or the end. */
size_t nextStart(const std::vector<uint8_t> &data, size_t from) {
    // By its 1, the rarest of its bytes.
    for (size_t at = from + 2; at < data.size(); ++at) {
        const void *found = std::memchr(data.data() + at, 1, data.size() - at);
        if (!found)
            break;
        at = size_t(static_cast<const uint8_t *>(found) - data.data());
        if (data[at - 1] == 0 && data[at - 2] == 0)
            return at + 1 < data.size() ? at - 2 : data.size();
    }
    return data.size();
}

// Where a packet's data starts, past its header: stuffing, the decoder's
// buffer's size, and when it's shown and decoded.
size_t packetData(const std::vector<uint8_t> &file, size_t at, size_t end) {
    while (at < end && file[at] == 0xff)
        ++at;
    if (at < end && file[at] >> 6 == 1)
        at += 2;
    if (at >= end)
        return end;
    switch (file[at] >> 4) {
    case 2:
        at += 5;
        break;
    case 3:
        at += 10;
        break;
    default:
        at += 1;
        break;
    }
    return std::min(at, end);
}

} // namespace

bool Film::matches(const std::vector<uint8_t> &file) {
    return file.size() > 4 && file[0] == 0 && file[1] == 0 && file[2] == 1 &&
           (file[3] == kPackStart || file[3] == kSequenceStart);
}

Error Film::open(std::vector<uint8_t> file) {
    *this = {};
    if (!matches(file))
        return Error::fail("not an MPEG film");
    if (file[3] == kSequenceStart)
        _video = std::move(file);
    else if (Error e = separate(std::move(file)))
        return e;
    return list();
}

// Takes the first video and the first sound stream out of a program stream.
Error Film::separate(std::vector<uint8_t> file) {
    constexpr size_t kPackSize = 12;
    std::vector<uint8_t> sound;
    uint8_t videoStream = 0;
    uint8_t soundStream = 0;
    size_t kept = 0; // the video's, at the file's start: always behind what's read
    for (size_t at = nextStart(file, 0); at < file.size(); at = nextStart(file, at)) {
        const uint8_t code = file[at + 3];
        if (code == kPackStart) {
            if (at + 4 < file.size() && file[at + 4] >> 6 == 1)
                return Error::fail("MPEG-2 isn't read");
            at += kPackSize;
            continue;
        }
        if (code <= kSystemEnd) {
            at += 4;
            continue;
        }
        if (at + 6 > file.size())
            break;
        const size_t end = std::min(at + 6 + (size_t(file[at + 4]) << 8 | file[at + 5]), file.size());
        const bool isVideo = code >> 4 == 0xe;
        const bool isSound = code >> 5 == 6; // 0xc0 to 0xdf
        uint8_t &stream = isVideo ? videoStream : soundStream;
        if ((isVideo || isSound) && (stream == 0 || stream == code)) {
            stream = code;
            const size_t from = packetData(file, at + 6, end);
            if (isVideo) {
                std::memmove(file.data() + kept, file.data() + from, end - from);
                kept += end - from;
            } else {
                sound.insert(sound.end(), file.begin() + std::ptrdiff_t(from), file.begin() + std::ptrdiff_t(end));
            }
        }
        at = end;
    }
    if (!sound.empty())
        _sound = std::make_shared<const std::vector<uint8_t>>(std::move(sound));
    file.resize(kept);
    _video = std::move(file);
    return Error::success();
}

// Finds the pictures, and the order they're shown in.
Error Film::list() {
    size_t openPicture = SIZE_MAX;
    const auto close = [&](size_t at) {
        if (openPicture != SIZE_MAX)
            _pictures[openPicture].size = at - _pictures[openPicture].at;
        openPicture = SIZE_MAX;
    };
    for (size_t at = nextStart(_video, 0); at < _video.size(); at = nextStart(_video, at + 4)) {
        const uint8_t code = _video[at + 3];
        const size_t data = at + 4;
        if (code == kExtensionStart && _pictures.empty())
            return Error::fail("MPEG-2 isn't read");
        if (code == kPictureStart || code == kSequenceStart || code == kGroupStart)
            close(at);
        if (code == kSequenceStart) {
            Sequence sequence;
            if (!sequence.read(_video.data() + data, _video.size() - data))
                continue;
            if (_sequences.empty()) {
                _width = sequence.width;
                _height = sequence.height;
                _frameMs = sequence.frameMs;
            }
            if (sequence.width == _width && sequence.height == _height)
                _sequences.push_back(sequence);
        } else if (code == kPictureStart && !_sequences.empty() && data + 1 < _video.size()) {
            const int type = _video[data + 1] >> 3 & 7;
            if (type < kIntra || type > kBidirectional || (_pictures.empty() && type != kIntra))
                continue;
            openPicture = _pictures.size();
            _pictures.push_back({data, 0, _sequences.size() - 1, PictureType(type)});
        }
    }
    close(_video.size());
    if (_pictures.empty())
        return Error::fail("no MPEG-1 pictures");
    // A B picture is shown as it comes, the others once the next of them does.
    size_t held = SIZE_MAX;
    for (size_t i = 0; i < _pictures.size(); ++i) {
        if (_pictures[i].type == kBidirectional) {
            _shownOrder.push_back(i);
            continue;
        }
        if (held != SIZE_MAX)
            _shownOrder.push_back(held);
        held = i;
    }
    _shownOrder.push_back(held);
    return Error::success();
}

bool Film::decodeCoded(size_t coded) {
    const Picture &picture = _pictures[coded];
    if (picture.sequence != _sequence)
        _decoder.setSequence(_sequences[picture.sequence]);
    _sequence = picture.sequence;
    if (!_decoder.decode(_video.data() + picture.at, picture.size))
        return false;
    if (picture.type != kBidirectional)
        _older = std::exchange(_newer, coded);
    return true;
}

bool Film::decode(int frame) {
    if (frame < 0 || frame >= frames())
        return false;
    const size_t wanted = _shownOrder[size_t(frame)];
    if (wanted == _newer) {
        _decoder.recall();
        return true;
    }
    const bool isBetween = _pictures[wanted].type == kBidirectional;
    // The I and P pictures it's made from, back to an I: a B picture's two.
    std::vector<size_t> needed;
    int still = isBetween ? 2 : _pictures[wanted].type == kPredicted ? 1 : 0;
    for (size_t i = wanted; still > 0 && i-- > 0;) {
        if (_pictures[i].type == kBidirectional)
            continue;
        needed.push_back(i);
        // A P picture's own, unless it was wanted already.
        --still;
        if (_pictures[i].type == kPredicted)
            still = std::max(still, 1);
    }
    std::reverse(needed.begin(), needed.end());
    // It goes on from what the decoder has, where that's one of them; with
    // both of a B picture's, if it's the later.
    const auto held = std::find(needed.begin(), needed.end(), _newer);
    const bool goesOn = held != needed.end() && !(isBetween && needed.size() > 1 && held == needed.end() - 1 &&
                                                  _older != needed[needed.size() - 2]);
    if (goesOn) {
        needed.erase(needed.begin(), held + 1);
    } else {
        _decoder.forget();
        _newer = SIZE_MAX;
    }
    return std::all_of(needed.begin(), needed.end(), [this](size_t i) { return decodeCoded(i); }) &&
           decodeCoded(wanted);
}

} // namespace reluva::mpeg1
