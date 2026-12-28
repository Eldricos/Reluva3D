// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_dedup.h"

#include "common/content_identity.h"
#include "common/content_names.h"
#include "common/content_path_checks.h"
#include "common/content_read.h"

#include <algorithm>
#include <cerrno>
#include <map>
#include <utility>

#if defined(__linux__)
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <unistd.h>
#elif defined(__APPLE__)
#include <sys/attr.h>
#include <sys/clonefile.h>
#endif

namespace reluva {

namespace {

std::string utf8(const std::filesystem::path &path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

#if defined(__linux__) || defined(__APPLE__)
// The errors a system gives for a disk, or a pair of files, it can't share blocks between.
bool cantShare(int error) {
    return error == EOPNOTSUPP || error == ENOTSUP || error == EXDEV || error == EINVAL || error == ENOTTY ||
           error == ENOSYS;
}
#endif

struct Found {
    std::filesystem::path path;
    uint64_t size = 0;
};

// Every plain file of `store` at least `minBytes` long, sorted, so the
// first of identical files is always the same one.
void collect(const std::filesystem::path &store, uint64_t minBytes, std::vector<Found> &out,
             std::vector<std::string> &problems) {
    std::error_code ec;
    if (!std::filesystem::is_directory(std::filesystem::symlink_status(store, ec)))
        return;
    std::filesystem::recursive_directory_iterator it(store, ec);
    const std::filesystem::recursive_directory_iterator end;
    for (; !ec && it != end; it.increment(ec)) {
        const auto status = it->symlink_status(ec);
        if (ec)
            break;
        // Another write is under way there; its files aren't in place yet.
        if (std::filesystem::is_directory(status) && isContentStageName(utf8(it->path().filename()))) {
            it.disable_recursion_pending();
            continue;
        }
        if (!plainContentFile(it->path(), status))
            continue;
        const auto size = std::filesystem::file_size(it->path(), ec);
        if (ec)
            break;
        if (size >= minBytes)
            out.push_back({it->path(), size});
    }
    if (ec)
        problems.push_back("Can't list " + utf8(store) + ": " + ec.message());
}

// Replace `target` by a clone of `source`, both `digest`, checked before
// and after; a failure leaves `target` as it was.
ContentCloneResult share(const std::filesystem::path &source, const std::filesystem::path &target,
                         const std::string &digest, const ContentCloner &clone, std::string &problem) {
    std::string stageId;
    if (Error e = newContentIdentity(stageId)) {
        problem = e.message;
        return ContentCloneResult::kFailed;
    }
    const auto stage = target.parent_path() / (".rms-stage-" + stageId);
    const auto result = clone(source, stage);
    if (result != ContentCloneResult::kCloned)
        return result;
    std::error_code ec;
    auto fail = [&](const std::string &why) {
        std::filesystem::remove(stage, ec);
        problem = utf8(target) + ": " + why;
        return ContentCloneResult::kFailed;
    };
    uint64_t size = 0;
    std::string cloned;
    if (hashContentFile(stage, size, cloned) || cloned != digest)
        return fail("its clone isn't the same");
    // The target as it was read, or it is left: something wrote to it.
    std::string now;
    if (hashContentFile(target, size, now) || now != digest)
        return fail("it changed while it was read");
    std::filesystem::permissions(stage, std::filesystem::status(target, ec).permissions(),
                                 std::filesystem::perm_options::replace, ec);
    if (ec)
        return fail("can't give its clone its permissions: " + ec.message());
    std::filesystem::rename(stage, target, ec);
    if (ec)
        return fail("can't put its clone in its place: " + ec.message());
    return ContentCloneResult::kCloned;
}

} // namespace

ContentCloneResult cloneContentFile(const std::filesystem::path &from, const std::filesystem::path &to) {
#if defined(__linux__)
    const int source = ::open(from.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (source < 0)
        return ContentCloneResult::kFailed;
    const int target = ::open(to.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (target < 0) {
        ::close(source);
        return ContentCloneResult::kFailed;
    }
    const int done = ::ioctl(target, FICLONE, source);
    const int error = errno;
    ::close(target);
    ::close(source);
    if (done == 0)
        return ContentCloneResult::kCloned;
    ::unlink(to.c_str());
    return cantShare(error) ? ContentCloneResult::kUnsupported : ContentCloneResult::kFailed;
#elif defined(__APPLE__)
    if (::clonefile(from.c_str(), to.c_str(), CLONE_NOFOLLOW) == 0)
        return ContentCloneResult::kCloned;
    return cantShare(errno) ? ContentCloneResult::kUnsupported : ContentCloneResult::kFailed;
#else
    // Windows shares blocks only on ReFS, through a call this doesn't make yet.
    (void)from;
    (void)to;
    return ContentCloneResult::kUnsupported;
#endif
}

Error dedupContentStores(const std::vector<std::filesystem::path> &stores, ContentDedupReport &report,
                         uint64_t minBytes, const ContentCloner &clone) {
    ContentDedupReport next;
    std::vector<Found> files;
    for (const auto &store : stores)
        collect(store, minBytes, files, next.problems);
    std::stable_sort(files.begin(), files.end(), [](const Found &a, const Found &b) { return a.path < b.path; });
    next.files = files.size();
    // Only files whose size another has are read.
    std::map<uint64_t, std::vector<const Found *>> bySize;
    for (const auto &file : files)
        bySize[file.size].push_back(&file);
    for (const auto &[size, same] : bySize) {
        if (same.size() < 2)
            continue;
        std::map<std::string, std::vector<const Found *>> byDigest;
        for (const auto *file : same) {
            uint64_t read = 0;
            std::string digest;
            if (Error e = hashContentFile(file->path, read, digest)) {
                next.problems.push_back(utf8(file->path) + ": " + e.message);
                continue;
            }
            byDigest[digest].push_back(file);
        }
        for (const auto &[digest, copies] : byDigest)
            for (size_t i = 1; i < copies.size(); ++i) {
                std::string problem;
                switch (share(copies[0]->path, copies[i]->path, digest, clone, problem)) {
                case ContentCloneResult::kCloned:
                    ++next.shared;
                    next.bytes += size;
                    break;
                case ContentCloneResult::kUnsupported:
                    ++next.unsupported;
                    break;
                case ContentCloneResult::kFailed:
                    next.problems.push_back(problem.empty() ? utf8(copies[i]->path) + ": can't clone it" : problem);
                    break;
                }
            }
    }
    report = std::move(next);
    return Error::success();
}

} // namespace reluva
