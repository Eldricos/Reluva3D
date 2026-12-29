// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/saves.h"

#include "common/stream.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>

namespace reluva::ishell {

namespace stdfs = std::filesystem;

namespace {

const char *const kSaves = "gmsv.tab";
const char *const kFree = "<Empty>";

stdfs::path timesOf(const stdfs::path &file) {
    stdfs::path times = file;
    times += ".times";
    return times;
}

bool readText(const stdfs::path &file, std::string &out) {
    std::vector<uint8_t> data;
    std::error_code ec;
    if (!stdfs::is_regular_file(file, ec) || !readFile(file, data))
        return false;
    out.assign(data.begin(), data.end());
    return true;
}

// By row, from 1: the seconds since 1970 it was last written at.
std::map<int, int64_t> readTimes(const stdfs::path &file) {
    std::map<int, int64_t> times;
    std::string text;
    if (!readText(timesOf(file), text))
        return times;
    std::istringstream in(text);
    int row = 0;
    int64_t seconds = 0;
    while (in >> row >> seconds)
        times[row] = seconds;
    return times;
}

} // namespace

Error writeTable(const Table &table, const stdfs::path &file) {
    Table before;
    std::string text;
    if (readText(file, text) && !before.parse(text))
        before = {};
    std::map<int, int64_t> times = readTimes(file);
    const int64_t now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    for (size_t n = 0; n < table.rows.size(); n++)
        if (n >= before.rows.size() || before.rows[n] != table.rows[n])
            times[int(n) + 1] = now;

    std::error_code ec;
    stdfs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    text = table.text();
    out.write(text.data(), std::streamsize(text.size()));
    out.close();
    if (!out)
        return Error::fail(file.filename().string() + " can't be written");
    std::ofstream log(timesOf(file), std::ios::binary | std::ios::trunc);
    for (const auto &[row, seconds] : times)
        log << row << '\t' << seconds << '\n';
    return Error::success();
}

std::vector<SavedGameInfo> savedGames(const stdfs::path &folder, text::CodePage codePage) {
    static const std::set<std::string> kPlaces = {"out", "gate", "plat", "ship", "jung", "city"};
    std::vector<SavedGameInfo> saves;
    std::string text;
    Table table;
    if (!readText(folder / kSaves, text) || !table.parse(text))
        return saves;
    const auto column = [&](const char *name) {
        return size_t(std::find(table.columns.begin(), table.columns.end(), name) - table.columns.begin());
    };
    const size_t id = column("tID");
    const size_t name = column("tDesc");
    const size_t place = column("tcurrentQTVR");
    if (std::max({id, name, place}) >= table.columns.size())
        return saves;
    const std::map<int, int64_t> times = readTimes(folder / kSaves);
    for (size_t n = 0; n < table.rows.size(); n++) {
        const std::vector<std::string> &row = table.rows[n];
        const int number = int(n) + 1;
        if (row[id] != std::to_string(number) || row[name] == kFree || !kPlaces.count(row[place]))
            continue;
        const auto time = times.find(number);
        saves.push_back({row[id], "Slot " + row[id] + ": " + text::codePageToUtf8(row[name], codePage),
                         time == times.end() ? 0 : time->second});
    }
    return saves;
}

} // namespace reluva::ishell
