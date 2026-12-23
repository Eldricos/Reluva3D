// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/fair_saves.h"

#include <chrono>
#include <fstream>
#include <string>
#include <system_error>

namespace reluva {

namespace fs = std::filesystem;

namespace {

// Marks in the folder. kOpen is there through a fair session, so that ending
// fair play on a full disk is a rename; kDropped says there is no copy.
constexpr const char *kOpen = "open";
constexpr const char *kDropped = "dropped";
constexpr const char *kBefore = "before";
constexpr const char *kPartial = "partial"; // a copy not finished

Error failure(const std::string &what, const std::error_code &ec) {
    return Error::fail(what + ": " + ec.message());
}

bool present(const fs::path &path) {
    std::error_code ec;
    return fs::exists(fs::symlink_status(path, ec));
}

} // namespace

FairSaves::FairSaves(const fs::path &gameFolder) : _game(gameFolder), _root(gameFolder / kFairPlayFolder) {
}

Error FairSaves::recover() {
    if (!present(_root))
        return Error::success();
    std::error_code ec;
    if (!fs::is_directory(fs::symlink_status(_root, ec)))
        return Error::fail("The fair play saves aren't in an ordinary folder: " + _root.string());
    fs::path moved;
    return settle(moved);
}

Error FairSaves::open() {
    std::error_code ec;
    fs::create_directories(saves(), ec);
    if (ec)
        return failure("The fair play saves' folder can't be made", ec);
    if (!fs::is_directory(fs::symlink_status(saves(), ec)))
        return Error::fail("The fair play saves aren't in an ordinary folder: " + saves().string());
    std::ofstream mark(_root / kOpen);
    mark.close();
    if (!mark)
        return Error::fail("The fair play saves' folder can't be written: " + _root.string());
    _dropped = false;
    return Error::success();
}

Error FairSaves::drop() {
    if (_dropped)
        return Error::success();
    _dropped = true;
    std::error_code ec;
    fs::remove_all(_root / kPartial, ec);
    if (!ec)
        fs::copy(saves(), _root / kPartial, fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
    if (!ec)
        fs::rename(_root / kPartial, _root / kBefore, ec);
    if (!ec)
        return Error::success();
    std::error_code marking;
    fs::rename(_root / kOpen, _root / kDropped, marking);
    return failure("The fair play saves couldn't be copied", ec);
}

Error FairSaves::close(fs::path &moved) {
    if (_dropped && !present(_root / kBefore))
        std::ofstream(_root / kDropped).close(); // again, if drop() couldn't
    if (Error err = settle(moved))
        return err;
    _dropped = false;
    return Error::success();
}

// Can be cut short after any step and started again: while the copy is
// there it alone says what is left to do, so the mark goes first.
Error FairSaves::settle(fs::path &moved) {
    moved.clear();
    std::error_code ec;
    const bool copied = present(_root / kBefore);
    if (copied) {
        fs::remove(_root / kDropped, ec);
        if (ec)
            return failure("The fair play saves can't be put back", ec);
    }
    if ((copied || present(_root / kDropped)) && present(saves())) {
        const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
        const fs::path aside = _game / ("from-fair-play-" + std::to_string(stamp));
        fs::rename(saves(), aside, ec);
        if (ec)
            return failure("The saves from after fair play ended can't be moved", ec);
        moved = aside;
    }
    if (copied) {
        fs::rename(_root / kBefore, saves(), ec);
        if (ec)
            return failure("The fair play saves can't be put back", ec);
    }
    for (const char *left : {kDropped, kOpen}) {
        fs::remove(_root / left, ec);
        if (ec)
            return failure("The fair play saves' folder can't be tidied", ec);
    }
    fs::remove_all(_root / kPartial, ec); // copied from saves that are still there
    return Error::success();
}

} // namespace reluva
