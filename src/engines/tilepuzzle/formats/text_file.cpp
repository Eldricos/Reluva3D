// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/text_file.h"

#include "common/fs.h"
#include "common/save_replace.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>

namespace reluva::tilepuzzle {

namespace {

constexpr std::uintmax_t kLongestFile = 1 << 20;

} // namespace

bool LineReader::nextRaw() {
    if (_rest.empty())
        return false;
    const size_t end = std::min(_rest.find('\n'), _rest.size());
    _line = _rest.substr(0, end);
    _rest.remove_prefix(std::min(end + 1, _rest.size()));
    if (!_line.empty() && _line.back() == '\r')
        _line.remove_suffix(1);
    ++_number;
    return true;
}

bool LineReader::next() {
    while (nextRaw())
        if (!_line.empty() && !_line.starts_with("//"))
            return true;
    return false;
}

Error LineReader::fail(const std::string &why) const {
    return Error::fail("line " + std::to_string(_number) + ": " + why);
}

bool splitKey(std::string_view line, std::string_view &key, std::string_view &value) {
    const size_t colon = line.find(':');
    if (colon == 0 || colon == std::string_view::npos || line.substr(0, colon).find(' ') != std::string_view::npos)
        return false;
    key = line.substr(0, colon);
    value = line.substr(colon + 1);
    while (!value.empty() && value.front() == ' ')
        value.remove_prefix(1);
    while (!value.empty() && value.back() == ' ')
        value.remove_suffix(1);
    return true;
}

std::vector<std::string_view> splitWords(std::string_view line) {
    std::vector<std::string_view> words;
    for (size_t at = 0; at < line.size();) {
        const size_t end = std::min(line.find(' ', at), line.size());
        if (end > at)
            words.push_back(line.substr(at, end - at));
        at = end + 1;
    }
    return words;
}

bool parseNumber(std::string_view word, int &out) {
    int v = 0;
    const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), v);
    if (error != std::errc() || end != word.data() + word.size() || v < 0 || v > 999999)
        return false;
    out = v;
    return true;
}

Error readTextFile(const std::filesystem::path &file, std::string &out) {
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (ec)
        return Error::fail("can't be read");
    if (size > kLongestFile)
        return Error::fail("is too large");
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return Error::fail("can't be read");
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return Error::success();
}

Error writeTextFile(const std::filesystem::path &file, const std::string &text) {
    if (!replaceSaveFile(file, {reinterpret_cast<const uint8_t *>(text.data()), text.size()}))
        return Error::fail(fs::toUtf8(file.filename()) + " can't be written");
    return Error::success();
}

} // namespace reluva::tilepuzzle
