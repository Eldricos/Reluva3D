// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// KERNEL32's files, as Microsoft documents them: handles to files on this
// machine, found through Win32Process::mapPath; searches; memory-mapped
// views (copies, as the programs here only read them); and the drives and
// volumes a program checks for its CD.
//
// Or, for a program given drives (Win32Process::addDrive), on folders of
// this machine: each drive letter the program sees is a folder, its names
// matched ignoring case, with what the program writes kept apart if
// asked; handles are kernel objects, and serial ports and overlapped reads
// are there too.

#include "emulation/x86/win32.h"
#include "common/stream.h"
#include "common/fs.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <optional>
#include <cstdlib>
#include <ctime>

namespace reluva::x86 {

namespace {

constexpr uint32_t kInvalidHandle = 0xffffffffu;
constexpr uint32_t kErrorFileNotFound = 2;
constexpr uint32_t kErrorPathNotFound = 3;
constexpr uint32_t kErrorAccessDenied = 5;
constexpr uint32_t kErrorInvalidHandle = 6;
constexpr uint32_t kErrorNoMoreFiles = 18;
constexpr uint32_t kErrorAlreadyExists = 183;
// FILETIME of 1970-01-01, in 100 ns units since 1601.
constexpr uint64_t kUnixEpoch = 116444736000000000ULL;

std::string upper(std::string s) {
    for (char &c : s)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// Whether `name` matches a Windows wildcard (* and ?), ignoring case. "*.*"
// matches names without a dot too, as Windows' does.
bool wildcard(const std::string &pattern, const std::string &name) {
    if (pattern == "*.*" || pattern == "*")
        return true;
    const std::string p = upper(pattern);
    const std::string n = upper(name);
    size_t pi = 0;
    size_t ni = 0;
    size_t star = std::string::npos;
    size_t mark = 0;
    while (ni < n.size()) {
        if (pi < p.size() && (p[pi] == '?' || p[pi] == n[ni])) {
            ++pi, ++ni;
        } else if (pi < p.size() && p[pi] == '*') {
            star = pi++;
            mark = ni;
        } else if (star != std::string::npos) {
            pi = star + 1;
            ni = ++mark;
        } else {
            return false;
        }
    }
    while (pi < p.size() && p[pi] == '*')
        ++pi;
    return pi == p.size();
}

uint64_t fileTimeOf(const std::filesystem::path &path) {
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(path, ec);
    if (ec)
        return kUnixEpoch;
    const auto sys = std::chrono::time_point_cast<std::chrono::seconds>(
        t - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now());
    const int64_t unix = sys.time_since_epoch().count();
    return kUnixEpoch + uint64_t(std::max<int64_t>(unix, 0)) * 10000000ULL;
}

} // namespace

// Drives (addDrive): their stand-ins, put in place of those for mapPath below.

namespace {

namespace stdfs = std::filesystem;

constexpr uint32_t kGenericWrite = 0x40000000;
// Errors.
constexpr uint32_t kFileNotFound = 2;
constexpr uint32_t kPathNotFound = 3;
constexpr uint32_t kAccessDenied = 5;
constexpr uint32_t kInvalidHandleError = 6;
constexpr uint32_t kNoMoreFiles = 18;
constexpr uint32_t kFileExists = 80;
constexpr uint32_t kAlreadyExists = 183;
constexpr uint32_t kStdHandles = 0x100; // stdin, stdout, stderr: 0x100 to 0x102 (win32.cpp)
// Attributes.
constexpr uint32_t kDirectory = 0x10;
constexpr uint32_t kArchive = 0x20;
constexpr uint32_t kReadOnly = 0x01;

std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

struct FileObject : KernelObject {
    std::FILE *file = nullptr;
    std::string path; // the Windows path
    ~FileObject() override {
        if (file)
            std::fclose(file);
    }
};

struct FindObject : KernelObject {
    struct Entry {
        std::string name;
        stdfs::path host;
    };
    std::vector<Entry> entries;
    size_t next = 0;
};

struct MappingObject : KernelObject {
    std::vector<uint8_t> data;
    std::shared_ptr<FileObject> file; // none for memory alone
    bool writable = false;            // PAGE_READWRITE: views written back
};

// "*.viv" and "tr0?.frd" against a name, ignoring case.
bool matches(const char *pattern, const char *name) {
    if (!*pattern)
        return !*name;
    if (*pattern == '*') {
        // "*.*" matches names without a dot too, as on Windows.
        if (std::strcmp(pattern, "*.*") == 0)
            return true;
        for (const char *n = name;; ++n) {
            if (matches(pattern + 1, n))
                return true;
            if (!*n)
                return false;
        }
    }
    if (!*name)
        return false;
    if (*pattern != '?' &&
        std::tolower(static_cast<unsigned char>(*pattern)) != std::tolower(static_cast<unsigned char>(*name)))
        return false;
    return matches(pattern + 1, name + 1);
}

// A path's parts after "X:\".
std::vector<std::string> parts(const std::string &full) {
    std::vector<std::string> out;
    size_t at = 3;
    while (at < full.size()) {
        const size_t slash = full.find('\\', at);
        const size_t end = slash == std::string::npos ? full.size() : slash;
        if (end > at)
            out.push_back(full.substr(at, end - at));
        at = end + 1;
    }
    return out;
}

// The host path for `names` under `base`, each found ignoring case where
// there is one; the rest as given.
stdfs::path resolve(const stdfs::path &base, const std::vector<std::string> &names) {
    stdfs::path p = base;
    bool exists = true;
    for (const std::string &n : names) {
        if (exists) {
            std::error_code ec;
            stdfs::path found;
#if !defined(_WIN32)
            // A case-sensitive file system has the name as given, if at all.
            if (stdfs::exists(p / n, ec)) {
                found = p / n;
            } else
#endif
            {
                // On Windows exists() ignores case too, so the folder is read
                // for the name as it is spelled there.
                const std::string want = lower(n);
                for (const auto &e : stdfs::directory_iterator(p, ec))
                    if (lower(e.path().filename().string()) == want) {
                        found = e.path();
                        break;
                    }
            }
            if (!found.empty()) {
                p = found;
                continue;
            }
            exists = false;
        }
        p /= n;
    }
    return p;
}

// A FILETIME (100 ns units since 1601) for a host file's time.
uint64_t fileTime(stdfs::file_time_type t) {
#if defined(_MSVC_STL_VERSION)
    // Microsoft's file_clock counts FILETIME's units from its epoch already
    // (and has no to_sys, which the standard leaves optional).
    return uint64_t(
        std::chrono::duration_cast<std::chrono::duration<int64_t, std::ratio<1, 10000000>>>(t.time_since_epoch())
            .count());
#else
    const auto sys = std::chrono::file_clock::to_sys(t);
    const int64_t unix100ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(sys.time_since_epoch()).count() / 100;
    return uint64_t(unix100ns + 116444736000000000ll);
#endif
}

} // namespace

void Win32Process::addDrive(Drive drive) {
    drive.letter = char(std::toupper(static_cast<unsigned char>(drive.letter)));
    std::erase_if(_drives, [&](const Drive &d) { return d.letter == drive.letter; });
    const bool first = _drives.empty();
    _drives.push_back(std::move(drive));
    if (!first)
        return;
    addDriveStandIns();
    // What else finds files by mapPath (LoadLibraryA, the C runtime's)
    // finds them on the drives.
    if (!mapPath)
        mapPath = [this](const std::string &windowsPath, bool forWriting) -> std::optional<stdfs::path> {
            stdfs::path p = hostPath(windowsPath, forWriting);
            if (p.empty())
                return std::nullopt;
            return p;
        };
}

std::string Win32Process::driveCurrent() const {
    std::string dir = _currentFolder;
    if (dir.size() > 3 && dir.back() == '\\')
        dir.pop_back(); // no trailing backslash, but for a drive's root
    return dir;
}

std::string Win32Process::drivePath(const std::string &windowsPath) const {
    const std::string current = driveCurrent();
    std::string p = windowsPath;
    std::replace(p.begin(), p.end(), '/', '\\');
    std::string full;
    if (p.size() >= 2 && p[1] == ':') {
        const char letter = char(std::toupper(static_cast<unsigned char>(p[0])));
        if (p.size() >= 3 && p[2] == '\\')
            full = p;
        else if (letter == current[0])
            full = current + "\\" + p.substr(2);
        else
            full = std::string(1, letter) + ":\\" + p.substr(2);
        full[0] = letter;
    } else if (!p.empty() && p[0] == '\\') {
        full = current.substr(0, 2) + p;
    } else {
        full = current + "\\" + p;
    }
    // ".", ".." and doubled separators.
    std::vector<std::string> kept;
    for (const std::string &part : parts(full)) {
        if (part == ".")
            continue;
        if (part == "..") {
            if (!kept.empty())
                kept.pop_back();
            continue;
        }
        kept.push_back(part);
    }
    std::string out = full.substr(0, 2) + "\\";
    for (size_t i = 0; i < kept.size(); ++i)
        out += (i ? "\\" : "") + kept[i];
    return out;
}

stdfs::path Win32Process::hostPath(const std::string &windowsPath, bool forWriting) const {
    const std::string full = drivePath(windowsPath);
    const Drive *drive = nullptr;
    for (const Drive &d : _drives)
        if (d.letter == full[0])
            drive = &d;
    if (!drive)
        return {};
    std::vector<std::string> names = parts(full);
    if (!drive->writable.empty()) {
        // The names as the drive's own files spell them, where it has them,
        // so that a copy written is the file's twin.
        std::vector<std::string> spelled;
        for (const auto &part : resolve(drive->root, names).lexically_relative(drive->root))
            spelled.push_back(part.string());
        if (spelled.size() == names.size())
            names = spelled;
        const stdfs::path copy = resolve(drive->writable, names);
        std::error_code ec;
        if (forWriting || stdfs::exists(copy, ec))
            return copy;
    }
    return resolve(drive->root, names);
}

void Win32Process::addDriveStandIns() {
    const char *k = "KERNEL32.dll";
    auto driveOf = [this](const std::string &full) -> const Drive * {
        for (const Drive &d : _drives)
            if (d.letter == full[0])
                return &d;
        return nullptr;
    };
    // Whether the program may write at a path: not on a CD, not where there's no drive.
    auto writable = [driveOf](const std::string &full) {
        const Drive *d = driveOf(full);
        return d && d->type != 5;
    };
    // The writable copy of a file, made from the drive's own if there's one.
    auto writableCopy = [this](const std::string &path, bool keepContents) {
        const stdfs::path to = hostPath(path, true);
        const stdfs::path from = hostPath(path, false);
        std::error_code ec;
        stdfs::create_directories(to.parent_path(), ec);
        if (keepContents && from != to && stdfs::exists(from, ec) && !stdfs::exists(to, ec))
            stdfs::copy_file(from, to, ec);
        return to;
    };

    // CreateFileA(name, access, share, security, disposition, flags, template)
    auto open = [this, writable, writableCopy](const std::string &name, bool write, uint32_t disposition) -> uint32_t {
        // COM1-COM9 (or \\.\COMn): the host's serial ports.
        {
            std::string device = name.rfind("\\\\.\\", 0) == 0 ? name.substr(4) : name;
            std::transform(device.begin(), device.end(), device.begin(),
                           [](unsigned char ch) { return char(std::tolower(ch)); });
            if (device.size() == 4 && device.compare(0, 3, "com") == 0 && device[3] >= '1' && device[3] <= '9') {
                auto port = openSerialPort ? openSerialPort(device[3] - '0') : nullptr;
                if (fileOpened)
                    fileOpened(name, port != nullptr);
                if (!port) {
                    _lastError = kFileNotFound;
                    return kInvalidHandle;
                }
                _lastError = 0;
                return addHandle(port);
            }
        }
        const std::string full = drivePath(name);
        // NUL, in any folder and with any extension, is the null device:
        // an empty file nothing written to lasts in.
        {
            std::string base = full.substr(full.find_last_of('\\') + 1);
            base = base.substr(0, base.find('.'));
            std::transform(base.begin(), base.end(), base.begin(),
                           [](unsigned char ch) { return char(std::tolower(ch)); });
            if (base == "nul") {
                auto f = std::make_shared<FileObject>();
                f->path = full;
                f->file = std::tmpfile();
                if (!f->file) {
                    _lastError = kAccessDenied;
                    return kInvalidHandle;
                }
                _lastError = 0;
                return addHandle(f);
            }
        }
        const stdfs::path existing = hostPath(name, false);
        std::error_code ec;
        const bool exists = !existing.empty() && stdfs::is_regular_file(existing, ec);
        if (existing.empty() || stdfs::is_directory(existing, ec)) {
            _lastError = existing.empty() ? kPathNotFound : kAccessDenied;
            if (fileOpened)
                fileOpened(full, false);
            return kInvalidHandle;
        }
        if ((disposition == 3 || disposition == 5) && !exists) { // OPEN_EXISTING, TRUNCATE_EXISTING
            _lastError = kFileNotFound;
            if (fileOpened)
                fileOpened(full, false);
            return kInvalidHandle;
        }
        if (disposition == 1 && exists) { // CREATE_NEW
            _lastError = kFileExists;
            return kInvalidHandle;
        }
        // A new file only in a folder that's there (NFS III tells whether a
        // folder exists by creating a file in it).
        if (!exists) {
            const size_t slash = full.find_last_of('\\');
            if (slash != std::string::npos && slash > 2 &&
                !stdfs::is_directory(hostPath(full.substr(0, slash), false), ec)) {
                _lastError = kPathNotFound;
                if (fileOpened)
                    fileOpened(full, false);
                return kInvalidHandle;
            }
        }
        const bool truncate = disposition == 1 || disposition == 2 || disposition == 5;
        auto f = std::make_shared<FileObject>();
        f->path = full;
        if (write || truncate || !exists) {
            if (!writable(full)) {
                _lastError = kAccessDenied;
                return kInvalidHandle;
            }
            const stdfs::path host = writableCopy(name, !truncate);
            f->file = std::fopen(host.string().c_str(), truncate || !stdfs::exists(host, ec) ? "w+b" : "r+b");
        } else {
            f->file = std::fopen(existing.string().c_str(), "rb");
        }
        if (!f->file) {
            _lastError = kAccessDenied;
            return kInvalidHandle;
        }
        if (fileOpened)
            fileOpened(full, true);
        _lastError = (disposition == 2 || disposition == 4) && exists ? kAlreadyExists : 0;
        return addHandle(f);
    };
    stdcall(k, "CreateFileA", 7,
            [open](Cpu &c) { return open(c.string(c.arg(0)), (c.arg(1) & kGenericWrite) != 0, c.arg(4)); });
    // _lopen(name, mode): OF_READ 0, OF_WRITE 1, OF_READWRITE 2; an HFILE, -1 if it fails.
    stdcall(k, "_lopen", 2, [open](Cpu &c) { return open(c.string(c.arg(0)), (c.arg(1) & 3) != 0, 3); });
    stdcall(k, "_lclose", 1, [this](Cpu &c) { return closeHandle(c.arg(0)) ? 0u : kInvalidHandle; });

    stdcall(k, "ReadFile", 5, [this](Cpu &c) {
        const uint32_t buffer = c.arg(1);
        const uint32_t size = c.arg(2);
        const uint32_t done = c.arg(3);
        if (done)
            c.write32(done, 0);
        if (!c.valid(buffer, size) && size) {
            _lastError = 998; // ERROR_NOACCESS
            return 0u;
        }
        if (auto device = object<DeviceObject>(c.arg(0))) {
            uint32_t n = 0;
            uint32_t error = 0;
            const uint32_t overlapped = c.arg(4);
            const bool ok = device->read(c, buffer, size, overlapped != 0, n, error);
            if (done)
                c.write32(done, n);
            if (overlapped && ok && n == 0 && size) {
                // Nothing yet: pending, its event (OVERLAPPED +16) signalled
                // when there is, the bytes taken by GetOverlappedResult.
                _pendingReads[overlapped] = {c.arg(0), buffer, size};
                c.write32(overlapped, 0x103); // STATUS_PENDING
                if (const uint32_t event = c.read32(overlapped + 16))
                    signalEventWhen(event, [device] { return device->readable(); });
                _lastError = 997; // ERROR_IO_PENDING
                return 0u;
            }
            if (overlapped && ok) { // Internal (status 0) and InternalHigh (bytes)
                c.write32(overlapped, 0);
                c.write32(overlapped + 4, n);
                if (const uint32_t event = c.read32(overlapped + 16))
                    setEvent(event);
            }
            _lastError = error;
            return ok ? 1u : 0u;
        }
        auto f = object<FileObject>(c.arg(0));
        if (!f) {
            _lastError = kInvalidHandleError;
            return 0u;
        }
        const size_t n = size ? std::fread(c.memory().data() + buffer, 1, size, f->file) : 0;
        if (done)
            c.write32(done, uint32_t(n));
        return 1u;
    });
    // GetOverlappedResult(handle, OVERLAPPED*, LPDWORD done, wait): a
    // device read left pending takes its bytes now (waiting for some if
    // asked); anything else finished when it was started.
    stdcall(k, "GetOverlappedResult", 4, [this](Cpu &c) {
        const uint32_t overlapped = c.arg(1);
        auto it = _pendingReads.find(overlapped);
        if (it == _pendingReads.end()) {
            if (c.arg(2))
                c.write32(c.arg(2), c.read32(overlapped + 4));
            return 1u;
        }
        const PendingRead p = it->second;
        auto device = object<DeviceObject>(p.handle);
        if (!device) {
            _pendingReads.erase(it);
            _lastError = 995; // ERROR_OPERATION_ABORTED
            return 0u;
        }
        if (!device->readable()) {
            if (!c.arg(3) || !wait([device] { return device->readable(); }, 0xffffffffu)) {
                _lastError = 996; // ERROR_IO_INCOMPLETE
                return 0u;
            }
        }
        _pendingReads.erase(it);
        uint32_t n = 0;
        uint32_t error = 0;
        device->read(c, p.buffer, p.size, true, n, error);
        c.write32(overlapped, 0);
        c.write32(overlapped + 4, n);
        if (c.arg(2))
            c.write32(c.arg(2), n);
        return 1u;
    });
    stdcall(k, "WriteFile", 5, [this](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const uint32_t buffer = c.arg(1);
        const uint32_t size = c.arg(2);
        const uint32_t done = c.arg(3);
        if (!c.valid(buffer, size) && size)
            return 0u;
        if (done)
            c.write32(done, 0);
        const char *data = reinterpret_cast<const char *>(c.memory().data() + buffer);
        if (handle == kStdHandles + 1 || handle == kStdHandles + 2) {
            if (output)
                output(std::string(data, size));
        } else if (auto device = object<DeviceObject>(handle)) {
            uint32_t n = 0;
            uint32_t error = 0;
            const bool ok = device->write(c, buffer, size, n, error);
            if (done)
                c.write32(done, n);
            _lastError = error;
            return ok ? 1u : 0u;
        } else {
            auto f = object<FileObject>(handle);
            std::FILE *file = f ? f->file : nullptr;
            if (!f)
                if (OpenFile *o = this->file(handle)) // the C runtime's (mapPath)
                    file = o->file;
            if (!file) {
                _lastError = kInvalidHandleError;
                return 0u;
            }
            if (size && std::fwrite(data, 1, size, file) != size) {
                _lastError = kAccessDenied;
                return 0u;
            }
        }
        if (done)
            c.write32(done, size);
        return 1u;
    });
    // SetFilePointer(handle, distance, distanceHigh*, method): the new position.
    stdcall(k, "SetFilePointer", 4, [this](Cpu &c) {
        auto f = object<FileObject>(c.arg(0));
        if (!f) {
            _lastError = kInvalidHandleError;
            return kInvalidHandle;
        }
        int64_t distance = int32_t(c.arg(1));
        if (c.arg(2))
            distance = int64_t(uint64_t(c.read32(c.arg(2))) << 32 | c.arg(1));
        const int whence = c.arg(3) == 1 ? SEEK_CUR : c.arg(3) == 2 ? SEEK_END : SEEK_SET;
        if (std::fseek(f->file, long(distance), whence) != 0) {
            _lastError = 131; // ERROR_NEGATIVE_SEEK
            return kInvalidHandle;
        }
        const long at = std::ftell(f->file);
        if (c.arg(2))
            c.write32(c.arg(2), 0);
        _lastError = 0;
        return uint32_t(at);
    });
    stdcall(k, "GetFileSize", 2, [this](Cpu &c) {
        auto f = object<FileObject>(c.arg(0));
        if (!f) {
            _lastError = kInvalidHandleError;
            return kInvalidHandle;
        }
        const long at = std::ftell(f->file);
        std::fseek(f->file, 0, SEEK_END);
        const long size = std::ftell(f->file);
        std::fseek(f->file, at, SEEK_SET);
        if (c.arg(1))
            c.write32(c.arg(1), 0);
        return uint32_t(size);
    });
    stdcall(k, "SetEndOfFile", 1, [this](Cpu &c) {
        auto f = object<FileObject>(c.arg(0));
        if (!f)
            return 0u;
        std::fflush(f->file);
        const long at = std::ftell(f->file);
        std::error_code ec;
        stdfs::resize_file(hostPath(f->path, true), uintmax_t(at), ec);
        return ec ? 0u : 1u;
    });
    stdcall(k, "FlushFileBuffers", 1, [this](Cpu &c) {
        if (auto f = object<FileObject>(c.arg(0)))
            std::fflush(f->file);
        return 1u;
    });
    stdcall(k, "GetFileType", 1, [this](Cpu &c) {
        if ((c.arg(0) >= kStdHandles && c.arg(0) <= kStdHandles + 2) || object<DeviceObject>(c.arg(0)))
            return 2u;                                 // FILE_TYPE_CHAR
        return object<FileObject>(c.arg(0)) ? 1u : 0u; // FILE_TYPE_DISK
    });
    // GetFileTime(handle, created*, accessed*, written*)
    stdcall(k, "GetFileTime", 4, [this](Cpu &c) {
        auto f = object<FileObject>(c.arg(0));
        if (!f)
            return 0u;
        std::error_code ec;
        const uint64_t t = fileTime(stdfs::last_write_time(hostPath(f->path, false), ec));
        for (int i = 1; i <= 3; ++i)
            if (c.arg(i)) {
                c.write32(c.arg(i), uint32_t(t));
                c.write32(c.arg(i) + 4, uint32_t(t >> 32));
            }
        return 1u;
    });
    stdcall(k, "CompareFileTime", 2, [](Cpu &c) {
        const uint64_t a = uint64_t(c.read32(c.arg(0) + 4)) << 32 | c.read32(c.arg(0));
        const uint64_t b = uint64_t(c.read32(c.arg(1) + 4)) << 32 | c.read32(c.arg(1));
        return a < b ? 0xffffffffu : a > b ? 1u : 0u;
    });
    stdcall(k, "CloseHandle", 1, [this](Cpu &c) {
        const uint32_t h = c.arg(0);
        if (h >= kStdHandles && h <= kStdHandles + 2)
            return 1u;
        // Handles of the stand-ins for mapPath (the C runtime's files) too.
        if (!closeHandle(h) && !closeFile(h) && !_mappings.erase(h)) {
            _lastError = kInvalidHandleError;
            return 0u;
        }
        return 1u;
    });

    // Searches: FindFirstFileA(pattern, WIN32_FIND_DATAA*).
    auto fillFind = [](Cpu &c, uint32_t p, const FindObject::Entry &e) {
        if (!c.valid(p, 320))
            return;
        std::memset(c.memory().data() + p, 0, 320);
        std::error_code ec;
        const bool dir = stdfs::is_directory(e.host, ec);
        c.write32(p, dir ? kDirectory : kArchive);
        const uint64_t t = fileTime(stdfs::last_write_time(e.host, ec));
        for (uint32_t at : {4u, 12u, 20u}) {
            c.write32(p + at, uint32_t(t));
            c.write32(p + at + 4, uint32_t(t >> 32));
        }
        c.write32(p + 32, dir ? 0 : uint32_t(stdfs::file_size(e.host, ec)));
        c.writeString(p + 44, e.name, 260);
        if (e.name.size() <= 12)
            c.writeString(p + 304, e.name, 14);
    };
    stdcall(k, "FindFirstFileA", 2, [this, fillFind](Cpu &c) {
        const std::string full = drivePath(c.string(c.arg(0)));
        const size_t slash = full.rfind('\\');
        const std::string folder = full.substr(0, slash);
        const std::string pattern = full.substr(slash + 1);
        auto find = std::make_shared<FindObject>();
        // The writable copies first, then the drive's, each name once.
        std::vector<stdfs::path> dirs;
        const stdfs::path copy = hostPath(folder + "\\", true);
        const stdfs::path own = hostPath(folder + "\\", false);
        for (const stdfs::path &d : {copy, own})
            if (std::find(dirs.begin(), dirs.end(), d) == dirs.end() && !d.empty())
                dirs.push_back(d);
        // A folder without a writable copy: hostPath(.., true) gave the drive's own.
        std::vector<std::string> seen;
        for (const stdfs::path &d : dirs) {
            std::error_code ec;
            for (const auto &e : stdfs::directory_iterator(d, ec)) {
                const std::string name = e.path().filename().string();
                if (!matches(pattern.c_str(), name.c_str()) ||
                    std::find(seen.begin(), seen.end(), lower(name)) != seen.end())
                    continue;
                seen.push_back(lower(name));
                find->entries.push_back({name, e.path()});
            }
        }
        std::sort(find->entries.begin(), find->entries.end(),
                  [](const auto &a, const auto &b) { return lower(a.name) < lower(b.name); });
        if (find->entries.empty()) {
            _lastError = kFileNotFound;
            return kInvalidHandle;
        }
        fillFind(c, c.arg(1), find->entries[0]);
        find->next = 1;
        return addHandle(find);
    });
    stdcall(k, "FindNextFileA", 2, [this, fillFind](Cpu &c) {
        auto find = object<FindObject>(c.arg(0));
        if (!find || find->next >= find->entries.size()) {
            _lastError = kNoMoreFiles;
            return 0u;
        }
        fillFind(c, c.arg(1), find->entries[find->next++]);
        return 1u;
    });
    stdcall(k, "FindClose", 1, [this](Cpu &c) { return closeHandle(c.arg(0)) ? 1u : 0u; });

    stdcall(k, "GetFileAttributesA", 1, [this](Cpu &c) {
        const stdfs::path p = hostPath(c.string(c.arg(0)), false);
        std::error_code ec;
        if (p.empty() || !stdfs::exists(p, ec)) {
            _lastError = kFileNotFound;
            return kInvalidHandle;
        }
        if (stdfs::is_directory(p, ec))
            return kDirectory;
        const Drive *d = nullptr;
        for (const Drive &drive : _drives)
            if (drive.letter == drivePath(c.string(c.arg(0)))[0])
                d = &drive;
        return d && d->type == 5 ? kArchive | kReadOnly : kArchive;
    });
    stdcall(k, "SetFileAttributesA", 2, [](Cpu &) { return 1u; });
    stdcall(k, "CreateDirectoryA", 2, [this, writable](Cpu &c) {
        const std::string full = drivePath(c.string(c.arg(0)));
        std::error_code ec;
        if (!writable(full)) {
            _lastError = kAccessDenied;
            return 0u;
        }
        if (stdfs::is_directory(hostPath(full, false), ec)) {
            _lastError = kAlreadyExists;
            return 0u;
        }
        return stdfs::create_directories(hostPath(full, true), ec) ? 1u : 0u;
    });
    // Only the writable copies are removed: the drive's own files stay.
    auto remove = [this, writable](const std::string &name) {
        const std::string full = drivePath(name);
        std::error_code ec;
        if (!writable(full))
            return false;
        const stdfs::path p = hostPath(full, true);
        if (!stdfs::exists(p, ec)) {
            _lastError = kFileNotFound;
            return false;
        }
        return stdfs::remove(p, ec);
    };
    stdcall(k, "DeleteFileA", 1, [remove](Cpu &c) { return remove(c.string(c.arg(0))) ? 1u : 0u; });
    stdcall(k, "RemoveDirectoryA", 1, [remove](Cpu &c) { return remove(c.string(c.arg(0))) ? 1u : 0u; });
    stdcall(k, "MoveFileA", 2, [this, writable, writableCopy](Cpu &c) {
        const std::string from = c.string(c.arg(0));
        const std::string to = c.string(c.arg(1));
        if (!writable(drivePath(from)) || !writable(drivePath(to))) {
            _lastError = kAccessDenied;
            return 0u;
        }
        const stdfs::path source = writableCopy(from, true);
        const stdfs::path target = hostPath(to, true);
        std::error_code ec;
        stdfs::create_directories(target.parent_path(), ec);
        stdfs::rename(source, target, ec);
        return ec ? 0u : 1u;
    });

    // Folders and drives.
    stdcall(k, "GetCurrentDirectoryA", 2, [this](Cpu &c) {
        const std::string current = driveCurrent();
        const uint32_t size = c.arg(0);
        if (size <= current.size())
            return uint32_t(current.size() + 1);
        c.writeString(c.arg(1), current, size);
        return uint32_t(current.size());
    });
    stdcall(k, "SetCurrentDirectoryA", 1, [this](Cpu &c) {
        const std::string full = drivePath(c.string(c.arg(0)));
        std::error_code ec;
        if (!stdfs::is_directory(hostPath(full, false), ec)) {
            _lastError = kPathNotFound;
            return 0u;
        }
        setCurrentFolder(full);
        return 1u;
    });
    // MoveFileExA(from, to, flags): as MoveFileA, onto a file that's there
    // with MOVEFILE_REPLACE_EXISTING (1); with no `to` (and
    // MOVEFILE_DELAY_UNTIL_REBOOT, 4, as there's no reboot) the file's
    // deleted now.
    stdcall(k, "MoveFileExA", 3, [this, writable, writableCopy](Cpu &c) {
        const std::string from = c.string(c.arg(0));
        if (!writable(drivePath(from))) {
            _lastError = kAccessDenied;
            return 0u;
        }
        std::error_code ec;
        if (!c.arg(1)) {
            const stdfs::path gone = hostPath(from, true);
            return stdfs::remove(gone, ec) ? 1u : 0u;
        }
        const std::string to = c.string(c.arg(1));
        if (!writable(drivePath(to))) {
            _lastError = kAccessDenied;
            return 0u;
        }
        const stdfs::path source = writableCopy(from, true);
        const stdfs::path target = hostPath(to, true);
        if (stdfs::exists(target, ec)) {
            if (!(c.arg(2) & 1)) {
                _lastError = 183; // ERROR_ALREADY_EXISTS
                return 0u;
            }
            stdfs::remove(target, ec);
        }
        stdfs::create_directories(target.parent_path(), ec);
        stdfs::rename(source, target, ec);
        return ec ? 0u : 1u;
    });
    // GetShortPathNameA(long, short, size): the name as it is, all names
    // being short enough.
    stdcall(k, "GetShortPathNameA", 3, [](Cpu &c) {
        const std::string name = c.string(c.arg(0));
        if (c.arg(2) <= name.size())
            return uint32_t(name.size() + 1);
        c.writeString(c.arg(1), name, c.arg(2));
        return uint32_t(name.size());
    });
    // GetTempPathA(size, buffer): tempFolder.
    stdcall(k, "GetTempPathA", 2, [this](Cpu &c) {
        if (c.arg(0) <= tempFolder.size())
            return uint32_t(tempFolder.size() + 1);
        c.writeString(c.arg(1), tempFolder, c.arg(0));
        return uint32_t(tempFolder.size());
    });
    // The file functions take ANSI names, as Reluva's names are.
    stdcall(k, "AreFileApisANSI", 0, [](Cpu &) { return 1u; });
    stdcall(k, "SetFileApisToANSI", 0, [](Cpu &) { return 0u; });
    stdcall(k, "SetFileApisToOEM", 0, [](Cpu &) { return 0u; });
    // SetFileTime(handle, created, accessed, written): the host file keeps
    // its own times.
    stdcall(k, "SetFileTime", 4, [](Cpu &) { return 1u; });
    // GetFullPathNameA(name, size, buffer, filePart*)
    stdcall(k, "GetFullPathNameA", 4, [this](Cpu &c) {
        const std::string full = drivePath(c.string(c.arg(0)));
        const uint32_t size = c.arg(1);
        if (size <= full.size())
            return uint32_t(full.size() + 1);
        c.writeString(c.arg(2), full, size);
        if (c.arg(3))
            c.write32(c.arg(3), c.arg(2) + uint32_t(full.rfind('\\') + 1));
        return uint32_t(full.size());
    });
    stdcall(k, "GetWindowsDirectoryA", 2, [](Cpu &c) {
        c.writeString(c.arg(0), "C:\\WINDOWS", c.arg(1));
        return 10u;
    });
    stdcall(k, "GetSystemDirectoryA", 2, [](Cpu &c) {
        c.writeString(c.arg(0), "C:\\WINDOWS\\SYSTEM", c.arg(1));
        return 17u;
    });
    stdcall(k, "GetLogicalDrives", 0, [this](Cpu &) {
        uint32_t mask = 0;
        for (const Drive &d : _drives)
            mask |= 1u << (d.letter - 'A');
        return mask;
    });
    stdcall(k, "GetLogicalDriveStringsA", 2, [this](Cpu &c) {
        std::vector<char> letters;
        for (const Drive &d : _drives)
            letters.push_back(d.letter);
        std::sort(letters.begin(), letters.end());
        const uint32_t need = uint32_t(letters.size() * 4);
        if (c.arg(0) <= need)
            return need + 1;
        uint32_t p = c.arg(1);
        for (char l : letters) {
            const char root[4] = {l, ':', '\\', 0};
            for (char ch : root)
                c.write8(p++, uint8_t(ch));
        }
        c.write8(p, 0);
        return need;
    });
    // The drive a root path ("D:\", or the current one for NULL) is.
    auto rootDrive = [this](Cpu &c, uint32_t root) -> const Drive * {
        const char letter = char(std::toupper(root ? c.read8(root) : uint8_t(_currentFolder[0])));
        for (const Drive &d : _drives)
            if (d.letter == letter)
                return &d;
        return nullptr;
    };
    stdcall(k, "GetDriveTypeA", 1, [rootDrive](Cpu &c) {
        const Drive *d = rootDrive(c, c.arg(0));
        return d ? d->type : 1u; // DRIVE_NO_ROOT_DIR
    });
    // GetVolumeInformationA(root, name, nameSize, serial*, maxComponent*, flags*, fsName, fsNameSize)
    stdcall(k, "GetVolumeInformationA", 8, [this, rootDrive](Cpu &c) {
        const Drive *d = rootDrive(c, c.arg(0));
        if (!d) {
            _lastError = kPathNotFound;
            return 0u;
        }
        if (c.arg(1))
            c.writeString(c.arg(1), d->label, c.arg(2));
        if (c.arg(3))
            c.write32(c.arg(3), d->serial);
        if (c.arg(4))
            c.write32(c.arg(4), 255);
        if (c.arg(5))
            c.write32(c.arg(5), d->type == 5 ? 0x4 : 0x6); // case preserving, Unicode on disk
        if (c.arg(6))
            c.writeString(c.arg(6), d->type == 5 ? "CDFS" : "FAT32", c.arg(7));
        return 1u;
    });
    // GetDiskFreeSpaceA(root, sectorsPerCluster*, bytesPerSector*, free*, total*): a
    // gigabyte free of two (what a program of the time could count).
    stdcall(k, "GetDiskFreeSpaceA", 5, [rootDrive](Cpu &c) {
        const Drive *d = rootDrive(c, c.arg(0));
        if (!d)
            return 0u;
        const uint32_t values[] = {8, 512, d->type == 5 ? 0u : 0x40000u, 0x80000};
        for (int i = 0; i < 4; ++i)
            if (c.arg(i + 1))
                c.write32(c.arg(i + 1), values[i]);
        return 1u;
    });

    // File mappings, read as a copy: CreateFileMappingA(file, security,
    // protect, sizeHigh, sizeLow, name), MapViewOfFile(mapping, access,
    // offsetHigh, offsetLow, bytes).
    // File mappings: a view is a copy of the file's bytes; a view of a
    // writable mapping (PAGE_READWRITE, 4) goes back to the file when it's
    // flushed or unmapped, the file growing to the mapping's size as on
    // Windows. RTPatch builds each file it patches in a view this way.
    struct View {
        std::shared_ptr<MappingObject> mapping;
        uint32_t offset = 0;
        uint32_t size = 0;
    };
    auto views = std::make_shared<std::map<uint32_t, View>>();
    stdcall(k, "CreateFileMappingA", 6, [this](Cpu &c) -> uint32_t {
        auto m = std::make_shared<MappingObject>();
        if (auto f = object<FileObject>(c.arg(0))) {
            m->file = f;
            const long at = std::ftell(f->file);
            std::fseek(f->file, 0, SEEK_END);
            m->data.resize(size_t(std::ftell(f->file)));
            std::fseek(f->file, 0, SEEK_SET);
            m->data.resize(std::fread(m->data.data(), 1, m->data.size(), f->file));
            std::fseek(f->file, at, SEEK_SET);
        } else {
            m->data.resize(c.arg(4)); // memory only (a handle of -1)
        }
        const uint32_t protect = c.arg(2) & 0xff;
        m->writable = protect == 0x04 || protect == 0x40; // PAGE_READWRITE, PAGE_EXECUTE_READWRITE
        if (c.arg(4) > m->data.size())
            m->data.resize(c.arg(4));
        return addHandle(m);
    });
    stdcall(k, "MapViewOfFile", 5, [this, views](Cpu &c) -> uint32_t {
        auto m = object<MappingObject>(c.arg(0));
        if (!m)
            return 0u;
        const uint32_t offset = c.arg(3);
        if (offset > m->data.size())
            return 0u;
        const uint32_t bytes = c.arg(4) ? c.arg(4) : uint32_t(m->data.size() - offset);
        const uint32_t p = _arena->alloc(std::max(bytes, 1u), 0x10000);
        if (p) {
            std::memcpy(c.memory().data() + p, m->data.data() + offset,
                        std::min<size_t>(bytes, m->data.size() - offset));
            (*views)[p] = {m, offset, bytes};
        }
        return p;
    });
    // A view's bytes back to its file, where it's one of a writable mapping.
    auto writeBack = [](Cpu &c, uint32_t at, const View &v) {
        if (!v.mapping->writable || !v.mapping->file || !v.mapping->file->file)
            return;
        std::FILE *f = v.mapping->file->file;
        const long was = std::ftell(f);
        std::fseek(f, long(v.offset), SEEK_SET);
        std::fwrite(c.memory().data() + at, 1, v.size, f);
        std::fflush(f);
        std::fseek(f, was, SEEK_SET);
        std::memcpy(v.mapping->data.data() + v.offset, c.memory().data() + at,
                    std::min<size_t>(v.size, v.mapping->data.size() - v.offset));
    };
    stdcall(k, "FlushViewOfFile", 2, [views, writeBack](Cpu &c) {
        for (const auto &[at, v] : *views)
            if (c.arg(0) >= at && c.arg(0) - at < std::max(v.size, 1u))
                writeBack(c, at, v);
        return 1u;
    });
    stdcall(k, "UnmapViewOfFile", 1, [this, views, writeBack](Cpu &c) {
        if (auto it = views->find(c.arg(0)); it != views->end()) {
            writeBack(c, it->first, it->second);
            views->erase(it);
        }
        _arena->free(c.arg(0));
        return 1u;
    });
    stdcall(k, "SetErrorMode", 1, [](Cpu &) { return 0u; });
}

// Files found through mapPath.

std::string Win32Process::fullPath(const std::string &path) const {
    std::string p = path;
    std::replace(p.begin(), p.end(), '/', '\\');
    if (p.rfind("\\\\", 0) == 0) // a device's ("\\.\COM1") or a network path, as it is
        return p;
    // From the drive's root for a name with a drive or a leading backslash,
    // else from the current folder.
    std::string full = _currentFolder;
    if (p.size() >= 2 && p[1] == ':') {
        full = p.substr(0, 2) + '\\';
        p.erase(0, 2);
    } else if (!p.empty() && p[0] == '\\') {
        full = _currentFolder.substr(0, 2) + '\\';
    }
    while (!p.empty() && p[0] == '\\')
        p.erase(0, 1);
    if (!full.empty() && full.back() != '\\')
        full += '\\';
    // ".\" and "..\" as Windows resolves them.
    while (!p.empty()) {
        const size_t slash = p.find('\\');
        const std::string part = p.substr(0, slash);
        p = slash == std::string::npos ? std::string() : p.substr(slash + 1);
        if (part == ".")
            continue;
        if (part == "..") {
            if (full.size() > 3) {
                full.pop_back();
                full.erase(full.rfind('\\') + 1);
            }
            continue;
        }
        full += part;
        if (slash != std::string::npos || p.size())
            full += '\\';
    }
    return full;
}

void Win32Process::setCurrentFolder(const std::string &folder) {
    _currentFolder = fullPath(folder);
    if (_currentFolder.empty() || _currentFolder.back() != '\\')
        _currentFolder += '\\';
}

uint32_t Win32Process::openFile(const std::string &windowsPath, const char *mode) {
    const std::string full = fullPath(windowsPath);
    const bool writing = std::strpbrk(mode, "wa+") != nullptr;
    const auto host = mapPath ? mapPath(full, writing) : std::nullopt;
    if (!host) {
        _lastError = writing ? kErrorAccessDenied : kErrorFileNotFound;
        return 0;
    }
    // A file opened to be changed, not replaced, where the program writes
    // elsewhere than it reads (a save folder beside the install): its copy
    // there starts as the file was.
    if (writing && mode[0] != 'w') {
        std::error_code ec;
        const auto readable = mapPath(full, false);
        if (readable && *readable != *host && std::filesystem::exists(*readable, ec) &&
            !std::filesystem::exists(*host, ec))
            std::filesystem::copy_file(*readable, *host, ec);
    }
    std::FILE *f = std::fopen(host->string().c_str(), mode);
    if (!f) {
        _lastError = kErrorFileNotFound;
        return 0;
    }
    const uint32_t handle = _nextFile;
    _nextFile += 4;
    _files[handle] = {f, full};
    return handle;
}

Win32Process::OpenFile *Win32Process::file(uint32_t handle) {
    auto it = _files.find(handle);
    return it == _files.end() ? nullptr : &it->second;
}

std::vector<std::FILE *> Win32Process::hostFiles() const {
    std::vector<std::FILE *> files;
    for (const auto &[handle, object] : _handles) {
        if (const auto f = std::dynamic_pointer_cast<FileObject>(object); f && f->file)
            files.push_back(f->file);
        else if (const auto m = std::dynamic_pointer_cast<MappingObject>(object); m && m->file && m->file->file)
            files.push_back(m->file->file);
    }
    for (const auto &[handle, f] : _files)
        files.push_back(f.file);
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    return files;
}

bool Win32Process::closeFile(uint32_t handle) {
    auto it = _files.find(handle);
    if (it == _files.end())
        return false;
    std::fclose(it->second.file);
    _files.erase(it);
    return true;
}

void Win32Process::addFileStandIns() {
    const char *k = "KERNEL32.dll";

    // Paths, folders and room, where the program sees no drives (mapPath):
    // the drives' stand-ins, added with them, take over.
    stdcall(k, "GetFullPathNameA", 4, [this](Cpu &c) {
        const std::string full = fullPath(c.string(c.arg(0)));
        if (c.arg(1) <= full.size())
            return uint32_t(full.size() + 1);
        c.writeString(c.arg(2), full, c.arg(1));
        if (c.arg(3))
            c.write32(c.arg(3), c.arg(2) + uint32_t(full.rfind('\\') + 1));
        return uint32_t(full.size());
    });
    for (const auto &[name, folder] : {std::pair<const char *, const char *>{"GetWindowsDirectory", "C:\\WINDOWS"},
                                       {"GetSystemDirectory", "C:\\WINDOWS\\SYSTEM"}}) {
        const std::string path = folder;
        stdcall(k, (std::string(name) + "A").c_str(), 2, [path](Cpu &c) {
            if (c.arg(1) <= path.size())
                return uint32_t(path.size() + 1);
            c.writeString(c.arg(0), path, c.arg(1));
            return uint32_t(path.size());
        });
        stdcall(k, (std::string(name) + "W").c_str(), 2, [path](Cpu &c) {
            if (c.arg(1) <= path.size())
                return uint32_t(path.size() + 1);
            for (size_t i = 0; i <= path.size(); ++i)
                c.write16(c.arg(0) + 2 * uint32_t(i), i < path.size() ? uint16_t(path[i]) : 0);
            return uint32_t(path.size());
        });
    }
    // GetDiskFreeSpaceA(root, sectorsPerCluster*, bytesPerSector*, free*,
    // total*): a gigabyte free of two, what a program of the time could
    // count.
    stdcall(k, "GetDiskFreeSpaceA", 5, [](Cpu &c) {
        const uint32_t values[] = {8, 512, 0x40000, 0x80000};
        for (int i = 0; i < 4; ++i)
            if (c.arg(i + 1))
                c.write32(c.arg(i + 1), values[i]);
        return 1u;
    });
    // SetFileTime(handle, created, accessed, written): the host file keeps
    // its own times.
    stdcall(k, "SetFileTime", 4, [](Cpu &) { return 1u; });

    // GetPrivateProfileString and GetPrivateProfileInt: a key's value in a
    // section of an INI file, names compared without case, the file in the
    // Windows folder when it's named without a path. The value is the rest
    // of its line, without the spaces around it, or the quotes.
    const auto profileValue = [this](Cpu &c, uint32_t section, uint32_t key,
                                     uint32_t file) -> std::optional<std::string> {
        if (!section || !key || !file)
            return std::nullopt;
        std::string name = c.string(file);
        if (name.find_first_of("\\/:") == std::string::npos)
            name = "C:\\WINDOWS\\" + name;
        const auto host = mapPath ? mapPath(fullPath(name), false) : std::nullopt;
        std::vector<uint8_t> data;
        if (!host || !readFile(*host, data))
            return std::nullopt;
        const std::string wantSection = fs::toLower(c.string(section));
        const std::string wantKey = fs::toLower(c.string(key));
        const auto trim = [](const std::string &s) {
            const size_t first = s.find_first_not_of(" \t\r");
            const size_t last = s.find_last_not_of(" \t\r");
            return first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
        };
        bool inSection = false;
        const std::string text(data.begin(), data.end());
        for (size_t start = 0; start < text.size();) {
            size_t end = text.find('\n', start);
            if (end == std::string::npos)
                end = text.size();
            const std::string line = trim(text.substr(start, end - start));
            start = end + 1;
            if (!line.empty() && line[0] == '[') {
                const size_t close = line.find(']');
                inSection = close != std::string::npos && fs::toLower(trim(line.substr(1, close - 1))) == wantSection;
                continue;
            }
            const size_t eq = line.find('=');
            if (!inSection || eq == std::string::npos || fs::toLower(trim(line.substr(0, eq))) != wantKey)
                continue;
            std::string value = trim(line.substr(eq + 1));
            if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front())
                value = value.substr(1, value.size() - 2);
            return value;
        }
        return std::nullopt;
    };
    // GetPrivateProfileStringA(section, key, default, buffer, size, file):
    // the length copied, cut to fit with its NUL.
    stdcall(k, "GetPrivateProfileStringA", 6, [profileValue](Cpu &c) {
        std::string value = profileValue(c, c.arg(0), c.arg(1), c.arg(5)).value_or(c.arg(2) ? c.string(c.arg(2)) : "");
        if (c.arg(4) == 0)
            return 0u;
        if (value.size() >= c.arg(4))
            value.resize(c.arg(4) - 1);
        c.writeString(c.arg(3), value, c.arg(4));
        return uint32_t(value.size());
    });
    // GetPrivateProfileIntA(section, key, default, file): the value's
    // leading digits.
    stdcall(k, "GetPrivateProfileIntA", 4, [profileValue](Cpu &c) {
        const auto value = profileValue(c, c.arg(0), c.arg(1), c.arg(3));
        return value ? uint32_t(std::strtol(value->c_str(), nullptr, 10)) : c.arg(2);
    });

    // WritePrivateProfileStringA(section, key, value, file): the key set
    // (its name as the file has it; added at its section's end, the
    // section at the file's), or with no
    // value deleted, or with no key its whole section; written back
    // through mapPath, CR-LF ended.
    stdcall(k, "WritePrivateProfileStringA", 4, [this](Cpu &c) {
        if (!c.arg(0) || !c.arg(3) || !mapPath) {
            _lastError = kErrorFileNotFound;
            return 0u;
        }
        std::string name = c.string(c.arg(3));
        if (name.find_first_of("\\/:") == std::string::npos)
            name = "C:\\WINDOWS\\" + name;
        const std::string full = fullPath(name);
        std::vector<uint8_t> data;
        if (const auto from = mapPath(full, false))
            readFile(*from, data);
        std::vector<std::string> lines;
        for (size_t start = 0; start < data.size();) {
            size_t end = std::find(data.begin() + long(start), data.end(), uint8_t('\n')) - data.begin();
            std::string line(data.begin() + long(start), data.begin() + long(end));
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            lines.push_back(line);
            start = end + 1;
        }
        const auto trim = [](const std::string &t) {
            const size_t first = t.find_first_not_of(" \t");
            return first == std::string::npos ? std::string() : t.substr(first, t.find_last_not_of(" \t") - first + 1);
        };
        const std::string section = fs::toLower(c.string(c.arg(0)));
        const bool hasKey = c.arg(1) != 0;
        const std::string key = hasKey ? c.string(c.arg(1)) : std::string();
        // The section's header line, and where it ends (the next header).
        size_t header = lines.size();
        for (size_t i = 0; i < lines.size() && header == lines.size(); ++i) {
            const std::string t = trim(lines[i]);
            if (t.size() > 1 && t[0] == '[' && t.find(']') != std::string::npos &&
                fs::toLower(trim(t.substr(1, t.find(']') - 1))) == section)
                header = i;
        }
        size_t end = header;
        if (header < lines.size())
            for (end = header + 1; end < lines.size(); ++end)
                if (!trim(lines[end]).empty() && trim(lines[end])[0] == '[')
                    break;
        if (!hasKey) {
            if (header < lines.size())
                lines.erase(lines.begin() + long(header), lines.begin() + long(end));
        } else {
            size_t found = lines.size();
            for (size_t i = header + 1; i < end && header < lines.size(); ++i) {
                const size_t eq = lines[i].find('=');
                if (eq != std::string::npos && fs::toLower(trim(lines[i].substr(0, eq))) == fs::toLower(key))
                    found = i;
            }
            if (!c.arg(2)) {
                if (found < lines.size())
                    lines.erase(lines.begin() + long(found));
            } else {
                const std::string line = key + "=" + c.string(c.arg(2));
                if (found < lines.size()) { // its name kept as the file has it
                    lines[found] = trim(lines[found].substr(0, lines[found].find('='))) + "=" + c.string(c.arg(2));
                } else if (header < lines.size()) {
                    // After the section's last line that isn't blank.
                    size_t at = end;
                    while (at > header + 1 && trim(lines[at - 1]).empty())
                        --at;
                    lines.insert(lines.begin() + long(at), line);
                } else {
                    lines.push_back("[" + c.string(c.arg(0)) + "]");
                    lines.push_back(line);
                }
            }
        }
        std::string text;
        for (const std::string &line : lines)
            text += line + "\r\n";
        const auto to = mapPath(full, true);
        if (!to || !writeFile(*to, std::vector<uint8_t>(text.begin(), text.end()))) {
            _lastError = 5; // ERROR_ACCESS_DENIED
            return 0u;
        }
        return 1u;
    });
    // GetTempPathA(size, buffer): tempFolder, which an engine maps to a
    // folder of its own.
    stdcall(k, "GetTempPathA", 2, [this](Cpu &c) {
        if (c.arg(0) <= tempFolder.size())
            return uint32_t(tempFolder.size() + 1);
        c.writeString(c.arg(1), tempFolder, c.arg(0));
        return uint32_t(tempFolder.size());
    });
    // GetTempFileNameA(folder, prefix, unique, name): the folder, three
    // letters of the prefix, a hexadecimal number and ".TMP". Without a
    // number, the first not in use is taken and the file made, empty.
    stdcall(k, "GetTempFileNameA", 4, [this](Cpu &c) {
        std::string folder = c.string(c.arg(0));
        if (!folder.empty() && folder.back() != '\\')
            folder += '\\';
        const std::string prefix = c.arg(1) ? c.string(c.arg(1)).substr(0, 3) : std::string();
        const auto nameFor = [&](uint32_t n) {
            char hex[8];
            std::snprintf(hex, sizeof hex, "%X", n & 0xffff);
            return folder + prefix + hex + ".TMP";
        };
        uint32_t n = c.arg(2) & 0xffff;
        if (!n) {
            for (n = 1; n < 0x10000; ++n) {
                const auto there = mapPath ? mapPath(fullPath(nameFor(n)), false) : std::nullopt;
                std::error_code ec;
                if (!there || !std::filesystem::exists(*there, ec))
                    break;
            }
            const uint32_t h = openFile(nameFor(n), "wb");
            if (!h)
                return 0u;
            closeFile(h);
        }
        c.writeString(c.arg(3), nameFor(n), 260);
        return n;
    });
    // GetShortPathNameA(long, short, size): the path as it is, as Windows
    // gives it where it keeps no short names, if the file is there.
    stdcall(k, "GetShortPathNameA", 3, [this](Cpu &c) {
        const std::string path = c.string(c.arg(0));
        const auto there = mapPath ? mapPath(fullPath(path), false) : std::nullopt;
        std::error_code ec;
        if (!there || !std::filesystem::exists(*there, ec)) {
            _lastError = kErrorFileNotFound;
            return 0u;
        }
        if (c.arg(2) <= path.size())
            return uint32_t(path.size() + 1);
        c.writeString(c.arg(1), path, c.arg(2));
        return uint32_t(path.size());
    });
    // GetFileInformationByHandle(handle, BY_HANDLE_FILE_INFORMATION*): an
    // archive file, its times, its size; one link, the handle as its index.
    stdcall(k, "GetFileInformationByHandle", 2, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        const uint32_t out = c.arg(1);
        if (!f || !c.valid(out, 52)) {
            _lastError = kErrorInvalidHandle;
            return 0u;
        }
        const auto host = mapPath ? mapPath(f->windowsPath, false) : std::nullopt;
        const uint64_t t = host ? fileTimeOf(*host) : kUnixEpoch;
        const long at = std::ftell(f->file);
        std::fseek(f->file, 0, SEEK_END);
        const uint32_t size = uint32_t(std::ftell(f->file));
        std::fseek(f->file, at, SEEK_SET);
        const uint32_t fields[13] = {0x20,
                                     uint32_t(t),
                                     uint32_t(t >> 32),
                                     uint32_t(t),
                                     uint32_t(t >> 32),
                                     uint32_t(t),
                                     uint32_t(t >> 32),
                                     0x52454c55,
                                     0,
                                     size,
                                     1,
                                     0,
                                     c.arg(0)};
        for (uint32_t i = 0; i < 13; ++i)
            c.write32(out + 4 * i, fields[i]);
        return 1u;
    });

    // CreateFileA(name, access, share, security, disposition, flags, template)
    stdcall(k, "CreateFileA", 7, [this](Cpu &c) {
        const std::string name = c.string(c.arg(0));
        const uint32_t access = c.arg(1);
        const uint32_t disposition = c.arg(4);
        const bool write = (access & 0x40000000u) != 0; // GENERIC_WRITE
        const char *mode = "rb";
        switch (disposition) {
        case 1: // CREATE_NEW
        case 2: // CREATE_ALWAYS
            mode = write ? "w+b" : "wb";
            break;
        case 4: // OPEN_ALWAYS
            mode = write ? "r+b" : "rb";
            break;
        default: // OPEN_EXISTING, TRUNCATE_EXISTING
            mode = write ? "r+b" : "rb";
            break;
        }
        uint32_t h = openFile(name, mode);
        // OPEN_ALWAYS makes the file that isn't there (not append mode, whose
        // writes would all go to its end).
        if (!h && disposition == 4 && write)
            h = openFile(name, "w+b");
        return h ? h : kInvalidHandle;
    });
    // A file opened here is a disk file; a statically linked C runtime's
    // open() closes any handle whose type is unknown.
    stdcall(k, "GetFileType", 1, [this](Cpu &c) {
        if (c.arg(0) >= kStdHandles && c.arg(0) <= kStdHandles + 2)
            return 2u;                   // FILE_TYPE_CHAR
        return file(c.arg(0)) ? 1u : 0u; // FILE_TYPE_DISK
    });
    // ReadFile(handle, buffer, size, read, overlapped)
    stdcall(k, "ReadFile", 5, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        const uint32_t buffer = c.arg(1);
        const uint32_t size = c.arg(2);
        if (c.arg(3))
            c.write32(c.arg(3), 0);
        if (!f || !c.valid(buffer, size)) {
            _lastError = kErrorInvalidHandle;
            return 0u;
        }
        const size_t n = std::fread(c.memory().data() + buffer, 1, size, f->file);
        if (c.arg(3))
            c.write32(c.arg(3), uint32_t(n));
        return 1u;
    });
    // SetFilePointer(handle, low, high*, method): 32-bit offsets only.
    stdcall(k, "SetFilePointer", 4, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        if (!f) {
            _lastError = kErrorInvalidHandle;
            return 0xffffffffu;
        }
        static const int kWhence[3] = {SEEK_SET, SEEK_CUR, SEEK_END};
        const int32_t distance = int32_t(c.arg(1));
        if (c.arg(3) > 2) {
            _lastError = 87; // ERROR_INVALID_PARAMETER
            return 0xffffffffu;
        }
        // Before the start: ERROR_NEGATIVE_SEEK, which a C runtime opening
        // a file to append checks for (seeking back a byte for a Ctrl-Z).
        if (std::fseek(f->file, distance, kWhence[c.arg(3)]) != 0) {
            _lastError = 131;
            return 0xffffffffu;
        }
        if (c.arg(2))
            c.write32(c.arg(2), 0);
        return uint32_t(std::ftell(f->file));
    });
    stdcall(k, "GetFileSize", 2, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        if (!f)
            return 0xffffffffu;
        const long at = std::ftell(f->file);
        std::fseek(f->file, 0, SEEK_END);
        const long size = std::ftell(f->file);
        std::fseek(f->file, at, SEEK_SET);
        if (c.arg(1))
            c.write32(c.arg(1), 0);
        return uint32_t(size);
    });
    // GetFileTime(handle, created*, accessed*, written*): all the file's
    // last write.
    stdcall(k, "GetFileTime", 4, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        if (!f)
            return 0u;
        const auto host = mapPath ? mapPath(f->windowsPath, false) : std::nullopt;
        const uint64_t t = host ? fileTimeOf(*host) : kUnixEpoch;
        for (int i = 1; i <= 3; ++i)
            if (c.arg(i)) {
                c.write32(c.arg(i), uint32_t(t));
                c.write32(c.arg(i) + 4, uint32_t(t >> 32));
            }
        return 1u;
    });
    stdcall(k, "CompareFileTime", 2, [](Cpu &c) {
        const uint64_t a = c.read32(c.arg(0)) | uint64_t(c.read32(c.arg(0) + 4)) << 32;
        const uint64_t b = c.read32(c.arg(1)) | uint64_t(c.read32(c.arg(1) + 4)) << 32;
        return a < b ? 0xffffffffu : a > b ? 1u : 0u;
    });
    stdcall(k, "SetEndOfFile", 1, [](Cpu &) { return 1u; });
    stdcall(k, "FlushFileBuffers", 1, [this](Cpu &c) {
        if (OpenFile *f = file(c.arg(0)))
            std::fflush(f->file);
        return 1u;
    });
    stdcall(k, "CloseHandle", 1, [this](Cpu &c) {
        closeFile(c.arg(0));
        _mappings.erase(c.arg(0));
        return 1u;
    });
    stdcall(k, "DeleteFileA", 1, [this](Cpu &c) {
        const auto host = mapPath ? mapPath(fullPath(c.string(c.arg(0))), true) : std::nullopt;
        std::error_code ec;
        if (!host || !std::filesystem::remove(*host, ec)) {
            _lastError = kErrorFileNotFound;
            return 0u;
        }
        return 1u;
    });
    // MoveFileA(from, to): renamed where the program can write; a file it
    // can only read (the game's own) isn't moved; nor onto one that's there.
    stdcall(k, "MoveFileA", 2, [this](Cpu &c) {
        const std::string fromName = fullPath(c.string(c.arg(0)));
        const std::string toName = fullPath(c.string(c.arg(1)));
        const auto readable = mapPath ? mapPath(fromName, false) : std::nullopt;
        std::error_code ec;
        if (!readable || !std::filesystem::exists(*readable, ec)) {
            _lastError = kErrorFileNotFound;
            return 0u;
        }
        if (const auto there = mapPath(toName, false); there && std::filesystem::exists(*there, ec)) {
            _lastError = kErrorAlreadyExists;
            return 0u;
        }
        const auto from = mapPath(fromName, true);
        const auto to = mapPath(toName, true);
        if (!from || !to || !std::filesystem::exists(*from, ec)) {
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        std::filesystem::rename(*from, *to, ec);
        if (ec) {
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        return 1u;
    });
    // Folders: made and removed only where the program can write, never in
    // its own; ERROR_ALREADY_EXISTS for one that's there, wherever.
    stdcall(k, "CreateDirectoryA", 2, [this](Cpu &c) {
        const std::string name = fullPath(c.string(c.arg(0)));
        std::error_code ec;
        if (const auto there = mapPath ? mapPath(name, false) : std::nullopt;
            there && std::filesystem::exists(*there, ec)) {
            _lastError = kErrorAlreadyExists;
            return 0u;
        }
        const auto to = mapPath ? mapPath(name, true) : std::nullopt;
        if (!to || !std::filesystem::create_directories(*to, ec)) {
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        return 1u;
    });
    // RemoveDirectoryA: an empty folder the program made.
    stdcall(k, "RemoveDirectoryA", 1, [this](Cpu &c) {
        const std::string name = fullPath(c.string(c.arg(0)));
        const auto folder = mapPath ? mapPath(name, true) : std::nullopt;
        std::error_code ec;
        if (!folder || !std::filesystem::is_directory(*folder, ec)) {
            _lastError = kErrorFileNotFound;
            return 0u;
        }
        if (!std::filesystem::is_empty(*folder, ec) || !std::filesystem::remove(*folder, ec)) {
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        return 1u;
    });
    // SetFileAttributesA: done, for a file that's there; the attributes
    // aren't kept (read-only, hidden: nothing here acts on them).
    stdcall(k, "SetFileAttributesA", 2, [this](Cpu &c) {
        const auto host = mapPath ? mapPath(fullPath(c.string(c.arg(0))), false) : std::nullopt;
        std::error_code ec;
        if (!host || !std::filesystem::exists(*host, ec)) {
            _lastError = kErrorFileNotFound;
            return 0u;
        }
        return 1u;
    });
    // CopyFileA(from, to, failIfExists): from anything the program can
    // read (its own files too) to where it can write.
    stdcall(k, "CopyFileA", 3, [this](Cpu &c) {
        const std::string fromName = fullPath(c.string(c.arg(0)));
        const std::string toName = fullPath(c.string(c.arg(1)));
        const auto from = mapPath ? mapPath(fromName, false) : std::nullopt;
        std::error_code ec;
        if (!from || !std::filesystem::is_regular_file(*from, ec)) {
            _lastError = kErrorFileNotFound;
            return 0u;
        }
        if (const auto there = mapPath(toName, false); c.arg(2) && there && std::filesystem::exists(*there, ec)) {
            _lastError = kErrorAlreadyExists;
            return 0u;
        }
        const auto to = mapPath(toName, true);
        if (!to || (std::filesystem::exists(*to, ec) && std::filesystem::equivalent(*from, *to, ec))) {
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        std::filesystem::copy_file(*from, *to, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        return 1u;
    });
    stdcall(k, "GetFileAttributesA", 1, [this](Cpu &c) {
        const auto host = mapPath ? mapPath(fullPath(c.string(c.arg(0))), false) : std::nullopt;
        std::error_code ec;
        if (!host || !std::filesystem::exists(*host, ec)) {
            _lastError = kErrorFileNotFound;
            return 0xffffffffu;
        }
        return std::filesystem::is_directory(*host, ec) ? 0x10u : 0x80u; // DIRECTORY, NORMAL
    });
    stdcall(k, "GetCurrentDirectoryA", 2, [this](Cpu &c) {
        std::string dir = _currentFolder;
        if (dir.size() > 3)
            dir.pop_back(); // no trailing backslash, but for a drive's root
        if (c.arg(0) <= dir.size())
            return uint32_t(dir.size() + 1);
        c.writeString(c.arg(1), dir, c.arg(0));
        return uint32_t(dir.size());
    });
    stdcall(k, "SetCurrentDirectoryA", 1, [this](Cpu &c) {
        setCurrentFolder(c.string(c.arg(0)));
        return 1u;
    });

    // The 16-bit era's: OpenFile(name, OFSTRUCT*, style), _lread, _lclose.
    stdcall(k, "OpenFile", 3, [this](Cpu &c) {
        const std::string name = c.string(c.arg(0));
        const uint32_t style = c.arg(2);
        const uint32_t h = openFile(name, (style & 3) ? "r+b" : "rb");
        if (c.valid(c.arg(1), 136)) {
            c.write8(c.arg(1), 136);
            c.writeString(c.arg(1) + 8, fullPath(name), 128);
        }
        if (!h)
            return kInvalidHandle;
        if (style & 0x4000) { // OF_EXIST: just whether it's there
            closeFile(h);
            return 1u;
        }
        return h;
    });
    stdcall(k, "_lread", 3, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        if (!f || !c.valid(c.arg(1), c.arg(2)))
            return 0xffffffffu;
        return uint32_t(std::fread(c.memory().data() + c.arg(1), 1, c.arg(2), f->file));
    });
    stdcall(k, "_lclose", 1, [this](Cpu &c) { return closeFile(c.arg(0)) ? 0u : 0xffffffffu; });

    // Searches: FindFirstFileA(pattern, WIN32_FIND_DATAA*), FindNextFileA,
    // FindClose. WIN32_FIND_DATAA: attributes, three FILETIMEs, size (high,
    // low), two reserved words, the name (260), the short name (14).
    auto fill = [](Cpu &c, uint32_t data, const std::filesystem::directory_entry &e, const std::string &name = {}) {
        if (!c.valid(data, 320))
            return;
        std::memset(c.memory().data() + data, 0, 320);
        std::error_code ec;
        const bool dir = e.is_directory(ec);
        c.write32(data, dir ? 0x10 : 0x80);
        const uint64_t t = fileTimeOf(e.path());
        for (uint32_t i = 0; i < 3; ++i) {
            c.write32(data + 4 + 8 * i, uint32_t(t));
            c.write32(data + 8 + 8 * i, uint32_t(t >> 32));
        }
        c.write32(data + 32, dir ? 0 : uint32_t(e.file_size(ec)));
        c.writeString(data + 44, name.empty() ? e.path().filename().string() : name, 260);
    };
    stdcall(k, "FindFirstFileA", 2, [this, fill](Cpu &c) {
        const std::string full = fullPath(c.string(c.arg(0)));
        const size_t slash = full.rfind('\\');
        const std::string folder = full.substr(0, slash + 1);
        const std::string pattern = full.substr(slash + 1);
        // A name without wildcards finds that file or folder, through the
        // path mapping as it is (a folder's own name is found even when its
        // parent isn't mapped: the program's folder in C:\, say).
        if (!pattern.empty() && pattern.find_first_of("*?") == std::string::npos) {
            const auto one = mapPath ? mapPath(full, false) : std::nullopt;
            std::error_code ec;
            if (!one || !std::filesystem::exists(*one, ec)) {
                _lastError = kErrorFileNotFound;
                return kInvalidHandle;
            }
            fill(c, c.arg(1), std::filesystem::directory_entry(*one, ec), pattern);
            Search s;
            s.next = 1;
            const uint32_t handle = _nextFile;
            _nextFile += 4;
            _searches[handle] = std::move(s);
            return handle;
        }
        const auto host = mapPath ? mapPath(folder, false) : std::nullopt;
        const auto written = writtenFolder ? writtenFolder(folder) : std::nullopt;
        Search s;
        std::vector<std::string> seen;
        std::vector<std::filesystem::path> dirs;
        if (written)
            dirs.push_back(*written);
        if (host && host != written)
            dirs.push_back(*host);
        for (const std::filesystem::path &dir : dirs) {
            std::error_code ec;
            for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
                const std::string name = it->path().filename().string();
                if (!wildcard(pattern, name) || std::find(seen.begin(), seen.end(), lower(name)) != seen.end())
                    continue;
                seen.push_back(lower(name));
                s.entries.push_back(*it);
            }
        }
        std::sort(s.entries.begin(), s.entries.end(), [](const auto &a, const auto &b) {
            return lower(a.path().filename().string()) < lower(b.path().filename().string());
        });
        if (s.entries.empty()) {
            _lastError = host ? kErrorFileNotFound : kErrorPathNotFound;
            return kInvalidHandle;
        }
        fill(c, c.arg(1), s.entries[0]);
        s.next = 1;
        const uint32_t handle = _nextFile;
        _nextFile += 4;
        _searches[handle] = std::move(s);
        return handle;
    });
    stdcall(k, "FindNextFileA", 2, [this, fill](Cpu &c) {
        auto it = _searches.find(c.arg(0));
        if (it == _searches.end() || it->second.next >= it->second.entries.size()) {
            _lastError = kErrorNoMoreFiles;
            return 0u;
        }
        fill(c, c.arg(1), it->second.entries[it->second.next++]);
        return 1u;
    });
    stdcall(k, "FindClose", 1, [this](Cpu &c) { return _searches.erase(c.arg(0)) ? 1u : 0u; });

    // Mappings: CreateFileMappingA(file, security, protect, sizeHigh,
    // sizeLow, name) and MapViewOfFile(mapping, access, offsetHigh,
    // offsetLow, bytes): a view is a copy of the file's bytes in the
    // process's memory, which is all a program reading its data needs.
    stdcall(k, "CreateFileMappingA", 6, [this](Cpu &c) {
        Mapping m;
        m.file = c.arg(0) == kInvalidHandle ? 0 : c.arg(0);
        m.size = c.arg(4);
        if (m.file) {
            OpenFile *f = file(m.file);
            if (!f) {
                _lastError = kErrorInvalidHandle;
                return 0u;
            }
            if (!m.size) {
                const long at = std::ftell(f->file);
                std::fseek(f->file, 0, SEEK_END);
                m.size = uint32_t(std::ftell(f->file));
                std::fseek(f->file, at, SEEK_SET);
            }
        }
        const uint32_t handle = _nextFile;
        _nextFile += 4;
        _mappings[handle] = m;
        return handle;
    });
    stdcall(k, "MapViewOfFile", 5, [this](Cpu &c) {
        auto it = _mappings.find(c.arg(0));
        if (it == _mappings.end()) {
            _lastError = kErrorInvalidHandle;
            return 0u;
        }
        const Mapping &m = it->second;
        const uint32_t offset = c.arg(3);
        if (offset > m.size)
            return 0u;
        const uint32_t size = c.arg(4) ? std::min(c.arg(4), m.size - offset) : m.size - offset;
        const uint32_t view = _arena->alloc(std::max(size, 1u), Cpu::kPageSize);
        if (!view) {
            _lastError = 8; // ERROR_NOT_ENOUGH_MEMORY
            return 0u;
        }
        if (OpenFile *f = file(m.file)) {
            const long at = std::ftell(f->file);
            std::fseek(f->file, long(offset), SEEK_SET);
            const size_t n = std::fread(c.memory().data() + view, 1, size, f->file);
            (void)n;
            std::fseek(f->file, at, SEEK_SET);
        }
        return view;
    });
    stdcall(k, "UnmapViewOfFile", 1, [this](Cpu &c) {
        _arena->free(c.arg(0));
        return 1u;
    });

    // Drives: C: (a hard disk, where the game is installed) and the CD-ROM
    // drive, whose volume label is the game's CD's if it was given.
    stdcall(k, "GetLogicalDriveStringsA", 2, [this](Cpu &c) {
        std::string list = std::string("C:\\") + '\0' + cdDrive + ":\\" + '\0';
        if (c.arg(0) < list.size() + 1)
            return uint32_t(list.size() + 1);
        for (size_t i = 0; i < list.size(); ++i)
            c.write8(c.arg(1) + uint32_t(i), uint8_t(list[i]));
        c.write8(c.arg(1) + uint32_t(list.size()), 0);
        return uint32_t(list.size());
    });
    stdcall(k, "GetLogicalDrives", 0,
            [this](Cpu &) { return (1u << 2) | (1u << (std::toupper(static_cast<unsigned char>(cdDrive[0])) - 'A')); });
    stdcall(k, "GetDriveTypeA", 1, [this](Cpu &c) {
        const std::string root = upper(c.arg(0) ? c.string(c.arg(0)) : _currentFolder.substr(0, 3));
        if (root.rfind("C:", 0) == 0)
            return 3u; // DRIVE_FIXED
        if (root.rfind(upper(cdDrive) + ":", 0) == 0)
            return 5u; // DRIVE_CDROM
        return 1u;     // DRIVE_NO_ROOT_DIR
    });
    // GetVolumeInformationA(root, name, nameSize, serial*, maxLength*,
    // flags*, fileSystem, fileSystemSize), and its UTF-16 twin, its
    // strings' sizes in characters.
    auto volumeInformation = [this](Cpu &c, bool wide) -> uint32_t {
        auto readString = [&](uint32_t at) {
            if (!wide)
                return c.string(at);
            std::string out;
            for (uint32_t i = 0; i < 260 && c.valid(at + 2 * i, 2); ++i) {
                const uint16_t ch = c.read16(at + 2 * i);
                if (!ch)
                    break;
                out += char(ch < 0x100 ? ch : '?');
            }
            return out;
        };
        auto writeString = [&](uint32_t at, const std::string &text, uint32_t size) {
            if (!wide) {
                c.writeString(at, text, size);
                return;
            }
            for (uint32_t i = 0; i < size; ++i)
                c.write16(at + 2 * i, i < text.size() && i + 1 < size ? uint8_t(text[i]) : 0);
        };
        // The root of a volume, its backslash required ("C:\\"); none is
        // the current folder's.
        const std::string root = c.arg(0) ? upper(readString(c.arg(0))) : upper(_currentFolder.substr(0, 3));
        if (root.size() != 3 || root[1] != ':' || root[2] != '\\') {
            _lastError = 144; // ERROR_DIR_NOT_ROOT
            return 0u;
        }
        const bool cd = root.rfind(upper(cdDrive) + ":", 0) == 0;
        if (cd && cdLabel.empty()) {
            _lastError = 21; // ERROR_NOT_READY: no disc
            return 0u;
        }
        if (!cd && root.rfind("C:", 0) != 0) {
            _lastError = kErrorPathNotFound;
            return 0u;
        }
        if (c.arg(1))
            writeString(c.arg(1), cd ? cdLabel : "", c.arg(2));
        if (c.arg(3))
            c.write32(c.arg(3), cd ? 0x79cd426au : 0x1e1a7a00u); // the retail CD's serial; any for C:
        if (c.arg(4))
            c.write32(c.arg(4), cd ? 110 : 255);
        if (c.arg(5))
            c.write32(c.arg(5), cd ? 0x80004u : 0x700ffu);
        if (c.arg(6))
            writeString(c.arg(6), cd ? "CDFS" : "NTFS", c.arg(7));
        return 1u;
    };
    stdcall(k, "GetVolumeInformationA", 8, [volumeInformation](Cpu &c) { return volumeInformation(c, false); });
    stdcall(k, "GetVolumeInformationW", 8, [volumeInformation](Cpu &c) { return volumeInformation(c, true); });
}

} // namespace reluva::x86
