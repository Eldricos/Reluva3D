// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/agency.h"

#include "common/log.h"
#include "common/stream.h"

#include <algorithm>
#include <limits>
#include <system_error>

namespace reluva::carmen {

namespace {

namespace stdfs = std::filesystem;

// One of the files, given to `read` unless there's none.
template<typename Read>
Error openFile(const stdfs::path &file, const Read &read) {
    std::error_code ec;
    if (!stdfs::exists(file, ec) && !ec)
        return Error::success();
    std::vector<uint8_t> bytes;
    if (ec || !readFile(file, bytes))
        return Error::fail(file.string() + " can't be read");
    if (Error err = read(bytes))
        return Error::fail(file.string() + " is damaged, and is left as it is: " + err.message +
                           ". Move it away to start with none.");
    return Error::success();
}

} // namespace

// By 0349:05e7.
Error Agency::open() {
    if (_folder.empty())
        return Error::success();
    if (Error err = openFile(_folder / kRosterFile, [&](const auto &bytes) { return readRoster(bytes, _agents); }))
        return err;
    return openFile(_folder / kFameFile, [&](const auto &bytes) { return readFame(bytes, _fame); });
}

const Agent *Agency::find(std::string_view name) const {
    const auto found = std::ranges::find_if(_agents, [&](const Agent &agent) { return sameName(agent.name, name); });
    return found == _agents.end() ? nullptr : &*found;
}

Error Agency::hire(const Agent &agent) {
    _agents.push_back(agent);
    std::ranges::stable_sort(_agents, [](const Agent &a, const Agent &b) { return nameBefore(a.name, b.name); });
    return writeRoster();
}

Error Agency::dismiss(size_t place) {
    _agents.erase(_agents.begin() + ptrdiff_t(place));
    return writeRoster();
}

Error Agency::addCase() {
    if (_current->cases < std::numeric_limits<uint8_t>::max())
        ++_current->cases;
    for (Agent &agent : _agents)
        if (sameName(agent.name, _current->name))
            agent = *_current;
    return writeRoster();
}

// Written apart first, so that one that can't be written whole leaves the one there was.
Error Agency::writeRoster() const {
    if (_folder.empty())
        return Error::success();
    std::error_code ec;
    stdfs::create_directories(_folder, ec);
    const stdfs::path file = _folder / kRosterFile;
    stdfs::path whole = file;
    whole += ".new";
    if (writeFile(whole, carmen::writeRoster(_agents)))
        stdfs::rename(whole, file, ec);
    else if (!ec)
        ec = std::make_error_code(std::errc::io_error);
    if (!ec)
        return Error::success();
    log::warning("%s can't be written: %s", file.string().c_str(), ec.message().c_str());
    return Error::fail("The roster can't be saved. The saves folder may be full, or not to be written in.");
}

} // namespace reluva::carmen
