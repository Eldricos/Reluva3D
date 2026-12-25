// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Laying out messages (docs/engines/agi/games/mumg/systems/text.md).

#include "engines/agi/graphics/text.h"

#include <algorithm>
#include <utility>

namespace reluva::agi {

namespace {

// Lines past what a window holds are left off, or a string with itself in
// it would never end.
constexpr int kMostLines = 40;
constexpr int kMostDepth = 8;
constexpr size_t kMostZeros = 10;

/** Follows the original's own steps (0x1f91), which show in where a line breaks. */
class TextLayout {
public:
    TextLayout(int width, const TextValues &values) : _values(values), _width(size_t(std::max(1, width))) {}

    TextBlock run(std::string_view message) {
        add(message, 0);
        endLine();
        return std::move(_block);
    }

private:
    void add(std::string_view message, int depth) {
        for (size_t at = 0; at < message.size() && _block.lines < kMostLines;) {
            const char character = message[at++];
            if (character == '%') {
                addValue(message, at, depth);
            } else if (character == '\n') {
                _block.text += character;
                endLine();
            } else if (character == '\\') {
                if (at < message.size())
                    put(message[at++]);
            } else {
                if (character == ' ')
                    _space = _block.text.size();
                put(character);
            }
        }
    }

    // Any other letter after the % is left out with it.
    void addValue(std::string_view message, size_t &at, int depth) {
        if (at >= message.size())
            return;
        const char kind = message[at++];
        std::string value;
        switch (kind) {
        case 'v': {
            value = std::to_string(_values.variable(number(message, at)));
            if (at < message.size() && message[at] == '|') {
                const auto digits = std::min(size_t(number(message, ++at)), kMostZeros);
                value.insert(0, digits - std::min(digits, value.size()), '0');
            }
            break;
        }
        case 's':
            value = _values.string(number(message, at));
            break;
        case 'm':
            value = _values.message(number(message, at));
            break;
        case 'g':
            value = _values.commonMessage(number(message, at));
            break;
        case 'w':
            value = _values.word(number(message, at));
            break;
        case 'o':
            value = _values.itemName(_values.variable(number(message, at)));
            break;
        default:
            return;
        }
        if (depth < kMostDepth)
            add(value, depth + 1);
    }

    static int number(std::string_view message, size_t &at) {
        uint16_t value = 0;
        while (at < message.size() && message[at] >= '0' && message[at] <= '9')
            value = uint16_t(value * 10 + (message[at++] - '0'));
        return value;
    }

    void put(char character) {
        _block.text += character;
        // A line is broken as soon as it's as wide as it may be, even when
        // nothing more comes.
        if (++_length < _width)
            return;
        if (_space == std::string::npos) {
            _block.text += '\n';
            endLine();
            return;
        }
        std::string rest = _block.text.substr(_space + 1);
        rest.erase(0, std::min(rest.find_first_not_of(' '), rest.size()));
        _length -= _block.text.size() - _space;
        _block.text.resize(_space);
        endLine();
        _block.text += '\n' + rest;
        _length = rest.size();
    }

    void endLine() {
        ++_block.lines;
        _block.columns = std::max(_block.columns, int(_length));
        _length = 0;
        _space = std::string::npos;
    }

    const TextValues &_values;
    const size_t _width;
    TextBlock _block;
    size_t _length = 0;                // the line's so far
    size_t _space = std::string::npos; // the line's last, where it can be broken
};

} // namespace

TextBlock layOutText(std::string_view message, int width, const TextValues &values) {
    return TextLayout(width, values).run(message);
}

} // namespace reluva::agi
