// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_write.h"

namespace reluva {

namespace {

ContentCreateResult refused(Error error) {
    return {ContentCreateState::kRefused, std::move(error)};
}

ContentCreateResult incomplete() {
    return {ContentCreateState::kIncomplete, Error::fail("Incomplete newly created content file")};
}

std::filesystem::path writableRoot(const ContentWritablePaths &paths, ContentStoragePurpose purpose) {
    switch (purpose) {
    case ContentStoragePurpose::kSaves:
        return paths.saves;
    case ContentStoragePurpose::kSettings:
        return paths.settings;
    case ContentStoragePurpose::kRedirected:
        return paths.redirected;
    case ContentStoragePurpose::kCache:
        return paths.cache;
    case ContentStoragePurpose::kSession:
        return paths.session;
    }
    return {};
}

#if defined(_WIN32)
struct WriteHandle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~WriteHandle() {
        if (value != INVALID_HANDLE_VALUE)
            CloseHandle(value);
    }
};
#else
struct WriteHandle {
    int value = -1;
    ~WriteHandle() {
        if (value >= 0)
            ::close(value);
    }
};
#endif

} // namespace

ContentCreateResult createContentFile(const ContentWritablePaths &paths, bool temporaryVanilla,
                                      ContentStoragePurpose purpose, std::string_view name,
                                      const std::vector<ProtectedContentRoot> &sources,
                                      std::span<const uint8_t> bytes, uint64_t limit) {
    if (sources.empty() || bytes.size() > limit || !validContentName(name))
        return refused(Error::fail("Invalid content write name or byte budget"));
    const auto key = normalizeArchiveName(name);
    if (isContentManifestName(key))
        return refused(Error::fail("Reserved content management name"));
    if (temporaryVanilla && purpose == ContentStoragePurpose::kSession) {
        const auto first = key.substr(0, key.find('/'));
        if (first == "saves" || first == "settings" || first == "redirected" || first == "cache")
            return refused(Error::fail("Session write must use the matching storage category"));
    }
    if (Error e = validateContentWritablePaths(paths, temporaryVanilla, sources))
        return refused(std::move(e));
    const auto root = writableRoot(paths, purpose);
    if (root.empty())
        return refused(Error::fail("Unknown writable content category"));
    const auto file = root / std::filesystem::path(std::u8string(key.begin(), key.end()));
    const auto parent = file.parent_path();
    if (Error e = validateContentWriteBoundary(parent, sources))
        return refused(std::move(e));
    std::pair<uint64_t, uint64_t> expected;
    if (Error e = content_storage_detail::directoryIdentity(parent, expected))
        return refused(std::move(e));
#if defined(_WIN32)
    // Pin the checked ancestors against ordinary rename/replacement.
    std::vector<std::unique_ptr<WriteHandle>> ancestors;
    auto current = parent.root_path();
    const auto pin = [&ancestors](const std::filesystem::path &path) {
        auto handle = std::make_unique<WriteHandle>();
        handle->value = CreateFileW(contentWindowsPath(path).c_str(), FILE_READ_ATTRIBUTES,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        if (handle->value == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(handle->value, &info) ||
            !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
            (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            return false;
        ancestors.push_back(std::move(handle));
        return true;
    };
    if (!pin(current))
        return refused(Error::fail("Cannot pin writable filesystem root"));
    for (const auto &part : parent.relative_path()) {
        current /= part;
        if (!pin(current))
            return refused(Error::fail("Cannot pin writable ancestor"));
    }
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(ancestors.back()->value, &info) ||
        expected != std::pair<uint64_t, uint64_t>{info.dwVolumeSerialNumber,
            (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow})
        return refused(Error::fail("Writable parent identity changed"));
    if (Error e = validateContentWriteBoundary(parent, sources))
        return refused(std::move(e));
    PrivateContentSecurity security;
    if (!security.initialize())
        return refused(Error::fail("Cannot initialize writable file security"));
    WriteHandle output;
    output.value = CreateFileW(contentWindowsPath(file).c_str(), GENERIC_WRITE | READ_CONTROL | FILE_READ_ATTRIBUTES,
                               0, security.attributes(), CREATE_NEW,
                               FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (output.value == INVALID_HANDLE_VALUE)
        return refused(Error::fail("Cannot exclusively create content file"));
    if (!security.matches(output.value))
        return incomplete();
    size_t offset = 0;
    while (offset < bytes.size()) {
        const auto chunk = static_cast<DWORD>(std::min<size_t>(bytes.size() - offset, 65536));
        DWORD count = 0;
        if (!WriteFile(output.value, bytes.data() + offset, chunk, &count, nullptr) || count != chunk)
            return incomplete();
        offset += count;
    }
    const bool synced = FlushFileBuffers(output.value) != 0;
    const bool closed = CloseHandle(output.value) != 0;
    output.value = INVALID_HANDLE_VALUE;
#else
    WriteHandle directory;
    directory.value = ::open(parent.root_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (directory.value < 0)
        return refused(Error::fail("Cannot open writable filesystem root"));
    for (const auto &part : parent.relative_path()) {
        const int next = ::openat(directory.value, part.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        if (next < 0)
            return refused(Error::fail("Cannot open writable ancestor"));
        ::close(directory.value);
        directory.value = next;
    }
    struct stat info {};
    if (::fstat(directory.value, &info) != 0 ||
        expected != std::pair<uint64_t, uint64_t>{static_cast<uint64_t>(info.st_dev), static_cast<uint64_t>(info.st_ino)})
        return refused(Error::fail("Writable parent identity changed"));
    if (Error e = validateContentWriteBoundary(parent, sources))
        return refused(std::move(e));
    WriteHandle output;
    output.value = ::openat(directory.value, file.filename().c_str(),
                            O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (output.value < 0)
        return refused(Error::fail("Cannot exclusively create content file"));
    if (::fchmod(output.value, 0600) != 0)
        return incomplete();
    size_t offset = 0;
    while (offset < bytes.size()) {
        const size_t chunk = std::min<size_t>(bytes.size() - offset, 65536);
        const auto count = ::write(output.value, bytes.data() + offset, chunk);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return incomplete();
        offset += static_cast<size_t>(count);
    }
    const bool synced = ::fsync(output.value) == 0;
    const bool closed = ::close(output.value) == 0;
    output.value = -1;
#endif
    if (!synced || !closed)
        return incomplete();
    return {ContentCreateState::kCreated, Error::success()};
}

} // namespace reluva
