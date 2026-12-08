// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_read.h"

#include "common/content_path_checks.h"

#include <memory>
#include <new>
#include <optional>

#if !defined(_WIN32)
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace reluva {

namespace {

#if defined(_WIN32)
class ContentHandle {
public:
    explicit ContentHandle(HANDLE handle) : _handle(handle) {}
    ~ContentHandle() {
        if (_handle != INVALID_HANDLE_VALUE)
            CloseHandle(_handle);
    }
    ContentHandle(const ContentHandle &) = delete;
    ContentHandle &operator=(const ContentHandle &) = delete;
    HANDLE get() const { return _handle; }
    void reset(HANDLE handle) {
        if (_handle != INVALID_HANDLE_VALUE)
            CloseHandle(_handle);
        _handle = handle;
    }

private:
    HANDLE _handle;
};
#else
class Descriptor {
public:
    explicit Descriptor(int fd) : _fd(fd) {}
    ~Descriptor() {
        if (_fd >= 0)
            ::close(_fd);
    }
    Descriptor(const Descriptor &) = delete;
    Descriptor &operator=(const Descriptor &) = delete;
    int get() const { return _fd; }
    void reset(int fd) {
        if (_fd >= 0)
            ::close(_fd);
        _fd = fd;
    }

private:
    int _fd;
};
#endif

Error allocateBytes(uint64_t size, uint64_t limit, std::vector<uint8_t> &bytes) {
    if (size > limit || size > bytes.max_size())
        return Error::fail("Content file exceeds resource limit");
    try {
        bytes.resize(static_cast<size_t>(size));
    } catch (const std::bad_alloc &) {
        return Error::fail("Cannot allocate content resource buffer");
    }
    return Error::success();
}

struct ReadRange {
    uint64_t offset;
    uint64_t length;
};

Error allocateRange(uint64_t size, const std::optional<ReadRange> &range, uint64_t limit,
                    std::vector<uint8_t> &bytes) {
    if (range && (range->offset > size || range->length > size - range->offset))
        return Error::fail("Content read range outside file");
    return allocateBytes(range ? range->length : size, limit, bytes);
}

Error readFile(const std::filesystem::path &absolutePath, const std::optional<ReadRange> &range, uint64_t limit,
               std::vector<uint8_t> &out) {
    if (!absolutePath.is_absolute() || absolutePath.filename().empty())
        return Error::fail("Content file requires an absolute file path");
    for (const auto &part : absolutePath.relative_path())
        if (part == "." || part == ".." || part.empty())
            return Error::fail("Invalid content path component");
    std::vector<uint8_t> bytes;
#if defined(_WIN32)
    // Keep every opened ancestor alive without delete sharing. This
    // blocks ordinary rename/replacement of those directories while
    // opening the file by its full path. It is not NT-relative traversal.
    std::vector<std::unique_ptr<ContentHandle>> ancestors;
    auto current = absolutePath.root_path();
    const auto parent = absolutePath.parent_path();
    const auto openDirectory = [&ancestors](const std::filesystem::path &path) {
        // Allocate the owner before acquiring the OS handle.
        auto handle = std::make_unique<ContentHandle>(INVALID_HANDLE_VALUE);
        handle->reset(CreateFileW(contentWindowsPath(path).c_str(), FILE_READ_ATTRIBUTES,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        BY_HANDLE_FILE_INFORMATION info{};
        if (handle->get() == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(handle->get(), &info) ||
            !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
            (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            return false;
        ancestors.push_back(std::move(handle));
        return true;
    };
    if (!openDirectory(current))
        return Error::fail("Cannot open content filesystem root");
    for (const auto &part : parent.relative_path()) {
        if (part.empty())
            continue;
        current /= part;
        if (!openDirectory(current))
            return Error::fail("Unsafe content directory: " + current.string());
    }
    ContentHandle file(CreateFileW(contentWindowsPath(absolutePath).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                   OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if (file.get() == INVALID_HANDLE_VALUE || GetFileType(file.get()) != FILE_TYPE_DISK ||
        !GetFileInformationByHandle(file.get(), &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) || info.nNumberOfLinks != 1)
        return Error::fail("Unsafe or missing content file: " + absolutePath.string());
    const uint64_t size = (static_cast<uint64_t>(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
    if (Error e = allocateRange(size, range, limit, bytes))
        return e;
    if (range) {
        if (range->offset > INT64_MAX)
            return Error::fail("Content range offset exceeds platform limit");
        LARGE_INTEGER position{};
        position.QuadPart = static_cast<LONGLONG>(range->offset);
        if (!SetFilePointerEx(file.get(), position, nullptr, FILE_BEGIN))
            return Error::fail("Cannot seek content file");
    }
    size_t offset = 0;
    while (offset < bytes.size()) {
        const size_t remaining = bytes.size() - offset;
        const DWORD chunk = static_cast<DWORD>(remaining > 65536 ? 65536 : remaining);
        DWORD count = 0;
        if (!ReadFile(file.get(), bytes.data() + offset, chunk, &count, nullptr) || count == 0)
            return Error::fail("Cannot read complete content file");
        offset += count;
    }
    uint8_t extra = 0;
    DWORD count = 0;
    if (!range && (!ReadFile(file.get(), &extra, 1, &count, nullptr) || count != 0))
        return Error::fail("Content file changed during read");
#else
    Descriptor directory(::open(absolutePath.root_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW));
    if (directory.get() < 0)
        return Error::fail("Cannot open content filesystem root");
    const auto parent = absolutePath.parent_path();
    for (const auto &part : parent.relative_path()) {
        if (part.empty())
            continue;
        const int next = ::openat(directory.get(), part.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        if (next < 0)
            return Error::fail("Cannot open content directory: " + part.string());
        directory.reset(next);
    }
    Descriptor file(
        ::openat(directory.get(), absolutePath.filename().c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    if (file.get() < 0)
        return Error::fail("Cannot open content file: " + absolutePath.string());
    struct stat status {};
    if (::fstat(file.get(), &status) != 0 || !S_ISREG(status.st_mode) || status.st_nlink != 1 || status.st_size < 0)
        return Error::fail("Unsafe content file: " + absolutePath.string());
    if (Error e = allocateRange(static_cast<uint64_t>(status.st_size), range, limit, bytes))
        return e;
    size_t offset = 0;
    while (offset < bytes.size()) {
        const size_t remaining = bytes.size() - offset;
        const size_t chunk = remaining > 65536 ? 65536 : remaining;
        const auto count = range ? ::pread(file.get(), bytes.data() + offset, chunk,
                                           static_cast<off_t>(range->offset + offset))
                                 : ::read(file.get(), bytes.data() + offset, chunk);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return Error::fail("Cannot read complete content file");
        offset += static_cast<size_t>(count);
    }
    if (!range) {
        uint8_t extra;
        ssize_t count;
        do {
            count = ::read(file.get(), &extra, 1);
        } while (count < 0 && errno == EINTR);
        if (count != 0)
            return Error::fail("Content file changed during read");
    }
#endif
    out = std::move(bytes);
    return Error::success();
}

} // namespace

Error readContentFile(const std::filesystem::path &absolutePath, uint64_t limit, std::vector<uint8_t> &out) {
    return readFile(absolutePath, std::nullopt, limit, out);
}

Error readContentFileRange(const std::filesystem::path &absolutePath, uint64_t offset, uint64_t length,
                           uint64_t limit, std::vector<uint8_t> &out) {
    return readFile(absolutePath, ReadRange{offset, length}, limit, out);
}

} // namespace reluva
