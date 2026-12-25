// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/place.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

constexpr int kEras = 4;
constexpr size_t kYearDigits = 4;

Error damaged() {
    return Error::fail("The place's texts are damaged");
}

// A year's four digits, then the words, with nothing between.
Error readDated(const std::string &text, Dated &out) {
    if (text.size() < kYearDigits ||
        !std::all_of(text.begin(), text.begin() + kYearDigits, [](char c) { return c >= '0' && c <= '9'; }))
        return damaged();
    out = {std::stoi(text.substr(0, kYearDigits)), text.substr(kYearDigits)};
    return Error::success();
}

Error readDatedList(std::span<const uint8_t> data, std::vector<Dated> &out) {
    TextList list;
    if (Error err = readTexts(data, list))
        return err;
    if (list.count != int(list.strings.size()))
        return damaged();
    out.resize(list.strings.size());
    for (size_t i = 0; i < out.size(); ++i)
        if (Error err = readDated(list.strings[i], out[i]))
            return err;
    return Error::success();
}

// The year of the object that's shown, the others each with a year, then
// the shown one's name and hints. Only the last three aren't counted.
Error readObjects(std::span<const uint8_t> data, Place &out) {
    constexpr size_t kAfter = 3;
    TextList list;
    if (Error err = readTexts(data, list))
        return err;
    if (list.count < 2 || list.strings.size() != size_t(list.count) + kAfter)
        return damaged();
    out.objects.resize(size_t(list.count) - 1);
    for (size_t i = 0; i < out.objects.size(); ++i)
        if (Error err = readDated(list.strings[i + 1], out.objects[i]))
            return err;
    Dated year;
    if (Error err = readDated(list.strings[0], year))
        return err;
    if (!year.words.empty())
        return damaged();
    out.shown.year = year.year;
    out.shown.name = list.strings[size_t(list.count)];
    out.shown.where = list.strings[size_t(list.count) + 1];
    out.shown.when = list.strings[size_t(list.count) + 2];
    return Error::success();
}

} // namespace

Error readPlaceHeader(std::span<const uint8_t> data, Place &out) {
    if (data.size() < 4 || data.back() != 0 || data[0] >= kEras)
        return Error::fail("The place is damaged");
    out.era = data[0];
    out.objectPalette = data[1];
    out.country.assign(data.begin() + 2, std::find(data.begin() + 2, data.end(), uint8_t(0)));
    return Error::success();
}

Error readPlace(const ResourceFile &file, int index, Place &out) {
    Place place;
    const auto part = [&](int n) { return file.get(uint16_t(placeId(index) + n)); };
    if (Error err = readPlaceHeader(part(0), place))
        return err;
    if (Error err = readPalette(part(1), place.colors))
        return err;
    if (Error err = readPicture(part(2), place.picture))
        return err;
    if (Error err = readPicture(part(3), place.shown.picture))
        return err;
    if (Error err = readTexts(part(4), place.descriptions))
        return err;
    if (Error err = readDatedList(part(5), place.treasures))
        return err;
    for (int i = 0; i < 2; ++i)
        if (Error err = readDatedList(part(6 + i), place.clues[size_t(i)]))
            return err;
    if (Error err = readObjects(part(8), place))
        return err;
    out = std::move(place);
    return Error::success();
}

} // namespace reluva::carmen
