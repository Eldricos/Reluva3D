// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/tools/recording.h"

#include "common/stream.h"
#include "graphics/cga.h"
#include "image/image.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <span>
#include <utility>

namespace reluva::wof {

namespace {

constexpr size_t kFrameSize = 16000;

// Words between spaces, and texts between | and |.
std::vector<std::string> split(const std::string &line) {
    std::vector<std::string> words;
    for (size_t at = 0; at < line.size();) {
        const bool quoted = line[at] == '|';
        const size_t from = at + size_t(quoted);
        const size_t end = std::min(line.find(quoted ? '|' : ' ', from), line.size());
        words.push_back(line.substr(from, end - from));
        at = end + (quoted ? 2 : 1);
    }
    return words;
}

} // namespace

int RecordedLine::number(size_t i) const {
    return std::atoi(text(i).c_str());
}

std::array<std::string, kBoardRows> RecordedLine::board(size_t i) const {
    std::string all = text(i);
    all.resize(size_t(kBoardRows) * kBoardColumns, ' ');
    std::array<std::string, kBoardRows> rows;
    for (size_t row = 0; row < rows.size(); ++row)
        rows[row] = all.substr(row * kBoardColumns, kBoardColumns);
    return rows;
}

Players RecordedLine::players(size_t i) const {
    Players players;
    for (Player &player : players) {
        player = {text(i), number(i + 1) != 0, number(i + 2), number(i + 3), number(i + 4)};
        i += 5;
    }
    return players;
}

bool Recording::open(const std::filesystem::path &folder, const std::string &list) {
    _folder = folder;
    _lines.clear();
    std::ifstream in(folder / list);
    for (std::string line; std::getline(in, line);)
        if (std::vector<std::string> words = split(line); !words.empty())
            _lines.push_back({std::move(words)});
    return !_lines.empty() && readFile(folder / "frames.bin", _frames);
}

Surface Recording::frame(int number) const {
    Surface out;
    const size_t at = size_t(std::max(0, number)) * kFrameSize;
    if (number >= 0 && at + kFrameSize <= _frames.size())
        cga::unpack(std::span(_frames).subspan(at, kFrameSize), cga::kWidth, cga::kHeight, out);
    return out;
}

void Recording::save(const std::string &name, const Surface &picture) const {
    const auto palette = cga::palette(cga::ColorSet::kGreenRedBrown, true);
    image::Image out;
    out.w = picture.w;
    out.h = picture.h;
    for (const uint8_t pixel : picture.pixels)
        out.rgba.insert(out.rgba.end(), {palette[pixel].r, palette[pixel].g, palette[pixel].b, 255});
    writeFile(_folder / name, image::encodePng(out));
}

} // namespace reluva::wof
