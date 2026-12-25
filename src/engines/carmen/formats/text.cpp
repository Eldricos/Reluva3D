// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/text.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

constexpr uint8_t kPieces = 128; // from here down from 255, a piece of the dictionary
constexpr uint8_t kName = 255;   // the next byte is a name's number

// A name can hold other names. This many inside each other ends one that holds itself.
constexpr int kDeepest = 8;

void append(std::string &out, std::string_view text, const TextList &dictionary, const Names &names, int depth) {
    for (size_t i = 0; i < text.size(); ++i) {
        const auto code = uint8_t(text[i]);
        if (code < kPieces) {
            out += text[i];
        } else if (code != kName) {
            const int piece = 256 - code;
            if (piece <= dictionary.count && size_t(piece) <= dictionary.strings.size())
                out += dictionary.strings[size_t(piece - 1)];
        } else if (++i < text.size() && depth < kDeepest) {
            if (const auto name = names.find(uint8_t(text[i])); name != names.end())
                append(out, name->second, dictionary, names, depth + 1);
        }
    }
}

} // namespace

Error readTexts(std::span<const uint8_t> data, TextList &out) {
    if (data.size() < 2 || data.back() != 0)
        return Error::fail("The texts are cut short");
    TextList list;
    list.count = data[0];
    for (auto at = data.begin() + 1; at != data.end();) {
        const auto end = std::find(at, data.end(), uint8_t(0));
        list.strings.emplace_back(at, end);
        at = end + 1;
    }
    out = std::move(list);
    return Error::success();
}

std::string writeOut(std::string_view text, const TextList &dictionary, const Names &names) {
    std::string out;
    append(out, text, dictionary, names, 0);
    return out;
}

std::string fillIn(std::string_view text, std::initializer_list<std::string_view> words) {
    std::string out;
    auto next = words.begin();
    for (size_t i = 0; i < text.size(); ++i) {
        const std::string_view here = text.substr(i, 2);
        if (here != "%s" && here != "%d") {
            out += text[i];
            continue;
        }
        if (next != words.end())
            out += *next++;
        ++i;
    }
    return out;
}

} // namespace reluva::carmen
