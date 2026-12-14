// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_write.h"
#include "common/content_identity.h"
#include "common/content_path_checks.h"
#include "common/sha256.h"

#include <fstream>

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

Error writableDestination(const ContentWritablePaths &paths, bool temporaryVanilla, ContentStoragePurpose purpose,
                          std::string_view name, const std::vector<ProtectedContentRoot> &sources,
                          std::filesystem::path &out, bool allowStage = false) {
    if (sources.empty() || !validContentName(name))
        return Error::fail("Invalid content write name or protected inventory");
    const auto key = normalizeArchiveName(name);
    const auto slash = key.find_last_of('/');
    const auto reserved = allowStage && slash != std::string::npos ? std::string_view(key).substr(0, slash)
                          : allowStage                             ? std::string_view{}
                                                                   : std::string_view(key);
    if (isContentStageName(reserved))
        return Error::fail("Reserved content staging name");
    if (isContentManifestName(key))
        return Error::fail("Reserved content management name");
    if (temporaryVanilla && purpose == ContentStoragePurpose::kSession) {
        const auto first = key.substr(0, key.find('/'));
        if (first == "saves" || first == "settings" || first == "redirected" || first == "cache")
            return Error::fail("Session write must use the matching storage category");
    }
    if (Error e = validateContentWritablePaths(paths, temporaryVanilla, sources))
        return e;
    const auto root = writableRoot(paths, purpose);
    if (root.empty())
        return Error::fail("Unknown writable content category");
    const auto relative = std::filesystem::path(std::u8string(key.begin(), key.end()));
#if defined(_WIN32)
    // Reject short-name aliases to existing entries, including retained stages.
    auto current = root;
    for (const auto &part : relative) {
        current /= part;
        WIN32_FIND_DATAW data{};
        const HANDLE found = FindFirstFileW(contentWindowsPath(current).c_str(), &data);
        if (found == INVALID_HANDLE_VALUE) {
            const auto error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
                break;
            return Error::fail("Cannot verify writable path spelling");
        }
        FindClose(found);
        if (CompareStringOrdinal(part.c_str(), -1, data.cFileName, -1, TRUE) != CSTR_EQUAL)
            return Error::fail("Writable path uses an alias");
    }
#endif
    out = root / relative;
    return Error::success();
}

class PinnedParent {
public:
    Error open(const std::filesystem::path &parent, const std::vector<ProtectedContentRoot> &sources) {
        if (Error e = validateContentWriteBoundary(parent, sources))
            return e;
        std::pair<uint64_t, uint64_t> expected;
        if (Error e = content_storage_detail::directoryIdentity(parent, expected))
            return e;
#if defined(_WIN32)
        // Pin the checked ancestors against ordinary rename/replacement.
        auto current = parent.root_path();
        const auto pin = [this](const std::filesystem::path &path) {
            auto handle = std::make_unique<WriteHandle>();
            handle->value =
                CreateFileW(contentWindowsPath(path).c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            BY_HANDLE_FILE_INFORMATION info{};
            if (handle->value == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(handle->value, &info) ||
                !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
                (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                return false;
            _ancestors.push_back(std::move(handle));
            return true;
        };
        if (!pin(current))
            return Error::fail("Cannot pin writable filesystem root");
        for (const auto &part : parent.relative_path()) {
            current /= part;
            if (!pin(current))
                return Error::fail("Cannot pin writable ancestor");
        }
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(_ancestors.back()->value, &info) ||
            expected !=
                std::pair<uint64_t, uint64_t>{info.dwVolumeSerialNumber,
                                              (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow})
            return Error::fail("Writable parent identity changed");
#else
        _directory.value = ::open(parent.root_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        if (_directory.value < 0)
            return Error::fail("Cannot open writable filesystem root");
        for (const auto &part : parent.relative_path()) {
            const int next = ::openat(_directory.value, part.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
            if (next < 0)
                return Error::fail("Cannot open writable ancestor");
            ::close(_directory.value);
            _directory.value = next;
        }
        struct stat info {};
        if (::fstat(_directory.value, &info) != 0 ||
            expected !=
                std::pair<uint64_t, uint64_t>{static_cast<uint64_t>(info.st_dev), static_cast<uint64_t>(info.st_ino)})
            return Error::fail("Writable parent identity changed");
#endif
        if (Error e = validateContentWriteBoundary(parent, sources))
            return e;
        std::pair<uint64_t, uint64_t> actual;
        if (Error e = content_storage_detail::directoryIdentity(parent, actual))
            return e;
        if (actual != expected)
            return Error::fail("Writable parent identity changed");
        return Error::success();
    }
#if !defined(_WIN32)
    int descriptor() const { return _directory.value; }
#endif

private:
#if defined(_WIN32)
    std::vector<std::unique_ptr<WriteHandle>> _ancestors;
#else
    WriteHandle _directory;
#endif
};

Error observeFile(const std::filesystem::path &file, std::pair<uint64_t, uint64_t> &identity) {
#if defined(_WIN32)
    WriteHandle handle;
    handle.value = CreateFileW(contentWindowsPath(file).c_str(), FILE_READ_ATTRIBUTES,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                               FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    BY_HANDLE_FILE_INFORMATION info{};
    if (handle.value == INVALID_HANDLE_VALUE || GetFileType(handle.value) != FILE_TYPE_DISK ||
        !GetFileInformationByHandle(handle.value, &info) || info.nNumberOfLinks != 1 ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return Error::fail("Unsafe writable replacement file");
    identity = {info.dwVolumeSerialNumber, (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow};
#else
    struct stat info {};
    if (::lstat(file.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_nlink != 1)
        return Error::fail("Unsafe writable replacement file");
    identity = {static_cast<uint64_t>(info.st_dev), static_cast<uint64_t>(info.st_ino)};
#endif
    return Error::success();
}

Error verifyFile(const std::filesystem::path &file, std::span<const uint8_t> expected,
                 const std::pair<uint64_t, uint64_t> &identity) {
    std::pair<uint64_t, uint64_t> actual;
    if (Error e = observeFile(file, actual))
        return e;
    if (actual != identity)
        return Error::fail("Writable replacement identity changed");
    std::vector<uint8_t> bytes;
    if (Error e = readContentFile(file, expected.size(), bytes))
        return e;
    if (!std::equal(bytes.begin(), bytes.end(), expected.begin(), expected.end()))
        return Error::fail("Writable replacement bytes changed");
    if (Error e = observeFile(file, actual))
        return e;
    if (actual != identity)
        return Error::fail("Writable replacement identity changed");
    return Error::success();
}

} // namespace

static ContentCreateResult createContentFileImpl(const ContentWritablePaths &paths, bool temporaryVanilla,
                                                 ContentStoragePurpose purpose, std::string_view name,
                                                 const std::vector<ProtectedContentRoot> &sources,
                                                 std::span<const uint8_t> bytes, uint64_t limit, bool allowStage) {
    if (bytes.size() > limit)
        return refused(Error::fail("Content write exceeds byte budget"));
    std::filesystem::path file;
    if (Error e = writableDestination(paths, temporaryVanilla, purpose, name, sources, file, allowStage))
        return refused(std::move(e));
    PinnedParent parent;
    if (Error e = parent.open(file.parent_path(), sources))
        return refused(std::move(e));
#if defined(_WIN32)
    PrivateContentSecurity security;
    if (!security.initialize())
        return refused(Error::fail("Cannot initialize writable file security"));
    WriteHandle output;
    output.value =
        CreateFileW(contentWindowsPath(file).c_str(), GENERIC_WRITE | READ_CONTROL | FILE_READ_ATTRIBUTES, 0,
                    security.attributes(), CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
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
    WriteHandle output;
    output.value = ::openat(parent.descriptor(), file.filename().c_str(),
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

ContentCreateResult createContentFile(const ContentWritablePaths &paths, bool temporaryVanilla,
                                      ContentStoragePurpose purpose, std::string_view name,
                                      const std::vector<ProtectedContentRoot> &sources, std::span<const uint8_t> bytes,
                                      uint64_t limit) {
    return createContentFileImpl(paths, temporaryVanilla, purpose, name, sources, bytes, limit, false);
}

Error prepareContentDirectory(const ContentWritablePaths &paths, bool temporaryVanilla, ContentStoragePurpose purpose,
                              std::string_view name, const std::vector<ProtectedContentRoot> &sources) {
    std::filesystem::path destination;
    if (Error e = writableDestination(paths, temporaryVanilla, purpose, name, sources, destination))
        return e;
    const auto root = writableRoot(paths, purpose);
    std::pair<uint64_t, uint64_t> rootIdentity;
    if (Error e = content_storage_detail::directoryIdentity(root, rootIdentity))
        return e;
    PinnedParent rootPin;
    if (Error e = rootPin.open(root, sources))
        return e;
    // Validate the full destination before creating any intermediate directories.
    if (Error e = validateContentWriteBoundary(destination, sources))
        return e;
    auto current = root;
    for (const auto &part : destination.lexically_relative(root)) {
        const auto child = current / part;
        PinnedParent parent;
        if (Error e = parent.open(current, sources))
            return e;
        if (Error e = validateContentWriteBoundary(child, sources))
            return e;
        std::pair<uint64_t, uint64_t> actual;
        if (Error e = content_storage_detail::directoryIdentity(root, actual))
            return e;
        if (actual != rootIdentity)
            return Error::fail("Writable category root changed");
#if defined(_WIN32)
        const auto native = contentWindowsPath(child);
        PrivateContentSecurity security;
        if (!security.initialize())
            return Error::fail("Cannot initialize writable directory security");
        if (!CreateDirectoryW(native.c_str(), security.attributes()) && GetLastError() != ERROR_ALREADY_EXISTS)
            return Error::fail("Cannot create writable directory");
#else
        if (::mkdirat(parent.descriptor(), part.c_str(), 0700) != 0 && errno != EEXIST)
            return Error::fail("Cannot create writable directory");
#endif
        PinnedParent checked;
        if (Error e = checked.open(child, sources))
            return e;
        current = child;
    }
    std::pair<uint64_t, uint64_t> actual;
    if (Error e = content_storage_detail::directoryIdentity(root, actual))
        return e;
    if (actual != rootIdentity)
        return Error::fail("Writable category root changed");
    return Error::success();
}

Error readWritableContentFile(const ContentWritablePaths &paths, bool temporaryVanilla, ContentStoragePurpose purpose,
                              std::string_view name, const std::vector<ProtectedContentRoot> &sources, uint64_t limit,
                              std::vector<uint8_t> &out) {
    std::filesystem::path file;
    if (Error e = writableDestination(paths, temporaryVanilla, purpose, name, sources, file))
        return e;
    PinnedParent parent;
    if (Error e = parent.open(file.parent_path(), sources))
        return e;
    return readContentFile(file, limit, out);
}

Error openWritableContentReader(const ContentWritablePaths &paths, bool temporaryVanilla, ContentStoragePurpose purpose,
                                std::string_view name, const std::vector<ProtectedContentRoot> &sources,
                                ContentReadBudget budget, std::unique_ptr<ContentReader> &out) {
    std::filesystem::path file;
    if (Error e = writableDestination(paths, temporaryVanilla, purpose, name, sources, file))
        return e;
    PinnedParent parent;
    if (Error e = parent.open(file.parent_path(), sources))
        return e;
    return openContentReader(file, budget, out);
}

ContentReplaceResult replaceContentFile(const ContentWritablePaths &paths, bool temporaryVanilla,
                                        ContentStoragePurpose purpose, std::string_view name,
                                        const std::vector<ProtectedContentRoot> &sources,
                                        std::span<const uint8_t> expected, std::span<const uint8_t> bytes,
                                        uint64_t limit, const std::function<bool()> &beforePublish) {
    const auto refuse = [](Error error) {
        return ContentReplaceResult{ContentReplaceState::kRefused, std::move(error), {}};
    };
    if (expected.size() > limit || bytes.size() > limit)
        return refuse(Error::fail("Content replacement exceeds byte budget"));
    std::filesystem::path file;
    if (Error e = writableDestination(paths, temporaryVanilla, purpose, name, sources, file))
        return refuse(std::move(e));
    PinnedParent parent;
    if (Error e = parent.open(file.parent_path(), sources))
        return refuse(std::move(e));
    std::pair<uint64_t, uint64_t> parentIdentity;
    if (Error e = content_storage_detail::directoryIdentity(file.parent_path(), parentIdentity))
        return refuse(std::move(e));
    std::pair<uint64_t, uint64_t> oldIdentity;
    if (Error e = observeFile(file, oldIdentity))
        return refuse(std::move(e));
    if (Error e = verifyFile(file, expected, oldIdentity))
        return refuse(std::move(e));
    std::string id;
    if (Error e = newContentIdentity(id))
        return refuse(std::move(e));
    const auto stageLeaf = ".rms-stage-" + id;
    const auto stage = file.parent_path() / stageLeaf;
    const auto relative = stage.lexically_relative(writableRoot(paths, purpose)).generic_u8string();
    const std::string stageName(relative.begin(), relative.end());
    const auto created =
        createContentFileImpl(paths, temporaryVanilla, purpose, stageName, sources, bytes, limit, true);
    if (created.state == ContentCreateState::kRefused)
        return refuse(created.error);
    const auto staged = [&stage](Error error) {
        return ContentReplaceResult{ContentReplaceState::kStaged, std::move(error), stage};
    };
    if (created.error)
        return staged(created.error);
    std::pair<uint64_t, uint64_t> stageIdentity;
    if (Error e = observeFile(stage, stageIdentity))
        return staged(std::move(e));
    if (Error e = verifyFile(stage, bytes, stageIdentity))
        return staged(std::move(e));
    if (beforePublish && beforePublish())
        return staged(Error::fail("Content replacement interrupted before publication"));
    PinnedParent checked;
    if (Error e = checked.open(file.parent_path(), sources))
        return staged(std::move(e));
    std::pair<uint64_t, uint64_t> actualParent;
    if (Error e = content_storage_detail::directoryIdentity(file.parent_path(), actualParent))
        return staged(std::move(e));
    if (actualParent != parentIdentity)
        return staged(Error::fail("Writable replacement parent changed"));
    if (Error e = verifyFile(file, expected, oldIdentity))
        return staged(std::move(e));
    if (Error e = verifyFile(stage, bytes, stageIdentity))
        return staged(std::move(e));
#if defined(_WIN32)
    if (!MoveFileExW(contentWindowsPath(stage).c_str(), contentWindowsPath(file).c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return staged(Error::fail("Cannot publish checked content replacement"));
#else
    if (::renameat(checked.descriptor(), stage.filename().c_str(), checked.descriptor(), file.filename().c_str()) != 0)
        return staged(Error::fail("Cannot publish checked content replacement"));
#endif
    return {ContentReplaceState::kReplaced, Error::success(), {}};
}

ContentReplaceResult publishNewContentFile(const ContentWritablePaths &paths, bool temporaryVanilla,
                                           ContentStoragePurpose purpose, std::string_view name,
                                           const std::vector<ProtectedContentRoot> &sources,
                                           std::span<const uint8_t> bytes, uint64_t limit,
                                           const std::function<bool()> &beforePublish) {
    const auto refuse = [](Error error) {
        return ContentReplaceResult{ContentReplaceState::kRefused, std::move(error), {}};
    };
    if (bytes.size() > limit || sources.empty())
        return refuse(Error::fail("Invalid new content publication budget or inventory"));
    std::filesystem::path file;
    if (Error e = writableDestination(paths, temporaryVanilla, purpose, name, sources, file))
        return refuse(std::move(e));
    PinnedParent parent;
    if (Error e = parent.open(file.parent_path(), sources))
        return refuse(std::move(e));
    std::pair<uint64_t, uint64_t> parentIdentity;
    if (Error e = content_storage_detail::directoryIdentity(file.parent_path(), parentIdentity))
        return refuse(std::move(e));
    std::string id;
    if (Error e = newContentIdentity(id))
        return refuse(std::move(e));
    const auto stage = file.parent_path() / (".rms-stage-" + id);
    const auto relative = stage.lexically_relative(writableRoot(paths, purpose)).generic_u8string();
    const std::string stageName(relative.begin(), relative.end());
    const auto created =
        createContentFileImpl(paths, temporaryVanilla, purpose, stageName, sources, bytes, limit, true);
    if (created.state == ContentCreateState::kRefused)
        return refuse(created.error);
    const auto staged = [&stage](Error error) {
        return ContentReplaceResult{ContentReplaceState::kStaged, std::move(error), stage};
    };
    if (created.error)
        return staged(created.error);
    std::pair<uint64_t, uint64_t> stageIdentity;
    if (Error e = observeFile(stage, stageIdentity))
        return staged(std::move(e));
    if (Error e = verifyFile(stage, bytes, stageIdentity))
        return staged(std::move(e));
    if (beforePublish && beforePublish())
        return staged(Error::fail("New content publication interrupted"));
    PinnedParent checked;
    if (Error e = checked.open(file.parent_path(), sources))
        return staged(std::move(e));
    std::pair<uint64_t, uint64_t> actualParent;
    if (Error e = content_storage_detail::directoryIdentity(file.parent_path(), actualParent))
        return staged(std::move(e));
    if (actualParent != parentIdentity)
        return staged(Error::fail("New content publication parent changed"));
    if (Error e = verifyFile(stage, bytes, stageIdentity))
        return staged(std::move(e));
#if defined(_WIN32)
    if (!MoveFileExW(contentWindowsPath(stage).c_str(), contentWindowsPath(file).c_str(), MOVEFILE_WRITE_THROUGH))
        return staged(Error::fail("Cannot publish new content file"));
#else
    if (::linkat(checked.descriptor(), stage.filename().c_str(), checked.descriptor(), file.filename().c_str(), 0) != 0)
        return staged(Error::fail("Cannot publish new content file"));
    if (::unlinkat(checked.descriptor(), stage.filename().c_str(), 0) != 0)
        return {ContentReplaceState::kReplaced, Error::fail("Published content retains staging link"), stage};
#endif
    return {ContentReplaceState::kReplaced, Error::success(), {}};
}

ContentReplaceResult publishDerivedCache(const ContentStack &stack, const ContentCacheDescriptor &descriptor,
                                         const std::vector<ContentCacheInput> &inputs, ContentReadBudget inputBudget,
                                         const ContentWritablePaths &paths, bool temporaryVanilla,
                                         const std::vector<ProtectedContentRoot> &sources,
                                         std::span<const uint8_t> bytes, uint64_t outputLimit,
                                         std::string_view expectedDigest, std::string &outKey) {
    const auto refuse = [](Error error) {
        return ContentReplaceResult{ContentReplaceState::kRefused, std::move(error), {}};
    };
    if (bytes.size() > outputLimit || sources.empty())
        return refuse(Error::fail("Invalid derived cache publication budget or inventory"));
    Sha256 hash;
    if (!bytes.empty())
        hash.update(bytes.data(), bytes.size());
    if (hash.hexDigest() != expectedDigest)
        return refuse(Error::fail("Derived output digest mismatch"));
    std::string key;
    if (Error e = contentCacheKey(descriptor, key))
        return refuse(std::move(e));
    const auto changed = [&]() {
        auto current = descriptor;
        if (stack.resolveCacheDependencies(inputs, inputBudget, current.dependencies))
            return true;
        std::string currentKey;
        return contentCacheKey(current, currentKey) || currentKey != key;
    };
    if (changed())
        return refuse(Error::fail("Derived cache dependencies changed"));
    const auto result = publishNewContentFile(paths, temporaryVanilla, ContentStoragePurpose::kCache, "derived-" + key,
                                              sources, bytes, outputLimit, changed);
    if (result.state == ContentReplaceState::kReplaced)
        outKey = key;
    return result;
}

ContentReplaceResult executeContentTransform(const ContentStack &stack, const ContentTransformRequest &request,
                                             const ContentWritablePaths &paths, bool temporaryVanilla,
                                             const std::vector<ProtectedContentRoot> &sources,
                                             const ContentTransformAdapter &adapter, std::string &outKey) {
    const auto refuse = [](Error error) {
        return ContentReplaceResult{ContentReplaceState::kRefused, std::move(error), {}};
    };
    if (!adapter || sources.empty())
        return refuse(Error::fail("Missing trusted transformation adapter or protected inventory"));
    if (Error e = validateContentTransformRequest(request))
        return refuse(std::move(e));
    std::vector<ContentTransformInput> snapshots;
    if (Error e = stack.snapshotTransformInputs(request.inputs, request.inputBudget, snapshots))
        return refuse(std::move(e));
    if (snapshots.size() != request.descriptor.dependencies.size())
        return refuse(Error::fail("Transformation input count mismatch"));
    for (size_t i = 0; i < snapshots.size(); ++i) {
        const auto &actual = snapshots[i].dependency;
        const auto &expected = request.descriptor.dependencies[i];
        if (actual.role != expected.role || actual.identity != expected.identity)
            return refuse(Error::fail("Transformation input identity mismatch"));
    }
    ContentTransformOutput output(request.outputLimit);
    if (Error e = adapter(snapshots, output))
        return refuse(std::move(e));
    if (Error e = output.verify(request))
        return refuse(std::move(e));
    return publishDerivedCache(stack, request.descriptor, request.inputs, request.inputBudget, paths, temporaryVanilla,
                               sources, output.bytes(), request.outputLimit, request.expectedDigest, outKey);
}

Error readDerivedCache(const ContentStack &stack, const ContentCacheDescriptor &descriptor,
                       const std::vector<ContentCacheInput> &inputs, ContentReadBudget inputBudget,
                       const ContentWritablePaths &paths, bool temporaryVanilla,
                       const std::vector<ProtectedContentRoot> &sources, uint64_t outputLimit,
                       std::string_view expectedDigest, std::vector<uint8_t> &out) {
    if (sources.empty() || expectedDigest.size() != 64 ||
        expectedDigest.find_first_not_of("0123456789abcdef") != std::string_view::npos)
        return Error::fail("Invalid derived cache read evidence");
    std::string key;
    if (Error e = contentCacheKey(descriptor, key))
        return e;
    const auto verifyDependencies = [&]() -> Error {
        auto current = descriptor;
        if (Error e = stack.resolveCacheDependencies(inputs, inputBudget, current.dependencies))
            return e;
        std::string currentKey;
        if (Error e = contentCacheKey(current, currentKey))
            return e;
        if (currentKey != key)
            return Error::fail("Derived cache dependencies changed");
        return Error::success();
    };
    if (Error e = verifyDependencies())
        return e;
    std::vector<uint8_t> bytes;
    if (Error e = readWritableContentFile(paths, temporaryVanilla, ContentStoragePurpose::kCache, "derived-" + key,
                                          sources, outputLimit, bytes))
        return e;
    Sha256 hash;
    if (!bytes.empty())
        hash.update(bytes.data(), bytes.size());
    if (hash.hexDigest() != expectedDigest)
        return Error::fail("Derived cache output digest mismatch");
    if (Error e = verifyDependencies())
        return e;
    out = std::move(bytes);
    return Error::success();
}

namespace {
constexpr std::string_view kCacheReceiptMagic = "RMS-cache-1";
constexpr size_t kCacheReceiptSize = kCacheReceiptMagic.size() + 128 + 8;

bool cacheDigestValid(std::string_view value) {
    return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}
} // namespace

Error encodeContentCacheReceipt(const ContentCacheReceipt &receipt, std::vector<uint8_t> &out) {
    if (!cacheDigestValid(receipt.key) || !cacheDigestValid(receipt.digest))
        return Error::fail("Invalid cache receipt identity");
    std::vector<uint8_t> next;
    next.reserve(kCacheReceiptSize);
    next.insert(next.end(), kCacheReceiptMagic.begin(), kCacheReceiptMagic.end());
    next.insert(next.end(), receipt.key.begin(), receipt.key.end());
    next.insert(next.end(), receipt.digest.begin(), receipt.digest.end());
    for (unsigned i = 0; i < 8; ++i)
        next.push_back(static_cast<uint8_t>(receipt.size >> (8 * i)));
    out = std::move(next);
    return Error::success();
}

Error decodeContentCacheReceipt(std::span<const uint8_t> bytes, ContentCacheReceipt &out) {
    if (bytes.size() != kCacheReceiptSize ||
        !std::equal(kCacheReceiptMagic.begin(), kCacheReceiptMagic.end(), bytes.begin()))
        return Error::fail("Invalid cache receipt format");
    const auto *data = reinterpret_cast<const char *>(bytes.data()) + kCacheReceiptMagic.size();
    ContentCacheReceipt next{std::string(data, 64), std::string(data + 64, 64), 0};
    if (!cacheDigestValid(next.key) || !cacheDigestValid(next.digest))
        return Error::fail("Invalid cache receipt identity");
    for (unsigned i = 0; i < 8; ++i)
        next.size |= static_cast<uint64_t>(bytes[kCacheReceiptMagic.size() + 128 + i]) << (8 * i);
    out = std::move(next);
    return Error::success();
}

ContentReplaceResult publishCacheReceipt(const ContentStack &stack, const ContentCacheDescriptor &descriptor,
                                         const std::vector<ContentCacheInput> &inputs, ContentReadBudget inputBudget,
                                         const ContentWritablePaths &paths, bool temporaryVanilla,
                                         const std::vector<ProtectedContentRoot> &sources, uint64_t outputLimit,
                                         const ContentCacheReceipt &trusted) {
    const auto refuse = [](Error error) {
        return ContentReplaceResult{ContentReplaceState::kRefused, std::move(error), {}};
    };
    std::vector<uint8_t> receipt;
    if (Error e = encodeContentCacheReceipt(trusted, receipt))
        return refuse(std::move(e));
    std::string key;
    if (Error e = contentCacheKey(descriptor, key))
        return refuse(std::move(e));
    if (key != trusted.key || trusted.size > outputLimit)
        return refuse(Error::fail("Cache receipt scope or size mismatch"));
    const auto invalid = [&]() {
        std::vector<uint8_t> bytes;
        return static_cast<bool>(readDerivedCache(stack, descriptor, inputs, inputBudget, paths, temporaryVanilla,
                                                  sources, trusted.size, trusted.digest, bytes)) ||
               bytes.size() != trusted.size;
    };
    if (invalid())
        return refuse(Error::fail("Cannot verify cache artifact for receipt"));
    return publishNewContentFile(paths, temporaryVanilla, ContentStoragePurpose::kCache, "receipt-" + key, sources,
                                 receipt, kCacheReceiptSize, invalid);
}

Error readReceiptedCache(const ContentStack &stack, const ContentCacheDescriptor &descriptor,
                         const std::vector<ContentCacheInput> &inputs, ContentReadBudget inputBudget,
                         const ContentWritablePaths &paths, bool temporaryVanilla,
                         const std::vector<ProtectedContentRoot> &sources, uint64_t outputLimit,
                         const ContentCacheReceipt &trusted, std::vector<uint8_t> &out) {
    std::vector<uint8_t> expected;
    if (Error e = encodeContentCacheReceipt(trusted, expected))
        return e;
    std::string key;
    if (Error e = contentCacheKey(descriptor, key))
        return e;
    if (sources.empty() || key != trusted.key || trusted.size > outputLimit)
        return Error::fail("Cache receipt scope or size mismatch");
    std::vector<uint8_t> stored;
    if (Error e = readWritableContentFile(paths, temporaryVanilla, ContentStoragePurpose::kCache, "receipt-" + key,
                                          sources, kCacheReceiptSize, stored))
        return e;
    if (stored != expected)
        return Error::fail("Cache receipt differs from trusted evidence");
    std::vector<uint8_t> bytes;
    if (Error e = readDerivedCache(stack, descriptor, inputs, inputBudget, paths, temporaryVanilla, sources,
                                   trusted.size, trusted.digest, bytes))
        return e;
    if (bytes.size() != trusted.size)
        return Error::fail("Cache receipt output size mismatch");
    out = std::move(bytes);
    return Error::success();
}

Error replaceContentRecord(const std::filesystem::path &file, std::string_view bytes) {
    const auto at = contentLongPath(file);
    std::error_code ec;
    std::filesystem::create_directories(at.parent_path(), ec);
    std::string id;
    if (Error e = newContentIdentity(id))
        return e;
    const auto stage = at.parent_path() / (".rms-stage-" + id);
    {
        std::ofstream stream(stage, std::ios::binary);
        stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        stream.close();
        if (!stream) {
            std::filesystem::remove(stage, ec);
            return Error::fail("Can't write " + file.generic_string());
        }
    }
    std::filesystem::rename(stage, at, ec);
    if (ec) {
        std::filesystem::remove(stage, ec);
        return Error::fail("Can't keep " + file.generic_string());
    }
    return Error::success();
}

} // namespace reluva
