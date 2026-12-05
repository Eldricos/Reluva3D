// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

class DirectX;
class Win32Process;

/** What a snapshot's child is asked to do, as serveSnapshot gives it. */
struct SnapshotRequest {
    std::string name;
    std::vector<std::string> args;     // the request's lines, for the tool to read as its options
    std::filesystem::path writeFolder; // the child's own copy of the folder the program writes to
};

/**
 * Keeps a running program where it is now, to go on from there as often
 * as asked: each request is served by a fork() of this process, which
 * runs on with input of its own, while this one waits for the next. The
 * program must be on fibers (Win32Process::useFibers), as fork() copies
 * only the thread calling it, and be at a point it can go on from (a
 * frame's callback).
 *
 * Requests are files in `folder`: `<name>.request`, an argument a line,
 * written elsewhere and moved in so that each is whole when seen. Each is
 * taken (renamed `<name>.taken`) and served by a child whose output goes
 * to `<name>.out`; `<name>.done` is written, with how the child ended,
 * once it has. A file named `quit` there ends the server once its
 * children have ended.
 *
 * A child has files of its own: those the program has open are opened
 * again, at the same place, and `writeFolder` (where the program writes)
 * is copied to `<name>.save`, from where its files there are opened. Two
 * children thus never write to the same file. Sockets stay shared.
 *
 * @param directX ended drawing threads, which a fork() would leave behind; may be null
 * @return in a child, its request; the server never returns, ending the
 *         process at `quit`; nullopt where there's no fork() (Windows)
 */
std::optional<SnapshotRequest> serveSnapshot(Win32Process &process, DirectX *directX,
                                             const std::filesystem::path &folder,
                                             const std::filesystem::path &writeFolder);

} // namespace reluva::x86
