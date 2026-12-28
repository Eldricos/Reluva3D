// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/log.h"

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string_view>
#include <system_error>
#include <thread>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#define RELUVA_DUP _dup
#define RELUVA_DUP2 _dup2
#define RELUVA_CLOSE _close
#define RELUVA_READ _read
#define RELUVA_WRITE _write
#else
#include <unistd.h>
#define RELUVA_DUP dup
#define RELUVA_DUP2 dup2
#define RELUVA_CLOSE close
#define RELUVA_READ read
#define RELUVA_WRITE write
#endif

namespace reluva::log {

namespace {
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): the debug level for the whole program, set from its command line
std::atomic<int> g_level{0};

void print(const char *prefix, const char *fmt, va_list args) {
    char buf[2048];
    std::vsnprintf(buf, sizeof buf, fmt, args);
    std::fprintf(stderr, "%s%s\n", prefix, buf);
}
} // namespace

void setDebugLevel(int l) {
    g_level = l;
}
int debugLevel() {
    return g_level;
}

void debug(int l, const char *fmt, ...) {
    if (l > g_level)
        return;
    va_list args;
    va_start(args, fmt);
    print("", fmt, args);
    va_end(args);
}

void warning(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    print("WARNING: ", fmt, args);
    va_end(args);
}

void warnIfFailed(const Error &result, const char *what) {
    if (result)
        warning("%s: %s", what, result.message.c_str());
}

} // namespace reluva::log

namespace reluva {

// beginRun and endRun send this through stderr itself, so the copier
// switches run files exactly between what was written before and after;
// it's never passed on. Record separators, which no message holds.
constexpr std::string_view kRunSwitch = "\x1e\x1eRELUVA-RUN\x1e\x1e";

struct StderrLog::State {
    std::FILE *file = nullptr;
    // Guards next and switches: the file the copier takes at the next
    // switch marker, and how many markers it has acted on.
    std::mutex runLock;
    std::condition_variable switched;
    std::FILE *next = nullptr;
    unsigned switches = 0;
    std::FILE *run = nullptr; // the copier's own
    int original = -1;        // stderr as it was (-1: none, as a program without a console has)
    int readEnd = -1;
    std::thread copier;

    void emit(const char *data, size_t size) const {
        if (!size)
            return;
        std::fwrite(data, 1, size, file);
        std::fflush(file);
        if (run) {
            std::fwrite(data, 1, size, run);
            std::fflush(run);
        }
        if (original >= 0)
            if (RELUVA_WRITE(original, data, unsigned(size)) < 0) {} // a console gone: the file still has it
    }

    void takeSwitch() {
        const std::lock_guard lock(runLock);
        if (run && run != next)
            std::fclose(run);
        run = next;
        ++switches;
        switched.notify_all();
    }

    // Copies a chunk, acting on markers; a tail that may be the start of
    // one waits in `carry` for the next chunk.
    void copy(std::string &carry) {
        size_t at = 0;
        for (;;) {
            const auto found = carry.find(kRunSwitch, at);
            if (found == std::string::npos)
                break;
            emit(carry.data() + at, found - at);
            takeSwitch();
            at = found + kRunSwitch.size();
        }
        size_t keep = 0;
        for (size_t n = std::min(kRunSwitch.size() - 1, carry.size() - at); n > 0; --n)
            if (carry.compare(carry.size() - n, n, kRunSwitch, 0, n) == 0) {
                keep = n;
                break;
            }
        emit(carry.data() + at, carry.size() - at - keep);
        carry.erase(0, carry.size() - keep);
    }

    // Sends a marker and waits until the copier has taken `file`.
    void requestSwitch(std::FILE *file) {
        std::unique_lock lock(runLock);
        next = file;
        const auto target = switches + 1;
        lock.unlock();
        std::fflush(stderr);
        std::fwrite(kRunSwitch.data(), 1, kRunSwitch.size(), stderr);
        std::fflush(stderr);
        lock.lock();
        // Bounded, in case the copier has stopped.
        switched.wait_for(lock, std::chrono::seconds(2), [&] { return switches >= target; });
    }
};

StderrLog::StderrLog(const std::filesystem::path &file) : _s(std::make_unique<State>()) {
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    std::filesystem::path previous = file;
    previous.replace_filename(file.stem().string() + "-previous" + file.extension().string());
    std::filesystem::rename(file, previous, ec); // the run before's, if there was one
#ifdef _WIN32
    _s->file = _wfopen(file.c_str(), L"wb");
#else
    _s->file = std::fopen(file.c_str(), "wb");
#endif
    if (!_s->file)
        return;
    const std::time_t now = std::time(nullptr);
    char when[64] = "";
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    std::fprintf(_s->file, "Reluva, started %s\n", when);
    std::fflush(_s->file);

    int ends[2];
#ifdef _WIN32
    if (_pipe(ends, 4096, _O_BINARY) != 0)
        return;
#else
    if (pipe(ends) != 0)
        return;
#endif
    std::fflush(stderr);
    _s->original = RELUVA_DUP(2);
    if (RELUVA_DUP2(ends[1], 2) == -1) { // (2 on POSIX, 0 on Windows: either is success)
        RELUVA_CLOSE(ends[0]), RELUVA_CLOSE(ends[1]);
        return;
    }
    RELUVA_CLOSE(ends[1]);                    // stderr (2) holds the write end now
    std::setvbuf(stderr, nullptr, _IONBF, 0); // nothing held back if the program dies
    _s->readEnd = ends[0];
    _s->copier = std::thread([state = _s.get()] {
        char buffer[4096];
        std::string carry;
        for (;;) {
            const int n = int(RELUVA_READ(state->readEnd, buffer, sizeof buffer));
            if (n <= 0)
                break;
            carry.append(buffer, size_t(n));
            state->copy(carry);
        }
        state->emit(carry.data(), carry.size());
    });
}

bool StderrLog::beginRun(const std::filesystem::path &file) {
    endRun();
    if (!_s->copier.joinable())
        return false;
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
#ifdef _WIN32
    std::FILE *run = _wfopen(file.c_str(), L"wb");
#else
    std::FILE *run = std::fopen(file.c_str(), "wb");
#endif
    if (!run)
        return false;
    _s->requestSwitch(run);
    return true;
}

void StderrLog::endRun() {
    if (_s->copier.joinable() && _s->next)
        _s->requestSwitch(nullptr);
}

StderrLog::~StderrLog() {
    if (_s->copier.joinable()) {
        // stderr back as it was, which closes the pipe's write end: the
        // copier reads to the end and stops.
        std::fflush(stderr);
        if (_s->original >= 0)
            RELUVA_DUP2(_s->original, 2);
        else
            RELUVA_CLOSE(2);
        _s->copier.join();
        RELUVA_CLOSE(_s->readEnd);
    }
    if (_s->original >= 0)
        RELUVA_CLOSE(_s->original);
    if (_s->file)
        std::fclose(_s->file);
    if (_s->run)
        std::fclose(_s->run);
    if (_s->next && _s->next != _s->run)
        std::fclose(_s->next); // a run the copier never took
}

namespace {

// 2026-12-13_20-05-09.log, maybe with -N before the extension.
bool isRunLog(const std::string &name) {
    constexpr std::string_view kShape = "0000-00-00_00-00-00";
    if (name.size() < kShape.size() + 4 || name.compare(name.size() - 4, 4, ".log") != 0)
        return false;
    for (size_t i = 0; i < kShape.size(); ++i)
        if (kShape[i] == '0' ? !std::isdigit(static_cast<unsigned char>(name[i])) : name[i] != kShape[i])
            return false;
    const auto rest = std::string_view(name).substr(kShape.size(), name.size() - kShape.size() - 4);
    if (rest.empty())
        return true;
    return rest.size() >= 2 && rest[0] == '-' && std::all_of(rest.begin() + 1, rest.end(), [](char c) {
               return std::isdigit(static_cast<unsigned char>(c));
           });
}

// The order runs happened in: by the time in the name, then by the -N.
bool runBefore(const std::filesystem::path &a, const std::filesystem::path &b) {
    const auto x = a.stem().string();
    const auto y = b.stem().string();
    if (x.compare(0, 19, y, 0, 19) != 0)
        return x.compare(0, 19, y, 0, 19) < 0;
    const auto number = [](const std::string &stem) {
        unsigned long value = 1;
        if (stem.size() > 20 && std::from_chars(stem.data() + 20, stem.data() + stem.size(), value).ec != std::errc())
            value = static_cast<unsigned long>(-1);
        return value;
    };
    return number(x) < number(y);
}

} // namespace

std::filesystem::path runLogPath(const std::filesystem::path &folder, std::time_t when) {
    char stamp[32] = "0000-00-00_00-00-00";
    if (const auto *local = std::localtime(&when))
        std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", local);
    std::error_code ec;
    auto path = folder / (std::string(stamp) + ".log");
    for (int n = 2; std::filesystem::exists(path, ec); ++n)
        path = folder / (std::string(stamp) + "-" + std::to_string(n) + ".log");
    return path;
}

std::vector<std::filesystem::path> runLogs(const std::filesystem::path &folder) {
    std::vector<std::filesystem::path> logs;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec) && isRunLog(it->path().filename().string()))
            logs.push_back(it->path());
    std::stable_sort(logs.begin(), logs.end(), [](const auto &a, const auto &b) { return runBefore(b, a); });
    return logs;
}

std::string readLogTail(const std::filesystem::path &file, size_t limit, bool *cut) {
    if (cut)
        *cut = false;
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in)
        return {};
    const auto size = static_cast<size_t>(std::max<std::streamoff>(0, in.tellg()));
    const size_t start = size > limit ? size - limit : 0;
    in.seekg(static_cast<std::streamoff>(start));
    std::string text(size - start, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<size_t>(std::max<std::streamsize>(0, in.gcount())));
    if (start > 0) {
        // A partial first line, and a UTF-8 sequence cut in two, go with it.
        const auto line = text.find('\n');
        text.erase(0, line == std::string::npos ? text.size() : line + 1);
        if (cut)
            *cut = true;
    }
    return text;
}

void pruneRunLogs(const std::filesystem::path &folder, size_t keep) {
    const auto logs = runLogs(folder);
    std::error_code ec;
    for (size_t i = keep; i < logs.size(); ++i)
        std::filesystem::remove(logs[i], ec);
}

} // namespace reluva
