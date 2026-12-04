// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#if defined(_WIN32)
#include "common/content_path_checks.h"

#include <aclapi.h>
#include <sddl.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace reluva {

/** Protected DACL granting access only to the process user and SYSTEM. */
class PrivateContentSecurity {
public:
    PrivateContentSecurity() = default;
    PrivateContentSecurity(const PrivateContentSecurity &) = delete;
    PrivateContentSecurity &operator=(const PrivateContentSecurity &) = delete;
    ~PrivateContentSecurity() {
        const DWORD error = GetLastError();
        if (_descriptor)
            LocalFree(_descriptor);
        SetLastError(error);
    }

    bool initialize() {
        HANDLE token = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
            return false;
        DWORD size = 0;
        GetTokenInformation(token, TokenUser, nullptr, 0, &size);
        if (size == 0) {
            CloseHandle(token);
            return false;
        }
        // Aligned storage is required by TOKEN_USER.
        std::vector<uint64_t> storage((size + sizeof(uint64_t) - 1) / sizeof(uint64_t));
        const bool read = GetTokenInformation(token, TokenUser, storage.data(), size, &size) != 0;
        CloseHandle(token);
        if (!read)
            return false;
        const auto *user = reinterpret_cast<const TOKEN_USER *>(storage.data());
        LPWSTR sid = nullptr;
        if (!ConvertSidToStringSidW(user->User.Sid, &sid))
            return false;
        std::wstring sddl = L"D:P(A;;FA;;;";
        sddl += sid;
        sddl += L")";
        LocalFree(sid);
        if (!IsWellKnownSid(user->User.Sid, WinLocalSystemSid))
            sddl += L"(A;;FA;;;SY)";
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &_descriptor, nullptr))
            return false;
        _attributes.nLength = sizeof(_attributes);
        _attributes.lpSecurityDescriptor = _descriptor;
        _attributes.bInheritHandle = FALSE;
        return true;
    }

    SECURITY_ATTRIBUTES *attributes() { return &_attributes; }

    bool matches(HANDLE handle) const {
        DWORD flags = 0;
        if (!GetVolumeInformationByHandleW(handle, nullptr, 0, nullptr, nullptr, &flags, nullptr, 0) ||
            !(flags & FILE_PERSISTENT_ACLS))
            return false;
        PACL expected = nullptr;
        BOOL present = FALSE;
        BOOL defaulted = FALSE;
        if (!GetSecurityDescriptorDacl(_descriptor, &present, &expected, &defaulted) || !present || !expected)
            return false;
        PSECURITY_DESCRIPTOR actual = nullptr;
        PACL acl = nullptr;
        if (GetSecurityInfo(handle, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &acl, nullptr,
                            &actual) != ERROR_SUCCESS)
            return false;
        SECURITY_DESCRIPTOR_CONTROL control = 0;
        DWORD revision = 0;
        bool ok = GetSecurityDescriptorControl(actual, &control, &revision) && (control & SE_DACL_PROTECTED) && acl &&
                  IsValidAcl(acl) && acl->AceCount == expected->AceCount;
        for (DWORD i = 0; ok && i < expected->AceCount; ++i) {
            void *left = nullptr;
            void *right = nullptr;
            ok = GetAce(expected, i, &left) && GetAce(acl, i, &right);
            if (ok) {
                const auto size = static_cast<const ACE_HEADER *>(left)->AceSize;
                ok = size == static_cast<const ACE_HEADER *>(right)->AceSize && std::memcmp(left, right, size) == 0;
            }
        }
        LocalFree(actual);
        return ok;
    }

private:
    PSECURITY_DESCRIPTOR _descriptor = nullptr;
    SECURITY_ATTRIBUTES _attributes{};
};


} // namespace reluva
#endif
