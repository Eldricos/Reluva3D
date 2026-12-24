// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Read from the 1.05 patch's storm.dll (StarCraft), whose addresses these are.

#include "common/mpq_sound.h"

#include "audio/ima.h"
#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <utility>

namespace reluva {

namespace {

// The tree's own two values, after the 256 bytes.
constexpr int kEnd = 0x100;
constexpr int kNewValue = 0x101;

/** Starting weights of the ADPCM codes 0x00.., 0x40.. and 0x80..; the other bytes start with none. */
struct Weights {
    uint8_t kind; ///< The number the data starts with.
    std::span<const uint8_t> up;
    std::span<const uint8_t> down;
    std::span<const uint8_t> steps;
};

// By the table of weights (0x1502a638), 258 bytes a kind.
constexpr uint8_t kUp6[] = {195, 203, 245, 65, 255, 123, 247, 33};
constexpr uint8_t kDown6[] = {191, 204, 242, 64, 253, 124, 247, 34};
constexpr uint8_t kSteps6[] = {122, 70};
constexpr uint8_t kUp7[] = {195, 217, 239, 61, 249, 124, 233, 30, 253, 171, 241, 44, 252, 91, 254, 23};
constexpr uint8_t kDown7[] = {189, 217, 236, 61, 245, 125, 232, 29, 251, 174, 240, 44, 251, 92, 255, 24};
constexpr uint8_t kSteps7[] = {112, 108};
constexpr uint8_t kUp8[] = {186, 197, 218, 51, 227, 109, 216, 24, 229, 148, 218, 35, 223, 74, 209, 16,
                            238, 175, 228, 44, 234, 90,  222, 21, 244, 135, 233, 33, 246, 67, 252, 18};
constexpr uint8_t kDown8[] = {176, 199, 216, 51, 227, 107, 214, 24, 231, 149, 216, 35, 219, 73, 208, 17,
                              233, 178, 226, 43, 232, 92,  221, 21, 241, 135, 231, 32, 247, 68, 255, 19};
constexpr uint8_t kSteps8[] = {95, 158};
constexpr Weights kWeights[] = {{6, kUp6, kDown6, kSteps6}, {7, kUp7, kDown7, kSteps7}, {8, kUp8, kDown8, kSteps8}};

/** Bits from the lowest of each byte; past the end they're 0, and ended() says so. */
class Bits {
public:
    explicit Bits(std::span<const uint8_t> data) : _data(data) {}

    unsigned bit() {
        const size_t byte = _at / 8;
        if (byte >= _data.size()) {
            _ended = true;
            return 0;
        }
        return _data[byte] >> (_at++ % 8) & 1;
    }
    unsigned byte() {
        unsigned value = 0;
        for (int i = 0; i < 8; ++i)
            value |= bit() << i;
        return value;
    }
    bool ended() const { return _ended; }

private:
    std::span<const uint8_t> _data;
    size_t _at = 0;
    bool _ended = false;
};

/**
 * The Huffman tree, with its nodes also in a list from the heaviest (the
 * root) to the lightest. A pair of brothers are neighbours in the list, so a
 * node keeps only its lighter child: the other is the one before it.
 */
class Tree {
public:
    explicit Tree(const Weights &weights) { // 0x15006a50
        const auto add = [&](int from, std::span<const uint8_t> list) {
            for (const uint8_t weight : list)
                insert(newNode(from++, weight), _last);
        };
        add(0, weights.up);
        add(0x40, weights.down);
        add(0x80, weights.steps);
        for (const int value : {kEnd, kNewValue})
            link(newNode(value, 1), _last);
        for (int light = _last; _nodes[light].before != kNone;) {
            const int heavy = _nodes[light].before;
            const int parent = newNode(kNone, _nodes[light].weight + _nodes[heavy].weight);
            _nodes[parent].child = light;
            _nodes[light].parent = _nodes[heavy].parent = parent;
            insert(parent, _nodes[heavy].before);
            light = _nodes[heavy].before;
        }
    }

    /** The value the next bits stand for. */
    int read(Bits &bits) const {
        int node = _first;
        while (_nodes[node].child != kNone) {
            node = _nodes[node].child;
            if (bits.bit())
                node = _nodes[node].before;
        }
        return _nodes[node].value;
    }

    /** Whether a byte is in the tree. */
    bool has(int value) const { return _leaves[value] != kNone; }

    /** Puts a byte in: the lightest leaf becomes the parent of itself and the byte's. (0x150068b0) */
    void addValue(int value) {
        const int parent = _last;
        const int old = newNode(_nodes[parent].value, _nodes[parent].weight);
        const int leaf = newNode(value, 0);
        _nodes[parent].child = leaf;
        _nodes[old].parent = _nodes[leaf].parent = parent;
        link(old, _last);
        link(leaf, _last);
        // The original counts the byte once as it's put in and once as it's used (0x15006f46).
        count(value);
        count(value);
    }

private:
    static constexpr int kNone = -1;

    struct Node {
        int value = kNone;
        unsigned weight = 0;
        int parent = kNone;
        int child = kNone;
        int before = kNone;
        int after = kNone;
    };

    int newNode(int value, unsigned weight) {
        Node &node = _nodes[_used];
        node.value = value;
        node.weight = weight;
        if (value != kNone)
            _leaves[value] = _used;
        return _used++;
    }

    /** Puts a node in the list after `before` (kNone: first). */
    void link(int node, int before) {
        const int after = before == kNone ? _first : _nodes[before].after;
        _nodes[node].before = before;
        _nodes[node].after = after;
        (before == kNone ? _first : _nodes[before].after) = node;
        (after == kNone ? _last : _nodes[after].before) = node;
    }

    void unlink(int node) {
        const auto [before, after] = std::pair(_nodes[node].before, _nodes[node].after);
        (before == kNone ? _first : _nodes[before].after) = after;
        (after == kNone ? _last : _nodes[after].before) = before;
    }

    /**
     * link(), as near `from` as keeps the list in order: after a node of the same weight, but for the heaviest's,
     * which it goes before.
     */
    void insert(int node, int from) {
        if (_first == kNone || _nodes[node].weight >= _nodes[_first].weight)
            from = kNone;
        while (from != kNone && _nodes[from].weight < _nodes[node].weight)
            from = _nodes[from].before;
        link(node, from);
    }

    /** Adds one to a value's weight and to those over it, changing places to keep the list in order. */
    void count(int value) {
        for (int node = _leaves[value]; node != kNone; node = _nodes[node].parent) {
            const unsigned weight = ++_nodes[node].weight;
            int other = node;
            while (_nodes[other].before != kNone && _nodes[_nodes[other].before].weight < weight)
                other = _nodes[other].before;
            if (other != node)
                swap(node, other);
        }
    }

    /** Changes the places of two nodes, in the list and in the tree. */
    void swap(int node, int other) {
        const int before = _nodes[other].before;
        unlink(other);
        link(other, node);
        unlink(node);
        link(node, before);
        int &mine = _nodes[_nodes[node].parent].child;
        int &its = _nodes[_nodes[other].parent].child;
        const bool lighter = mine == node;
        const bool otherLighter = its == other;
        if (lighter)
            mine = other;
        if (otherLighter)
            its = node;
        std::swap(_nodes[node].parent, _nodes[other].parent);
    }

    // Every value a leaf, and one fewer above them.
    std::array<Node, 2 * (kNewValue + 1) - 1> _nodes;
    std::array<int, kNewValue + 1> _leaves = [] {
        std::array<int, kNewValue + 1> none;
        none.fill(kNone);
        return none;
    }();
    int _used = 0;
    int _first = kNone;
    int _last = kNone;
};

// How a code's low five bits change the step (0x1502af4c).
constexpr int kStepChanges[32] = {-1, 0, -1, 4, -1, 2, -1, 6, -1, 1, -1, 5, -1, 3, -1, 7,
                                  -1, 1, -1, 5, -1, 3, -1, 7, -1, 2, -1, 4, -1, 6, -1, 8};
constexpr int kLastStep = 88;
constexpr int kFirstStep = 44;

} // namespace

bool unpackMpqHuffman(std::span<const uint8_t> data, size_t size, std::vector<uint8_t> &out) {
    if (data.empty())
        return false;
    const auto *const weights = std::ranges::find(kWeights, data[0], &Weights::kind);
    if (weights == std::end(kWeights))
        return false;
    Tree tree(*weights);
    Bits bits(data.subspan(1));
    for (const size_t end = out.size() + size; out.size() < end;) {
        int value = tree.read(bits);
        if (value == kNewValue) {
            value = int(bits.byte());
            if (tree.has(value))
                return false;
            tree.addValue(value);
        }
        if (bits.ended())
            return false;
        if (value == kEnd)
            break;
        out.push_back(uint8_t(value));
    }
    return true;
}

bool unpackMpqAdpcm(std::span<const uint8_t> data, int channels, size_t size, std::vector<uint8_t> &out) {
    struct Channel {
        int sample = 0;
        int step = kFirstStep;
    };
    std::array<Channel, 2> state;
    const size_t count = size_t(channels);
    if (channels < 1 || channels > 2 || data.size() < 2 + count * 2 || data[1] > 31)
        return false;
    // How far a step is shifted for the part of it every code adds; the byte before isn't read.
    const int shift = data[1];
    const size_t end = out.size() + size;
    const auto put = [&](int sample) {
        out.push_back(uint8_t(sample));
        out.push_back(uint8_t(sample >> 8));
    };
    for (size_t c = 0; c < count; ++c) {
        state[c].sample = int16_t(readLE16(&data[2 + c * 2]));
        if (out.size() + 2 > end)
            return true;
        put(state[c].sample);
    }
    size_t turn = count - 1;
    for (const uint8_t code : data.subspan(2 + count * 2)) {
        turn = count - 1 - turn;
        Channel &channel = state[turn];
        if (code > 0x80) {
            // A bigger or a smaller step, and the same channel's turn again. A code over 0x82 only passes the turn.
            if (code == 0x81)
                channel.step = std::min(channel.step + 8, kLastStep);
            else if (code == 0x82)
                channel.step = std::max(channel.step - 8, 0);
            if (code <= 0x82)
                turn = count - 1 - turn;
            continue;
        }
        if (out.size() + 2 > end)
            break;
        if (code == 0x80) {
            channel.step = std::max(channel.step - 1, 0);
        } else {
            const int step = audio::kImaSteps[channel.step];
            int change = step >> shift;
            for (int bit = 0; bit < 6; ++bit)
                if (code >> bit & 1)
                    change += step >> bit;
            const int sample = code & 0x40 ? channel.sample - change : channel.sample + change;
            channel.sample = std::clamp(sample, -32768, 32767);
            channel.step = std::clamp(channel.step + kStepChanges[code & 0x1f], 0, kLastStep);
        }
        put(channel.sample);
    }
    return true;
}

} // namespace reluva
