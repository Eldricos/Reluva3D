// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/snapshot.h"

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"

#include <cstdio>

#ifndef _WIN32
#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <map>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#endif

namespace reluva::x86 {

#ifdef _WIN32

std::optional<SnapshotRequest> serveSnapshot(Win32Process &, DirectX *, const std::filesystem::path &,
                                             const std::filesystem::path &) {
    return std::nullopt;
}

#else

namespace {

namespace stdfs = std::filesystem;

// A file open by descriptor, as it was when the snapshot was taken.
struct OpenAt {
    int fd = -1;
    stdfs::path path;
    int flags = 0; // its access mode and O_APPEND
    off_t offset = 0;
};

// Where the file open as `fd` is, or nothing where that can't be told.
stdfs::path pathOf(int fd) {
#if defined(__linux__)
    char path[PATH_MAX];
    const std::string link = "/proc/self/fd/" + std::to_string(fd);
    const ssize_t n = readlink(link.c_str(), path, sizeof path - 1);
    if (n <= 0)
        return {};
    path[n] = 0;
    return path;
#elif defined(__APPLE__)
    char path[PATH_MAX];
    return fcntl(fd, F_GETPATH, path) == 0 ? stdfs::path(path) : stdfs::path();
#else
    (void)fd;
    return {};
#endif
}

// The child's: its output to its own file, its own copy of the write
// folder, and its own descriptions of the files open, so that neither its
// offsets nor its writes reach its siblings'.
SnapshotRequest becomeChild(const stdfs::path &folder, const std::string &name, std::vector<std::string> args,
                            const stdfs::path &writeFolder, const std::vector<OpenAt> &open) {
    const stdfs::path out = folder / (name + ".out");
    if (std::freopen(out.string().c_str(), "w", stdout))
        dup2(fileno(stdout), fileno(stderr));
    std::error_code ec;
    const stdfs::path ownWrites = folder / (name + ".save");
    stdfs::remove_all(ownWrites, ec);
    stdfs::create_directories(ownWrites, ec);
    if (stdfs::exists(writeFolder, ec))
        stdfs::copy(writeFolder, ownWrites, stdfs::copy_options::recursive | stdfs::copy_options::overwrite_existing,
                    ec);
    const stdfs::path writes = stdfs::weakly_canonical(writeFolder, ec);
    for (const OpenAt &o : open) {
        stdfs::path path = o.path;
        const stdfs::path inside = path.lexically_relative(writes);
        if (!writes.empty() && !inside.empty() && *inside.begin() != "..")
            path = ownWrites / inside;
        const int fd = ::open(path.c_str(), o.flags);
        if (fd < 0) {
            std::printf("snapshot: %s not opened again; it's shared\n", path.string().c_str());
            continue;
        }
        lseek(fd, o.offset, SEEK_SET);
        dup2(fd, o.fd);
        close(fd);
    }
    return {name, std::move(args), ownWrites};
}

} // namespace

std::optional<SnapshotRequest> serveSnapshot(Win32Process &process, DirectX *directX, const stdfs::path &folder,
                                             const stdfs::path &writeFolder) {
    if (directX)
        directX->endDrawThreads();
    // Written out now, so that no child writes what's buffered again.
    std::fflush(nullptr);
    std::vector<OpenAt> open;
    for (std::FILE *f : process.hostFiles()) {
        OpenAt o;
        o.fd = fileno(f);
        o.path = pathOf(o.fd);
        o.flags = fcntl(o.fd, F_GETFL) & (O_ACCMODE | O_APPEND);
        o.offset = lseek(o.fd, 0, SEEK_CUR);
        if (o.path.empty())
            std::printf("snapshot: file %d's path not known; it's shared\n", o.fd);
        else
            open.push_back(o);
    }
    std::error_code ec;
    stdfs::create_directories(folder, ec);
    std::printf("snapshot: waiting for requests in %s\n", folder.string().c_str());
    std::fflush(stdout);
    std::map<pid_t, std::string> running;
    const auto reap = [&](int options) {
        int status = 0;
        for (pid_t pid; (pid = waitpid(-1, &status, options)) > 0;) {
            const std::string name = running[pid];
            running.erase(pid);
            std::ofstream(folder / (name + ".done"))
                << (WIFEXITED(status) ? "exit " + std::to_string(WEXITSTATUS(status))
                                      : "signal " + std::to_string(WTERMSIG(status)))
                << "\n";
            std::printf("snapshot: %s done\n", name.c_str());
            std::fflush(stdout);
        }
    };
    for (;;) {
        reap(WNOHANG);
        if (stdfs::exists(folder / "quit", ec)) {
            reap(0);
            std::printf("snapshot: quit\n");
            std::fflush(stdout);
            std::_Exit(0);
        }
        std::vector<std::string> names;
        for (const stdfs::directory_entry &e : stdfs::directory_iterator(folder, ec))
            if (e.path().extension() == ".request")
                names.push_back(e.path().stem().string());
        std::sort(names.begin(), names.end());
        for (const std::string &name : names) {
            const stdfs::path taken = folder / (name + ".taken");
            stdfs::rename(folder / (name + ".request"), taken, ec);
            if (ec)
                continue;
            std::vector<std::string> args;
            std::ifstream in(taken);
            for (std::string line; std::getline(in, line);)
                if (!line.empty())
                    args.push_back(line);
            const pid_t pid = fork();
            if (pid == 0)
                return becomeChild(folder, name, std::move(args), writeFolder, open);
            if (pid < 0) {
                std::ofstream(folder / (name + ".done")) << "not forked\n";
                continue;
            }
            running[pid] = name;
            std::printf("snapshot: %s is process %d\n", name.c_str(), int(pid));
            std::fflush(stdout);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

#endif

} // namespace reluva::x86
