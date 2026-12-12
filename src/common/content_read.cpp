// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_read.h"

#include "common/content_path_checks.h"
#include "common/sha256.h"

#include <algorithm>
#include <limits>

#include <memory>
#include <new>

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

class FileContentReader : public ContentReader {
public:
    explicit FileContentReader(ContentReadBudget budget) : _budget(budget) {}
    uint64_t size() const override { return _size; }
    uint64_t position() const override { return _position; }
    uint64_t remainingBudget() const override { return _budget.total; }
    Error seek(uint64_t position) override {
        if (position > _size)
            return Error::fail("Content seek outside file");
        _position = position;
        return Error::success();
    }
    Error read(uint64_t length, std::vector<uint8_t> &out) override;
    Error open(const std::filesystem::path &absolutePath);
    Error checkSize() const;

private:
    ContentReadBudget _budget;
    uint64_t _size = 0;
    uint64_t _position = 0;
#if defined(_WIN32)
    ContentHandle _file{INVALID_HANDLE_VALUE};
#else
    Descriptor _file{-1};
#endif
};

Error FileContentReader::open(const std::filesystem::path &absolutePath) {
    if (!absolutePath.is_absolute() || absolutePath.filename().empty())
        return Error::fail("Content file requires an absolute file path");
    for (const auto &part : absolutePath.relative_path())
        if (part == "." || part == ".." || part.empty())
            return Error::fail("Invalid content path component");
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
    _file.reset(CreateFileW(contentWindowsPath(absolutePath).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if (_file.get() == INVALID_HANDLE_VALUE || GetFileType(_file.get()) != FILE_TYPE_DISK ||
        !GetFileInformationByHandle(_file.get(), &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) || info.nNumberOfLinks != 1)
        return Error::fail("Unsafe or missing content file: " + absolutePath.string());
    _size = (static_cast<uint64_t>(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
    if (_size > INT64_MAX)
        return Error::fail("Content size exceeds platform limit");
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
    _file.reset(
        ::openat(directory.get(), absolutePath.filename().c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    if (_file.get() < 0)
        return Error::fail("Cannot open content file: " + absolutePath.string());
    struct stat status {};
    if (::fstat(_file.get(), &status) != 0 || !S_ISREG(status.st_mode) || status.st_nlink != 1 || status.st_size < 0)
        return Error::fail("Unsafe content file: " + absolutePath.string());
    _size = static_cast<uint64_t>(status.st_size);
#endif
    return Error::success();
}

Error FileContentReader::checkSize() const {
#if defined(_WIN32)
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(_file.get(), &info) || info.nNumberOfLinks != 1 ||
        ((static_cast<uint64_t>(info.nFileSizeHigh) << 32) | info.nFileSizeLow) != _size)
        return Error::fail("Content file changed during read");
#else
    struct stat status {};
    if (::fstat(_file.get(), &status) != 0 || status.st_nlink != 1 || status.st_size < 0 ||
        static_cast<uint64_t>(status.st_size) != _size)
        return Error::fail("Content file changed during read");
#endif
    return Error::success();
}

Error FileContentReader::read(uint64_t length, std::vector<uint8_t> &out) {
    if (length > _size - _position || length > _budget.total)
        return Error::fail("Content read exceeds file range or cumulative budget");
    std::vector<uint8_t> bytes;
    if (Error e = allocateBytes(length, _budget.perRead, bytes))
        return e;
    if (Error e = checkSize())
        return e;
    _budget.total -= length;
#if defined(_WIN32)
    LARGE_INTEGER position{};
    position.QuadPart = static_cast<LONGLONG>(_position);
    if (!SetFilePointerEx(_file.get(), position, nullptr, FILE_BEGIN))
        return Error::fail("Cannot seek content file");
    size_t offset = 0;
    while (offset < bytes.size()) {
        const size_t remaining = bytes.size() - offset;
        const DWORD chunk = static_cast<DWORD>(remaining > 65536 ? 65536 : remaining);
        DWORD count = 0;
        if (!ReadFile(_file.get(), bytes.data() + offset, chunk, &count, nullptr) || count == 0)
            return Error::fail("Cannot read complete content file");
        offset += count;
    }
#else
    size_t offset = 0;
    while (offset < bytes.size()) {
        const size_t remaining = bytes.size() - offset;
        const size_t chunk = remaining > 65536 ? 65536 : remaining;
        const auto count = ::pread(_file.get(), bytes.data() + offset, chunk, static_cast<off_t>(_position + offset));
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return Error::fail("Cannot read complete content file");
        offset += static_cast<size_t>(count);
    }
#endif
    if (Error e = checkSize())
        return e;
    _position += length;
    out = std::move(bytes);
    return Error::success();
}

} // namespace

Error readContentFile(const std::filesystem::path &absolutePath, uint64_t limit, std::vector<uint8_t> &out) {
    std::unique_ptr<ContentReader> reader;
    if (Error e = openContentReader(absolutePath, {limit, limit}, reader))
        return e;
    return reader->read(reader->size(), out);
}

Error readContentFileRange(const std::filesystem::path &absolutePath, uint64_t offset, uint64_t length, uint64_t limit,
                           std::vector<uint8_t> &out) {
    std::unique_ptr<ContentReader> reader;
    if (Error e = openContentReader(absolutePath, {limit, limit}, reader))
        return e;
    if (Error e = reader->seek(offset))
        return e;
    return reader->read(length, out);
}

Error openContentReader(const std::filesystem::path &absolutePath, ContentReadBudget budget,
                        std::unique_ptr<ContentReader> &out) {
    auto reader = std::make_unique<FileContentReader>(budget);
    if (Error e = reader->open(absolutePath))
        return e;
    out = std::move(reader);
    return Error::success();
}

Error hashContentFile(const std::filesystem::path &absolutePath, uint64_t &size, std::string &digest) {
    constexpr uint64_t kChunk = 1024 * 1024;
    std::unique_ptr<ContentReader> reader;
    if (Error e = openContentReader(absolutePath, {kChunk, std::numeric_limits<uint64_t>::max()}, reader))
        return e;
    Sha256 hash;
    std::vector<uint8_t> bytes;
    for (uint64_t left = reader->size(); left != 0;) {
        const uint64_t count = std::min(left, kChunk);
        if (Error e = reader->read(count, bytes))
            return e;
        hash.update(bytes.data(), bytes.size());
        left -= count;
    }
    size = reader->size();
    digest = hash.hexDigest();
    return Error::success();
}

} // namespace reluva
