// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <ctime>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva::log {

#if defined(__GNUC__) || defined(__clang__)
#define RELUVA_PRINTF(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define RELUVA_PRINTF(fmt, args)
#endif

/**
 * How much an engine's debug() messages print: 0 (the default) none, and
 * more the higher it is. An engine's developer settings set it.
 */
///@{
void setDebugLevel(int level);
int debugLevel();
///@}

/**
 * A line on the console (stderr), formatted as printf does: debug() only
 * when `level` is at most the debug level, warning() always, marked as one.
 */
///@{
void debug(int level, const char *fmt, ...) RELUVA_PRINTF(2, 3);
void warning(const char *fmt, ...) RELUVA_PRINTF(1, 2);
///@}

/**
 * A warning if `result` failed: `what` went wrong ("the settings aren't
 * saved"), and its reason. For a failure the program goes on after, with
 * nobody to return it to.
 */
void warnIfFailed(const Error &result, const char *what);

} // namespace reluva::log

namespace reluva {

/**
 * While it lives, everything written to stderr (the engines' messages, and
 * SDL's log through it) also goes to a file: `reluva.log` in Reluva's data
 * folder, the run before's kept as `reluva-previous.log`. A console that
 * closes with the program, or a build without one, then loses nothing.
 *
 * The stream goes through a pipe that a thread copies to both the file and
 * wherever stderr went before. If the file can't be made, stderr is left
 * alone.
 */
class StderrLog {
public:
    /** Starts copying to `file`; the destructor puts stderr back as it was. */
    explicit StderrLog(const std::filesystem::path &file);
    ~StderrLog();
    StderrLog(const StderrLog &) = delete;
    StderrLog &operator=(const StderrLog &) = delete;

    /**
     * Copies stderr to `file` too, made new, until endRun(): one game's
     * run, while the main file keeps everything. False if it can't be
     * made, or stderr isn't being copied.
     */
    bool beginRun(const std::filesystem::path &file);
    /** Closes the run's file; nothing if there's none. */
    void endRun();

private:
    struct State;
    std::unique_ptr<State> _s;
};

/**
 * A new run log's name in `folder`: the local date and time
 * (`2026-12-13_20-05-09.log`), so names sort as the runs did; `-2`, `-3`
 * and on when one is taken.
 */
std::filesystem::path runLogPath(const std::filesystem::path &folder, std::time_t when);
/**
 * Deletes all but the newest `keep` run logs in `folder`: only files named
 * as runLogPath names them, so nothing else there is touched.
 */
void pruneRunLogs(const std::filesystem::path &folder, size_t keep);
/**
 * A log's text, the last `limit` bytes of it at most, starting at a line;
 * `cut` says whether the start was left out. Empty if it can't be read.
 */
std::string readLogTail(const std::filesystem::path &file, size_t limit, bool *cut = nullptr);
/** The run logs in `folder`, newest first. */
std::vector<std::filesystem::path> runLogs(const std::filesystem::path &folder);

} // namespace reluva
