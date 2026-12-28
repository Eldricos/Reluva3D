// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/config.h"

#include "common/content_read.h"
#include "common/content_identity.h"
#include "common/content_path_checks.h"
#include "common/content_private_security.h"
#include "common/crypto.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <optional>
#include <string_view>
#include <chrono>
#include <iterator>
#include <system_error>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <aclapi.h>
#include <sddl.h>
#include <cstring>
#else
#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/syscall.h>
#include <sys/xattr.h>
#elif defined(__APPLE__)
#include <sys/acl.h>
#include <sys/xattr.h>
#endif
#endif

namespace reluva {

static std::string trim(const std::string &s) {
    const char *ws = " \t\r\n";
    size_t b = s.find_first_not_of(ws);
    if (b == std::string::npos)
        return {};
    size_t e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

static bool readConfigBytes(const std::filesystem::path &path, bool &exists, std::string &bytes) {
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return false;
    exists = std::filesystem::exists(status);
    bytes.clear();
    if (!exists)
        return true;
    if (!std::filesystem::is_regular_file(status))
        return false;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    bytes.assign(std::istreambuf_iterator<char>(in), {});
    return !in.bad();
}

bool Config::fileUnchanged() const {
    bool exists = false;
    std::string bytes;
    return !_path.empty() && readConfigBytes(_path, exists, bytes) && exists == _fileExists && bytes == _fileBytes;
}

Error Config::adoptFile() {
    bool exists = false;
    std::string bytes;
    if (_path.empty() || !readConfigBytes(_path, exists, bytes))
        return Error::fail("Cannot read configuration: " + _path.string());
    _fileExists = exists;
    _fileBytes = std::move(bytes);
    return Error::success();
}

Error Config::load(const std::filesystem::path &path) {
    bool exists = false;
    std::string bytes;
    if (!readConfigBytes(path, exists, bytes))
        return Error::fail("Cannot read configuration: " + path.string());
    if (!exists) {
        // A plain file now: whatever a managed load left is gone.
        _loadedSections.clear();
        _strictLoaded = false;
        _loadedFile = false;
        _recoveryObserved = false;
        _recoveryPrimaryExists = false;
        _recoveryPrimaryBytes.clear();
        _loadedBytes.clear();
        _generation.clear();
        _directoryIdentity.clear();
        _iniLimit = kMainIniLimit;
        _encoding = IniValueEncoding::kPlain;
        _path = path;
        _fileExists = false;
        _fileBytes.clear();
        _sections.clear();
        _bindingSyncOutcomes.clear();
        bindingConflictReviews.clear();
        _bindingAuthorities.clear();
        return Error::success();
    }
    std::istringstream in(bytes);
    decltype(_sections) sections;

    std::string line;
    std::string section;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            sections[section];
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos || section.empty())
            continue;
        sections[section][trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    if (in.bad())
        return Error::fail("Error reading " + path.string());
    if (_path != path) {
        _bindingSyncOutcomes.clear();
        bindingConflictReviews.clear();
        _bindingAuthorities.clear();
    } else {
        for (auto it = _bindingAuthorities.begin(); it != _bindingAuthorities.end();) {
            const auto oldTarget = _sections.find(it->first);
            const auto newTarget = sections.find(it->first);
            if (oldTarget == _sections.end() || newTarget == sections.end() || oldTarget->second != newTarget->second)
                it = _bindingAuthorities.erase(it);
            else
                ++it;
        }
        for (auto it = bindingConflictReviews.begin(); it != bindingConflictReviews.end();) {
            const auto oldTarget = _sections.find(it->first);
            const auto newTarget = sections.find(it->first);
            if (oldTarget == _sections.end() || newTarget == sections.end() || oldTarget->second != newTarget->second)
                it = bindingConflictReviews.erase(it);
            else
                ++it;
        }
        for (auto it = _bindingSyncOutcomes.begin(); it != _bindingSyncOutcomes.end();) {
            const auto oldTarget = _sections.find(it->first);
            const auto newTarget = sections.find(it->first);
            if (oldTarget == _sections.end() || newTarget == sections.end() || oldTarget->second != newTarget->second)
                it = _bindingSyncOutcomes.erase(it);
            else
                ++it;
        }
    }
    // A plain file now: whatever a managed load left is gone.
    _loadedSections.clear();
    _strictLoaded = false;
    _loadedFile = false;
    _recoveryObserved = false;
    _recoveryPrimaryExists = false;
    _recoveryPrimaryBytes.clear();
    _loadedBytes.clear();
    _generation.clear();
    _directoryIdentity.clear();
    _iniLimit = kMainIniLimit;
    _encoding = IniValueEncoding::kPlain;
    _path = path;
    _sections = std::move(sections);
    _fileExists = true;
    _fileBytes = std::move(bytes);
    return Error::success();
}

namespace {

// The whole file on the disk, not just in the system's cache, before it
// replaces reluva.ini: otherwise a power cut just after the rename can
// leave an empty file on some file systems.
bool writeToDisk(const std::filesystem::path &file, const std::string &bytes) {
#ifdef _WIN32
    std::FILE *out = _wfopen(file.c_str(), L"wb");
#else
    std::FILE *out = std::fopen(file.c_str(), "wb");
#endif
    if (!out)
        return false;
    bool ok = std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size() && std::fflush(out) == 0;
#ifdef _WIN32
    ok = ok && _commit(_fileno(out)) == 0;
#else
    ok = ok && fsync(fileno(out)) == 0;
#endif
    return std::fclose(out) == 0 && ok;
}

// The rename itself on the disk; Windows has no such call for a folder.
void syncFolder(const std::filesystem::path &folder) {
#ifndef _WIN32
    const int fd = open(folder.empty() ? "." : folder.c_str(), O_RDONLY);
    if (fd >= 0) {
        fsync(fd);
        close(fd);
    }
#else
    (void)folder;
#endif
}

} // namespace

Error Config::save() const {
    // Commit only a fully written file. A failed write must leave the old library intact.
    if (_strictLoaded || _recoveryObserved)
        return Error::fail("Managed snapshot requires a managed save");
    if (!_frozen.empty())
        return Error::fail(_frozen);
    if (_path.empty())
        return Error::fail("No configuration path");
    for (const auto &[name, values] : _sections) {
        if (name.empty() || name.find_first_of("[]\r\n") != std::string::npos)
            return Error::fail("Invalid configuration section");
        for (const auto &[key, value] : values)
            if (key.empty() || key.find_first_of("=\r\n") != std::string::npos ||
                value.find_first_of("\r\n") != std::string::npos)
                return Error::fail("Invalid configuration setting");
    }
    if (!fileUnchanged())
        return Error::fail("Configuration changed externally: " + _path.string());
    const auto staging =
        _path.string() + ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::error_code ec;
    if (!std::filesystem::create_directory(staging, ec))
        return Error::fail("Cannot reserve configuration staging directory: " + staging);
    const auto temp = std::filesystem::path(staging) / "config.ini";
    std::ostringstream serialized;
    for (const auto &[name, values] : _sections) {
        serialized << '[' << name << "]\n";
        for (const auto &[k, v] : values)
            serialized << k << '=' << v << '\n';
        serialized << '\n';
    }
    const auto bytes = serialized.str();
    if (!writeToDisk(temp, bytes)) {
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        return Error::fail("Error writing " + _path.string());
    }
    if (!fileUnchanged()) {
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        return Error::fail("Configuration changed during save: " + _path.string());
    }
    std::filesystem::rename(temp, _path, ec);
    if (ec) {
        const auto message = ec.message();
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        return Error::fail("Cannot replace " + _path.string() + ": " + message);
    }
    std::filesystem::remove(staging, ec);
    syncFolder(_path.parent_path());
    _fileExists = true;
    _fileBytes = bytes;
    return Error::success();
}

Error Config::loadChecked(const std::filesystem::path &path) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(path, ec);
    if (path.empty() || ec)
        return Error::fail("Invalid configuration path");
    const auto status = std::filesystem::symlink_status(absolute, ec);
    Config next;
    next._path = absolute;
    if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status))) {
        *this = std::move(next);
        return Error::success();
    }
    if (ec || !std::filesystem::is_regular_file(status))
        return Error::fail("Invalid configuration file: " + absolute.string());
    std::ifstream in(absolute);
    if (!in)
        return Error::fail("Cannot read configuration: " + absolute.string());
    std::string line;
    std::string section;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            next._sections[section];
            continue;
        }
        const auto eq = line.find('=');
        if (eq != std::string::npos && !section.empty())
            next._sections[section][trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    if (in.bad() || !in.eof())
        return Error::fail("Incomplete configuration read: " + absolute.string());
    *this = std::move(next);
    return Error::success();
}

namespace {

// Managed INI files are UTF-8, not the legacy game's code page.
bool validIniText(std::string_view text) {
    for (size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i++]);
        if (first < 0x80) {
            if ((first < 32 && first != '\t' && first != '\r' && first != '\n') || first == 127)
                return false;
            continue;
        }
        unsigned count = 0;
        uint32_t cp = 0;
        uint32_t minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) {
            count = 1;
            cp = first & 0x1f;
            minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            count = 2;
            cp = first & 0x0f;
            minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            count = 3;
            cp = first & 0x07;
            minimum = 0x10000;
        } else {
            return false;
        }
        if (count > text.size() - i)
            return false;
        while (count--) {
            const auto next = static_cast<unsigned char>(text[i++]);
            if ((next & 0xc0) != 0x80)
                return false;
            cp = (cp << 6) | (next & 0x3f);
        }
        if (cp < minimum || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
            return false;
    }
    return true;
}

// An explicit first-line marker distinguishes encoded files from
// provisional plain INIs. Only values requiring escaping are encoded;
// literal values beginning with the escape prefix are escaped as well.
constexpr std::string_view kEncodingHeader = "; reluva-managed-values=1";
constexpr std::string_view kValuePrefix = "@hex:";
constexpr std::string_view kGenerationPrefix = "; reluva-generation=";

bool validGeneration(std::string_view value) {
    if (value.size() != 32)
        return false;
    for (const char ch : value)
        if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f')))
            return false;
    return true;
}

Error freshGeneration(std::string_view previous, std::string_view backup, std::string &out) {
    return allocateContentIdentity(out, [&](std::string_view candidate, bool &exists) {
        exists = candidate == previous || candidate == backup;
        return Error::success();
    });
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

bool decodeValue(std::string &value) {
    if (!value.starts_with(kValuePrefix))
        return true;
    const auto hex = std::string_view(value).substr(kValuePrefix.size());
    if (hex.size() % 2 != 0)
        return false;
    std::string decoded;
    decoded.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        const int high = hexDigit(hex[i]);
        const int low = hexDigit(hex[i + 1]);
        if (high < 0 || low < 0)
            return false;
        decoded += static_cast<char>(high * 16 + low);
    }
    if (!validIniText(decoded) || decoded.find('\0') != std::string::npos)
        return false;
    value = std::move(decoded);
    return true;
}

bool needsValueEncoding(const std::string &value) {
    return value != trim(value) || value.starts_with(kValuePrefix) || value.find_first_of("\r\n") != std::string::npos;
}

// Observe raw bytes, not parsed settings: a corrupt primary must be
// recoverable, but a subsequent repair must not be silently replaced.
Error observePrimary(const std::filesystem::path &path, uint64_t limit, bool &exists, std::vector<uint8_t> &bytes) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(path, ec);
    if (path.empty() || ec)
        return Error::fail("Invalid recovery path");
    const auto status = std::filesystem::symlink_status(absolute, ec);
    if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status))) {
        exists = false;
        bytes.clear();
        return Error::success();
    }
    if (ec || !plainContentFile(absolute, status))
        return Error::fail("Inaccessible or unsafe recovery file; no automatic replacement");
    const auto size = std::filesystem::file_size(absolute, ec);
    if (ec)
        return Error::fail("Cannot inspect recovery file size");
    if (size > limit)
        return Error::fail("Recovery file exceeds byte limit; explicit quarantine required");
    const auto parent = std::filesystem::canonical(absolute.parent_path(), ec);
    if (ec)
        return Error::fail("Cannot resolve recovery directory");
    if (Error e = readContentFile(parent / absolute.filename(), limit, bytes))
        return e;
    exists = true;
    return Error::success();
}

std::filesystem::path backupPath(const std::filesystem::path &primary) {
    auto path = primary;
    path += ".previous";
    return path;
}

// A stable lock file is never removed: unlinking a held lock would
// allow another process to acquire a different physical file.
Error transactionDirectoryIdentity(const std::filesystem::path &parent, std::string &out) {
    std::ostringstream identity;
#if defined(_WIN32)
    const HANDLE directory = CreateFileW(contentWindowsPath(parent).c_str(), FILE_READ_ATTRIBUTES,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                         FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (directory == INVALID_HANDLE_VALUE)
        return Error::fail("Cannot open transaction directory identity");
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileInformationByHandle(directory, &info) &&
                    (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                    !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
    CloseHandle(directory);
    if (!ok)
        return Error::fail("Unsafe transaction directory identity");
    identity << info.dwVolumeSerialNumber << ':' << info.nFileIndexHigh << ':' << info.nFileIndexLow;
#else
    const int fd = ::open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return Error::fail("Cannot open transaction directory identity");
    struct stat info {};
    const bool ok = ::fstat(fd, &info) == 0 && S_ISDIR(info.st_mode);
    ::close(fd);
    if (!ok)
        return Error::fail("Unsafe transaction directory identity");
    identity << info.st_dev << ':' << info.st_ino;
#endif
    out = identity.str();
    return Error::success();
}

Error managementDirectoryIdentity(const std::filesystem::path &file, std::string &out) {
    std::error_code ec;
    const auto parent = std::filesystem::canonical(file.parent_path(), ec);
    if (ec)
        return Error::fail("Cannot resolve management directory");
    return transactionDirectoryIdentity(parent, out);
}

#if defined(_WIN32)
// The managed-file contract uses a protected DACL for newly created
// evidence, not the possibly permissive inherited directory DACL.
// Existing destinations keep their own DACL on replacement.
HANDLE createPrivateConfigFile(const std::filesystem::path &path, DWORD access, DWORD share, DWORD disposition) {
    PrivateContentSecurity security;
    if (!security.initialize()) {
        SetLastError(ERROR_ACCESS_DENIED);
        return INVALID_HANDLE_VALUE;
    }
    const HANDLE file =
        CreateFileW(path.c_str(), access | READ_CONTROL | FILE_READ_ATTRIBUTES, share, security.attributes(),
                    disposition, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    const DWORD result = GetLastError();
    if (file == INVALID_HANDLE_VALUE)
        return file;
    // OPEN_ALWAYS may open an existing lock. Do not rewrite its security.
    if ((disposition != OPEN_ALWAYS || result != ERROR_ALREADY_EXISTS) && !security.matches(file)) {
        CloseHandle(file);
        SetLastError(ERROR_ACCESS_DENIED);
        return INVALID_HANDLE_VALUE;
    }
    SetLastError(result);
    return file;
}

bool privateConfigFileMatches(const std::filesystem::path &path) {
    PrivateContentSecurity security;
    if (!security.initialize())
        return false;
    const HANDLE file = CreateFileW(path.c_str(), READ_CONTROL | FILE_READ_ATTRIBUTES,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileType(file) == FILE_TYPE_DISK && GetFileInformationByHandle(file, &info) &&
                    !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                    info.nNumberOfLinks == 1 && security.matches(file);
    CloseHandle(file);
    return ok;
}

// Snapshot the existing discretionary access rules rather than assuming
// a successful ReplaceFileW call proves that they were preserved.
// inheritedOnly: the file has only rules inherited from its folder.
Error observeConfigAccessSecurity(const std::filesystem::path &path, std::string &out, bool *inheritedOnly = nullptr) {
    const auto native = contentWindowsPath(path);
    const HANDLE file = CreateFileW(native.c_str(), READ_CONTROL | FILE_READ_ATTRIBUTES,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return Error::fail("Cannot inspect configuration access security");
    BY_HANDLE_FILE_INFORMATION info{};
    DWORD flags = 0;
    const bool safe = GetFileType(file) == FILE_TYPE_DISK && GetFileInformationByHandle(file, &info) &&
                      !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                      info.nNumberOfLinks == 1 &&
                      GetVolumeInformationByHandleW(file, nullptr, 0, nullptr, nullptr, &flags, nullptr, 0) &&
                      (flags & FILE_PERSISTENT_ACLS);
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    PACL acl = nullptr;
    PSID owner = nullptr;
    PSID group = nullptr;
    const bool read =
        safe && GetSecurityInfo(file, SE_FILE_OBJECT,
                                DACL_SECURITY_INFORMATION | OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION,
                                &owner, &group, &acl, nullptr, &descriptor) == ERROR_SUCCESS;
    CloseHandle(file);
    if (!read)
        return Error::fail("Cannot read configuration access security");
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    bool ok = GetSecurityDescriptorControl(descriptor, &control, &revision) && (control & SE_DACL_PRESENT) && acl &&
              IsValidAcl(acl) && owner && IsValidSid(owner) && group && IsValidSid(group);
    std::string next;
    if (ok) {
        // Ignore allocator slack and defaulted/auto-inherited bookkeeping;
        // compare the actual ordered ACEs and inheritance protection.
        // Binary SIDs carry their own lengths; retain both identity fields.
        next.append(static_cast<const char *>(owner), GetLengthSid(owner));
        next.append(static_cast<const char *>(group), GetLengthSid(group));
        next += (control & SE_DACL_PROTECTED) ? 'P' : 'I';
        bool inherited = !(control & SE_DACL_PROTECTED);
        for (DWORD i = 0; ok && i < acl->AceCount; ++i) {
            void *ace = nullptr;
            ok = GetAce(acl, i, &ace) != 0;
            if (ok) {
                const auto *header = static_cast<const ACE_HEADER *>(ace);
                next.append(static_cast<const char *>(ace), header->AceSize);
                inherited = inherited && (header->AceFlags & INHERITED_ACE);
            }
        }
        if (inheritedOnly)
            *inheritedOnly = inherited;
    }
    LocalFree(descriptor);
    if (!ok)
        return Error::fail("Unsupported or unreadable configuration access security");
    out = std::move(next);
    return Error::success();
}

// ReplaceFileW keeps the private staging file's explicit rules and adds the
// folder's inherited ones, so a file that only inherited (one written by
// Config::save, say) would gain rules. Drop the explicit ones again; the
// caller compares the result with the original.
Error restoreInheritedConfigAccess(const std::filesystem::path &path) {
    ACL empty{};
    if (!InitializeAcl(&empty, sizeof(empty), ACL_REVISION))
        return Error::fail("Cannot prepare inherited configuration access");
    auto native = contentWindowsPath(path);
    if (SetNamedSecurityInfoW(native.data(), SE_FILE_OBJECT,
                              DACL_SECURITY_INFORMATION | UNPROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr,
                              &empty, nullptr) != ERROR_SUCCESS)
        return Error::fail("Cannot restore inherited configuration access; recovery required");
    return Error::success();
}

Error checkPrivateRecoveryDirectory(const std::filesystem::path &path) {
    PrivateContentSecurity security;
    if (!security.initialize())
        return Error::fail("Cannot prepare recovery directory security");
    const auto native = contentWindowsPath(path);
    const HANDLE directory =
        CreateFileW(native.c_str(), READ_CONTROL | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (directory == INVALID_HANDLE_VALUE)
        return Error::fail("Cannot verify recovery directory security");
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileInformationByHandle(directory, &info) &&
                    (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                    !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && security.matches(directory);
    CloseHandle(directory);
    if (!ok)
        return Error::fail("Recovery directory security could not be verified");
    return Error::success();
}

Error createPrivateRecoveryDirectory(const std::filesystem::path &path, bool &collision) {
    collision = false;
    PrivateContentSecurity security;
    if (!security.initialize())
        return Error::fail("Cannot prepare recovery directory security");
    const auto native = contentWindowsPath(path);
    if (!CreateDirectoryW(native.c_str(), security.attributes())) {
        const DWORD error = GetLastError();
        collision = error == ERROR_ALREADY_EXISTS;
        return Error::fail("Cannot reserve quarantine directory (Win32 " + std::to_string(error) + ")");
    }
    return checkPrivateRecoveryDirectory(path);
}
#endif

class ConfigWriterLock {
public:
    ConfigWriterLock() = default;
    ConfigWriterLock(const ConfigWriterLock &) = delete;
    ConfigWriterLock &operator=(const ConfigWriterLock &) = delete;
    ~ConfigWriterLock() {
#if defined(_WIN32)
        if (_file != INVALID_HANDLE_VALUE)
            CloseHandle(_file);
        if (_directory != INVALID_HANDLE_VALUE)
            CloseHandle(_directory);
#else
        if (_fd >= 0)
            ::close(_fd);
        if (_directory >= 0)
            ::close(_directory);
#endif
    }

    Error acquire(const std::filesystem::path &primary) {
        std::error_code parentError;
        const auto parent = std::filesystem::canonical(primary.parent_path(), parentError);
        if (parentError)
            return Error::fail("Cannot resolve writer lock directory");
        std::ostringstream identity;
#if defined(_WIN32)
        // No delete sharing: prevent ordinary rename/removal while held.
        _directory = CreateFileW(parent.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                 OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        BY_HANDLE_FILE_INFORMATION directoryInfo{};
        if (_directory == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(_directory, &directoryInfo) ||
            !(directoryInfo.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
            (directoryInfo.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            return Error::fail("Cannot retain safe writer lock directory");
        identity << directoryInfo.dwVolumeSerialNumber << ':' << directoryInfo.nFileIndexHigh << ':'
                 << directoryInfo.nFileIndexLow;
#else
        _directory = ::open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        struct stat directoryInfo {};
        if (_directory < 0 || ::fstat(_directory, &directoryInfo) != 0 || !S_ISDIR(directoryInfo.st_mode))
            return Error::fail("Cannot retain safe writer lock directory");
        identity << directoryInfo.st_dev << ':' << directoryInfo.st_ino;
#endif
        _identity = identity.str();
        auto path = primary;
        path += ".lock";
        // Reject directories and other legacy/unsafe lock entries before
        // attempting to open; the opened handle is also checked below.
        std::error_code ec;
        const auto status = std::filesystem::symlink_status(path, ec);
        if (ec && ec != std::errc::no_such_file_or_directory)
            return Error::fail("Cannot inspect configuration writer lock");
        if (!ec && std::filesystem::exists(status) && !plainContentFile(path, status))
            return Error::fail("Unsafe configuration writer lock");
#if defined(_WIN32)
        _file = createPrivateConfigFile(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                        OPEN_ALWAYS);
        if (_file == INVALID_HANDLE_VALUE)
            return Error::fail("Cannot open configuration writer lock");
        BY_HANDLE_FILE_INFORMATION info{};
        if (GetFileType(_file) != FILE_TYPE_DISK || !GetFileInformationByHandle(_file, &info) ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            info.nNumberOfLinks != 1)
            return Error::fail("Unsafe configuration writer lock handle");
        OVERLAPPED range{};
        if (!LockFileEx(_file, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &range))
            return Error::fail("Configuration writer lock unavailable");
#else
        _fd =
            ::openat(_directory, path.filename().c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
        if (_fd < 0)
            return Error::fail("Cannot open configuration writer lock");
        struct stat info {};
        if (::fstat(_fd, &info) != 0 || !S_ISREG(info.st_mode) || info.st_nlink != 1)
            return Error::fail("Unsafe configuration writer lock handle");
        if (::flock(_fd, LOCK_EX | LOCK_NB) != 0)
            return Error::fail("Configuration writer lock unavailable");
#endif
        return check(primary);
    }

    Error check(const std::filesystem::path &primary) const {
        std::string current;
        if (Error e = managementDirectoryIdentity(primary, current))
            return e;
        if (current != _identity)
            return Error::fail("Writer lock directory changed");
        auto path = primary;
        path += ".lock";
#if defined(_WIN32)
        const HANDLE named = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                         nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (named == INVALID_HANDLE_VALUE)
            return Error::fail("Cannot recheck writer lock entry");
        BY_HANDLE_FILE_INFORMATION held{};
        BY_HANDLE_FILE_INFORMATION observed{};
        const bool matches = GetFileInformationByHandle(_file, &held) && GetFileInformationByHandle(named, &observed) &&
                             observed.nNumberOfLinks == 1 &&
                             !(observed.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                             held.dwVolumeSerialNumber == observed.dwVolumeSerialNumber &&
                             held.nFileIndexHigh == observed.nFileIndexHigh &&
                             held.nFileIndexLow == observed.nFileIndexLow;
        CloseHandle(named);
#else
        struct stat held {};
        struct stat observed {};
        const bool matches = ::fstat(_fd, &held) == 0 &&
                             ::fstatat(_directory, path.filename().c_str(), &observed, AT_SYMLINK_NOFOLLOW) == 0 &&
                             S_ISREG(observed.st_mode) && held.st_nlink == 1 && observed.st_nlink == 1 &&
                             held.st_dev == observed.st_dev && held.st_ino == observed.st_ino;
#endif
        if (!matches)
            return Error::fail("Writer lock entry changed");
        return Error::success();
    }

private:
    std::string _identity;
#if defined(_WIN32)
    HANDLE _file = INVALID_HANDLE_VALUE;
    HANDLE _directory = INVALID_HANDLE_VALUE;
#else
    int _fd = -1;
    int _directory = -1;
#endif
};

// POSIX directory metadata must be synchronized after name changes.
Error syncConfigurationDirectory(const std::filesystem::path &path) {
#if defined(_WIN32)
    // MoveFileExW uses WRITE_THROUGH; no portable Windows directory
    // fsync equivalent is claimed.
    (void)path;
#else
    const int fd = ::open(path.parent_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0)
        return Error::fail("Cannot open configuration directory for synchronization");
    const bool ok = ::fsync(fd) == 0;
    const bool closed = ::close(fd) == 0;
    if (!ok || !closed)
        return Error::fail("Configuration directory synchronization uncertain");
#endif
    return Error::success();
}

Error verifyStagedBytes(const std::filesystem::path &path, std::string_view expected) {
    std::error_code ec;
    const auto parent = std::filesystem::canonical(path.parent_path(), ec);
    if (ec)
        return Error::fail("Cannot resolve staged configuration directory");
    std::vector<uint8_t> bytes;
    if (Error e = readContentFile(parent / path.filename(), expected.empty() ? 1 : expected.size(), bytes))
        return e;
    if (bytes.size() != expected.size() ||
        (!bytes.empty() && std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()) != expected))
        return Error::fail("Staged configuration readback differs");
    return Error::success();
}

#if defined(__linux__) || defined(__APPLE__)
// Replacing an inode cannot preserve arbitrary extended attributes or ACLs.
// Refuse unknown or unsupported metadata rather than silently dropping it.
bool noExtendedMetadata(int fd) {
#if defined(__APPLE__)
    struct stat info {};
    if (::fstat(fd, &info) != 0 || info.st_flags != 0 || ::flistxattr(fd, nullptr, 0, 0) != 0)
        return false;
    acl_t acl = ::acl_get_fd_np(fd, ACL_TYPE_EXTENDED);
    if (!acl)
        return errno == ENOENT; // Darwin reports an absent extended ACL this way.
    acl_entry_t entry = nullptr;
    const bool empty = ::acl_valid(acl) == 0 && ::acl_get_entry(acl, ACL_FIRST_ENTRY, &entry) == -1 && errno == EINVAL;
    ::acl_free(acl);
    return empty;
#else
    return ::flistxattr(fd, nullptr, 0) == 0;
#endif
}

bool noExtendedMetadata(const std::filesystem::path &path) {
#if defined(__APPLE__)
    // Use a non-following descriptor for ACL, flags and attribute queries.
    const int fd = ::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return false;
    const bool ok = noExtendedMetadata(fd);
    ::close(fd);
    return ok;
#else
    return ::llistxattr(path.c_str(), nullptr, 0) == 0;
#endif
}
#endif

// Revalidate the reserved directory at each relocation boundary.
Error checkRecoveryDirectorySecurity(const std::filesystem::path &path) {
#if defined(_WIN32)
    return checkPrivateRecoveryDirectory(path);
#else
    const int fd = ::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0)
        return Error::fail("Cannot inspect recovery directory security");
    struct stat info {};
    bool safe = ::fstat(fd, &info) == 0 && info.st_uid == ::geteuid() && (info.st_mode & 07777) == 0700;
#if defined(__linux__) || defined(__APPLE__)
    safe = safe && noExtendedMetadata(fd);
#endif
    ::close(fd);
    return safe ? Error::success() : Error::fail("Recovery directory security changed");
#endif
}

// Preserve the observed bytes without replacing any existing file.
// The path is assigned immediately after exclusive creation so that
// a partial copy is visible to the caller on subsequent failure.
Error preserveRecoveryBytes(const std::filesystem::path &primary, std::string_view bytes, std::filesystem::path &out,
                            const ConfigSaveFault &fault) {
    const auto inject = [&fault](ConfigSavePoint point) { return fault && fault(point); };
    if (inject(ConfigSavePoint::kPreserveCreate))
        return Error::fail("Injected preservation creation failure");
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        std::string id;
        if (Error e = freshGeneration({}, {}, id))
            return e;
        auto path = primary;
        path += ".recovery-" + id;
#if defined(_WIN32)
        const HANDLE file = createPrivateConfigFile(path, GENERIC_WRITE, 0, CREATE_NEW);
        if (file == INVALID_HANDLE_VALUE) {
            const DWORD error = GetLastError();
            if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS)
                continue;
            return Error::fail("Cannot create recovery preservation file");
        }
        out = path;
        size_t offset = 0;
        bool ok = true;
        while (ok && offset < bytes.size()) {
            const auto remaining = bytes.size() - offset;
            const DWORD chunk = static_cast<DWORD>(remaining > 65536 ? 65536 : remaining);
            DWORD written = 0;
            ok = WriteFile(file, bytes.data() + offset, chunk, &written, nullptr) && written == chunk;
            offset += written;
            if (ok && offset < bytes.size() && inject(ConfigSavePoint::kPreservePartialWrite))
                ok = false;
        }
        if (ok)
            ok = !inject(ConfigSavePoint::kPreserveSync) && FlushFileBuffers(file) != 0;
        if (!CloseHandle(file))
            ok = false;
#else
        const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (fd < 0) {
            if (errno == EEXIST)
                continue;
            return Error::fail("Cannot create recovery preservation file");
        }
        out = path;
        size_t offset = 0;
        bool ok = true;
#if defined(__linux__) || defined(__APPLE__)
        ok = noExtendedMetadata(fd);
#endif
        while (ok && offset < bytes.size()) {
            const auto remaining = bytes.size() - offset;
            const auto count = ::write(fd, bytes.data() + offset, remaining > 65536 ? 65536 : remaining);
            if (count < 0 && errno == EINTR)
                continue;
            if (count <= 0) {
                ok = false;
                break;
            }
            offset += static_cast<size_t>(count);
            if (offset < bytes.size() && inject(ConfigSavePoint::kPreservePartialWrite))
                ok = false;
        }
        if (ok)
            ok = !inject(ConfigSavePoint::kPreserveSync) && ::fsync(fd) == 0;
        if (::close(fd) != 0)
            ok = false;
#endif
        if (!ok)
            return Error::fail("Recovery preservation incomplete; primary not replaced");
        if (inject(ConfigSavePoint::kPreserveReadback))
            return Error::fail("Injected preservation readback failure");
        if (Error e = verifyStagedBytes(path, bytes))
            return e;
        if (inject(ConfigSavePoint::kPreserveDirectorySync))
            return Error::fail("Injected preservation directory synchronization failure");
        if (Error e = syncConfigurationDirectory(path))
            return e;
#if defined(_WIN32)
        if (!privateConfigFileMatches(path))
            return Error::fail("Recovery preservation security changed");
#elif defined(__linux__) || defined(__APPLE__)
        if (!noExtendedMetadata(path))
            return Error::fail("Recovery preservation metadata changed");
#endif
        return verifyStagedBytes(path, bytes);
    }
    return Error::fail("Recovery preservation name allocation exhausted");
}

// New managed files must never replace an unexpected destination.
// Do not emulate exclusive rename with link/unlink: a process exit
// between those calls would leave a managed file with two hard links.
#if !defined(_WIN32)
int renameNewManagedFile(const char *source, const char *destination) {
#if defined(__linux__) && defined(SYS_renameat2)
    constexpr unsigned kRenameNoReplace = 1;
    return static_cast<int>(::syscall(SYS_renameat2, AT_FDCWD, source, AT_FDCWD, destination, kRenameNoReplace));
#elif defined(__APPLE__) && defined(RENAME_EXCL)
    return ::renamex_np(source, destination, RENAME_EXCL);
#else
    (void)source;
    (void)destination;
    errno = ENOTSUP;
    return -1;
#endif
}
#endif

constexpr std::string_view kTransactionMagic = "RLV-CONFIG-TXN-3\n";
constexpr uint64_t kTransactionBindingLimit = 64 * 1024;
constexpr uint64_t kTransactionOverhead = kTransactionBindingLimit + 64;
constexpr uint64_t transactionByteLimit(uint64_t limit) {
    return 3 * limit + kTransactionOverhead;
}

enum class AtomicPublication { kNotReplaced, kUnknown, kReplaced };

// Forward declaration: use the same checked file/change identity as recovery.
Error quarantineIdentity(const std::filesystem::path &path, uint64_t &size, std::string &identity);

// Physical identity deliberately excludes mutable timestamps and size.
// The creation handle supplies the expected identity, not a later path lookup.
#if defined(_WIN32)
bool stagingObjectIdentity(HANDLE file, std::string &out) {
    BY_HANDLE_FILE_INFORMATION info{};
    if (GetFileType(file) != FILE_TYPE_DISK || !GetFileInformationByHandle(file, &info) || info.nNumberOfLinks != 1 ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return false;
    out = std::to_string(info.dwVolumeSerialNumber) + ":" + std::to_string(info.nFileIndexHigh) + ":" +
          std::to_string(info.nFileIndexLow);
    return true;
}
#else
bool stagingObjectIdentity(int fd, std::string &out) {
    struct stat info {};
    if (::fstat(fd, &info) != 0 || !S_ISREG(info.st_mode) || info.st_nlink != 1)
        return false;
    out = std::to_string(info.st_dev) + ":" + std::to_string(info.st_ino);
    return true;
}
#endif

bool stagingPathIdentity(const std::filesystem::path &path, std::string &out) {
#if defined(_WIN32)
    const HANDLE file = CreateFileW(contentWindowsPath(path).c_str(), FILE_READ_ATTRIBUTES,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    const bool ok = stagingObjectIdentity(file, out);
    CloseHandle(file);
#else
    const int fd = ::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return false;
    const bool ok = stagingObjectIdentity(fd, out);
    ::close(fd);
#endif
    return ok;
}

// A receipt is evidence of a completed preparation, not authorization
// to replay or delete a file. Length framing avoids path/field ambiguity.
constexpr std::string_view kStageReceiptMagic = "reluva-stage-2\n";
constexpr uint64_t kStageReceiptLimit = 64 * 1024;

std::string encodeStageReceipt(const std::filesystem::path &destination, const std::string &directory,
                               const std::string &object, const std::string &observation, uint64_t size) {
    // Hex encoding makes arbitrary filename bytes unambiguous.
    const auto name = destination.filename().u8string();
    constexpr char kHex[] = "0123456789abcdef";
    std::string encoded;
    for (const auto byte : name) {
        const auto value = static_cast<unsigned char>(byte);
        encoded += kHex[value >> 4];
        encoded += kHex[value & 15];
    }
    return std::string(kStageReceiptMagic) + encoded + "\n" + directory + "\n" + object + "\n" + observation + "\n" +
           std::to_string(size) + "\n";
}

std::filesystem::path stageReceiptPath(const std::filesystem::path &stage) {
    auto result = stage;
    result += ".receipt";
    return result;
}

bool privateStageReceiptMatches(const std::filesystem::path &path) {
#if defined(_WIN32)
    return privateConfigFileMatches(path);
#else
    struct stat info {};
    if (::lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_nlink != 1 ||
        info.st_uid != ::geteuid() || (info.st_mode & 07777) != 0600)
        return false;
#if defined(__linux__) || defined(__APPLE__)
    return noExtendedMetadata(path);
#else
    return true;
#endif
#endif
}

Error writeStageReceipt(const std::filesystem::path &path, std::string_view bytes, std::string &identity) {
    if (bytes.size() > kStageReceiptLimit)
        return Error::fail("Stage receipt exceeds limit");
#if defined(_WIN32)
    const HANDLE file = createPrivateConfigFile(path, GENERIC_WRITE, 0, CREATE_NEW);
    if (file == INVALID_HANDLE_VALUE)
        return Error::fail("Cannot create exclusive stage receipt");
    DWORD written = 0;
    const bool ok = stagingObjectIdentity(file, identity) &&
                    WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
                    written == bytes.size() && FlushFileBuffers(file);
    const bool closed = CloseHandle(file) != 0;
#else
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0)
        return Error::fail("Cannot create exclusive stage receipt");
    bool identified = stagingObjectIdentity(fd, identity);
#if defined(__linux__) || defined(__APPLE__)
    identified = identified && noExtendedMetadata(fd);
#endif
    size_t offset = 0;
    while (identified && offset < bytes.size()) {
        const auto count = ::write(fd, bytes.data() + offset, bytes.size() - offset);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            break;
        offset += static_cast<size_t>(count);
    }
    const bool ok = identified && offset == bytes.size() && ::fsync(fd) == 0;
    const bool closed = ::close(fd) == 0;
#endif
    // An incomplete receipt is intentionally retained for inspection.
    if (!ok || !closed)
        return Error::fail("Stage receipt write or synchronization incomplete");
    std::string observed;
    if (!stagingPathIdentity(path, observed) || observed != identity)
        return Error::fail("Stage receipt identity changed");
    if (Error e = verifyStagedBytes(path, bytes))
        return e;
    if (!stagingPathIdentity(path, observed) || observed != identity)
        return Error::fail("Stage receipt identity changed during readback");
    if (Error e = syncConfigurationDirectory(path))
        return e;
    if (!privateStageReceiptMatches(path) || !stagingPathIdentity(path, observed) || observed != identity)
        return Error::fail("Stage receipt security or identity changed");
    return verifyStagedBytes(path, bytes);
}

struct PreparedAtomicFile {
    std::filesystem::path destination;
    std::filesystem::path temporary;
    std::string directoryIdentity;
    std::string stagingIdentity;
    std::string objectIdentity;
    std::string receiptIdentity;
    std::string receiptBytes;
    std::vector<uint8_t> originalBytes;
    std::string_view bytes;
    uint64_t limit = 0;
    bool strict = false;
    bool replacing = false;
    bool owned = false;
#if defined(_WIN32)
    std::string originalAccessSecurity;
    bool originalInheritedOnly = false;
#else
    struct stat original {};
#endif

    PreparedAtomicFile() = default;
    PreparedAtomicFile(const PreparedAtomicFile &) = delete;
    PreparedAtomicFile &operator=(const PreparedAtomicFile &) = delete;

    bool ownsPath() const {
        std::string identity;
        std::string directory;
        return !objectIdentity.empty() && !managementDirectoryIdentity(temporary, directory) &&
               directory == directoryIdentity && stagingPathIdentity(temporary, identity) && identity == objectIdentity;
    }

    bool stagingMatches() const {
        uint64_t size = 0;
        std::string identity;
        return ownsPath() && !quarantineIdentity(temporary, size, identity) && identity == stagingIdentity &&
               size == bytes.size();
    }

    bool cleanupMetadataMatches(const std::filesystem::path &path) const {
#if defined(_WIN32)
        return privateConfigFileMatches(path);
#elif defined(__linux__) || defined(__APPLE__)
        return !strict || noExtendedMetadata(path);
#else
        (void)path;
        return true;
#endif
    }

    void removeReceipt() const noexcept {
        try {
            if (receiptIdentity.empty())
                return;
            const auto receipt = stageReceiptPath(temporary);
            std::string object;
            std::string directory;
            if (!managementDirectoryIdentity(receipt, directory) && directory == directoryIdentity &&
                stagingPathIdentity(receipt, object) && object == receiptIdentity &&
                !verifyStagedBytes(receipt, receiptBytes) && privateStageReceiptMatches(receipt)) {
                std::error_code ec;
                std::filesystem::remove(receipt, ec);
            }
        } catch (...) {
            // Leave unresolved evidence in place.
        }
    }

    ~PreparedAtomicFile() {
        // A partially written stage has no final observation yet. Once
        // sealed, retain any changed stage rather than deleting it.
        try {
            if (owned && (stagingIdentity.empty() ? ownsPath() : stagingMatches()) &&
                cleanupMetadataMatches(temporary)) {
                std::error_code ec;
                if (std::filesystem::remove(temporary, ec) && !ec)
                    removeReceipt();
            }
        } catch (...) {
            // Cleanup is best-effort and must not terminate unwinding.
        }
    }
};

Error prepareAtomicBytes(const std::filesystem::path &path, std::string_view text, bool strict,
                         const ConfigSaveFault &fault, uint64_t limit, PreparedAtomicFile &prepared) {
    const auto inject = [&fault](ConfigSavePoint point) { return fault && fault(point); };
    std::error_code ec;
    if (path.empty())
        return Error::fail("Configuration has no destination");
    const auto destination = std::filesystem::absolute(path, ec);
    if (ec || destination.filename().empty())
        return Error::fail("Invalid configuration destination");
    const auto status = std::filesystem::symlink_status(destination, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return Error::fail("Cannot inspect configuration destination");
    if (!ec && std::filesystem::exists(status) && !std::filesystem::is_regular_file(status))
        return Error::fail("Configuration destination is not a regular file");

    if (strict && !ec && std::filesystem::exists(status) && !plainContentFile(destination, status))
        return Error::fail("Unsafe managed configuration destination");
    const bool replacing = !ec && std::filesystem::exists(status);
    if (strict && (limit == 0 || limit > transactionByteLimit(kRegistryIniLimit) || text.size() > limit))
        return Error::fail("Atomic publication exceeds configured byte limit");
    bool originalExists = false;
    std::string directoryIdentity;
    if (strict)
        if (Error e = managementDirectoryIdentity(destination, directoryIdentity))
            return e;
    std::vector<uint8_t> originalBytes;
    if (strict)
        if (Error e = observePrimary(destination, limit, originalExists, originalBytes))
            return e;
    if (strict && originalExists != replacing)
        return Error::fail("Configuration destination changed during preparation");
    if (!strict) {
        // Legacy publication still uses private temporary creation.
        if (Error e = managementDirectoryIdentity(destination, directoryIdentity))
            return e;
    }
    if (inject(ConfigSavePoint::kCreateTemporary))
        return Error::fail("Injected temporary creation failure");
#if defined(_WIN32)
    if (strict && replacing)
        if (Error e = observeConfigAccessSecurity(destination, prepared.originalAccessSecurity,
                                                  &prepared.originalInheritedOnly))
            return e;
    std::filesystem::path temporary;
    HANDLE file = INVALID_HANDLE_VALUE;
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        std::string name = ".reluva-config-";
        try {
            constexpr char kHex[] = "0123456789abcdef";
            for (const auto byte : crypto::randomKey()) {
                name += kHex[byte >> 4];
                name += kHex[byte & 15];
            }
        } catch (...) {
            return Error::fail("Cannot allocate temporary configuration name");
        }
        temporary = destination.parent_path() / name;
        file = createPrivateConfigFile(temporary, GENERIC_WRITE, 0, CREATE_NEW);
        if (file != INVALID_HANDLE_VALUE)
            break;
        const DWORD error = GetLastError();
        if (error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS)
            return Error::fail("Cannot create temporary configuration");
    }
    if (file == INVALID_HANDLE_VALUE)
        return Error::fail("Cannot allocate unique temporary configuration");
    prepared.temporary = temporary;
    prepared.directoryIdentity = directoryIdentity;
    prepared.owned = stagingObjectIdentity(file, prepared.objectIdentity);
    bool ok = prepared.owned && !inject(ConfigSavePoint::kWriteTemporary);
    size_t offset = 0;
    while (ok && offset < text.size()) {
        const auto remaining = text.size() - offset;
        const DWORD chunk = static_cast<DWORD>(remaining > 65536 ? 65536 : remaining);
        DWORD written = 0;
        ok = WriteFile(file, text.data() + offset, chunk, &written, nullptr) && written == chunk;
        offset += written;
        if (ok && offset < text.size() && inject(ConfigSavePoint::kPartialTemporaryWrite))
            ok = false;
    }
    if (file != INVALID_HANDLE_VALUE) {
        if (ok)
            ok = !inject(ConfigSavePoint::kSyncTemporary) && FlushFileBuffers(file) != 0;
        if (!CloseHandle(file))
            ok = false;
    }
    if (ok && strict)
        ok = !inject(ConfigSavePoint::kReadbackTemporary) && !verifyStagedBytes(temporary, text);
    if (!ok)
        return Error::fail("Cannot prepare configuration staging file");
#else
    mode_t permissions = 0600;
    uid_t owner = ::geteuid();
    gid_t group = ::getegid();
    struct stat original {};
    if (strict && replacing) {
        if (::lstat(destination.c_str(), &original) != 0 || !S_ISREG(original.st_mode) || original.st_nlink != 1)
            return Error::fail("Cannot inspect managed configuration permissions");
        if (original.st_mode & (S_ISUID | S_ISGID | S_ISVTX))
            return Error::fail("Unsupported special permissions on managed configuration");
#if defined(__linux__) || defined(__APPLE__)
        if (!noExtendedMetadata(destination))
            return Error::fail("Unsupported or unreadable extended metadata on managed configuration");
#endif
        permissions = original.st_mode & 0777;
        owner = original.st_uid;
        group = original.st_gid;
    }
    auto pattern = (destination.parent_path() / ".reluva-config-XXXXXX").string();
    const int fd = ::mkstemp(pattern.data());
    if (fd < 0)
        return Error::fail("Cannot create temporary configuration");
    prepared.temporary = std::filesystem::path(pattern);
    prepared.directoryIdentity = directoryIdentity;
    prepared.owned = stagingObjectIdentity(fd, prepared.objectIdentity);
    bool ok = prepared.owned && !inject(ConfigSavePoint::kWriteTemporary);
#if defined(__linux__) || defined(__APPLE__)
    if (strict)
        ok = ok && noExtendedMetadata(fd);
#endif
    // Keep mkstemp's private mode throughout the data write.
    size_t offset = 0;
    while (ok && offset < text.size()) {
        const auto remaining = text.size() - offset;
        const auto count = ::write(fd, text.data() + offset, remaining > 65536 ? 65536 : remaining);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0) {
            ok = false;
            break;
        }
        offset += static_cast<size_t>(count);
        if (offset < text.size() && inject(ConfigSavePoint::kPartialTemporaryWrite))
            ok = false;
    }
    if (ok && strict) {
        struct stat staged {};
        ok = !inject(ConfigSavePoint::kApplyPermissions) && ::fstat(fd, &staged) == 0;
        if (ok && replacing && (staged.st_uid != owner || staged.st_gid != group))
            ok = ::fchown(fd, owner, group) == 0;
        if (ok)
            ok = ::fchmod(fd, permissions) == 0;
        if (ok)
            ok = ::fstat(fd, &staged) == 0 && (staged.st_mode & 07777) == permissions &&
                 (!replacing || (staged.st_uid == owner && staged.st_gid == group));
    }
    if (ok)
        ok = !inject(ConfigSavePoint::kSyncTemporary) && ::fsync(fd) == 0;
#if defined(__linux__) || defined(__APPLE__)
    if (strict)
        ok = ok && noExtendedMetadata(fd);
#endif
    if (::close(fd) != 0)
        ok = false;
    if (ok && strict)
        ok = !inject(ConfigSavePoint::kReadbackTemporary) && !verifyStagedBytes(std::filesystem::path(pattern), text);
    if (!ok)
        return Error::fail("Cannot prepare configuration staging file");
    const std::filesystem::path temporary(pattern);
    prepared.original = original;
#endif
    prepared.destination = destination;
    prepared.temporary = temporary;
    prepared.directoryIdentity = directoryIdentity;
    prepared.originalBytes = std::move(originalBytes);
    prepared.bytes = text;
    prepared.limit = limit;
    prepared.strict = strict;
    prepared.replacing = replacing;
    if (!prepared.ownsPath())
        return Error::fail("Prepared configuration no longer names the created file");
    uint64_t size = 0;
    if (Error e = quarantineIdentity(temporary, size, prepared.stagingIdentity))
        return e;
    if (size != text.size() || !prepared.stagingMatches())
        return Error::fail("Prepared configuration identity changed");
    if (strict) {
        prepared.receiptBytes =
            encodeStageReceipt(destination, directoryIdentity, prepared.objectIdentity, prepared.stagingIdentity, size);
        const auto receipt = stageReceiptPath(temporary);
        if (Error e = writeStageReceipt(receipt, prepared.receiptBytes, prepared.receiptIdentity))
            return e;
    }
    return Error::success();
}

Error publishAtomicBytes(PreparedAtomicFile &prepared, const ConfigSaveFault &fault,
                         AtomicPublication *publication = nullptr, const ConfigWriterLock *lock = nullptr,
                         const std::filesystem::path &primary = {}, const std::function<Error()> &beforeReplace = {}) {
    const auto mark = [publication](AtomicPublication state) {
        if (publication)
            *publication = state;
    };
    mark(AtomicPublication::kNotReplaced);
    const auto inject = [&fault](ConfigSavePoint point) { return fault && fault(point); };
    const auto &destination = prepared.destination;
    const auto &temporary = prepared.temporary;
    const bool strict = prepared.strict;
    const bool replacing = prepared.replacing;
    if (!prepared.owned || inject(ConfigSavePoint::kReplaceDestination))
        return Error::fail("Configuration publication not attempted");
#if defined(_WIN32)
    if (strict && replacing && inject(ConfigSavePoint::kApplyPermissions))
        return Error::fail("Injected permission application failure");
#endif
    if (beforeReplace)
        if (Error e = beforeReplace())
            return e;
    if (!prepared.stagingMatches())
        return Error::fail("Prepared configuration file changed");
    if (strict) {
        if (Error e = verifyStagedBytes(temporary, prepared.bytes))
            return e;
        bool exists = false;
        std::vector<uint8_t> bytes;
        if (Error e = observePrimary(destination, prepared.limit, exists, bytes))
            return e;
        if (exists != replacing || bytes != prepared.originalBytes)
            return Error::fail("Configuration destination changed during preparation");
#if defined(_WIN32)
        if (!privateConfigFileMatches(temporary))
            return Error::fail("Configuration staging DACL changed");
        if (replacing) {
            std::string current;
            if (Error e = observeConfigAccessSecurity(destination, current))
                return e;
            if (current != prepared.originalAccessSecurity)
                return Error::fail("Configuration destination access security changed");
        }
#else
        if (replacing) {
            struct stat latest {};
            const auto &original = prepared.original;
            if (::lstat(destination.c_str(), &latest) != 0 || latest.st_dev != original.st_dev ||
                latest.st_ino != original.st_ino || latest.st_nlink != 1 || latest.st_mode != original.st_mode ||
                latest.st_uid != original.st_uid || latest.st_gid != original.st_gid)
                return Error::fail("Configuration destination metadata changed");
        }
#if defined(__linux__) || defined(__APPLE__)
        if ((replacing && !noExtendedMetadata(destination)) || !noExtendedMetadata(temporary))
            return Error::fail("Unsupported or unreadable extended metadata before publication");
#endif
#endif
    }
    if (!prepared.stagingMatches())
        return Error::fail("Prepared configuration identity changed before publication");
    if (lock)
        if (Error e = lock->check(primary))
            return e;
    mark(AtomicPublication::kUnknown);
    // Once a replacement is attempted, do not clean up an ambiguous name.
    prepared.owned = false;
#if defined(_WIN32)
    const bool ok = strict && replacing
                        ? ReplaceFileW(destination.c_str(), temporary.c_str(), nullptr, 0, nullptr, nullptr) != 0
                        : MoveFileExW(temporary.c_str(), destination.c_str(),
                                      MOVEFILE_WRITE_THROUGH | (strict ? 0 : MOVEFILE_REPLACE_EXISTING)) != 0;
    if (!ok) {
        const DWORD error = GetLastError();
        if (strict && !replacing && (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS)) {
            mark(AtomicPublication::kNotReplaced);
            prepared.owned = true;
        }
    }
#else
    const bool ok = (strict && !replacing ? renameNewManagedFile(temporary.c_str(), destination.c_str())
                                          : ::rename(temporary.c_str(), destination.c_str())) == 0;
    if (!ok && strict && !replacing && (errno == EEXIST || errno == ENOSYS || errno == ENOTSUP || errno == EINVAL)) {
        mark(AtomicPublication::kNotReplaced);
        prepared.owned = true;
    }
#endif
    if (!ok) {
        if (!strict)
            prepared.owned = true;
        const auto name = temporary.filename().u8string();
        return Error::fail("Cannot publish configuration; inspect staging name: " +
                           std::string(name.begin(), name.end()));
    }
    mark(AtomicPublication::kReplaced);
#if defined(_WIN32)
    if (strict && replacing) {
        std::string current;
        if (Error e = observeConfigAccessSecurity(destination, current))
            return e;
        if (current != prepared.originalAccessSecurity && prepared.originalInheritedOnly) {
            if (Error e = restoreInheritedConfigAccess(destination))
                return e;
            if (Error e = observeConfigAccessSecurity(destination, current))
                return e;
        }
        if (current != prepared.originalAccessSecurity)
            return Error::fail("Published configuration access security differs; recovery required");
        const HANDLE published = CreateFileW(destination.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                             OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (published == INVALID_HANDLE_VALUE)
            return Error::fail("Cannot reopen replaced configuration for synchronization");
        const bool flushed = FlushFileBuffers(published) != 0;
        const bool closed = CloseHandle(published) != 0;
        if (!flushed || !closed)
            return Error::fail("Replaced configuration synchronization uncertain");
    } else if (strict && !privateConfigFileMatches(destination)) {
        return Error::fail("New configuration DACL differs; recovery required");
    }
#endif
    if (strict) {
        if (inject(ConfigSavePoint::kSyncDirectory))
            return Error::fail("Injected directory synchronization failure after replacement");
        if (Error e = syncConfigurationDirectory(destination))
            return e;
        if (lock)
            if (Error e = lock->check(primary))
                return e;
        std::string directory;
        std::string object;
        if (Error e = managementDirectoryIdentity(destination, directory))
            return e;
        if (directory != prepared.directoryIdentity || !stagingPathIdentity(destination, object) ||
            object != prepared.objectIdentity)
            return Error::fail("Published configuration identity changed; recovery required");
        if (Error e = verifyStagedBytes(destination, prepared.bytes))
            return e;
#if defined(_WIN32)
        if (replacing) {
            std::string current;
            if (Error e = observeConfigAccessSecurity(destination, current))
                return e;
            if (current != prepared.originalAccessSecurity)
                return Error::fail("Published configuration access security changed during synchronization");
        } else if (!privateConfigFileMatches(destination)) {
            return Error::fail("New configuration access security changed during synchronization");
        }
#else
        struct stat current {};
        if (::lstat(destination.c_str(), &current) != 0 || !S_ISREG(current.st_mode) || current.st_nlink != 1 ||
            (current.st_mode & 07777) != (replacing ? (prepared.original.st_mode & 0777) : 0600) ||
            current.st_uid != (replacing ? prepared.original.st_uid : ::geteuid()) ||
            (replacing && current.st_gid != prepared.original.st_gid))
            return Error::fail("Published configuration permissions changed during synchronization");
#if defined(__linux__) || defined(__APPLE__)
        if (!noExtendedMetadata(destination))
            return Error::fail("Published configuration extended metadata changed during synchronization");
#endif
#endif
        if (!stagingPathIdentity(destination, object) || object != prepared.objectIdentity)
            return Error::fail("Published configuration identity changed during verification");
    }
    prepared.removeReceipt();
    return Error::success();
}

Error writeAtomicBytes(const std::filesystem::path &path, std::string_view text, bool strict,
                       const ConfigSaveFault &fault = {}, AtomicPublication *publication = nullptr,
                       uint64_t limit = kMainIniLimit, const ConfigWriterLock *lock = nullptr,
                       const std::filesystem::path &primary = {}, const std::function<Error()> &beforeReplace = {}) {
    if (publication)
        *publication = AtomicPublication::kNotReplaced;
    PreparedAtomicFile prepared;
    if (Error e = prepareAtomicBytes(path, text, strict, fault, limit, prepared))
        return e;
    return publishAtomicBytes(prepared, fault, publication, lock, primary, beforeReplace);
}

// The intent is a bounded binary record, not a source of paths.
// All destinations are derived from the caller's primary filename.
using Generation = std::optional<std::string>;

std::filesystem::path transactionPath(const std::filesystem::path &primary) {
    auto path = primary;
    path += ".transaction";
    return path;
}

Error readGeneration(const std::filesystem::path &path, uint64_t limit, Generation &out) {
    bool exists = false;
    std::vector<uint8_t> bytes;
    if (Error e = observePrimary(path, limit, exists, bytes))
        return e;
    if (exists)
        out = std::string(bytes.begin(), bytes.end());
    else
        out.reset();
    return Error::success();
}

Error requireNoTransaction(const std::filesystem::path &primary) {
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(transactionPath(primary), ec);
    if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status)))
        return Error::success();
    return Error::fail("Configuration transaction pending or unsafe; explicit reconciliation required");
}

struct SaveIntent {
    Generation oldPrimary;
    Generation oldBackup;
    Generation proposed;
};

void appendGeneration(std::string &out, const Generation &generation) {
    const uint64_t size = generation ? generation->size() : UINT64_MAX;
    for (unsigned i = 0; i < 8; ++i)
        out += static_cast<char>((size >> (8 * i)) & 0xff);
    if (generation)
        out += *generation;
}

bool takeGeneration(std::string_view &input, uint64_t limit, Generation &out) {
    if (input.size() < 8)
        return false;
    uint64_t size = 0;
    for (unsigned i = 0; i < 8; ++i)
        size |= static_cast<uint64_t>(static_cast<unsigned char>(input[i])) << (8 * i);
    input.remove_prefix(8);
    if (size == UINT64_MAX) {
        out.reset();
        return true;
    }
    if (size > limit || size > input.size())
        return false;
    out = std::string(input.substr(0, static_cast<size_t>(size)));
    input.remove_prefix(static_cast<size_t>(size));
    return true;
}

// Bind to the canonical parent, exact filename and parsing policy.
// This detects misplaced journals, not malicious modification.
// Physical directory identity survives ordinary directory metadata edits,
// but not replacement by a different directory at the same spelling.
Error transactionBinding(const std::filesystem::path &primary, uint64_t limit, IniValueEncoding encoding,
                         std::string &out) {
    std::error_code ec;
    const auto parent = std::filesystem::canonical(primary.parent_path(), ec);
    if (ec)
        return Error::fail("Cannot resolve transaction directory");
    try {
        const auto name = (parent / primary.filename()).generic_u8string();
        std::string binding(name.begin(), name.end());
        binding += '\0';
        binding += std::to_string(limit);
        binding += encoding == IniValueEncoding::kManaged ? ":managed" : ":plain";
        std::string physical;
        if (Error e = transactionDirectoryIdentity(parent, physical))
            return e;
        binding += '\0';
        binding += physical;
        if (binding.size() > kTransactionBindingLimit)
            return Error::fail("Transaction destination binding exceeds limit");
        out = std::move(binding);
    } catch (const std::filesystem::filesystem_error &) {
        return Error::fail("Cannot encode transaction destination");
    }
    return Error::success();
}

std::string encodeIntent(const SaveIntent &intent, const std::string &binding) {
    std::string bytes(kTransactionMagic);
    appendGeneration(bytes, Generation(binding));
    appendGeneration(bytes, intent.oldPrimary);
    appendGeneration(bytes, intent.oldBackup);
    appendGeneration(bytes, intent.proposed);
    return bytes;
}

bool decodeIntent(std::string_view bytes, uint64_t limit, const std::string &binding, SaveIntent &intent) {
    if (!bytes.starts_with(kTransactionMagic))
        return false;
    bytes.remove_prefix(kTransactionMagic.size());
    Generation recordedBinding;
    return takeGeneration(bytes, kTransactionBindingLimit, recordedBinding) && recordedBinding &&
           *recordedBinding == binding && takeGeneration(bytes, limit, intent.oldPrimary) &&
           takeGeneration(bytes, limit, intent.oldBackup) && takeGeneration(bytes, limit, intent.proposed) &&
           bytes.empty() && intent.proposed && intent.oldPrimary != intent.proposed &&
           (intent.oldPrimary || !intent.oldBackup);
}

// Compare all recorded destinations at publication boundaries. These
// checks detect nonparticipating edits at the observed boundaries;
// they do not turn path-based replacement into an OS compare-and-swap.
Error checkTransactionState(const std::filesystem::path &primary, uint64_t limit, IniValueEncoding encoding,
                            const std::string &binding, const Generation &journal, const Generation &expectedPrimary,
                            const Generation &expectedBackup) {
    std::string actualBinding;
    if (Error e = transactionBinding(primary, limit, encoding, actualBinding))
        return e;
    if (actualBinding != binding)
        return Error::fail("Transaction directory changed");
    Generation observed;
    if (Error e = readGeneration(transactionPath(primary), transactionByteLimit(limit), observed))
        return e;
    if (observed != journal)
        return Error::fail("Transaction intent changed");
    if (Error e = readGeneration(primary, limit, observed))
        return e;
    if (observed != expectedPrimary)
        return Error::fail("Transaction primary changed");
    if (Error e = readGeneration(backupPath(primary), limit, observed))
        return e;
    if (observed != expectedBackup)
        return Error::fail("Transaction backup changed");
    return Error::success();
}

Error finishIntent(const std::filesystem::path &primary, uint64_t limit, IniValueEncoding encoding,
                   const std::string &binding, const Generation &journal, const Generation &expectedPrimary,
                   const Generation &expectedBackup, const ConfigWriterLock &lock) {
    if (Error e = syncConfigurationDirectory(primary))
        return e;
    if (Error e = checkTransactionState(primary, limit, encoding, binding, journal, expectedPrimary, expectedBackup))
        return e;
    if (Error e = lock.check(primary))
        return e;
#if defined(_WIN32)
    if (!privateConfigFileMatches(transactionPath(primary)))
        return Error::fail("Transaction intent security changed");
#elif defined(__linux__) || defined(__APPLE__)
    if (!noExtendedMetadata(transactionPath(primary)))
        return Error::fail("Unsupported or unreadable extended metadata on transaction intent");
#endif
    std::error_code ec;
    if (!std::filesystem::remove(transactionPath(primary), ec) || ec)
        return Error::fail("Configuration transaction finalization failed; reconcile before continuing");
    if (Error e = syncConfigurationDirectory(primary))
        return e;
    return lock.check(primary);
}

// Read physical file identity and change metadata from a checked
// handle without allocating the file's contents. This is evidence for
// an explicit quarantine, not a cryptographic content fingerprint.
Error quarantineIdentity(const std::filesystem::path &path, uint64_t &size, std::string &identity) {
    // The native handle below checks the file type, reparse status and
    // link count without a second pathname lookup through the Windows CRT.
    std::ostringstream key;
#if defined(_WIN32)
    const HANDLE file = CreateFileW(contentWindowsPath(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                    OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return Error::fail("Cannot open quarantine candidate");
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileType(file) == FILE_TYPE_DISK && GetFileInformationByHandle(file, &info) &&
                    !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                    info.nNumberOfLinks == 1;
    CloseHandle(file);
    if (!ok)
        return Error::fail("Unsafe quarantine candidate handle");
    size = (static_cast<uint64_t>(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
    key << info.dwVolumeSerialNumber << ':' << info.nFileIndexHigh << ':' << info.nFileIndexLow << ':'
        << info.ftCreationTime.dwHighDateTime << ':' << info.ftCreationTime.dwLowDateTime << ':'
        << info.ftLastWriteTime.dwHighDateTime << ':' << info.ftLastWriteTime.dwLowDateTime;
#else
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return Error::fail("Cannot open quarantine candidate");
    struct stat info {};
    const bool ok = ::fstat(fd, &info) == 0 && S_ISREG(info.st_mode) && info.st_nlink == 1 && info.st_size >= 0;
    ::close(fd);
    if (!ok)
        return Error::fail("Unsafe quarantine candidate descriptor");
    size = static_cast<uint64_t>(info.st_size);
    key << info.st_dev << ':' << info.st_ino << ':';
#if defined(__APPLE__)
    key << info.st_mtimespec.tv_sec << ':' << info.st_mtimespec.tv_nsec << ':' << info.st_ctimespec.tv_sec << ':'
        << info.st_ctimespec.tv_nsec;
#else
    key << info.st_mtim.tv_sec << ':' << info.st_mtim.tv_nsec << ':' << info.st_ctim.tv_sec << ':'
        << info.st_ctim.tv_nsec;
#endif
#endif
    key << ':' << size;
    identity = key.str();
    return Error::success();
}

// A newly allocated private directory reserves a unique destination
// without replacing any other recovery file. The management parent
// must be trusted, as for normal configuration publication.
Error quarantineDirectory(const std::filesystem::path &primary, std::filesystem::path &out) {
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        std::string id;
        if (Error e = freshGeneration({}, {}, id))
            return e;
        auto path = primary;
        path += ".quarantine-" + id;
#if defined(_WIN32)
        bool collision = false;
        if (Error e = createPrivateRecoveryDirectory(path, collision)) {
            if (!collision)
                return e;
        } else {
            out = std::move(path);
            return Error::success();
        }
#else
        if (::mkdir(path.c_str(), 0700) == 0) {
#if defined(__linux__) || defined(__APPLE__)
            const int fd = ::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
            if (fd < 0)
                return Error::fail("Cannot inspect quarantine directory metadata");
            const bool safe = noExtendedMetadata(fd);
            ::close(fd);
            if (!safe)
                return Error::fail("Unsupported or unreadable quarantine directory metadata");
#endif
            out = std::move(path);
            return Error::success();
        }
        if (errno != EEXIST)
            return Error::fail("Cannot reserve quarantine directory");
#endif
    }
    return Error::fail("Quarantine directory allocation exhausted");
}

} // namespace

struct ConfigOperationLock::State {
    ConfigWriterLock lock;
    std::filesystem::path anchor;
};

ConfigOperationLock::ConfigOperationLock() = default;
ConfigOperationLock::~ConfigOperationLock() = default;

Error ConfigOperationLock::acquire(const std::filesystem::path &anchor) {
    if (_state || anchor.empty() || !anchor.is_absolute() || anchor.filename().empty())
        return Error::fail("Invalid operation lock acquisition");
    for (const auto &part : anchor.relative_path())
        if (part == "." || part == "..")
            return Error::fail("Invalid operation lock path");
    auto next = std::make_unique<State>();
    next->anchor = anchor;
    if (Error e = next->lock.acquire(anchor))
        return e;
    _state = std::move(next);
    return Error::success();
}

Error ConfigOperationLock::check() const {
    if (!_state)
        return Error::fail("Operation lock is not held");
    return _state->lock.check(_state->anchor);
}

Error Config::loadStrict(const std::filesystem::path &path, bool allowMissing, uint64_t limit,
                         IniValueEncoding encoding) {
    if (limit == 0 || limit > kRegistryIniLimit)
        return Error::fail("Invalid managed configuration byte limit");
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(path, ec);
    if (path.empty() || ec || absolute.filename().empty())
        return Error::fail("Invalid managed configuration path");
    if (Error e = requireNoTransaction(absolute))
        return e;
    const auto status = std::filesystem::symlink_status(absolute, ec);
    Config next;
    next._path = absolute;
    next._strictLoaded = true;
    next._iniLimit = limit;
    next._encoding = encoding;
    if (Error e = managementDirectoryIdentity(absolute, next._directoryIdentity))
        return e;
    if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status))) {
        if (!allowMissing)
            return Error::fail("Missing managed configuration: " + absolute.string());
        if (Error e = requireNoTransaction(absolute))
            return e;
        std::string directory;
        if (Error e = managementDirectoryIdentity(absolute, directory))
            return e;
        if (directory != next._directoryIdentity)
            return Error::fail("Management directory changed during load");
        *this = std::move(next);
        return Error::success();
    }
    if (ec || !plainContentFile(absolute, status))
        return Error::fail("Unsafe managed configuration: " + absolute.string());
    // The caller owns the management directory. Canonicalize the parent
    // to support platform aliases such as macOS /var; never follow the file.
    const auto parent = std::filesystem::canonical(absolute.parent_path(), ec);
    if (ec)
        return Error::fail("Cannot resolve managed configuration directory");
    std::vector<uint8_t> bytes;
    if (Error e = readContentFile(parent / absolute.filename(), limit, bytes))
        return e;
    next._loadedBytes.assign(bytes.begin(), bytes.end());
    if (Error e = next.parseStrict(next._loadedBytes))
        return e;
    // Detect a cooperating writer that began publication during this read.
    if (Error e = requireNoTransaction(absolute))
        return e;
    std::string directory;
    if (Error e = managementDirectoryIdentity(absolute, directory))
        return e;
    if (directory != next._directoryIdentity)
        return Error::fail("Management directory changed during load");
    next._loadedFile = true;
    next._loadedSections = next._sections;
    *this = std::move(next);
    return Error::success();
}

Error Config::parseStrict(std::string_view bytes) {
    if (bytes.size() > _iniLimit)
        return Error::fail("Managed configuration exceeds byte limit");
    std::string contents(bytes);
    if (contents.starts_with("\xef\xbb\xbf"))
        contents.erase(0, 3);
    if (!validIniText(contents))
        return Error::fail("Invalid UTF-8 or control character in managed configuration");
    std::istringstream in(contents);
    bool encoded = false;
    std::string line;
    std::string section;
    size_t lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.find('\r') != std::string::npos)
            return Error::fail("Unexpected carriage return in managed configuration");
        line = trim(line);
        if (line.starts_with(kGenerationPrefix)) {
            const auto value = std::string_view(line).substr(kGenerationPrefix.size());
            if (!_generation.empty() || !section.empty() || !validGeneration(value))
                return Error::fail("Invalid or duplicate configuration generation");
            _generation = value;
            continue;
        }
        if (line.starts_with("; reluva-managed-values=")) {
            if (lineNumber != 1 || _encoding != IniValueEncoding::kManaged || line != kEncodingHeader)
                return Error::fail("Unsupported managed INI value encoding");
            encoded = true;
            continue;
        }
        if (line.empty() || line.front() == '#' || line.front() == ';')
            continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            if (section.empty() || section.find_first_of("[]") != std::string::npos ||
                !_sections.try_emplace(section).second)
                return Error::fail("Invalid or duplicate section at line " + std::to_string(lineNumber));
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos || section.empty())
            return Error::fail("Invalid setting at line " + std::to_string(lineNumber));
        const auto key = trim(line.substr(0, eq));
        auto value = trim(line.substr(eq + 1));
        if (encoded && !decodeValue(value))
            return Error::fail("Invalid encoded value at line " + std::to_string(lineNumber));
        if (key.empty() || key.front() == '[' || !_sections.at(section).emplace(key, std::move(value)).second)
            return Error::fail("Invalid or duplicate key at line " + std::to_string(lineNumber));
    }
    if (in.bad() || !in.eof())
        return Error::fail("Incomplete managed configuration read");
    return Error::success();
}

std::vector<std::string> Config::sections() const {
    std::vector<std::string> out;
    for (const auto &[name, values] : _sections)
        out.push_back(name);
    return out;
}

Error Config::saveAtomic() const {
    return saveAtomicImpl(false);
}

Error Config::saveStrictAtomic() const {
    return saveAtomicImpl(true);
}

Error Config::saveRecoverable() {
    return saveRecoverableDetailed().error;
}

ConfigSaveResult Config::saveRecoverableDetailed(const ConfigSaveFault &fault, const ConfigDomainValidator &validator,
                                                 std::string_view revisionSection) {
    const auto failed = [](Error error) { return ConfigSaveResult{ConfigSaveState::kFailed, std::move(error)}; };
    const auto interrupted = [](ConfigSaveState state, std::string message) {
        return ConfigSaveResult{state, Error::fail(std::move(message))};
    };
    const auto inject = [&fault](ConfigSavePoint point) { return fault && fault(point); };
    if (!_strictLoaded || _path.empty() || _recoveryObserved)
        return failed(Error::fail("Recoverable save requires a strict primary snapshot"));
    if (inject(ConfigSavePoint::kSerialize))
        return failed(Error::fail("Injected configuration serialization failure"));
    std::string serialized;
    if (Error e = serializeAtomic(true, serialized))
        return failed(std::move(e));
    ConfigWriterLock lock;
    if (Error e = lock.acquire(_path))
        return failed(std::move(e));
    if (Error e = requireNoTransaction(_path))
        return {ConfigSaveState::kRecoveryRequired, std::move(e)};
    Config current;
    if (Error e = current.loadStrict(_path, true, _iniLimit, _encoding))
        return failed(std::move(e));
    if (current._directoryIdentity != _directoryIdentity || current._loadedFile != _loadedFile ||
        current._loadedBytes != _loadedBytes || current._sections != _loadedSections)
        return failed(Error::fail("Configuration changed since load; reload before saving"));
    if (validator && current._loadedFile)
        if (Error e = validator(current))
            return interrupted(ConfigSaveState::kRecoveryRequired, "Invalid primary domain: " + e.message);
    SaveIntent intent;
    if (Error e = readGeneration(_path, _iniLimit, intent.oldPrimary))
        return failed(std::move(e));
    if (Error e = readGeneration(backupPath(_path), _iniLimit, intent.oldBackup))
        return interrupted(ConfigSaveState::kRecoveryRequired, "Cannot validate previous generation: " + e.message);
    if (intent.oldPrimary.has_value() != current._loadedFile ||
        (intent.oldPrimary && *intent.oldPrimary != current._loadedBytes))
        return failed(Error::fail("Primary changed during save preparation"));
    if (!intent.oldPrimary && intent.oldBackup)
        return interrupted(ConfigSaveState::kRecoveryRequired,
                           "Primary configuration missing; explicit recovery required");
    std::string previousGeneration;
    std::string previousRevision;
    if (intent.oldBackup) {
        Config previous;
        previous._iniLimit = _iniLimit;
        previous._encoding = _encoding;
        if (Error e = previous.parseStrict(*intent.oldBackup))
            return interrupted(ConfigSaveState::kRecoveryRequired,
                               "Invalid previous generation; explicit reconciliation required: " + e.message);
        previous._loadedFile = true;
        if (validator)
            if (Error e = validator(previous))
                return interrupted(ConfigSaveState::kRecoveryRequired, "Invalid backup domain: " + e.message);
        previousGeneration = previous._generation;
        if (!revisionSection.empty())
            previousRevision = previous.get(std::string(revisionSection), "revision");
    }
    std::string generation;
    const std::string section(revisionSection);
    const auto oldRevision = section.empty() ? std::string{} : current.get(section, "revision");
    if (!section.empty() && !hasSection(section))
        return failed(Error::fail("Missing managed revision section"));
    bool allocated = false;
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        if (Error e = freshGeneration(current._generation, previousGeneration, generation))
            return failed(std::move(e));
        if (generation != oldRevision && generation != previousRevision) {
            allocated = true;
            break;
        }
    }
    if (!allocated)
        return failed(Error::fail("Managed revision allocation exhausted"));
    // Keep caller state unchanged until all publication steps succeed.
    Config staged = *this;
    if (!section.empty())
        staged.set(section, "revision", generation);
    if (Error e = staged.serializeAtomic(true, serialized, generation))
        return failed(std::move(e));
    Config proposed;
    proposed._iniLimit = _iniLimit;
    proposed._encoding = _encoding;
    if (Error e = proposed.parseStrict(serialized))
        return failed(std::move(e));
    if (proposed._sections != staged._sections || proposed._generation != generation)
        return failed(Error::fail("Managed serialization changed configuration values"));
    proposed._loadedFile = true;
    if (validator)
        if (Error e = validator(proposed))
            return failed(std::move(e));
    intent.proposed = std::move(serialized);
    if (intent.oldPrimary != intent.proposed) {
        if (inject(ConfigSavePoint::kIntent))
            return failed(Error::fail("Injected transaction intent preparation failure"));
        // Prepare both publication candidates and the durable intent before
        // either destination changes. Primary publication is the commit point.
        if (Error e = lock.check(_path))
            return failed(std::move(e));
        std::string binding;
        if (Error e = transactionBinding(_path, _iniLimit, _encoding, binding))
            return failed(std::move(e));
        const Generation journal = encodeIntent(intent, binding);
        if (Error e =
                checkTransactionState(_path, _iniLimit, _encoding, binding, {}, intent.oldPrimary, intent.oldBackup))
            return {ConfigSaveState::kRecoveryRequired, std::move(e)};
        PreparedAtomicFile preparedIntent;
        PreparedAtomicFile preparedPrimary;
        PreparedAtomicFile preparedBackup;
        if (Error e = prepareAtomicBytes(transactionPath(_path), *journal, true, fault, transactionByteLimit(_iniLimit),
                                         preparedIntent))
            return failed(std::move(e));
        if (Error e = prepareAtomicBytes(_path, *intent.proposed, true, fault, _iniLimit, preparedPrimary))
            return failed(std::move(e));
        if (intent.oldPrimary)
            if (Error e =
                    prepareAtomicBytes(backupPath(_path), *intent.oldPrimary, true, fault, _iniLimit, preparedBackup))
                return failed(std::move(e));
        if (!preparedIntent.stagingMatches() || !preparedPrimary.stagingMatches() ||
            (intent.oldPrimary && !preparedBackup.stagingMatches()))
            return failed(Error::fail("Prepared transaction files changed before intent publication"));
        if (Error e = syncConfigurationDirectory(_path))
            return failed(std::move(e));
        if (Error e =
                checkTransactionState(_path, _iniLimit, _encoding, binding, {}, intent.oldPrimary, intent.oldBackup))
            return {ConfigSaveState::kRecoveryRequired, std::move(e)};
        const auto checkPreparedGenerations = [&]() -> Error {
            if (!preparedPrimary.stagingMatches() || (intent.oldPrimary && !preparedBackup.stagingMatches()))
                return Error::fail("Prepared generations changed before commit");
            if (Error e = verifyStagedBytes(preparedPrimary.temporary, *intent.proposed))
                return e;
            if (intent.oldPrimary)
                return verifyStagedBytes(preparedBackup.temporary, *intent.oldPrimary);
            return Error::success();
        };
        const auto beforeIntent = [&]() -> Error {
            if (Error e = checkPreparedGenerations())
                return e;
            return checkTransactionState(_path, _iniLimit, _encoding, binding, {}, intent.oldPrimary, intent.oldBackup);
        };
        AtomicPublication publication;
        if (Error e = publishAtomicBytes(preparedIntent, fault, &publication, &lock, _path, beforeIntent))
            return interrupted(publication == AtomicPublication::kNotReplaced ? ConfigSaveState::kFailed
                                                                              : ConfigSaveState::kUncertain,
                               "Cannot prepare configuration transaction: " + e.message);
        if (inject(ConfigSavePoint::kPrimary))
            return interrupted(ConfigSaveState::kRecoveryRequired, "Injected primary publication failure");
        if (Error e = checkTransactionState(_path, _iniLimit, _encoding, binding, journal, intent.oldPrimary,
                                            intent.oldBackup))
            return {ConfigSaveState::kRecoveryRequired, std::move(e)};
        if (!preparedPrimary.stagingMatches() || (intent.oldPrimary && !preparedBackup.stagingMatches()))
            return interrupted(ConfigSaveState::kRecoveryRequired, "Prepared generations changed before commit");
        if (intent.oldPrimary)
            if (Error e = verifyStagedBytes(preparedBackup.temporary, *intent.oldPrimary))
                return {ConfigSaveState::kRecoveryRequired, std::move(e)};
        const auto beforePrimary = [&]() -> Error {
            if (Error e = checkPreparedGenerations())
                return e;
            return checkTransactionState(_path, _iniLimit, _encoding, binding, journal, intent.oldPrimary,
                                         intent.oldBackup);
        };
        if (Error e = publishAtomicBytes(preparedPrimary, fault, &publication, &lock, _path, beforePrimary))
            return interrupted(publication == AtomicPublication::kNotReplaced ? ConfigSaveState::kRecoveryRequired
                                                                              : ConfigSaveState::kUncertain,
                               "Primary publication incomplete; reconcile transaction: " + e.message);
        if (intent.oldPrimary) {
            if (inject(ConfigSavePoint::kBackup))
                return interrupted(ConfigSaveState::kRecoveryRequired, "Injected backup publication failure");
            if (Error e = checkTransactionState(_path, _iniLimit, _encoding, binding, journal, intent.proposed,
                                                intent.oldBackup))
                return {ConfigSaveState::kRecoveryRequired, std::move(e)};
            const auto beforeBackup = [&]() -> Error {
                return checkTransactionState(_path, _iniLimit, _encoding, binding, journal, intent.proposed,
                                             intent.oldBackup);
            };
            if (Error e = publishAtomicBytes(preparedBackup, fault, &publication, &lock, _path, beforeBackup))
                return interrupted(publication == AtomicPublication::kNotReplaced ? ConfigSaveState::kRecoveryRequired
                                                                                  : ConfigSaveState::kUncertain,
                                   "Primary published; backup pending reconciliation: " + e.message);
        }
        if (inject(ConfigSavePoint::kFinalize))
            return interrupted(ConfigSaveState::kRecoveryRequired, "Injected transaction finalization failure");
        if (Error e = lock.check(_path))
            return {ConfigSaveState::kUncertain, std::move(e)};
        if (Error e =
                finishIntent(_path, _iniLimit, _encoding, binding, journal, intent.proposed, intent.oldPrimary, lock))
            return {ConfigSaveState::kUncertain, std::move(e)};
    }
    _sections = std::move(staged._sections);
    _loadedFile = true;
    _loadedSections = _sections;
    _loadedBytes = std::move(*intent.proposed);
    _generation = std::move(generation);
    return {ConfigSaveState::kCommitted, Error::success()};
}

Error Config::reconcileSaveTransaction(const std::filesystem::path &primary, uint64_t limit,
                                       IniValueEncoding encoding) {
    return reconcileSaveTransactionDetailed(primary, limit, encoding).error;
}

ConfigReconcileResult Config::reconcileSaveTransactionDetailed(const std::filesystem::path &primary, uint64_t limit,
                                                               IniValueEncoding encoding,
                                                               const ConfigDomainValidator &validator) {
    const auto blocked = [](Error error) {
        return ConfigReconcileResult{ConfigReconcileState::kBlocked, std::move(error)};
    };
    if (primary.empty() || limit == 0 || limit > kRegistryIniLimit)
        return blocked(Error::fail("Invalid transaction reconciliation parameters"));
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(primary, ec);
    if (ec || absolute.filename().empty())
        return blocked(Error::fail("Invalid transaction destination"));
    ConfigWriterLock lock;
    if (Error e = lock.acquire(absolute))
        return blocked(std::move(e));
    Generation journal;
    if (Error e = readGeneration(transactionPath(absolute), transactionByteLimit(limit), journal))
        return blocked(std::move(e));
    if (!journal)
        return {ConfigReconcileState::kNoTransaction, Error::success()};
    SaveIntent intent;
    std::string binding;
    if (Error e = transactionBinding(absolute, limit, encoding, binding))
        return blocked(std::move(e));
    if (!decodeIntent(*journal, limit, binding, intent))
        return blocked(Error::fail("Invalid configuration transaction; preserve for manual inspection"));
    std::string primaryGeneration;
    std::string backupGeneration;
    for (const auto *generation : {&intent.oldPrimary, &intent.oldBackup, &intent.proposed}) {
        if (!*generation)
            continue;
        Config parsed;
        parsed._iniLimit = limit;
        parsed._encoding = encoding;
        if (Error e = parsed.parseStrict(**generation))
            return blocked(Error::fail("Invalid transaction generation; preserve for inspection: " + e.message));
        parsed._loadedFile = true;
        if (generation == &intent.oldPrimary)
            primaryGeneration = parsed._generation;
        else if (generation == &intent.oldBackup)
            backupGeneration = parsed._generation;
        else if (parsed._generation.empty() || parsed._generation == primaryGeneration ||
                 parsed._generation == backupGeneration)
            return blocked(Error::fail("Invalid proposed transaction generation identity; preserve for inspection"));
        if (validator)
            if (Error e = validator(parsed))
                return blocked(Error::fail("Invalid transaction domain; preserve for inspection: " + e.message));
    }
    Generation actualPrimary;
    Generation actualBackup;
    if (Error e = readGeneration(absolute, limit, actualPrimary))
        return blocked(std::move(e));
    if (Error e = readGeneration(backupPath(absolute), limit, actualBackup))
        return blocked(std::move(e));
    const auto finalize = [&](ConfigReconcileState state, const Generation &primaryBytes,
                              const Generation &backupBytes) {
        if (Error e = lock.check(absolute))
            return ConfigReconcileResult{ConfigReconcileState::kUncertain, std::move(e)};
        if (Error e = finishIntent(absolute, limit, encoding, binding, journal, primaryBytes, backupBytes, lock))
            return ConfigReconcileResult{ConfigReconcileState::kUncertain, std::move(e)};
        return ConfigReconcileResult{state, Error::success()};
    };
    if (actualPrimary == intent.oldPrimary && actualBackup == intent.oldBackup)
        return finalize(ConfigReconcileState::kAbandoned, intent.oldPrimary, intent.oldBackup);
    if (actualPrimary != intent.proposed || (actualBackup != intent.oldBackup && actualBackup != intent.oldPrimary))
        return blocked(Error::fail("Unexpected configuration generations; preserve transaction for inspection"));
    if (intent.oldPrimary && actualBackup != intent.oldPrimary) {
        if (Error e = checkTransactionState(absolute, limit, encoding, binding, journal, actualPrimary, actualBackup))
            return blocked(std::move(e));
        AtomicPublication publication;
        if (Error e = writeAtomicBytes(backupPath(absolute), *intent.oldPrimary, true, {}, &publication, limit, &lock,
                                       absolute))
            return {publication == AtomicPublication::kNotReplaced ? ConfigReconcileState::kBlocked
                                                                   : ConfigReconcileState::kUncertain,
                    std::move(e)};
    }
    return finalize(ConfigReconcileState::kCompleted, intent.proposed, intent.oldPrimary);
}

Error Config::inspectStages(const std::filesystem::path &primary, std::vector<ConfigStageObservation> &out) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(primary, ec);
    if (primary.empty() || ec || absolute.filename().empty())
        return Error::fail("Invalid staging inspection destination");
    ConfigWriterLock lock;
    if (Error e = lock.acquire(absolute))
        return e;
    std::string directory;
    if (Error e = managementDirectoryIdentity(absolute, directory))
        return e;
    std::vector<ConfigStageObservation> next;
    std::filesystem::directory_iterator it(absolute.parent_path(), ec);
    std::filesystem::directory_iterator end;
    // Bound directory work as well as the result count.
    size_t scanned = 0;
    for (; !ec && it != end; it.increment(ec)) {
        if (++scanned > 65536 || next.size() >= 4096)
            return Error::fail("Staging inspection exceeds entry limit");
        const auto name = it->path().filename().u8string();
        const std::string narrow(name.begin(), name.end());
        if (!narrow.starts_with(".reluva-config-"))
            continue;
        if (narrow.ends_with(".receipt")) {
            auto stage = it->path();
            stage.replace_extension();
            const auto status = std::filesystem::symlink_status(stage, ec);
            if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status))) {
                ec.clear();
                next.push_back({it->path(), ConfigStageState::kReceiptOnly});
            }
            continue;
        }
        ConfigStageObservation item{it->path(), ConfigStageState::kUnverified};
        std::string object;
        std::string observation;
        uint64_t size = 0;
        const auto receipt = stageReceiptPath(item.path);
        const auto status = std::filesystem::symlink_status(receipt, ec);
        const bool receiptExists = !ec && std::filesystem::exists(status);
        if (ec == std::errc::no_such_file_or_directory)
            ec.clear();
        if (ec)
            break;
        if (receiptExists) {
            item.state = ConfigStageState::kChanged;
            if (stagingPathIdentity(item.path, object) && !quarantineIdentity(item.path, size, observation) &&
                size <= transactionByteLimit(kRegistryIniLimit)) {
                for (const auto &destination : {absolute, backupPath(absolute), transactionPath(absolute)}) {
                    if (!verifyStagedBytes(receipt,
                                           encodeStageReceipt(destination, directory, object, observation, size))) {
                        item.state = ConfigStageState::kMatchingReceipt;
                        break;
                    }
                }
            }
        }
        next.push_back(std::move(item));
    }
    if (ec)
        return Error::fail("Cannot enumerate staging evidence");
    if (Error e = lock.check(absolute))
        return e;
    out = std::move(next);
    return Error::success();
}

Error Config::inspectRecoveryDirectories(const std::filesystem::path &primary,
                                         std::vector<ConfigRecoveryDirectoryObservation> &out) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(primary, ec);
    if (primary.empty() || ec || absolute.filename().empty())
        return Error::fail("Invalid recovery inventory destination");
    ConfigWriterLock lock;
    if (Error e = lock.acquire(absolute))
        return e;
    auto prefix = absolute.filename().u8string();
    prefix += u8".quarantine-";
    std::vector<ConfigRecoveryDirectoryObservation> next;
    size_t scanned = 0;
    size_t entries = 0;
    std::filesystem::directory_iterator it(absolute.parent_path(), ec);
    std::filesystem::directory_iterator end;
    for (; !ec && it != end; it.increment(ec)) {
        if (++scanned > 65536)
            return Error::fail("Recovery inventory exceeds scan limit");
        const auto name = it->path().filename().u8string();
        if (!name.starts_with(prefix) || name.size() != prefix.size() + 32)
            continue;
        bool valid = true;
        for (size_t i = prefix.size(); i < name.size(); ++i)
            if (name[i] > 127 || hexDigit(static_cast<char>(name[i])) < 0)
                valid = false;
        if (!valid)
            continue;
        if (next.size() >= 4096)
            return Error::fail("Recovery inventory exceeds directory limit");
        ConfigRecoveryDirectoryObservation item;
        item.path = it->path();
        std::string identity;
        if (!transactionDirectoryIdentity(item.path, identity)) {
            item.safeDirectory = true;
            std::filesystem::directory_iterator child(item.path, ec);
            for (; !ec && child != end; child.increment(ec)) {
                if (++entries > 4096)
                    return Error::fail("Recovery inventory exceeds entry limit");
                item.entries.push_back(child->path());
            }
            if (ec)
                return Error::fail("Cannot enumerate recovery directory");
            std::string current;
            if (Error e = transactionDirectoryIdentity(item.path, current))
                return e;
            if (current != identity)
                return Error::fail("Recovery directory changed during inventory");
            std::sort(item.entries.begin(), item.entries.end());
        }
        next.push_back(std::move(item));
    }
    if (ec)
        return Error::fail("Cannot enumerate recovery evidence");
    if (Error e = lock.check(absolute))
        return e;
    std::stable_sort(next.begin(), next.end(), [](const auto &a, const auto &b) { return a.path < b.path; });
    out = std::move(next);
    return Error::success();
}

Error Config::inspectStageRecovery(const std::filesystem::path &primary, const std::filesystem::path &stage,
                                   ConfigStageRecovery &out) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(primary, ec);
    if (primary.empty() || ec || absolute.filename().empty())
        return Error::fail("Invalid staging recovery destination");
    const auto candidate = std::filesystem::absolute(stage, ec);
    if (stage.empty() || ec || candidate.parent_path() != absolute.parent_path())
        return Error::fail("Stage must be a sibling of its primary");
    const auto name = candidate.filename().u8string();
    const std::string narrow(name.begin(), name.end());
    if (!narrow.starts_with(".reluva-config-") || narrow.ends_with(".receipt") || candidate == absolute ||
        candidate == backupPath(absolute) || candidate == transactionPath(absolute))
        return Error::fail("Invalid staging recovery candidate");
    if (Error e = requireNoTransaction(absolute))
        return e;
    ConfigStageRecovery next;
    next._primary = absolute;
    next._stage = candidate;
    if (Error e = managementDirectoryIdentity(absolute, next._directory))
        return e;
    std::string object;
    if (!stagingPathIdentity(candidate, object))
        return Error::fail("Cannot identify staging candidate");
    uint64_t size = 0;
    if (Error e = quarantineIdentity(candidate, size, next._stageIdentity))
        return e;
    if (size > transactionByteLimit(kRegistryIniLimit))
        return Error::fail("Staging candidate exceeds recovery limit");
    const auto receipt = stageReceiptPath(candidate);
    uint64_t receiptSize = 0;
    if (Error e = quarantineIdentity(receipt, receiptSize, next._receiptIdentity))
        return e;
    if (receiptSize > kStageReceiptLimit)
        return Error::fail("Stage receipt exceeds recovery limit");
    for (const auto &destination : {absolute, backupPath(absolute), transactionPath(absolute)}) {
        auto expected = encodeStageReceipt(destination, next._directory, object, next._stageIdentity, size);
        if (!verifyStagedBytes(receipt, expected)) {
            next._receiptBytes = std::move(expected);
            break;
        }
    }
    if (next._receiptBytes.empty())
        return Error::fail("Stage receipt does not match this configuration");
    bool exists = false;
    if (Error e = observePrimary(candidate, transactionByteLimit(kRegistryIniLimit), exists, next._bytes))
        return e;
    if (!exists || next._bytes.size() != size)
        return Error::fail("Staging candidate changed during inspection");
    std::string observed;
    std::string directory;
    uint64_t observedSize = 0;
    if (Error e = quarantineIdentity(candidate, observedSize, observed))
        return e;
    if (observed != next._stageIdentity || observedSize != size)
        return Error::fail("Staging candidate changed during inspection");
    if (Error e = quarantineIdentity(receipt, observedSize, observed))
        return e;
    if (observed != next._receiptIdentity || observedSize != receiptSize)
        return Error::fail("Stage receipt changed during inspection");
    if (Error e = managementDirectoryIdentity(absolute, directory))
        return e;
    if (directory != next._directory)
        return Error::fail("Stage directory changed during inspection");
    if (Error e = requireNoTransaction(absolute))
        return e;
    out = std::move(next);
    return Error::success();
}

ConfigRecoveryResult Config::confirmStageRecovery(ConfigStageRecovery &inspection, const ConfigSaveFault &fault) {
    const auto failed = [](Error error) {
        return ConfigRecoveryResult{ConfigSaveState::kFailed, std::move(error), {}};
    };
    if (inspection._primary.empty())
        return failed(Error::fail("Stage recovery requires a current inspection"));
    ConfigWriterLock lock;
    if (Error e = lock.acquire(inspection._primary))
        return failed(std::move(e));
    const auto recheck = [&]() -> Error {
        ConfigStageRecovery current;
        if (Error e = inspectStageRecovery(inspection._primary, inspection._stage, current))
            return e;
        if (current._directory != inspection._directory || current._stageIdentity != inspection._stageIdentity ||
            current._receiptIdentity != inspection._receiptIdentity ||
            current._receiptBytes != inspection._receiptBytes || current._bytes != inspection._bytes)
            return Error::fail("Stage recovery observation changed; inspect again");
        return lock.check(inspection._primary);
    };
    if (Error e = recheck())
        return failed(std::move(e));
    std::filesystem::path directory;
    if (Error e = quarantineDirectory(inspection._primary, directory))
        return failed(std::move(e));
    const auto destination = directory / inspection._stage.filename();
    std::string reservedIdentity;
    if (Error e = transactionDirectoryIdentity(directory, reservedIdentity))
        return failed(std::move(e));
    if (Error e = syncConfigurationDirectory(directory))
        return failed(std::move(e));
    if (fault && fault(ConfigSavePoint::kReplaceDestination))
        return failed(Error::fail("Injected stage preservation failure"));
    if (Error e = recheck())
        return failed(std::move(e));
    std::string currentIdentity;
    if (Error e = transactionDirectoryIdentity(directory, currentIdentity))
        return failed(std::move(e));
    if (Error e = checkRecoveryDirectorySecurity(directory))
        return failed(std::move(e));
    if (currentIdentity != reservedIdentity)
        return failed(Error::fail("Stage recovery directory changed before move"));
    const auto source = inspection._stage;
    std::string sourceObject;
    if (!stagingPathIdentity(source, sourceObject))
        return failed(Error::fail("Cannot identify stage before move"));
    const auto uncertain = [&destination](Error error) {
        return ConfigRecoveryResult{ConfigSaveState::kUncertain, std::move(error), destination,
                                    ConfigPreservationState::kUncertain};
    };
#if defined(_WIN32)
    if (!MoveFileExW(contentWindowsPath(source).c_str(), contentWindowsPath(destination).c_str(),
                     MOVEFILE_WRITE_THROUGH)) {
        const DWORD error = GetLastError();
        return uncertain(
            Error::fail("Stage move uncertain (Win32 " + std::to_string(error) + "); inspect source and destination"));
    }
#else
    if (renameNewManagedFile(source.c_str(), destination.c_str()) != 0)
        return uncertain(Error::fail("Stage move uncertain; inspect source and destination"));
#endif
    // Confirmation is consumed after a successful move. No receipt or
    // committed generation is removed, even if synchronization fails.
    auto expectedBytes = std::move(inspection._bytes);
    const auto primary = inspection._primary;
    inspection = {};
    if (fault && fault(ConfigSavePoint::kSyncDirectory))
        return uncertain(Error::fail("Injected stage directory synchronization failure"));
    if (Error e = syncConfigurationDirectory(destination))
        return uncertain(std::move(e));
    if (Error e = syncConfigurationDirectory(source))
        return uncertain(std::move(e));
    if (Error e = lock.check(primary))
        return uncertain(std::move(e));
    if (Error e = transactionDirectoryIdentity(directory, currentIdentity))
        return uncertain(std::move(e));
    if (Error e = checkRecoveryDirectorySecurity(directory))
        return uncertain(std::move(e));
    std::string preservedObject;
    if (currentIdentity != reservedIdentity || !stagingPathIdentity(destination, preservedObject) ||
        preservedObject != sourceObject)
        return uncertain(Error::fail("Preserved stage identity changed"));
    const std::string expected(expectedBytes.begin(), expectedBytes.end());
    if (Error e = verifyStagedBytes(destination, expected))
        return uncertain(std::move(e));
    return {ConfigSaveState::kCommitted, Error::success(), destination, ConfigPreservationState::kVerified};
}

Error Config::checkNoPendingTransaction(const std::filesystem::path &primary) {
    if (primary.empty() || primary.filename().empty())
        return Error::fail("Invalid transaction destination");
    return requireNoTransaction(primary);
}

Error Config::checkRecoverableSnapshot() const {
    if (!_strictLoaded || _path.empty() || _recoveryObserved)
        return Error::fail("Strict primary snapshot required");
    Config current;
    if (Error e = current.loadStrict(_path, true, _iniLimit, _encoding))
        return e;
    if (current._directoryIdentity != _directoryIdentity || current._loadedFile != _loadedFile ||
        current._loadedBytes != _loadedBytes || current._sections != _loadedSections)
        return Error::fail("Configuration changed since load; reload before saving");
    return Error::success();
}

Error Config::inspectQuarantine(const std::filesystem::path &primary, ConfigRecoveryFile which, ConfigQuarantine &out,
                                uint64_t limit, IniValueEncoding encoding) {
    return inspectDomainQuarantine(primary, which, out, limit, encoding, {});
}

Error Config::inspectDomainQuarantine(const std::filesystem::path &primary, ConfigRecoveryFile which,
                                      ConfigQuarantine &out, uint64_t limit, IniValueEncoding encoding,
                                      ConfigDomainValidator validator) {
    if (primary.empty() || limit == 0 || limit > kRegistryIniLimit)
        return Error::fail("Invalid quarantine parameters");
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(primary, ec);
    if (ec || absolute.filename().empty())
        return Error::fail("Invalid quarantine destination");
    ConfigQuarantine next;
    next._primary = absolute;
    next._file = which == ConfigRecoveryFile::kPrevious ? backupPath(absolute) : absolute;
    next._limit = limit;
    next._encoding = encoding;
    next._validator = std::move(validator);
    if (Error e = managementDirectoryIdentity(absolute, next._directoryIdentity))
        return e;
    if (Error e = requireNoTransaction(absolute))
        return e;
    if (Error e = quarantineIdentity(next._file, next._size, next._identity))
        return e;
    next._oversized = next._size > limit;
    if (!next._oversized) {
        Generation bytes;
        if (Error e = readGeneration(next._file, limit, bytes))
            return e;
        if (!bytes)
            return Error::fail("Quarantine candidate disappeared");
        Config parsed;
        parsed._iniLimit = limit;
        parsed._encoding = encoding;
        if (!parsed.parseStrict(*bytes)) {
            parsed._loadedFile = true;
            if (!next._validator || !next._validator(parsed))
                return Error::fail("Valid configuration cannot be quarantined by exceptional recovery");
        }
        // Bind bounded malformed candidates to exact bytes too.
        next._identity += '\0';
        next._identity += *bytes;
    }
    if (Error e = requireNoTransaction(absolute))
        return e;
    out = std::move(next);
    return Error::success();
}

Error Config::confirmQuarantine(ConfigQuarantine &inspection, std::filesystem::path &preservedPath) {
    auto result = confirmQuarantineDetailed(inspection);
    preservedPath = std::move(result.preservedPath);
    return result.error;
}

ConfigRecoveryResult Config::confirmQuarantineDetailed(ConfigQuarantine &inspection, const ConfigSaveFault &fault) {
    const auto failed = [](Error error) {
        return ConfigRecoveryResult{ConfigSaveState::kFailed, std::move(error), {}};
    };
    if (inspection._primary.empty())
        return failed(Error::fail("Quarantine requires a current inspection"));
    ConfigWriterLock lock;
    if (Error e = lock.acquire(inspection._primary))
        return failed(std::move(e));
    ConfigQuarantine current;
    const auto which =
        inspection._file == inspection._primary ? ConfigRecoveryFile::kPrimary : ConfigRecoveryFile::kPrevious;
    if (Error e = inspectDomainQuarantine(inspection._primary, which, current, inspection._limit, inspection._encoding,
                                          inspection._validator))
        return failed(std::move(e));
    if (current._directoryIdentity != inspection._directoryIdentity || current._identity != inspection._identity ||
        current._size != inspection._size || current._oversized != inspection._oversized)
        return failed(Error::fail("Quarantine candidate changed; inspect again"));
    std::filesystem::path directory;
    if (Error e = quarantineDirectory(current._primary, directory))
        return failed(std::move(e));
    const auto destination = directory / current._file.filename();
    std::string reservedIdentity;
    if (Error e = transactionDirectoryIdentity(directory, reservedIdentity))
        return failed(std::move(e));
    if (Error e = syncConfigurationDirectory(directory))
        return failed(std::move(e));
    if (fault && fault(ConfigSavePoint::kReplaceDestination))
        return failed(Error::fail("Injected quarantine move failure"));
    ConfigQuarantine rechecked;
    if (Error e = inspectDomainQuarantine(current._primary, which, rechecked, current._limit, current._encoding,
                                          current._validator))
        return failed(std::move(e));
    if (rechecked._directoryIdentity != current._directoryIdentity || rechecked._identity != current._identity ||
        rechecked._size != current._size || rechecked._oversized != current._oversized)
        return failed(Error::fail("Quarantine candidate changed before move"));
    if (Error e = lock.check(current._primary))
        return failed(std::move(e));
    std::string directoryIdentity;
    std::string sourceObject;
    if (Error e = transactionDirectoryIdentity(directory, directoryIdentity))
        return failed(std::move(e));
    if (Error e = checkRecoveryDirectorySecurity(directory))
        return failed(std::move(e));
    if (directoryIdentity != reservedIdentity || !stagingPathIdentity(current._file, sourceObject))
        return failed(Error::fail("Quarantine directory or source identity changed"));
#if defined(_WIN32)
    if (!MoveFileExW(contentWindowsPath(current._file).c_str(), contentWindowsPath(destination).c_str(),
                     MOVEFILE_WRITE_THROUGH)) {
        const DWORD error = GetLastError();
        return {ConfigSaveState::kUncertain,
                Error::fail("Cannot move quarantine candidate (Win32 " + std::to_string(error) +
                            "); inspect original and reserved directory"),
                destination, ConfigPreservationState::kUncertain};
    }
#else
    // The directory was exclusively reserved above; no other cooperating
    // writer can place a file here. No copy/unlink fallback is permitted.
    if (renameNewManagedFile(current._file.c_str(), destination.c_str()) != 0)
        return {ConfigSaveState::kUncertain,
                Error::fail("Cannot move quarantine candidate; inspect original and reserved directory"), destination,
                ConfigPreservationState::kUncertain};
#endif
    inspection = {};
    const auto uncertain = [&destination](Error error) {
        return ConfigRecoveryResult{ConfigSaveState::kUncertain, std::move(error), destination,
                                    ConfigPreservationState::kUncertain};
    };
    if (fault && fault(ConfigSavePoint::kSyncDirectory))
        return uncertain(Error::fail("Injected quarantine synchronization failure"));
    if (Error e = syncConfigurationDirectory(destination))
        return uncertain(std::move(e));
    if (Error e = syncConfigurationDirectory(current._file))
        return uncertain(std::move(e));
    if (Error e = lock.check(current._primary))
        return uncertain(std::move(e));
    if (Error e = transactionDirectoryIdentity(directory, directoryIdentity))
        return uncertain(std::move(e));
    if (Error e = checkRecoveryDirectorySecurity(directory))
        return uncertain(std::move(e));
    std::string preservedObject;
    std::string observation;
    uint64_t size = 0;
    if (directoryIdentity != reservedIdentity || !stagingPathIdentity(destination, preservedObject) ||
        preservedObject != sourceObject)
        return uncertain(Error::fail("Quarantine destination identity changed"));
    if (Error e = quarantineIdentity(destination, size, observation))
        return uncertain(std::move(e));
    if (size != current._size)
        return uncertain(Error::fail("Quarantine destination size changed"));
    if (!current._oversized) {
        const auto separator = current._identity.find('\0');
        if (separator == std::string::npos)
            return uncertain(Error::fail("Missing bounded quarantine observation"));
        if (Error e = verifyStagedBytes(destination, std::string_view(current._identity).substr(separator + 1)))
            return uncertain(std::move(e));
    }
    return {ConfigSaveState::kCommitted, Error::success(), destination, ConfigPreservationState::kVerified};
}

Error Config::prepareFreshConfiguration(const std::filesystem::path &primary, uint64_t limit,
                                        IniValueEncoding encoding) {
    Config next;
    if (Error e = next.loadStrict(primary, true, limit, encoding))
        return e;
    if (next.loadedFile())
        return Error::fail("Fresh configuration requires an absent primary");
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(backupPath(next._path), ec);
    if ((ec && ec != std::errc::no_such_file_or_directory) || (!ec && std::filesystem::exists(status)))
        return Error::fail("Fresh configuration requires an absent previous generation");
    *this = std::move(next);
    return Error::success();
}

Error Config::loadBackup(const std::filesystem::path &primary, uint64_t limit, IniValueEncoding encoding) {
    if (primary.empty())
        return Error::fail("Invalid backup destination");
    if (Error e = requireNoTransaction(primary))
        return e;
    Config next;
    if (Error e = next.loadStrict(backupPath(primary), false, limit, encoding))
        return e;
    if (Error e = observePrimary(primary, limit, next._recoveryPrimaryExists, next._recoveryPrimaryBytes))
        return e;
    if (Error e = requireNoTransaction(primary))
        return e;
    std::string directory;
    if (Error e = managementDirectoryIdentity(next._path, directory))
        return e;
    if (directory != next._directoryIdentity)
        return Error::fail("Recovery directory changed during inspection");
    next._recoveryObserved = true;
    *this = std::move(next);
    return Error::success();
}

Error Config::restoreBackup(const std::filesystem::path &primary) {
    return restoreBackup(primary, {}, {});
}

Error Config::restoreBackup(const std::filesystem::path &primary, const std::string &section,
                            const std::string &revision) {
    std::filesystem::path preserved;
    return restoreBackup(primary, section, revision, false, preserved);
}

Error Config::restoreBackup(const std::filesystem::path &primary, const std::string &section,
                            const std::string &revision, bool preservePrimary, std::filesystem::path &preservedPath) {
    auto result = restoreBackupDetailed(primary, section, revision, preservePrimary);
    preservedPath = std::move(result.preservedPath);
    return result.error;
}

ConfigRecoveryResult Config::restoreBackupDetailed(const std::filesystem::path &primary, const std::string &section,
                                                   const std::string &revision, bool preservePrimary,
                                                   const ConfigSaveFault &fault,
                                                   const ConfigDomainValidator &validator) {
    ConfigRecoveryResult result{ConfigSaveState::kFailed, Error::success(), {}};
    const auto failed = [&result](Error error) {
        result.error = std::move(error);
        return result;
    };
    if (!_strictLoaded || !_loadedFile || !_recoveryObserved || _sections != _loadedSections || primary.empty())
        return failed(Error::fail("Recovery requires an unchanged validated backup"));
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(primary, ec);
    if (ec || _path != backupPath(absolute))
        return failed(Error::fail("Backup does not belong to recovery destination"));
    ConfigWriterLock lock;
    if (Error e = lock.acquire(absolute))
        return failed(std::move(e));
    Config current;
    if (Error e = current.loadBackup(absolute, _iniLimit, _encoding))
        return failed(std::move(e));
    if (current._directoryIdentity != _directoryIdentity || current._sections != _loadedSections ||
        current._loadedBytes != _loadedBytes)
        return failed(Error::fail("Backup changed since validation"));
    if (current._recoveryPrimaryExists != _recoveryPrimaryExists ||
        current._recoveryPrimaryBytes != _recoveryPrimaryBytes)
        return failed(Error::fail("Primary changed since recovery inspection; inspect again"));
    if (validator)
        if (Error e = validator(current))
            return failed(std::move(e));
    // Never rotate the damaged primary over its recovery generation.
    if ((!section.empty() && !current.hasSection(section)) || (section.empty() && !revision.empty()))
        return failed(Error::fail("Invalid recovery revision section"));
    Config observed;
    observed._iniLimit = _iniLimit;
    observed._encoding = _encoding;
    const std::string primaryBytes(_recoveryPrimaryBytes.begin(), _recoveryPrimaryBytes.end());
    const bool readablePrimary = !observed.parseStrict(primaryBytes);
    if (!readablePrimary)
        observed._generation.clear();
    const auto primaryRevision =
        readablePrimary && !section.empty() ? observed.get(section, "revision") : std::string{};
    const auto backupRevision = section.empty() ? std::string{} : current.get(section, "revision");
    std::string generation;
    bool allocated = false;
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        if (Error e = freshGeneration(observed._generation, current._generation, generation))
            return failed(std::move(e));
        if (generation != primaryRevision && generation != backupRevision) {
            allocated = true;
            break;
        }
    }
    if (!allocated)
        return failed(Error::fail("Recovery revision allocation exhausted"));
    if (!section.empty()) {
        const auto &chosen = revision.empty() ? generation : revision;
        if (!validGeneration(chosen) || chosen == primaryRevision || chosen == backupRevision)
            return failed(Error::fail("Recovery revision must be fresh"));
        current.set(section, "revision", chosen);
    }
    current._path = absolute;
    if (Error e = current.serializeAtomic(true, current._loadedBytes, generation))
        return failed(std::move(e));
    Config verified;
    verified._iniLimit = _iniLimit;
    verified._encoding = _encoding;
    if (Error e = verified.parseStrict(current._loadedBytes))
        return failed(std::move(e));
    if (verified._sections != current._sections || verified._generation != generation)
        return failed(Error::fail("Recovery serialization changed configuration values"));
    verified._loadedFile = true;
    if (validator)
        if (Error e = validator(verified))
            return failed(std::move(e));
    if (preservePrimary && _recoveryPrimaryExists) {
        if (Error e = preserveRecoveryBytes(absolute, primaryBytes, result.preservedPath, fault)) {
            if (!result.preservedPath.empty())
                result.preservation = ConfigPreservationState::kIncomplete;
            return failed(std::move(e));
        }
        result.preservation = ConfigPreservationState::kVerified;
    }
    if (Error e = lock.check(absolute))
        return failed(std::move(e));
    // Preservation can take time: do not restore over a changed primary
    // or a backup which ceased to match the inspected recovery source.
    Config rechecked;
    if (Error e = rechecked.loadBackup(absolute, _iniLimit, _encoding))
        return failed(std::move(e));
    if (rechecked._directoryIdentity != _directoryIdentity || rechecked._loadedBytes != _loadedBytes ||
        rechecked._recoveryPrimaryExists != _recoveryPrimaryExists ||
        rechecked._recoveryPrimaryBytes != _recoveryPrimaryBytes)
        return failed(Error::fail("Recovery observation changed before publication"));
    if (validator) {
        if (Error e = validator(rechecked))
            return failed(std::move(e));
        if (Error e = validator(verified))
            return failed(std::move(e));
    }
    const auto beforeRestore = [&]() -> Error {
        Config observedBackup;
        if (Error e = observedBackup.loadBackup(absolute, _iniLimit, _encoding))
            return e;
        if (observedBackup._directoryIdentity != _directoryIdentity || observedBackup._loadedBytes != _loadedBytes ||
            observedBackup._recoveryPrimaryExists != _recoveryPrimaryExists ||
            observedBackup._recoveryPrimaryBytes != _recoveryPrimaryBytes)
            return Error::fail("Recovery observation changed at publication");
        return Error::success();
    };
    AtomicPublication publication;
    if (Error e = writeAtomicBytes(absolute, current._loadedBytes, true, fault, &publication, _iniLimit, &lock,
                                   absolute, beforeRestore)) {
        if (publication != AtomicPublication::kNotReplaced)
            result.state = ConfigSaveState::kUncertain;
        return failed(std::move(e));
    }
    current._loadedSections = current._sections;
    current._generation = std::move(generation);
    current._recoveryObserved = false;
    current._recoveryPrimaryExists = false;
    current._recoveryPrimaryBytes.clear();
    *this = std::move(current);
    result.state = ConfigSaveState::kCommitted;
    return result;
}

Error Config::serializeAtomic(bool strict, std::string &out, std::string_view generation) const {
    std::ostringstream stream;
    uint64_t remaining = _iniLimit;
    const auto reserveBytes = [&remaining, strict](size_t size) {
        if (!strict)
            return true;
        if (size > remaining)
            return false;
        remaining -= size;
        return true;
    };
    const bool managed = strict && _encoding == IniValueEncoding::kManaged;
    if (managed) {
        if (!reserveBytes(kEncodingHeader.size() + 1))
            return Error::fail("Managed configuration exceeds byte limit");
        stream << kEncodingHeader << '\n';
    }
    if (strict && !generation.empty()) {
        if (!validGeneration(generation) || !reserveBytes(kGenerationPrefix.size() + generation.size() + 1))
            return Error::fail("Invalid or oversized configuration generation");
        stream << kGenerationPrefix << generation << '\n';
    }
    for (const auto &[name, values] : _sections) {
        if (!reserveBytes(name.size()) || !reserveBytes(4))
            return Error::fail("Managed configuration exceeds byte limit");
        if (name.empty() || name != trim(name) || name.find_first_of("\r\n[]") != std::string::npos ||
            name.find('\0') != std::string::npos)
            return Error::fail("Configuration section cannot be serialized");
        stream << '[' << name << "]\n";
        for (const auto &[key, value] : values) {
            if (key.empty() || key != trim(key) || key.front() == '#' || key.front() == ';' ||
                key.find_first_of("\r\n=") != std::string::npos || key.find('\0') != std::string::npos ||
                (!managed && (value != trim(value) || value.find_first_of("\r\n") != std::string::npos)) ||
                value.find('\0') != std::string::npos || (managed && !validIniText(value)) ||
                (key.front() == '[' && (strict || (!value.empty() && value.back() == ']'))))
                return Error::fail("Configuration setting cannot be serialized: " + key);
            if (!reserveBytes(key.size()) || !reserveBytes(2))
                return Error::fail("Managed configuration exceeds byte limit");
            stream << key << '=';
            if (managed && needsValueEncoding(value)) {
                if (!reserveBytes(kValuePrefix.size()) || value.size() > remaining / 2 ||
                    !reserveBytes(value.size() * 2))
                    return Error::fail("Managed configuration exceeds encoded byte limit");
                constexpr char kHex[] = "0123456789abcdef";
                stream << kValuePrefix;
                for (unsigned char byte : value)
                    stream << kHex[byte >> 4] << kHex[byte & 15];
            } else {
                if (!reserveBytes(value.size()))
                    return Error::fail("Managed configuration exceeds byte limit");
                stream << value;
            }
            stream << '\n';
        }
        stream << '\n';
    }
    if (!stream)
        return Error::fail("Cannot serialize configuration");
    auto text = stream.str();
    if (strict && (text.size() > _iniLimit || !validIniText(text)))
        return Error::fail("Managed configuration exceeds limit or contains invalid text");
    out = std::move(text);
    return Error::success();
}

Error Config::checkRequiredFeatures() const {
    for (const auto &[section, values] : _sections) {
        const auto required = values.find("required_features");
        if (required != values.end() && !required->second.empty())
            return Error::fail("Unsupported required metadata features in section: " + section);
    }
    return Error::success();
}

Error Config::saveAtomicImpl(bool strict) const {
    if (_recoveryObserved)
        return Error::fail("Backup inspection cannot be saved directly");
    if (_strictLoaded && !strict)
        return Error::fail("Managed snapshot requires a managed save");
    if (strict) {
        if (_strictLoaded && _loadedFile)
            return Error::fail("Existing managed snapshot requires recoverable save");
        Config staged;
        if (Error e = staged.prepareFreshConfiguration(_path, _iniLimit, _encoding))
            return e;
        if (_strictLoaded && staged._directoryIdentity != _directoryIdentity)
            return Error::fail("Management directory changed since load");
        staged._sections = _sections;
        return staged.saveRecoverable();
    }
    std::string text;
    if (Error e = serializeAtomic(false, text))
        return e;
    return writeAtomicBytes(_path, text, false, {}, nullptr, _iniLimit);
}

std::string Config::get(const std::string &section, const std::string &key, const std::string &fallback) const {
    auto s = _sections.find(section);
    if (s == _sections.end())
        return fallback;
    auto v = s->second.find(key);
    return v == s->second.end() ? fallback : v->second;
}

void Config::set(const std::string &section, const std::string &key, const std::string &value) {
    _sections[section][key] = value;
}

void Config::unset(const std::string &section, const std::string &key) {
    const auto it = _sections.find(section);
    if (it != _sections.end())
        it->second.erase(key);
}

bool Config::has(const std::string &section, const std::string &key) const {
    const auto it = _sections.find(section);
    return it != _sections.end() && it->second.count(key) != 0;
}

bool Config::hasSection(const std::string &section) const {
    return _sections.count(section) != 0;
}

void Config::removeSection(const std::string &section) {
    _sections.erase(section);
    _bindingSyncOutcomes.erase(section);
    bindingConflictReviews.erase(section);
    _bindingAuthorities.erase(section);
}

std::map<std::string, std::string> Config::values(const std::string &section) const {
    const auto it = _sections.find(section);
    return it == _sections.end() ? std::map<std::string, std::string>{} : it->second;
}

std::map<std::string, std::string> Config::settingsFor(const std::string &target) const {
    std::map<std::string, std::string> out = values(kGlobalSection);
    const std::string engine = get(target, "engine");
    if (!engine.empty())
        for (const auto &[k, v] : values(engineSection(engine)))
            out[k] = v;
    for (const auto &[k, v] : values(target))
        out[k] = v;
    return out;
}

std::vector<std::string> Config::targets() const {
    std::vector<std::string> out;
    for (const auto &[name, values] : _sections)
        if (name != kGlobalSection && !isEngineSection(name))
            out.push_back(name);
    return out;
}

} // namespace reluva
