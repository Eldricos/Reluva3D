// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_launch.h"

#include "common/config.h"
#include "common/content_names.h"

namespace reluva {

namespace {

constexpr uint64_t kLaunchRecordLimit = 64 * 1024;

Error recordPath(const ContentStorageRoots &roots, std::string_view targetId, std::filesystem::path &out) {
    ContentManagementPaths paths;
    if (Error e = contentManagementPaths(roots, paths))
        return e;
    if (!validLocalContentId(targetId))
        return Error::fail("Invalid target identity");
    out = paths.launches / ("target-" + std::string(targetId) + ".ini");
    return Error::success();
}

Error write(const std::filesystem::path &path, const ContentLaunchRecord &record) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec)
        return Error::fail("Can't make the launch record's folder: " + ec.message());
    Config file;
    if (Error e = file.load(path))
        return e;
    file.removeSection("launch");
    file.set("launch", "schema", "1");
    file.set("launch", "profile", record.profileId);
    file.set("launch", "state", record.ended ? "failed" : "running");
    file.set("launch", "error", record.error);
    return file.saveAtomic();
}

} // namespace

Error beginContentLaunch(const ContentStorageRoots &roots, std::string_view targetId, std::string_view profileId) {
    std::filesystem::path path;
    if (Error e = recordPath(roots, targetId, path))
        return e;
    if (!validLocalContentId(profileId))
        return Error::fail("Invalid profile identity");
    return write(path, {std::string(profileId), false, {}});
}

Error endContentLaunch(const ContentStorageRoots &roots, std::string_view targetId, const Error &result) {
    std::optional<ContentLaunchRecord> record;
    if (Error e = readContentLaunch(roots, targetId, record))
        return e;
    if (!record)
        return Error::success();
    if (!result)
        return clearContentLaunch(roots, targetId);
    std::filesystem::path path;
    if (Error e = recordPath(roots, targetId, path))
        return e;
    record->ended = true;
    record->error = result.message;
    // A value is one line.
    for (char &c : record->error)
        if (c == '\n' || c == '\r')
            c = ' ';
    return write(path, *record);
}

Error readContentLaunch(const ContentStorageRoots &roots, std::string_view targetId,
                        std::optional<ContentLaunchRecord> &out) {
    std::filesystem::path path;
    if (Error e = recordPath(roots, targetId, path))
        return e;
    Config file;
    if (Error e = file.loadStrict(path, true, kLaunchRecordLimit))
        return e;
    if (!file.loadedFile()) {
        out.reset();
        return Error::success();
    }
    const std::string state = file.get("launch", "state");
    ContentLaunchRecord record{file.get("launch", "profile"), state == "failed", file.get("launch", "error")};
    if (file.get("launch", "schema") != "1" || !validLocalContentId(record.profileId) ||
        (state != "running" && state != "failed"))
        return Error::fail("Damaged launch record");
    out = std::move(record);
    return Error::success();
}

Error clearContentLaunch(const ContentStorageRoots &roots, std::string_view targetId) {
    std::filesystem::path path;
    if (Error e = recordPath(roots, targetId, path))
        return e;
    std::error_code ec;
    std::filesystem::remove(path, ec);
    if (ec)
        return Error::fail("Can't remove the launch record: " + ec.message());
    return Error::success();
}

} // namespace reluva
