// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace reluva::fs {

namespace stdfs = std::filesystem;

/** ASCII letters in lower case, other bytes as they are. */
std::string toLower(std::string_view s);

/**
 * Names in the order Windows lists a folder on NTFS (and the order the
 * games' Windows engines then see): compared with a-z taken as upper case,
 * so '_' comes after the letters, unlike a lower-case comparison. Other
 * bytes compare as they are (UTF-8 keeps code point order); names equal
 * but for case, which only other systems can hold, by their bytes. Used
 * wherever a folder's listing reaches a game, so Linux, macOS and Windows
 * give it the same order.
 */
bool windowsNameLess(std::string_view a, std::string_view b);

/** A name without the ";1" version some CD mounts show ("DEEP.EXE;1"). */
std::string_view withoutIsoVersion(std::string_view name);

/**
 * Finds a file under `dir` ignoring case, as old Windows and DOS games
 * expect. `relative` may have folders, '/' between them ("data/sound.bin");
 * a name with a CD's ";1" version is found too, if there's none without. It's
 * taken as fromGame takes it.
 */
std::optional<stdfs::path> findFile(const stdfs::path &dir, std::string_view relative);
/** The same for a folder. */
std::optional<stdfs::path> findDirectory(const stdfs::path &dir, std::string_view relative);

/**
 * The path of a file to be written under `dir`, from a name that a game or
 * another player gives: `relative` as findFile takes it. Nothing if it isn't
 * a name inside `dir`: an empty one, or with "..", a drive or a backslash.
 */
std::optional<stdfs::path> pathInside(const stdfs::path &dir, std::string_view relative);

/**
 * A path as a DOS game names it, for comparing: upper case, '/' between
 * folders (none doubled, none at the end), and without the ";1" version
 * that some CD mounts show ("DATA\\Deep.exe;1" is "DATA/DEEP.EXE").
 */
std::string normalizeDosPath(std::string_view path);

/**
 * The MD5 (in hex) of the first `maxBytes` bytes of a file, or of the whole
 * file when `maxBytes` is 0; nullopt if the file can't be read.
 */
std::optional<std::string> md5File(const stdfs::path &file, uint64_t maxBytes);

/**
 * A path from UTF-8 text, and as it. A path's plain strings are UTF-8 as well,
 * but on a Windows older than cmake/windows.manifest asks for, which has them
 * in the system's code page.
 */
///@{
stdfs::path fromUtf8(std::string_view utf8);
std::string toUtf8(const stdfs::path &path);
///@}

/** Text as UTF-8: as it is if it's that; else, on Windows, from the system's own code page. */
std::string asUtf8(std::string_view text);
/**
 * A file's name as a game gives it, and one as it's told to a game. A game of
 * its time writes them in the system's code page, on Windows; elsewhere the
 * bytes are kept.
 */
///@{
stdfs::path fromGame(std::string_view name);
std::string toGame(const stdfs::path &name);
///@}

/** An absolute path as a "file://" URL, for the program the system opens it with. */
std::string fileUrl(const stdfs::path &path);

} // namespace reluva::fs
