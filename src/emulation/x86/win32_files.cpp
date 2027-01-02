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
#include "common/disc_drive.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <ctime>

namespace reluva::x86 {

namespace {

constexpr uint32_t kInvalidHandle = 0xffffffffu;
constexpr uint32_t kErrorFileNotFound = 2;
constexpr uint32_t kErrorPathNotFound = 3;
constexpr uint32_t kErrorAccessDenied = 5;
constexpr uint32_t kErrorInvalidHandle = 6;
constexpr uint32_t kErrorNoMoreFiles = 18;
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

// Unix time as a FILETIME.
uint64_t fileTimeOf(int64_t unixTime) {
    return kUnixEpoch + uint64_t(unixTime) * 10000000ULL;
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
constexpr uint32_t kErrorHandleEof = 38;
constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorOperationAborted = 995;
constexpr uint32_t kErrorIoPending = 997;

// An OVERLAPPED's status (its Internal) for a Windows error, and back: the
// NTSTATUS each error comes from.
uint32_t statusOf(uint32_t error) {
    switch (error) {
    case 0:
        return 0;
    case kErrorHandleEof:
        return 0xc0000011; // STATUS_END_OF_FILE
    case kErrorInvalidParameter:
        return 0xc000000d; // STATUS_INVALID_PARAMETER
    case kErrorOperationAborted:
        return 0xc0000120; // STATUS_CANCELLED
    default:
        return 0xc0000001; // STATUS_UNSUCCESSFUL
    }
}
uint32_t errorOf(uint32_t status) {
    for (const uint32_t error : {0u, kErrorHandleEof, kErrorInvalidParameter, kErrorOperationAborted})
        if (statusOf(error) == status)
            return error;
    return 31; // ERROR_GEN_FAILURE
}
// An OVERLAPPED done: its status and the bytes moved.
void finishOverlapped(Cpu &c, uint32_t overlapped, uint32_t error, uint32_t bytes) {
    c.write32(overlapped, statusOf(error));
    c.write32(overlapped + 4, bytes);
}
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
    // Opened for writing but not written yet: `file` is the drive's own,
    // read only, and this makes the writable copy and opens it.
    std::function<std::FILE *()> makeWritable;
    /** Moves to the writable copy, if it isn't there yet, where `file` was; false if it can't. */
    bool writable() {
        if (!makeWritable)
            return true;
        const long at = std::ftell(file);
        std::FILE *copy = makeWritable();
        makeWritable = nullptr;
        if (!copy)
            return false;
        std::fclose(file);
        file = copy;
        std::fseek(file, at, SEEK_SET);
        return true;
    }
    ~FileObject() override {
        if (file)
            std::fclose(file);
    }
};

// CreateIoCompletionPort's: the packets of I/O done, and posted, in order.
struct PortObject : KernelObject {
    struct Packet {
        uint32_t bytes = 0;
        uint32_t key = 0;
        uint32_t overlapped = 0;
    };
    std::deque<Packet> packets;
};

// To an OVERLAPPED's offset (+8, its high half +12), where a read or write
// given one starts; false past what the host's file offsets hold.
bool seekOverlapped(Cpu &c, FileObject &f, uint32_t overlapped) {
    const uint64_t offset = uint64_t(c.read32(overlapped + 12)) << 32 | c.read32(overlapped + 8);
    return offset <= uint64_t(std::numeric_limits<long>::max()) && std::fseek(f.file, long(offset), SEEK_SET) == 0;
}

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
    // The file a writable mapping writes back to; none for one read only or in memory.
    std::shared_ptr<FileObject> file;
};

// A view of a mapping, written back to its file when it's let go.
struct MappedView {
    std::shared_ptr<MappingObject> mapping;
    uint32_t offset = 0;
    uint32_t bytes = 0;
    bool write = false; // FILE_MAP_WRITE asked for, on a mapping that allows it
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
#if !defined(_WIN32) && !defined(__APPLE__)
            // A case-sensitive file system has the name as given, if at all.
            if (stdfs::exists(p / n, ec)) {
                found = p / n;
            } else
#endif
            {
                // On Windows and macOS exists() ignores case too, so the folder
                // is read for the name as it is spelled there.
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
    stdfs::path own = resolve(drive->root, names);
    // Its bytes there before anything reads them, or copies them to be written.
    if (drive->disc)
        drive->disc->fetch(own);
    return own;
}

// A mapping by name, and a view at an address: as on Windows where no
// other program shares the name (mappings here have none), and the
// address asked for isn't free (views go where there's room). With no
// address asked for, MapViewOfFileEx is `mapView`.
void Win32Process::addMappingLookups(const std::function<uint32_t(Cpu &)> &mapView) {
    const char *k = "KERNEL32.dll";
    stdcall(k, "OpenFileMappingA", 3, [this](Cpu &) {
        _lastError = kErrorFileNotFound;
        return 0u;
    });
    stdcall(k, "MapViewOfFileEx", 6, [this, mapView](Cpu &c) {
        if (c.arg(5)) {
            _lastError = 487; // ERROR_INVALID_ADDRESS
            return 0u;
        }
        return mapView(c);
    });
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
            if (exists && !truncate && hostPath(name, true) != existing) {
                // Programs open files for writing that they only read (Jedi
                // Knight its archives): the copy waits for the first write.
                f->file = std::fopen(existing.string().c_str(), "rb");
                f->makeWritable = [writableCopy, name] {
                    return std::fopen(writableCopy(name, true).string().c_str(), "r+b");
                };
            } else {
                const stdfs::path host = writableCopy(name, !truncate);
                f->file = std::fopen(host.string().c_str(), truncate || !stdfs::exists(host, ec) ? "w+b" : "r+b");
            }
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
    stdcall(k, "_lclose", 1,
            [this](Cpu &c) { return closeHandle(c.arg(0)) || closeFile(c.arg(0)) ? 0u : kInvalidHandle; });
    const auto legacyFile = [this](uint32_t handle) -> std::FILE * {
        if (const auto open = object<FileObject>(handle))
            return open->file;
        const OpenFile *open = file(handle);
        return open ? open->file : nullptr;
    };
    stdcall(k, "_lread", 3, [legacyFile](Cpu &c) {
        auto *file = legacyFile(c.arg(0));
        const uint32_t count = c.arg(2);
        if (!file || !c.valid(c.arg(1), count))
            return kInvalidHandle;
        return uint32_t(std::fread(c.memory().data() + c.arg(1), 1, count, file));
    });
    stdcall(k, "_llseek", 3, [legacyFile](Cpu &c) {
        auto *file = legacyFile(c.arg(0));
        const uint32_t method = c.arg(2);
        if (!file || method > 2)
            return kInvalidHandle;
        constexpr int kOrigins[] = {SEEK_SET, SEEK_CUR, SEEK_END};
        if (std::fseek(file, int32_t(c.arg(1)), kOrigins[method]) != 0)
            return kInvalidHandle;
        return uint32_t(std::ftell(file));
    });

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
                    setEvent(event & ~1u);
                postCompletion(c.arg(0), overlapped);
            }
            _lastError = error;
            return ok ? 1u : 0u;
        }
        auto f = object<FileObject>(c.arg(0));
        if (!f) {
            _lastError = kInvalidHandleError;
            return 0u;
        }
        if (const uint32_t overlapped = c.arg(4); overlapped && _overlappedFiles) {
            // From the OVERLAPPED's offset, done before the call returns, as
            // Windows does for a disk file it has in its cache; at the end,
            // ERROR_HANDLE_EOF.
            if (!seekOverlapped(c, *f, overlapped)) {
                finishOverlapped(c, overlapped, kErrorInvalidParameter, 0);
                _lastError = kErrorInvalidParameter;
                return 0u;
            }
            const uint32_t n = size ? uint32_t(std::fread(c.memory().data() + buffer, 1, size, f->file)) : 0;
            if (done)
                c.write32(done, n);
            if (fileRead && n)
                fileRead(n);
            const uint32_t error = size && !n ? kErrorHandleEof : 0;
            finishOverlapped(c, overlapped, error, n);
            if (!error) {
                if (const uint32_t event = c.read32(overlapped + 16))
                    setEvent(event & ~1u);
                postCompletion(c.arg(0), overlapped);
            }
            _lastError = error;
            return error ? 0u : 1u;
        }
        const size_t n = size ? std::fread(c.memory().data() + buffer, 1, size, f->file) : 0;
        if (done)
            c.write32(done, uint32_t(n));
        if (fileRead && n)
            fileRead(uint32_t(n));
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
            if (const uint32_t status = c.read32(overlapped); _overlappedFiles && status) {
                _lastError = errorOf(status);
                return 0u;
            }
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
            if (const uint32_t overlapped = c.arg(4); overlapped && ok && _overlappedFiles) {
                finishOverlapped(c, overlapped, 0, n);
                if (const uint32_t event = c.read32(overlapped + 16))
                    setEvent(event & ~1u);
                postCompletion(handle, overlapped);
            }
            _lastError = error;
            return ok ? 1u : 0u;
        } else {
            auto f = object<FileObject>(handle);
            if (f && !f->writable()) {
                _lastError = kAccessDenied;
                return 0u;
            }
            const uint32_t overlapped = f && _overlappedFiles ? c.arg(4) : 0;
            if (overlapped && !seekOverlapped(c, *f, overlapped)) {
                finishOverlapped(c, overlapped, kErrorInvalidParameter, 0);
                _lastError = kErrorInvalidParameter;
                return 0u;
            }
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
            if (overlapped) {
                finishOverlapped(c, overlapped, 0, size);
                if (const uint32_t event = c.read32(overlapped + 16))
                    setEvent(event & ~1u);
                postCompletion(handle, overlapped);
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
        if (!f || !f->writable())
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
        const uint64_t t =
            fixedDate ? fileTimeOf(fixedDate) : fileTime(stdfs::last_write_time(hostPath(f->path, false), ec));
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
    auto fillFind = [this](Cpu &c, uint32_t p, const FindObject::Entry &e) {
        if (!c.valid(p, 320))
            return;
        std::memset(c.memory().data() + p, 0, 320);
        std::error_code ec;
        const bool dir = stdfs::is_directory(e.host, ec);
        c.write32(p, dir ? kDirectory : kArchive);
        const uint64_t t = fixedDate ? fileTimeOf(fixedDate) : fileTime(stdfs::last_write_time(e.host, ec));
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
        std::stable_sort(find->entries.begin(), find->entries.end(),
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
    // GetShortPathNameA(long, short, size): the drives keep no short names, so
    // the path is its own, as Windows gives where 8.3 names are off.
    stdcall(k, "GetShortPathNameA", 3, [this](Cpu &c) {
        const std::string path = c.string(c.arg(0));
        std::error_code ec;
        if (!stdfs::exists(hostPath(drivePath(path), false), ec)) {
            _lastError = kErrorFileNotFound;
            return 0u;
        }
        if (c.arg(2) <= path.size())
            return uint32_t(path.size() + 1);
        c.writeString(c.arg(1), path, c.arg(2));
        return uint32_t(path.size());
    });
    // GetTempPathA(size, buffer): a folder on C: that writes go to.
    stdcall(k, "GetTempPathA", 2, [](Cpu &c) {
        constexpr std::string_view kTemp = "C:\\WINDOWS\\TEMP\\";
        if (c.arg(0) <= kTemp.size())
            return uint32_t(kTemp.size() + 1);
        c.writeString(c.arg(1), std::string(kTemp), c.arg(0));
        return uint32_t(kTemp.size());
    });
    stdcall(k, "GetWindowsDirectoryA", 2, [](Cpu &c) {
        c.writeString(c.arg(0), "C:\\WINDOWS", c.arg(1));
        return 10u;
    });
    stdcall(k, "GetSystemDirectoryA", 2, [](Cpu &c) {
        c.writeString(c.arg(0), "C:\\WINDOWS\\SYSTEM", c.arg(1));
        return 17u;
    });
    // SHGetFolderPathA(window, csidl, token, flags, path): the shell's
    // folders, as on a Windows 98 machine with one user. A program may ask
    // SHFOLDER.DLL for it by name, as Scooby.exe does for its saves
    // (0x42a550), so it's there as well as in SHELL32.
    auto folderPath = [this, writable](Cpu &c) -> uint32_t {
        constexpr uint32_t kVersionsFolders = 0x100; // no CSIDL's
        const uint32_t create = 0x8000;              // CSIDL_FLAG_CREATE
        std::string folder;
        // Under a Windows version, the version's (win32_profile.cpp).
        switch (_windowsVersion ? kVersionsFolders : c.arg(1) & 0xff) {
        case kVersionsFolders:
            folder = versionFolder(c.arg(1) & 0xff);
            if (folder.empty())
                return 0x80070057u;
            break;
        case 0x05: // CSIDL_PERSONAL
            folder = "C:\\My Documents";
            break;
        case 0x1a: // CSIDL_APPDATA
        case 0x1c: // CSIDL_LOCAL_APPDATA
        case 0x23: // CSIDL_COMMON_APPDATA
            folder = "C:\\WINDOWS\\Application Data";
            break;
        case 0x24: // CSIDL_WINDOWS
            folder = "C:\\WINDOWS";
            break;
        case 0x25: // CSIDL_SYSTEM
            folder = "C:\\WINDOWS\\SYSTEM";
            break;
        case 0x26: // CSIDL_PROGRAM_FILES
            folder = "C:\\Program Files";
            break;
        default:
            return 0x80070057u; // E_INVALIDARG
        }
        std::error_code ec;
        if (!stdfs::is_directory(hostPath(folder, false), ec)) {
            if (!(c.arg(1) & create) || !writable(folder) || !stdfs::create_directories(hostPath(folder, true), ec))
                return 1u; // S_FALSE: the folder isn't there
        }
        c.writeString(c.arg(4), folder, 260); // MAX_PATH: the buffer's size, by the call's rules
        return 0u;
    };
    stdcall("SHELL32.dll", "SHGetFolderPathA", 5, folderPath);
    stdcall("SHFOLDER.DLL", "SHGetFolderPathA", 5, std::move(folderPath));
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

    // File mappings: CreateFileMappingA(file, security, protect, sizeHigh,
    // sizeLow, name), MapViewOfFile(mapping, access, offsetHigh, offsetLow,
    // bytes). A view is a copy of the bytes, put back into the file when
    // it's flushed or let go if it was mapped for writing: a game that
    // writes a picture through a view reads it back as a file.
    auto views = std::make_shared<std::map<uint32_t, MappedView>>();
    stdcall(k, "CreateFileMappingA", 6, [this](Cpu &c) -> uint32_t {
        auto m = std::make_shared<MappingObject>();
        const uint32_t protect = c.arg(2) & 0xff;
        if (auto f = object<FileObject>(c.arg(0))) {
            const long at = std::ftell(f->file);
            std::fseek(f->file, 0, SEEK_END);
            m->data.resize(size_t(std::ftell(f->file)));
            std::fseek(f->file, 0, SEEK_SET);
            m->data.resize(std::fread(m->data.data(), 1, m->data.size(), f->file));
            std::fseek(f->file, at, SEEK_SET);
            // PAGE_READWRITE and PAGE_EXECUTE_READWRITE; a copy on write never reaches the file.
            if (protect == 0x04 || protect == 0x40) {
                if (!f->writable()) {
                    _lastError = kAccessDenied;
                    return 0u;
                }
                m->file = f;
            }
        } else {
            m->data.resize(c.arg(4)); // memory only (a handle of -1)
        }
        if (c.arg(4) > m->data.size()) {
            const size_t had = m->data.size();
            m->data.resize(c.arg(4));
            // Windows makes the file as long as a writable mapping of it.
            if (m->file) {
                const long at = std::ftell(m->file->file);
                std::fseek(m->file->file, long(had), SEEK_SET);
                std::fwrite(m->data.data() + had, 1, m->data.size() - had, m->file->file);
                std::fflush(m->file->file);
                std::fseek(m->file->file, at, SEEK_SET);
            }
        }
        return addHandle(m);
    });
    auto mapView = [this, views](Cpu &c) -> uint32_t {
        auto m = object<MappingObject>(c.arg(0));
        if (!m)
            return 0u;
        const uint32_t offset = c.arg(3);
        if (offset > m->data.size())
            return 0u;
        const uint32_t bytes = c.arg(4) ? c.arg(4) : uint32_t(m->data.size() - offset);
        const uint32_t p = _arena->alloc(std::max(bytes, 1u), 0x10000);
        if (p) {
            const size_t n = std::min<size_t>(bytes, m->data.size() - offset);
            std::memcpy(c.memory().data() + p, m->data.data() + offset, n);
            if (fileRead && n)
                fileRead(uint32_t(n));
            // FILE_MAP_WRITE, which FILE_MAP_ALL_ACCESS has too.
            (*views)[p] = {m, offset, uint32_t(n), m->file && (c.arg(1) & 2)};
        }
        return p;
    };
    auto writeBack = [](Cpu &c, uint32_t at, const MappedView &v) {
        if (!v.write || !v.bytes)
            return;
        std::memcpy(v.mapping->data.data() + v.offset, c.memory().data() + at, v.bytes);
        std::FILE *file = v.mapping->file->file;
        const long was = std::ftell(file);
        std::fseek(file, long(v.offset), SEEK_SET);
        std::fwrite(v.mapping->data.data() + v.offset, 1, v.bytes, file);
        std::fflush(file);
        std::fseek(file, was, SEEK_SET);
    };
    stdcall(k, "MapViewOfFile", 5, mapView);
    addMappingLookups(mapView);
    // FlushViewOfFile(address, bytes): the whole view, whatever part is asked for.
    stdcall(k, "FlushViewOfFile", 2, [views, writeBack](Cpu &c) {
        auto it = views->upper_bound(c.arg(0));
        if (it == views->begin())
            return 0u;
        --it;
        if (c.arg(0) >= it->first + std::max(it->second.bytes, 1u))
            return 0u;
        writeBack(c, it->first, it->second);
        return 1u;
    });
    stdcall(k, "UnmapViewOfFile", 1, [this, views, writeBack](Cpu &c) {
        auto it = views->find(c.arg(0));
        if (it != views->end()) {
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
    return fullPathFrom(_currentFolder, path);
}

std::string Win32Process::fullPathFrom(const std::string &folder, const std::string &path) {
    std::string p = path;
    std::replace(p.begin(), p.end(), '/', '\\');
    if (p.size() >= 2 && p[1] == ':')
        return p;
    if (!p.empty() && p[0] == '\\')
        return folder.substr(0, 2) + p;
    std::string full = folder;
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
    std::FILE *f = host ? std::fopen(host->string().c_str(), mode) : nullptr;
    if (fileOpened)
        fileOpened(full, f != nullptr);
    if (!host) {
        _lastError = writing ? kErrorAccessDenied : kErrorFileNotFound;
        return 0;
    }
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
            mode = write ? "a+b" : "rb";
            break;
        default: // OPEN_EXISTING, TRUNCATE_EXISTING
            mode = write ? "r+b" : "rb";
            break;
        }
        const uint32_t h = openFile(name, mode);
        if (h && disposition == 4 && write)
            std::fseek(file(h)->file, 0, SEEK_SET);
        return h ? h : kInvalidHandle;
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
        if (fileRead && n)
            fileRead(uint32_t(n));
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
        if (c.arg(3) > 2 || std::fseek(f->file, distance, kWhence[c.arg(3)]) != 0)
            return 0xffffffffu;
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
        const uint64_t t = host ? fileTimeOf(fileDate(*host)) : kUnixEpoch;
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
    // MoveFileA(from, to): fails if `from` isn't there or `to` is. A file
    // where writes go is renamed; one only where they don't (the game's
    // own) is copied, as it can't be taken away.
    stdcall(k, "MoveFileA", 2, [this](Cpu &c) {
        const std::string from = fullPath(c.string(c.arg(0)));
        const std::string to = fullPath(c.string(c.arg(1)));
        const auto source = mapPath ? mapPath(from, false) : std::nullopt;
        const auto writableSource = mapPath ? mapPath(from, true) : std::nullopt;
        const auto target = mapPath ? mapPath(to, true) : std::nullopt;
        std::error_code ec;
        if (!source || !std::filesystem::is_regular_file(*source, ec)) {
            _lastError = kErrorFileNotFound;
            return 0u;
        }
        if (!target) {
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        if (std::filesystem::exists(*target, ec)) {
            _lastError = kAlreadyExists;
            return 0u;
        }
        if (writableSource && std::filesystem::is_regular_file(*writableSource, ec))
            std::filesystem::rename(*writableSource, *target, ec);
        else
            std::filesystem::copy_file(*source, *target, ec);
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
    // _hread is _lread's 32-bit twin: the same, a long count.
    stdcall(k, "_hread", 3, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        if (!f || !c.valid(c.arg(1), c.arg(2)))
            return 0xffffffffu;
        return uint32_t(std::fread(c.memory().data() + c.arg(1), 1, c.arg(2), f->file));
    });
    // _hwrite(file, data, count): a count of 0 cuts the file there, which
    // isn't done here.
    stdcall(k, "_hwrite", 3, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        if (!f || !c.valid(c.arg(1), c.arg(2)))
            return 0xffffffffu;
        return uint32_t(std::fwrite(c.memory().data() + c.arg(1), 1, c.arg(2), f->file));
    });
    // _llseek(file, offset, from: 0 the start, 1 here, 2 the end): where it
    // is then.
    stdcall(k, "_llseek", 3, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        const uint32_t from = c.arg(2);
        if (!f || from > 2 || std::fseek(f->file, long(int32_t(c.arg(1))), int(from)) != 0)
            return 0xffffffffu;
        return uint32_t(std::ftell(f->file));
    });
    stdcall(k, "_lclose", 1, [this](Cpu &c) { return closeFile(c.arg(0)) ? 0u : 0xffffffffu; });

    // Searches: FindFirstFileA(pattern, WIN32_FIND_DATAA*), FindNextFileA,
    // FindClose. WIN32_FIND_DATAA: attributes, three FILETIMEs, size (high,
    // low), two reserved words, the name (260), the short name (14).
    auto fill = [this](Cpu &c, uint32_t data, const std::filesystem::directory_entry &e) {
        if (!c.valid(data, 320))
            return;
        std::memset(c.memory().data() + data, 0, 320);
        std::error_code ec;
        const bool dir = e.is_directory(ec);
        c.write32(data, dir ? 0x10 : 0x80);
        const uint64_t t = fileTimeOf(fileDate(e.path()));
        for (uint32_t i = 0; i < 3; ++i) {
            c.write32(data + 4 + 8 * i, uint32_t(t));
            c.write32(data + 8 + 8 * i, uint32_t(t >> 32));
        }
        c.write32(data + 32, dir ? 0 : uint32_t(e.file_size(ec)));
        c.writeString(data + 44, e.path().filename().string(), 260);
    };
    stdcall(k, "FindFirstFileA", 2, [this, fill](Cpu &c) {
        const std::string full = fullPath(c.string(c.arg(0)));
        const size_t slash = full.rfind('\\');
        const std::string folder = full.substr(0, slash + 1);
        const std::string pattern = full.substr(slash + 1);
        const auto host = mapPath ? mapPath(folder, false) : std::nullopt;
        Search s;
        std::error_code ec;
        if (host)
            for (std::filesystem::directory_iterator it(*host, ec), end; !ec && it != end; it.increment(ec))
                if (wildcard(pattern, it->path().filename().string()))
                    s.entries.push_back(*it);
        std::sort(s.entries.begin(), s.entries.end());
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
    auto mapView = [this](Cpu &c) {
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
            std::fseek(f->file, at, SEEK_SET);
            if (fileRead && n)
                fileRead(uint32_t(n));
        }
        return view;
    };
    stdcall(k, "MapViewOfFile", 5, mapView);
    addMappingLookups(mapView);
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
    // flags*, fileSystem, fileSystemSize)
    stdcall(k, "GetVolumeInformationA", 8, [this](Cpu &c) {
        const std::string root = upper(c.string(c.arg(0)));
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
            c.writeString(c.arg(1), cd ? cdLabel : "", c.arg(2));
        if (c.arg(3))
            c.write32(c.arg(3), cd ? 0x79cd426au : 0x1e1a7a00u); // the retail CD's serial; any for C:
        if (c.arg(4))
            c.write32(c.arg(4), cd ? 110 : 255);
        if (c.arg(5))
            c.write32(c.arg(5), cd ? 0x80004u : 0x700ffu);
        if (c.arg(6))
            c.writeString(c.arg(6), cd ? "CDFS" : "NTFS", c.arg(7));
        return 1u;
    });
}

bool Win32Process::readFinishable(uint32_t id) {
    for (const auto &[overlapped, p] : _pendingReads)
        if (p.routine && p.thread == id) {
            auto device = object<DeviceObject>(p.handle);
            if (!device || device->readable())
                return true;
        }
    return false;
}

void Win32Process::finishReads() {
    const uint32_t self = runningThreadId();
    for (auto it = _pendingReads.begin(); it != _pendingReads.end();) {
        const uint32_t overlapped = it->first;
        const PendingRead p = it->second;
        auto device = object<DeviceObject>(p.handle);
        if (!p.routine || p.thread != self || (device && !device->readable())) {
            ++it;
            continue;
        }
        it = _pendingReads.erase(it);
        uint32_t n = 0;
        uint32_t error = kErrorOperationAborted; // its handle closed
        if (device) {
            error = 0;
            device->read(_cpu, p.buffer, p.size, true, n, error);
        }
        finishOverlapped(_cpu, overlapped, error, n);
        queueApc(self, p.routine, {error, n, overlapped});
    }
}

void Win32Process::addXpOverlappedCalls() {
    const char *k = "KERNEL32.dll";
    _overlappedFiles = true;
    // ReadFileEx and WriteFileEx(handle, buffer, size, overlapped, routine):
    // as ReadFile and WriteFile with the OVERLAPPED, its event left alone
    // (it's the program's to use), then routine(error, bytes, overlapped)
    // queued to the thread, to run at its next alertable wait. A read at the
    // end succeeds, its routine told ERROR_HANDLE_EOF; a device read with
    // nothing there yet waits, its routine queued once there is.
    const auto withRoutine = [this, k](Cpu &c, const char *call) {
        const uint32_t overlapped = c.arg(3);
        // A drive's files and devices: mapPath's have no OVERLAPPED offsets.
        if (!object<FileObject>(c.arg(0)) && !object<DeviceObject>(c.arg(0))) {
            _lastError = kInvalidHandleError;
            return 0u;
        }
        if (!c.valid(overlapped, 20)) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        const uint32_t event = c.read32(overlapped + 16);
        c.write32(overlapped + 16, 0);
        const uint32_t ok = callStandIn(k, call, {c.arg(0), c.arg(1), c.arg(2), 0, overlapped});
        c.write32(overlapped + 16, event);
        const uint32_t error = ok ? 0 : _lastError;
        if (error == kErrorIoPending) {
            PendingRead &p = _pendingReads[overlapped];
            p.routine = c.arg(4);
            p.thread = runningThreadId();
            _lastError = 0;
            return 1u;
        }
        if (error && error != kErrorHandleEof)
            return 0u;
        queueApc(runningThreadId(), c.arg(4), {error, c.read32(overlapped + 4), overlapped});
        _lastError = 0;
        return 1u;
    };
    addMissing(k, "ReadFileEx", 5, [withRoutine](Cpu &c) { return withRoutine(c, "ReadFile"); });
    addMissing(k, "WriteFileEx", 5, [withRoutine](Cpu &c) { return withRoutine(c, "WriteFile"); });
    // CancelIo(handle): its reads left pending end as cancelled: their
    // events set, or their routines queued with ERROR_OPERATION_ABORTED.
    addMissing(k, "CancelIo", 1, [this](Cpu &c) {
        if (!object<KernelObject>(c.arg(0))) {
            _lastError = kInvalidHandleError;
            return 0u;
        }
        for (auto it = _pendingReads.begin(); it != _pendingReads.end();) {
            if (it->second.handle != c.arg(0)) {
                ++it;
                continue;
            }
            const uint32_t overlapped = it->first;
            const PendingRead p = it->second;
            it = _pendingReads.erase(it);
            finishOverlapped(c, overlapped, kErrorOperationAborted, 0);
            if (p.routine)
                queueApc(p.thread, p.routine, {kErrorOperationAborted, 0, overlapped});
            else if (const uint32_t event = c.read32(overlapped + 16))
                signalEventWhen(event, [] { return true; });
        }
        return 1u;
    });
}

void Win32Process::postCompletion(uint32_t handle, uint32_t overlapped) {
    auto link = _ports.find(handle);
    if (link == _ports.end() || (_cpu.read32(overlapped + 16) & 1))
        return;
    if (auto port = object<PortObject>(link->second.port))
        port->packets.push_back({_cpu.read32(overlapped + 4), link->second.key, overlapped});
}

void Win32Process::addXpPortCalls() {
    const char *k = "KERNEL32.dll";
    constexpr uint32_t kWaitTimeout = 258;
    // CreateIoCompletionPort(handle, port, key, threads): a port, for
    // INVALID_HANDLE_VALUE; else the handle's overlapped I/O posts to the
    // port given, or a new one, with the key. However many threads are
    // allowed, one runs at a time here.
    addMissing(k, "CreateIoCompletionPort", 4, [this](Cpu &c) {
        const uint32_t handle = c.arg(0);
        uint32_t port = c.arg(1);
        if (handle == kInvalidHandle) {
            if (port) {
                _lastError = kErrorInvalidParameter;
                return 0u;
            }
            return addHandle(std::make_shared<PortObject>());
        }
        if (!object<KernelObject>(handle) || (port && !object<PortObject>(port))) {
            _lastError = kInvalidHandleError;
            return 0u;
        }
        if (!port)
            port = addHandle(std::make_shared<PortObject>());
        _ports[handle] = {port, c.arg(2)};
        return port;
    });
    addMissing(k, "PostQueuedCompletionStatus", 4, [this](Cpu &c) {
        auto port = object<PortObject>(c.arg(0));
        if (!port) {
            _lastError = kInvalidHandleError;
            return 0u;
        }
        port->packets.push_back({c.arg(1), c.arg(2), c.arg(3)});
        preempt();
        return 1u;
    });
    // GetQueuedCompletionStatus(port, bytes*, key*, overlapped*, time): the
    // oldest packet, waiting for one. A device read left pending on a
    // handle of the port's finishes, and posts, once there are bytes.
    // I/O that failed gives its packet with FALSE and its error; a wait
    // that runs out, FALSE, WAIT_TIMEOUT and no OVERLAPPED.
    addMissing(k, "GetQueuedCompletionStatus", 5, [this](Cpu &c) {
        const uint32_t handle = c.arg(0);
        auto port = object<PortObject>(handle);
        if (!port || !c.valid(c.arg(1), 4) || !c.valid(c.arg(2), 4) || !c.valid(c.arg(3), 4)) {
            _lastError = port ? kErrorInvalidParameter : kInvalidHandleError;
            return 0u;
        }
        const auto finishable = [this, handle](const std::pair<const uint32_t, PendingRead> &read) {
            auto link = _ports.find(read.second.handle);
            auto device = object<DeviceObject>(read.second.handle);
            return !read.second.routine && link != _ports.end() && link->second.port == handle && device &&
                   device->readable();
        };
        const bool got = wait(
            [&] {
                return !port->packets.empty() || std::any_of(_pendingReads.begin(), _pendingReads.end(), finishable);
            },
            c.arg(4));
        if (ending())
            c.abort("the process is ending");
        for (auto it = _pendingReads.begin(); got && it != _pendingReads.end();) {
            if (!finishable(*it)) {
                ++it;
                continue;
            }
            const uint32_t overlapped = it->first;
            const PendingRead p = it->second;
            it = _pendingReads.erase(it);
            uint32_t n = 0;
            uint32_t error = 0;
            object<DeviceObject>(p.handle)->read(c, p.buffer, p.size, true, n, error);
            finishOverlapped(c, overlapped, error, n);
            postCompletion(p.handle, overlapped);
        }
        if (!got || port->packets.empty()) {
            c.write32(c.arg(3), 0);
            _lastError = kWaitTimeout;
            return 0u;
        }
        const PortObject::Packet packet = port->packets.front();
        port->packets.pop_front();
        c.write32(c.arg(1), packet.bytes);
        c.write32(c.arg(2), packet.key);
        c.write32(c.arg(3), packet.overlapped);
        if (packet.overlapped && c.valid(packet.overlapped, 4))
            if (const uint32_t status = c.read32(packet.overlapped)) {
                _lastError = errorOf(status);
                return 0u;
            }
        return 1u;
    });
}

} // namespace reluva::x86
