// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_read.h"

#include "common/content_path_checks.h"

#include <limits>
#include <new>

#if defined(_WIN32)
#include <fstream>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace reluva {

namespace {

#if !defined(_WIN32)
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

} // namespace

Error readContentFile(const std::filesystem::path &absolutePath, uint64_t limit,
                      std::vector<uint8_t> &out) {
    if (!absolutePath.is_absolute() || absolutePath.filename().empty())
        return Error::fail("Content file requires an absolute file path");
    for (const auto &part : absolutePath.relative_path())
        if (part == "." || part == ".." || part.empty())
            return Error::fail("Invalid content path component");
    std::vector<uint8_t> bytes;
#if defined(_WIN32)
    std::error_code ec;
    auto current = absolutePath.root_path();
    for (const auto &part : absolutePath.relative_path()) {
        current /= part;
        const auto status = std::filesystem::symlink_status(current, ec);
        if (ec || !plainContentEntry(current, status))
            return Error::fail("Unsafe content path: " + current.string());
        if (current == absolutePath ? !plainContentFile(current, status) :
                                      !std::filesystem::is_directory(status))
            return Error::fail("Invalid content path: " + current.string());
    }
    std::ifstream in(absolutePath, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Cannot open content file");
    const std::streamoff size = in.tellg();
    if (size < 0 || size > std::numeric_limits<std::streamsize>::max())
        return Error::fail("Invalid content file size");
    if (Error e = allocateBytes(static_cast<uint64_t>(size), limit, bytes))
        return e;
    in.seekg(0);
    if (!in || (size && !in.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(size))))
        return Error::fail("Cannot read content file");
    if (in.peek() != std::char_traits<char>::eof() || in.bad())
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
    Descriptor file(::openat(directory.get(), absolutePath.filename().c_str(),
                             O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    if (file.get() < 0)
        return Error::fail("Cannot open content file: " + absolutePath.string());
    struct stat status {};
    if (::fstat(file.get(), &status) != 0 || !S_ISREG(status.st_mode) || status.st_nlink != 1 || status.st_size < 0)
        return Error::fail("Unsafe content file: " + absolutePath.string());
    if (Error e = allocateBytes(static_cast<uint64_t>(status.st_size), limit, bytes))
        return e;
    size_t offset = 0;
    while (offset < bytes.size()) {
        const size_t remaining = bytes.size() - offset;
        const size_t chunk = remaining > 65536 ? 65536 : remaining;
        const auto count = ::read(file.get(), bytes.data() + offset, chunk);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return Error::fail("Cannot read complete content file");
        offset += static_cast<size_t>(count);
    }
    uint8_t extra;
    ssize_t count;
    do {
        count = ::read(file.get(), &extra, 1);
    } while (count < 0 && errno == EINTR);
    if (count != 0)
        return Error::fail("Content file changed during read");
#endif
    out = std::move(bytes);
    return Error::success();
}

} // namespace reluva
