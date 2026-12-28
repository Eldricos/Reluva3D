// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::dos {

/** DOS's error codes, as interrupt 21h gives them in AX; the file layer's results are their negatives. */
enum ErrorCode : int {
    kInvalidFunction = 1,
    kFileNotFound = 2,
    kPathNotFound = 3,
    kTooManyFiles = 4,
    kAccessDenied = 5,
    kBadHandle = 6,
    kInvalidAccess = 12,
    kInvalidDrive = 15,
    kCurrentFolder = 16, // the current folder can't be removed
    kNoMoreFiles = 18,
    kFileExists = 80,
};

/**
 * DOS's files, as its functions give them to a program, whichever
 * processor runs it (docs/common/dos/files.md): paths made whole from the
 * current drive and folder, handles to open files, and a folder's
 * listing, on the host's files through mapPath. It reads no registers:
 * Win16's KERNEL and DOS, and interrupt 21h for 32-bit programs, are
 * both on it.
 *
 * Results that can fail are DOS's error codes, negative.
 */
class Files {
public:
    /** How a file is opened: DOS's access codes. */
    enum Access : int { kRead = 0, kWrite = 1, kReadWrite = 2 };
    /** The first handle a file gets; those before are the standard devices. */
    static constexpr int kFirstHandle = 5;
    /** A file's attribute bits. */
    enum Attribute : uint8_t {
        kReadOnly = 0x01,
        kHidden = 0x02,
        kSystem = 0x04,
        kVolume = 0x08,
        kFolder = 0x10,
        kArchive = 0x20,
    };
    /** One entry of a folder's listing. */
    struct Found {
        std::string name; // 8.3, in capitals, with the dot if it has an extension
        uint8_t attributes = 0;
        uint16_t time = 0; // DOS's: hours, minutes and two-second units
        uint16_t date = 0; // and years from 1980, month, day
        uint32_t size = 0;
    };

    /**
     * A path of the program's, whole and in capitals, as one on this
     * machine; nothing for what isn't there. For one to be written, it may
     * be a file that isn't there yet, or a copy made for it.
     */
    std::function<std::optional<std::filesystem::path>(const std::string &path, bool forWriting)> mapPath;
    /**
     * The folders on this machine that make up one of the program's when
     * it's listed (what it has written may be kept apart); without it, the
     * one mapPath gives.
     */
    std::function<std::vector<std::filesystem::path>(const std::string &path)> listedFolders;

    /** The current folder, whole, ending in a backslash: "C:\GAME\". */
    const std::string &folder() const { return _folder; }
    /** Makes `folder` (whole) the current one, without checking it's there. */
    void setCurrent(std::string folder);
    char drive() const { return _folder[0]; }
    /** Makes `drive` ('A' to 'Z') the current one, at its top folder if it wasn't. */
    void setDrive(char drive);
    /** A path made whole, from the current folder, in capitals. */
    std::string fullPath(std::string_view path) const;
    /** Makes a folder the current one, or its drive's if that's another drive; false if it isn't there. */
    bool setFolder(std::string_view path);
    /** A path as the host's, through mapPath. */
    std::optional<std::filesystem::path> hostPath(std::string_view path, bool forWriting) const;

    /** Opens a file, or with `create` makes it anew (empty) to read and write: its handle. */
    int open(const std::string &path, int access, bool create);
    /** Makes a file that mustn't be there yet. */
    int createNew(const std::string &path);
    int close(int handle);
    /** Whether a handle is a file's. */
    bool isOpen(int handle) const { return _open.contains(handle); }
    /** Whether an open handle is NUL's, the device, rather than a file's. */
    bool isNul(int handle) const;
    /** Whether a path names NUL, in any folder and with any extension, as DOS's device names are. */
    static bool namesNul(std::string_view path);
    /** Reads into `to`: the bytes read, fewer at the file's end. */
    int32_t read(int handle, std::span<uint8_t> to);
    /** Writes `from`: the bytes written. None cuts the file, or lengthens it, to where it's at. */
    int32_t write(int handle, std::span<const uint8_t> from);
    /** Moves a file's position, `from` its start (0), here (1) or its end (2): where it is then. */
    int64_t seek(int handle, int64_t offset, int from);
    /** A second handle to the same file and position. */
    int duplicate(int handle);
    /** Makes `to` a second handle to `handle`'s file, closing what it was. */
    int duplicateTo(int handle, int to);
    /** A file's time and date, as DOS gives them. */
    int fileTime(int handle, uint16_t &time, uint16_t &date) const;
    /** What DOS's system file table says of an open file (interrupt 21h's 52h). */
    struct Status {
        uint32_t size = 0;
        uint32_t position = 0;
        int access = 0;
        uint16_t time = 0;
        uint16_t date = 0;
        std::string name; // its host name, in capitals
        char drive = 'C';
    };
    std::optional<Status> status(int handle) const;
    int setFileTime(int handle, uint16_t time, uint16_t date);

    int remove(const std::string &path) const;
    int rename(const std::string &from, const std::string &to) const;
    int makeFolder(const std::string &path) const;
    int removeFolder(const std::string &path);
    /** A file's or folder's attributes: read only by the host's permissions, archive, folder. */
    int attributes(const std::string &path, uint8_t &attributes) const;
    /**
     * What a folder holds that matches `pattern` (a path, its last part
     * with DOS's wildcards), by name: files, and folders too if
     * `attributes` has kFolder; "." and ".." in a folder but the top one.
     * Empty if the folder isn't there.
     */
    std::vector<Found> list(std::string_view pattern, uint8_t attributes) const;
    /** Whether an 8.3 name matches a pattern, as DOS matches them: name and extension apart, `*` filling with `?`. */
    static bool matches(std::string_view name, std::string_view pattern);
    /** Closes every file. */
    void closeAll() { _open.clear(); }
    /** The handles open now, for closing a child's at its end. */
    std::vector<int> handles() const {
        std::vector<int> h;
        for (const auto &[handle, file] : _open)
            h.push_back(handle);
        return h;
    }

    /**
     * The current folder and the open files, saved or loaded: each by
     * the DOS path it was opened with and its position, reopened through
     * mapPath on loading, so only a file the machine would give the
     * program is. Handles that shared a file share it again.
     */
    void sync(SavedState &s);

private:
    struct FileCloser {
        void operator()(std::FILE *f) const { std::fclose(f); }
    };
    struct OpenFile {
        std::shared_ptr<std::FILE> file; // shared by duplicated handles, as DOS shares the position
        std::filesystem::path host;
        std::string path; // as DOS names it, whole
        int access = 0;
        bool nul = false; // the host's null device, for NUL
    };

    int freeHandle() const;
    /** Where a whole path is on the host: mapPath's, or for NUL the host's null device. */
    std::optional<std::filesystem::path> hostFor(const std::string &whole, bool forWriting) const;
    OpenFile *find(int handle);
    const OpenFile *find(int handle) const;

    std::string _folder = "C:\\";
    std::map<int, OpenFile> _open;
};

} // namespace reluva::dos
