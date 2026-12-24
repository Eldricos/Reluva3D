// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/formats/block_text.h"

#include "common/text.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::starfighter {

namespace {

struct Token {
    enum class Kind { kWord, kQuoted, kMark, kEnd };
    Kind kind = Kind::kEnd;
    std::string text;
    size_t at = 0;
    bool is(char mark) const { return kind == Kind::kMark && text[0] == mark; }
};

class BlockReader {
public:
    explicit BlockReader(std::string_view text) : _text(text) { advance(); }

    Error read(std::vector<Block> &out) {
        bool whole = true;
        while (whole && _ok && _now.kind == Token::Kind::kWord) {
            Block block;
            block.type = take();
            whole = _now.is('{') && body(block, 0);
            out.push_back(std::move(block));
        }
        if (whole && _ok && _now.kind == Token::Kind::kEnd)
            return Error::success();
        const auto line = std::count(_text.begin(), _text.begin() + std::ptrdiff_t(_now.at), '\n') + 1;
        return Error::fail("line " + std::to_string(line) + " isn't right");
    }

private:
    static constexpr int kDeepest = 100; // the game's go to about 10

    static bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
    static bool isMark(char c) { return c == '{' || c == '}' || c == '[' || c == ']'; }

    void skipBetween() {
        while (_pos < _text.size()) {
            if (isSpace(_text[_pos]))
                ++_pos;
            else if (_text[_pos] == '#' || _text.substr(_pos, 2) == "//")
                _pos = std::min(_text.find('\n', _pos), _text.size());
            else
                break;
        }
    }

    void advance() {
        skipBetween();
        _now = {Token::Kind::kEnd, "", _pos};
        if (_pos >= _text.size())
            return;
        const char c = _text[_pos];
        if (isMark(c)) {
            _now = {Token::Kind::kMark, std::string(1, c), _pos++};
        } else if (c == '"') {
            _now.kind = Token::Kind::kQuoted;
            for (++_pos; _pos < _text.size() && _text[_pos] != '"'; ++_pos) {
                if (_text[_pos] == '\\' && _pos + 1 < _text.size())
                    ++_pos;
                _now.text += _text[_pos];
            }
            _ok = _ok && _pos < _text.size();
            ++_pos;
        } else {
            _now.kind = Token::Kind::kWord;
            while (_pos < _text.size() && !isSpace(_text[_pos]) && !isMark(_text[_pos]) && _text[_pos] != '"' &&
                   _text[_pos] != '#')
                _now.text += _text[_pos++];
        }
    }

    std::string take() {
        std::string text = std::move(_now.text);
        advance();
        return text;
    }

    // From its { to past its }.
    bool body(Block &out, int depth) {
        if (depth > kDeepest)
            return false;
        advance();
        while (_ok && _now.kind == Token::Kind::kWord) {
            Block::Field field;
            field.name = take();
            if (_now.is('{')) {
                Block block;
                block.type = field.name;
                if (!body(block, depth + 1))
                    return false;
                field.blocks.push_back(std::move(block));
            } else {
                // A value, then any more in quotes or brackets, which belong to it too.
                do {
                    if (!value(field, depth))
                        return false;
                } while (_now.kind == Token::Kind::kQuoted || _now.is('['));
            }
            out.fields.push_back(std::move(field));
        }
        if (!_ok || !_now.is('}'))
            return false;
        advance();
        return true;
    }

    bool value(Block::Field &field, int depth) {
        if (_now.is('[')) {
            if (depth > kDeepest)
                return false;
            advance();
            while (_ok && !_now.is(']'))
                if (!value(field, depth + 1))
                    return false;
            advance();
            return _ok;
        }
        if (_now.kind != Token::Kind::kWord && _now.kind != Token::Kind::kQuoted)
            return false;
        std::string word = take();
        if (!_now.is('{')) {
            field.words.push_back(std::move(word));
            return true;
        }
        Block block;
        block.type = std::move(word);
        if (!body(block, depth + 1))
            return false;
        field.blocks.push_back(std::move(block));
        return true;
    }

    std::string_view _text;
    size_t _pos = 0;
    Token _now;
    bool _ok = true;
};

} // namespace

const Block::Field *Block::field(std::string_view name) const {
    const auto it = std::find_if(fields.begin(), fields.end(),
                                 [&](const Field &f) { return text::equalsIgnoreCase(f.name, name); });
    return it != fields.end() ? &*it : nullptr;
}

std::string Block::word(std::string_view name) const {
    const Field *f = field(name);
    return f && !f->words.empty() ? f->words[0] : std::string();
}

std::vector<float> Block::numbers(std::string_view name) const {
    std::vector<float> out;
    if (const Field *f = field(name))
        for (const std::string &word : f->words)
            out.push_back(std::strtof(word.c_str(), nullptr));
    return out;
}

Error readBlocks(std::string_view text, std::vector<Block> &out) {
    out.clear();
    Error err = BlockReader(text).read(out);
    if (err)
        out.clear();
    return err;
}

} // namespace reluva::starfighter
