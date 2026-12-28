// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/state.h"

#include "common/md5.h"

#include <algorithm>

namespace reluva {

namespace {

// A run of zeros worth writing short: below this, a run's length costs
// more than its bytes.
constexpr size_t kShortRun = 16;

// The file's first bytes, which no other file of Reluva's starts with.
constexpr std::string_view kMark = "Reluva saved machine";

} // namespace

std::vector<uint8_t> SavedState::seal(std::string_view kind, uint32_t version, const std::vector<uint8_t> &contents) {
    SavedState s = saving();
    std::string mark(kMark);
    std::string k(kind);
    uint64_t length = contents.size();
    Md5 md5;
    md5.update(contents.data(), contents.size());
    std::array<uint8_t, 16> digest = md5.digest();
    s.io(mark);
    s.io(k);
    s.io(version);
    s.io(length);
    s.io(digest);
    std::vector<uint8_t> out = s.take();
    out.insert(out.end(), contents.begin(), contents.end());
    return out;
}

Error SavedState::unseal(std::span<const uint8_t> file, std::string_view kind, uint32_t version,
                         std::span<const uint8_t> &contents) {
    SavedState s = loading(file);
    std::string mark;
    std::string k;
    uint32_t v = 0;
    uint64_t length = 0;
    std::array<uint8_t, 16> digest{};
    s.io(mark);
    if (s.error() || mark != kMark)
        return Error::fail("it isn't a machine Reluva saved");
    s.io(k);
    s.io(v);
    s.io(length);
    s.io(digest);
    if (s.error())
        return Error::fail("it's cut short");
    if (k != kind)
        return Error::fail("it's another kind of machine's (" + k + ")");
    if (v != version)
        return Error::fail("it was saved by another version of Reluva");
    if (length != s.remaining())
        return Error::fail("it's cut short or has more than it should");
    contents = file.subspan(file.size() - s.remaining());
    Md5 md5;
    md5.update(contents.data(), contents.size());
    if (md5.digest() != digest)
        return Error::fail("it has changed since it was saved");
    return Error::success();
}

bool SavedState::take(void *to, size_t size) {
    if (!_error.empty() || size > remaining()) {
        fail("the state ends early");
        std::memset(to, 0, size);
        return false;
    }
    std::memcpy(to, _in.data() + _at, size);
    _at += size;
    return true;
}

void SavedState::number(uint64_t &v, size_t size) {
    uint8_t b[8] = {};
    if (_loading) {
        take(b, size);
        v = 0;
        for (size_t i = 0; i < size; ++i)
            v |= uint64_t(b[i]) << (8 * i);
        return;
    }
    for (size_t i = 0; i < size; ++i)
        _out.push_back(uint8_t(v >> (8 * i)));
}

void SavedState::part(std::string_view name) {
    std::string s(name);
    std::string got = s;
    io(got);
    if (_loading && got != s)
        fail("the state has " + (got.empty() ? std::string("nothing") : "\"" + got + "\"") + " where \"" + s +
             "\" should be");
}

void SavedState::io(std::string &s) {
    uint32_t n = uint32_t(s.size());
    io(n);
    if (_loading) {
        if (n > remaining()) {
            fail("a string longer than the state");
            n = 0;
        }
        s.assign(n, '\0');
        if (n)
            take(s.data(), n);
        return;
    }
    _out.insert(_out.end(), s.begin(), s.end());
}

void SavedState::io(std::vector<uint8_t> &v) {
    uint64_t n = v.size();
    io(n);
    if (_loading) {
        if (n > remaining()) {
            fail("a list longer than the state");
            n = 0;
        }
        v.assign(size_t(n), 0);
    }
    bytes(v.data(), v.size());
}

void SavedState::io(std::vector<bool> &v) {
    std::vector<uint8_t> bits(v.begin(), v.end());
    io(bits);
    if (_loading)
        v.assign(bits.begin(), bits.end());
}

void SavedState::bytes(void *data, size_t size) {
    if (_loading) {
        take(data, size);
        return;
    }
    const auto *p = static_cast<const uint8_t *>(data);
    _out.insert(_out.end(), p, p + size);
}

// As runs: a count of bytes as they are, then a count of zeros, till the end.
void SavedState::memory(uint8_t *data, size_t size) {
    uint64_t total = size;
    io(total);
    if (_loading && total != size) {
        fail("a block of memory of another size");
        return;
    }
    size_t at = 0;
    while (at < size && _error.empty()) {
        uint64_t literal = 0;
        uint64_t zeros = 0;
        if (!_loading) {
            size_t end = at;
            while (end < size) {
                uint8_t *zero = std::find(data + end, data + size, uint8_t(0));
                uint8_t *after = std::find_if(zero, data + size, [](uint8_t b) { return b != 0; });
                if (size_t(after - zero) >= kShortRun || after == data + size) {
                    literal = uint64_t(zero - (data + at));
                    zeros = uint64_t(after - zero);
                    break;
                }
                end = size_t(after - data);
            }
        }
        io(literal);
        io(zeros);
        if (literal + zeros > size - at || (literal + zeros == 0)) {
            fail("a block of memory that doesn't add up");
            return;
        }
        bytes(data + at, size_t(literal));
        if (_loading)
            std::memset(data + at + literal, 0, size_t(zeros));
        at += size_t(literal + zeros);
    }
}

} // namespace reluva
