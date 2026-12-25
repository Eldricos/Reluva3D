// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/agency.h"

#include "common/log.h"
#include "common/stream.h"

#include <algorithm>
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

Error Agency::update(const Agent &changed) {
    _current = changed;
    for (Agent &agent : _agents)
        if (sameName(agent.name, _current->name))
            agent = *_current;
    return writeRoster();
}

// By 0166:0820.
Error Agency::honor() {
    if (_fame.size() >= size_t(kMostAgents))
        _fame.erase(_fame.begin());
    _fame.push_back(_current->name);
    if (write(kFameFile, writeFame(_fame)))
        return Error::fail("The Hall of Fame can't be saved. The saves folder may be full, or not to be written in.");
    return Error::success();
}

Error Agency::retire() {
    std::erase_if(_agents, [&](const Agent &agent) { return sameName(agent.name, _current->name); });
    signOut();
    return writeRoster();
}

// By 0349:07cb.
Error Agency::saveCase(const SavedCase &saved) {
    if (_folder.empty())
        return Error::fail("There's no saves folder to keep the case in");
    int place = 1;
    while (std::ranges::any_of(_agents, [&](const Agent &agent) { return agent.saved == place; }))
        ++place;
    std::vector<uint8_t> bytes;
    std::error_code ec;
    const stdfs::path file = _folder / kCasesFile;
    if (stdfs::exists(file, ec) && !readFile(file, bytes))
        return Error::fail(file.string() + " can't be read");
    // It ends in a byte that the original writes to have it whole, and never reads.
    bytes.resize(std::max(bytes.size(), kSavedCaseSize * size_t(kMostAgents) + 1));
    std::ranges::copy(writeSavedCase(saved), bytes.begin() + ptrdiff_t(kSavedCaseSize) * (place - 1));
    if (Error err = write(kCasesFile, bytes))
        return err;
    Agent agent = *_current;
    agent.saved = uint8_t(place);
    const Error err = update(agent);
    if (err)
        (void)dropCase(); // or they'd be asked to go on with one they've gone on with already
    return err;
}

// By 0349:068b.
Error Agency::loadCase(SavedCase &out) const {
    std::vector<uint8_t> bytes;
    if (!readFile(_folder / kCasesFile, bytes))
        return Error::fail(std::string(kCasesFile) + " can't be read");
    const size_t at = kSavedCaseSize * (size_t(_current->saved) - 1);
    return readSavedCase(std::span(bytes).subspan(std::min(at, bytes.size())), out);
}

Error Agency::dropCase() {
    Agent agent = *_current;
    agent.saved = 0;
    return update(agent);
}

Error Agency::writeRoster() const {
    if (write(kRosterFile, carmen::writeRoster(_agents)))
        return Error::fail("The roster can't be saved. The saves folder may be full, or not to be written in.");
    return Error::success();
}

// Written apart first, so that one that can't be written whole leaves the one there was.
Error Agency::write(const char *name, const std::vector<uint8_t> &bytes) const {
    if (_folder.empty())
        return Error::success();
    std::error_code ec;
    stdfs::create_directories(_folder, ec);
    const stdfs::path file = _folder / name;
    stdfs::path whole = file;
    whole += ".new";
    if (writeFile(whole, bytes))
        stdfs::rename(whole, file, ec);
    else if (!ec)
        ec = std::make_error_code(std::errc::io_error);
    if (!ec)
        return Error::success();
    log::warning("%s can't be written: %s", file.string().c_str(), ec.message().c_str());
    return Error::fail(file.string() + " can't be written");
}

} // namespace reluva::carmen
