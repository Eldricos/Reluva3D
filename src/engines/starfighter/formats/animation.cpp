// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/formats/animation.h"

#include "common/text.h"
#include "engines/starfighter/formats/data_reader.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace reluva::starfighter {

namespace {

// The keys around `time`, and how far it is from the first to the second.
template<typename Key>
struct Between {
    const Key &before;
    const Key &after;
    float part;
};
template<typename Key>
Between<Key> keysAround(const std::vector<Key> &keys, float time) {
    const auto after =
        std::upper_bound(keys.begin(), keys.end(), time, [](float t, const Key &key) { return t < key.time; });
    if (after == keys.begin())
        return {keys.front(), keys.front(), 0};
    if (after == keys.end())
        return {keys.back(), keys.back(), 0};
    const Key &before = *(after - 1);
    return {before, *after, (time - before.time) / (after->time - before.time)};
}

Vector valueAt(const std::vector<Animation::VectorKey> &keys, float time) {
    const auto [a, b, t] = keysAround(keys, time);
    return {a.value.x + (b.value.x - a.value.x) * t, a.value.y + (b.value.y - a.value.y) * t,
            a.value.z + (b.value.z - a.value.z) * t};
}

// A key's numbers: its time, then its values.
template<size_t N>
using Numbers = std::array<float, N>;

template<size_t N>
std::vector<Numbers<N>> readKeys(DataReader &in) {
    std::vector<Numbers<N>> keys;
    for (size_t left = in.word(); left > 0 && in.ok(); --left)
        for (float &value : keys.emplace_back())
            value = in.number();
    return keys;
}

std::vector<Animation::VectorKey> vectorKeys(const std::vector<Numbers<4>> &keys) {
    std::vector<Animation::VectorKey> out;
    for (const auto &[time, x, y, z] : keys)
        out.push_back({time, {x, y, z}});
    return out;
}

// Each key is a further turn about an axis of the parent's; the axis is
// stored pointing the other way (0x10029a33).
std::vector<Animation::TurnKey> turnKeys(const std::vector<Numbers<5>> &keys) {
    std::vector<Animation::TurnKey> out;
    Matrix turn;
    for (const auto &[time, x, y, z, angle] : keys) {
        const Vector axis{-x, -y, -z};
        if (angle != 0)
            turn = turnAbout(axis, angle) * turn;
        out.push_back({time, axis, angle, turn});
    }
    return out;
}

// Version 1.1: the same in text.
class TextReader {
public:
    explicit TextReader(std::string_view text) : _lines(text::split(text, '\n')) {}

    bool read(Animation &out) {
        _at = 2;
        const int ranges = std::atoi(line().c_str());
        for (int left = ranges; left > 0; --left) {
            const std::vector<std::string> words = wordsOf(line());
            if (words.size() < 7)
                return false;
            // The words after "starts itself" and "linear" aren't known.
            out.ranges.push_back({words[0], number(words[1]), number(words[2]), words[3] == "true", words[5] == "loop",
                                  words[6] == "linear"});
        }
        out.positions = vectorKeys(keys<4>("POS_SMP"));
        out.turns = turnKeys(keys<5>("ROT_SMP"));
        out.scales = vectorKeys(keys<4>("SCALE_SMP"));
        // None of the game's has scripts in it, so how they'd be written isn't known.
        const std::vector<std::string> scripts = wordsOf(line());
        return _ok && scripts == std::vector<std::string>{"SCRIPT_KEYS", "0"};
    }

private:
    static float number(const std::string &s) { return std::strtof(s.c_str(), nullptr); }

    static std::vector<std::string> wordsOf(const std::string &line) {
        std::vector<std::string> words = text::split(line, ',');
        for (std::string &word : words)
            word = text::trim(word);
        return words;
    }

    std::string line() { return _at < _lines.size() ? text::trim(_lines[_at++]) : std::string(); }

    template<size_t N>
    std::vector<Numbers<N>> keys(const char *name) {
        std::vector<Numbers<N>> out;
        const std::vector<std::string> head = wordsOf(line());
        if (head.size() != 2 || head[0] != name)
            _ok = false;
        for (int left = _ok ? std::atoi(head[1].c_str()) : 0; left > 0 && _ok; --left) {
            const std::vector<std::string> words = wordsOf(line());
            _ok = words.size() == N;
            for (size_t i = 0; i < N && _ok; ++i)
                (i == 0 ? out.emplace_back() : out.back())[i] = number(words[i]);
        }
        return out;
    }

    std::vector<std::string> _lines;
    size_t _at = 0;
    bool _ok = true;
};

} // namespace

float Animation::length() const {
    float end = 0;
    if (!positions.empty())
        end = std::max(end, positions.back().time);
    if (!turns.empty())
        end = std::max(end, turns.back().time);
    if (!scales.empty())
        end = std::max(end, scales.back().time);
    return end;
}

Placement Animation::at(float time, const Placement &rest) const {
    Placement out = rest;
    if (!positions.empty())
        out.position = valueAt(positions, time);
    if (!turns.empty()) {
        const auto [a, b, t] = keysAround(turns, time);
        const Matrix turn = t > 0 ? turnAbout(b.axis, b.angle * t) * a.turn : a.turn;
        out.turn = turn * rest.turn;
    }
    if (!scales.empty())
        out.turn = out.turn * stretch(valueAt(scales, time));
    return out;
}

Error readAnimation(std::span<const uint8_t> data, Animation &out) {
    out = {};
    DataReader in(data);
    const std::string mark = in.textTo("\r\n");
    const std::string version = in.textTo("\r\n");
    if (mark != "ANI" || (version != "2.0" && version != "1.1"))
        return Error::fail("isn't an ANI 1.1 or 2.0 file");
    if (version == "1.1") {
        if (TextReader({reinterpret_cast<const char *>(data.data()), data.size()}).read(out))
            return Error::success();
        out = {};
        return Error::fail("the animation is damaged");
    }
    for (size_t left = in.word(); left > 0 && in.ok(); --left) {
        Animation::Range range;
        range.name = in.textTo("\r\n");
        range.start = in.number();
        range.end = in.number();
        range.startsItself = in.byte() != 0;
        range.loops = in.byte() != 0;
        range.linear = in.byte() != 0;
        out.ranges.push_back(std::move(range));
    }
    out.positions = vectorKeys(readKeys<4>(in));
    out.turns = turnKeys(readKeys<5>(in));
    out.scales = vectorKeys(readKeys<4>(in));
    for (size_t left = in.word(); left > 0 && in.ok(); --left) {
        Animation::Script script;
        script.time = in.number();
        script.text = in.text(in.word());
        out.scripts.push_back(std::move(script));
    }
    // One of the game's (r02o-cam3dummy.ani) has a line's end left over.
    if (!in.finished() && (!in.textTo("\r\n").empty() || !in.finished())) {
        out = {};
        return Error::fail("the animation is damaged");
    }
    return Error::success();
}

} // namespace reluva::starfighter
